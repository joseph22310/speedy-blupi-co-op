// BuildTool.cpp
//

#include <windows.h>
#include <stdio.h>
#include "aihelp.h"
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildtour.h"
#include "buildview.h"
#include "def.h"
#include "event.h"
#include "joint.h"
#include "mapfile.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: two small menus of the editor, at the lower right. The first one has the tools, the second one has the
// options. That way, only a few buttons are always there. Like the menus of the items, they have the size of the buttons.
//
// The button of the tools shows which one is in use. The one of the options is pressed if one of them isn't the usual one. A
// click on a tool closes its menu; the options stay open, because one can change several of them. The letter in a corner is
// the key that does the same.

#define NBTILEX			5			// in a row
#define TILEDX			92
#define TILEDY			68
#define TILEDYSTATE		80			// with a line for what is chosen now
#define TILEGAP			4
#define PICTUREDIM		40
#define PANELEDGE		8
#define PANELHEAD		21			// its name
#define PANELFOOT		18			// what the tile is for
#define PANELABOVE		6			// from the buttons
#define TAGDY			12			// the key
#define MAXTOOL			20

struct ToolTile
{
	int			message;			// WM_BUILD...
	int			icon;
	int			name;
	int			tip;
	const char*	pKey;
};

static const ToolTile	table_tool[] =
{
	{ WM_BUILDPICK,		IC_BT_PICK,		TX_TOOLPICK,	TX_PICKTIP,		"I" },
	{ WM_BUILDPENCIL,	IC_BT_PENCIL,	TX_TOOLPENCIL,	TX_PENCILTIP,	"P" },
	{ WM_BUILDFILL,		IC_BT_FILL,		TX_TOOLFILL,	TX_FILLTIP,		"F" },
	{ WM_BUILDLINE,		IC_BT_LINE,		TX_TOOLLINE,	TX_LINETIP,		"D" },
	{ WM_BUILDAREA,		IC_BT_AREA,		TX_BUILDAREA,	TX_TOOLAREATIP,	"S" },
	{ WM_BUILDPIECES,	IC_BT_PIECES,	TX_BUILDPIECES,	TX_TOOLPIECETIP, "R" },
	{ WM_BUILDLOOKS,	IC_BT_LOOKS,	TX_TOOLLOOKS,	TX_LOOKSTIP,	"V" },
	{ WM_BUILDPLACE,	IC_BT_PLACE,	TX_TOOLPLACE,	TX_PLACETIP,	"X" },
	{ WM_BUILDHUB,		IC_BT_HUB,		TX_HUBWINDOW,	TX_HUBTIP,		"F2" },
	{ WM_BUILDCOUNT,	IC_BT_COUNT,	TX_TOOLCOUNT,	TX_COUNTTIP,	"A" },
	{ WM_BUILDCHECK,	IC_BT_CHECK,	TX_TOOLCHECK,	TX_CHECKTIP,	"K" },
	{ WM_BUILDMAP,		IC_BT_MAP,		TX_TOOLMAP,		TX_BUILDMAP,	"Tab" },
	{ WM_BUILDHERE,		IC_BT_TESTHERE,	TX_BUILDHERE,	TX_TOOLHERETIP,	NULL },
	{ WM_BUILDVERSIONS,	IC_BT_VERSIONS,	TX_TOOLVERSIONS,	TX_VERSIONSTIP,	"O" },
	{ WM_BUILDPICTURE,	IC_BT_PICTURE,	TX_TOOLPICTURE,	TX_PICTURETIP,	"Z" },
	{ WM_BUILDTOUR,		IC_BT_TOUR,		TX_TOOLTOUR,	TX_TOURTIP,		NULL },
	{ WM_BUILDAI,		IC_BT_AI,		TX_TOOLAI,		TX_AITIP,		NULL },
	{ 0 }
};

