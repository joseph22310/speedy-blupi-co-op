// BuildItem.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "buildbox.h"
#include "button.h"
#include "colors.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "hub.h"
#include "game.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "recolor.h"
#include "cannon.h"
#include "resource.h"
#include "submarine.h"
#include "text.h"
#include "view.h"

// Not in the original: the menu with the items of the editor. The buttons at the left are the groups of items. In the
// original, each one opens a row of small buttons. Here, it opens a panel where all items of the group have a large picture,
// in the color that the next one will have, and their name.
//
// It works in both ways: with two clicks, or like in the original, when the button of the mouse is only released on the item.
// The wheel and the keys go to the other groups. An item with several looks has their number in its corner: a click on it, or
// the right button on the item, shows them (buildlook.cpp).

#define NBMENU			12			// WM_DECOR1... The first one only deletes
#define NBTILEX			6			// in a row
#define TILEDX			92
#define TILEDY			70			// at most: see g_tileDY
#define TILEDYMIN		47
#define TILEGAP			4
#define PICTUREDX		64			// in a tile
#define TILETEXT		31			// below the picture
#define PANELEDGE		8
#define PANELHEAD		21			// the name of the group
#define PARTHEAD		16			// the name of a part of it
#define PANELFOOT		36			// what the item is for
#define PANELLEFT		4			// from the buttons
#define MAXPART			5
#define MAXTILE			40
#define TAGDX			19			// how many looks an item has: in the corner of its tile
#define TAGDY			12
#define INKLIFT			0xF0E4C0	// the arrows of the lifts

struct ItemPart
{
	int		text;					// its name, or 0
	int		nb;
	int		item[16];				// numbers for CDecor::PlaceDecor1...
};

struct ItemGroup
{
	int			text;				// its name
	int			icon;				// of its button, as long as no item of it is chosen. 0: the usual one
	int			nbPart;				// 0: one part with all of its items
	ItemPart	part[MAXPART];
};

static const ItemGroup table_group[NBMENU] =
{
	{ 0, 0, 0 },
	{ TX_ITEMS2, 31, 0 },
	{ TX_ITEMS3, 0, 0 },
	{ TX_ITEMS4, 22, 0 },
	{ TX_ITEMS5, 137, 0 },
	{ TX_ITEMS6, 8, 0 },
	{ TX_ITEMS7, 21, 2, { { TX_ITEMSLIFTS, 5, { 0, 1, 2, 3, 4 } }, { TX_ITEMSENEMIES, 8, { 5, 6, 7, 8, 9, 10, 11, 12 } } } },
	{ TX_ITEMS8, 7, 0 },
	{ TX_ITEMS9, 125, 0 },
	{ TX_ITEMS10, 24, 0 },
	{ TX_ITEMS11, 11, 0 },
	{ TX_ITEMS12, MENU_CUSTOM+CUSTOM_ICE, 5,
	{
		{ TX_CUSTOMROW1, 6, { CUSTOM_WATER, CUSTOM_WATER+1, CUSTOM_WATER+2, CUSTOM_WATER+3, CUSTOM_AIR, CUSTOM_SUBMARINE } },
		{ TX_CUSTOMROW2, 13, { CUSTOM_WALLBOMB, CUSTOM_SAW, CUSTOM_NESTBIRD, CUSTOM_NESTWASP, CUSTOM_SLIME, CUSTOM_FISH, CUSTOM_CANNON,
			CUSTOM_FIELD, CUSTOM_LIGHTNING, CUSTOM_SLIMEBOMB, CUSTOM_SLIMEMOVE, CUSTOM_ELECBOMB, CUSTOM_ELECMOVE } },
		{ TX_CUSTOMROW3, 6, { CUSTOM_TIMED, CUSTOM_TEAMSWITCH, CUSTOM_TEAMDOOR, CUSTOM_ONEWAY, CUSTOM_KEY, CUSTOM_KEYDOOR } },
		{ TX_CUSTOMROW4, 8, { CUSTOM_GHOST, CUSTOM_ICE, CUSTOM_GRAVITY, CUSTOM_SPRING, CUSTOM_HEAVY, CUSTOM_CHEST, CUSTOM_ENTER, CUSTOM_EXIT } },
		{ TX_CUSTOMROW5, 6, { CUSTOM_HUBLEVEL, CUSTOM_HUBWORLD, CUSTOM_HUBGATE, CUSTOM_HUBBACK, CUSTOM_SIGN, CUSTOM_NPC } },
	} },
};

