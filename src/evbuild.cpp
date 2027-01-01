// EvBuild.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "def.h"
#include "aihelp.h"
#include "buildbox.h"
#include "buildnpc.h"
#include "buildside.h"
#include "buildview.h"
#include "cheats.h"
#include "custom.h"
#include "event.h"
#include "hub.h"
#include "joint.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "text.h"
#include "screen.h"
#include "view.h"

// Not in the original: the mouse, the keys and the buttons of what makes the editor easier (see build.h).
//
// - The middle button picks the item that is under the mouse, or moves the level. The space bar and the left button do the
//   same. The wheel scrolls.
// - With Shift, the mouse fills a rectangle. TOOL_FILL fills everything that is connected: see buildfill.cpp. With the lifts, it moves the ends of their ways.
// - A selected area can be moved, copied, mirrored, emptied or kept as a piece (data\piece001.blp...).
// - The map, the pieces and the help are panels above the level. They are in the layer of the counters, so they always have
//   the same size.

#define NBRECENT		8
#define MENULIFT		6			// WM_DECOR7: what moves
#define MENUPLACE		10			// WM_DECOR11: the goal and the start places
#define WHEELWAY		96			// for a notch of the wheel, in pixels
#define CLICKWAY		(5*GetToolsZoom())	// the mouse has not moved if it is less than this
#define LIFTWAY			(20*GetToolsZoom())	// the same for the way of a new lift
#define NBLIFTITEM		4			// the first ones of MENULIFT: usual lifts
#define KEYREPEAT		0x40000000
#define CHEATPAUSE		1200		// between two letters of a cheat (ms). After it, the next one is a key of the editor

struct Recent
{
	BOOL	bUsed;
	int		menu;
	int		index;			// for CDecor::PlaceDecor1...
	int		time;
};

static Recent		g_recent[NBRECENT];
static int			g_recentTime = 0;

static BuildPiece	g_clip;					// what has been copied
static BuildPiece	g_move;					// what is being moved
static BuildPiece	g_part;					// for a moment
static BOOL			g_bSpace = FALSE;		// is the space bar pressed?
static int			g_dragKey;				// the button of the mouse for g_build.drag (MK_LBUTTON...)
static POINT		g_dragPos;				// where it was pressed
static POINT		g_dragLast;
static BOOL			g_bHadArea;
static int			g_dragKeys;				// Ctrl, when it was pressed
static BOOL			g_bIgnore = FALSE;		// this click doesn't change the level
static int			g_held = 0;				// the buttons of the mouse that he has pressed here and not released yet (MK_LBUTTON...)
static POINT		g_placed;				// while the button is pressed: here is the last item that it has placed
static POINT		g_erased;				// and here it has deleted one (a cell)
static POINT		g_goal = { -1, -1 };	// the goal that it has placed is here
static int			g_wheel = 0;
static BOOL			g_bHideTools = FALSE;	// the buttons at the lower right are out of the way (the key H)

// The panels, in the 640 x 480 pixels of the original screen

static const RECT	table_panel[] =
{
	{ 0, 0, 0, 0 },
	{ 100, 28, 540, 458 },		// map
	{ 60, 28, 540, 458 },		// pieces
	{ 60, 28, 636, 446 },		// help
	{ 0, 0, 0, 0 },				// items: see builditem.cpp
	{ 68, 28, 540, 396 },		// AI helper
	{ 0, 0, 0, 0 },				// looks: see buildlook.cpp
	{ 0, 0, 0, 0 },				// tools, options, lining up and pictures: see buildtool.cpp
	{ 0, 0, 0, 0 },
	{ 0, 0, 0, 0 },
	{ 0, 0, 0, 0 },
};

#define MAPLEFT			120
#define MAPTOP			36
#define MAPDIM			400
#define MAPTIME			500			// how often it is drawn again (ms)
#define MAPTIMELARGE	3000		// the same for a large level

#define NBSHOWN			8			// pieces on a page
#define SHOWNX			4
#define TILELEFT		68
#define TILETOP			56
#define TILEDX			116
#define TILEDY			178
#define THUMBDX			104
#define THUMBDY			164
#define CROSSDIM		22

static BuildPiece	g_map;
static DWORD		g_mapTime;
static double		g_mapCell;
static POINT		g_panelMouse = { -1, -1 };	// in these pixels
static int			g_list[MAXPIECE];
static int			g_nbList = 0;
static int			g_page = 0;
static POINT		g_shownDim[NBSHOWN];
static int			g_delete = -1;				// press again to delete this one

BOOL BuildIsPanel()
{
	return g_build.panel != PANEL_NONE || BoxIsOpen();
}

POINT BuildGetMouse()
{
	return g_build.mouse;
}

static POINT GetPanelOrigin()
{
	POINT	dim = IsHud() ? GetHudDim() : g_viewDim;

	return POINT((dim.x-LXIMAGE)/2, (dim.y-LYIMAGE)/2);
}

static POINT GetPanelPos(POINT pos)
{
	if ( IsHud() )  pos = ViewToHud(pos);
	return pos-GetPanelOrigin();
}

static BOOL IsInRect(RECT rect, POINT pos)
{
	return pos.x >= rect.left && pos.x < rect.right && pos.y >= rect.top && pos.y < rect.bottom;
}

static BOOL IsSameCel(POINT a, POINT b)
{
	return a.x == b.x && a.y == b.y;
}

/////////////////////////////////////////////////////////////////////////////
// The editor appears, or another page

void CEvent::BuildInit()
{
	g_build.tool  = TOOL_ITEM;
	g_build.drag  = DRAG_NONE;
	g_build.panel = PANEL_NONE;
	g_build.bArea = FALSE;
	g_build.bFull = FALSE;
	g_build.mouse = m_oldMousePos;
	g_bSpace  = FALSE;
	g_bIgnore = FALSE;
	g_held    = 0;
	g_wheel   = 0;
	ViewReset();
	PileClose();
	BoxClose();
	PencilLeave();
	HubPickEnd();
	HubBegin();
}

// The player has come here. If he has hidden the buttons the last time, he sees how to get them back.

void CEvent::BuildEnter()
{
	BuildInit();
	TourAsk();
	if ( g_bHideTools )  ShowNote(TX_BUILDHIDDEN);
}

void CEvent::BuildLeave()
{
	BuildDragStop();
	BuildInit();
	m_pPixmap->ThumbFree();
}

// The other window is in front now.

void CEvent::BuildFlush()
{
	g_bSpace = FALSE;
	if ( m_phase == WM_PHASE_BUILD )  BuildDragStop();
	TourAgain();
}

// He has gone to another window: the release of the mouse can get lost now. Not when he comes back, because that can be
// after his first click.

void CEvent::BuildLost()
{
	if ( m_phase == WM_PHASE_BUILD && !TourIsOn() )  BuildRelease();
}

BOOL BuildIsHidden()
{
	return g_bHideTools;
}

void CEvent::BuildSetMouse(POINT pos)
{
	if ( TourIsOn() )  return;
	g_build.mouse = pos;
}

// The zoom changes one step: what is below the mouse stays there. If the mouse isn't in the picture, it is what is in the middle.

static POINT	g_zoomMouse = { -1, -1 };		// in the window
static POINT	g_zoomPlace;					// in the level
static POINT	g_zoomDrag;						// the same for g_dragPos

void CEvent::BuildZoomBegin()
{
	RECT	rect = GetPictureRect();
	POINT	mouse, place;
	int		more = 2*(g_viewDim.x/max((int)(rect.right-rect.left), 1) + GetViewShrink()) + 2;

	g_zoomDrag = m_pDecor->GetPosView() + g_dragPos;
	if ( TourIsOn() )  mouse = PictureToClient(g_build.mouse);
	else
	{
		GetCursorPos(&mouse);
		ScreenToClient(m_hWnd, &mouse);
	}
	if ( !PtInRect(&rect, mouse) || ViewHasMouse(ClientToPicture(mouse)) )  mouse = POINT((rect.left+rect.right)/2, (rect.top+rect.bottom)/2);
	place = m_pDecor->GetPosView() + m_pDecor->ViewLimitPos(ClientToPicture(mouse));

	// A pixel of a far view is several ones of the level. So after some steps, the place would be another one.
	if ( mouse.x == g_zoomMouse.x && mouse.y == g_zoomMouse.y && abs(place.x-g_zoomPlace.x) <= more && abs(place.y-g_zoomPlace.y) <= more )  return;
	g_zoomMouse = mouse;
	g_zoomPlace = place;
}

void CEvent::BuildZoomEnd()
{
	m_pDecor->ViewKeep(g_zoomPlace, ClientToPicture(g_zoomMouse));
	m_pDecor->SetCelHiliFromScreenPos(g_build.mouse);
	g_dragPos  = g_zoomDrag - m_pDecor->GetPosView();		// they are somewhere else in the new picture
	g_dragLast = g_build.mouse;
}

CButton* CEvent::BuildGetButton(int message)
{
	int		index = GetButtonIndex(message);

	return (index < 0) ? NULL : &m_buttons[index];
}

void CEvent::BuildSetState(int message, int state)
{
	if ( GetState(message) != state )  SetState(message, state);
}

void CEvent::BuildClick()
{
	m_pSound->PlayImage(SOUND_CLICK, POINT(LXIMAGE/2, LYIMAGE/2));
}

// Shows which buttons there are now, and what they do.

// The levels of the games don't get the items of custom.h, and an older version of the host doesn't know them.

extern CEvent*	g_pEvent;

BOOL CEvent::BuildHasCustom()
{
	if ( TourIsOn() )  return TRUE;
	return !m_bBuildOfficialMissions && (!JointIsHere() || JointIsLarge());
}

// The same for what is newer than version 1.5: ice, one-way doors, three keys with their doors, colors, and blocks that nobody touches.

BOOL CEvent::BuildHasPaint()
{
	return BuildHasCustom() && (!JointIsHere() || JointIsNew());
}

// The same for what is newer than version 1.64: connected chests, electric fields, slime bombs and electric bombs.

BOOL CEvent::BuildHasNewest()
{
	return BuildHasPaint() && (!JointIsHere() || JointIsNewest());
}

// The same for what is newer than version 1.72: gravity machines.

