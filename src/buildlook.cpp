// BuildLook.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include "build.h"
#include "buildbox.h"
#include "chest.h"
#include "chestdoor.h"
#include "custom.h"
#include "dectables.h"
#include "def.h"
#include "event.h"
#include "hub.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "cannon.h"
#include "view.h"

// Not in the original: a menu with all looks of an item. In the original, the player only gets from one look to the next: with
// one more click on the item in the level. This one shows them all at once: the blocks of this kind, colors, sides, numbers...
//
// It opens with the key V, or in the menu of the items (builditem.cpp): with the right button, or with the small number in the
// corner of an item. The next ones have the look that he chooses. See also BuildIsLock: then a click doesn't change it again.

#define FEWLOOKS		40			// so many have large pictures
#define FEWX			8			// in a row
#define FEWDX			66
#define FEWDY			56
#define MANYX			12
#define MANYDX			45
#define MANYDY			41
#define TILEGAP			4
#define TILEEDGE		4			// around the picture
#define PANELEDGE		8
#define PANELHEAD		22			// the name of the item
#define PANELFOOT		18
#define PANELWIDTH		430			// at least: that is how long the text at the bottom is
#define PANELLEFT		4			// from the buttons
#define NBCHESTLOOK		20			// numbers of connected chests. The box above a chest has the next ones

static BuildLook	g_look[MAXLOOKS];
static int			g_nbLook = 0;
static RECT			g_tile[MAXLOOKS];
static int			g_menu = 1, g_index = 0;	// of this item
static BOOL			g_bBack = FALSE;	// it comes from the menu of the items, and goes back to it
static RECT			g_rect;
static int			g_nbX;				// in a row
static int			g_over = -1;		// this one is chosen with the mouse or with the keys
static POINT		g_mouse;			// it was here then

/////////////////////////////////////////////////////////////////////////////
// What it can look like

static void AddLook(BuildLook* pLook, int* pNb, const BuildItem* pItem, int channel, int icon, BOOL bNow, int number = 0, int text = 0)
{
	int		i;

	for ( i=0 ; i<*pNb ; i++ )		// some blocks are in several lists, or more often in one, so that they come more often
	{
		if ( pLook[i].channel != channel || pLook[i].icon != icon || pLook[i].number != number || pLook[i].text != text )  continue;
		if ( bNow )  pLook[i].bNow = TRUE;
		return;
	}
	if ( *pNb == MAXLOOKS )  return;
	pLook[*pNb].item    = *pItem;
	pLook[*pNb].channel = channel;
	pLook[*pNb].icon    = icon;
	pLook[*pNb].bNow    = bNow;
	pLook[*pNb].number  = number;
	pLook[*pNb].text    = text;
	(*pNb) ++;
}

// Returns how many there are. It is only one if it always looks the same, or if that depends on what is around it.

