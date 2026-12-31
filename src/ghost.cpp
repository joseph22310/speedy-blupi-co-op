// Ghost.cpp
//

#include <windows.h>
#include <direct.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cheats.h"
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "game.h"
#include "ghost.h"
#include "gravity.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "replay.h"
#include "resource.h"
#include "settings.h"
#include "step.h"
#include "submarine.h"
#include "text.h"
#include "view.h"

// Not in the original: the best runs, and the race. See ghost.h.

#define GHOSTFOLDER		"data\\best"
#define GHOSTEND		".run"
#define GHOSTMAGIC		0x314E5552		// "RUN1"
#define GHOSTVERSION	1
#define GHOSTMAX		72000			// steps: after an hour, only the time goes on
#define GHOSTGAP		DIMOBJX			// further than that in one step: he is somewhere else now
#define RESULTTIME		8000			// milliseconds

#define PLACE_FRONT		1				// he is in front of everything
#define PLACE_UP		2				// he is upside down, see gravity.h

typedef struct
{
	Place16	x, y;
	short	icon;			// -1: he can't be seen
	BYTE	channel;
	BYTE	flags;
}
Place;

extern CDecor*	g_pDecor;

static BOOL			g_bRun = FALSE;		// is this a level that has a time?
static BOOL			g_bCount;			// and does it count?
static BOOL			g_bSaved;			// it goes on from a saved game, so nobody knows how long it already was
static int			g_time;				// steps
static int			g_part;				// how much of the next one is already done
static Place*		g_pRun = NULL;
static int			g_runMax = 0;
static int			g_nbRun = 0;
static GhostHead	g_head;				// for this run

static BOOL			g_bBest = FALSE;
static GhostHead	g_best;
static Place*		g_pBest = NULL;		// only read for a race
static BOOL			g_bBestRead;

static BOOL			g_bResult = FALSE;	// of the last level
static int			g_resultTime;
static int			g_resultBefore;		// the best time before it, or 0
static BOOL			g_bResultCount;
static DWORD		g_resultTick;		// since when it is shown, or 0

BOOL RaceIsOn()
{
	return GetSetting(SET_RACE) == 1;
}

void RaceGetTime(int steps, char* pText, BOOL bShort)
{
	if (steps >= 72000) sprintf(pText, "%d:%02d:%02d", steps / 72000, steps / 1200 % 60, steps / 20 % 60);
	else if (bShort) sprintf(pText, "%d:%02d.%d", steps / 1200, steps / 20 % 60, steps % 20 / 2);
	else sprintf(pText, "%d:%02d.%02d", steps / 1200, steps / 20 % 60, steps % 20 * 5);
}

/////////////////////////////////////////////////////////////////////////////
// The files

// One of the player's own levels has the name of what is in it, so it doesn't matter which number it gets.

static void GetGhostPath(const GhostHead* pHead, char* pPath)
{
	if (pHead->mission > COOP_CUSTOM) sprintf(pPath, "%s\\%d-%08X%s", GHOSTFOLDER, pHead->game, pHead->level, GHOSTEND);
	else sprintf(pPath, "%s\\%d-%03d%s", GHOSTFOLDER, pHead->game, pHead->mission, GHOSTEND);
}

static BOOL ReadHead(FILE* file, GhostHead* pHead)
{
	if (fread(pHead, sizeof(GhostHead), 1, file) != 1) return FALSE;
	if (pHead->magic != GHOSTMAGIC || pHead->version != GHOSTVERSION || pHead->sizeHead != sizeof(GhostHead)) return FALSE;
	if (pHead->size <= 0 || pHead->size > (GHOSTMAX + 1) * 20 || pHead->steps <= 0 || pHead->nb <= 0 || pHead->nb > GHOSTMAX + 1) return FALSE;
	pHead->name[sizeof(pHead->name) - 1] = 0;
	pHead->title[sizeof(pHead->title) - 1] = 0;
	return TRUE;
}

// Each place is packed with what one would expect after the two before it: he goes on in the same way, with the same
// picture. Most of the time, this is one byte that costs nearly nothing.