BOOL CEvent::BuildHasLatest()
{
	return BuildHasNewest() && (!JointIsHere() || JointIsLatest());
}

// ...and than version 1.73: these machines, springs and lightning in all directions, and cannons.

BOOL CEvent::BuildHasTurned()
{
	return BuildHasLatest() && (!JointIsHere() || JointIsTurned());
}

BOOL TurnedCan()
{
	return g_pEvent->BuildHasTurned();
}

// Version 1.74 already has cannons, but not this.

BOOL FarCan()
{
	return TurnedCan() && (!JointIsHere() || JointIsFar());
}

BOOL BuildIsMenu()
{
	return g_build.panel == PANEL_ITEMS || g_build.panel == PANEL_LOOKS || g_build.panel == PANEL_TOOLS || g_build.panel == PANEL_OPTIONS ||
		g_build.panel == PANEL_ALIGN || g_build.panel == PANEL_PICTURE;
}

// The menus at the left need the whole width of a small window. The other panels are in the middle.

BOOL CEvent::BuildIsCovered(int message)
{
	POINT	pos, end;
	RECT	rect, panel = table_panel[g_build.panel];

	if ( g_build.panel == PANEL_ITEMS || g_build.panel == PANEL_LOOKS )  return TRUE;
	pos  = GetButtonPos(GetButtonIndex(message));
	end  = GetPanelPos(ToolsToView(pos+POINT(DIMBUTTONX, DIMBUTTONY)));
	pos  = GetPanelPos(ToolsToView(pos));
	rect = RECT(pos.x, pos.y, end.x, end.y);
	return IntersectRect(&rect, &rect, &panel);
}

BOOL BuildShowsChests()
{
	return g_pEvent->BuildIsChest();
}

BOOL CEvent::BuildIsChest()
{
	return m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_CHEST;
}

void CEvent::BuildShow()
{
	static const int	table_tool[] = { WM_BUILDTOOLS, WM_BUILDOPTIONS, WM_BUILDHELP, WM_BUILDUNDO, WM_BUILDREDO, WM_PHASE_PLAYTEST, WM_PHASE_INFO };	// at the lower right
	static const int	table_area[7] = { WM_BUILDCOPY, WM_BUILDCUT, WM_BUILDERASE, WM_BUILDALIGN, WM_BUILDMIRROR, WM_BUILDTURN, WM_BUILDKEEP };
	CButton*	pMenu;
	CButton*	pButton;
	BOOL		bArea  = (g_build.tool == TOOL_AREA && g_build.bArea);
	BOOL		bPaste = (g_build.tool == TOOL_PASTE);
	BOOL		bPanel = (g_build.panel != PANEL_NONE), bShow;
	int			i, place, icon, tip;

	if ( g_build.tool == TOOL_PENCIL && !BuildHasPaint() )  g_build.tool = TOOL_ITEM;
	SetHide(WM_DECOR12, !BuildHasCustom());
	for ( i=0 ; i<7 ; i++ )
	{
		bShow = bArea || (bPaste && i >= 4);
		SetHide(table_area[i], !bShow || bPanel);
	}
	for ( i=0 ; i<NBRECENT ; i++ )
	{
		pButton = BuildGetButton(WM_BUILDITEM1+i);
		if ( pButton == NULL )  continue;
		place = g_recent[i].bUsed ? BuildFindMenu(g_recent[i].menu, g_recent[i].index) : -1;
		pMenu = (place != -1) ? BuildGetButton(WM_DECOR1+g_recent[i].menu) : NULL;
		pButton->SetHide(pMenu == NULL || bPanel || bArea || bPaste || (g_recent[i].menu == MENUCUSTOM && !BuildHasCustom()));
		if ( pMenu == NULL )  continue;
		icon = pMenu->GetIcon(place);
		tip  = pMenu->GetTip(place);
		pButton->SetIconMenu(&icon, 1);
		pButton->SetToolTips(&tip, 1);
		BuildSetState(WM_BUILDITEM1+i, ToolHasItem() && m_menuIndex == g_recent[i].menu && BuildGetItem() == g_recent[i].index);
	}
	for ( i=0 ; i<sizeof(table_tool)/sizeof(table_tool[0]) ; i++ )
	{
		SetHide(table_tool[i], g_bHideTools || (bPanel && BuildIsCovered(table_tool[i])));
	}
	BuildSetState(WM_BUILDHELP, g_build.panel == PANEL_HELP);
	ToolsShow();
	ItemsShow();

	if ( g_build.bFull )
	{
		g_build.bFull = FALSE;
		ShowNote((g_nbPlace > OLDOBJECT) ? TX_BUILDALLFULL : TX_BUILDFULL);
	}
}

// Do these build with the item of the menus?

BOOL ToolHasItem()
{
	return g_build.tool == TOOL_ITEM || g_build.tool == TOOL_FILL || g_build.tool == TOOL_LINE;
}

// Back to the items of the menus. bItem: he has chosen one of them. TOOL_FILL and TOOL_LINE stay: they are for this one now.

void CEvent::BuildEnd(BOOL bItem)
{
	BuildDragStop();
	if ( !bItem || !ToolHasItem() )  g_build.tool = TOOL_ITEM;
	g_build.bArea = FALSE;
	g_build.panel = PANEL_NONE;
	BuildShow();
}

void CEvent::BuildSetTool(int tool)
{
	BuildDragStop();
	m_pDecor->BuildNoLift();
	PickEnd();
	g_build.panel = PANEL_NONE;
	g_build.tool  = tool;
	if ( tool != TOOL_AREA )  g_build.bArea = FALSE;
	if ( tool == TOOL_AREA )   ShowNote(TX_BUILDASKAREA);
	if ( tool == TOOL_PASTE )  ShowNote(TX_BUILDASKPASTE);
	if ( tool == TOOL_HERE )   ShowNote(TX_BUILDASKHERE);
	if ( tool == TOOL_PENCIL )  ShowNote(TX_PENCILASK);
	if ( tool == TOOL_FILL )   ShowNote(TX_FILLASK);
	if ( tool == TOOL_LINE )   ShowNote(TX_LINEASK);
	if ( tool == TOOL_PLACE )  ShowNote(TX_PLACEASK);
	if ( tool == TOOL_PICK )   ShowNote(BuildHasPaint() ? TX_PICKASK : TX_PICKITEM);
	BuildShow();
}

void CEvent::BuildPanel(int panel)
{
	BuildDragStop();
	g_build.panel = panel;
	g_panelMouse  = GetPanelPos(g_build.mouse);
	g_delete = -1;
	g_mapTime = 0;
	if ( panel != PANEL_NONE )  ShowNote(0);
	if ( panel != PANEL_ITEMS && panel != PANEL_LOOKS )  HubPickEnd();
	if ( panel == PANEL_PIECES )
	{
		g_page = 0;
		BuildListPieces();
	}
	BuildShow();
}

// One of the buttons that are not in the original.