// In a small window, the tiles are lower if there are many rows of them (see g_tileDY). CUSTOM_SLIME is only there together with
// a host who has an old version: then the newest ones are not (see BuildFindMenu).

// What the items look like in the level: BIG for the blocks of m_bigDecor, OBJ for the objects. Those that are not here have
// the picture of their button.

#define BLOCK(icon)		{ CHOBJECT, icon }
#define BIG(icon)		{ CHEXPLO, icon }
#define OBJ(icon)		{ CHELEMENT, icon }
#define USUAL			{ -1, 0 }
#define MAXLOOK			14

static const int	table_look[NBMENU-1][MAXLOOK][2] =
{
	{ USUAL },
	{ BIG(20), BIG(16), BIG(23), BLOCK(203), BIG(26), BIG(28), BIG(45), BIG(66), BIG(87), BLOCK(76), BLOCK(403) },
	{ BLOCK(10), BLOCK(19), BLOCK(15), BLOCK(73), BLOCK(78), BLOCK(87), BLOCK(85), BLOCK(252) },
	{ BLOCK(153), BLOCK(75), BLOCK(185), BLOCK(301), BLOCK(337), BLOCK(248), BLOCK(339), BLOCK(361), BLOCK(157), BLOCK(92) },
	{ BLOCK(387), BLOCK(398), BLOCK(186), BLOCK(193), BLOCK(283), BLOCK(139), BLOCK(41), BLOCK(215), BLOCK(223), USUAL, BLOCK(48) },
	{ OBJ(12), OBJ(48), OBJ(256), BLOCK(68), BLOCK(126), USUAL, BLOCK(373), BLOCK(406), BLOCK(378), OBJ(187), BLOCK(304), BLOCK(317), BLOCK(CEL_LAVAFIRST) },
	{ USUAL, USUAL, USUAL, USUAL, BLOCK(311), OBJ(65), OBJ(82), OBJ(90), OBJ(203), OBJ(244), OBJ(69), { CHBLUPI1, 75 }, { CHBLUPI1, 240 } },
	{ OBJ(0), OBJ(21), OBJ(136), OBJ(144), OBJ(178), OBJ(177), BLOCK(238), USUAL, OBJ(252), OBJ(ICON_SHIELDFIRST+3) },
	{ OBJ(209), BLOCK(334), BLOCK(421), BLOCK(330), BLOCK(202), BLOCK(211), BLOCK(324), BLOCK(364), BLOCK(32), BLOCK(2) },
	{ OBJ(208), OBJ(68), OBJ(129), OBJ(89), OBJ(167) },
	{ OBJ(29) },
};

// Names that say it better than those of the original. Those of the last group are only shorter.

static const int	table_name[][3] =		// menu, item
{
	{ 1, 5, TX_ITEMMACHINE }, { 1, 6, TX_ITEMTOYS }, { 1, 7, TX_ITEMCURTAIN }, { 1, 8, TX_ITEMSTATUE }, { 1, 9, TX_ITEMSUPPORT },
	{ 3, 7, TX_ITEMSLIME },
	{ 4, 1, TX_ITEMPALACE },
	{ 5, 6, TX_ITEMTRAP1 }, { 5, 7, TX_ITEMTRAP2 },
	{ 6, 11, TX_ITEMHELICO }, { 6, 12, TX_ITEMTANK },
	{ 7, 2, TX_ITEMLOLLIPOP },
	{ 8, 2, TX_ITEMCHESTDOOR }, { 8, 6, TX_ITEMVANISH },
	{ MENUCUSTOM, CUSTOM_ENTER, TX_ITEMENTER }, { MENUCUSTOM, CUSTOM_EXIT, TX_ITEMEXIT },
};

