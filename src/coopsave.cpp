// CoopSave.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "coopsave.h"
#include "decor.h"
#include "game.h"
#include "hubgame.h"
#include "misc.h"
#include "resource.h"
#include "share.h"
#include "watch.h"

// Not in the original, see coopsave.h.

#define MAGIC		0x56534343		// "CCSV"
#define VERSION		1
#define MAXFILE		64000000

static int		g_gamer, g_rank = -1;	// what is asked for
static BYTE*	g_pFile = NULL;			// the one that is open

static void GetPath(int gamer, int rank, char* pPath)
{
	sprintf(pPath, "data\\s%.3d-%.3d.blp", gamer, COOPSAVE_FIRST + rank);
	AddUserPath(pPath);
}

void CoopSaveAsk(int gamer, int rank)
{
	g_gamer = gamer;
	g_rank = rank;
}

BOOL CoopSaveIsWaiting()
{
	return g_rank != -1;
}

void CoopSaveForget()
{
	g_rank = -1;
}

/////////////////////////////////////////////////////////////////////////////
// Reading

static BOOL IsPart(int size)
{
	return size >= 0 && size < MAXFILE;
}

static int GetHubSize(const CoopSaveHead* pHead)
{
	return (pHead->reserve[0] == HUBKEEP) ? HUBKEEP * sizeof(short) : 0;
}

static BOOL ReadHead(FILE* file, CoopSaveHead* pHead, int length)
{
	if (fread(pHead, sizeof(CoopSaveHead), 1, file) != 1) return FALSE;
	if (pHead->magic != MAGIC || pHead->version != VERSION) return FALSE;
	if (!IsPart(pHead->level) || !IsPart(pHead->now) || !IsPart(pHead->state) || !IsPart(pHead->unit)) return FALSE;
	if (length != -1 && sizeof(CoopSaveHead) + (double)pHead->level + pHead->now + pHead->state + 4.0 * pHead->unit + GetHubSize(pHead) != length) return FALSE;
	return pHead->step >= 0 && pHead->mission > 0 && pHead->mission <= COOP_CUSTOM + NBCUSTOM;
}

BOOL CoopSaveIsThere(int gamer)
{
	char	path[MAX_PATH];
	int		i;

	for (i = 0; i < MAXSAVE; i++)
	{
		GetPath(gamer, i, path);
		if (GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES) return TRUE;
	}
	return FALSE;
}

