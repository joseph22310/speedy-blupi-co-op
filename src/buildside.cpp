// BuildSide.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildtour.h"
#include "buildview.h"
#include "def.h"
#include "event.h"
#include "joint.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// See buildside.h. While a menu or a panel is open, the window isn't there: they need the room, and it is only for a moment.

#define SIDETOP			4
#define SIDEABOVE		6			// from the buttons
#define HEADDY			19			// its name
#define CLOSEDIM		14
#define BARDX			7			// the bar at the right shows which rows can be seen
#define BARGAP			3
#define MAXHIT			100
#define TIPDY			18

static int		g_side = SIDE_NONE;
static SideLook	g_look = { 0 };
static RECT		g_rect = { 0, 0, 0, 0 };
static int		g_first = 0;		// this row is at the top
static int		g_nbShown = 1;
static SideHit	g_hit[MAXHIT];
static int		g_nbHit = 0;
static SideHit	g_over = { HIT_NONE };
static BOOL		g_bBar = FALSE;		// the player moves the bar
static RECT		g_bar;
static int		g_wheel = 0;
static BOOL		g_bRefresh = TRUE;
static BOOL		g_bOpen = FALSE;	// it has just been opened

int SideGet()
{
	return g_side;
}

void SideOpen(int list)
{
	if ( list != g_side )  g_first = 0;
	g_side = list;
	g_over.what = HIT_NONE;
	g_bBar = FALSE;
	g_bRefresh = TRUE;
	g_bOpen    = TRUE;
	SetRectEmpty(&g_rect);
}

void SideRefresh()
{
	g_bRefresh = TRUE;
}

int SideGetFirst()
{
	return g_first;
}

void SideSetFirst(int first)
{
	g_first = first;		// SidePlace knows how far it can go
}

RECT SideGetRect()
{
	return g_rect;
}

static BOOL IsShown()
{
	return g_side != SIDE_NONE && g_build.panel == PANEL_NONE && !IsRectEmpty(&g_rect);
}

BOOL SideHasMouse(POINT pos)
{
	return IsShown() && PtInRect(&g_rect, ViewToTools(pos));
}

BOOL SideIsOver(int what, int value)
{
	return g_over.what == what && g_over.value == value;
}

/////////////////////////////////////////////////////////////////////////////
// What can be pressed is told while it is drawn. The last one is above the others.

void SideAddHit(int what, int value, RECT rect, int tip)
{
	if ( g_nbHit == MAXHIT )  return;
	g_hit[g_nbHit].what  = what;
	g_hit[g_nbHit].value = value;
	g_hit[g_nbHit].rect  = rect;
	g_hit[g_nbHit].tip   = tip;
	g_nbHit ++;
}

static SideHit GetHit(POINT pos)
{
	SideHit	none = { HIT_NONE };
	int		i;

	for ( i=g_nbHit-1 ; i>=0 && !PtInRect(&g_hit[i].rect, pos) ; i-- );
	return (i >= 0) ? g_hit[i] : none;
}

BOOL SideGetSpot(int spot, int value, POINT* pPos)
{
	int		i;

	if ( spot != SPOT_SIDE || !IsShown() )  return FALSE;
	for ( i=0 ; i<g_nbHit && g_hit[i].what*100+g_hit[i].value != value ; i++ );
	if ( i == g_nbHit )  return FALSE;
	*pPos = ViewToHud(ToolsToView(POINT((g_hit[i].rect.left+g_hit[i].rect.right)/2, (g_hit[i].rect.top+g_hit[i].rect.bottom)/2)));
	return TRUE;
}

static void ScrollTo(int first)
{
	g_first = max(min(first, g_look.nbRow-g_nbShown), 0);
}

static void MoveBar(int y)
{
	int		room = g_bar.bottom-g_bar.top;

	if ( room > 0 )  ScrollTo((y-g_bar.top)*g_look.nbRow/room-g_nbShown/2);
}

/////////////////////////////////////////////////////////////////////////////
// How it is drawn

