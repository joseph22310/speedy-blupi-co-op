// BuildPlace.cpp
//

#include <windows.h>
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "build.h"
#include "buildbox.h"
#include "decor.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "joint.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: three ways to put an object exactly where it should be.
//
// - A box with its place in pixels (g_bPlace), and the place where its way ends. It is the box of buildcustom.cpp with other rows
// - Ctrl and an arrow key: one pixel, with Shift 8. It is for the object under the mouse, or for all that are selected
// - The selected ones are lined up (PANEL_ALIGN, see buildtool.cpp)
//
// The place of an object is always the left upper corner of the cell that it would fill, like with the grid.

#define NUDGEPAUSE		1200		// ms: after it, the next key is a new step for undo

extern CEvent*	g_pEvent;

static BOOL		g_bPlace = FALSE;
static int		g_placeRank = -1;

struct PlaceObject
{
	int			rank;
	MoveObject	object;				// what it was then. Somebody else can have changed something
};

static std::vector<PlaceObject>	g_moved;	// these go on with the next key
static POINT	g_mouse;
static POINT	g_view;
static DWORD	g_time;
static RECT		g_area;

static POINT GetBase(const MoveObject* pObject)
{
	return pObject->posStart-ObjectGetRest(pObject->type);
}

/////////////////////////////////////////////////////////////////////////////
// The box

BOOL PlaceIsBox()
{
	return g_bPlace;
}

void PlaceLeave()
{
	g_bPlace = FALSE;
}

BOOL PlaceIsRow(int row)
{
	return row >= ROW_PLACEX && row <= ROW_ENDY;
}

int PlaceGetMost(int row)
{
	return (((row == ROW_PLACEX || row == ROW_ENDX) ? g_celX : g_celY)-1)*DIMOBJX;
}

// The object of the box. Several of the same type can be at the same place while he types.

int CDecor::PlaceGetRank(const BoxItem* pItem)
{
	const MoveObject*	pObject = &m_moveObject[max(g_placeRank, 0)];

	return (g_bPlace && g_placeRank >= 0 && g_placeRank < g_nbPlace && pObject->type == pItem->type && pObject->posStart.x == pItem->pos.x && pObject->posStart.y == pItem->pos.y) ? g_placeRank : -1;
}

// Undo brings it back to another place. While others build here too, it can also be another object now.

BOOL CDecor::PlaceFollow(BoxItem* pItem)
{
	if ( BoxFind(pItem) != -1 )  return TRUE;
	if ( JointIsHere() || g_placeRank < 0 || g_placeRank >= g_nbPlace || m_moveObject[g_placeRank].type != pItem->type )  return FALSE;
	pItem->pos = m_moveObject[g_placeRank].posStart;
	return TRUE;
}

int CDecor::PlaceGetRows(const BoxItem* pItem, int* pRow)
{
	int		rank = BoxFind(pItem), nb = 0;

	if ( rank == -1 )  return 0;
	pRow[nb++] = ROW_PLACEX;
	pRow[nb++] = ROW_PLACEY;
	if ( !ObjectIsMoving(&m_moveObject[rank]) )  return nb;
	pRow[nb++] = ROW_ENDX;
	pRow[nb++] = ROW_ENDY;
	return nb;
}

int CDecor::PlaceGetValue(const BoxItem* pItem, int row)
{
	int		rank = BoxFind(pItem);
	POINT	start, end;

	if ( rank == -1 )  return 0;
	start = GetBase(&m_moveObject[rank]);
	end   = m_moveObject[rank].posEnd-ObjectGetRest(m_moveObject[rank].type);
	return (row == ROW_PLACEX) ? start.x : (row == ROW_PLACEY) ? start.y : (row == ROW_ENDX) ? end.x : end.y;
}

// Its start and its end stay in the level.