int CDecor::BuildGetLooks(int menu, int index, BuildLook* pLook)
{
	static const int	key[NBKEYUSUAL] = { 209, 220, 229 };
	const BlockKind*	pKind = (menu == MENUCUSTOM && index >= CUSTOM_WATER+NBWATER) ? KindGet(index) : NULL;
	BuildItem	item, now;
	MoveObject	object;
	int*		pTable;
	int			i, lift, slot, nb = 0, count;

	BuildGetNext(menu, index, &now);
	item = now;
	if ( menu == 6 && index < 4 )		// lifts: they can be made of nearly all blocks
	{
		pTable = GetLiftTable(m_iconLift);
		slot   = pTable[1+m_lastDecorIndexes[50]%pTable[0]];
		for ( lift=0 ; lift<=50 ; lift++ )
		{
			if ( lift == 8 )   lift = 20;		// see GetLiftTable
			if ( lift == 29 )  lift = 40;
			if ( lift == 49 )  lift = 50;
			pTable = GetLiftTable(lift);
			for ( i=0 ; i<pTable[0] ; i++ )
			{
				item.lift    = lift;
				item.variant = i;
				AddLook(pLook, &nb, &item, CHOBJECT, pTable[1+i], pTable[1+i] == slot);
			}
		}
	}
	else if ( menu == 6 && index == 4 )
	{
		for ( i=0 ; i<2 ; i++ )
		{
			item.bBelt = i;
			AddLook(pLook, &nb, &item, CHOBJECT, 311, i == now.bBelt, 0, (i == 0) ? TX_LOOKRIGHT : TX_LOOKLEFT);
		}
	}
	else if ( menu == 6 && (index == 11 || index == 12) )
	{
		item.paint = 0;
		for ( i=CHBLUPI1 ; i<=CHBLUPI3 ; i++ )
		{
			item.channel = i;
			AddLook(pLook, &nb, &item, i, (index == 11) ? 75 : 240, i == now.channel && now.paint == 0);
		}
	}
	else if ( menu == 7 && index == 7 )
	{
		for ( i=0 ; i<NBTEAM ; i++ )
		{
			item.variant = i;
			AddLook(pLook, &nb, &item, GetPersoChannel(TYPE_BOMBEPERSO1+i), 257, i == now.variant);
		}
	}
	else if ( menu == 8 && index == 0 )
	{
		for ( i=0 ; i<NBKEYUSUAL ; i++ )
		{
			item.key = TYPE_CLE1+i;
			AddLook(pLook, &nb, &item, CHELEMENT, key[i], item.key == now.key);
		}
	}
	else if ( pKind != NULL )
	{
		if ( index == CUSTOM_ENTER || index == CUSTOM_EXIT )  item.paint = 0;		// it would be another one, see teleport.h
		for ( i=0 ; i<pKind->nb ; i++ )
		{
			item.color = i;
			AddLook(pLook, &nb, &item, CHOBJECT, KindGetIcon(pKind, i), i == now.color && item.paint == now.paint);
		}
	}
	else if ( menu == MENUCUSTOM && index == CUSTOM_CANNON )		// the directions that one gets with a click, and one that aims
	{
		for ( i=0 ; i<2*NBCANNON/CANNONCLICK ; i++ )
		{
			if ( i > NBCANNON/CANNONCLICK )  break;
			ZeroMemory(&object, sizeof(object));
			object.icon = ICON_CANNON;
			CannonSetKey(&object, now.npc);
			CannonSet(&object, CANNON_AIM, i == NBCANNON/CANNONCLICK);
			item.npc   = CannonGetKey(&object);
			item.color = (i*CANNONCLICK)%NBCANNON;
			if ( i == NBCANNON/CANNONCLICK )  item.color = now.color;
			AddLook(pLook, &nb, &item, CHOBJECT, CannonGetIcon(item.color, item.npc), item.color == now.color && item.npc == now.npc, 0, (i == NBCANNON/CANNONCLICK) ? TX_LOOKAIM : 0);
		}
	}
	else if ( menu == MENUCUSTOM && index == CUSTOM_KEY )
	{
		for ( i=0 ; i<NBKEYMORE ; i++ )
		{
			item.color = i;
			AddLook(pLook, &nb, &item, CHOBJECT, ICON_KEYMORE+i*7+3, i == now.color);
		}
	}
	else if ( menu == MENUCUSTOM && index == CUSTOM_CHEST )
	{
		for ( i=0 ; i<NBCHESTLOOK ; i++ )
		{
			item.color = i;
			AddLook(pLook, &nb, &item, CHELEMENT, 0, i == now.color, i+1);
		}
	}
	else if ( (BuildGetSlot(menu, index, &pTable) != -1 && !(menu == 3 && index == 1)) ||		// a triangle turns to what is beside it
			   (menu == 8 && index >= 8 && index <= 9) )
	{
		if ( menu == 8 && index == 8 )  pTable = table_36a08;
		if ( menu == 8 && index == 9 )  pTable = SecretCrates();
		if ( menu == 8 && index == 3 )  item.paint = 0;
		count = pTable[0];
		for ( i=0 ; i<count ; i++ )
		{
			item.variant = i;
			AddLook(pLook, &nb, &item, (menu == 1 && index <= 8) ? CHEXPLO : CHOBJECT, pTable[1+i], i == now.variant && item.paint == now.paint);
		}
	}
	if ( nb == 0 )  AddLook(pLook, &nb, &now, -1, 0, TRUE);
	return nb;
}

int CEvent::LooksCount(int menu, int index)
{
	static BuildLook	look[MAXLOOKS];

	return m_pDecor->BuildGetLooks(menu, index, look);
}