static const ToolTile	table_option[] =
{
	{ WM_BUILDLOCK,		IC_BT_UNLOCK,	TX_OPTLOCK,		TX_LOCKTIP,		"L" },
	{ WM_BUILDGRID,		IC_BT_GRID64,	TX_OPTGRID,		TX_OPTGRIDTIP,	"G" },
	{ WM_BUILDFREE,		IC_BT_FREE,		TX_OPTFREE,		TX_BUILDFREE,	"M" },
	{ WM_BUILDSTACK,	IC_BT_STACK,	TX_OPTSTACK,	TX_BUILDSTACK,	"B" },
	{ WM_BUILDSPEED,	IC_BT_SPEED1,	TX_BUILDSPEED,	TX_OPTSPEEDTIP,	NULL },
	{ WM_BUILDCORNER,	IC_BT_CORNER,	TX_OPTCORNER,	TX_CORNERTIP,	"N" },
	{ WM_BUILDSTATUS,	IC_BT_STATUS,	TX_OPTSTATUS,	TX_STATUSTIP,	"U" },
	{ WM_BUILDTRACE,	IC_BT_TRACE,	TX_OPTTRACE,	TX_TRACETIP,	"W" },
	{ WM_BUILDLAYERS,	IC_BT_LAYERS,	TX_LAYERS,		TX_LAYERSTIP,	"Y" },
	{ 0 }
};

// The selected objects are lined up: see buildplace.cpp. This menu is where the buttons of the area are, and it stays open too.

#define ALIGNTILE		1			// message: ALIGN_...+ALIGNTILE

static const ToolTile	table_align[] =
{
	{ ALIGNTILE+ALIGN_LEFT,		IC_BT_ALIGNLEFT,	TX_ALIGNLEFT,	TX_ALIGNLEFTTIP },
	{ ALIGNTILE+ALIGN_CENTER,	IC_BT_ALIGNCENTER,	TX_ALIGNCENTER,	TX_ALIGNCENTERTIP },
	{ ALIGNTILE+ALIGN_RIGHT,	IC_BT_ALIGNRIGHT,	TX_ALIGNRIGHT,	TX_ALIGNRIGHTTIP },
	{ ALIGNTILE+ALIGN_SPREADX,	IC_BT_ALIGNSPREADX,	TX_ALIGNSPREADX,	TX_ALIGNSPREADXTIP },
	{ ALIGNTILE+ALIGN_GRID,		IC_BT_ALIGNGRID,	TX_ALIGNGRID,	TX_ALIGNGRIDTIP },
	{ ALIGNTILE+ALIGN_TOP,		IC_BT_ALIGNTOP,		TX_ALIGNTOP,	TX_ALIGNTOPTIP },
	{ ALIGNTILE+ALIGN_MIDDLE,	IC_BT_ALIGNMIDDLE,	TX_ALIGNMIDDLE,	TX_ALIGNMIDDLETIP },
	{ ALIGNTILE+ALIGN_BOTTOM,	IC_BT_ALIGNBOTTOM,	TX_ALIGNBOTTOM,	TX_ALIGNBOTTOMTIP },
	{ ALIGNTILE+ALIGN_SPREADY,	IC_BT_ALIGNSPREADY,	TX_ALIGNSPREADY,	TX_ALIGNSPREADYTIP },
	{ 0 }
};

// What should be in the picture: see buildpicture.cpp

#define PICTURETILE		1			// message: PICTURE_...+PICTURETILE

static const ToolTile	table_picture[] =
{
	{ PICTURETILE+PICTURE_ALL,			IC_BT_PICTURE,			TX_PICALL,			TX_PICALLTIP },
	{ PICTURETILE+PICTURE_ALLCLEAR,		IC_BT_PICTURECLEAR,		TX_PICALLCLEAR,		TX_PICALLCLEARTIP },
	{ PICTURETILE+PICTURE_AREA,			IC_BT_PICTUREPART,		TX_PICAREA,			TX_PICAREATIP },
	{ PICTURETILE+PICTURE_AREACLEAR,	IC_BT_PICTUREPARTCLEAR,	TX_PICAREACLEAR,	TX_PICAREACLEARTIP },
	{ PICTURETILE+PICTURE_FOLDER,		IC_BT_OPEN,				TX_PICFOLDER,		TX_PICFOLDERTIP },
	{ 0 }
};

static const ToolTile*	g_tile[MAXTOOL];
static RECT			g_place[MAXTOOL];
static int			g_nbTile = 0;
static RECT			g_rect;
static int			g_over = -1;		// this one is chosen with the mouse or with the keys
static POINT		g_mouse;			// it was here then

/////////////////////////////////////////////////////////////////////////////
// What the buttons and the tiles show

static BOOL IsOption(int message)
{
	const ToolTile*	pTile;

	for ( pTile=table_option ; pTile->message!=0 && pTile->message!=message ; pTile++ );
	return pTile->message != 0;
}

static int GetGridRank()
{
	int		i;

	for ( i=0 ; i<3 && DIMOBJX>>i != BuildGetGrid() ; i++ );
	return i;
}