static POINT LimitWay(const MoveObject* pObject, POINT way)
{
	POINT	start = GetBase(pObject), end = pObject->posEnd-ObjectGetRest(pObject->type), most = POINT((g_celX-1)*DIMOBJX, (g_celY-1)*DIMOBJY);

	way.x = max(way.x, -min(max(min(start.x, end.x), 0), most.x));
	way.y = max(way.y, -min(max(min(start.y, end.y), 0), most.y));
	way.x = min(way.x, max(most.x-max(start.x, end.x), 0));
	way.y = min(way.y, max(most.y-max(start.y, end.y), 0));
	return way;
}

void CDecor::PlaceSetValue(int row, int value, BOOL bNew)
{
	int			rank = BoxFind(&g_box.item), oldWay;
	MoveObject*	pObject;
	POINT		way = POINT(0, 0);

	if ( rank == -1 )  return;
	pObject = &m_moveObject[rank];
	if ( bNew )  UndoStroke();
	UndoBefore();
	if ( row == ROW_PLACEX || row == ROW_PLACEY )
	{
		if ( row == ROW_PLACEX )  way.x = value-GetBase(pObject).x;
		else                      way.y = value-GetBase(pObject).y;
		ObjectMoveTo(rank, pObject->posStart+LimitWay(pObject, way));
	}
	else
	{
		oldWay = ObjectGetWay(pObject);
		if ( row == ROW_ENDX )  pObject->posEnd.x = min(max(value, 0), (g_celX-1)*DIMOBJX)+ObjectGetRest(pObject->type).x;
		else                    pObject->posEnd.y = min(max(value, 0), (g_celY-1)*DIMOBJY)+ObjectGetRest(pObject->type).y;
		ObjectChangeWay(pObject, oldWay);
	}
	g_placeRank    = rank;
	g_box.item.pos = pObject->posStart;
	AscenseurSynchro(rank);
	UndoAfter(FALSE);
}

BOOL CDecor::PlaceGetAt(POINT pos, BoxItem* pItem, POINT* pAnchor)
{
	int		part;

	g_placeRank = BuildFindAt(pos, &part);
	if ( g_placeRank == -1 )  return FALSE;
	ZeroMemory(pItem, sizeof(*pItem));
	pItem->kind = BOX_OBJECT;
	pItem->type = m_moveObject[g_placeRank].type;
	pItem->pos  = m_moveObject[g_placeRank].posStart;
	*pAnchor    = ((part == PART_END) ? m_moveObject[g_placeRank].posEnd : (part == PART_START) ? pItem->pos : m_moveObject[g_placeRank].posCurrent)-ObjectGetRest(pItem->type);
	return TRUE;
}

// A frame around it, and around its end

void CDecor::PlaceDraw()
{
	int		rank = BoxFind(&g_box.item);
	POINT	pos;

	if ( rank == -1 )  return;
	pos = GetBase(&m_moveObject[rank])-GetPosView();
	m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), COLOREDGE);
	if ( !ObjectIsMoving(&m_moveObject[rank]) )  return;
	pos = m_moveObject[rank].posEnd-ObjectGetRest(m_moveObject[rank].type)-GetPosView();
	m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), COLOREDGE);
}

BOOL CEvent::PlaceSeesMouse()
{
	return !MouseOnButton(g_build.mouse);
}

// The tool: this one would be opened.

void CDecor::PlaceDrawMouse()
{
	int		part, rank = BuildFindAt(g_build.mouse, &part);
	POINT	pos;

	if ( rank == -1 || !g_pEvent->PlaceSeesMouse() )  return;
	pos = ((part == PART_END) ? m_moveObject[rank].posEnd : (part == PART_START) ? m_moveObject[rank].posStart : m_moveObject[rank].posCurrent)-ObjectGetRest(m_moveObject[rank].type)-GetPosView();
	m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), COLOREDGE);
}

// Opens it for what is under the mouse. Returns FALSE if there is nothing.

BOOL CEvent::PlaceOpen(POINT pos)
{
	BoxItem	item;
	POINT	anchor;

	if ( MouseOnButton(pos) || !m_pDecor->PlaceGetAt(pos, &item, &anchor) )  return FALSE;
	BuildEnd();
	BoxClose();
	g_box.item   = item;
	g_box.anchor = anchor;
	g_box.view   = VIEW_ITEM;
	g_box.select = 0;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
	g_box.bPress = TRUE;		// this click doesn't close it
	g_bPlace = TRUE;
	ShowNote(0);
	BoxPlace();
	return TRUE;
}

