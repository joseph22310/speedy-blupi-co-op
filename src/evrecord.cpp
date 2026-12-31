// EvRecord.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "game.h"
#include "misc.h"
#include "notice.h"
#include "record.h"
#include "replay.h"
#include "resource.h"
#include "settings.h"
#include "solo.h"
#include "sound.h"
#include "step.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: the recorded games, see record.h. WM_PHASE_RECORDS has the list of them. To show one, its levels are
// played again (see replay.h) in WM_PHASE_PLAY, with a bar at the bottom: there the player can stop it, make it faster and
// go to any moment of it.

void FitText(char* pText, int width);	// evcoop.cpp

extern CDecor*	g_pDecor;

/////////////////////////////////////////////////////////////////////////////
// The list

#define RECROWS			6
#define RECROWY			90			// see the table in event.cpp
#define RECLEFT			54
#define RECRIGHT		356
#define RECWIDTH		236			// at the right
#define RECCOLUMN		142			// from one column of the numbers to the other one
#define RECLINE			14
#define RECBOTTOM		336

static int		g_nbRec = 0;
static int		g_rec = 0;			// the chosen one, or -1: all games together
static int		g_recFirst = 0;		// the first one on this page
static BOOL		g_bRecAsk = FALSE;	// is it to be deleted?
static char		g_recTaken[200] = "";	// what has happened with the levels in it, see evkeep.cpp
static int		g_recError = 0;		// why it can't be shown

static void GetTimeText(int steps, char* pText)
{
	int		time = steps / 20;

	if (time >= 3600) sprintf(pText, "%d:%02d:%02d", time / 3600, time / 60 % 60, time % 60);
	else sprintf(pText, "%d:%02d", time / 60, time % 60);
}

static void GetDateText(const RecordHead* pHead, char* pText)
{
	SYSTEMTIME	time;
	char		date[60], hour[40];

	ZeroMemory(&time, sizeof(time));
	time.wYear = pHead->year;
	time.wMonth = pHead->month;
	time.wDay = pHead->day;
	time.wHour = pHead->hour;
	time.wMinute = pHead->minute;
	if (GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &time, NULL, date, sizeof(date)) == 0) LoadString(TX_RECUNKNOWN, date, sizeof(date));
	if (GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &time, NULL, hour, sizeof(hour)) == 0) hour[0] = 0;
	sprintf(pText, "%s  %s", date, hour);
}

// "Level 21", or its name if somebody has given it one.

void GetLevelText(int mission, int kind, const char* pTitle, char* pText)
{
	BOOL	bBattle = (kind == RECORD_BATTLE);
	char	res[100];

	if (pTitle[0] != 0)
	{
		strncpy(pText, pTitle, 60);
		pText[60] = 0;
		return;
	}
	if (!bBattle && mission == COOP_HUB)
	{
		LoadString(TX_SETHUB, pText, 60);
		return;
	}
	LoadString((mission > COOP_CUSTOM) ? TX_CUSTOMLEVEL : TX_SETLEVELNB, res, 100);
	sprintf(pText, res, (mission > COOP_CUSTOM) ? mission - COOP_CUSTOM : bBattle ? mission - COOP_BATTLE : mission);
}

static double GetMega(double size)
{
	return max(size / 1000000, (size > 0) ? 0.1 : 0);
}

void CEvent::RecInit()
{
	int		i, icon = IC_BT_STATS;

	g_nbRec = RecordFind();
	g_rec = min(g_rec, g_nbRec - 1); // the newest one is the first
	g_bRecAsk = FALSE;
	SetIconMenu(WM_BUTTON7, &icon, 1);
	for (i = 0; i < RECROWS; i++) SetTip(WM_BUTTON1 + i, TX_RECWATCH);
	RecChange();
}

// What can be done now.

void CEvent::RecChange()
{
	const RecordHead*	pHead = RecordGetHead(g_rec);
	const RecordHead*	pRow;
	int		i, icon;
	BOOL	bTake;

	if (g_rec >= 0 && (g_rec < g_recFirst || g_rec >= g_recFirst + RECROWS)) g_recFirst = g_rec / RECROWS * RECROWS;
	if (g_recFirst >= g_nbRec) g_recFirst = max(g_nbRec - 1, 0) / RECROWS * RECROWS;
	for (i = 0; i < RECROWS; i++)
	{
		pRow = RecordGetHead(g_recFirst + i);
		icon = (pRow == NULL) ? IC_BT_DEMO : (pRow->kind == RECORD_BATTLE) ? IC_BT_BATTLE : (pRow->kind == RECORD_SOLO) ? IC_BT_LEVELSTART : IC_BT_TOGETHER;
		SetHide(WM_BUTTON1 + i, g_recFirst + i >= g_nbRec);
		SetState(WM_BUTTON1 + i, g_recFirst + i == g_rec);
		SetIconMenu(WM_BUTTON1 + i, &icon, 1);
	}
	SetState(WM_BUTTON7, g_rec == -1);
	SetHide(WM_BUTTON10, g_nbRec <= RECROWS);
	SetHide(WM_BUTTON11, g_nbRec <= RECROWS);
	SetEnable(WM_BUTTON10, g_recFirst > 0);
	SetEnable(WM_BUTTON11, g_recFirst + RECROWS < g_nbRec);
	SetHide(WM_BUTTON12, g_rec == -1 || g_bRecAsk);
	SetEnable(WM_BUTTON12, pHead != NULL && pHead->nbLevel > 0);
	SetHide(WM_BUTTON19, g_rec == -1 || g_bRecAsk);
	SetEnable(WM_BUTTON19, pHead != NULL && pHead->nbLevel > 0);
	bTake = (g_rec != -1 && !g_bRecAsk && TakeIsRecorded(g_rec));
	SetHide(WM_BUTTON13, g_rec == -1 || g_bRecAsk || bTake);
	SetHide(WM_BUTTON17, !bTake);
	SetHide(WM_BUTTON18, !bTake);
	SetHide(WM_BUTTON14, !g_bRecAsk);
	SetHide(WM_BUTTON15, !g_bRecAsk);
	SetState(WM_BUTTON16, RecordIsOn());
}