/////////////////////////////////////////////////////////////////////////////
// The panel. Like the one of the items, it has the size of the buttons.

static int GetTileAt(POINT pos)
{
	int		i;

	for ( i=0 ; i<g_nbLook && !PtInRect(&g_tile[i], pos) ; i++ );
	return (i < g_nbLook) ? i : -1;
}

static int GetNow()
{
	int		i;

	for ( i=0 ; i<g_nbLook && !g_look[i].bNow ; i++ );
	return (i < g_nbLook) ? i : -1;
}

int LooksGetMenu()
{
	return g_menu;
}

void CEvent::LooksPlace()
{
	POINT	screen = GetToolsDim(), corner = GetButtonPos(GetButtonIndex(WM_DECOR1+g_menu));
	BOOL	bFew = (g_nbLook <= FEWLOOKS);
	int		dx = bFew ? FEWDX : MANYDX, dy = bFew ? FEWDY : MANYDY, i, x, y, width, left;

	g_nbX = bFew ? FEWX : MANYX;
	width = max(min(g_nbLook, g_nbX)*dx-TILEGAP, PANELWIDTH);
	left  = min(corner.x+DIMBUTTONX+PANELLEFT, screen.x-width-2*PANELEDGE-2);
	y     = PANELEDGE+PANELHEAD+(g_nbLook+g_nbX-1)/g_nbX*dy+PANELFOOT+PANELEDGE-2;
	g_rect = RECT(left, 0, left+width+2*PANELEDGE, y);
	OffsetRect(&g_rect, 0, min(max(corner.y-PANELEDGE, 2), max(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom()-y-2, 0)));
	for ( i=0 ; i<g_nbLook ; i++ )
	{
		x = g_rect.left+PANELEDGE+i%g_nbX*dx;
		y = g_rect.top+PANELEDGE+PANELHEAD+i/g_nbX*dy;
		g_tile[i] = RECT(x, y, x+dx-TILEGAP, y+dy-TILEGAP);
	}
}

void CEvent::LooksOpen(int menu, int index, BOOL bBack)
{
	if ( menu <= 0 )  return;
	if ( LooksCount(menu, index) < 2 )
	{
		ShowNote(TX_LOOKSONE);
		return;
	}
	g_menu  = menu;
	g_index = index;
	g_bBack = bBack;
	g_nbLook = m_pDecor->BuildGetLooks(menu, index, g_look);
	BuildPanel(PANEL_LOOKS);
	LooksPlace();
	g_mouse = ViewToTools(g_build.mouse);
	g_over  = GetTileAt(g_mouse);
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildClick();
}

void CEvent::LooksClose()
{
	if ( g_bBack )
	{
		ItemsOpen(g_menu);
		return;
	}
	BuildPanel(PANEL_NONE);
	BuildClick();
}

// The key V: it opens or closes it.

void CEvent::LooksTurn()
{
	int		item = ItemsGetShown();

	if ( g_build.panel == PANEL_LOOKS )       LooksClose();
	else if ( g_build.panel != PANEL_ITEMS )  LooksOpen(m_menuIndex, BuildGetItem(), FALSE);
	else if ( item != -1 )                    LooksOpen(ItemsGetMenu(), item, TRUE);
}

void CEvent::LooksChoose(int i)
{
	BuildItem	item = g_look[i].item;

	if ( HubIsPick() )
	{
		HubPickTake(g_look[i].channel, (g_look[i].channel == CHOBJECT) ? GetShownIcon(g_look[i].icon) : g_look[i].icon, item.paint);
		return;
	}
	BuildPanel(PANEL_NONE);
	if ( !BuildChoose(item.menu, item.index) )  return;
	m_pDecor->BuildUse(&item);
	BuildClick();
	BuildShow();
}

// Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::LooksMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN);
	POINT	mouse = pos;
	int		menu, tile;

	pos  = ViewToTools(pos);
	menu = PtInRect(&g_rect, pos) ? -1 : ItemsGetGroupAt(pos);
	tile = GetTileAt(pos);
	g_build.mouse = mouse;
	if ( bDown )
	{
		BuildIgnore();
		if ( menu != -1 )                                     ItemsOpen(menu);
		else if ( message == WM_RBUTTONDOWN && tile != -1 )   LooksClose();
		else if ( tile != -1 )                                LooksChoose(tile);
		else if ( !PtInRect(&g_rect, pos) )                   BuildPanel(PANEL_NONE);
		return TRUE;
	}
	if ( message != WM_MOUSEMOVE )  return FALSE;
	if ( pos.x != g_mouse.x || pos.y != g_mouse.y )
	{
		g_mouse = pos;
		g_over  = tile;
	}
	if ( menu == -1 )  BuildNoButton();
	return menu == -1;			// the buttons show their names
}

