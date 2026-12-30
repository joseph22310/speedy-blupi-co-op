// BuildCheck.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildcheck.h"
#include "buildside.h"
#include "def.h"
#include "event.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"

// Not in the original: the window with what could be wrong in the level (see buildside.h). A click on one of them shows the place.
//
// If the level isn't very large, the list is always as new as the level: it is made again a moment after each change. Otherwise
// there is a button for it.

#define ROWDY			44
#define PICTUREDIM		34
#define CHECKTIME		1500		// ms: longest time for the ways of Blupi
#define CHECKFAST		60			// ms: if it takes longer, he must ask for it
#define CHECKWAIT		400
#define BUTTONDY		16

static std::vector<LevelProblem>	g_list;
static int			g_change = -1;		// CDecor::UndoGetChange when it was made
static int			g_seen = -1;		// and now
static DWORD		g_since;
static int			g_time = 0;			// how long it took
static int			g_now = -1;			// this one has been shown

void CEvent::CheckMake()
{
	LevelProblem	now;
	DWORD			begin = GetTickCount();
	size_t			i;

	if ( g_now >= 0 && g_now < (int)g_list.size() )  now = g_list[g_now];
	else                                             g_now = -1;
	LevelCheck(m_pDecor, &g_list, CHECKTIME);
	g_time   = GetTickCount()-begin;
	g_change = m_pDecor->UndoGetChange();
	for ( i=0 ; i<g_list.size() && g_now!=-1 && (g_list[i].text != now.text || !EqualRect(&g_list[i].area, &now.area)) ; i++ );
	if ( g_now != -1 )  g_now = (i < g_list.size()) ? (int)i : -1;
}

// For each picture. Returns TRUE if there is another list.

BOOL CEvent::CheckStep(BOOL bOpen)
{
	int		change = m_pDecor->UndoGetChange();

	if ( bOpen )  g_now = -1;
	if ( change != g_seen )
	{
		g_seen  = change;
		g_since = GetTickCount();
	}
	if ( !bOpen && (change == g_change || g_time > CHECKFAST) )  return FALSE;
	if ( !bOpen && (GetTickCount()-g_since < CHECKWAIT || g_build.drag != DRAG_NONE || m_bMousePress || m_pDecor->BuildIsLift()) )  return FALSE;
	CheckMake();
	return TRUE;
}

void CEvent::CheckPlace(SideLook* pLook)
{
	pLook->name   = TX_TOOLCHECK;
	pLook->nbRow  = g_list.size();
	pLook->dyRow  = ROWDY;
	pLook->dyFoot = 2*DIMLITTLEY+6+BUTTONDY+4;
	pLook->empty  = TX_CHECKNONE;
}

void CEvent::CheckPress(int what, int value)
{
	const RECT*	pArea;

	if ( what == HIT_AGAIN )
	{
		CheckMake();
		SideRefresh();
		return;
	}
	if ( what != HIT_ROW || value >= (int)g_list.size() )  return;
	g_now = value;
	pArea = &g_list[value].area;
	if ( IsRectEmpty(pArea) )  return;
	JumpShow(*pArea);
}

void CEvent::CheckDrawRow(int row, RECT rect)
{
	const LevelProblem*	pProblem = &g_list[row];
	char	text[200], res[200];
	RECT	picture = RECT(rect.left+4, rect.top+(rect.bottom-rect.top-PICTUREDIM)/2, rect.left+4+PICTUREDIM, rect.top+(rect.bottom-rect.top+PICTUREDIM)/2);
	int		name = (pProblem->menu > 0) ? ItemsGetName(pProblem->menu, pProblem->index, TRUE) : 0, left = picture.right+6;

	SideDrawRow(m_pPixmap, row, rect, row == g_now);
	if ( pProblem->channel != -1 )  m_pPixmap->PaintSmall(pProblem->channel, pProblem->icon, picture, pProblem->paint, 0);
	else                            left = rect.left+6;
	LoadString((name != 0) ? name : (pProblem->text == TX_CHECKSTUCK) ? TX_CHECKEND : (pProblem->text == TX_CHECKLARGE) ? TX_CHECKWAYS : TX_CHECKBLOCK, text, sizeof(text));
	SideDrawFit(m_pPixmap, POINT(left, rect.top), text, rect.right-left-4, FONTWHITE);
	LoadString(pProblem->text, res, sizeof(res));
	sprintf(text, res, pProblem->value, pProblem->value2);
	SideDrawLines(m_pPixmap, RECT(left, rect.top+15, rect.right-4, rect.bottom), text, FONTLITTLE, 2);
}

void CEvent::CheckDraw(RECT foot)
{
	char	text[200];
	RECT	rect = RECT(foot.left, foot.bottom-BUTTONDY, foot.right, foot.bottom);

	LoadString((g_change == g_seen) ? TX_CHECKFOOT : TX_CHECKOLD, text, sizeof(text));
	SideDrawLines(m_pPixmap, RECT(foot.left, foot.top+4, foot.right, foot.bottom), text, FONTLITTLE, 2);
	SideAddHit(HIT_AGAIN, 0, rect);
	SideDrawButton(m_pPixmap, HIT_AGAIN, 0, rect, g_change != g_seen);
	LoadString(TX_CHECKAGAIN, text, sizeof(text));
	BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, rect.top+1, text, FONTLITTLE);
}
