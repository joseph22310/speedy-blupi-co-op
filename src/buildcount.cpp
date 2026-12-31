// BuildCount.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <vector>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "custom.h"
#include "deccustom.h"
#include "decor.h"
#include "def.h"
#include "electric.h"
#include "event.h"
#include "joint.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: the window with all items of the level (see buildside.h), and how many there are of each. A click on one
// goes to the first place where it is, the next click to the next one. All of them can become another item: the one that is chosen
// in the menus.
//
// Blocks of the same item that touch each other are one place.

#define ROWDY			26
#define PICTUREDIM		22
#define ARROWDX			24
#define ARROWDY			16
#define SWAPDY			30
#define COUNTWAIT		400			// ms after a change, if it takes longer than COUNTFAST
#define COUNTFAST		8
#define MAXINDEX		64			// items of a menu
#define NBKEYS			((MENUCUSTOM+1)*MAXINDEX)
#define MAXKNOWN		1024
#define MENUPLACE		10			// the goal and the start places

#define GETKEY(menu, index)		((menu)*MAXINDEX+(index))
#define ISHUBDOOR(menu, index)	((menu) == MENUCUSTOM && (index) >= CUSTOM_HUBLEVEL && (index) <= CUSTOM_HUBBACK)
#define ISSTART(menu, index)	((menu) == MENUPLACE && (index) != 0 && (index) != 7 && (index) != 5 && (index) != 6)

struct CountRow
{
	int			key;				// GETKEY
	int			nb;
	int			channel, icon;		// the picture of the first one. -1: that of the menu
	DWORD		paint;
};

static const int			table_menu[] = { 7, 8, 5, 6, 9, 10, MENUCUSTOM, 4, 3, 2, 1 };		// the blocks at the end

static std::vector<CountRow>	g_row;
static std::vector<RECT>	g_place;			// where the chosen one is, in cells
static int			g_key = 0;					// the chosen one, or 0
static int			g_at = -1;					// this one of them has been shown
static int			g_change = -1, g_seen = -1;	// CDecor::UndoGetChange
static DWORD		g_since;
static int			g_time = 0;
static short		g_known[2][MAXKNOWN];		// for each block: 0 -> not known yet, -1 -> it isn't an item, otherwise GETKEY

static int GetBlockKey(BOOL bBig, int icon)
{
	BuildItem	item;
	int			key;

	if ( icon == -1 )  return -1;
	if ( icon >= 0 && icon < MAXKNOWN && g_known[bBig][icon] != 0 )  return g_known[bBig][icon];
	key = BuildFindBlock(bBig, icon, &item) ? GETKEY(item.menu, item.index) : -1;
	if ( icon >= 0 && icon < MAXKNOWN )  g_known[bBig][icon] = key;
	return key;
}

static int GetObjectKey(const MoveObject* pObject)
{
	BuildItem	item;

	return (pObject->type != 0 && BuildFindObject(pObject, &item)) ? GETKEY(item.menu, item.index) : -1;
}

static int GetStartKey(int team)
{
	return GETKEY(MENUPLACE, (team < MAXTEAM) ? team+1 : team-MAXTEAM+DESIGN_BLUPI5);
}

// How many there are of each.

void CDecor::CountMake()
{
	static CountRow	kind[NBKEYS];
	const Cellule*	pCell;
	int				i, x, y, big, key, index;

	ZeroMemory(kind, sizeof(kind));
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		key = GetObjectKey(&m_moveObject[i]);
		if ( key < 0 || kind[key].nb++ > 0 )  continue;
		kind[key].channel = ObjectGetChannel(&m_moveObject[i]);
		kind[key].icon    = ObjectGetIcon(&m_moveObject[i]);
		kind[key].paint   = ObjectGetPaint(&m_moveObject[i]);
	}
	for ( big=0 ; big<2 ; big++ )
	{
		for ( x=0 ; x<g_celX ; x++ )
		{
			pCell = big ? &m_bigDecor[x][0] : &m_decor[x][0];
			for ( y=0 ; y<g_celY ; y++, pCell++ )
			{
				key = GetBlockKey(big, pCell->icon);
				if ( key < 0 || kind[key].nb++ > 0 )  continue;
				kind[key].channel = (big && pCell->icon != BIGMARINE) ? CHEXPLO : CHOBJECT;
				kind[key].icon    = GetShownIcon(pCell->icon);
				kind[key].paint   = CellGetPaint(pCell);
			}
		}
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !BuildHasStart(i) )  continue;
		kind[GetStartKey(i)].nb      = 1;
		kind[GetStartKey(i)].channel = -1;
	}

	g_row.clear();
	for ( i=0 ; i<sizeof(table_menu)/sizeof(table_menu[0]) ; i++ )
	{
		for ( index=0 ; index<MAXINDEX ; index++ )
		{
			key = GETKEY(table_menu[i], index);
			kind[key].key = key;
			if ( kind[key].nb > 0 )  g_row.push_back(kind[key]);
		}
	}
}

