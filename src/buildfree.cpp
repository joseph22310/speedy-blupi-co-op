// BuildFree.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
#include "buildview.h"
#include "electric.h"
#include "colors.h"
#include "def.h"
#include "deccustom.h"
#include "joint.h"
#include "misc.h"
#include "paint.h"
#include "settings.h"
#include "submarine.h"
#include "view.h"

// Not in the original: objects that aren't at the edges of the cells, that are one behind the other, and all kinds of them that
// go back and forth like a lift.
//
// - With the grid (64, 32, 16 or 8 pixels), an object goes to the nearest place of it. The original functions still put it into a
//   cell. It gets to its place afterwards.
// - The middle button moves one to any place (DRAG_OBJECT), if this is on.
// - An object belongs to the cell where its middle is.
// - MoveObject::depth tells how far behind the others one is drawn. The place in the table doesn't: the game sorts it.

#define NBGRID	4

static const int	table_grid[NBGRID] = { DIMOBJX, 32, 16, 8 };

int BuildGetGrid()
{
	return table_grid[min(max(GetSetting(SET_BUILDGRID), 0), NBGRID-1)];
}

void BuildNextGrid()
{
	SetSetting(SET_BUILDGRID, (min(max(GetSetting(SET_BUILDGRID), 0), NBGRID-1)+1)%NBGRID);
}

// How fast the arrow keys and the wheel move the view, in percent. With the zooms that show more, it goes over the screen just
// as fast.

#define NBSPEED		5
#define SPEEDUSUAL	1

static const int	table_speed[NBSPEED] = { 50, 100, 200, 300, 400 };

int BuildGetSpeed()
{
	return (GetSetting(SET_BUILDSPEED) == NOSETTING) ? SPEEDUSUAL : min(max(GetSetting(SET_BUILDSPEED), 0), NBSPEED-1);
}

int BuildGetPercent()
{
	return table_speed[BuildGetSpeed()];
}

void BuildNextSpeed()
{
	SetSetting(SET_BUILDSPEED, (BuildGetSpeed()+1)%NBSPEED);
}

int BuildGetWay(int way)
{
	return way*BuildGetPercent()/100*GetViewShrink();
}

BOOL BuildIsFree()
{
	return GetSetting(SET_BUILDFREE) == TRUE;
}

BOOL BuildIsStack()
{
	return GetSetting(SET_BUILDSTACK) == TRUE;
}

BOOL BuildIsLock()
{
	return GetSetting(SET_BUILDLOCK) == TRUE;
}

/////////////////////////////////////////////////////////////////////////////

static int Floor(int value, int dim)
{
	return (value >= 0) ? value/dim : -((dim-1-value)/dim);
}

POINT ObjectGetCel(POINT pos)
{
	return POINT(Floor(pos.x+DIMOBJX/2, DIMOBJX), Floor(pos.y+DIMOBJY/2, DIMOBJY));
}

// Where such an object is in its cell, see CDecor::PlaceDecor5...

POINT ObjectGetRest(int type)
{
	switch ( type )
	{
		case TYPE_BOMBEUP:
			return POINT(2, 0);

		case TYPE_BOMBEDOWN:
		case TYPE_TRESOR:
		case TYPE_CLE1:
		case TYPE_CLE2:
		case TYPE_CLE3:
		case TYPE_CLE4:
		case TYPE_CLE5:
		case TYPE_CLE6:
		case TYPE_OVER:
		case TYPE_HELICO:
		case TYPE_JEEP:
		case TYPE_GOAL:
		case TYPE_CLE:
			return POINT(2, 4);

		case TYPE_SKATE:
			return POINT(2, 5);

		case TYPE_DRINK:
		case TYPE_BULLET:
		case TYPE_DYNAMITE:
		case TYPE_TANK:
		case TYPE_NPC:
			return POINT(2, 6);

		case TYPE_INVERT:
		case TYPE_EGG:
		case TYPE_POWER:
		case TYPE_SHIELD:
			return POINT(2, 8);
	}
	return (type >= TYPE_BOMBEPERSO1 && type <= TYPE_BOMBEPERSO8) ? POINT(2, 6) : POINT(0, 0);
}