static void RecChoose(int rec)
{
	g_rec = rec;
	g_recTaken[0] = 0;
	g_bRecAsk = FALSE;
	g_recError = 0;
}

void CEvent::RecPage(int step)
{
	if (g_recFirst + step * RECROWS < 0 || g_recFirst + step * RECROWS >= g_nbRec) return;
	g_recFirst += step * RECROWS;
	RecChoose(g_recFirst);
	RecChange();
}

void CEvent::RecButton(int message)
{
	if (message >= WM_BUTTON1 && message < WM_BUTTON1 + RECROWS && g_recFirst + message - WM_BUTTON1 < g_nbRec)
	{
		RecChoose(g_recFirst + message - WM_BUTTON1);
	}
	if (message == WM_BUTTON7) RecChoose(-1);
	if (message == WM_BUTTON10) RecPage(-1);
	if (message == WM_BUTTON11) RecPage(1);
	if (message == WM_BUTTON12)
	{
		if (RecPlay()) return;
	}
	if (message == WM_BUTTON19)
	{
		m_pSound->SetQuiet(TRUE);
		RecPlay();
		m_pSound->SetQuiet(FALSE);
		if (RecIsShown())
		{
			RecVideoOpen(FALSE);
			return;
		}
	}
	if (message == WM_BUTTON13 || message == WM_BUTTON17) g_bRecAsk = TRUE;
	if (message == WM_BUTTON18) TakeRecorded(g_rec, g_recTaken);
	if (message == WM_BUTTON14 && g_bRecAsk)
	{
		RecordDelete(g_rec);
		RecInit();
		return;
	}
	if (message == WM_BUTTON15) g_bRecAsk = FALSE;
	if (message == WM_BUTTON16) SetSetting(SET_RECORD, !RecordIsOn());
	m_textToolTips[0] = 0; // other buttons are there now
	RecChange();
}

// The keys of the list. Escape: see TreatEventBase.

BOOL CEvent::RecKey(WPARAM wParam)
{
	switch (wParam)
	{
	case VK_UP:
		if (g_rec > 0) RecChoose(g_rec - 1);
		else if (g_rec == -1 && g_nbRec > 0) RecChoose(g_nbRec - 1);
		break;
	case VK_DOWN:
		if (g_rec != -1) RecChoose((g_rec + 1 < g_nbRec) ? g_rec + 1 : -1);
		break;
	case VK_PRIOR:
	case VK_NEXT:
		RecPage((wParam == VK_PRIOR) ? -1 : 1);
		return TRUE;
	case VK_DELETE:
		if (g_rec != -1) g_bRecAsk = TRUE;
		break;
	case VK_RETURN:
		if (!g_bRecAsk && g_rec != -1) RecButton(WM_BUTTON12);
		return TRUE;
	default:
		return FALSE;
	}
	RecChange();
	return TRUE;
}

BOOL CEvent::RecEscape()
{
	if (!g_bRecAsk) return ChangePhase(WM_PHASE_SESSION);
	g_bRecAsk = FALSE;
	RecChange();
	return TRUE;
}

static int DrawNames(CPixmap* pPixmap, POINT pos, const char* pText, int width, int nbLine, int font = FONTWHITE)
{
	char	line[400];

	while (*pText != 0 && nbLine-- > 0)
	{
		if (nbLine > 0) pText = GetTextLine(pText, line, width, font);
		else
		{
			strcpy(line, pText);
			FitText(line, width);
			pText = "";
		}
		DrawTextLeft(pPixmap, pos, line, font);
		pos.y += RECLINE;
	}
	return pos.y;
}

int DrawBig(CPixmap* pPixmap, POINT pos, int text, int width)
{
	char	res[300], line[200];
	const char*	pNext;

	LoadString(text, res, 300);
	for (pNext = res; *pNext != 0; pos.y += DIMTEXTY)
	{
		pNext = GetTextLine(pNext, line, width, FONTWHITE);
		DrawTextLeft(pPixmap, pos, line, FONTWHITE);
	}
	return pos.y;
}

// A line of the statistics: what it is, and its number at the right.

static void DrawStat(CPixmap* pPixmap, POINT* pPos, int right, int stat, const char* pNumber)
{
	char	text[100];

	if (pPos->y + RECLINE > RECBOTTOM) return;
	LoadString(TX_STAT + stat, text, 100);
	FitText(text, right - pPos->x - GetTextWidth((char*)pNumber) - 4);
	DrawTextLeft(pPixmap, *pPos, text, FONTWHITE);
	DrawTextLeft(pPixmap, POINT(right - GetTextWidth((char*)pNumber), pPos->y), (char*)pNumber, FONTGOLD);
	pPos->y += RECLINE;
}

// What there was none of isn't shown. At the right there is how he has lost his lives, the most frequent first.