#define PACK_X			1
#define PACK_Y			2
#define PACK_ICON		4
#define PACK_REST		8

#define CONTEXT_WHAT	0x000	// + what was different the last time
#define CONTEXT_WAY		0x010	// + 0..3
#define CONTEXT_REST	0x014	// + 0..1
#define CONTEXT_ICON	0x100	// + the low byte of the picture before it
#define CONTEXT_ICONUP	0x200

static void PackShort(int context, int contextUp, int value)
{
	PackByte(context, (BYTE)value);
	PackByte(contextUp, (BYTE)(value >> 8));
}

static short UnpackShort(int context, int contextUp)
{
	int		low = UnpackByte(context);

	return (short)(low | UnpackByte(contextUp) << 8);
}

static void PackRun(const Place* pPlace, int nb)
{
	Place	now, last, before;
	short	x, y;
	int		i, what, lastWhat = 0;

	ZeroMemory(&last, sizeof(last));
	before = last;
	for (i = 0; i < nb; i++)
	{
		now = pPlace[i];
		x = now.x - (2 * last.x - before.x);
		y = now.y - (2 * last.y - before.y);
		what = 0;
		if (x != 0) what |= PACK_X;
		if (y != 0) what |= PACK_Y;
		if (now.icon != last.icon) what |= PACK_ICON;
		if (now.channel != last.channel || now.flags != last.flags) what |= PACK_REST;
		PackByte(CONTEXT_WHAT + lastWhat, (BYTE)what);
		lastWhat = what;
		if (what & PACK_X) PackShort(CONTEXT_WAY, CONTEXT_WAY + 1, x);
		if (what & PACK_Y) PackShort(CONTEXT_WAY + 2, CONTEXT_WAY + 3, y);
		if (what & PACK_ICON) PackShort(CONTEXT_ICON + (last.icon & 0xff), CONTEXT_ICONUP, now.icon);
		if (what & PACK_REST)
		{
			PackByte(CONTEXT_REST, now.channel);
			PackByte(CONTEXT_REST + 1, now.flags);
		}
		before = last;
		last = now;
	}
}

static void UnpackRun(Place* pPlace, int nb)
{
	Place	now, last, before;
	int		i, what = 0;

	ZeroMemory(&last, sizeof(last));
	before = last;
	for (i = 0; i < nb; i++)
	{
		now = last;
		what = UnpackByte(CONTEXT_WHAT + (what & 15));
		now.x = 2 * last.x - before.x;
		now.y = 2 * last.y - before.y;
		if (what & PACK_X) now.x += UnpackShort(CONTEXT_WAY, CONTEXT_WAY + 1);
		if (what & PACK_Y) now.y += UnpackShort(CONTEXT_WAY + 2, CONTEXT_WAY + 3);
		if (what & PACK_ICON) now.icon = UnpackShort(CONTEXT_ICON + (last.icon & 0xff), CONTEXT_ICONUP);
		if (what & PACK_REST)
		{
			now.channel = UnpackByte(CONTEXT_REST);
			now.flags = UnpackByte(CONTEXT_REST + 1);
		}
		pPlace[i] = now;
		before = last;
		last = now;
	}
}

// The old file stays as it is until the new one is complete.

static void WriteBest()
{
	char		path[MAX_PATH], temp[MAX_PATH];
	SYSTEMTIME	time;
	BYTE*		pData;
	FILE*		file;
	BOOL		bOK;

	if (g_nbRun == 0 || !PackBegin()) return;
	PackRun(g_pRun, g_nbRun);
	pData = PackEnd(&g_head.size);
	if (pData == NULL) return;

	GetLocalTime(&time);
	g_head.magic = GHOSTMAGIC;
	g_head.version = GHOSTVERSION;
	g_head.sizeHead = sizeof(GhostHead);
	g_head.sum = ReplaySum(pData, g_head.size);
	g_head.steps = g_time;
	g_head.nb = g_nbRun;
	g_head.year = time.wYear;
	g_head.month = time.wMonth;
	g_head.day = time.wDay;

	_mkdir(GHOSTFOLDER);
	GetGhostPath(&g_head, path);
	sprintf(temp, "%s.new", path);
	file = fopen(temp, "wb");
	bOK = (file != NULL && fwrite(&g_head, sizeof(g_head), 1, file) == 1 && fwrite(pData, 1, g_head.size, file) == (size_t)g_head.size);
	if (file != NULL) bOK = (fclose(file) == 0 && bOK);
	free(pData);
	if (!bOK || !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING)) DeleteFileA(temp);
}

