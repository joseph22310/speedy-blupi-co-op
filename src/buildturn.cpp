// BuildTurn.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "build.h"
#include "cannon.h"
#include "custom.h"
#include "deccustom.h"
#include "dectables.h"
#include "def.h"
#include "event.h"
#include "paint.h"
#include "resource.h"
#include "view.h"

// Not in the original: a selected area, or the piece on the mouse, turns by 90 degrees to the right.
//
// What is in it changes places, and so do the ways of all moving things. There are only pictures of a few blocks that can turn
// too: fans and their wind, one-way doors, pipes, and all blocks that take their look from those around them. A bomb can be on
// the floor, at a wall or below the ceiling. Everything else stays upright.
//
// The area often covers other blocks after a turn. They don't turn with it when the player goes on: each click takes back the
// one before (CDecor::TurnBack), and turns what he has selected once more. After four of them, everything is like before.

// To the right, down, to the left, up

static const short table_turn[][4] =
{
	{ 129, 135, 126, 132 }, { 130, 136, 127, 133 }, { 131, 137, 128, 134 },							// fans
	{ 114, 122, 110, 118 }, { 115, 123, 111, 119 }, { 116, 124, 112, 120 }, { 117, 125, 113, 121 },	// wind
	{ ICON_ONEWAY+ONEWAY_RIGHT, ICON_ONEWAY+ONEWAY_DOWN, ICON_ONEWAY+ONEWAY_LEFT, ICON_ONEWAY+ONEWAY_UP },
	{ 251, 254, 251, 254 }, { 252, 255, 252, 255 }, { 253, 254, 253, 254 },							// pipes
};

// The same for what version 1.73 doesn't know. In a level that can't have them, they stay as they are.

static const short table_turned[][4] =
{
	{ ICON_GRAVITYMORE, ICON_GRAVITYMORE+2, ICON_GRAVITYMORE+1, ICON_GRAVITY },
	{ ICON_SPRINGSIDE, ICON_SPRINGDOWN, ICON_SPRINGSIDE+1, 211 },
	{ ICON_LIGHTNINGMORE, 304, ICON_LIGHTNINGMORE+2, ICON_LIGHTNINGMORE+4 },
	{ ICON_LIGHTNINGMORE+1, 305, ICON_LIGHTNINGMORE+3, ICON_LIGHTNINGMORE+5 },
};

static const short table_bomb[4] = { TYPE_BOMBEDOWN, TYPE_BOMBELEFT, TYPE_BOMBEUP, TYPE_BOMBERIGHT };

// Some of the blocks that depend on their neighbors have several pictures, see CDecor::AdaptMidBorder.

static const short table_same[][2] =
{
	{ 156, 35 }, { 362, 347 }, { 363, 348 }, { 342, 341 }, { 343, 341 }, { 344, 341 }, { 345, 341 }, { 346, 341 },
	{ 279, 268 }, { 280, 269 }, { 281, 264 }, { 282, 265 }, { 300, 289 }, { 302, 285 }, { 303, 286 },
};

#define ADAPTROWS		9		// of table_adapt_decor
#define ADAPTFROMAGE	2

// The bits of the place in a row: 1 -> there is a neighbor below it, 2 above, 4 at the right, 8 at the left.

static int TurnAdapted(const int* pTable, int rows, int icon)
{
	int		i, turned;

	for ( i=0 ; i<rows*16 ; i++ )
	{
		if ( pTable[i] != icon )  continue;
		turned = ((i & 2) ? 4 : 0) | ((i & 4) ? 1 : 0) | ((i & 1) ? 8 : 0) | ((i & 8) ? 2 : 0);
		return pTable[(i & ~15) | turned];
	}
	return -1;
}