static void DrawStats(CPixmap* pPixmap, POINT pos, const int* pStat, BOOL bAlone)
{
	static const struct
	{
		int		stat;
		int		of;			// n/of, or -1
		int		part;		// how many of them are one
	}
	line[] =
	{
		{ STAT_LEVELSWON,	STAT_LEVELS,		1 },
		{ STAT_BATTLESWON,	STAT_BATTLES,		1 },
		{ STAT_CHESTS,		-1,					1 },
		{ STAT_CHESTSALL,	STAT_CHESTSTOTAL,	1 },
		{ STAT_KEYS,		-1,					1 },
		{ STAT_LIVES,		-1,					1 },
		{ STAT_WAY,			-1,					DIMOBJX },
		{ STAT_VEHICLES,	-1,					1 },
		{ STAT_SHOTS,		-1,					1 },
		{ STAT_BOMBS,		-1,					1 },
		{ STAT_REVIVED,		-1,					1 },
		{ STAT_EMOTES,		-1,					1 },
		{ STAT_CHATS,		-1,					1 },
	};
	char	res[100], text[100];
	POINT	left, right;
	BOOL	bDone[STAT_MAX];
	int		i, best;

	LoadString(TX_RECDID, text, 100);
	DrawTextLeft(pPixmap, pos, text, FONTGOLD);
	left = POINT(pos.x, pos.y + DIMTEXTY + 2);
	GetTimeText(pStat[STAT_TIME], text);
	DrawStat(pPixmap, &left, pos.x + RECCOLUMN - 10, STAT_TIME, text);
	for (i = 0; i < sizeof(line) / sizeof(line[0]); i++)
	{
		if (bAlone && line[i].stat == STAT_CHESTSALL) continue; // it is the line before it
		// "All players" is about the chests too: the line before it is there as well.
		if (pStat[line[i].stat] == 0 && (line[i].of == -1 || pStat[line[i].of] == 0) &&
			(line[i].stat != STAT_CHESTS || pStat[STAT_CHESTSTOTAL] == 0)) continue;
		if (bAlone && line[i].stat == STAT_CHESTS) sprintf(text, "%d/%d", pStat[STAT_CHESTSALL], pStat[STAT_CHESTSTOTAL]);
		else if (line[i].of == -1) sprintf(text, "%d", pStat[line[i].stat] / line[i].part);
		else sprintf(text, "%d/%d", pStat[line[i].stat], pStat[line[i].of]);
		DrawStat(pPixmap, &left, pos.x + RECCOLUMN - 10, line[i].stat, text);
	}

	right = POINT(pos.x + RECCOLUMN, pos.y);
	LoadString((pStat[STAT_DIED] == 0) ? TX_RECNOTDIED : TX_RECDIED, res, 100);
	sprintf(text, res, pStat[STAT_DIED]);
	DrawTextLeft(pPixmap, right, text, FONTGOLD);
	right.y += DIMTEXTY + 2;
	ZeroMemory(bDone, sizeof(bDone));
	while (TRUE)
	{
		best = -1;
		for (i = STAT_DIED + 1; i < STAT_MAX; i++)
		{
			if (!bDone[i] && pStat[i] > 0 && (best == -1 || pStat[i] > pStat[best])) best = i;
		}
		if (best == -1) break;
		bDone[best] = TRUE;
		sprintf(text, "%d", pStat[best]);
		DrawStat(pPixmap, &right, pos.x + RECWIDTH, best, text);
	}
}