// Where these are. The places go from the left to the right.

void CDecor::CountFind(int key)
{
	static Grid<BYTE>	there;
	std::vector<POINT>	list;
	RECT		area;
	POINT		cel;
	int			i, x, y, big, dx, dy, dim, away;

	g_place.clear();
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( key != GetStartKey(i) || !BuildHasStart(i) )  continue;
		cel = ObjectGetCel(m_blupiStartPos[i]);
		g_place.push_back(RECT(cel.x, cel.y, cel.x+1, cel.y+1));
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( GetObjectKey(&m_moveObject[i]) != key )  continue;
		cel = ObjectGetCel(m_moveObject[i].posStart);
		g_place.push_back(RECT(cel.x, cel.y, cel.x+1, cel.y+1));
	}
	there.SetDim(g_celX, g_celY);
	for ( big=0 ; big<2 ; big++ )
	{
		for ( x=0 ; x<g_celX ; x++ )
		{
			for ( y=0 ; y<g_celY ; y++ )  there[x][y] = (GetBlockKey(big, big ? m_bigDecor[x][y].icon : m_decor[x][y].icon) == key);
		}
		for ( x=0 ; x<g_celX ; x++ )
		{
			for ( y=0 ; y<g_celY ; y++ )
			{
				if ( !there[x][y] )  continue;
				dim  = (big && m_bigDecor[x][y].icon != BIGMARINE) ? 2 : 1;
				area = RECT(x, y, x+dim, y+dim);
				there[x][y] = FALSE;
				list.assign(1, POINT(x, y));
				while ( !list.empty() )
				{
					cel = list.back();
					list.pop_back();
					area = RECT(min(area.left, cel.x), min(area.top, cel.y), max(area.right, cel.x+dim), max(area.bottom, cel.y+dim));
					for ( away=0 ; away<(2*dim+1)*(2*dim+1) ; away++ )
					{
						dx = cel.x+away%(2*dim+1)-dim;
						dy = cel.y+away/(2*dim+1)-dim;
						if ( dx < 0 || dy < 0 || dx >= g_celX || dy >= g_celY || !there[dx][dy] )  continue;
						there[dx][dy] = FALSE;
						list.push_back(POINT(dx, dy));
					}
				}
				g_place.push_back(area);
			}
		}
	}
	std::stable_sort(g_place.begin(), g_place.end(), [](const RECT& a, const RECT& b) { return a.left < b.left; });
}

/////////////////////////////////////////////////////////////////////////////
// All of them become another item. For this, all objects are put aside: so a new one can't delete another one, and it is as fast in
// a level with thousands of them.

struct SwapPlace
{
	POINT		cel;
	BOOL		bBig;
	int			rank;				// of the object, or -1
	MoveObject	object;
	BOOL		bWall;
	BOOL		bGhost;				// nobody touches this block
};

static std::vector<SwapPlace>	g_swap;
static std::vector<MoveObject>	g_aside;
static int			g_nbAside;

// bWay: only those with a way. Returns how many there are.