static int TurnIcon(int icon)
{
	int		i, j, base = icon, other;

	if ( icon == -1 )  return icon;
	for ( i=0 ; i<sizeof(table_turn)/sizeof(table_turn[0]) ; i++ )
	{
		for ( j=0 ; j<4 ; j++ )
		{
			if ( table_turn[i][j] == icon )  return table_turn[i][(j+1)%4];
		}
	}
	for ( i=0 ; i<sizeof(table_turned)/sizeof(table_turned[0]) && TurnedCan() ; i++ )
	{
		for ( j=0 ; j<4 ; j++ )
		{
			if ( table_turned[i][j] == icon )  return table_turned[i][(j+1)%4];
		}
	}
	for ( i=0 ; i<sizeof(table_same)/sizeof(table_same[0]) ; i++ )
	{
		if ( table_same[i][0] == icon )  base = table_same[i][1];
	}
	other = TurnAdapted(table_adapt_decor, ADAPTROWS, base);
	if ( other == -1 )  other = TurnAdapted(table_adapt_fromage, ADAPTFROMAGE, base);
	return (other == -1 || other == base) ? icon : other;
}

// Water: the block below the surface, or -1. The next one is the surface.

static int GetWater(int icon)
{
	if ( icon == 91 || icon == 92 )  return 91;
	return (icon >= ICON_WATER && icon < ICON_WATER+2*NBWATER) ? icon-(icon-ICON_WATER)%2 : -1;
}

static void TurnWater(BuildPiece* pPiece)
{
	int		x, y, water;
	BOOL	bSurface = FALSE;

	for ( x=0 ; x<pPiece->dim.x && !bSurface ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y && !bSurface ; y++ )
		{
			water = GetWater(pPiece->decor[x][y].icon);
			bSurface = (water != -1 && pPiece->decor[x][y].icon != water);
		}
	}
	for ( x=0 ; x<pPiece->dim.x && bSurface ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			water = GetWater(pPiece->decor[x][y].icon);
			if ( water != -1 )  pPiece->decor[x][y].icon = (y > 0 && GetWater(pPiece->decor[x][y-1].icon) == water) ? water : water+1;
		}
	}
}

static POINT TurnPos(POINT pos, POINT rest, POINT newRest, POINT dim)
{
	return POINT((dim.y-1)*DIMOBJX-(pos.y-rest.y)+newRest.x, pos.x-rest.x+newRest.y);
}

// bCustom: the level can have the items of custom.h.

BOOL PieceTurn(BuildPiece* pPiece, BOOL bCustom)
{
	BuildPiece*	pOld = (BuildPiece*)malloc(sizeof(BuildPiece));		// it is large
	POINT		dim = pPiece->dim, rest, newRest;
	MoveObject*	pObject;
	int			i, j, x, y;

	if ( pOld == NULL )  return FALSE;
	*pOld = *pPiece;
	pPiece->dim     = POINT(dim.y, dim.x);
	pPiece->bTurned = TRUE;
	for ( x=0 ; x<pPiece->dim.x ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			pPiece->decor[x][y]      = pOld->decor[y][dim.y-1-x];
			pPiece->decor[x][y].icon = TurnIcon(pPiece->decor[x][y].icon);
			CellClear(&pPiece->bigDecor[x][y], 1);
		}
	}
	for ( x=0 ; x<dim.x ; x++ )
	{
		for ( y=0 ; y<dim.y ; y++ )
		{
			if ( pOld->bigDecor[x][y].icon == -1 )  continue;
			i = dim.y-1-y-((pOld->bigDecor[x][y].icon == BIGMARINE) ? 0 : 1);		// it has two cells
			pPiece->bigDecor[max(i, 0)][x] = pOld->bigDecor[x][y];
		}
	}
	TurnWater(pPiece);

	for ( i=0 ; i<pPiece->nbObject ; i++ )
	{
		pObject = &pPiece->object[i];
		rest = ObjectGetRest(pObject->type);
		for ( j=0 ; j<4 && table_bomb[j]!=pObject->type ; j++ );
		if ( j < 4 && bCustom )
		{
			pObject->type    = table_bomb[(j+1)%4];
			pObject->channel = (j%2 == 0) ? CHOBJECT : CHELEMENT;
			pObject->icon    = (j == 0) ? ICON_WALLBOMB : (j == 1) ? 48 : (j == 2) ? ICON_WALLBOMB+9 : 12;	// like when they are placed
		}
		newRest = ObjectGetRest(pObject->type);
		pObject->posStart   = TurnPos(pObject->posStart, rest, newRest, dim);
		pObject->posEnd     = TurnPos(pObject->posEnd, rest, newRest, dim);
		pObject->posCurrent = pObject->posStart;
		if ( pObject->type == TYPE_ASCENSEUR )  pObject->icon = TurnIcon(pObject->icon);
		if ( pObject->type == TYPE_CANNON )     CannonSet(pObject, CANNON_WAY, (CannonGet(pObject, CANNON_WAY)+NBCANNON/4)%NBCANNON);
	}
	rest = POINT(2, (BLUPIOFFY));		// see CDecor::PlaceDecor10
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( pPiece->starts & 1<<i )  pPiece->startPos[i] = TurnPos(pPiece->startPos[i], rest, rest, dim);
	}
	free(pOld);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

