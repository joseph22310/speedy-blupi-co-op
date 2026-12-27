// EvBest.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "game.h"
#include "ghost.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "settings.h"
#include "text.h"

// Not in the original: the page with the best times of the levels (WM_PHASE_BEST), and the switch for the race. See ghost.h.

void FitText(char* pText, int width);	// evcoop.cpp
int DrawBig(CPixmap* pPixmap, POINT pos, int text, int width);	// evrecord.cpp, like the next one
void GetLevelText(int mission, int kind, const char* pTitle, char* pText);

#define BESTROWS		15			// in each of the two columns
#define BESTROWY		17
#define BESTTOP			72
#define BESTLEFT		58
#define BESTRIGHT		356
#define BESTWIDTH		236
#define BESTNAME		112			// where the name of the player begins

static int	g_nbBest = 0;
static int	g_bestPage = 0;

static BOOL IsOwn(int index)
{
	return BestGet(index)->mission > COOP_CUSTOM;
}

// The levels of each game are below its name, and then the player's own ones. A name is never the last line of a column.
// Draws this page (or nothing, if pPixmap is NULL) and returns how many there are.

static int DrawList(CPixmap* pPixmap, int page)
{
	const GhostHead*	pHead;
	char	text[200], time[40];
	POINT	pos;
	int		i, line = 0;
	BOOL	bTitle;

	for (i = 0; i < g_nbBest; i++)
	{
		pHead = BestGet(i);
		bTitle = (i == 0 || IsOwn(i) != IsOwn(i - 1) || (!IsOwn(i) && pHead->game != BestGet(i - 1)->game));
		if (bTitle && line % BESTROWS != 0) line++;
		if (bTitle && line % BESTROWS == BESTROWS - 1) line++;
		if (bTitle)
		{
			if (pPixmap != NULL && line / (2 * BESTROWS) == page)
			{
				pos = POINT((line / BESTROWS % 2 == 0) ? BESTLEFT : BESTRIGHT, BESTTOP + line % BESTROWS * BESTROWY);
				LoadString(IsOwn(i) ? TX_BESTOWN : (pHead->game == GAME_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, text, 100);
				DrawTextLeft(pPixmap, pos, text, FONTGOLD);
			}
			line++;
		}
		if (pPixmap != NULL && line / (2 * BESTROWS) == page)
		{
			pos = POINT((line / BESTROWS % 2 == 0) ? BESTLEFT : BESTRIGHT, BESTTOP + line % BESTROWS * BESTROWY);
			GetLevelText(pHead->mission, RECORD_SOLO, pHead->title, text);
			FitText(text, BESTNAME - 8);
			DrawTextLeft(pPixmap, pos, text, FONTWHITE);
			RaceGetTime(pHead->steps, time);
			DrawTextLeft(pPixmap, POINT(pos.x + BESTWIDTH - GetTextWidth(time), pos.y), time, FONTGOLD);
			strcpy(text, pHead->name);
			FitText(text, BESTWIDTH - BESTNAME - GetTextWidth(time) - 8);
			DrawTextLeft(pPixmap, POINT(pos.x + BESTNAME, pos.y), text, FONTWHITE);
		}
		line++;
	}
	return max((line + 2 * BESTROWS - 1) / (2 * BESTROWS), 1);
}

void CEvent::BestInit()
{
	g_nbBest = BestFind();
	g_bestPage = 0;
	BestPage(0);
	SetState(WM_BUTTON3, RaceIsOn());
}

void CEvent::BestPage(int step)
{
	int		nb = DrawList(NULL, 0);

	g_bestPage = min(max(g_bestPage + step, 0), nb - 1);
	SetHide(WM_BUTTON1, nb == 1);
	SetHide(WM_BUTTON2, nb == 1);
	SetEnable(WM_BUTTON1, g_bestPage > 0);
	SetEnable(WM_BUTTON2, g_bestPage < nb - 1);
}

void CEvent::BestButton(int message)
{
	if (message == WM_BUTTON1) BestPage(-1);
	if (message == WM_BUTTON2) BestPage(1);
	if (message == WM_BUTTON3) RaceSwitch(WM_BUTTON3);
}

BOOL CEvent::BestKey(WPARAM wParam)
{
	if (wParam == VK_PRIOR || wParam == VK_LEFT || wParam == VK_UP) BestPage(-1);
	else if (wParam == VK_NEXT || wParam == VK_RIGHT || wParam == VK_DOWN) BestPage(1);
	else if (wParam == VK_RETURN) ChangePhase(WM_PHASE_RECORDS);
	else return FALSE;
	return TRUE;
}

void CEvent::BestDraw()
{
	char	text[200];

	LoadString(TX_BESTTIMES, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	if (g_nbBest == 0) DrawBig(m_pPixmap, POINT(BESTLEFT, BESTTOP + 4), TX_BESTNONE, BESTWIDTH);
	else DrawList(m_pPixmap, g_bestPage);
	LoadString(TX_RACE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(56, 414), text, FONTWHITE);
	LoadString(RaceIsOn() ? TX_SETON : TX_SETOFF, text, 100);
	DrawTextLeft(m_pPixmap, POINT(56, 430), text, FONTGOLD);
}

// The switch is on this page and in the pause menu.

void CEvent::RaceSwitch(int button)
{
	SetSetting(SET_RACE, !RaceIsOn());
	SetState(button, RaceIsOn());
}

// In the pause menu of a game for one player. Below it, the best time of the level.

void CEvent::RaceMenu()
{
	SetHide(WM_BUTTON2, m_bMulti || CoopIsOn());
	SetState(WM_BUTTON2, RaceIsOn());
}

void CEvent::RaceMenuDraw()
{
	char	text[40];

	if (RaceGetBest() == 0 || m_bMulti || CoopIsOn()) return;
	RaceGetTime(RaceGetBest(), text);
	DrawTextLeft(m_pPixmap, POINT(RACEMENUX + DIMBUTTONX / 2 - GetTextWidth(text) / 2, RACEMENUY + DIMBUTTONY + 4), text, FONTGOLD);
}