void CEvent::BuildButton(int message)
{
	m_textToolTips[0] = 0;
	if ( message >= WM_BUILDITEM1 && message < WM_BUILDITEM1+NBRECENT )
	{
		BuildUseRecent(message-WM_BUILDITEM1);
		return;
	}
	switch ( message )
	{
		case WM_BUILDAREA:
			if ( g_build.tool == TOOL_AREA )  BuildEnd();
			else                              BuildSetTool(TOOL_AREA);
			break;
		case WM_BUILDHERE:
			if ( g_build.tool == TOOL_HERE )  BuildEnd();
			else                              BuildSetTool(TOOL_HERE);
			break;
		case WM_BUILDPENCIL:
			if ( g_build.tool == TOOL_PENCIL )  BuildEnd();
			else if ( BuildHasPaint() )         BuildSetTool(TOOL_PENCIL);
			break;
		case WM_BUILDFILL:
			if ( g_build.tool == TOOL_FILL )  BuildEnd();
			else                              BuildSetTool(TOOL_FILL);
			break;
		case WM_BUILDTOUR:
			TourPlay();
			break;
		case WM_BUILDFREE:
			SetSetting(SET_BUILDFREE, !BuildIsFree());
			if ( BuildIsFree() )  ShowNote(TX_BUILDASKFREE);
			BuildShow();
			break;
		case WM_BUILDGRID:
			BuildNextGrid();
			BuildShow();
			break;
		case WM_BUILDSPEED:
			BuildNextSpeed();
			ShowNote(TX_BUILDSPEEDNOW, BuildGetPercent());
			BuildShow();
			break;
		case WM_BUILDSTACK:
			SetSetting(SET_BUILDSTACK, !BuildIsStack());
			if ( BuildIsStack() )  ShowNote(TX_BUILDASKSTACK);
			BuildShow();
			break;
		case WM_BUILDLOCK:
			SetSetting(SET_BUILDLOCK, !BuildIsLock());
			if ( BuildIsLock() )		// what he sees now is what he wants to keep
			{
				g_buildKey     = g_lastKey;
				g_buildChannel = g_lastChannel;
				g_buildBelt    = g_lastBelt;
			}
			ShowNote(BuildIsLock() ? TX_LOCKON : TX_LOCKOFF);
			BuildShow();
			break;
		case WM_BUILDCORNER:
			SetSetting(SET_BUILDCORNER, !CornerIsOn());
			ViewReset();
			break;
		case WM_BUILDSTATUS:
			SetSetting(SET_BUILDSTATUS, !StatusIsOn());
			ViewReset();
			break;
		case WM_BUILDTRACE:
			SetSetting(SET_BUILDTRACE, !TraceIsOn());
			ShowNote((TraceIsOn() && !TraceIsThere(m_pDecor->GetLevelNumber())) ? TX_TRACEASK : 0);
			break;
		case WM_BUILDLOOKS:
			LooksTurn();
			break;
		case WM_BUILDPICK:
			PickTurn();
			break;
		case WM_BUILDLINE:
			if ( g_build.tool == TOOL_LINE )  BuildEnd();
			else                              BuildSetTool(TOOL_LINE);
			break;
		case WM_BUILDPLACE:
			PlaceTurn();
			break;
		case WM_BUILDALIGN:
			if ( AlignIsPossible() )  ToolsTurn(PANEL_ALIGN);
			break;
		case WM_BUILDPICTURE:
			ToolsTurn(PANEL_PICTURE);
			break;
		case WM_BUILDVERSIONS:
			SideTurn(SIDE_VERSIONS);
			break;
		case WM_BUILDCHECK:
			SideTurn(SIDE_CHECK);
			break;
		case WM_BUILDCOUNT:
			SideTurn(SIDE_COUNT);
			break;
		case WM_BUILDHUB:
			if ( BuildHasLatest() )  SideTurn(SIDE_HUB);
			break;
		case WM_BUILDLAYERS:
			SideTurn(SIDE_LAYERS);
			break;
		case WM_BUILDTOOLS:
			ToolsTurn(PANEL_TOOLS);
			break;
		case WM_BUILDOPTIONS:
			ToolsTurn(PANEL_OPTIONS);
			break;
		case WM_BUILDPIECES:
			BuildPanel((g_build.panel == PANEL_PIECES) ? PANEL_NONE : PANEL_PIECES);
			break;
		case WM_BUILDMAP:
			BuildPanel((g_build.panel == PANEL_MAP) ? PANEL_NONE : PANEL_MAP);
			break;
		case WM_BUILDHELP:
			BuildPanel((g_build.panel == PANEL_HELP) ? PANEL_NONE : PANEL_HELP);
			break;
		case WM_BUILDAI:
			BuildPanel((g_build.panel == PANEL_AI) ? PANEL_NONE : PANEL_AI);
			break;
		case WM_BUILDCOPY:
			BuildCopyArea(FALSE);
			break;
		case WM_BUILDCUT:
			BuildCopyArea(TRUE);
			break;
		case WM_BUILDMIRROR:
			BuildMirror();
			break;
		case WM_BUILDTURN:
			BuildTurn();
			break;
		case WM_BUILDERASE:
			BuildEraseArea();
			break;
		case WM_BUILDKEEP:
			BuildKeep();
			break;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The last items

void CEvent::BuildRemember(int menu, int index)
{
	int		i, old = 0;

	if ( menu == 0 )  return;
	for ( i=0 ; i<NBRECENT ; i++ )
	{
		if ( g_recent[i].bUsed && g_recent[i].menu == menu && g_recent[i].index == index )
		{
			g_recent[i].time = ++g_recentTime;
			return;
		}
	}
	for ( i=0 ; i<NBRECENT ; i++ )	// a free place, or that of the one that was not used for the longest time
	{
		if ( !g_recent[i].bUsed || BuildFindMenu(g_recent[i].menu, g_recent[i].index) == -1 )
		{
			old = i;
			break;
		}
		if ( g_recent[i].time < g_recent[old].time )  old = i;
	}
	g_recent[old].bUsed = TRUE;
	g_recent[old].menu  = menu;
	g_recent[old].index = index;
	g_recent[old].time  = ++g_recentTime;
	BuildShow();
}

BOOL CEvent::BuildChoose(int menu, int index)
{
	int		place = BuildFindMenu(menu, index);

	if ( place == -1 )  return FALSE;
	SetMenu(WM_DECOR1+menu, place);
	TreatEventBase(WM_DECOR1+menu, 0, 0);	// like a click on it
	return TRUE;
}

BOOL CEvent::BuildUseRecent(int recent)
{
	if ( recent < 0 || recent >= NBRECENT || !g_recent[recent].bUsed )  return FALSE;
	if ( !BuildChoose(g_recent[recent].menu, g_recent[recent].index) )  return FALSE;
	g_recent[recent].time = ++g_recentTime;
	return TRUE;
}

// The item under the mouse becomes the current one.

void CEvent::BuildPickItem(POINT pos)
{
	BuildItem	item;
	CButton*	pMenu;

	if ( !m_pDecor->BuildPick(pos, &item) )  return;
	if ( !BuildChoose(item.menu, item.index) )
	{
		ShowNote(TX_BUILDNOPICK);
		return;
	}
	m_pDecor->BuildUse(&item);
	BuildRemember(item.menu, item.index);
	BuildClick();
	pMenu = BuildGetButton(WM_DECOR1+item.menu);
	if ( pMenu != NULL )  ShowNote(pMenu->GetTip(pMenu->GetMenu()));
	m_pDecor->SetCelHiliFromScreenPos(pos);
	PileOpen(pos);
}

/////////////////////////////////////////////////////////////////////////////
// Everything that changes more than a cell. Each one is a step for undo.

// Is it an object? Then the old ones in the rectangle must go first: a key or a crate would become another one.

static BOOL IsObjectItem(int menu, int index)
{
	if ( menu == 5 )  return index <= 2 || index == 9;
	if ( menu == 8 )  return index == 0 || index == 8 || index == 9;
	if ( menu == MENUCUSTOM )  return CustomIsObjectItem(index);
	return menu == 7 || menu == 9;
}

// Does it have a start and an end?

static BOOL IsWayItem(int menu, int index)
{
	return menu == MENULIFT || (menu == MENUCUSTOM && CustomHasWay(index));
}

// With these, something else gets a way too.

static BOOL IsLiftItem(int menu, int index)
{
	return menu == MENULIFT && index < NBLIFTITEM;
}

static BOOL IsFillItem(int menu, int index)
{
	return !IsWayItem(menu, index) && menu != MENUPLACE;
}

// Everything that goes to a place of the grid: objects, and where the players begin.

BOOL CEvent::BuildIsSnap()
{
	int		index = BuildGetItem();

	if ( m_phase != WM_PHASE_BUILD || g_build.tool != TOOL_ITEM )  return FALSE;
	if ( m_menuIndex == MENUPLACE )  return index != 5 && index != 6;		// a door, and what is written at a start
	if ( m_menuIndex == MENUCUSTOM && index == CUSTOM_SLIME )  return TRUE;
	return IsObjectItem(m_menuIndex, index) || IsWayItem(m_menuIndex, index);
}

BOOL BuildHasSnap()
{
	return g_pEvent->BuildIsSnap();
}

BOOL BuildHasFill(BOOL bEmpty)
{
	return g_pEvent->BuildCanFill(bEmpty);
}

// The item that lets everybody through a block. The left button changes a block, and the next ones become like it as long as it
// is pressed. The right one makes them solid again.

BOOL CEvent::BuildIsGhost()
{
	return m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_GHOST;
}

void CEvent::BuildGhost(POINT cel, int fwKeys, BOOL bMix)
{
	if ( fwKeys & MK_RBUTTON )
	{
		GhostBegin(FALSE);
		bMix = FALSE;
	}
	else if ( bMix && m_pDecor->GetCell(cel)->icon == -1 )  ShowNote(TX_BUILDNOGHOST);
	m_pDecor->PlaceDecor11(cel, CUSTOM_GHOST, fwKeys, bMix);
}

// Puts the current item there. grid: how far it is from one place to the next.

void CEvent::BuildPlace(POINT place, int grid, int fwKeys, BOOL bMix)
{
	int		index = BuildGetItem(), rank, nb = m_pDecor->BuildCountGoals();
	BOOL	bGoal = (m_menuIndex == MENUPLACE && (index == 0 || index == 7));

	if ( place.x == -1 )  return;
	if ( IsWayItem(m_menuIndex, index) && (!bMix || m_pDecor->BuildPlaceWay(place, m_menuIndex, index)) )  return;
	if ( bGoal && !bMix )
	{
		if ( g_goal.x == -1 || IsSameCel(place, g_goal) )  return;
		m_pDecor->BuildDropGoal(g_goal);
	}
	if ( bGoal )  g_goal = place;
	if ( m_menuIndex == MENUCUSTOM && index == CUSTOM_SLIME )
	{
		rank = m_pDecor->BuildFindSlime(g_build.mouse);
		if ( rank != -1 )		// it only gets this color
		{
			BuildCel(ObjectGetCel(m_pDecor->GetObjectPlace(rank)), fwKeys, bMix);
			return;
		}
	}
	if ( grid == DIMOBJX && !BuildIsStack() )
	{
		BuildCel(ObjectGetCel(place), fwKeys, bMix);
		if ( bGoal && bMix )  BuildTellGoals(nb);
		return;
	}
	if ( !bMix && !bGoal && abs(place.x-g_placed.x) < DIMOBJX && abs(place.y-g_placed.y) < DIMOBJY )  return;		// not one above the other
	g_placed = place;
	m_pDecor->BuildPlaceBegin(place, grid, m_menuIndex, index);
	BuildCel(ObjectGetCel(place), fwKeys, bMix);
	m_pDecor->BuildPlaceEnd(place);
	if ( bGoal && bMix )  BuildTellGoals(nb);
}

// There were so many goals before. A second one can also be a mistake, so he gets to know it.

void CEvent::BuildTellGoals(int before)
{
	int		nb = m_pDecor->BuildCountGoals();

	if ( nb > 1 && nb > before )  ShowNote(TX_BUILDGOALS, nb);
}

// When things can be one behind the other or between two cells, only the first one goes, and the next one with the next click.

void CEvent::BuildDelete(POINT pos, BOOL bMix)
{
	POINT	cel = m_pDecor->ScreenPosToCelPos(pos);

	if ( !BuildIsFree() && !BuildIsStack() && BuildGetGrid() == DIMOBJX )
	{
		m_pDecor->DeleteCel(cel);
		m_pDecor->BuildDeleteNear(pos);
		return;
	}
	if ( !bMix && IsSameCel(cel, g_erased) )  return;
	g_erased = cel;
	if ( !m_pDecor->BuildDeleteFirst(pos) )  m_pDecor->DeleteCel(cel);
}

// One of many cells gets the current item.

void CEvent::BuildFillCel(POINT cel, int fwKeys, BOOL bMix)
{
	int		index = BuildGetItem();

	fwKeys = MK_LBUTTON|(fwKeys & MK_CONTROL);
	if ( BuildIsStack() && (IsObjectItem(m_menuIndex, index) || (m_menuIndex == MENUCUSTOM && index == CUSTOM_SLIME)) )
	{
		BuildPlace(POINT(cel.x*DIMOBJX, cel.y*DIMOBJY), DIMOBJX, fwKeys, bMix);
		return;
	}
	BuildCel(cel, fwKeys, bMix);
}

BOOL CEvent::BuildIsFillItem()
{
	return IsFillItem(m_menuIndex, BuildGetItem());
}

// The same for a cell that isn't in a rectangle

void CEvent::BuildFillOne(POINT cel, int fwKeys)
{
	if ( IsObjectItem(m_menuIndex, BuildGetItem()) && !BuildIsStack() )  m_pDecor->BuildClear(RECT(cel.x, cel.y, cel.x+1, cel.y+1));
	g_placed = POINT(-DIMOBJX, -DIMOBJY);
	BuildFillCel(cel, fwKeys, FALSE);
}

void CEvent::BuildFill(RECT area, int fwKeys)
{
	RECT	all = RECT(0, 0, g_celX, g_celY);
	int		x, y;

	if ( !IntersectRect(&area, &area, &all) )  return;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( BuildIsPencil() )
	{
		m_pDecor->PencilFill(area, g_build.bErase ? 0 : PencilGetPaint());
		m_pDecor->UndoAfter(FALSE, FALSE);
		BuildButtons();
		return;
	}
	if ( BuildIsGhost() )  GhostBegin(!g_build.bErase);
	if ( g_build.bErase && !BuildIsGhost() )  m_pDecor->BuildErase(area, TRUE);
	else
	{
		if ( IsObjectItem(m_menuIndex, BuildGetItem()) && !BuildIsStack() )  m_pDecor->BuildClear(area);
		g_placed = POINT(-DIMOBJX, -DIMOBJY);
		g_build.bFull = FALSE;
		for ( y=area.top ; y<area.bottom && !g_build.bFull ; y+=g_build.step )
		{
			for ( x=area.left ; x<area.right && !g_build.bFull ; x+=g_build.step )
			{
				BuildFillCel(POINT(x, y), fwKeys, FALSE);
			}
		}
	}
	m_pDecor->UndoAfter(g_build.bErase && !BuildIsGhost());
	BuildButtons();
}

// A click with TOOL_FILL: see buildfill.cpp. bEmpty: is there no block under the mouse? A walk-through block needs one.

BOOL CEvent::BuildCanFill(BOOL bEmpty)
{
	if ( m_menuIndex == 0 || BuildIsGhost() )  return !bEmpty;
	return IsFillItem(m_menuIndex, BuildGetItem());
}

void CEvent::FillPress(POINT pos, int fwKeys, BOOL bErase)
{
	POINT	cel = m_pDecor->FillGetCel(pos), at;
	int		i, nb, step;
	BOOL	bEmpty, bGhost = BuildIsGhost();

	if ( cel.x == -1 )  return;
	if ( m_menuIndex == 0 )  bErase = TRUE;
	bEmpty = (m_pDecor->GetCell(cel)->icon == -1);
	if ( bErase ? bEmpty : !BuildCanFill(bEmpty) )
	{
		ShowNote((bErase || bGhost) ? TX_FILLNOTHING : TX_FILLNO);
		return;
	}
	nb = m_pDecor->FillFind(cel, TRUE);
	m_pDecor->SetCelHiliFromScreenPos(pos);
	step = m_pDecor->BuildCellDim();
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( bGhost )  GhostBegin(!bErase);
	g_bBuildKeep = BuildIsLock();
	if ( bErase && !bGhost )  m_pDecor->FillEmpty();
	else
	{
		g_placed = POINT(-DIMOBJX, -DIMOBJY);
		g_build.bFull = FALSE;
		for ( i=0 ; i<nb && !g_build.bFull ; i++ )
		{
			at = FillGet(i);
			if ( i > 0 && step > 1 && (abs(at.x-cel.x)%step != 0 || abs(at.y-cel.y)%step != 0 || !FillIsIn(at.x+1, at.y) || !FillIsIn(at.x, at.y+1) || !FillIsIn(at.x+1, at.y+1)) )  continue;
			BuildFillCel(at, fwKeys, i == 0 && !bGhost);		// a click on the same item again: the next look for all of them
		}
	}
	g_bBuildKeep = FALSE;
	m_pDecor->UndoAfter(bErase && !bGhost);
	if ( !bErase )  BuildRemember(m_menuIndex, BuildGetItem());
	BuildClick();
	BuildButtons();
}

// Puts a piece there. pErase: this area is emptied before.

BOOL CEvent::BuildPut(const BuildPiece* pPiece, POINT cel, BOOL bAll, BOOL bStarts, const RECT* pErase)
{
	int		nb = m_pDecor->BuildCountGoals();

	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( pErase != NULL )  m_pDecor->BuildErase(*pErase, FALSE);
	if ( !m_pDecor->BuildPaste(pPiece, cel, bAll, bStarts) )
	{
		m_pDecor->UndoCancel();
		g_build.bFull = FALSE;
		ShowNote((g_nbPlace > OLDOBJECT) ? TX_BUILDALLFULL : TX_BUILDNOFIT);
		BuildButtons();
		return FALSE;
	}
	m_pDecor->UndoAfter(FALSE);
	BuildButtons();
	BuildTellGoals(nb);
	return TRUE;
}

void CEvent::BuildTakePiece(BuildPiece* pPiece)
{
	BuildSetTool(TOOL_PASTE);
	g_build.pPiece = pPiece;
	g_build.grip   = POINT(pPiece->dim.x/2, pPiece->dim.y/2);
	m_pDecor->SetCelHiliFromScreenPos(g_build.mouse);
}

void CEvent::BuildCopyArea(BOOL bCut)
{
	RECT	area = g_build.area;

	if ( !g_build.bArea )  return;
	m_pDecor->BuildCopy(area, &g_clip);
	g_clip.starts = 0;		// there is only one of each
	if ( bCut )
	{
		m_pDecor->UndoStroke();
		m_pDecor->UndoBefore();
		m_pDecor->BuildErase(area, FALSE);
		m_pDecor->UndoAfter(FALSE);
	}
	BuildTakePiece(&g_clip);
	BuildButtons();
}

void CEvent::BuildMirror()
{
	RECT	area = g_build.area;

	if ( g_build.tool == TOOL_PASTE && g_build.pPiece != NULL )
	{
		PieceMirror(g_build.pPiece);
		return;
	}
	if ( !g_build.bArea )  return;
	m_pDecor->BuildCopy(area, &g_part);
	PieceMirror(&g_part);
	BuildPut(&g_part, POINT(area.left, area.top), FALSE, TRUE, &area);
}

void CEvent::BuildEraseArea()
{
	if ( !g_build.bArea )  return;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	m_pDecor->BuildErase(g_build.area, TRUE);
	m_pDecor->UndoAfter(TRUE);
	g_build.bArea = FALSE;
	BuildButtons();
}

void CEvent::BuildKeep()
{
	int		i, x, y, number;
	BOOL	bEmpty = TRUE;

	if ( g_build.tool == TOOL_PASTE && g_build.pPiece != NULL )  g_part = *g_build.pPiece;
	else if ( g_build.bArea )  m_pDecor->BuildCopy(g_build.area, &g_part);
	else  return;

	if ( g_part.nbObject > 0 )  bEmpty = FALSE;
	for ( x=0 ; x<g_part.dim.x && bEmpty ; x++ )
	{
		for ( y=0 ; y<g_part.dim.y && bEmpty ; y++ )
		{
			if ( g_part.decor[x][y].icon != -1 || g_part.bigDecor[x][y].icon != -1 )  bEmpty = FALSE;
		}
	}
	if ( bEmpty )
	{
		ShowNote(TX_BUILDEMPTY);
		return;
	}

	g_nbList = PieceList(g_list, MAXPIECE);
	for ( number=1 ; number<=MAXPIECE ; number++ )
	{
		for ( i=0 ; i<g_nbList && g_list[i] != number ; i++ );
		if ( i == g_nbList )  break;
	}
	if ( number > MAXPIECE )                   ShowNote(TX_BUILDALLPIECES, MAXPIECE);
	else if ( !PieceWrite(number, &g_part) )  ShowNote(TX_BUILDFAIL);
	else                                       ShowNote(TX_BUILDKEPT, g_nbList+1);
}

// The level is tried out from this cell on.

void CEvent::BuildTest(POINT cel)
{
	if ( cel.x < 0 || cel.x >= g_celX || cel.y < 0 || cel.y >= g_celY )  return;
	m_pDecor->BuildTestAt(cel);
	ChangePhase(WM_PHASE_PLAYTEST);
	FlushInput();
}

/////////////////////////////////////////////////////////////////////////////
// The mouse

void CEvent::BuildDragStart(int drag, int key, POINT pos, int fwKeys)
{
	g_build.drag = drag;
	g_build.from = m_pDecor->ScreenPosToCelPos(pos);
	g_build.step = 1;
	g_dragKey  = key;
	g_dragKeys = fwKeys;
	g_dragPos = g_dragLast = pos;
	g_build.bMoved = FALSE;
	if ( !TourIsOn() )  SetCapture(m_hWnd);
}

// Nothing of it is done.

void CEvent::BuildDragStop()
{
	if ( g_build.drag == DRAG_NONE )  return;
	g_build.drag = DRAG_NONE;
	if ( !TourIsOn() )  ReleaseCapture();
}

void CEvent::BuildDragEnd(POINT pos)
{
	int		drag = g_build.drag, way;
	POINT	cel = m_pDecor->ScreenPosToCelPos(m_pDecor->ViewLimitPos(pos)), place = m_pDecor->BuildSnap(m_pDecor->ViewLimitPos(pos), BuildGetGrid());
	RECT	area, all = RECT(0, 0, g_celX, g_celY);

	way = max(abs(pos.x-g_dragPos.x), abs(pos.y-g_dragPos.y));
	area = BuildGetRect(cel);
	BuildDragStop();
	switch ( drag )
	{
		case DRAG_VIEW:
			if ( g_build.bMoved || g_dragKey != MK_MBUTTON )  break;
			if ( BuildIsPencil() )  PencilPick(pos);
			else                    BuildPickItem(pos);
			break;

		case DRAG_OBJECT:
			if ( !g_build.bMoved )  BuildPickItem(pos);
			else                    m_pDecor->BuildDragDrop();
			break;

		case DRAG_FILL:
			BuildFill(area, g_dragKeys);
			break;

		case DRAG_LINE:
			LineEnd(cel, g_dragKeys);
			break;

		case DRAG_AREA:
			g_build.bArea = FALSE;
			if ( way < CLICKWAY && g_bHadArea )  break;		// a click next to the area: nothing is selected any more
			g_build.bArea = IntersectRect(&g_build.area, &area, &all);
			break;

		case DRAG_MOVE:
			if ( IsSameCel(cel, g_build.from) )  break;
			area = BuildGetPlace(cel);
			m_pDecor->BuildCopy(g_build.area, &g_move);		// somebody else can have changed something there
			if ( BuildPut(&g_move, POINT(area.left, area.top), FALSE, TRUE, &g_build.area) )
			{
				g_build.bArea = IntersectRect(&g_build.area, &area, &all);
			}
			break;

		case DRAG_LIFT:
			if ( IsSameCel(place, m_pDecor->BuildSnap(g_dragPos, BuildGetGrid())) )	// only a click: like in the original
			{
				if ( !m_pDecor->BuildIsMoving(g_build.lift) && IsLiftItem(m_menuIndex, BuildGetItem()) )
				{
					m_pDecor->BuildSetLift(g_build.lift);	// another way for something that is no lift
					ShowNote(TX_BUILDASKWAY);
					break;
				}
				m_pDecor->UndoStroke();
				BuildDown(pos, MK_LBUTTON|g_dragKeys);
				break;
			}
			m_pDecor->UndoStroke();
			m_pDecor->UndoBefore();
			m_pDecor->BuildMoveLift(g_build.lift, g_build.bEnd, place);
			m_pDecor->UndoAfter(FALSE);
			break;

		case DRAG_NEWLIFT:
			if ( way < LIFTWAY || IsSameCel(place, m_pDecor->BuildSnap(g_dragPos, BuildGetGrid())) || !m_pDecor->BuildIsLift() )  break;
			BuildDown(m_pDecor->ViewLimitPos(pos), MK_LBUTTON);				// its end
			break;
	}
	m_pDecor->SetCelHiliFromScreenPos(pos);
	BuildButtons();
}

// The left button, on the level.

BOOL CEvent::BuildPress(POINT pos, int fwKeys)
{
	POINT	cel = m_pDecor->ScreenPosToCelPos(pos);
	RECT	area;
	int		rank;

	if ( cel.x < 0 || cel.x >= g_celX || cel.y < 0 || cel.y >= g_celY )  return g_build.tool != TOOL_ITEM;
	switch ( g_build.tool )
	{
		case TOOL_AREA:
			if ( g_build.bArea && IsInRect(g_build.area, cel) )
			{
				m_pDecor->BuildCopy(g_build.area, &g_move);
				BuildDragStart(DRAG_MOVE, MK_LBUTTON, pos, fwKeys);
				g_build.pPiece = &g_move;
				g_build.grip   = POINT(cel.x-g_build.area.left, cel.y-g_build.area.top);
				return TRUE;
			}
			g_bHadArea = g_build.bArea;
			BuildDragStart(DRAG_AREA, MK_LBUTTON, pos, fwKeys);
			g_build.bErase = FALSE;
			g_build.bArea  = FALSE;
			BuildShow();
			return TRUE;

		case TOOL_PASTE:
			if ( g_build.pPiece == NULL )  return TRUE;
			area = BuildGetPlace(cel);
			if ( BuildPut(g_build.pPiece, POINT(area.left, area.top), (fwKeys & MK_CONTROL) != 0, FALSE, NULL) )  BuildClick();
			return TRUE;

		case TOOL_HERE:
			BuildTest(cel);
			return TRUE;

		case TOOL_PICK:
			PickItem(pos);
			return TRUE;

		case TOOL_LINE:
			LinePress(pos, MK_LBUTTON, fwKeys);
			return TRUE;

		case TOOL_PLACE:
			if ( !PlaceOpen(pos) )  ShowNote((m_pDecor->GetCell(cel)->icon != -1 || m_pDecor->GetCell(cel, TRUE)->icon != -1) ? TX_PLACENO : TX_PLACENONE);
			g_bIgnore = TRUE;
			return TRUE;

		case TOOL_PENCIL:
			if ( !(fwKeys & MK_SHIFT) )
			{
				PencilPress(pos, FALSE);
				return TRUE;
			}
			BuildDragStart(DRAG_FILL, MK_LBUTTON, pos, fwKeys);
			g_build.bErase = FALSE;
			return TRUE;

		case TOOL_FILL:
			if ( (fwKeys & MK_SHIFT) && IsFillItem(m_menuIndex, BuildGetItem()) )  break;		// a rectangle
			FillPress(pos, fwKeys, FALSE);
			return TRUE;
	}

	if ( (fwKeys & MK_SHIFT) && IsFillItem(m_menuIndex, BuildGetItem()) )
	{
		m_pDecor->BuildNoLift();
		BuildDragStart(DRAG_FILL, MK_LBUTTON, pos, fwKeys);
		g_build.bErase = (m_menuIndex == 0);
		g_build.step   = m_pDecor->BuildCellDim();
		BuildRemember(m_menuIndex, BuildGetItem());
		return TRUE;
	}
	BuildRemember(m_menuIndex, BuildGetItem());
	if ( !IsWayItem(m_menuIndex, BuildGetItem()) || m_pDecor->BuildIsLift() )  return FALSE;

	g_build.lift = m_pDecor->BuildFindLift(pos, &g_build.bEnd);
	if ( g_build.lift != -1 )
	{
		BuildDragStart(DRAG_LIFT, MK_LBUTTON, pos, fwKeys);
		return TRUE;
	}
	if ( IsLiftItem(m_menuIndex, BuildGetItem()) && !BuildIsStack() && m_pDecor->BuildIsCrate(pos) )
	{
		ShowNote(TX_BUILDNOCRATE);
		g_bIgnore = TRUE;
		return TRUE;
	}
	rank = IsLiftItem(m_menuIndex, BuildGetItem()) ? m_pDecor->BuildFindStill(pos) : -1;
	if ( rank != -1 )			// a chest or the like: it goes from here
	{
		m_pDecor->BuildSetLift(rank);
		m_pDecor->SetCelHiliFromScreenPos(pos);
		BuildDragStart(DRAG_NEWLIFT, MK_LBUTTON, pos, fwKeys);
		ShowNote(TX_BUILDASKWAY);
		return TRUE;
	}
	BuildDown(pos, fwKeys);		// it begins here
	m_pDecor->SetCelHiliFromScreenPos(pos);
	if ( m_pDecor->BuildIsLift() )  BuildDragStart(DRAG_NEWLIFT, MK_LBUTTON, pos, fwKeys);
	return TRUE;
}

BOOL CEvent::BuildPressRight(POINT pos, int fwKeys)
{
	if ( g_build.tool == TOOL_AREA && g_build.bArea )
	{
		g_build.bArea = FALSE;
		BuildShow();
		return TRUE;
	}
	if ( g_build.tool == TOOL_PICK )
	{
		if ( BuildHasPaint() )  PickAsk(pos, TRUE);
		else                    BuildEnd();
		return TRUE;
	}
	if ( BuildIsPencil() && !(fwKeys & MK_SHIFT) )
	{
		PencilPress(pos, TRUE);
		return TRUE;
	}
	if ( g_build.tool == TOOL_FILL && !(fwKeys & MK_SHIFT) )
	{
		FillPress(pos, fwKeys, TRUE);
		return TRUE;
	}
	if ( g_build.tool == TOOL_LINE )
	{
		LinePress(pos, MK_RBUTTON, fwKeys);
		return TRUE;
	}
	if ( g_build.tool != TOOL_ITEM && g_build.tool != TOOL_PENCIL && g_build.tool != TOOL_FILL )
	{
		BuildEnd();
		return TRUE;
	}
	if ( !(fwKeys & MK_SHIFT) )  return FALSE;
	m_pDecor->BuildNoLift();
	BuildDragStart(DRAG_FILL, MK_RBUTTON, pos, fwKeys);
	g_build.bErase = TRUE;
	return TRUE;
}

// Is something being done with the mouse? Then the buttons don't get it: it can end above one of them.

// The level doesn't get this click.

void CEvent::BuildIgnore(BOOL bIgnore)
{
	g_bIgnore = bIgnore;
}

// Which buttons does he really hold? If their release gets lost, Windows (or Wine) can go on to say that they are pressed, and
// all that the mouse comes across would change. So they only count if they were pressed here, until he goes to another window
// or presses Esc.

int CEvent::BuildHeld(UINT message, int fwKeys)
{
	const int	all = MK_LBUTTON|MK_RBUTTON|MK_MBUTTON;

	if ( message == WM_LBUTTONDOWN )  g_held |= MK_LBUTTON;
	if ( message == WM_RBUTTONDOWN )  g_held |= MK_RBUTTON;
	if ( message == WM_MBUTTONDOWN )  g_held |= MK_MBUTTON;
	if ( message == WM_LBUTTONUP )    g_held &= ~MK_LBUTTON;
	if ( message == WM_RBUTTONUP )    g_held &= ~MK_RBUTTON;
	if ( message == WM_MBUTTONUP )    g_held &= ~MK_MBUTTON;
	if ( message == WM_MOUSEMOVE && (g_held & ~fwKeys) )	// it was released somewhere else
	{
		if ( !(g_held & fwKeys) )  BuildRelease();
		g_held &= fwKeys;
	}
	return (fwKeys & ~all) | (fwKeys & g_held);
}

// Nothing is pressed any more, not even a button of the game. None of them does something then.

void CEvent::BuildRelease()
{
	g_held = 0;
	g_bIgnore = m_bMousePress = FALSE;
	EventButtons(WM_LBUTTONUP, 0, MAKELPARAM(-1000, -1000));
}

BOOL CEvent::BuildHasMouse(UINT message)
{
	if ( m_phase != WM_PHASE_BUILD )  return FALSE;
	return g_build.drag != DRAG_NONE || (g_bIgnore && (message == WM_LBUTTONUP || message == WM_RBUTTONUP));
}

// Returns TRUE if there is nothing more to do for the original functions.

BOOL CEvent::BuildMouse(UINT message, LPARAM lParam, int fwKeys)
{
	POINT	pos = POINT((short)LOWORD(lParam), (short)HIWORD(lParam)), move;
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN);
	BOOL	bUp   = (message == WM_LBUTTONUP || message == WM_RBUTTONUP || message == WM_MBUTTONUP);
	int		key;

	key = (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP) ? MK_LBUTTON : (message == WM_RBUTTONDOWN || message == WM_RBUTTONUP) ? MK_RBUTTON : MK_MBUTTON;
	g_build.mouse = (g_build.drag == DRAG_NONE) ? pos : m_pDecor->ViewLimitPos(pos);
	if ( bUp )  g_goal = POINT(-1, -1);
	// The button can be pressed outside of the picture: then only the movements arrive.
	if ( message == WM_MOUSEMOVE && !(fwKeys & (MK_LBUTTON|MK_RBUTTON|MK_MBUTTON)) && !BoxIsTyping() )  m_pDecor->UndoStroke();

	if ( g_build.drag != DRAG_NONE )
	{
		if ( bDown )					// another button: he has changed his mind
		{
			BuildDragStop();
			BuildButtons();
			g_bIgnore = TRUE;
			return TRUE;
		}
		if ( bUp )
		{
			if ( key == g_dragKey )
			{
				g_bIgnore = FALSE;
				if ( g_build.drag == DRAG_MAP )
				{
					BuildDragStop();
					BuildPanel(PANEL_NONE);
				}
				else  BuildDragEnd(pos);
			}
			return TRUE;
		}
		if ( message == WM_MOUSEMOVE && !(fwKeys & g_dragKey) )		// it was released somewhere else
		{
			BuildDragStop();
			BuildButtons();
			return FALSE;
		}
		if ( g_build.drag == DRAG_VIEW )
		{
			if ( abs(pos.x-g_dragPos.x) >= CLICKWAY || abs(pos.y-g_dragPos.y) >= CLICKWAY )  g_build.bMoved = TRUE;
			if ( !g_build.bMoved )  return TRUE;
			move = g_dragLast-pos;
			g_dragLast = pos;
			m_pDecor->ScrollView(move.x, move.y);
			return TRUE;
		}
		if ( g_build.drag == DRAG_OBJECT )
		{
			if ( abs(pos.x-g_dragPos.x) >= CLICKWAY || abs(pos.y-g_dragPos.y) >= CLICKWAY )  g_build.bMoved = TRUE;
			return TRUE;
		}
		if ( g_build.drag == DRAG_MAP )
		{
			BuildMapGo(GetPanelPos(pos));
			return TRUE;
		}
		m_pDecor->SetCelHiliFromScreenPos(m_pDecor->ViewLimitPos(pos));
		return TRUE;
	}

	if ( bUp )
	{
		ColorDrag(pos, FALSE);
		if ( !g_bIgnore )  return FALSE;
		g_bIgnore = FALSE;
		return TRUE;
	}
	if ( BuildIsMenu() )  return TRUE;		// see ItemsMouse
	if ( g_build.panel != PANEL_NONE )
	{
		g_panelMouse = GetPanelPos(pos);
		if ( bDown )
		{
			g_bIgnore = TRUE;
			BuildPanelPress(g_panelMouse, key);
		}
		return TRUE;
	}
	if ( bDown && PickPress(pos, key) )
	{
		g_bIgnore = TRUE;
		return TRUE;
	}
	if ( message == WM_MOUSEMOVE && ColorDrag(pos, (fwKeys & MK_LBUTTON) != 0) )  return TRUE;
	if ( bDown && BoxPress(pos, key) )
	{
		g_bIgnore = TRUE;
		return TRUE;
	}
	BoxUpdate(FALSE);
	if ( message == WM_MOUSEMOVE )
	{
		if ( BuildIsPencil() )  PencilMove(pos, fwKeys, BoxHasMouse(pos));
		if ( BoxHasMouse(pos) || JumpHasMouse(pos) )
		{
			m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
			return TRUE;
		}
		if ( !g_bIgnore && g_build.tool == TOOL_ITEM )  return FALSE;
		m_pDecor->SetCelHiliFromScreenPos(pos);		// without painting
		return TRUE;
	}

	if ( message == WM_MBUTTONDOWN && BuildIsFree() && g_build.tool == TOOL_ITEM && m_pDecor->BuildDragBegin(pos) )
	{
		BuildDragStart(DRAG_OBJECT, key, pos, fwKeys);
		return TRUE;
	}
	if ( message == WM_MBUTTONDOWN || (message == WM_LBUTTONDOWN && g_bSpace) )
	{
		BuildDragStart(DRAG_VIEW, key, pos, fwKeys);
		return TRUE;
	}
	if ( message == WM_LBUTTONDOWN )  return BuildPress(pos, fwKeys);
	if ( message == WM_RBUTTONDOWN )  return BuildPressRight(pos, fwKeys);
	return FALSE;
}

BOOL CEvent::BuildWheel(int turn, int fwKeys)
{
	int		way;

	if ( m_phase != WM_PHASE_BUILD )  return FALSE;
	PileClose();
	if ( NpcEditWheel(turn) || BoxWheel(turn) || SideWheel(turn) || ViewWheel(turn) )  return TRUE;
	g_wheel += turn;
	if ( g_build.panel != PANEL_NONE || (fwKeys & MK_CONTROL) )
	{
		while ( abs(g_wheel) >= WHEEL_DELTA )
		{
			way = (g_wheel > 0) ? 1 : -1;
			g_wheel -= way*WHEEL_DELTA;
			if ( g_build.panel == PANEL_PIECES )  BuildPiecePage(-way);
			if ( g_build.panel == PANEL_ITEMS )   ItemsNext(-way);
			if ( g_build.panel != PANEL_NONE )  continue;
			if ( !GetOriginalView() )  StepZoom(way);
			ShowViewText();
		}
		return TRUE;
	}

	way = BuildGetWay(-g_wheel*WHEELWAY/WHEEL_DELTA);
	g_wheel = 0;
	if ( (fwKeys & MK_SHIFT) || !m_pDecor->BuildCanScroll(TRUE) )  m_pDecor->ScrollView(way, 0);
	else                                                           m_pDecor->ScrollView(0, way);
	m_pDecor->SetCelHiliFromScreenPos(g_build.mouse);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The keys. Returns TRUE if this one is for something new.

BOOL CEvent::BuildKey(WPARAM key, LPARAM lParam)
{
	static const struct
	{
		char	key;
		int		message;
	}
	table_key[] =		// these do the same as their tile in the menus of buildtool.cpp
	{
		{ 'I', WM_BUILDPICK },
		{ 'P', WM_BUILDPENCIL },
		{ 'F', WM_BUILDFILL },
		{ 'D', WM_BUILDLINE },
		{ 'S', WM_BUILDAREA },
		{ 'R', WM_BUILDPIECES },
		{ 'X', WM_BUILDPLACE },
		{ 'A', WM_BUILDCOUNT },
		{ 'Y', WM_BUILDLAYERS },
		{ 'K', WM_BUILDCHECK },
		{ 'O', WM_BUILDVERSIONS },
		{ 'L', WM_BUILDLOCK },
		{ 'G', WM_BUILDGRID },
		{ 'M', WM_BUILDFREE },
		{ 'B', WM_BUILDSTACK },
		{ 'N', WM_BUILDCORNER },
		{ 'U', WM_BUILDSTATUS },
		{ 'W', WM_BUILDTRACE },
		{ 'Z', WM_BUILDPICTURE },
	};
	BOOL	bCtrl = TourIsOn() ? TourHasCtrl() : ((m_keyPress & KEY_JUMP) || GetKeyState(VK_CONTROL) < 0);
	int		held = g_held;
	BOOL	bRepeat = (lParam & KEYREPEAT) != 0;
	int		number, i, step;

	if ( key == VK_ESCAPE && !TourIsOn() )  g_held = 0;		// whatever it closes, no stroke goes on after it
	if ( PileIsOpen() && key != VK_CONTROL && key != VK_SHIFT )
	{
		PileClose();
		if ( key == VK_ESCAPE )  return TRUE;
	}
	if ( ItemsKey(key) )  return TRUE;
	if ( g_build.panel != PANEL_NONE )
	{
		if ( key == VK_ESCAPE || key == VK_RETURN )
		{
			BuildPanel(PANEL_NONE);
			return TRUE;
		}
		if ( g_build.panel == PANEL_PIECES && (key == VK_PRIOR || key == VK_LEFT || key == VK_UP) )
		{
			BuildPiecePage(-1);
			return TRUE;
		}
		if ( g_build.panel == PANEL_PIECES && (key == VK_NEXT || key == VK_RIGHT || key == VK_DOWN) )
		{
			BuildPiecePage(1);
			return TRUE;
		}
	}
	if ( bCtrl && g_build.panel == PANEL_NONE && (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN) )
	{
		step = (TourIsOn() ? TourHasShift() : GetKeyState(VK_SHIFT) < 0) ? 8 : 1;
		if ( g_build.drag == DRAG_NONE )  PlaceNudge(POINT((key == VK_LEFT) ? -step : (key == VK_RIGHT) ? step : 0, (key == VK_UP) ? -step : (key == VK_DOWN) ? step : 0));
		return TRUE;
	}
	switch ( key )
	{
		case VK_SPACE:
			g_bSpace = TRUE;
			return TRUE;
		case VK_TAB:
			if ( !bRepeat )  BuildButton(WM_BUILDMAP);
			return TRUE;
		case VK_F1:
			if ( !bRepeat )  BuildButton(WM_BUILDHELP);
			return TRUE;
		case VK_F2:
			if ( bRepeat || g_build.drag != DRAG_NONE || !BuildHasLatest() )  return TRUE;
			BuildButton(WM_BUILDHUB);		// all letters have something to do already
			BuildClick();
			return TRUE;
		case VK_ESCAPE:
			if ( g_build.drag != DRAG_NONE )
			{
				BuildDragStop();
				g_bIgnore = TRUE;
				BuildButtons();
				return TRUE;
			}
			if ( !TourIsOn() && (held & (MK_LBUTTON|MK_RBUTTON)) )
			{
				BuildRelease();		// it only ends the stroke
				return TRUE;
			}
			if ( g_build.tool == TOOL_ITEM && SideGet() != SIDE_NONE )
			{
				SideTurn(SideGet());
				return TRUE;
			}
			if ( g_build.tool == TOOL_ITEM )  return FALSE;
			BuildEnd();
			return TRUE;
		case VK_DELETE:
			if ( !g_build.bArea )  return FALSE;
			BuildEraseArea();
			return TRUE;
	}

	if ( m_posCheat > 0 && GetTickCount()-g_cheatTime > CHEATPAUSE )  m_posCheat = 0;

	number = (key >= '1' && key < '1'+NBRECENT) ? key-'1' : (key >= VK_NUMPAD1 && key < VK_NUMPAD1+NBRECENT) ? key-VK_NUMPAD1 : -1;
	if ( number != -1 && !bCtrl && !(m_posCheat > 0 && IsCheatKey((char)('1'+number))) )
	{
		if ( !bRepeat && BuildUseRecent(number) )  BuildClick();
		m_posCheat = 0;
		return TRUE;
	}

	if ( key == 'E' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('E')) )
	{
		if ( bRepeat || g_build.drag != DRAG_NONE )  return FALSE;
		if ( g_build.panel == PANEL_ITEMS )  BuildPanel(PANEL_NONE), BuildClick();
		else if ( g_build.panel == PANEL_LOOKS )  ItemsOpen(LooksGetMenu());
		else                                 ItemsOpen(max(m_menuIndex, 1));
		return FALSE;	// it can be the first letter of a cheat
	}

	if ( key == 'C' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('C')) )
	{
		if ( !bRepeat && BuildIsPencil() )  PencilTurn();
		else if ( !bRepeat && BoxPaint() )  BuildClick();
		return FALSE;	// it can be the first letter of a cheat
	}

	if ( key == 'Q' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('Q')) )
	{
		if ( !bRepeat && g_build.drag == DRAG_NONE && g_build.panel == PANEL_NONE && !MouseOnButton(g_build.mouse) )
		{
			BuildPickItem(g_build.mouse);	// like the middle button, but also with all other tools
		}
		return FALSE;	// it can be the first letter of a cheat
	}

	for ( i=0 ; i<sizeof(table_key)/sizeof(table_key[0]) ; i++ )
	{
		if ( key != (WPARAM)table_key[i].key || bCtrl || (m_posCheat > 0 && IsCheatKey(table_key[i].key)) )  continue;
		if ( !bRepeat && g_build.drag == DRAG_NONE && (key != 'P' || BuildHasPaint()) )
		{
			BuildButton(table_key[i].message);
			BuildClick();
		}
		return FALSE;	// it can be the first letter of a cheat
	}

	if ( key == 'J' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('J')) )
	{
		if ( g_build.drag == DRAG_NONE )
		{
			CountJump((GetKeyState(VK_SHIFT) < 0) ? -1 : 1);
			BuildClick();
		}
		return FALSE;
	}

	if ( key == 'V' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('V')) )
	{
		if ( !bRepeat && g_build.drag == DRAG_NONE )  LooksTurn();
		return FALSE;	// it can be the first letter of a cheat
	}

	if ( key == 'H' && !bCtrl && !(m_posCheat > 0 && IsCheatKey('H')) )
	{
		if ( !bRepeat )
		{
			g_bHideTools = !g_bHideTools;
			BuildClick();
			BuildShow();
			ShowNote(g_bHideTools ? TX_BUILDHIDDEN : 0);
		}
		return FALSE;	// it can be the first letter of a cheat
	}

	if ( !bCtrl || (key != 'A' && key != 'C' && key != 'X' && key != 'V' && key != 'M' && key != 'R' && key != 'T') )  return FALSE;
	m_posCheat = 0;
	if ( bRepeat || g_build.drag != DRAG_NONE )  return TRUE;
	switch ( key )
	{
		case 'A':
			BuildSetTool(TOOL_AREA);
			g_build.area  = m_pDecor->BuildGetAll();
			g_build.bArea = TRUE;
			break;
		case 'C':
		case 'X':
			if ( !g_build.bArea )  return TRUE;
			BuildCopyArea(key == 'X');
			break;
		case 'V':
			if ( g_clip.dim.x == 0 )  return TRUE;
			BuildTakePiece(&g_clip);
			break;
		case 'M':
			BuildMirror();
			break;
		case 'R':
			BuildTurn();
			break;
		case 'T':
			BuildClick();
			BuildTest(m_pDecor->ScreenPosToCelPos(g_build.mouse));
			return TRUE;
	}
	BuildClick();
	BuildShow();
	return TRUE;
}