static POINT GetBase(const MoveObject* pObject)
{
	return pObject->posStart-ObjectGetRest(pObject->type);
}

static POINT CelToPos(POINT cel)
{
	return POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);
}

static void Shift(MoveObject* pObject, POINT way)
{
	pObject->posStart   = pObject->posStart+way;
	pObject->posEnd     = pObject->posEnd+way;
	pObject->posCurrent = pObject->posCurrent+way;
}

static BOOL IsNear(POINT a, POINT b, int dist)
{
	return abs(a.x-b.x) < dist && abs(a.y-b.y) < dist;
}

static BOOL IsSame(POINT a, POINT b)
{
	return a.x == b.x && a.y == b.y;
}

static BOOL IsOnPicture(POINT place, POINT pos)
{
	return place.x >= pos.x && place.x < pos.x+DIMOBJX && place.y >= pos.y && place.y < pos.y+DIMOBJY;
}

// All of the picture stays in the level.

static POINT LimitPlace(POINT pos)
{
	return POINT(min(max(pos.x, 0), (g_celX-1)*DIMOBJX), min(max(pos.y, 0), (g_celY-1)*DIMOBJY));
}

/////////////////////////////////////////////////////////////////////////////
// What can go back and forth? A crate that comes to Blupi by itself makes him fall through the ground, and the others need
// the times for something else.

BOOL ObjectCanMove(int type)
{
	return type != 0 && type != TYPE_CAISSE && type != TYPE_TIMED && type != TYPE_AIR && type != TYPE_SIGN && type != TYPE_NPC && type != TYPE_HUBDOOR && type != TYPE_CANNON && !CustomIsText(type);
}

BOOL ObjectIsMoving(const MoveObject* pObject)
{
	if ( IsMovingType(pObject->type) )  return TRUE;
	return (ObjectCanMove(pObject->type) || pObject->type == TYPE_CAISSE) && !IsSame(pObject->posStart, pObject->posEnd);
}

// The way in pixels

int ObjectGetWay(const MoveObject* pObject)
{
	return max(abs(pObject->posEnd.x-pObject->posStart.x), abs(pObject->posEnd.y-pObject->posStart.y));
}

// It stands still again.

static void SetStill(MoveObject* pObject)
{
	pObject->posEnd        = pObject->posCurrent = pObject->posStart;
	pObject->stepAdvance   = pObject->stepRecede = 1;
	pObject->timeStopStart = 0;
	SlimeSetStop(pObject, 0);
	pObject->step = STEP_STOPSTART;
	pObject->time = 0;
}

// Its way changes, but it keeps its speed. Without a way, its times are those for a cell.

void ObjectChangeWay(MoveObject* pObject, int oldWay)
{
	int		way = ObjectGetWay(pObject), most = NestIs(pObject->type) ? NESTSTEPMAX : STEPMAX;

	if ( oldWay == 0 )  oldWay = DIMOBJX;
	if ( way == 0 )     way = DIMOBJX;
	pObject->stepAdvance = min(max((pObject->stepAdvance*way + oldWay/2) / oldWay, 1), most);
	pObject->stepRecede  = min(max((pObject->stepRecede*way + oldWay/2) / oldWay, 1), most);
}

/////////////////////////////////////////////////////////////////////////////
// What is under the mouse?

// The nearest one to the player is the last one that CDecor::Build draws.

static int GetLayer(const MoveObject* pObject)
{
	if ( pObject->type == TYPE_ASCENSEUR || pObject->type == TYPE_ASCENSEURs || pObject->type == TYPE_ASCENSEURsi )  return 0;
	return 1+ObjectGetDepth(pObject)+((CustomIsBack(pObject->type) || SubIs(pObject)) ? MAXDEPTH+1 : 0);
}

// All objects here, from the front to the back. Returns how many there are.