int CDecor::SwapFind(int key, BOOL bWay)
{
	SwapPlace	place;
	int			big, x, y;

	g_swap.clear();
	ZeroMemory(&place, sizeof(place));
	for ( place.rank=0 ; place.rank<g_nbPlace ; place.rank++ )
	{
		if ( GetObjectKey(&m_moveObject[place.rank]) != key || (bWay && !ObjectIsMoving(&m_moveObject[place.rank])) )  continue;
		place.object = m_moveObject[place.rank];
		place.cel    = ObjectGetCel(place.object.posStart);
		if ( IsValidCel(place.cel) )  g_swap.push_back(place);
	}
	place.rank = -1;
	for ( big=0 ; big<2 && !bWay ; big++ )
	{
		for ( x=0 ; x<g_celX ; x++ )
		{
			for ( y=0 ; y<g_celY ; y++ )
			{
				if ( GetBlockKey(big, big ? m_bigDecor[x][y].icon : m_decor[x][y].icon) != key )  continue;
				place.cel    = POINT(x, y);
				place.bBig   = big;
				place.bWall  = BlockIsWall(place.cel);
				place.bGhost = (!big && (CellGetPaint(&m_decor[x][y]) & PAINT_GHOST) != 0);
				g_swap.push_back(place);
			}
		}
	}
	return g_swap.size();
}

// The old ones go.

void CDecor::SwapErase()
{
	size_t		i;

	for ( i=0 ; i<g_swap.size() ; i++ )
	{
		if ( g_swap[i].rank != -1 && g_swap[i].object.type == TYPE_SIGN )  ObjectRemove(g_swap[i].rank);	// with its text
		else if ( g_swap[i].rank != -1 )                                   m_moveObject[g_swap[i].rank].type = 0;
		else  CellClear(g_swap[i].bBig ? &m_bigDecor[g_swap[i].cel.x][g_swap[i].cel.y] : &m_decor[g_swap[i].cel.x][g_swap[i].cel.y], 1);
	}
	for ( i=0 ; i<g_swap.size() ; i++ )
	{
		if ( g_swap[i].rank == -1 && !g_swap[i].bBig )  AdaptBorder(g_swap[i].cel);
	}
	m_liftEnd = -1;
}

void CDecor::SwapBegin()
{
	g_nbAside = g_nbPlace;
	g_aside.assign(m_moveObject, m_moveObject+g_nbPlace);
	ZeroMemory(m_moveObject, g_nbPlace*sizeof(MoveObject));
	g_nbPlace = 2;
}

// Something has been placed for this one. Returns FALSE if no more objects are possible.

BOOL CDecor::SwapTake(int place, BOOL bWay)
{
	const SwapPlace*	pPlace = &g_swap[place];
	const MoveObject*	pOld = &pPlace->object;
	MoveObject			now;
	POINT				from, to;
	int					i, rank;

	m_liftEnd = -1;
	for ( i=0 ; i<g_nbPlace && m_moveObject[i].type == 0 ; i++ );
	if ( i == g_nbPlace )  return TRUE;
	now = m_moveObject[i];
	ZeroMemory(m_moveObject, g_nbPlace*sizeof(MoveObject));
	g_nbPlace = 2;
	if ( pPlace->rank != -1 )
	{
		from = pOld->posStart-ObjectGetRest(pOld->type)+ObjectGetRest(now.type);
		to   = pOld->posEnd-ObjectGetRest(pOld->type)+ObjectGetRest(now.type);
		if ( !bWay && ObjectIsMoving(pOld) && !IsMovingType(pOld->type) && ObjectCanMove(now.type) )		// a chest on a way: the egg goes on it now
		{
			now.stepAdvance   = pOld->stepAdvance;
			now.stepRecede    = pOld->stepRecede;
			now.timeStopStart = pOld->timeStopStart;
			SlimeSetStop(&now, pOld->timeStopEnd);
			bWay = TRUE;
		}
		now.posStart = now.posCurrent = from;
		now.posEnd   = bWay ? to : from;
		ObjectSetDepth(&now, ObjectGetDepth(pOld));
	}
	rank = pPlace->rank;
	if ( rank == -1 )
	{
		for ( ; g_nbAside<(int)g_aside.size() && g_aside[g_nbAside].type != 0 ; g_nbAside++ );
		rank = g_nbAside++;
	}
	if ( rank >= JointGetMost() )  return FALSE;
	if ( rank >= (int)g_aside.size() )  g_aside.resize(rank+1);
	g_aside[rank] = now;
	return TRUE;
}

// All of them come back.