// The tool: a click on an item opens it.

void CEvent::PlaceTurn()
{
	if ( g_bPlace )                                                               BoxClose();
	else if ( g_build.tool == TOOL_PLACE )                                        BuildEnd();
	else if ( g_build.panel != PANEL_NONE || !PlaceOpen(g_build.mouse) )          BuildSetTool(TOOL_PLACE);
}

/////////////////////////////////////////////////////////////////////////////
// The arrow keys

BOOL CDecor::PlaceIsSame(int rank, const MoveObject* pObject)
{
	return rank < g_nbPlace && BuildIsSameObject(&m_moveObject[rank], pObject);
}

// pArea: all that are in it. Otherwise the one at the mouse. Returns how many there are.

int CDecor::PlaceTake(const RECT* pArea, POINT pos)
{
	PlaceObject	now;
	POINT		cel;
	int			part;

	g_moved.clear();
	if ( pArea == NULL )
	{
		now.rank = BuildFindAt(pos, &part);
		if ( now.rank == -1 )  return 0;
		now.object = m_moveObject[now.rank];
		g_moved.push_back(now);
		return 1;
	}
	for ( now.rank=0 ; now.rank<g_nbPlace ; now.rank++ )
	{
		now.object = m_moveObject[now.rank];
		if ( now.object.type == 0 || CustomIsText(now.object.type) )  continue;
		cel = ObjectGetCel(now.object.posStart);
		if ( cel.x >= pArea->left && cel.x < pArea->right && cel.y >= pArea->top && cel.y < pArea->bottom )  g_moved.push_back(now);
	}
	return g_moved.size();
}

void CDecor::PlaceMove(POINT way)
{
	POINT	limit;
	size_t	i;

	for ( i=0 ; i<g_moved.size() ; i++ )
	{
		limit = LimitWay(&m_moveObject[g_moved[i].rank], way);
		if ( abs(limit.x)+abs(limit.y) < abs(way.x)+abs(way.y) )  way = limit;
	}
	UndoBefore();
	for ( i=0 ; i<g_moved.size() ; i++ )
	{
		ObjectMoveTo(g_moved[i].rank, m_moveObject[g_moved[i].rank].posStart+way);
		AscenseurSynchro(g_moved[i].rank);
	}
	for ( i=0 ; i<g_moved.size() ; i++ )  g_moved[i].object = m_moveObject[g_moved[i].rank];
	UndoAfter(FALSE);
}

void CEvent::PlaceNudge(POINT way)
{
	BOOL	bArea = (g_build.tool == TOOL_AREA && g_build.bArea), bNew;
	RECT	area = bArea ? g_build.area : RECT(0, 0, 0, 0);
	POINT	base, view = m_pDecor->GetPosView();
	char	text[40];
	size_t	i;
	BOOL	bOther = (!EqualRect(&g_area, &area) || (!bArea && (g_mouse.x != g_build.mouse.x || g_mouse.y != g_build.mouse.y || g_view.x != view.x || g_view.y != view.y)));

	bNew = (g_moved.empty() || bOther || GetTickCount()-g_time > NUDGEPAUSE);
	for ( i=0 ; i<g_moved.size() ; i++ )
	{
		if ( m_pDecor->PlaceIsSame(g_moved[i].rank, &g_moved[i].object) )  continue;		// undo, or another player
		g_moved.clear();
		bNew = TRUE;
	}
	if ( (g_moved.empty() || bOther) && m_pDecor->PlaceTake(bArea ? &area : NULL, g_build.mouse) == 0 )
	{
		ShowNote(TX_PLACENONE);
		return;
	}
	g_area  = area;
	g_mouse = g_build.mouse;
	g_view  = view;
	g_time  = GetTickCount();
	BoxClose();
	if ( bNew )  m_pDecor->UndoStroke();
	m_pDecor->PlaceMove(way);
	BuildButtons();
	if ( g_moved.size() > 1 )
	{
		ShowNote(TX_PLACEMANY, g_moved.size());
		return;
	}
	base = GetBase(&g_moved[0].object);
	sprintf(text, "%d, %d", (int)base.x, (int)base.y);
	ShowNoteName(TX_PLACEAT, text);
}