static BOOL IsOn(int message)
{
	switch ( message )
	{
		case WM_BUILDPICK:		return PickIsOn();
		case WM_BUILDPENCIL:	return g_build.tool == TOOL_PENCIL;
		case WM_BUILDFILL:		return g_build.tool == TOOL_FILL;
		case WM_BUILDAREA:		return g_build.tool == TOOL_AREA;
		case WM_BUILDLINE:		return g_build.tool == TOOL_LINE;
		case WM_BUILDPLACE:		return g_build.tool == TOOL_PLACE;
		case WM_BUILDPIECES:	return g_build.tool == TOOL_PASTE;
		case WM_BUILDHERE:		return g_build.tool == TOOL_HERE;
		case WM_BUILDLOCK:		return BuildIsLock();
		case WM_BUILDGRID:		return GetGridRank() > 0;
		case WM_BUILDFREE:		return BuildIsFree();
		case WM_BUILDSTACK:		return BuildIsStack();
		case WM_BUILDSPEED:		return BuildGetPercent() != 100;
		case WM_BUILDCORNER:	return CornerIsOn();
		case WM_BUILDSTATUS:	return StatusIsOn();
		case WM_BUILDTRACE:		return TraceIsOn();
		case WM_BUILDVERSIONS:	return SideGet() == SIDE_VERSIONS;
		case WM_BUILDCHECK:		return SideGet() == SIDE_CHECK;
		case WM_BUILDCOUNT:		return SideGet() == SIDE_COUNT;
		case WM_BUILDHUB:		return SideGet() == SIDE_HUB;
		case WM_BUILDLAYERS:	return SideGet() == SIDE_LAYERS || LayersAreUsed();
	}
	return FALSE;
}

// These stay open while he goes on with another tool.

static BOOL IsWindow(int message)
{
	return message >= WM_BUILDVERSIONS && message <= WM_BUILDLAYERS;
}

static int GetTileIcon(const ToolTile* pTile)
{
	switch ( pTile->message )
	{
		case WM_BUILDLOCK:		return BuildIsLock() ? IC_BT_LOCK : IC_BT_UNLOCK;
		case WM_BUILDGRID:		return IC_BT_GRID64+GetGridRank();
		case WM_BUILDSPEED:		return IC_BT_SPEED0+BuildGetSpeed();
	}
	return pTile->icon;
}

static void GetTileState(int message, char* pText, int size)
{
	char	format[40];

	switch ( message )
	{
		case WM_BUILDGRID:
			LoadString(TX_OPTPIXEL, format, sizeof(format));
			sprintf(pText, format, BuildGetGrid());
			break;
		case WM_BUILDSPEED:
			sprintf(pText, "%d %%", BuildGetPercent());
			break;
		default:
			LoadString(IsOn(message) ? TX_OPTON : TX_OPTOFF, pText, size);
			break;
	}
}

void CEvent::ToolsShow()
{
	const ToolTile*	pTile;
	CButton*	pButton = BuildGetButton(WM_BUILDTOOLS);
	int			icon = IC_BT_TOOLS;
	BOOL		bOn = FALSE;

	if ( pButton == NULL )  return;
	for ( pTile=table_tool ; pTile->message!=0 ; pTile++ )
	{
		if ( !IsOn(pTile->message) || IsWindow(pTile->message) )  continue;
		if ( !bOn )  icon = pTile->icon;		// the pipette before the pencil that waits for its color
		bOn = TRUE;
	}
	pButton->SetIconMenu(&icon, 1);
	BuildSetState(WM_BUILDTOOLS, bOn || g_build.panel == PANEL_TOOLS);
	for ( bOn=FALSE, pTile=table_option ; pTile->message!=0 ; pTile++ )
	{
		if ( IsOn(pTile->message) )  bOn = TRUE;
	}
	BuildSetState(WM_BUILDOPTIONS, bOn || g_build.panel == PANEL_OPTIONS);
}

/////////////////////////////////////////////////////////////////////////////
// The panel

static int GetTileAt(POINT pos)
{
	int		i;

	for ( i=0 ; i<g_nbTile && !PtInRect(&g_place[i], pos) ; i++ );
	return (i < g_nbTile) ? i : -1;
}