void CDecor::SwapEnd()
{
	std::vector<BYTE>	closed;		// there is a wall now, but there wasn't one before
	POINT		cel;
	size_t		i;

	SetPlaces(min((int)g_aside.size(), JointGetMost()));
	memcpy(m_moveObject, &g_aside[0], min(g_nbPlace, (int)g_aside.size())*sizeof(MoveObject));
	closed.assign(g_celX*g_celY, FALSE);
	for ( i=0 ; i<g_swap.size() ; i++ )
	{
		cel = g_swap[i].cel;
		if ( g_swap[i].bGhost && m_decor[cel.x][cel.y].icon != -1 )  CellSetPaint(&m_decor[cel.x][cel.y], CellGetPaint(&m_decor[cel.x][cel.y]) | PAINT_GHOST);
		if ( g_swap[i].rank == -1 && !g_swap[i].bWall && BlockIsWall(cel) )  closed[cel.x*g_celY+cel.y] = TRUE;
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		cel = ObjectGetCel(m_moveObject[i].posStart);
		if ( m_moveObject[i].type != 0 && IsValidCel(cel) && closed[cel.x*g_celY+cel.y] )  m_moveObject[i].type = 0;
	}
	m_liftEnd = -1;
	g_aside.clear();
}

// An object can be in a cell with a block, when it is between two cells. Then the block isn't there for a moment.

void CDecor::SwapOpen(POINT cel, BOOL bOpen)
{
	static Cellule	cell;
	static BOOL		bWall = FALSE;

	if ( bOpen )
	{
		bWall = BlockIsWall(cel);
		cell  = m_decor[cel.x][cel.y];
		if ( bWall )  CellClear(&m_decor[cel.x][cel.y], 1);
	}
	else if ( bWall )
	{
		m_decor[cel.x][cel.y] = cell;
		AdaptBorder(cel);
	}
}

void CEvent::CountSwap()
{
	int			menu = m_menuIndex, index = BuildGetItem(), nb, i, step = 1;
	BOOL		bWay = (menu == 6 || (menu == MENUCUSTOM && CustomHasWay(index)));
	BOOL		bMix = (bWay || menu == MENUPLACE), bGhost = BuildIsGhost(), bBlock, bOK = TRUE;
	POINT		cel, end;
	std::vector<BYTE>	taken;

	if ( g_key == 0 )  return;
	if ( menu != 0 && (ISSTART(g_key/MAXINDEX, g_key%MAXINDEX) || ISSTART(menu, index) || (menu == MENUCUSTOM && index == CUSTOM_SLIME)) )
	{
		ShowNote(TX_COUNTNOSTART);
		return;
	}
	if ( g_key == GETKEY(menu, index) && menu == MENUCUSTOM && (index == CUSTOM_SIGN || index == CUSTOM_NPC) )		// the texts would be lost
	{
		ShowNote(TX_COUNTSAME);
		return;
	}
	if ( ISHUBDOOR(g_key/MAXINDEX, g_key%MAXINDEX) && ISHUBDOOR(menu, index) )		// where they lead to would be lost
	{
		ShowNote(TX_COUNTSAME);
		return;
	}
	nb = m_pDecor->SwapFind(g_key, bWay);
	if ( nb == 0 || (bGhost && g_swap[nb-1].rank != -1) )
	{
		ShowNote(bWay ? TX_COUNTNOWAY : bGhost ? TX_BUILDNOGHOST : TX_COUNTNOSTART);
		return;
	}
	BuildDragStop();
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( bGhost )  GhostBegin(TRUE);
	else           m_pDecor->SwapErase();
	g_build.bFull = FALSE;
	if ( menu != 0 )
	{
		m_pDecor->SwapBegin();
		taken.assign((g_celX+1)*(g_celY+1), FALSE);
		for ( i=0 ; i<nb && bOK ; i++ )
		{
			cel    = g_swap[i].cel;
			bBlock = (g_swap[i].rank == -1);
			if ( bBlock && step > 1 && !g_swap[i].bBig && (taken[cel.x*g_celY+cel.y] || taken[(cel.x+1)*g_celY+cel.y] || taken[cel.x*g_celY+cel.y+1] || taken[(cel.x+1)*g_celY+cel.y+1]) )  continue;
			if ( !bBlock )  m_pDecor->SwapOpen(cel, TRUE);
			BuildCel(cel, MK_LBUTTON, bMix);
			if ( bWay )
			{
				end = ObjectGetCel(g_swap[i].object.posEnd);
				if ( end.x != cel.x || end.y != cel.y )  BuildCel(end, MK_LBUTTON, TRUE);
			}
			if ( !bBlock )  m_pDecor->SwapOpen(cel, FALSE);
			if ( i == 0 && menu == 1 && m_pDecor->GetCell(cel, TRUE)->icon != -1 && m_pDecor->GetCell(cel, TRUE)->icon != BIGMARINE )  step = 2;
			if ( step > 1 )  taken[cel.x*g_celY+cel.y] = taken[(cel.x+1)*g_celY+cel.y] = taken[cel.x*g_celY+cel.y+1] = taken[(cel.x+1)*g_celY+cel.y+1] = TRUE;
			bOK = m_pDecor->SwapTake(i, bWay);
		}
		m_pDecor->SwapEnd();
	}
	if ( !bOK )
	{
		m_pDecor->UndoCancel();
		g_build.bFull = FALSE;
		ShowNote((JointGetMost() > OLDOBJECT) ? TX_BUILDALLFULL : TX_BUILDFULL);
		BuildButtons();
		return;
	}
	m_pDecor->UndoAfter(menu == 0);
	if ( menu != 0 )  BuildRemember(menu, index);
	BuildButtons();
	ShowNote((menu != 0) ? TX_COUNTDONE : TX_COUNTGONE, nb);
	g_key = (menu != 0 && !bGhost) ? GETKEY(menu, index) : g_key;
	g_at  = -1;
	g_change = -1;
	SideRefresh();
}