struct ItemTile
{
	int		item;
	RECT	rect;
};

static int		g_menu = 1;			// the group that is shown
static RECT		g_rect;
static ItemTile	g_tile[MAXTILE];
static int		g_nbTile = 0;
static int		g_tileDY = TILEDY;	// from one row to the next: as much as there is room for
static int		g_head[MAXPART];	// where the name of each part is
static int		g_over = -1;		// this tile is chosen with the mouse or with the keys
static POINT	g_mouse;			// it was here then
static BOOL		g_bPressed = FALSE;	// the button of the mouse has been pressed on the button of a group

/////////////////////////////////////////////////////////////////////////////

static BOOL IsIn(RECT rect, POINT pos)
{
	return PtInRect(&rect, pos);
}

static int GetTileAt(POINT pos)
{
	int		i;

	for ( i=0 ; i<g_nbTile && !IsIn(g_tile[i].rect, pos) ; i++ );
	return (i < g_nbTile) ? i : -1;
}

static RECT GetTag(int tile)
{
	RECT	rect = g_tile[tile].rect;

	return RECT(rect.right-TAGDX-2, rect.top+2, rect.right-2, rect.top+2+TAGDY);
}

int CEvent::ItemsGetName(int menu, int item, BOOL bShort)
{
	CButton*	pButton = BuildGetButton(WM_DECOR1+menu);
	int			i;

	for ( i=0 ; i<sizeof(table_name)/sizeof(table_name[0]) ; i++ )
	{
		if ( menu == MENUCUSTOM && !bShort )  break;
		if ( table_name[i][0] == menu && table_name[i][1] == item )  return table_name[i][2];
	}
	return (pButton == NULL) ? 0 : pButton->GetTip(BuildFindMenu(menu, item));
}

// The buttons at the left: what they show, and the names of the groups. The one that is pressed is that of the open group, or
// else that of the current item. This one shows the item.

void CEvent::ItemsShow()
{
	CButton*	pButton;
	int			i;
	BOOL		bCurrent;

	for ( i=0 ; i<NBMENU ; i++ )
	{
		pButton = BuildGetButton(WM_DECOR1+i);
		if ( pButton == NULL )  continue;
		bCurrent = (i == m_menuIndex && ToolHasItem());
		if ( i > 0 )  pButton->SetGroup(bCurrent ? 0 : table_group[i].icon, table_group[i].text);
		BuildSetState(WM_DECOR1+i, (g_build.panel == PANEL_ITEMS) ? i == g_menu : (g_build.panel == PANEL_LOOKS) ? i == LooksGetMenu() : bCurrent);
	}
}

int CEvent::ItemsGetGroupAt(POINT pos)
{
	CButton*	pButton;
	int			i;

	for ( i=1 ; i<NBMENU ; i++ )
	{
		pButton = BuildGetButton(WM_DECOR1+i);
		if ( pButton != NULL && pButton->MouseOnButton(pos) )  return i;
	}
	return -1;
}

// Where everything is. The panel is next to the button of its group, and has the same zoom: it is in the layer of the buttons
// (see GetToolsZoom), not in the layer of the counters.