int CDecor::BuildFindAll(POINT pos, int* pRank, int max)
{
	POINT	place = GetPosView()+pos;
	int		i, j, nb = 0;

	if ( place.x < 0 || place.y < 0 || LayerIsClosed(LAYER_OBJECTS) )  return 0;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == 0 || CustomIsText(m_moveObject[i].type) || !IsOnPicture(place, m_moveObject[i].posCurrent) )  continue;
		for ( j=nb ; j>0 && GetLayer(&m_moveObject[i]) < GetLayer(&m_moveObject[pRank[j-1]]) ; j-- )
		{
			if ( j < max )  pRank[j] = pRank[j-1];
		}
		if ( j < max )  pRank[j] = i;
		if ( nb < max )  nb ++;
	}
	return nb;
}

// Finds an object. Its picture comes first, then where its way begins and where it ends (*pPart: PART_...).

int CDecor::BuildFindAt(POINT pos, int* pPart)
{
	POINT		place = GetPosView()+pos;
	MoveObject*	pObject;
	int			i, part, layer, best = -1, bestLayer = 0;

	*pPart = PART_ALL;
	if ( place.x < 0 || place.y < 0 || LayerIsClosed(LAYER_OBJECTS) )  return -1;
	for ( part=PART_ALL ; part<=PART_END && best == -1 ; part++ )
	{
		for ( i=0 ; i<g_nbPlace ; i++ )
		{
			pObject = &m_moveObject[i];
			if ( pObject->type == 0 || CustomIsText(pObject->type) || (part != PART_ALL && !ObjectIsMoving(pObject)) )  continue;
			if ( !IsOnPicture(place, (part == PART_ALL) ? pObject->posCurrent : (part == PART_START) ? pObject->posStart : pObject->posEnd) )  continue;
			layer = GetLayer(pObject);
			if ( best != -1 && layer >= bestLayer )  continue;
			best      = i;
			bestLayer = layer;
			*pPart    = part;
		}
	}
	for ( i=0 ; i<g_nbPlace && best == -1 ; i++ )		// the picture doesn't fill its cell
	{
		pObject = &m_moveObject[i];
		if ( pObject->type != 0 && !CustomIsText(pObject->type) && IsSame(ObjectGetCel(pObject->posStart), POINT(place.x/DIMOBJX, place.y/DIMOBJY)) )  best = i;
	}
	return best;
}

// What has slime with a color, or can have it

int CDecor::BuildFindSlime(POINT pos)
{
	int		rank, part = PART_ALL;

	rank = BuildFindAt(pos, &part);
	return (rank != -1 && SlimeHas(m_moveObject[rank].type)) ? rank : -1;
}

int CDecor::BuildFindStart(POINT pos)
{
	POINT	place = GetPosView()+pos;
	int		i;

	if ( LayerIsClosed(LAYER_OBJECTS) )  return -1;
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( BuildHasStart(i) && IsOnPicture(place, m_blupiStartPos[i]) )  return i;
	}
	return -1;
}

/////////////////////////////////////////////////////////////////////////////
// The middle button moves an object

static MoveObject	g_drag;		// what it was when the button was pressed

// Where its picture is now, or this end of its way

POINT CDecor::BuildGetDragPos()
{
	return LimitPlace(g_build.dragFrom+(GetPosView()+g_build.mouse-g_build.dragMouse));
}

BOOL CDecor::BuildDragBegin(POINT pos)
{
	int		rank;

	g_build.dragMouse = GetPosView()+pos;
	g_build.start = BuildFindStart(pos);
	if ( g_build.start != -1 )
	{
		g_build.dragFrom = m_blupiStartPos[g_build.start];
		return TRUE;
	}
	rank = BuildFindAt(pos, &g_build.part);
	if ( rank == -1 )  return FALSE;
	m_liftEnd = -1;
	g_build.lift = rank;
	g_drag = m_moveObject[rank];
	g_build.dragFrom = (g_build.part == PART_ALL) ? g_drag.posCurrent : (g_build.part == PART_START) ? g_drag.posStart : g_drag.posEnd;
	return TRUE;
}

// Is it still there? Somebody else can have removed it, and the places in the table can be other ones then.