/////////////////////////////////////////////////////////////////////////////
// The window

static int GetRow()
{
	size_t		i;

	for ( i=0 ; i<g_row.size() && g_row[i].key != g_key ; i++ );
	return (g_key != 0 && i < g_row.size()) ? (int)i : -1;
}

BOOL CEvent::CountStep(BOOL bOpen)
{
	int		change = m_pDecor->UndoGetChange();
	DWORD	begin;

	if ( change != g_seen )
	{
		g_seen  = change;
		g_since = GetTickCount();
	}
	if ( !bOpen && change == g_change )  return FALSE;
	if ( !bOpen && g_time > COUNTFAST && GetTickCount()-g_since < COUNTWAIT )  return FALSE;
	begin    = GetTickCount();
	g_change = change;
	m_pDecor->CountMake();
	if ( bOpen || GetRow() == -1 )
	{
		if ( !bOpen || GetRow() == -1 )  g_key = 0;
		g_at = -1;
	}
	if ( g_key != 0 )  m_pDecor->CountFind(g_key);
	g_at   = min(g_at, (int)g_place.size()-1);
	g_time = GetTickCount()-begin;
	return TRUE;
}

void CEvent::CountPlace(SideLook* pLook)
{
	pLook->name   = TX_TOOLCOUNT;
	pLook->nbRow  = g_row.size();
	pLook->dyRow  = ROWDY;
	pLook->dyFoot = 6+ARROWDY+6+SWAPDY;
	pLook->empty  = TX_COUNTNONE;
}

void CEvent::CountGo(int step)
{
	int		nb = g_place.size();

	if ( nb == 0 )  return;
	g_at = (g_at == -1) ? ((step > 0) ? 0 : nb-1) : (g_at+step+nb)%nb;
	JumpShow(g_place[g_at]);
}

// The key for it: also without the window. Then it is about the current item.

void CEvent::CountJump(int step)
{
	int		key = GETKEY(m_menuIndex, BuildGetItem());

	if ( SideGet() != SIDE_COUNT || GetRow() == -1 )
	{
		if ( key != g_key )  g_at = -1;
		g_key = (m_menuIndex == 0) ? 0 : key;
	}
	g_place.clear();
	if ( g_key != 0 )  m_pDecor->CountFind(g_key);
	g_at = min(g_at, (int)g_place.size()-1);
	if ( g_place.empty() )  ShowNote(TX_COUNTNOTHERE);
	else                    CountGo(step);
}