void CEvent::BuildKeyUp(WPARAM key)
{
	if ( key == VK_SPACE )  g_bSpace = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// The panels

// How large a cell is, so that all of it can be seen. Only a large level or piece gets less than a pixel for it.

double GetFitCell(POINT dim, int width, int height, int most)
{
	double	cell = min((double)width/dim.x, (double)height/dim.y);

	return (cell >= 1) ? min((int)cell, most) : cell;
}

POINT BuildMapGetDim(double cell)
{
	return POINT(max((int)(g_map.dim.x*cell+0.5), 1), max((int)(g_map.dim.y*cell+0.5), 1));
}

static POINT GetMapPos()
{
	POINT	dim = BuildMapGetDim(g_mapCell);

	return POINT(MAPLEFT+(MAPDIM-dim.x)/2, MAPTOP+(MAPDIM-dim.y)/2);
}

void CEvent::BuildMapGo(POINT pos)
{
	if ( g_mapCell <= 0 )  return;
	pos = pos-GetMapPos();
	pos.x = min(max((int)(pos.x/g_mapCell), 0), g_map.dim.x-1);
	pos.y = min(max((int)(pos.y/g_mapCell), 0), g_map.dim.y-1);
	m_pDecor->BuildLookAt(pos);
}

// Reads the pieces of this page.

void CEvent::BuildListPieces()
{
	int		i;

	g_nbList = PieceList(g_list, MAXPIECE);
	g_page   = min(max(g_page, 0), max(g_nbList-1, 0)/NBSHOWN);
	for ( i=0 ; i<NBSHOWN ; i++ )
	{
		g_shownDim[i] = POINT(0, 0);
		if ( g_page*NBSHOWN+i >= g_nbList || !PieceRead(g_list[g_page*NBSHOWN+i], &g_part) )  continue;
		g_shownDim[i] = m_pDecor->BuildThumb(1+i, &g_part, GetFitCell(g_part.dim, THUMBDX, THUMBDY, 16));
	}
}

void CEvent::BuildPiecePage(int step)
{
	int		page = min(max(g_page+step, 0), max(g_nbList-1, 0)/NBSHOWN);

	if ( page == g_page )  return;
	g_page   = page;
	g_delete = -1;
	BuildClick();
	BuildListPieces();
}

static RECT GetTile(int i)
{
	POINT	pos = POINT(TILELEFT+i%SHOWNX*TILEDX, TILETOP+i/SHOWNX*TILEDY);

	return RECT(pos.x, pos.y, pos.x+TILEDX-6, pos.y+TILEDY-6);
}

static RECT GetCross(int i)
{
	RECT	rect = GetTile(i);

	return RECT(rect.right-CROSSDIM, rect.top, rect.right, rect.top+CROSSDIM);
}

static int GetTileAt(POINT pos)
{
	int		i;

	for ( i=0 ; i<NBSHOWN && g_page*NBSHOWN+i<g_nbList ; i++ )
	{
		if ( IsInRect(GetTile(i), pos) )  return i;
	}
	return -1;
}

static RECT GetPageButton(int way)
{
	return (way < 0) ? RECT(190, 424, 230, 452) : RECT(370, 424, 410, 452);
}

// For the tutorial. value: which piece, or a cell of the level.

BOOL PanelGetSpot(int spot, POINT value, POINT* pPos)
{
	RECT	rect;

	if ( spot == SPOT_PIECE && g_build.panel == PANEL_PIECES && value.x < min(g_nbList, NBSHOWN) )
	{
		rect  = GetTile(value.x);
		*pPos = GetPanelOrigin()+POINT((rect.left+rect.right)/2, (rect.top+rect.bottom)/2);
		return TRUE;
	}
	if ( spot == SPOT_MAP && g_build.panel == PANEL_MAP && g_mapTime != 0 )
	{
		*pPos = GetPanelOrigin()+GetMapPos()+POINT((int)((value.x+0.5)*g_mapCell), (int)((value.y+0.5)*g_mapCell));
		return TRUE;
	}
	return FALSE;
}

// What the player has used and copied, while the tutorial does this too (buildtour.h)

void CEvent::BuildTour(int what)
{
	static Recent		recent[NBRECENT];
	static int			recentTime;
	static BOOL			bHideTools;
	static BuildPiece*	pClip = NULL;

	if ( what == TOUR_KEEP )
	{
		memcpy(recent, g_recent, sizeof(recent));
		recentTime = g_recentTime;
		bHideTools = g_bHideTools;
		pClip = (g_clip.dim.x != 0) ? (BuildPiece*)malloc(sizeof(BuildPiece)) : NULL;
		if ( pClip != NULL )  *pClip = g_clip;
	}
	SideTour(what);
	if ( what == TOUR_CLEAN )
	{
		ZeroMemory(g_recent, sizeof(g_recent));
		g_recentTime = 0;
		g_bHideTools = FALSE;
		g_clip.dim   = POINT(0, 0);
	}
	if ( what == TOUR_BACK )
	{
		memcpy(g_recent, recent, sizeof(recent));
		g_recentTime = recentTime;
		g_bHideTools = bHideTools;
		if ( pClip != NULL )  g_clip = *pClip;
		else                  g_clip.dim = POINT(0, 0);
		free(pClip);
		pClip = NULL;
	}
}

void CEvent::BuildPanelPress(POINT pos, int key)
{
	int		i, number;

	if ( key != MK_LBUTTON || !IsInRect(table_panel[g_build.panel], pos) )
	{
		BuildPanel(PANEL_NONE);
		return;
	}
	if ( g_build.panel == PANEL_MAP )
	{
		if ( !IsInRect(RECT(MAPLEFT, MAPTOP, MAPLEFT+MAPDIM, MAPTOP+MAPDIM), pos) )  return;
		BuildDragStart(DRAG_MAP, MK_LBUTTON, g_build.mouse, 0);
		BuildClick();
		BuildMapGo(pos);
	}
	if ( g_build.panel == PANEL_HELP )  BuildPanel(PANEL_NONE);
	if ( g_build.panel == PANEL_AI )    AiPress(pos);
	if ( g_build.panel != PANEL_PIECES )  return;

	if ( IsInRect(GetPageButton(-1), pos) )  BuildPiecePage(-1);
	if ( IsInRect(GetPageButton(1), pos) )   BuildPiecePage(1);
	i = GetTileAt(pos);
	if ( i == -1 )  return;
	BuildClick();
	number = g_list[g_page*NBSHOWN+i];
	if ( IsInRect(GetCross(i), pos) )
	{
		if ( g_delete != number )
		{
			g_delete = number;
			return;
		}
		g_delete = -1;
		PieceDelete(number);
		BuildListPieces();
		return;
	}
	if ( !PieceRead(number, &g_clip) )  return;		// a damaged file
	BuildTakePiece(&g_clip);
}

static void DrawLine(CPixmap* pPixmap, POINT origin, int x, int y, int text, int font, int value = 0, int value2 = 0)
{
	char	res[100], line[150];

	LoadString(text, res, sizeof(res));
	sprintf(line, res, value, value2);
	DrawText(pPixmap, POINT(origin.x+x, origin.y+y), line, font);
}

static void DrawMark(CPixmap* pPixmap, POINT pos, COLORREF color, int size = 3)
{
	pPixmap->FillPart(RECT(pos.x-size-1, pos.y-size-1, pos.x+size+1, pos.y+size+1), RGB(0, 0, 0));
	pPixmap->FillPart(RECT(pos.x-size, pos.y-size, pos.x+size, pos.y+size), color);
}

#define COLORSTART		RGB(255, 230, 60)
#define COLORGOAL		RGB(255, 70, 60)
#define COLORCHEST		RGB(90, 200, 255)

// The whole level as a small picture. *pCell: how large a cell is in it

void CEvent::BuildMapRead(int thumb, int width, int height, double* pCell)
{
	m_pDecor->BuildCopy(m_pDecor->BuildGetAll(), &g_map, TRUE);
	*pCell = GetFitCell(g_map.dim, width, height, 32);
	m_pDecor->BuildThumb(thumb, &g_map, *pCell);
}

// What matters most, and what is seen now

void CEvent::BuildMapMarks(POINT pos, double cell, int size)
{
	POINT	mark, dim = BuildMapGetDim(cell);
	RECT	view, map = RECT(pos.x, pos.y, pos.x+dim.x, pos.y+dim.y);
	int		i;

	for ( i=0 ; i<g_map.nbObject ; i++ )
	{
		if ( g_map.object[i].type != TYPE_TRESOR && g_map.object[i].type != TYPE_GOAL && g_map.object[i].type != TYPE_CLE )  continue;
		mark = POINT(pos.x+(int)((g_map.object[i].posStart.x+DIMOBJX/2)*cell/DIMOBJX), pos.y+(int)((g_map.object[i].posStart.y+DIMOBJY/2)*cell/DIMOBJY));
		DrawMark(m_pPixmap, mark, (g_map.object[i].type == TYPE_TRESOR) ? COLORCHEST : COLORGOAL, size);
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(g_map.starts & 1<<i) )  continue;
		mark = POINT(pos.x+(int)((g_map.startPos[i].x+DIMOBJX/2)*cell/DIMOBJX), pos.y+(int)((g_map.startPos[i].y+DIMOBJY/2)*cell/DIMOBJY));
		DrawMark(m_pPixmap, mark, COLORSTART, size);
	}

	view = m_pDecor->BuildGetView();
	view = RECT(pos.x+(int)(view.left*cell/DIMOBJX), pos.y+(int)(view.top*cell/DIMOBJY), pos.x+(int)(view.right*cell/DIMOBJX), pos.y+(int)(view.bottom*cell/DIMOBJY));
	if ( IntersectRect(&view, &view, &map) )  m_pPixmap->DrawFrame(view, RGB(255, 255, 255));
}