static void FreeBest()
{
	free(g_pBest);
	g_pBest = NULL;
	g_bBest = FALSE;
	g_bBestRead = FALSE;
}

// The best run of the level g_head. Its places are only needed for a race.

static void ReadBest(BOOL bPlaces)
{
	char	path[MAX_PATH];
	BYTE*	pData;
	FILE*	file;

	FreeBest();
	g_bBestRead = bPlaces;
	GetGhostPath(&g_head, path);
	file = fopen(path, "rb");
	if (file == NULL) return;
	g_bBest = (ReadHead(file, &g_best) && g_best.game == g_head.game && g_best.level == g_head.level);
	if (g_bBest && bPlaces)
	{
		pData = (BYTE*)malloc(g_best.size);
		g_pBest = (Place*)malloc(g_best.nb * sizeof(Place));
		if (pData != NULL && g_pBest != NULL && fread(pData, 1, g_best.size, file) == (size_t)g_best.size &&
			ReplaySum(pData, g_best.size) == g_best.sum && UnpackOpen(pData, g_best.size))
		{
			UnpackRun(g_pBest, g_best.nb);
			UnpackShut();
		}
		else
		{
			free(g_pBest);
			g_pBest = NULL;
		}
		free(pData);
	}
	fclose(file);
}

/////////////////////////////////////////////////////////////////////////////
// A level runs

void CDecor::GhostGetPlace(Place16* pX, Place16* pY, short* pIcon, BYTE* pChannel, BOOL* pbFront)
{
	*pX = m_blupiPos.x;
	*pY = m_blupiPos.y;
	*pIcon = (short)m_blupiIcon;
	*pChannel = (BYTE)m_blupiChannel;
	*pbFront = BlupiIsFront();
}

static void AddPlace()
{
	Place*	pPlace;
	Place	place;
	BOOL	bFront;

	if (!g_bCount || g_nbRun > GHOSTMAX) return;
	if (g_nbRun == g_runMax)
	{
		pPlace = (Place*)realloc(g_pRun, (g_runMax + 2000) * sizeof(Place));
		if (pPlace == NULL) return;
		g_pRun = pPlace;
		g_runMax += 2000;
	}
	g_pDecor->GhostGetPlace(&place.x, &place.y, &place.icon, &place.channel, &bFront);
	place.flags = (bFront ? PLACE_FRONT : 0) | (GravityIsTurned() ? PLACE_UP : 0);
	g_pRun[g_nbRun++] = place;
}

// Before the first step of a level for one player. What has changed since then isn't in the sum: only what the editor can
// change, but not where one looks at.

void CDecor::GhostBegin(int gamer, const char* pName, BOOL bSaved)
{
	BYTE*	pLevel;
	int		i, size, mission = GetSoloMission();
	BOOL	bOriginal;

	g_bRun = FALSE;
	g_bResult = FALSE;
	pLevel = CoopReadLevel(gamer, mission, &size, &bOriginal);
	if (pLevel == NULL) return;
	size -= LevelGetTail(pLevel, size); // it is the same race with another music
	if (size > sizeof(DescFile))
	{
		ZeroMemory(&g_head, sizeof(g_head));
		g_head.level = ReplaySum(pLevel + sizeof(DescFile), size - sizeof(DescFile));
		g_head.level = (g_head.level ^ ((DescFile*)pLevel)->blupiPos[0].x) * 31 + ((DescFile*)pLevel)->blupiPos[0].y;
		g_head.game = (BYTE)GetGame();
		g_head.mission = (short)mission;
		g_head.look = (BYTE)GetIconColor();
		strncpy(g_head.name, pName, sizeof(g_head.name) - 1);
		if (m_bPrivate) strncpy(g_head.title, m_missionTitle, sizeof(g_head.title) - 1); // the others are known by their number
		g_bRun = TRUE;
	}
	free(pLevel);
	if (!g_bRun) return;

	g_time = 0;
	g_part = 0;
	g_nbRun = 0;
	g_bSaved = bSaved;
	g_bCount = (!bSaved && !m_bSuperBlupi && !m_bDrawSecret);
	for (i = CHEAT_FREECAM; i < NBCHEAT; i++)
	{
		if (CheatIsOn(i)) g_bCount = FALSE;
	}
	ReadBest(RaceIsOn());
	AddPlace();
}