void CEvent::ItemsPlace()
{
	const ItemGroup*	pGroup = &table_group[g_menu];
	CButton*	pButton = BuildGetButton(WM_DECOR1+g_menu);
	POINT		screen = GetToolsDim(), corner = GetButtonPos(GetButtonIndex(WM_DECOR1+g_menu)), pos;
	int			part, i, x, y, nb, item, left, room = (int)(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom())-4, nbRow = 0;

	for ( part=0 ; part<pGroup->nbPart ; part++ )
	{
		for ( i=0, nb=0 ; i<pGroup->part[part].nb ; i++ )  nb += (BuildFindMenu(g_menu, pGroup->part[part].item[i]) != -1);
		nbRow += max((nb+NBTILEX-1)/NBTILEX, 1);
	}
	g_tileDY = TILEDY;
	if ( nbRow > 0 )  g_tileDY = max(min((room-PANELEDGE-PANELHEAD-pGroup->nbPart*PARTHEAD-PANELFOOT)/nbRow, TILEDY), TILEDYMIN);
	left     = min(corner.x+DIMBUTTONX+PANELLEFT, screen.x-NBTILEX*TILEDX-2*PANELEDGE-2);
	y        = PANELEDGE+PANELHEAD;
	g_nbTile = 0;
	for ( part=0 ; part<max(pGroup->nbPart, 1) ; part++ )
	{
		g_head[part] = y;
		if ( pGroup->nbPart > 0 )  y += PARTHEAD;
		nb = (pGroup->nbPart > 0) ? pGroup->part[part].nb : MAXBUTTONMENU;
		for ( i=0, x=0 ; i<nb && g_nbTile<MAXTILE ; i++ )
		{
			item = (pGroup->nbPart > 0) ? pGroup->part[part].item[i] : ItemsGetItem(pButton, i);
			if ( item == -1 || BuildFindMenu(g_menu, item) == -1 || (HubIsPick() && !HubCanPick(g_menu, item)) )  continue;
			if ( x == NBTILEX )
			{
				x = 0;
				y += g_tileDY;
			}
			pos = POINT(left+PANELEDGE+x*TILEDX, y);
			g_tile[g_nbTile].item = item;
			g_tile[g_nbTile].rect = RECT(pos.x, pos.y, pos.x+TILEDX-TILEGAP, pos.y+g_tileDY-TILEGAP);
			g_nbTile ++;
			x ++;
		}
		y += g_tileDY;
	}
	y += PANELFOOT;
	g_rect = RECT(left, 0, left+NBTILEX*TILEDX-TILEGAP+2*PANELEDGE, y);
	y = min(max(corner.y-PANELEDGE, 2), max(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom()-y-2, 0));
	OffsetRect(&g_rect, 0, y);
	for ( i=0 ; i<g_nbTile ; i++ )  OffsetRect(&g_tile[i].rect, 0, y);
	for ( i=0 ; i<MAXPART ; i++ )   g_head[i] += y;
}

// For the tutorial: where this item is in the open menu.

BOOL CEvent::ItemsGetPlace(int item, POINT* pPos)
{
	int		i;

	for ( i=0 ; i<g_nbTile && g_tile[i].item != item ; i++ );
	if ( g_build.panel != PANEL_ITEMS || i == g_nbTile )  return FALSE;
	*pPos = ToolsToView(POINT((g_tile[i].rect.left+g_tile[i].rect.right)/2, (g_tile[i].rect.top+g_tile[i].rect.bottom)/2));
	return TRUE;
}

// The item at this place of the original menu, or -1.

int CEvent::ItemsGetItem(CButton* pButton, int place)
{
	int		i;

	if ( pButton == NULL || place >= pButton->GetNbMenu() )  return -1;
	for ( i=0 ; i<MAXBUTTONMENU ; i++ )
	{
		if ( BuildFindMenu(g_menu, i) == place )  return i;
	}
	return -1;
}

int CEvent::ItemsGetCurrent()
{
	int		i;

	if ( g_menu != m_menuIndex )  return -1;
	for ( i=0 ; i<g_nbTile && g_tile[i].item != BuildGetItem() ; i++ );
	return (i < g_nbTile) ? i : -1;
}