void CEvent::RecDraw()
{
	const RecordHead*	pHead;
	char	res[300], text[400], time[40];
	int		i, y;
	POINT	pos;

	LoadString(TX_RECORDS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);

	if (g_nbRec == 0) DrawBig(m_pPixmap, POINT(RECLEFT + 4, 76), RecordIsOn() ? TX_RECNONE : TX_RECOFFNONE, 236);
	else
	{
		LoadString((g_nbRec == 1) ? TX_RECSUM1 : TX_RECSUM, res, 100);
		if (g_nbRec == 1) sprintf(text, res, GetMega(RecordGetAllSize()));
		else sprintf(text, res, g_nbRec, GetMega(RecordGetAllSize()));
		DrawTextLeft(m_pPixmap, POINT(RECLEFT + 4, 72), text, FONTGOLD);
	}
	for (i = g_recFirst; i < min(g_nbRec, g_recFirst + RECROWS); i++)
	{
		pos = POINT(RECLEFT + DIMBUTTONX + 6, RECROWY + (i - g_recFirst) * 41);
		pHead = RecordGetHead(i);
		if (pHead == NULL)
		{
			LoadString(TX_RECOTHER, text, 100);
			DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 12), text, (i == g_rec) ? FONTSELECTED : FONTWHITE);
			continue;
		}
		GetDateText(pHead, text);
		FitText(text, 200);
		DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 4), text, (i == g_rec) ? FONTSELECTED : FONTWHITE);
		GetTimeText(pHead->steps, time);
		if (pHead->nbReal > 1)
		{
			LoadString(TX_RECLEVELS, res, 100);
			sprintf(text, res, pHead->nbReal);
		}
		else
		{
			GetLevelText(pHead->mission, pHead->kind, pHead->title, text);
			FitText(text, 196 - GetTextWidth(time) - 12);
		}
		strcat(text, ", ");
		strcat(text, time);
		DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 20), text, FONTGOLD);
	}
	LoadString(TX_RECALL, text, 100);
	DrawTextLeft(m_pPixmap, POINT(RECLEFT + DIMBUTTONX + 6, 339 + 12), text, (g_rec == -1) ? FONTSELECTED : FONTWHITE);

	LoadString(TX_RECKEEP, text, 100);
	DrawTextLeft(m_pPixmap, POINT(56, 414), text, FONTWHITE);
	LoadString(RecordIsOn() ? TX_SETON : TX_SETOFF, text, 100);
	DrawTextLeft(m_pPixmap, POINT(56, 430), text, FONTGOLD);

	pHead = RecordGetHead(g_rec);
	pos = POINT(RECRIGHT, 72);
	if (g_rec == -1)
	{
		LoadString(TX_RECALL, text, 100);
		DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
		LoadString(TX_STAT + STAT_GAMES, text, 100);
		sprintf(res, "%s: %d", text, RecordGetStats()[STAT_GAMES]);
		DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + DIMTEXTY + 2), res, FONTWHITE);
		DrawStats(m_pPixmap, POINT(pos.x, pos.y + 48), RecordGetStats(), FALSE);
		return;
	}
	if (g_bRecAsk)
	{
		LoadString(TX_RECASK, text, 100);
		DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
		DrawBig(m_pPixmap, POINT(pos.x, pos.y + 28), TX_RECASKTEXT, RECWIDTH);
		LoadString(TX_RECDELETE, text, 100);
		DrawTextLeft(m_pPixmap, POINT(pos.x + DIMBUTTONX + 8, 252 + 12), text, FONTWHITE);
		LoadString(TX_RECKEEPIT, text, 100);
		DrawTextLeft(m_pPixmap, POINT(pos.x + DIMBUTTONX + 8, 298 + 12), text, FONTWHITE);
		return;
	}
	if (pHead == NULL) DrawBig(m_pPixmap, pos, TX_RECOLD, RECWIDTH);
	else
	{
		LoadString((pHead->game == GAME_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, res, 100);
		LoadString((pHead->kind == RECORD_BATTLE) ? TX_MODEBATTLE : (pHead->kind == RECORD_SOLO) ? TX_RECALONE : TX_MODECOOP, text, 100);
		strcat(text, ", ");
		strcat(text, res);
		DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
		sprintf(res, "%.1f MB", GetMega(RecordGetSize(g_rec)));
		DrawTextLeft(m_pPixmap, POINT(pos.x + RECWIDTH - GetTextWidth(res), pos.y), res, FONTGOLD);
		text[0] = 0;
		for (i = 0; i < MAXCOOP; i++)
		{
			if (!pHead->bPresent[i]) continue;
			if (text[0] != 0) strcat(text, ", ");
			strcat(text, pHead->name[i]);
		}
		y = DrawNames(m_pPixmap, POINT(pos.x, pos.y + DIMTEXTY + 2), text, RECWIDTH, 3) + 6;
		if (g_recTaken[0] != 0) y = DrawNames(m_pPixmap, POINT(pos.x, y), g_recTaken, RECWIDTH, 3, FONTGOLD) + 4;
		if (g_recError != 0) y = DrawBig(m_pPixmap, POINT(pos.x, y), g_recError, RECWIDTH) + 4;
		DrawStats(m_pPixmap, POINT(pos.x, max(y, pos.y + 48)), pHead->stat, pHead->kind == RECORD_SOLO);
	}
	LoadString(TX_RECWATCH, text, 100);
	DrawTextLeft(m_pPixmap, POINT(RECRIGHT + DIMBUTTONX + 6, 339 + 12), text, FONTWHITE);
	if (GetHide(WM_BUTTON13)) return;
	LoadString(TX_VIDEOMAKE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(446 + DIMBUTTONX + 6, 339 + 12), text, FONTWHITE);
}

/////////////////////////////////////////////////////////////////////////////
// Showing one

#define BARLEFT			8			// in the layer of the counters, see HudPos
#define BARTOP			426
#define BARRIGHT		632
#define BARBOTTOM		476
#define BARBUTTONY		431
#define LINELEFT		156			// the timeline
#define LINERIGHT		474
#define LINEY			456
#define PLAYERTOP		393			// above it, all who can be followed
#define PLAYERBOTTOM	423
#define PLAYERSPACE		6			// at both sides of each of them
#define BARTIME			3000		// milliseconds without the mouse, and it goes away
#define BARJUMP			200			// steps for the arrows: 10 seconds

enum { BAR_BACK, BAR_PLAY, BAR_FORWARD, BAR_SPEED, BAR_VIDEO, BAR_CLOSE, BAR_LINE, BAR_NONE, BAR_PLAYER };	// the last one + his number

static const int	g_barX[] = { 14, 56, 98, 494, 538, 582 };	// of the buttons
static const int	g_barSpeed[] = { 1, 2, 4, 8 };

static BOOL		g_bShow = FALSE;
static int		g_look;				// the color of this player
static int		g_recSelf;			// the number of the one who has made it
static int		g_part;				// the level that is shown
static int		g_speedNb = 0;		// of g_barSpeed
static BOOL		g_bStop;			// the player has stopped it
static BOOL		g_bEnd;				// or it is at its end
static DWORD	g_barTime;			// when it was needed the last time
static BOOL		g_bBar;				// can it be seen?
static POINT	g_barMouse;
static BOOL		g_bDrag;			// he moves on the timeline
static int		g_dragStep;
static int		g_dragShown;		// the picture shows this moment
static int		g_barPress = BAR_NONE;

BOOL RecIsShown()
{
	return g_bShow;
}

BOOL RecIsSolo()
{
	return g_bShow && SoloIsOpen();
}

int RecGetLook()
{
	return g_look;
}

static int GetStep()
{
	return SoloIsOpen() ? SoloGetStep() : CoopGetStep();
}

// All levels are one line, one after the other.

static int GetPartBegin(int part)
{
	int		i, step = 0;

	for (i = 0; i < part; i++) step += RecordGetPart(i)->last - RecordGetPart(i)->first;
	return step;
}

static int GetPartAt(int step)
{
	int		part;

	for (part = RecordGetNbPart() - 1; part > 0 && step < GetPartBegin(part); part--);
	return part;
}