void SideDrawRow(CPixmap* pPixmap, int row, RECT rect, BOOL bNow)
{
	BOOL	bOver = SideIsOver(HIT_ROW, row);

	pPixmap->FillPart(rect, (bOver || bNow) ? COLOREDGE : RGB(92, 84, 68));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, bOver ? COLOROVER : bNow ? COLORROWNOW : COLORROW);
}

void SideDrawButton(CPixmap* pPixmap, int what, int value, RECT rect, BOOL bOn)
{
	BOOL	bOver = SideIsOver(what, value);

	pPixmap->FillPart(rect, bOver ? RGB(255, 255, 255) : COLOREDGE);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, bOver ? RGB(120, 106, 78) : bOn ? RGB(110, 80, 30) : RGB(40, 36, 30));
}

int SideDrawLines(CPixmap* pPixmap, RECT rect, const char* pText, int font, int max)
{
	char	line[100];
	int		i;

	for ( i=0 ; i<max && *pText!=0 ; i++ )
	{
		pText = GetTextLine(pText, line, rect.right-rect.left, font);
		DrawText(pPixmap, POINT(rect.left, rect.top+i*DIMLITTLEY), line, font);
	}
	return i;
}

// Only as much of it as there is room for

void SideDrawFit(CPixmap* pPixmap, POINT pos, char* pText, int width, int font)
{
	int		lg = strlen(pText);

	while ( lg > 3 && GetTextWidth(pText, font) > width )  strcpy(pText+(--lg)-2, "..");
	DrawText(pPixmap, pos, pText, font);
}

/////////////////////////////////////////////////////////////////////////////
// The window

BOOL CEvent::SideIsPossible(int list)
{
	return m_phase == WM_PHASE_BUILD && !(list == SIDE_VERSIONS && JointIsHere()) && !(list == SIDE_HUB && !BuildHasLatest());
}

// The buttons and the keys: they open it, or close it.

void CEvent::SideTurn(int list)
{
	if ( !SideIsPossible(list) )
	{
		ShowNote(TX_NOTJOINT);
		return;
	}
	SideOpen((g_side == list) ? SIDE_NONE : list);
	BuildShow();
}

void CEvent::SidePlace()
{
	int		x = GetButtonPos(GetButtonIndex(WM_PHASE_INFO)).x+DIMBUTTONX+2-SIDEDX, top = CornerIsOn() ? CornerGetBottom()+SIDETOP : SIDETOP, bottom, room, nb;

	if ( g_side == SIDE_CHECK && CheckStep(g_bOpen) )  g_bRefresh = TRUE;
	if ( g_side == SIDE_COUNT && CountStep(g_bOpen) )  g_bRefresh = TRUE;
	if ( g_side == SIDE_HUB && HubStepList(g_bOpen) )  g_bRefresh = TRUE;
	g_bOpen = FALSE;
	if ( g_bRefresh )
	{
		g_bRefresh = FALSE;
		ZeroMemory(&g_look, sizeof(g_look));
		if ( g_side == SIDE_VERSIONS )  VersionsPlace(&g_look, m_pDecor->GetLevelNumber());
		if ( g_side == SIDE_CHECK )     CheckPlace(&g_look);
		if ( g_side == SIDE_COUNT )     CountPlace(&g_look);
		if ( g_side == SIDE_LAYERS )    LayersPlace(&g_look);
		if ( g_side == SIDE_HUB )       HubListPlace(&g_look);
	}
	bottom = min(GetButtonPos(GetButtonIndex(WM_BUILDUNDO)).y-SIDEABOVE, (int)(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom())-2);
	room   = bottom-top-2*SIDEEDGE-HEADDY-g_look.dyHead-g_look.dyFoot;
	g_nbShown = max(room/max(g_look.dyRow, 1), 1);
	nb     = (g_look.nbRow == 0) ? 0 : min(g_look.nbRow, g_nbShown)*g_look.dyRow;
	if ( g_look.nbRow == 0 )  nb = (g_look.empty != 0) ? 6*DIMLITTLEY+4 : 0;
	g_rect = RECT(x, top, x+SIDEDX, top+2*SIDEEDGE+HEADDY+g_look.dyHead+nb+g_look.dyFoot);
	ScrollTo(g_first);
}