// The item that is chosen in the open menu, or -1.

int CEvent::ItemsGetShown()
{
	int		tile = (g_over != -1) ? g_over : ItemsGetCurrent();

	return (tile != -1 && tile < g_nbTile) ? g_tile[tile].item : -1;
}

int ItemsGetMenu()
{
	return g_menu;
}

void CEvent::ItemsOpen(int menu)
{
	g_menu = menu;
	if ( g_build.panel != PANEL_ITEMS )  BuildPanel(PANEL_ITEMS);
	ItemsPlace();
	g_mouse = ViewToTools(g_build.mouse);
	g_over  = GetTileAt(g_mouse);
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildClick();
}

void CEvent::ItemsNext(int step)
{
	int		menu = g_menu;

	do  menu = (menu-1+step+NBMENU-1)%(NBMENU-1)+1;
	while ( menu == MENUCUSTOM && !BuildHasCustom() );
	ItemsOpen(menu);
}

void CEvent::ItemsChoose(int tile)
{
	int		item = g_tile[tile].item;

	g_bPressed = FALSE;
	if ( HubIsPick() )
	{
		HubPickItem(g_menu, item);
		return;
	}
	BuildPanel(PANEL_NONE);
	if ( !BuildChoose(g_menu, item) )  return;
	if ( g_menu == MENUCUSTOM && item == CUSTOM_NPC )  g_buildNpc = 0;		// a new one, after he has copied another one
	BuildClick();
	BuildShow();
}

// The mouse is in a menu: none of the buttons is light any more, and none shows its name.

void CEvent::BuildNoButton()
{
	EventButtons(WM_MOUSEMOVE, 0, MAKELPARAM(-1000, -1000));
}

// The mouse. Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::ItemsMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN), bUp = (message == WM_LBUTTONUP || message == WM_RBUTTONUP);
	BOOL	bOpen = (g_build.panel == PANEL_ITEMS);
	POINT	mouse;
	int		menu, tile;

	if ( m_phase != WM_PHASE_BUILD || g_build.drag != DRAG_NONE )  return FALSE;
	if ( SideMouse(message, pos, fwKeys) )  return TRUE;
	if ( g_build.panel == PANEL_LOOKS )  return LooksMouse(message, pos, fwKeys);
	if ( g_build.panel == PANEL_TOOLS || g_build.panel == PANEL_OPTIONS || g_build.panel == PANEL_ALIGN || g_build.panel == PANEL_PICTURE )  return ToolsMouse(message, pos, fwKeys);
	if ( g_build.panel != PANEL_NONE && !bOpen )  return FALSE;
	mouse = pos;
	pos   = ViewToTools(pos);
	menu  = (bOpen && IsIn(g_rect, pos)) ? -1 : ItemsGetGroupAt(pos);
	if ( !bOpen && (!bDown || menu == -1) )  return FALSE;

	g_build.mouse = mouse;
	tile = bOpen ? GetTileAt(pos) : -1;
	if ( bDown )
	{
		BuildIgnore();
		if ( menu != -1 && bOpen && menu == g_menu )
		{
			BuildPanel(PANEL_NONE);
			BuildClick();
		}
		else if ( menu != -1 )
		{
			ItemsOpen(menu);
			g_bPressed = TRUE;
		}
		else if ( tile != -1 && (message == WM_RBUTTONDOWN || (IsIn(GetTag(tile), pos) && LooksCount(g_menu, g_tile[tile].item) > 1)) )
		{
			LooksOpen(g_menu, g_tile[tile].item, TRUE);
		}
		else if ( tile != -1 )                BuildClick(), ItemsChoose(tile);
		else if ( !IsIn(g_rect, pos) )        BuildPanel(PANEL_NONE);
		return TRUE;
	}
	if ( message == WM_MOUSEMOVE )
	{
		if ( !(fwKeys & (MK_LBUTTON|MK_RBUTTON)) )      g_bPressed = FALSE;
		if ( g_bPressed && menu != -1 && menu != g_menu )  ItemsOpen(menu);
		if ( pos.x != g_mouse.x || pos.y != g_mouse.y )
		{
			g_mouse = pos;
			g_over  = tile;
		}
		if ( menu == -1 )  BuildNoButton();
		return menu == -1;			// the buttons show their names
	}
	if ( bUp && g_bPressed )
	{
		g_bPressed = FALSE;
		if ( tile != -1 )  ItemsChoose(tile);
	}
	return FALSE;
}