int CDecor::BuildDragFind()
{
	int		i;

	if ( g_build.start != -1 )  return -1;
	i = g_build.lift;
	if ( i >= 0 && i < g_nbPlace && BuildIsSameObject(&g_drag, &m_moveObject[i]) )  return i;
	for ( i=0 ; i<g_nbPlace && !BuildIsSameObject(&g_drag, &m_moveObject[i]) ; i++ );
	return (i < g_nbPlace) ? i : -1;
}

// It is drawn at the mouse, not at its old place.

BOOL CDecor::BuildDragHides(int rank)
{
	if ( LayerHides(LAYER_OBJECTS) )  return TRUE;
	return m_phase == WM_PHASE_BUILD && g_build.drag == DRAG_OBJECT && g_build.bMoved && g_build.start == -1 && g_build.part == PART_ALL && rank == BuildDragFind();
}

void CDecor::BuildDrawDrag()
{
	POINT	pos = BuildGetDragPos()-GetPosView();
	int		rank = BuildDragFind();

	if ( !g_build.bMoved || (rank == -1 && g_build.start == -1) )  return;
	if ( g_build.start != -1 )            m_pPixmap->QuickIcon(GetBlupiChannel(g_build.start), (m_blupiStartDir[g_build.start] == DIR_LEFT) ? 4 : 0, pos);
	else if ( g_build.part == PART_ALL )  m_pPixmap->PaintIcon(ObjectGetChannel(&m_moveObject[rank]), ObjectGetIcon(&m_moveObject[rank]), pos, ObjectGetPaint(&m_moveObject[rank]));
	m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), RGB(255, 220, 110));
}

// A sign has its text in other objects, which are at the same place.

void CDecor::ObjectMoveTo(int rank, POINT pos)
{
	MoveObject	old = m_moveObject[rank];
	int			i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( i != rank && (old.type != TYPE_SIGN || !CustomIsText(m_moveObject[i].type) || !IsSame(m_moveObject[i].posStart, old.posStart)) )  continue;
		Shift(&m_moveObject[i], pos-old.posStart);
	}
}