void CEvent::SidePress(const SideHit& hit, BOOL bRight)
{
	const LevelVersion*	pVersion;
	char		text[100];

	if ( hit.what == HIT_NONE || hit.what == HIT_WINDOW )  return;
	if ( hit.what == HIT_BAR )
	{
		if ( bRight )  return;
		g_bBar = TRUE;
		MoveBar(ViewToTools(g_build.mouse).y);
		return;
	}
	BuildClick();
	if ( hit.what == HIT_CLOSE )
	{
		SideOpen(SIDE_NONE);
		BuildShow();
		return;
	}
	if ( g_side == SIDE_CHECK && !bRight )  CheckPress(hit.what, hit.value);
	if ( g_side == SIDE_COUNT )             CountPress(hit.what, hit.value, bRight);
	if ( g_side == SIDE_LAYERS && !bRight ) LayersPress(hit.what, hit.value);
	if ( g_side == SIDE_HUB && !bRight )    HubListPress(hit.what, hit.value);
	if ( g_side == SIDE_VERSIONS && hit.what == HIT_ROW && !bRight )
	{
		pVersion = VersionsGet(hit.value);
		if ( pVersion == NULL )  return;
		VersionGetText(pVersion, text);
		if ( BuildTakeVersion(pVersion) )  ShowNoteName(TX_VERSIONBACK, text);
		else                               ShowNote(TX_VERSIONBAD);
		SideRefresh();
	}
}

// Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::SideMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN), bIn;

	if ( HubMouse(message, pos, fwKeys) || NpcEditMouse(message, pos, fwKeys) || PileMouse(message, pos, fwKeys) || ViewMouse(message, pos, fwKeys) )  return TRUE;
	if ( m_phase != WM_PHASE_BUILD || g_build.drag != DRAG_NONE )  return FALSE;
	bIn = SideHasMouse(pos);
	if ( !(fwKeys & MK_LBUTTON) || !IsShown() )  g_bBar = FALSE;
	if ( !bIn && !g_bBar )
	{
		g_over.what = HIT_NONE;
		return FALSE;
	}
	if ( !bDown && message != WM_MOUSEMOVE )  return FALSE;
	if ( message == WM_MOUSEMOVE && (fwKeys & (MK_LBUTTON|MK_RBUTTON)) && !g_bBar && !m_pDecor->BuildIsLift() )		// something that has begun in the level
	{
		g_over.what = HIT_NONE;
	}
	g_build.mouse = pos;
	g_over = GetHit(ViewToTools(pos));
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildNoButton();
	BoxUpdate(FALSE);
	if ( bDown )
	{
		BuildIgnore();
		if ( message != WM_MBUTTONDOWN )  SidePress(g_over, message == WM_RBUTTONDOWN);
	}
	else if ( g_bBar )  MoveBar(ViewToTools(pos).y);
	return TRUE;
}

BOOL CEvent::SideWheel(int turn)
{
	int		way;

	if ( m_phase != WM_PHASE_BUILD || !SideHasMouse(g_build.mouse) )  return FALSE;
	g_wheel += turn;
	while ( abs(g_wheel) >= WHEEL_DELTA )
	{
		way = (g_wheel > 0) ? 1 : -1;
		g_wheel -= way*WHEEL_DELTA;
		ScrollTo(g_first-way);
	}
	return TRUE;
}

// While the tutorial shows everything, the window of the player isn't there.

void SideTour(int what)
{
	static int	list = SIDE_NONE, first = 0;

	if ( what == TOUR_KEEP )
	{
		list  = g_side;
		first = g_first;
	}
	LayersTour(what);
	SideOpen((what == TOUR_BACK) ? list : SIDE_NONE);
	if ( what == TOUR_BACK )  g_first = first;
}