static int GetNow()
{
	return GetPartBegin(g_part) + min(max(GetStep(), RecordGetPart(g_part)->first), RecordGetPart(g_part)->last) - RecordGetPart(g_part)->first;
}

static int GetLineX(int step)
{
	return LINELEFT + (int)((double)(LINERIGHT - LINELEFT) * step / max(GetPartBegin(RecordGetNbPart()), 1));
}

int RecGetBegin(int part)
{
	return GetPartBegin(part);
}

int RecGetPartAt(int step)
{
	return GetPartAt(step);
}

int RecGetNow()
{
	return GetNow();
}

BOOL RecIsEnd()
{
	return g_bEnd;
}

BOOL RecIsStopped()
{
	return g_bStop;
}

void RecForget()
{
	g_part = -1;
}

static void SetPace()
{
	BOOL	bStop = (g_bStop || g_bEnd || g_bDrag);

	if (!SoloIsOpen())
	{
		CoopReplaySpeed(g_barSpeed[g_speedNb], bStop);
		return;
	}
	if (bStop != SoloIsStopped()) g_pDecor->SoloSounds(!bStop);
	SoloSpeed(g_barSpeed[g_speedNb] * SPEEDONE, bStop);
}

void RecHold(BOOL bStop)
{
	g_bStop = bStop;
	if (!bStop) g_speedNb = 0;
	SetPace();
}

// Shows the chosen one. FALSE: it isn't possible, g_recError tells why.

BOOL CEvent::RecPlay()
{
	const RecordHead*	pHead = RecordGetHead(g_rec);
	int		i;

	g_recError = 0;
	if (pHead == NULL) return FALSE;
	if (!RecordOpen(g_rec))
	{
		g_recError = TX_RECBAD;
		return FALSE;
	}
	for (i = 0; i < RecordGetNbPart(); i++)
	{
		if (RecordGetPart(i)->game != GAME_FIRST || HasFirstGame()) continue;
		RecordShut();
		g_recError = TX_RECFIRST;
		return FALSE;
	}

	KeepInfo();
	CoopSetProgress(TRUE); // the doors in memory are now those of the recording, see RecStop
	CoopKeepCheats(TRUE);
	m_pSound->StopMusic();
	g_bShow = TRUE;
	g_look = pHead->look[0];
	g_recSelf = pHead->self;
	WatchChoose(-1);
	g_part = -1;
	g_speedNb = 0;
	g_bStop = g_bEnd = g_bDrag = FALSE;
	g_bBar = FALSE;
	g_barPress = BAR_NONE;
	if (RecLevel(0))
	{
		RecBarShow();
		return TRUE;
	}
	g_recError = TX_RECBAD;
	RecStop();
	return TRUE;
}

// One of its levels begins, or begins again.

BOOL CEvent::RecLevel(int part)
{
	BOOL	bSame = (part == g_part);

	CoopClose();
	if (!bSame) m_pSound->StopMusic(); // otherwise it goes on
	g_part = part;
	if (RecordGetPart(part)->kind == RECORD_SOLO) return RecSolo(part, bSame);
	if (bSame) ReplayRewind();
	else if (!RecordLoad(part)) return FALSE;
	CoopReplay(RecordGetPart(part)->kind == RECORD_BATTLE);
	InitRandom(); // each time the same
	NetStep(); // the players and the level: see COOPEVENT_LEVEL
	if (m_phase != WM_PHASE_PLAY || !CoopIsPlaying()) return FALSE;
	NetStep(); // it begins
	if (CoopGetState() != COOP_PLAY) return FALSE;
	SetPace();
	m_keyPress = KEY_NONE;
	m_pDecor->KeyChange(KEY_NONE);
	m_pDecor->NotifFlush();
	if (g_bBar) DisableMouse(FALSE);
	return TRUE;
}

// The same for a level of one player, see solo.h. It doesn't come from the files of the game: all is in the recording.

BOOL CEvent::RecSolo(int part, BOOL bSame)
{
	const RecordPart*	pPart = RecordGetPart(part);

	if (bSame) m_pDecor->SoloRewind();
	else if (!RecordLoad(part)) return FALSE;
	ChooseGame(pPart->game);
	m_bMulti = FALSE;
	m_pDecor->SetMulti(FALSE);
	m_pDecor->SetTeam(0);
	m_bPrivate = (pPart->mission > COOP_CUSTOM);
	SetMission(m_bPrivate ? pPart->mission - COOP_CUSTOM : pPart->mission);
	m_phase = WM_PHASE_STOP; // it goes on from there, so nothing is read
	if (!ChangePhase(WM_PHASE_PLAY) || m_phase != WM_PHASE_PLAY) return FALSE;
	m_pDecor->SoloRewind();
	StepReset();
	SetPace();
	if (g_bBar) DisableMouse(FALSE);
	return TRUE;
}

// Everything is like before it.

void CEvent::RecStop()
{
	g_bShow = FALSE;
	WatchChoose(-1);
	DisableMouse(TRUE);
	StepReset();
	DemoCoopStop();
	SoloShut();
	CoopKeepCheats(FALSE);
	RecordShut();
	m_pSound->StopAllSounds();
	ReadInfo(m_gamer);
	ChangePhase(WM_PHASE_RECORDS);
}

// Goes on for one step without showing it.

void CEvent::RecStep()
{
	ReplayStep();
	StepSet(0, STEPONE);
	g_levelStep = (g_levelStep + 1) & 0x7fff;
	m_pDecor->PictureNext();
	m_pDecor->MoveStep();
}

// Goes to a moment of the line. What is before it is played without showing it. To go back, the level begins again.