void CDecor::BuildDragDrop()
{
	MoveObject*	pObject;
	POINT		pos = BuildGetDragPos(), start, end;
	int			i, oldWay;

	i = BuildDragFind();
	if ( i == -1 && g_build.start == -1 )  return;
	UndoStroke();
	UndoBefore();
	if ( g_build.start != -1 )
	{
		m_blupiStartPos[g_build.start] = pos;
		SameStarts();
		UndoAfter(FALSE);
		return;
	}
	pObject = &m_moveObject[i];
	start = pObject->posStart;
	end   = pObject->posEnd;
	if ( g_build.part == PART_ALL )
	{
		pos = pos-g_build.dragFrom;
		pos = LimitPlace(start+pos)-start;		// both ends stay in the level
		pos = LimitPlace(end+pos)-end;
		ObjectMoveTo(i, start+pos);
	}
	else
	{
		oldWay = ObjectGetWay(pObject);
		if ( g_build.part == PART_START )  pObject->posStart = pos;
		else                               pObject->posEnd   = pos;
		ObjectChangeWay(pObject, oldWay);
	}
	AscenseurSynchro(i);
	UndoAfter(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// An object is placed

// The left upper corner of its cell, or where this would be in the grid

POINT CDecor::BuildSnap(POINT pos, int grid)
{
	POINT	place;

	if ( !ViewHasPos(pos) )  return POINT(-1, -1);
	place = GetPosView()+pos;
	place.x = Floor(place.x-DIMOBJX/2+grid/2, grid)*grid;
	place.y = Floor(place.y-DIMOBJY/2+grid/2, grid)*grid;
	return LimitPlace(place);
}

#define MAXASIDE	100

typedef struct
{
	int			rank;
	MoveObject	object;
}
Aside;

static Aside		g_aside[MAXASIDE];		// these are not there while the original functions put something into their cell
static int			g_nbAside;
static MoveObject	g_old;					// the same item was there already
static int			g_oldRank;
static POINT		g_oldStart;				// or this start place
static BOOL			g_bOldStart;
static int			g_startTeam;
static BOOL			g_bThere[NBTEAM];		// these start places too
static POINT		g_way;					// from the cell to the place in the grid
static BOOL			g_bPlace = FALSE;		// the blocks don't matter now, see BlockDelete

#define ISGOAL(type)	((type) == TYPE_GOAL || (type) == TYPE_CLE)

// Something will be put there by BuildCel. menu, index: what.

void CDecor::BuildPlaceBegin(POINT place, int grid, int menu, int index)
{
	POINT		cel = ObjectGetCel(place), at = CelToPos(cel);
	MoveObject*	pObject;
	BuildItem	item;
	BOOL		bIn, bSame, bStack = BuildIsStack(), bGoal = (menu == 10 && (index == 0 || index == 7));
	int			i;

	g_nbAside   = 0;
	g_oldRank   = -1;
	g_bPlace    = TRUE;
	g_way       = place-at;
	g_startTeam = -1;
	g_bOldStart = FALSE;
	if ( menu == 10 && !bGoal )
	{
		g_startTeam = (index >= DESIGN_BLUPI5) ? index-DESIGN_BLUPI5+MAXTEAM : index-1;
		for ( i=0 ; i<NBTEAM ; i++ )  g_bThere[i] = (i != g_startTeam && IsSame(m_blupiStartPos[i], at+POINT(2, 6)));
		if ( BuildHasStart(g_startTeam) && IsNear(m_blupiStartPos[g_startTeam]-POINT(2, 6), place, grid) && IsSame(ObjectGetCel(m_blupiStartPos[g_startTeam]), cel) )
		{
			g_bOldStart = TRUE;
			g_oldStart  = m_blupiStartPos[g_startTeam];
			m_blupiStartPos[g_startTeam] = at+POINT(2, 6);		// a click on it: he turns around
		}
		return;
	}
	for ( i=0 ; i<g_nbPlace && g_nbAside<MAXASIDE ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( pObject->type == 0 )  continue;
		bIn = IsSame(ObjectGetCel(pObject->posStart), cel);
		if ( !bIn && !IsSame(ObjectGetCel(pObject->posEnd), cel) )  continue;
		if ( bIn && (grid == DIMOBJX || IsNear(GetBase(pObject), place, grid)) )
		{
			bSame = BuildFindObject(pObject, &item) && item.menu == menu && item.index == index;
			if ( bSame && g_oldRank == -1 )
			{
				g_old     = *pObject;
				g_oldRank = i;
				Shift(pObject, at-GetBase(pObject));	// so it can become the next one
				continue;
			}
			if ( bSame || !bStack )  continue;		// the new one is there instead
		}
		g_aside[g_nbAside].rank   = i;
		g_aside[g_nbAside].object = *pObject;
		g_nbAside ++;
		pObject->type = 0;
	}
}

// A level can have several goals and golden keys: the first one that he touches is the end. A click places one. While the
// button of the mouse is pressed, it moves along: it goes from its last place.

void CDecor::BuildDropGoal(POINT place)
{
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( ISGOAL(m_moveObject[i].type) && IsSame(GetBase(&m_moveObject[i]), place) )  m_moveObject[i].type = 0;
	}
}

int CDecor::BuildCountGoals()
{
	int		i, nb = 0;

	for ( i=0 ; i<g_nbPlace ; i++ )  nb += ISGOAL(m_moveObject[i].type);
	return nb;
}

// What is there now goes to its place, and the others come back.

void CDecor::BuildPlaceEnd(POINT place)
{
	POINT		cel = ObjectGetCel(place), at = CelToPos(cel);
	MoveObject*	pObject;
	int			i, j, depth = 0, nb = g_nbPlace;
	BOOL		bStack = BuildIsStack(), bFull = FALSE;

	g_bPlace = FALSE;
	if ( g_startTeam != -1 )
	{
		for ( i=0 ; i<NBTEAM ; i++ )
		{
			if ( !BuildHasStart(i) || g_bThere[i] || !IsSame(m_blupiStartPos[i], at+POINT(2, 6)) )  continue;
			m_blupiStartPos[i] = (i == g_startTeam && g_bOldStart) ? g_oldStart : m_blupiStartPos[i]+g_way;
		}
		SameStarts();
		return;
	}
	if ( bStack && g_oldRank == -1 )
	{
		for ( i=0 ; i<g_nbAside ; i++ )
		{
			if ( CustomIsText(g_aside[i].object.type) || !IsNear(GetBase(&g_aside[i].object), place, DIMOBJX) )  continue;
			depth = max(depth, ObjectGetDepth(&g_aside[i].object)+1);
		}
		for ( i=0 ; i<nb ; i++ )		// they are in other cells
		{
			pObject = &m_moveObject[i];
			if ( pObject->type == 0 || CustomIsText(pObject->type) || IsSame(ObjectGetCel(pObject->posStart), cel) || !IsNear(GetBase(pObject), place, DIMOBJX) )  continue;
			depth = max(depth, ObjectGetDepth(pObject)+1);
		}
	}
	for ( i=0 ; i<nb ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( pObject->type == 0 || !IsSame(GetBase(pObject), at) )  continue;
		if ( g_oldRank != -1 )
		{
			Shift(pObject, GetBase(&g_old)-at);
			ObjectSetDepth(pObject, ObjectGetDepth(&g_old));
			continue;
		}
		Shift(pObject, g_way);
		ObjectSetDepth(pObject, (JointIsHere() && !JointIsLarge()) ? 0 : depth);
	}
	if ( BlockIsWall(cel) )  BlockDelete(cel);
	for ( i=0 ; i<g_nbAside ; i++ )
	{
		j = g_aside[i].rank;
		if ( m_moveObject[j].type != 0 )  j = MoveObjectFree();
		if ( j == -1 )
		{
			bFull = TRUE;
			break;
		}
		m_moveObject[j] = g_aside[i].object;
	}
	g_nbAside = 0;
	if ( !bFull )  return;
	UndoCancel();
	g_build.bFull = TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// What moves

// The tool for lifts can also make something else go back and forth. Returns which one is there, or -1.

int CDecor::BuildFindStill(POINT pos)
{
	int		rank, part = PART_ALL;

	rank = BuildFindAt(pos, &part);
	return (rank != -1 && ObjectCanMove(m_moveObject[rank].type) && !ObjectIsMoving(&m_moveObject[rank])) ? rank : -1;
}

BOOL CDecor::BuildIsCrate(POINT pos)
{
	int		rank, part = PART_ALL;

	rank = BuildFindAt(pos, &part);
	return rank != -1 && m_moveObject[rank].type == TYPE_CAISSE;
}

void CDecor::BuildSetLift(int rank)
{
	m_liftEnd = rank;
}

// The second click: here is the end of the way. Returns FALSE if this was not the second click. index: of the menu with the
// lifts, for the speed.

BOOL CDecor::BuildPlaceWay(POINT place, int menu, int index)
{
	static const int	speed[4][4] = { { 20, 20, 20, 20 }, { 10, 10, 10, 10 }, { 6, 6, 3, 3 }, { 5, 22, 2, 2 } };	// see CDecor::PlaceDecor6
	const int*	pSpeed = speed[(index >= 0 && index < 4) ? index : 0];
	MoveObject*	pObject;
	POINT		cel;
	int			rank = m_liftEnd, grid = BuildGetGrid();
	BOOL		bOwn;

	if ( rank < 0 || rank >= g_nbPlace || m_moveObject[rank].type == 0 )  return FALSE;
	pObject = &m_moveObject[rank];
	bOwn = !IsMovingType(pObject->type);	// it is something else that didn't move
	if ( !bOwn && grid == DIMOBJX && IsSame(pObject->posStart, CelToPos(ObjectGetCel(pObject->posStart))) )  return FALSE;	// like in the original
	cel = ObjectGetCel(pObject->posStart);
	if ( IsNear(GetBase(pObject), place, grid) )
	{
		if ( bOwn )
		{
			SetStill(pObject);
			m_liftEnd = -1;
			return TRUE;
		}
		if ( menu != 6 )
		{
			m_liftEnd = -1;
			return TRUE;
		}
		if ( g_bBuildKeep )  return TRUE;
		g_old = *pObject;		// the next picture
		Shift(pObject, CelToPos(cel)-pObject->posStart);
		PlaceDecor6(cel, index, MK_LBUTTON, TRUE);
		Shift(pObject, g_old.posStart-pObject->posStart);
		return TRUE;
	}
	if ( bOwn && IsSame(pObject->posStart, pObject->posEnd) )
	{
		pObject->stepAdvance   = pSpeed[0];
		pObject->stepRecede    = pSpeed[1];
		pObject->timeStopStart = pSpeed[2];
		SlimeSetStop(pObject, pSpeed[3]);
	}
	BuildMoveLift(rank, TRUE, place);
	m_liftEnd = -1;
	return TRUE;
}

// One end of a way goes to this place.

void CDecor::BuildMoveLift(int rank, BOOL bEnd, POINT place)
{
	MoveObject*	pObject;
	int			i, way, grid = BuildGetGrid();

	if ( rank < 0 || rank >= g_nbPlace )  return;
	if ( !ObjectCanMove(m_moveObject[rank].type) && !ObjectIsMoving(&m_moveObject[rank]) )  return;
	pObject = &m_moveObject[rank];
	way = ObjectGetWay(pObject);
	if ( bEnd )  pObject->posEnd = place+ObjectGetRest(pObject->type);
	else
	{
		for ( i=0 ; i<g_nbPlace && !BuildIsStack() ; i++ )		// like when a new one is placed there
		{
			if ( i == rank || m_moveObject[i].type == 0 || !IsSame(ObjectGetCel(m_moveObject[i].posStart), ObjectGetCel(place)) )  continue;
			if ( grid == DIMOBJX || IsNear(GetBase(&m_moveObject[i]), place, grid) )  m_moveObject[i].type = 0;
		}
		pObject->posStart = place+ObjectGetRest(pObject->type);
	}
	if ( IsSame(pObject->posStart, pObject->posEnd) && !IsMovingType(pObject->type) )  SetStill(pObject);
	else  ObjectChangeWay(pObject, way);
	AscenseurSynchro(rank);
}

/////////////////////////////////////////////////////////////////////////////
// The edges of a block are drawn: the original removes the objects in its cell. Those that are far enough from it to be seen stay.

#define BLOCKNEAR	16

void CDecor::BlockDelete(POINT cel)
{
	MoveObject*	pObject;
	POINT		at = CelToPos(cel);
	int			i;

	if ( g_bPlace )  return;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( pObject->type == 0 )  continue;
		if ( IsNear(GetBase(pObject), at, BLOCKNEAR) || IsNear(pObject->posEnd-ObjectGetRest(pObject->type), at, BLOCKNEAR) )  pObject->type = 0;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The right button

static BOOL IsOnGrid(const MoveObject* pObject)
{
	POINT	base = GetBase(pObject);

	return base.x%DIMOBJX == 0 && base.y%DIMOBJY == 0;
}

void CDecor::ObjectRemove(int rank)
{
	int		i;

	for ( i=0 ; i<g_nbPlace && m_moveObject[rank].type == TYPE_SIGN ; i++ )
	{
		if ( CustomIsText(m_moveObject[i].type) && IsSame(m_moveObject[i].posStart, m_moveObject[rank].posStart) )  m_moveObject[i].type = 0;
	}
	m_moveObject[rank].type = 0;
	m_liftEnd = -1;
}

// If objects can be one behind the other, only the first one goes. Returns FALSE if there is none.

BOOL CDecor::BuildDeleteFirst(POINT pos)
{
	int		rank = BuildFindStart(pos), part = PART_ALL;

	if ( rank > 0 )
	{
		DeleteStart(ObjectGetCel(m_blupiStartPos[rank]));
		return TRUE;
	}
	rank = BuildFindAt(pos, &part);
	if ( rank == -1 )  return FALSE;
	ObjectRemove(rank);
	return TRUE;
}

// The original has emptied the cell. What is a bit next to it goes too if the mouse is on it.

void CDecor::BuildDeleteNear(POINT pos)
{
	POINT	place = GetPosView()+pos;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != 0 && !CustomIsText(m_moveObject[i].type) && !IsOnGrid(&m_moveObject[i]) && IsOnPicture(place, m_moveObject[i].posStart) )  ObjectRemove(i);
	}
}