BOOL CEvent::LooksKey(WPARAM key)
{
	int		tile = (g_over != -1) ? g_over : GetNow(), step = 0;

	switch ( key )
	{
		case VK_ESCAPE:
			LooksClose();
			return TRUE;
		case VK_RETURN:
			if ( tile != -1 )  LooksChoose(tile);
			return TRUE;
		case VK_LEFT:	step = -1;		break;
		case VK_RIGHT:	step = 1;		break;
		case VK_UP:		step = -g_nbX;	break;
		case VK_DOWN:	step = g_nbX;	break;
		default:		return FALSE;
	}
	if ( tile == -1 )                                      g_over = 0;
	else if ( tile+step >= 0 && tile+step < g_nbLook )     g_over = tile+step;
	return TRUE;
}

// For the tutorial: where this look is.

BOOL LooksGetSpot(int spot, int value, POINT* pPos)
{
	if ( g_build.panel != PANEL_LOOKS || spot != SPOT_LOOK || value >= g_nbLook )  return FALSE;
	*pPos = ViewToHud(ToolsToView(POINT((g_tile[value].left+g_tile[value].right)/2, (g_tile[value].top+g_tile[value].bottom)/2)));
	return TRUE;
}

void CEvent::LooksDraw()
{
	char	text[100], format[100];
	RECT	rect;
	int		i, now;

	g_nbLook = m_pDecor->BuildGetLooks(g_menu, g_index, g_look);		// the size of the window and the level can be other ones
	LooksPlace();
	if ( g_over >= g_nbLook )  g_over = -1;
	now = GetNow();
	m_pPixmap->HudCut(g_rect);
	m_pPixmap->DrawPanel(g_rect, COLOREDGE, 250);
	LoadString(ItemsGetName(g_menu, g_index, FALSE), text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_rect.top+PANELEDGE-1), text, FONTGOLD);
	LoadString(TX_LOOKSCOUNT, format, sizeof(format));
	sprintf(text, format, g_nbLook);
	DrawText(m_pPixmap, POINT(g_rect.right-PANELEDGE-2-GetTextWidth(text), g_rect.top+PANELEDGE-1), text, FONTWHITE);
	for ( i=0 ; i<g_nbLook ; i++ )
	{
		rect = g_tile[i];
		m_pPixmap->FillPart(rect, (i == g_over || i == now) ? COLOREDGE : RGB(92, 84, 68));
		InflateRect(&rect, (i == now) ? -2 : -1, (i == now) ? -2 : -1);
		m_pPixmap->FillPart(rect, (i == g_over) ? RGB(96, 86, 66) : (i == now) ? RGB(78, 70, 54) : RGB(56, 51, 42));
		rect = g_tile[i];
		InflateRect(&rect, -TILEEDGE, -TILEEDGE);
		if ( g_look[i].text != 0 )  rect.bottom -= DIMLITTLEY-2;
		m_pPixmap->PaintSmall(g_look[i].channel, (g_look[i].channel == CHOBJECT) ? GetShownIcon(g_look[i].icon) : g_look[i].icon, rect, BuildHasPaint() ? g_look[i].item.paint : 0, 0);
		if ( g_look[i].text != 0 )
		{
			LoadString(g_look[i].text, text, sizeof(text));
			BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, rect.bottom-1, text, FONTLITTLE);
		}
		if ( g_look[i].number != 0 )
		{
			sprintf(text, "%d", g_look[i].number);
			DrawText(m_pPixmap, POINT(rect.right-GetTextWidth(text), rect.bottom-DIMTEXTY+3), text, FONTGOLD);
		}
	}
	LoadString(TX_LOOKSHELP, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PANELEDGE+2, g_rect.bottom-PANELEDGE-PANELFOOT+6), text, FONTWHITE);
}