void CEvent::CountPress(int what, int value, BOOL bRight)
{
	if ( what == HIT_ROW && value < (int)g_row.size() )
	{
		if ( g_row[value].key != g_key )
		{
			g_key = g_row[value].key;
			g_at  = -1;
			m_pDecor->CountFind(g_key);
		}
		CountGo(bRight ? -1 : 1);
	}
	if ( what == HIT_BACK )              CountGo(-1);
	if ( what == HIT_NEXT )              CountGo(1);
	if ( what == HIT_SWAP && !bRight )   CountSwap();
}

void CEvent::CountDrawRow(int row, RECT rect)
{
	const CountRow*	pRow = &g_row[row];
	char	text[100];
	RECT	picture = RECT(rect.left+4, rect.top+1, rect.left+4+PICTUREDIM, rect.top+1+PICTUREDIM);
	int		menu = pRow->key/MAXINDEX, index = pRow->key%MAXINDEX, name = ItemsGetName(menu, index, TRUE), width;

	SideDrawRow(m_pPixmap, row, rect, pRow->key == g_key);
	if ( pRow->channel == -1 )  ItemsDrawPicture(menu, index, picture);
	else                        m_pPixmap->PaintSmall(pRow->channel, pRow->icon, picture, pRow->paint, 0);
	sprintf(text, "%d", pRow->nb);
	width = GetTextWidth(text);
	DrawText(m_pPixmap, POINT(rect.right-6-width, rect.top+3), text, FONTGOLD);
	if ( name == 0 )  return;
	LoadString(name, text, sizeof(text));
	SideDrawFit(m_pPixmap, POINT(picture.right+6, rect.top+3), text, rect.right-6-width-8-picture.right-6, FONTWHITE);
}

void CEvent::CountDraw(RECT foot)
{
	char	text[200], res[100];
	RECT	rect;
	int		i, k, x, name;

	if ( GetRow() == -1 )
	{
		LoadString(TX_COUNTFOOT, text, sizeof(text));
		SideDrawLines(m_pPixmap, RECT(foot.left+2, foot.top+6, foot.right, foot.bottom), text, FONTLITTLE, 4);
		return;
	}
	for ( i=0 ; i<2 ; i++ )
	{
		x    = (i == 0) ? foot.left : foot.right-ARROWDX;
		rect = RECT(x, foot.top+6, x+ARROWDX, foot.top+6+ARROWDY);
		SideAddHit((i == 0) ? HIT_BACK : HIT_NEXT, 0, rect);
		SideDrawButton(m_pPixmap, (i == 0) ? HIT_BACK : HIT_NEXT, 0, rect);
		for ( k=0 ; k<5 ; k++ )		// an arrow
		{
			x = (rect.left+rect.right)/2+((i == 0) ? k-2 : 2-k);
			m_pPixmap->FillPart(RECT(x, (rect.top+rect.bottom)/2-k, x+1, (rect.top+rect.bottom)/2+k), RGB(255, 236, 170));
		}
	}
	LoadString(TX_COUNTAT, res, sizeof(res));
	sprintf(text, res, g_at+1, (int)g_place.size());
	BoxDrawMiddle(m_pPixmap, (foot.left+foot.right)/2, foot.top+6, text, FONTWHITE);

	rect = RECT(foot.left, foot.bottom-SWAPDY, foot.right, foot.bottom);
	SideAddHit(HIT_SWAP, 0, rect);
	SideDrawButton(m_pPixmap, HIT_SWAP, 0, rect);
	name = (m_menuIndex != 0) ? ItemsGetName(m_menuIndex, BuildGetItem(), TRUE) : 0;
	if ( name == 0 )
	{
		LoadString(TX_COUNTDELETE, text, sizeof(text));
		BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, rect.top+7, text, FONTWHITE);
		return;
	}
	ItemsDrawPicture(m_menuIndex, BuildGetItem(), RECT(rect.left+5, rect.top+3, rect.left+5+SWAPDY-6, rect.bottom-3));
	LoadString(TX_COUNTSWAP, text, sizeof(text));
	DrawText(m_pPixmap, POINT(rect.left+SWAPDY+6, rect.top+1), text, FONTLITTLE);
	LoadString(name, text, sizeof(text));
	SideDrawFit(m_pPixmap, POINT(rect.left+SWAPDY+6, rect.top+12), text, rect.right-rect.left-SWAPDY-12, FONTWHITE);
}