BOOL CEvent::ItemsKey(WPARAM key)
{
	int		way = (key == VK_LEFT || key == VK_UP) ? -1 : 1, tile = (g_over != -1) ? g_over : ItemsGetCurrent(), i, best = -1, far_, most = 0;

	if ( g_build.panel == PANEL_LOOKS )  return LooksKey(key);
	if ( g_build.panel == PANEL_TOOLS || g_build.panel == PANEL_OPTIONS || g_build.panel == PANEL_ALIGN || g_build.panel == PANEL_PICTURE )  return ToolsKey(key);
	if ( g_build.panel != PANEL_ITEMS )  return FALSE;
	switch ( key )
	{
		case VK_PRIOR:
		case VK_NEXT:
			ItemsNext((key == VK_PRIOR) ? -1 : 1);
			return TRUE;
		case VK_RETURN:
			if ( tile == -1 )  return FALSE;
			ItemsChoose(tile);
			return TRUE;
		case VK_LEFT:
		case VK_RIGHT:
			if ( g_nbTile > 0 )  g_over = (tile == -1) ? 0 : (tile+way+g_nbTile)%g_nbTile;
			return TRUE;
		case VK_UP:
		case VK_DOWN:
			if ( tile == -1 )
			{
				g_over = (g_nbTile > 0) ? 0 : -1;
				return TRUE;
			}
			for ( i=0 ; i<g_nbTile ; i++ )		// the next row, and there the nearest one
			{
				far_ = (g_tile[i].rect.top-g_tile[tile].rect.top)*way;
				if ( far_ <= 0 )  continue;
				far_ = far_*1000+abs(g_tile[i].rect.left-g_tile[tile].rect.left);
				if ( best != -1 && far_ >= most )  continue;
				best = i;
				most = far_;
			}
			if ( best != -1 )  g_over = best;
			return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// Its picture

void CEvent::ItemsGetPicture(int menu, int item, int* pChannel, int* pIcon, DWORD* pPaint, DWORD* pInk)
{
	const BlockKind*	pKind;
	CButton*	pButton = BuildGetButton(WM_DECOR1+menu);
	DWORD		paint = BuildHasPaint() ? NextGetPaint(menu, item) : 0;
	int			channel = -1, icon = 0;
	DWORD		ink = 0;
	HubDoor		door;

	if ( menu == MENUCUSTOM )
	{
		pKind = (item < CUSTOM_WATER+NBWATER) ? NULL : KindGet(item);
		if ( pKind != NULL )                   channel = CHOBJECT, icon = GetShownIcon(KindGetIcon(pKind, *pKind->pLast));
		else if ( item == CUSTOM_CANNON )    channel = CHOBJECT, icon = CannonGetIcon(g_buildCannonWay, g_buildCannon);
		else if ( item == CUSTOM_KEY )       channel = CHOBJECT, icon = ICON_KEYMORE+g_buildKeyMore*7+3;
		else if ( item == CUSTOM_SAW )       channel = CHOBJECT, icon = ICON_SAWMOVE;
		else if ( item == CUSTOM_NESTBIRD )  channel = CHOBJECT, icon = ICON_NESTBIRD;
		else if ( item == CUSTOM_NESTWASP )  channel = CHOBJECT, icon = ICON_NESTWASP;
		else if ( item == CUSTOM_TIMED )     channel = CHOBJECT, icon = ICON_TIMED;
		else if ( item == CUSTOM_HEAVY )     channel = CHOBJECT, icon = ICON_HEAVY;
		else if ( item == CUSTOM_SIGN )      channel = CHOBJECT, icon = ICON_SIGN;
		else if ( item == CUSTOM_FISH )      channel = CHOBJECT, icon = ICON_FISHBITE+4;
		else if ( item == CUSTOM_SUBMARINE ) channel = CHOBJECT, icon = ICON_SUBMARINE+NBSUBPICTURE-1;
		else if ( item >= CUSTOM_HUBLEVEL && item <= CUSTOM_HUBBACK )
		{
			HubUnpack(HubGetNext(item), &door);
			channel = CHOBJECT;
			icon    = HubFindSign(&door, paint);
			paint   = 0;
		}
		else if ( item >= CUSTOM_SLIMEBOMB && item <= CUSTOM_ELECMOVE )		// a picture of the bomb on the ground, or of one on a way
		{
			channel = CHOBJECT;
			icon    = ICON_BOMBMORE+(item-CUSTOM_SLIMEBOMB)/2*NBBOMBPLACE*9+(((item-CUSTOM_SLIMEBOMB)%2) ? 2*9 : 0)+2;
		}
	}
	else if ( item < MAXLOOK && !(menu == 10 && item > 0) )
	{
		channel = table_look[menu][item][0];
		icon    = table_look[menu][item][1];
		if ( channel == 0 && icon == 0 )  channel = -1;
		if ( channel == CHOBJECT )        icon = GetShownIcon(icon);
		if ( channel == CHBLUPI1 )        channel = g_buildChannel;		// the enemies can have the color of a team
		if ( channel == CHELEMENT && icon == 144 && m_pDecor->HasFirstLook() )  icon = 147;		// this shield is very small at first
	}
	if ( channel == -1 && pButton != NULL )		// that of its button
	{
		icon    = pButton->GetIcon(BuildFindMenu(menu, item));
		if ( menu == 6 )  ink = INKLIFT;		// they are black
		channel = (icon >= MENU_CUSTOM) ? CHCUSTOMMENU : (icon >= MENU_COLOR) ? CHCOLOR : CHBUTTON;
		icon    = (icon >= MENU_CUSTOM) ? icon-MENU_CUSTOM : (icon >= MENU_COLOR) ? icon-MENU_COLOR : icon+6;
	}
	if ( paint != 0 && channel >= CHBLUPI1 && channel <= CHBLUPI3 )  channel = CHBLUPI;		// see ObjectGetChannel
	*pChannel = channel;
	*pIcon    = icon;
	*pPaint   = paint;
	*pInk     = ink;
}

void CEvent::ItemsDrawPicture(int menu, int item, RECT rect)
{
	int			channel, icon;
	DWORD		paint, ink;

	ItemsGetPicture(menu, item, &channel, &icon, &paint, &ink);
	if ( paint != 0 && channel != CHBLUPI && PaintGetRule(channel, icon) == NULL )  m_pPixmap->PaintSmall(channel, icon, rect, 0, paint);
	else                                                      m_pPixmap->PaintSmall(channel, icon, rect, paint, 0, ink);
}

void ItemsDrawName(CPixmap* pPixmap, RECT rect, int name, int font)
{
	char		text[100], line[2][100];
	int			i, nb = 1, space;

	if ( name == 0 )  return;
	LoadString(name, text, sizeof(text));
	strcpy(line[0], text);
	for ( space=strlen(text)-1 ; space>0 && GetTextWidth(line[0], FONTLITTLE)>rect.right-rect.left-4 ; space-- )
	{
		if ( text[space] != ' ' )  continue;		// only between two words
		line[0][space] = 0;
		strcpy(line[1], text+space+1);
		nb = 2;
	}
	for ( i=0 ; i<nb ; i++ )
	{
		BoxDrawMiddle(pPixmap, (rect.left+rect.right)/2, rect.bottom-DIMLITTLEY*2+((nb == 1) ? DIMLITTLEY/2 : i*(DIMLITTLEY-1))-1, line[i], font);
	}
}

void CEvent::ItemsDraw()
{
	const ItemGroup*	pGroup = &table_group[g_menu];
	char		text[100], line[100];
	const char*	pText;
	RECT		rect, picture;
	int			i, name, current, shown, count;

	ItemsPlace();		// the size of the window can be another one
	if ( g_over >= g_nbTile )  g_over = -1;
	current = ItemsGetCurrent();
	m_pPixmap->HudCut(g_rect);
	m_pPixmap->DrawPanel(g_rect, COLOREDGE, 250);
	LoadString(pGroup->text, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_rect.top+PANELEDGE-1), text, FONTGOLD);
	for ( i=0 ; i<pGroup->nbPart ; i++ )
	{
		LoadString(pGroup->part[i].text, text, sizeof(text));
		DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_head[i]+2), text, FONTLITTLE);
		m_pPixmap->FillPart(RECT(g_rect.left+PANELEDGE+GetTextWidth(text, FONTLITTLE)+8, g_head[i]+8, g_rect.right-PANELEDGE, g_head[i]+9), RGB(120, 110, 90));
	}
	for ( i=0 ; i<g_nbTile ; i++ )
	{
		rect = g_tile[i].rect;
		m_pPixmap->FillPart(rect, (i == g_over || i == current) ? COLOREDGE : RGB(92, 84, 68));
		InflateRect(&rect, (i == current) ? -2 : -1, (i == current) ? -2 : -1);
		m_pPixmap->FillPart(rect, (i == g_over) ? RGB(96, 86, 66) : (i == current) ? RGB(78, 70, 54) : RGB(56, 51, 42));
		rect    = g_tile[i].rect;
		picture = RECT((rect.left+rect.right-PICTUREDX)/2, rect.top+3, (rect.left+rect.right+PICTUREDX)/2, rect.top+g_tileDY-TILETEXT);
		ItemsDrawPicture(g_menu, g_tile[i].item, picture);
		ItemsDrawName(m_pPixmap, rect, ItemsGetName(g_menu, g_tile[i].item, TRUE), FONTLITTLE);
		count = LooksCount(g_menu, g_tile[i].item);
		if ( count < 2 )  continue;
		rect = GetTag(i);
		m_pPixmap->FillPart(rect, IsIn(rect, g_mouse) ? COLOREDGE : RGB(112, 102, 82));
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, RGB(40, 36, 30));
		wsprintf(text, "%d", count);
		BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, rect.top-1, text, FONTLITTLE);
	}

	shown = (g_over != -1) ? g_over : current;
	rect  = RECT(g_rect.left+PANELEDGE+2, g_rect.bottom-PANELEDGE-PANELFOOT+8, g_rect.right-PANELEDGE-2, g_rect.bottom-PANELEDGE);
	if ( shown != -1 )
	{
		name = ItemsGetName(g_menu, g_tile[shown].item, FALSE);
		LoadString(name, text, sizeof(text));
		DrawText(m_pPixmap, POINT(rect.left, rect.top), text, FONTGOLD);
		if ( CustomIsName(name) && !HubIsPick() )
		{
			LoadString(name+1, text, sizeof(text));
			pText = GetTextLine(text, line, rect.right-rect.left, FONTWHITE);
			DrawText(m_pPixmap, POINT(rect.left, rect.top+14), line, FONTWHITE);
			return;
		}
	}
	LoadString(HubIsPick() ? TX_HUBPICK : TX_ITEMSHELP, text, sizeof(text));
	DrawText(m_pPixmap, POINT(rect.left, rect.top+14), text, FONTWHITE);
}