/////////////////////////////////////////////////////////////////////////////
// Lining up

BOOL CEvent::AlignIsPossible()
{
	return g_build.tool == TOOL_AREA && g_build.bArea;
}

// Returns how many of them have another place now, or -1 if there are too few of them.

int CDecor::PlaceAlign(int how)
{
	std::vector<int>	rank;
	std::vector<POINT>	to;
	POINT		at;
	int			left = 0, right = 0, top = 0, bottom = 0, i, nb, grid = BuildGetGrid(), moved = 0;
	BOOL		bX = (how == ALIGN_SPREADX);

	nb = PlaceTake(&g_build.area, POINT(0, 0));
	if ( nb < ((how == ALIGN_GRID) ? 1 : (how == ALIGN_SPREADX || how == ALIGN_SPREADY) ? 3 : 2) )
	{
		g_moved.clear();
		return -1;
	}
	for ( i=0 ; i<nb ; i++ )
	{
		at = GetBase(&g_moved[i].object);
		if ( i == 0 || at.x < left )    left   = at.x;
		if ( i == 0 || at.x > right )   right  = at.x;
		if ( i == 0 || at.y < top )     top    = at.y;
		if ( i == 0 || at.y > bottom )  bottom = at.y;
	}
	if ( how == ALIGN_SPREADX || how == ALIGN_SPREADY )
	{
		std::stable_sort(g_moved.begin(), g_moved.end(), [bX](const PlaceObject& a, const PlaceObject& b) { return bX ? GetBase(&a.object).x < GetBase(&b.object).x : GetBase(&a.object).y < GetBase(&b.object).y; });
	}
	for ( i=0 ; i<nb ; i++ )
	{
		at = GetBase(&g_moved[i].object);
		switch ( how )
		{
			case ALIGN_LEFT:	at.x = left;				break;
			case ALIGN_CENTER:	at.x = (left+right)/2;		break;
			case ALIGN_RIGHT:	at.x = right;				break;
			case ALIGN_TOP:		at.y = top;					break;
			case ALIGN_MIDDLE:	at.y = (top+bottom)/2;		break;
			case ALIGN_BOTTOM:	at.y = bottom;				break;
			case ALIGN_SPREADX:	at.x = left+(int)((double)(right-left)*i/(nb-1)+0.5);	break;
			case ALIGN_SPREADY:	at.y = top+(int)((double)(bottom-top)*i/(nb-1)+0.5);	break;
			case ALIGN_GRID:
				at.x = (max(at.x, 0)+grid/2)/grid*grid;
				at.y = (max(at.y, 0)+grid/2)/grid*grid;
				break;
		}
		at = LimitWay(&g_moved[i].object, at-GetBase(&g_moved[i].object));
		if ( at.x == 0 && at.y == 0 )  continue;
		ObjectMoveTo(g_moved[i].rank, m_moveObject[g_moved[i].rank].posStart+at);
		AscenseurSynchro(g_moved[i].rank);
		moved ++;
	}
	g_moved.clear();
	return moved;
}

void CEvent::AlignDo(int how)
{
	int		nb;

	if ( !AlignIsPossible() )  return;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	nb = m_pDecor->PlaceAlign(how);
	m_pDecor->UndoAfter(FALSE);
	BuildButtons();
	ShowNote((nb == -1) ? ((how == ALIGN_GRID) ? TX_ALIGNNONE : (how == ALIGN_SPREADX || how == ALIGN_SPREADY) ? TX_ALIGNTHREE : TX_ALIGNTWO) : TX_ALIGNDONE, max(nb, 0));
}