void CEvent::RecSeek(int step)
{
	int		part, nb, from;

	step = min(max(step, 0), GetPartBegin(RecordGetNbPart()));
	part = GetPartAt(step);
	step += RecordGetPart(part)->first - GetPartBegin(part);

	g_bEnd = FALSE;
	from = (part == g_part) ? GetStep() : RecordGetPart(part)->first;
	nb = (step >= from) ? step - from : step - RecordGetPart(part)->first;
	if (nb > 20000) WaitMouse(TRUE);
	m_pSound->SetState(FALSE);
	m_pSound->StopAllSounds();
	if ((part != g_part || (step < from && !SoloIsOpen())) && !RecLevel(part))
	{
		m_pSound->SetState(TRUE);
		g_recError = TX_RECBAD;
		RecStop();
		return;
	}
	if (SoloIsOpen()) m_pDecor->SoloSeek(step);
	else if (g_moveClock != 0) // the rest of the step that has begun
	{
		StepSet(g_moveClock, STEPONE);
		m_pDecor->MoveStep();
	}
	while (GetStep() < step) RecStep();
	StepSet(0, STEPONE);
	StepReset();
	m_pSound->SetState(TRUE);
	if (nb > 20000) WaitMouse(FALSE);

	NoticeReset(TRUE);
	if (SoloIsOpen()) m_pDecor->SoloSounds(!SoloIsStopped());
	else m_pDecor->NotifFlush();
	TalkClear();
	if (SoloIsOpen() && step >= RecordGetPart(part)->last) g_bEnd = TRUE; // nothing comes any more
	SetPace();
	RecBarShow();
}

// The level that is shown has made a step, see DemoStep.

void CEvent::RecNext()
{
	if (GetStep() < RecordGetPart(g_part)->last || g_bEnd) return;
	StepReset();
	if (g_part + 1 < RecordGetNbPart())
	{
		if (RecLevel(g_part + 1)) return;
		g_recError = TX_RECBAD;
		RecStop();
		return;
	}
	g_bEnd = TRUE;
	SetPace();
	RecBarShow();
}

// From one level to another one. Back: at first to the beginning of this one.

void CEvent::RecSkip(int step)
{
	int		part = g_part + step;

	if (step < 0 && GetStep() - RecordGetPart(g_part)->first > 60) part = g_part;
	if (part >= RecordGetNbPart()) return;
	RecSeek(GetPartBegin(max(part, 0)));
}

void CEvent::RecPause()
{
	if (g_bEnd) // once more
	{
		g_bStop = FALSE;
		RecSeek(0);
		return;
	}
	g_bStop = !g_bStop;
	SetPace();
}

// The bar is there as long as the mouse moves, or nothing else does.

void CEvent::RecBarShow()
{
	g_barTime = GetTickCount();
	if (g_bBar) return;
	g_bBar = TRUE;
	DisableMouse(FALSE);
}

void CEvent::RecBarStep()
{
	// In the same level, the picture goes with the mouse. That is only possible as long as it doesn't take too much time.
	if (g_bDrag && g_dragStep != g_dragShown && GetPartAt(g_dragStep) == g_part && g_dragStep - GetPartBegin(g_part) < 5000)
	{
		g_dragShown = g_dragStep;
		RecSeek(g_dragStep);
	}
	if (g_bStop || g_bEnd || g_bDrag) RecBarShow();
	if (!g_bBar || GetTickCount() - g_barTime < BARTIME) return;
	g_bBar = FALSE;
	DisableMouse(TRUE);
}

// The players of this level, from left to right. Alone, there is nobody else to look at.

static int GetPlayers(int* pList)
{
	int		i, nb = 0;

	for (i = 0; i < MAXCOOP && !SoloIsOpen(); i++)
	{
		if (CoopIsPlayer(i)) pList[nb++] = i;
	}
	return (nb > 1) ? nb : 0;
}

// His place in this row, and his name as far as there is room for it.

static RECT GetPlayerRect(const int* pList, int nb, int index, char* pName)
{
	RECT	rect;
	POINT	pos = HudPos(BARLEFT, PLAYERTOP);
	int		most = (BARRIGHT - BARLEFT) / nb - DIMLIFEX - 3 * PLAYERSPACE, i;

	rect.right = pos.x;
	for (i = 0; i <= index; i++)
	{
		strcpy(pName, CoopGetName(pList[i]));
		while (pName[0] != 0 && GetTextWidth(pName, FONTLITTLE) > most) pName[strlen(pName) - 1] = 0;
		rect.left = rect.right;
		rect.right += DIMLIFEX + GetTextWidth(pName, FONTLITTLE) + 3 * PLAYERSPACE;
	}
	rect.top = pos.y;
	rect.bottom = pos.y + PLAYERBOTTOM - PLAYERTOP;
	return rect;
}

static void ChoosePlayer(int player)
{
	if (!WatchIsThere(player)) return;
	WatchChoose((player == g_recSelf) ? -1 : player);
	if (player == g_recSelf) WatchPlayer(player); // he may have looked at another one
	if (g_bStop || g_bEnd) g_pDecor->WatchJump();
}

int RecGetChoice()
{
	return (WatchGetPlayer() == g_recSelf || SoloIsOpen()) ? -1 : WatchGetPlayer();
}

static void NextPlayer(int step)
{
	int		list[MAXCOOP], nb = GetPlayers(list), now, i;

	for (now = 0; now < nb && list[now] != WatchGetPlayer(); now++);
	for (i = 1; i <= nb; i++)
	{
		if (!WatchIsThere(list[(now + (step + nb) * i) % nb])) continue;
		ChoosePlayer(list[(now + (step + nb) * i) % nb]);
		return;
	}
}