void CEvent::BuildDrawMap(POINT origin)
{
	static const int		text[3]  = { TX_BUILDMAPSTART, TX_BUILDMAPGOAL, TX_BUILDMAPCHEST };
	static const COLORREF	color[3] = { COLORSTART, COLORGOAL, COLORCHEST };
	POINT		pos;
	int			i, x;

	if ( g_mapTime == 0 || GetTickCount()-g_mapTime > (DWORD)((g_mapCell < 1) ? MAPTIMELARGE : MAPTIME) )
	{
		BuildMapRead(THUMBMAP, MAPDIM, MAPDIM, &g_mapCell);
		g_mapTime = max(GetTickCount(), (DWORD)1);
	}
	pos = GetMapPos()+origin;
	m_pPixmap->ThumbDraw(THUMBMAP, pos);
	BuildMapMarks(pos, g_mapCell, 3);

	x = MAPLEFT+20;
	for ( i=0 ; i<3 ; i++ )
	{
		DrawMark(m_pPixmap, POINT(origin.x+x, origin.y+447), color[i]);
		DrawLine(m_pPixmap, origin, x+12, 439, text[i], FONTWHITE);
		x += 130;
	}
}

void CEvent::BuildDrawPieces(POINT origin)
{
	POINT	pos;
	RECT	tile;
	int		i, over = GetTileAt(g_panelMouse), nbPage = max(g_nbList-1, 0)/NBSHOWN+1;

	DrawLine(m_pPixmap, origin, TILELEFT, 36, TX_BUILDPIECES, FONTGOLD);
	if ( g_nbList == 0 )
	{
		DrawLine(m_pPixmap, origin, TILELEFT, 80, TX_BUILDNOPIECE1, FONTWHITE);
		DrawLine(m_pPixmap, origin, TILELEFT, 100, TX_BUILDNOPIECE2, FONTWHITE);
		return;
	}
	for ( i=0 ; i<NBSHOWN && g_page*NBSHOWN+i<g_nbList ; i++ )
	{
		tile = GetTile(i);
		OffsetRect(&tile, origin.x, origin.y);
		m_pPixmap->FillPart(tile, (i == over) ? RGB(255, 220, 110) : RGB(120, 110, 90), 110);
		pos = POINT((tile.left+tile.right-g_shownDim[i].x)/2, (tile.top+tile.bottom-g_shownDim[i].y)/2);
		if ( g_shownDim[i].x != 0 )  m_pPixmap->ThumbDraw(1+i, pos);
		if ( i != over )  continue;
		tile = GetCross(i);
		OffsetRect(&tile, origin.x, origin.y);
		m_pPixmap->FillPart(tile, IsInRect(GetCross(i), g_panelMouse) ? RGB(230, 60, 40) : RGB(150, 60, 50));
		m_pPixmap->DrawCross(tile);
	}
	if ( g_delete != -1 )
	{
		DrawLine(m_pPixmap, origin, TILELEFT, 430, TX_BUILDDELETE, FONTSELECTED);
		return;
	}
	if ( nbPage == 1 )
	{
		DrawLine(m_pPixmap, origin, TILELEFT, 430, TX_BUILDUSEPIECE, FONTWHITE);
		return;
	}
	if ( g_page > 0 )         DrawText(m_pPixmap, POINT(origin.x+205, origin.y+430), (char*)"<", FONTGOLD);
	if ( g_page < nbPage-1 )  DrawText(m_pPixmap, POINT(origin.x+385, origin.y+430), (char*)">", FONTGOLD);
	DrawLine(m_pPixmap, origin, 245, 430, TX_BUILDPAGE, FONTWHITE, g_page+1, nbPage);
}