BOOL CoopSaveGetText(int gamer, int rank, char* pText)
{
	static const char	table_month[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
	CoopSaveHead	head;
	char			path[MAX_PATH], res[100], name[100];
	FILE*			file;
	BOOL			bOK;

	GetPath(gamer, rank, path);
	file = fopen(path, "rb");
	if (file == NULL) return FALSE;
	bOK = ReadHead(file, &head, -1);
	fclose(file);
	if (!bOK) return FALSE;

	if (head.mission == COOP_HUB) LoadString(TX_SETHUB, name, 100);
	else
	{
		LoadString((head.mission > COOP_CUSTOM) ? TX_CUSTOMLEVEL : TX_SETLEVELNB, res, 100);
		sprintf(name, res, (head.mission > COOP_CUSTOM) ? head.mission - COOP_CUSTOM : head.mission);
	}
	pText[0] = 0;
	if (HasFirstGame() && head.mission < COOP_CUSTOM)
	{
		LoadString(TX_SAVEDGAME, res, 100);
		sprintf(pText, res, (head.game == GAME_FIRST) ? GAME_FIRST : GAME_SECOND);
	}
	LoadString(TX_COOPSAVELINE, res, 100);
	sprintf(pText + strlen(pText), res, name, head.nbTresor, head.totalTresor);
	sprintf(pText + strlen(pText), "\n%d %.3s %d, %d:%.2d", min(max(head.date[2], 1), 31), table_month + 3 * (min(max(head.date[1], 1), 12) - 1), head.date[0], head.date[3], head.date[4]);
	return TRUE;
}

const CoopSaveHead* CoopSaveOpen(int gamer, int rank)
{
	CoopSaveHead	head;
	char			path[MAX_PATH];
	FILE*			file;
	int				length;

	CoopSaveClose();
	GetPath(gamer, rank, path);
	file = fopen(path, "rb");
	if (file == NULL) return NULL;
	fseek(file, 0, SEEK_END);
	length = ftell(file);
	fseek(file, 0, SEEK_SET);
	if (ReadHead(file, &head, length)) g_pFile = (BYTE*)malloc(length);
	if (g_pFile != NULL)
	{
		memcpy(g_pFile, &head, sizeof(head));
		if (length > (int)sizeof(head) && fread(g_pFile + sizeof(head), length - sizeof(head), 1, file) != 1) CoopSaveClose();
	}
	fclose(file);
	return (const CoopSaveHead*)g_pFile;
}

const CoopSaveHead* CoopSaveGet()
{
	return (const CoopSaveHead*)g_pFile;
}

BYTE* CoopSaveGetLevel(BOOL bNow, int* pSize)
{
	const CoopSaveHead*	pHead = (const CoopSaveHead*)g_pFile;

	if (g_pFile == NULL) return NULL;
	return LevelUnpack(g_pFile + sizeof(CoopSaveHead) + (bNow ? pHead->level : 0), bNow ? pHead->now : pHead->level, pSize);
}

const BYTE* CoopSaveGetState()
{
	const CoopSaveHead*	pHead = (const CoopSaveHead*)g_pFile;

	return (g_pFile == NULL) ? NULL : g_pFile + sizeof(CoopSaveHead) + pHead->level + pHead->now;
}

const short* CoopSaveGetHub()
{
	const CoopSaveHead*	pHead = (const CoopSaveHead*)g_pFile;

	if (g_pFile == NULL || GetHubSize(pHead) == 0) return NULL;
	return (const short*)(CoopSaveGetState() + pHead->state + 4 * pHead->unit);
}

void CoopSaveClose()
{
	free(g_pFile);
	g_pFile = NULL;
}

/////////////////////////////////////////////////////////////////////////////
// Writing

static BOOL WriteAll(const char* pPath, const CoopSaveHead* pHead, const void* pLevel, const void* pNow, const void* pState, const void* pUnit, const short* pHub)
{
	char	temp[MAX_PATH];
	FILE*	file;
	BOOL	bOK;

	sprintf(temp, "%s.tmp", pPath);
	file = fopen(temp, "wb");
	if (file == NULL) return FALSE;
	bOK = fwrite(pHead, sizeof(CoopSaveHead), 1, file) == 1 &&
		fwrite(pLevel, pHead->level, 1, file) == 1 &&
		fwrite(pNow, pHead->now, 1, file) == 1 &&
		fwrite(pState, pHead->state, 1, file) == 1 &&
		(pHead->unit == 0 || fwrite(pUnit, 4 * pHead->unit, 1, file) == 1) &&
		(GetHubSize(pHead) == 0 || fwrite(pHub, GetHubSize(pHead), 1, file) == 1);
	if (fclose(file) != 0) bOK = FALSE;
	if (bOK) bOK = MoveFileEx(temp, pPath, MOVEFILE_REPLACE_EXISTING);
	if (!bOK) remove(temp);
	return bOK;
}

// Host, at the end of a step: everything is as all others know it, or will know it.

void CDecor::CoopSaveStep()
{
	static char		notif[sizeof(m_notifText)];
	CoopSaveHead	head;
	SYSTEMTIME		now;
	char			path[MAX_PATH], text[100];
	const void*		pData;
	short			hub[HUBKEEP];
	BYTE			*pLevel = NULL, *pNow = NULL, *pState = NULL, *pUnit = NULL;
	int				size;
	BOOL			bOK = FALSE;

	if (!CoopSaveIsWaiting()) return;
	GetPath(g_gamer, g_rank, path);
	CoopSaveForget();
	ZeroMemory(&head, sizeof(head));
	pData = CoopGetLevel(&size, &head.bOriginal);
	if (pData != NULL && CoopIsHost() && CoopIsTogether() && !ShareIsLeaving())
	{
		GetLocalTime(&now);
		head.magic = MAGIC;
		head.version = VERSION;
		head.game = CoopGetGame();
		head.mission = CoopGetMission();
		head.bHub = CoopIsHub();
		head.bAllDoors = CoopGetAllDoors();
		if (HubGameIsCoop())
		{
			HubGameWrite(hub);
			head.reserve[0] = HUBKEEP;
		}
		head.step = CoopGetStep();
		head.nbTresor = m_nbTresor;
		head.totalTresor = m_totalTresor;
		head.nbPlayer = CoopGetNbPlayer();
		head.date[0] = now.wYear;
		head.date[1] = now.wMonth;
		head.date[2] = now.wDay;
		head.date[3] = now.wHour;
		head.date[4] = now.wMinute;
		head.pos = m_blupiFocus ? m_blupiPos : m_blupiValidPos;
		head.nbVies = m_nbVies;
		head.bBlupi = (m_blupiFocus && !CoopIsWatching() && !CoopIsIdle(CoopGetSelf()));
		pLevel = LevelPack(pData, size, &head.level);
		pNow = MakeLevel(&size);
		if (pNow != NULL)
		{
			pData = pNow;
			pNow = LevelPack(pData, size - LevelGetTail(pData, size), &head.now); // its music is in the other one, and what its Blupis say
			free((void*)pData);
		}
		pState = JoinSave(CoopGetSelf(), &head.state);
		if (head.bBlupi)
		{
			memcpy(notif, m_notifText, sizeof(notif)); // nobody needs these texts later, and names can be in them
			ZeroMemory(m_notifText, sizeof(m_notifText));
			pUnit = (BYTE*)StateTake(&head.unit);
			memcpy(m_notifText, notif, sizeof(notif));
		}
		if (pUnit == NULL) head.bBlupi = head.unit = 0;
		bOK = pLevel != NULL && pNow != NULL && pState != NULL && WriteAll(path, &head, pLevel, pNow, pState, pUnit, hub);
		free(pLevel);
		free(pNow);
		free(pState);
		free(pUnit);
	}
	LoadString(bOK ? TX_GAMESAVED : TX_COOPSAVEBAD, text, 100);
	NotifPush(text);
}

/////////////////////////////////////////////////////////////////////////////
// Going on with it

// Host: the level of the one that is open is loaded, but no step was made. Returns FALSE if something is wrong with it: the
// level can't be used any more then.

BOOL CDecor::CoopSaveTake(BOOL bArea)
{
	static short		icon[MAXCELX * MAXCELY];
	const CoopSaveHead*	pHead = (const CoopSaveHead*)g_pFile;
	int					i, lives = m_nbVies;
	BOOL				bBlupi;

	if (pHead == NULL) return FALSE;
	for (i = 0; i < m_decor.GetNb(); i++) icon[i] = m_decor.cell[i].icon;
	bBlupi = pHead->bBlupi && StatePut(CoopSaveGetState() + pHead->state, pHead->unit);
	if (!JoinLoad(CoopSaveGetState(), pHead->state, bBlupi)) return FALSE;
	ShareAlone();
	ZeroMemory(m_notifText, sizeof(m_notifText));
	m_notifTime = 0;
	m_term = 0;

	// Where there are only doors, perhaps more of them are open now.
	for (i = 0; i < m_decor.GetNb() && bArea; i++) m_decor.cell[i].icon = icon[i];
	SetDoors((BYTE*)CoopGetDoors());
	if (HubFind(-1) != -1)
	{
		if (HubGameIsCoop()) HubPrepare(TRUE);
		if (HubGameIsCoop() && pHead->bAllDoors) HubOpenAll();
		HubResume(HubGameIsCoop());
		HubGates();
	}

	if (!LivesAreCounted()) m_nbVies = lives;
	else m_nbVies = (pHead->nbVies > 0) ? min(pHead->nbVies, MAXLIVES) : lives;
	LivesKeep(m_nbVies);
	m_bHelicoMarch = m_bHelicoStop = m_bJeepMarch = m_bJeepStop = FALSE; // they are heard again as soon as he moves
	return TRUE;
}

// The small picture of it. Afterwards, another level is here.

BOOL CDecor::CoopSaveDraw(int gamer, int rank)
{
	const CoopSaveHead*	pHead = CoopSaveOpen(gamer, rank);
	BYTE*				pLevel = NULL;
	int					size, game = GetGame();
	BOOL				bOK = FALSE;

	if (pHead != NULL) pLevel = CoopSaveGetLevel(TRUE, &size);
	if (pLevel != NULL && CoopCheckLevel(pLevel, size))
	{
		SetGame(pHead->game);
		if (ReadLevel(pLevel, size))
		{
			m_blupiPos = m_scrollPoint = pHead->pos;
			m_scrollAdd = POINT(0, 0);
			m_blupiIcon = 0; // he only stands there
			m_blupiDir = DIR_RIGHT;
			m_blupiFocus = TRUE;
			m_blupiShield = m_blupiPower = m_blupiCloud = m_blupiHide = m_blupiInvert = FALSE;
			m_voyageIcon = -1;
			ZeroMemory(m_notifText, sizeof(m_notifText));
			DrawMap(FALSE, -1);
			bOK = TRUE;
		}
		SetGame(game);
	}
	free(pLevel);
	CoopSaveClose();
	return bOK;
}