static int GetBarItem(POINT pos)
{
	POINT	left;
	RECT	rect;
	int		i, list[MAXCOOP], nb = GetPlayers(list);
	char	name[COOP_NAME + 1];

	pos = ViewToHud(pos);
	for (i = 0; i < nb; i++)
	{
		rect = GetPlayerRect(list, nb, i, name);
		if (PtInRect(&rect, pos)) return BAR_PLAYER + list[i];
	}
	for (i = 0; i <= BAR_CLOSE; i++)
	{
		left = HudPos(g_barX[i], BARBUTTONY);
		if (pos.x >= left.x && pos.x < left.x + DIMBUTTONX && pos.y >= left.y && pos.y < left.y + DIMBUTTONY) return i;
	}
	left = HudPos(LINELEFT, BARTOP);
	if (pos.x >= left.x - 6 && pos.x <= left.x + LINERIGHT - LINELEFT + 6 && pos.y >= left.y && pos.y < left.y + BARBOTTOM - BARTOP) return BAR_LINE;
	return BAR_NONE;
}

static int GetBarStep(POINT pos)
{
	int		x = ViewToHud(pos).x - HudPos(LINELEFT, LINEY).x;

	return (int)((double)GetPartBegin(RecordGetNbPart()) * min(max(x, 0), LINERIGHT - LINELEFT) / (LINERIGHT - LINELEFT));
}

void CEvent::RecBarUse(int item)
{
	switch (item)
	{
	case BAR_BACK:
		RecSkip(-1);
		break;
	case BAR_PLAY:
		RecPause();
		break;
	case BAR_FORWARD:
		RecSkip(1);
		break;
	case BAR_SPEED:
		g_speedNb = (g_speedNb + 1) % (sizeof(g_barSpeed) / sizeof(g_barSpeed[0]));
		SetPace();
		break;
	case BAR_VIDEO:
		RecVideoOpen(TRUE);
		break;
	case BAR_CLOSE:
		RecStop();
		break;
	default:
		if (item >= BAR_PLAYER) ChoosePlayer(item - BAR_PLAYER);
		break;
	}
}

// All that the player does now is for the bar, and nothing for the level.

BOOL CEvent::RecEvent(UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT	pos = ConvLongToPos(lParam);
	int		item;

	switch (message)
	{
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE)
		{
			RecStop();
			return TRUE;
		}
		RecBarShow();
		switch (wParam)
		{
		case VK_SPACE:
		case VK_PAUSE:
		case VK_RETURN:
			if (!(lParam & 0x40000000)) RecPause();
			break;
		case VK_LEFT:
		case VK_RIGHT:
			RecSeek(GetNow() + ((wParam == VK_LEFT) ? -BARJUMP : BARJUMP));
			break;
		case VK_TAB:
			NextPlayer((GetKeyState(VK_SHIFT) < 0) ? -1 : 1);
			break;
		case VK_PRIOR:
			RecSkip(-1);
			break;
		case VK_NEXT:
			RecSkip(1);
			break;
		case VK_HOME:
			RecSeek(0);
			break;
		case VK_UP:
		case VK_DOWN:
			g_speedNb = min(max(g_speedNb + ((wParam == VK_UP) ? 1 : -1), 0), (int)(sizeof(g_barSpeed) / sizeof(g_barSpeed[0])) - 1);
			SetPace();
			break;
		case VK_F5: // the same keys as in a game
		case VK_F6:
		case VK_F7:
		case VK_F8:
			g_speedNb = wParam - VK_F5;
			SetPace();
			break;
		}
		return TRUE;

	case WM_KEYUP:
	case WM_CHAR:
	case WM_RBUTTONUP:
	case WM_RBUTTONDOWN:
		return TRUE;

	case WM_MOUSEWHEEL:
		RecBarShow();
		RecSeek(GetNow() + (((short)HIWORD(wParam) > 0) ? -BARJUMP : BARJUMP));
		return TRUE;

	case WM_MOUSEMOVE:
		if (pos.x != g_barMouse.x || pos.y != g_barMouse.y) RecBarShow(); // Windows also sends it if it hasn't moved
		g_barMouse = pos;
		if (g_bDrag) g_dragStep = GetBarStep(pos);
		return FALSE;

	case WM_LBUTTONDOWN:
		if (!g_bBar)
		{
			RecBarShow();
			return TRUE;
		}
		RecBarShow();
		g_barMouse = pos;
		item = GetBarItem(pos);
		g_barPress = item;
		if (item == BAR_LINE)
		{
			g_bDrag = TRUE;
			g_dragStep = GetBarStep(pos);
			g_dragShown = -1;
			SetPace();
		}
		else if (item != BAR_NONE) m_pSound->PlayImage(SOUND_CLICK, POINT(LXIMAGE / 2, LYIMAGE / 2), -1);
		return TRUE;

	case WM_LBUTTONUP:
		item = g_barPress;
		g_barPress = BAR_NONE;
		if (g_bDrag)
		{
			g_bDrag = FALSE;
			RecSeek(GetBarStep(pos));
		}
		else if (item != BAR_NONE && item == GetBarItem(pos)) RecBarUse(item);
		return TRUE;
	}
	return FALSE;
}