static const int	table_help[] =		// the text behind each one is next to it
{
	TX_BUILDHELP1, TX_BUILDHELP3, TX_BUILDHELP5, TX_BUILDHELP7, TX_BUILDHELP9, TX_BUILDHELP11, TX_BUILDHELP13, TX_BUILDHELP15,
	TX_BUILDHELP17, TX_BUILDHELP33, TX_BUILDHELP19, TX_BUILDHELP41, TX_BUILDHELP21, TX_BUILDHELP23, TX_BUILDHELP25, TX_BUILDHELP45,
	TX_BUILDHELP27, TX_BUILDHELP39, TX_BUILDHELP53, TX_BUILDHELP43, TX_BUILDHELP37, TX_BUILDHELP29, TX_BUILDHELP31, TX_BUILDHELP49,
	TX_BUILDHELP51, TX_BUILDHELP35, TX_BUILDHELP47
};
#define HELPDY		14
#define NBHELP		(sizeof(table_help)/sizeof(table_help[0]))

void CEvent::BuildDrawHelp(POINT origin)
{
	int		i;

	DrawLine(m_pPixmap, origin, 72, 36, TX_BUILDHELP, FONTGOLD);
	for ( i=0 ; i<NBHELP ; i++ )
	{
		DrawLine(m_pPixmap, origin, 72, 58+i*HELPDY, table_help[i], FONTGOLD);
		DrawLine(m_pPixmap, origin, 236, 58+i*HELPDY, table_help[i]+1, FONTWHITE);
	}
}