void CEvent::ToolsPlace()
{
	const ToolTile*	pTile = (g_build.panel == PANEL_OPTIONS) ? table_option : (g_build.panel == PANEL_ALIGN) ? table_align : (g_build.panel == PANEL_PICTURE) ? table_picture : table_tool;
	int		dy = (g_build.panel == PANEL_OPTIONS) ? TILEDYSTATE : TILEDY, i, x, y, width, height, bottom;

	g_nbTile = 0;
	for ( ; pTile->message!=0 && g_nbTile<MAXTOOL ; pTile++ )
	{
		if ( pTile->message == WM_BUILDPENCIL && !BuildHasPaint() )  continue;
		if ( pTile->message == WM_BUILDHUB && !BuildHasLatest() )    continue;		// a level of the games, or an old host
		if ( pTile->message == WM_BUILDTOUR && JointIsHere() )       continue;		// the others would see it
		if ( pTile->message == WM_BUILDVERSIONS && JointIsHere() )   continue;		// their host has them
		if ( pTile->message == WM_BUILDAI && !AiIsOn() )             continue;		// see aihelp.h
		g_tile[g_nbTile++] = pTile;
	}
	width  = NBTILEX*TILEDX-TILEGAP+2*PANELEDGE;
	height = PANELEDGE+PANELHEAD+(g_nbTile+NBTILEX-1)/NBTILEX*dy+PANELFOOT+PANELEDGE-2;
	x      = GetButtonPos(GetButtonIndex(WM_PHASE_INFO)).x+DIMBUTTONX+2-width;
	bottom = min(GetButtonPos(GetButtonIndex(WM_BUILDUNDO)).y-PANELABOVE, (int)(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom())-2);
	y      = max(bottom-height, 2);
	if ( g_build.panel == PANEL_ALIGN )
	{
		x = GetButtonPos(GetButtonIndex(WM_BUILDCOPY)).x-4;
		y = GetButtonPos(GetButtonIndex(WM_BUILDCOPY)).y-4;
	}
	g_rect = RECT(x, y, x+width, y+height);
	for ( i=0 ; i<g_nbTile ; i++ )
	{
		x = g_rect.left+PANELEDGE+i%NBTILEX*TILEDX;
		y = g_rect.top+PANELEDGE+PANELHEAD+i/NBTILEX*dy;
		g_place[i] = RECT(x, y, x+TILEDX-TILEGAP, y+dy-TILEGAP);
	}
}

// The buttons: each one opens its panel, or closes it.

void CEvent::ToolsTurn(int panel)
{
	BuildPanel((g_build.panel == panel) ? PANEL_NONE : panel);
	if ( g_build.panel != panel )  return;
	ToolsPlace();
	g_mouse = ViewToTools(g_build.mouse);
	g_over  = GetTileAt(g_mouse);
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
}

void CEvent::ToolsChoose(int tile)
{
	int		message = g_tile[tile]->message;

	if ( g_build.panel == PANEL_ALIGN )
	{
		BuildClick();
		AlignDo(message-ALIGNTILE);
		return;
	}
	if ( g_build.panel == PANEL_PICTURE )
	{
		BuildClick();
		message -= PICTURETILE;
		if ( PictureNeedsArea(message) && !g_build.bArea )  return;		// the text at the bottom says it
		BuildPanel(PANEL_NONE);
		PictureDo(message);
		return;
	}
	if ( !IsOption(message) || IsWindow(message) )  BuildPanel(PANEL_NONE);
	BuildClick();
	BuildButton(message);
}

// Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::ToolsMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN), bIn, bButton;
	POINT	mouse = pos;
	int		menu, tile;

	pos     = ViewToTools(pos);
	bIn     = PtInRect(&g_rect, pos);
	menu    = bIn ? -1 : ItemsGetGroupAt(pos);
	bButton = (!bIn && MouseOnButton(mouse));
	tile    = GetTileAt(pos);
	g_build.mouse = mouse;
	if ( bDown )
	{
		if ( bButton && menu == -1 )  return FALSE;		// these buttons do what they always do
		BuildIgnore();
		if ( menu != -1 )                                    ItemsOpen(menu);
		else if ( message == WM_LBUTTONDOWN && tile != -1 )  ToolsChoose(tile);
		else if ( !bIn || message == WM_RBUTTONDOWN )        BuildPanel(PANEL_NONE);
		return TRUE;
	}
	if ( message != WM_MOUSEMOVE )  return FALSE;
	if ( pos.x != g_mouse.x || pos.y != g_mouse.y )
	{
		g_mouse = pos;
		g_over  = tile;
	}
	if ( !bButton )  BuildNoButton();
	return !bButton;			// the buttons show their names
}