void GhostStep()
{
	if (!g_bRun) return;
	g_part = g_bStepEnd ? 0 : g_stepTo;
	if (!g_bStepEnd) return;
	g_time++;
	AddPlace();
}

void GhostCheat()
{
	g_bCount = FALSE;
}

void GhostLeave(BOOL bWon)
{
	if (g_bRun && bWon)
	{
		g_bResult = TRUE;
		g_resultTick = 0;
		g_resultTime = g_time;
		g_resultBefore = g_bBest ? g_best.steps : 0;
		g_bResultCount = g_bCount;
		if (g_bCount && (!g_bBest || g_time < g_best.steps)) WriteBest();
	}
	g_bRun = FALSE;
	FreeBest();
	free(g_pRun);
	g_pRun = NULL;
	g_runMax = g_nbRun = 0;
}

int RaceGetBest()
{
	return (g_bRun && g_bBest) ? g_best.steps : 0;
}

// Draws the best run as it was at this moment, like an invisible Blupi in a battle.

void CDecor::GhostDraw(POINT posDecor, BOOL bFront)
{
	const Place*	pFrom;
	const Place*	pTo;
	POINT			pos;
	int				channel;

	if (!g_bRun || g_bSaved || !RaceIsOn() || m_bMulti || CoopIsOn()) return;
	if (!g_bBestRead) ReadBest(TRUE); // the player has just switched it on
	if (g_pBest == NULL || g_time >= g_best.nb) return;

	pFrom = &g_pBest[g_time];
	pTo = &g_pBest[min(g_time + 1, g_best.nb - 1)];
	if (pFrom->icon < 0 || pFrom->channel > CHMAX || ((pFrom->flags & PLACE_FRONT) != 0) != (bFront != FALSE)) return;
	pos = POINT(pFrom->x, pFrom->y);
	if (pTo->icon >= 0 && abs(pTo->x - pFrom->x) <= GHOSTGAP && abs(pTo->y - pFrom->y) <= GHOSTGAP)
	{
		pos.x += (int)floor((double)(pTo->x - pFrom->x) * g_part / STEPONE + 0.5);
		pos.y += (int)floor((double)(pTo->y - pFrom->y) * g_part / STEPONE + 0.5);
	}
	pos = pos - posDecor;
	if (pos.x < -DIMOBJX || pos.y < -DIMOBJY || pos.x > g_viewDim.x || pos.y > g_viewDim.y) return;

	channel = (pFrom->channel == CHBLUPI) ? GetBlupiChannel(g_best.look) : pFrom->channel;
	m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xF5, POINT(0, 0), 0, TRUE);
	if (SubIsIcon(pFrom->icon) && SubIsWater(POINT(pFrom->x, pFrom->y))) SubDraw(m_pPixmap, CHTEMP, channel, pFrom->icon, POINT(0, 0));
	else m_pPixmap->DrawIcon(CHTEMP, channel, pFrom->icon, POINT(0, 0), 1, FALSE);
	m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xED, POINT(0, 0), 0, TRUE);
	if (pFrom->flags & PLACE_UP) m_pPixmap->SetFlip(TRUE, 2 * pos.y + UPPICTURE);
	m_pPixmap->QuickIcon(CHTEMP, 0, pos);
	m_pPixmap->SetFlip(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// The times

BOOL RaceGetResult(char* pText)
{
	char	res[200], time[40], before[40];

	if (!g_bResult || !RaceIsOn()) return FALSE;
	RaceGetTime(g_resultTime, time);
	RaceGetTime(g_resultBefore, before);
	LoadString(!g_bResultCount ? TX_RACENOCOUNT : (g_resultBefore == 0) ? TX_RACEFIRST : (g_resultTime < g_resultBefore) ? TX_RACEBEST : TX_RACESLOW, res, sizeof(res));
	sprintf(pText, res, time, before);
	return TRUE;
}

void RaceDraw(CPixmap* pPixmap)
{
	char	text[300], res[100], time[40];
	POINT	pos;

	if (!RaceIsOn()) return;
	if (g_bResult && g_resultTick == 0) g_resultTick = max(GetTickCount(), 1);
	if (g_bResult && GetTickCount() - g_resultTick > RESULTTIME) g_bResult = FALSE;
	if (RaceGetResult(text)) DrawTextCenter(pPixmap, HudPos(LXIMAGE / 2, 56), text, FONTGOLD);
	if (!g_bRun) return;

	pos = HudPos(LXIMAGE - 12, 10);
	if (!g_bCount) LoadString(TX_RACENOT, text, 100);
	else RaceGetTime(g_time, text, TRUE);
	DrawTextLeft(pPixmap, POINT(pos.x - GetTextWidth(text), pos.y), text, FONTWHITE);
	if (!g_bBest) return;
	LoadString(TX_RACETIME, res, sizeof(res));
	RaceGetTime(g_best.steps, time);
	sprintf(text, res, time);
	DrawTextLeft(pPixmap, POINT(pos.x - GetTextWidth(text), pos.y + DIMTEXTY + 2), text, FONTGOLD);
}

/////////////////////////////////////////////////////////////////////////////
// The list

static GhostHead*	g_pList = NULL;
static int			g_nbList = 0;

static int CompareBest(const void* p1, const void* p2)
{
	const GhostHead*	pHead1 = (const GhostHead*)p1;
	const GhostHead*	pHead2 = (const GhostHead*)p2;
	int		own1 = (pHead1->mission > COOP_CUSTOM), own2 = (pHead2->mission > COOP_CUSTOM);

	if (own1 != own2) return own1 - own2;
	if (!own1 && pHead1->game != pHead2->game) return (pHead1->game == GAME_FIRST) ? -1 : 1;
	return pHead1->mission - pHead2->mission;
}

int BestFind()
{
	WIN32_FIND_DATAA	find;
	HANDLE		hFind;
	GhostHead*	pList;
	GhostHead	head;
	char		path[MAX_PATH];
	FILE*		file;
	BOOL		bOK;

	free(g_pList);
	g_pList = NULL;
	g_nbList = 0;
	hFind = FindFirstFileA(GHOSTFOLDER "\\*" GHOSTEND, &find);
	if (hFind == INVALID_HANDLE_VALUE) return 0;
	do
	{
		if (strlen(find.cFileName) + sizeof(GHOSTFOLDER) + 1 > MAX_PATH) continue;
		sprintf(path, "%s\\%s", GHOSTFOLDER, find.cFileName);
		file = fopen(path, "rb");
		if (file == NULL) continue;
		bOK = ReadHead(file, &head);
		fclose(file);
		if (!bOK) continue;
		pList = (GhostHead*)realloc(g_pList, (g_nbList + 1) * sizeof(GhostHead));
		if (pList == NULL) break;
		g_pList = pList;
		g_pList[g_nbList++] = head;
	}
	while (FindNextFileA(hFind, &find));
	FindClose(hFind);
	qsort(g_pList, g_nbList, sizeof(GhostHead), CompareBest);
	return g_nbList;
}

const GhostHead* BestGet(int index)
{
	return (index >= 0 && index < g_nbList) ? &g_pList[index] : NULL;
}