void CEvent::BuildDrawPanel()
{
	POINT	origin;
	RECT	rect;

	if ( m_phase != WM_PHASE_BUILD )  return;
	if ( NpcEditIsOpen() )
	{
		NpcEditDraw();
		return;
	}
	ViewDraw();
	if ( g_build.panel == PANEL_NONE )  SideDraw();
	PileDraw();
	BoxDraw();
	PickUpdate();
	if ( g_build.panel == PANEL_NONE )  return;
	if ( BuildIsMenu() )
	{
		m_pPixmap->ToolsBegin();
		if ( g_build.panel == PANEL_ITEMS )       ItemsDraw();
		else if ( g_build.panel == PANEL_LOOKS )  LooksDraw();
		else                                      ToolsDraw();
		m_pPixmap->ToolsEnd();
		return;
	}
	m_pPixmap->HudBegin();
	origin = GetPanelOrigin();
	rect   = table_panel[g_build.panel];
	OffsetRect(&rect, origin.x, origin.y);
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 236);
	if ( g_build.panel == PANEL_MAP )     BuildDrawMap(origin);
	if ( g_build.panel == PANEL_PIECES )  BuildDrawPieces(origin);
	if ( g_build.panel == PANEL_HELP )    BuildDrawHelp(origin);
	if ( g_build.panel == PANEL_AI )      AiDraw(origin, g_panelMouse);
	m_pPixmap->HudEnd();
}