void CEvent::SideDraw()
{
	char	text[300];
	RECT	rect, head, foot, bar;
	int		i, y, width, nb;

	if ( g_side == SIDE_NONE )  return;
	if ( !SideIsPossible(g_side) )
	{
		SideOpen(SIDE_NONE);
		return;
	}
	SidePlace();
	m_pPixmap->ToolsBegin();
	g_nbHit = 0;
	SideAddHit(HIT_WINDOW, 0, g_rect);
	m_pPixmap->HudCut(g_rect);
	m_pPixmap->DrawPanel(g_rect, COLOREDGE, 250);
	LoadString(g_look.name, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+SIDEEDGE+2, g_rect.top+SIDEEDGE-1), text, FONTGOLD);
	rect = RECT(g_rect.right-SIDEEDGE-CLOSEDIM, g_rect.top+SIDEEDGE, g_rect.right-SIDEEDGE, g_rect.top+SIDEEDGE+CLOSEDIM);
	SideAddHit(HIT_CLOSE, 0, rect);
	m_pPixmap->FillPart(rect, SideIsOver(HIT_CLOSE, 0) ? RGB(230, 60, 40) : RGB(120, 56, 46));
	m_pPixmap->DrawCross(rect);

	head = RECT(g_rect.left+SIDEEDGE, g_rect.top+SIDEEDGE+HEADDY, g_rect.right-SIDEEDGE, g_rect.top+SIDEEDGE+HEADDY+g_look.dyHead);
	foot = RECT(head.left, g_rect.bottom-SIDEEDGE-g_look.dyFoot, head.right, g_rect.bottom-SIDEEDGE);
	rect = RECT(head.left, head.bottom, head.right, foot.top);
	if ( g_look.nbRow == 0 && g_look.empty != 0 )
	{
		LoadString(g_look.empty, text, sizeof(text));
		SideDrawLines(m_pPixmap, RECT(rect.left+2, rect.top+4, rect.right-2, rect.bottom), text, FONTLITTLE, 6);
	}
	nb = min(g_look.nbRow-g_first, g_nbShown);
	if ( g_look.nbRow > g_nbShown )
	{
		g_bar = RECT(rect.right-BARDX, rect.top, rect.right, rect.top+nb*g_look.dyRow-2);
		width = g_bar.bottom-g_bar.top;
		y     = max(width*g_nbShown/g_look.nbRow, 12);
		bar   = g_bar;
		bar.top   += (width-y)*g_first/max(g_look.nbRow-g_nbShown, 1);
		bar.bottom = bar.top+y;
		SideAddHit(HIT_BAR, 0, RECT(g_bar.left-BARGAP, g_bar.top, g_bar.right+BARGAP, g_bar.bottom));
		m_pPixmap->FillPart(g_bar, RGB(40, 36, 30));
		m_pPixmap->FillPart(bar, (g_bBar || SideIsOver(HIT_BAR, 0)) ? RGB(255, 255, 255) : COLOREDGE);
		rect.right -= BARDX+BARGAP;
	}
	for ( i=0 ; i<nb ; i++ )
	{
		y = rect.top+i*g_look.dyRow;
		SideAddHit(HIT_ROW, g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
		if ( g_side == SIDE_VERSIONS )  VersionsDrawRow(m_pPixmap, g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
		if ( g_side == SIDE_CHECK )     CheckDrawRow(g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
		if ( g_side == SIDE_COUNT )     CountDrawRow(g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
		if ( g_side == SIDE_HUB )       HubListDrawRow(g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
		if ( g_side == SIDE_LAYERS )    LayersDrawRow(g_first+i, RECT(rect.left, y, rect.right, y+g_look.dyRow-2));
	}
	if ( g_side == SIDE_VERSIONS )  VersionsDraw(m_pPixmap, m_pDecor, head, foot);
	if ( g_side == SIDE_CHECK )     CheckDraw(foot);
	if ( g_side == SIDE_COUNT )     CountDraw(foot);
	if ( g_side == SIDE_LAYERS )    LayersDraw(foot);
	if ( g_side == SIDE_HUB )       HubListDraw(head, foot);
	if ( g_side == SIDE_HUB )       HubDragDraw();
	m_pPixmap->ToolsEnd();
}

// What the mouse is on

int SideGetOver(int what)
{
	return (IsShown() && g_over.what == what) ? g_over.value : -1;
}