BOOL CEvent::ToolsKey(WPARAM key)
{
	int		step = 0;

	switch ( key )
	{
		case VK_RETURN:
			if ( g_over != -1 )  ToolsChoose(g_over);
			return TRUE;
		case VK_LEFT:	step = -1;			break;
		case VK_RIGHT:	step = 1;			break;
		case VK_UP:		step = -NBTILEX;	break;
		case VK_DOWN:	step = NBTILEX;		break;
		default:		return FALSE;
	}
	if ( g_over == -1 )                                         g_over = 0;
	else if ( g_over+step >= 0 && g_over+step < g_nbTile )      g_over += step;
	return TRUE;
}

// For the tutorial: where the tile with this message is.

BOOL ToolsGetSpot(int spot, int value, POINT* pPos)
{
	int		i;

	if ( spot != SPOT_TOOL || g_build.panel < PANEL_TOOLS )  return FALSE;
	for ( i=0 ; i<g_nbTile && g_tile[i]->message != value ; i++ );
	if ( i == g_nbTile )  return FALSE;
	*pPos = ViewToHud(ToolsToView(POINT((g_place[i].left+g_place[i].right)/2, (g_place[i].top+g_place[i].bottom)/2)));
	return TRUE;
}

void CEvent::ToolsDraw()
{
	char	text[200];
	RECT	rect, tag;
	int		i, width, tip;
	BOOL	bOn, bOptions = (g_build.panel == PANEL_OPTIONS), bAlign = (g_build.panel == PANEL_ALIGN), bPicture = (g_build.panel == PANEL_PICTURE);

	ToolsPlace();		// the size of the window can be another one
	if ( g_over >= g_nbTile )  g_over = -1;
	m_pPixmap->HudCut(g_rect);
	m_pPixmap->DrawPanel(g_rect, COLOREDGE, 250);
	LoadString(bAlign ? TX_TOOLALIGN : bPicture ? TX_TOOLPICTURE : bOptions ? TX_OPTIONS : TX_TOOLS, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_rect.top+PANELEDGE-1), text, FONTGOLD);
	for ( i=0 ; i<g_nbTile ; i++ )
	{
		bOn  = IsOn(g_tile[i]->message);
		rect = g_place[i];
		m_pPixmap->FillPart(rect, (i == g_over || bOn) ? COLOREDGE : RGB(92, 84, 68));
		InflateRect(&rect, bOn ? -2 : -1, bOn ? -2 : -1);
		m_pPixmap->FillPart(rect, (i == g_over) ? RGB(96, 86, 66) : bOn ? RGB(78, 70, 54) : RGB(56, 51, 42));
		rect = g_place[i];
		m_pPixmap->PaintSmall(CHBUTTON, GetTileIcon(g_tile[i])+6, RECT((rect.left+rect.right-PICTUREDIM)/2, rect.top+2, (rect.left+rect.right+PICTUREDIM)/2, rect.top+2+PICTUREDIM-4), 0, 0);
		if ( bOptions )
		{
			GetTileState(g_tile[i]->message, text, sizeof(text));
			BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, rect.bottom-DIMTEXTY-2, text, bOn ? FONTGOLD : FONTWHITE);
			rect.bottom -= DIMTEXTY;
		}
		ItemsDrawName(m_pPixmap, rect, g_tile[i]->name, FONTLITTLE);
		if ( g_tile[i]->pKey == NULL )  continue;
		strcpy(text, g_tile[i]->pKey);
		width = GetTextWidth(text, FONTLITTLE)+8;
		tag   = RECT(rect.right-2-width, rect.top+2, rect.right-2, rect.top+2+TAGDY);
		m_pPixmap->FillPart(tag, RGB(112, 102, 82));
		InflateRect(&tag, -1, -1);
		m_pPixmap->FillPart(tag, RGB(40, 36, 30));
		BoxDrawMiddle(m_pPixmap, (tag.left+tag.right)/2, tag.top-1, text, FONTLITTLE);
	}
	tip = (g_over != -1) ? g_tile[g_over]->tip : 0;
	if ( bPicture && tip != 0 && PictureNeedsArea(g_tile[g_over]->message-PICTURETILE) && !g_build.bArea )  tip = TX_PICNOAREA;
	LoadString((tip != 0) ? tip : bAlign ? TX_ALIGNHELP : bPicture ? TX_PICHELP : bOptions ? TX_OPTIONSHELP : TX_TOOLSHELP, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_rect.bottom-PANELEDGE-PANELFOOT+6), text, FONTWHITE);
}