static RECT			g_from;			// where the selected area was at first...
static RECT			g_to;			// ...and where it is now
static int			g_turns;

// Its middle stays where it is, if there is enough room.

static BOOL GetPlace(RECT area, int turns, RECT* pPlace)
{
	POINT	dim = POINT(area.right-area.left, area.bottom-area.top);
	int		x = area.left+(dim.x-dim.y)/2, y = area.top+(dim.y-dim.x)/2;

	*pPlace = area;
	if ( turns%2 == 0 )  return TRUE;
	if ( dim.y > g_celX || dim.x > g_celY )  return FALSE;
	x = min(max(x, 0), g_celX-dim.y);
	y = min(max(y, 0), g_celY-dim.x);
	*pPlace = RECT(x, y, x+dim.y, y+dim.x);
	return TRUE;
}

void CEvent::BuildTurn()
{
	BuildPiece*	pPiece;
	POINT	dim;
	RECT	place;
	int		i;
	BOOL	bAgain, bOK = TRUE;

	if ( g_build.tool == TOOL_PASTE && g_build.pPiece != NULL )
	{
		dim = g_build.pPiece->dim;
		if ( dim.x > MAXCELY || dim.y > MAXCELX )  return;
		if ( PieceTurn(g_build.pPiece, BuildHasCustom()) )  g_build.grip = POINT(dim.y-1-g_build.grip.y, g_build.grip.x);
		return;
	}
	if ( !g_build.bArea )  return;

	bAgain = m_pDecor->TurnIsLast() && EqualRect(&g_build.area, &g_to);
	if ( !bAgain )
	{
		g_from  = g_build.area;
		g_turns = 0;
	}
	if ( !GetPlace(g_from, g_turns+1, &place) )
	{
		ShowNote(TX_BUILDNOTURN);
		return;
	}
	pPiece = (BuildPiece*)malloc(sizeof(BuildPiece));
	if ( pPiece == NULL )  return;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( bAgain )  m_pDecor->TurnBack();
	m_pDecor->TurnBegin();		// what others have built since then is a part of it
	if ( g_turns != 3 )
	{
		m_pDecor->BuildCopy(g_from, pPiece);
		for ( i=0 ; i<=g_turns && bOK ; i++ )  bOK = PieceTurn(pPiece, BuildHasCustom());
		if ( bOK )  m_pDecor->BuildErase(g_from, FALSE);
		if ( bOK )  bOK = m_pDecor->BuildPaste(pPiece, POINT(place.left, place.top), FALSE, TRUE);
	}
	free(pPiece);
	if ( !bOK )
	{
		m_pDecor->UndoCancel();
		g_build.bFull = FALSE;
		ShowNote((g_nbPlace > OLDOBJECT) ? TX_BUILDALLFULL : TX_BUILDNOFIT);
		BuildButtons();
		return;
	}
	g_turns = (g_turns+1)%4;
	m_pDecor->UndoAfter(FALSE);
	m_pDecor->TurnEnd();
	g_to = g_build.area = place;
	BuildButtons();
}