static void DrawPlayers(CPixmap* pPixmap, int item)
{
	int		list[MAXCOOP], nb = GetPlayers(list), i;
	char	name[COOP_NAME + 1];
	RECT	rect, all;

	if (nb == 0) return;
	all = GetPlayerRect(list, nb, nb - 1, name);
	rect = GetPlayerRect(list, nb, 0, name);
	all.left = rect.left;
	pPixmap->DrawPanel(all, RGB(255, 210, 60), 224);
	for (i = 0; i < nb; i++)
	{
		rect = GetPlayerRect(list, nb, i, name);
		InflateRect(&rect, -3, -3);
		if (list[i] == WatchGetPlayer()) pPixmap->DrawPanel(rect, RGB(255, 255, 255), 256);
		else if (item == BAR_PLAYER + list[i] && WatchIsThere(list[i])) pPixmap->DrawPanel(rect, RGB(170, 150, 100), 256);
		if (!WatchIsThere(list[i])) pPixmap->SetInk(90); // out, or idle
		pPixmap->QuickIcon(GetBlupiChannel(CoopGetLook(list[i])), ICONLIFE, POINT(rect.left + PLAYERSPACE - 3 - ICONLIFEX, rect.top - ICONLIFEY));
		if (list[i] == WatchGetPlayer()) pPixmap->SetInk(256, RGB(255, 255, 255));
		DrawText(pPixmap, POINT(rect.left + 2 * PLAYERSPACE - 3 + DIMLIFEX, rect.top + 7), name, FONTLITTLE);
		pPixmap->SetInk(256);
	}
}

void CEvent::RecBarDraw()
{
	static const int	tip[] = { TX_RECBACK, TX_RECPAUSE, TX_RECFORWARD, TX_RECSPEED, TX_VIDEOMAKETIP, TX_RECCLOSE, TX_RECJUMP };
	const RecordPart*	pPart = RecordGetPart(g_part);
	char	text[200], time[40];
	POINT	pos;
	RECT	rect;
	int		i, item, now, icon, x;

	RecBarStep();
	if (!g_bBar)
	{
		if (g_speedNb == 0) return;
		sprintf(text, "x%d", g_barSpeed[g_speedNb]);
		DrawTextLeft(m_pPixmap, HudPos(LXIMAGE - 40, 10), text, FONTWHITE);
		return;
	}
	pos = HudPos(BARLEFT, BARTOP);
	SetRect(&rect, pos.x, pos.y, pos.x + BARRIGHT - BARLEFT, pos.y + BARBOTTOM - BARTOP);
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 224);

	item = GetBarItem(g_barMouse);
	DrawPlayers(m_pPixmap, item);
	for (i = 0; i <= BAR_CLOSE; i++)
	{
		pos = HudPos(g_barX[i], BARBUTTONY);
		m_pPixmap->DrawIcon(-1, CHBUTTON, (i != item) ? 0 : (g_barPress == i) ? 2 : 1, pos);
		if (i == BAR_SPEED)
		{
			sprintf(text, "x%d", g_barSpeed[g_speedNb]);
			DrawTextLeft(m_pPixmap, POINT(pos.x + (DIMBUTTONX - GetTextWidth(text)) / 2, pos.y + 12), text, FONTWHITE);
			continue;
		}
		icon = (i == BAR_BACK) ? IC_BT_LEVELBACK : (i == BAR_FORWARD) ? IC_BT_LEVELNEXT : (i == BAR_VIDEO) ? IC_BT_VIDEO : (i == BAR_CLOSE) ? IC_BT_CANCEL2 : (g_bStop || g_bEnd) ? IC_BT_RECPLAY : IC_BT_RECPAUSE;
		m_pPixmap->DrawIcon(-1, CHBUTTON, icon + 6, pos);
	}

	// The line: what is over, where the levels begin, and the place.
	now = g_bDrag ? g_dragStep : GetNow();
	pos = HudPos(0, LINEY);
	SetRect(&rect, pos.x + LINELEFT, pos.y - 3, pos.x + LINERIGHT, pos.y + 3);
	m_pPixmap->DrawCell(rect, RGB(90, 80, 60));
	rect.right = pos.x + GetLineX(now);
	if (rect.right > rect.left) m_pPixmap->DrawCell(rect, RGB(255, 210, 60));
	for (i = 1; i < RecordGetNbPart(); i++)
	{
		x = pos.x + GetLineX(GetPartBegin(i));
		SetRect(&rect, x, pos.y - 6, x + 1, pos.y + 6);
		m_pPixmap->DrawCell(rect, RGB(255, 255, 255));
	}
	x = pos.x + GetLineX(now);
	SetRect(&rect, x - 3, pos.y - 8, x + 3, pos.y + 8);
	m_pPixmap->DrawCell(rect, RGB(255, 255, 255));

	GetTimeText(now, time);
	strcpy(text, time);
	GetTimeText(GetPartBegin(RecordGetNbPart()), time);
	strcat(text, " / ");
	strcat(text, time);
	DrawText(m_pPixmap, HudPos(LINERIGHT - GetTextWidth(text, FONTLITTLE), BARTOP + 6), text, FONTLITTLE);
	x = GetTextWidth(text, FONTLITTLE);
	if (item == BAR_PLAY && (g_bStop || g_bEnd)) LoadString(TX_RECPLAY, text, 100);
	else if (item >= BAR_PLAYER) LoadString(TX_RECPLAYER, text, 100);
	else if (item != BAR_NONE) LoadString(tip[item], text, 100);
	else
	{
		if (g_bDrag) pPart = RecordGetPart(GetPartAt(now));
		GetLevelText(pPart->mission, pPart->kind, pPart->title, text);
	}
	while (text[0] != 0 && GetTextWidth(text, FONTLITTLE) > LINERIGHT - LINELEFT - x - 12) text[strlen(text) - 1] = 0;
	DrawText(m_pPixmap, HudPos(LINELEFT, BARTOP + 6), text, FONTLITTLE);
}
