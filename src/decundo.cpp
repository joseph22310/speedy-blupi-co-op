// DecUndo.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "decor.h"
#include "view.h"

// Not in the original: undo and redo in the editor.
//
// One step is all that has changed between pressing a button of the mouse and releasing it. A lift needs two clicks,
// for its start and its end: this is one step too. Before each step, the whole level is kept: it is not big. The name
// of the level, its music, its background and its size are not a part of it, because they are not changed here.
//
// The steps stay when the player tries the level out, or looks at its page. If it isn't the same level any more when he
// comes back, they are forgotten.

#define MAXUNDO		100
#define UNDOMENU	60		// width of the menu at the left, which hides the level

typedef struct
{
	Cellule		decor[MAXCELX][MAXCELY];
	Cellule		bigDecor[MAXCELX][MAXCELY];
	MoveObject	moveObject[MAXMOVEOBJECT];
	POINT		blupiStartPos[NBTEAM];
	int			blupiStartDir[NBTEAM];
	int			startTeams;
	int			startCoop;
}
BuildState;

typedef struct
{
	BuildState*	pState[MAXUNDO];	// the next one is the last
	int			nb;
}
BuildList;

static BuildList	g_undo = { 0 };
static BuildList	g_redo = { 0 };
static BuildState	g_before;			// before this click, or this movement of the mouse
static BuildState	g_now;
static BuildState	g_left;				// when the player has left the editor
static int			g_level = -1;		// in which level this was
static BOOL			g_bStroke = FALSE;	// is this step already in the list?
static BOOL			g_bLift = FALSE;	// before this click, did a lift still need its end?

static void Empty(BuildList* pList)
{
	while ( pList->nb > 0 )  free(pList->pState[--pList->nb]);
}

static void Push(BuildList* pList, const BuildState* pState)
{
	BuildState*	pNew = (BuildState*)malloc(sizeof(BuildState));

	if ( pNew == NULL )  return;
	*pNew = *pState;
	if ( pList->nb == MAXUNDO )
	{
		free(pList->pState[0]);
		memmove(&pList->pState[0], &pList->pState[1], --pList->nb * sizeof(pList->pState[0]));
	}
	pList->pState[pList->nb++] = pNew;
}

// Is it the same block? Dripping water has two numbers, and the game changes them all the time (CDecor::Build).

static BOOL IsSameCell(const Cellule* pA, const Cellule* pB)
{
	return pA->icon == pB->icon || (pA->icon == 404 && pB->icon == 410) || (pA->icon == 410 && pB->icon == 404);
}

// Is it the same object in the level? Its picture and the place where it is at the moment don't matter: they also move in
// the editor. Only a usual lift can have several pictures, which the player chooses.

static BOOL IsSameObject(const MoveObject* pA, const MoveObject* pB)
{
	if ( pA->type != pB->type )  return FALSE;
	if ( pA->type == 0 )  return TRUE;
	if ( pA->type == TYPE_ASCENSEUR && pA->icon != pB->icon )  return FALSE;
	return pA->stepAdvance == pB->stepAdvance && pA->stepRecede == pB->stepRecede &&
		pA->timeStopStart == pB->timeStopStart && pA->timeStopEnd == pB->timeStopEnd &&
		pA->posStart.x == pB->posStart.x && pA->posStart.y == pB->posStart.y &&
		pA->posEnd.x == pB->posEnd.x && pA->posEnd.y == pB->posEnd.y;
}

static BOOL HasAllObjects(const BuildState* pA, const BuildState* pB)
{
	int		i, j;

	for ( i=0 ; i<MAXMOVEOBJECT ; i++ )
	{
		if ( pB->moveObject[i].type == 0 || IsSameObject(&pA->moveObject[i], &pB->moveObject[i]) )  continue;
		for ( j=0 ; j<MAXMOVEOBJECT && !IsSameObject(&pA->moveObject[j], &pB->moveObject[i]) ; j++ );
		if ( j == MAXMOVEOBJECT )  return FALSE;
	}
	return TRUE;
}

// Does this team have a start place in the level? The first ones always do.

static BOOL HasStart(const BuildState* pState, int team)
{
	return team < MAXTEAM || ((pState->startTeams|pState->startCoop) & 1<<team);
}

static BOOL IsSameStart(const BuildState* pA, const BuildState* pB, int team)
{
	if ( HasStart(pA, team) != HasStart(pB, team) )  return FALSE;
	if ( !HasStart(pA, team) )  return TRUE;
	return pA->blupiStartPos[team].x == pB->blupiStartPos[team].x &&
		pA->blupiStartPos[team].y == pB->blupiStartPos[team].y &&
		pA->blupiStartDir[team] == pB->blupiStartDir[team];
}

static BOOL IsSameState(const BuildState* pA, const BuildState* pB)
{
	int		i;

	if ( memcmp(pA->bigDecor, pB->bigDecor, sizeof(pA->bigDecor)) != 0 )  return FALSE;
	for ( i=0 ; i<MAXCELX*MAXCELY ; i++ )
	{
		if ( !IsSameCell(&pA->decor[0][0]+i, &pB->decor[0][0]+i) )  return FALSE;
	}
	if ( pA->startTeams != pB->startTeams || pA->startCoop != pB->startCoop )  return FALSE;
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !IsSameStart(pA, pB, i) )  return FALSE;
	}
	return HasAllObjects(pA, pB) && HasAllObjects(pB, pA);
}

static void AddCell(RECT* pArea, int x, int y)
{
	RECT	cell = { x, y, x+1, y+1 };

	UnionRect(pArea, pArea, &cell);
}

static void AddPos(RECT* pArea, POINT pos)
{
	AddCell(pArea, pos.x/DIMOBJX, pos.y/DIMOBJY);
}

/////////////////////////////////////////////////////////////////////////////

void CDecor::UndoKeep(void* pDest)
{
	BuildState*	pState = (BuildState*)pDest;

	memcpy(pState->decor, m_decor, sizeof(pState->decor));
	memcpy(pState->bigDecor, m_bigDecor, sizeof(pState->bigDecor));
	memcpy(pState->moveObject, m_moveObject, sizeof(pState->moveObject));
	memcpy(pState->blupiStartPos, m_blupiStartPos, sizeof(pState->blupiStartPos));
	memcpy(pState->blupiStartDir, m_blupiStartDir, sizeof(pState->blupiStartDir));
	pState->startTeams = m_startTeams;
	pState->startCoop  = m_startCoop;
}

// The editor appears. The number is another one for each level.

void CDecor::UndoOpen(int level)
{
	UndoKeep(&g_now);
	if ( level != g_level || !IsSameState(&g_now, &g_left) )
	{
		Empty(&g_undo);
		Empty(&g_redo);
	}
	g_level = level;
	g_bStroke = FALSE;
}

// Nothing can be taken back any more.

void CDecor::UndoForget()
{
	Empty(&g_undo);
	Empty(&g_redo);
	g_level = -1;
}

void CDecor::UndoClose()
{
	UndoKeep(&g_left);
}

// A button of the mouse has been pressed.

void CDecor::UndoStroke()
{
	g_bStroke = FALSE;
}

// These are called before and after everything that the mouse does to the level.

void CDecor::UndoBefore()
{
	UndoKeep(&g_before);
	g_bLift = (m_liftEnd != -1);
}

void CDecor::UndoAfter(BOOL bDelete)
{
	UndoKeep(&g_now);
	if ( IsSameState(&g_before, &g_now) )  return;
	Empty(&g_redo);
	if ( g_bLift && !bDelete )  g_bStroke = TRUE; // the second click
	if ( !g_bStroke )  Push(&g_undo, &g_before);
	g_bStroke = TRUE;

	// Is everything like it was before this step? Then there is nothing to undo.
	if ( g_undo.nb > 0 && IsSameState(g_undo.pState[g_undo.nb-1], &g_now) )
	{
		free(g_undo.pState[--g_undo.nb]);
		g_bStroke = FALSE;
	}
}

BOOL CDecor::UndoIsPossible(BOOL bRedo)
{
	return (bRedo ? g_redo.nb : g_undo.nb) > 0;
}

BOOL CDecor::Undo(BOOL bRedo)
{
	BuildList*	pFrom = bRedo ? &g_redo : &g_undo;
	BuildState*	pState;
	RECT		area;
	POINT		view, move;
	int			i, x, y;
	BOOL		bMove = FALSE;

	if ( pFrom->nb == 0 )  return FALSE;
	UndoKeep(&g_now);
	Push(bRedo ? &g_undo : &g_redo, &g_now);
	pState = pFrom->pState[--pFrom->nb];

	SetRectEmpty(&area);
	for ( x=0 ; x<MAXCELX ; x++ )
	{
		for ( y=0 ; y<MAXCELY ; y++ )
		{
			if ( !IsSameCell(&m_decor[x][y], &pState->decor[x][y]) || m_bigDecor[x][y].icon != pState->bigDecor[x][y].icon )  AddCell(&area, x, y);
		}
	}
	memcpy(m_decor, pState->decor, sizeof(m_decor));
	memcpy(m_bigDecor, pState->bigDecor, sizeof(m_bigDecor));

	// What is still the same goes on moving from where it is.
	for ( i=0 ; i<MAXMOVEOBJECT ; i++ )
	{
		if ( IsSameObject(&m_moveObject[i], &pState->moveObject[i]) )  continue;
		if ( m_moveObject[i].type != 0 )
		{
			AddPos(&area, m_moveObject[i].posStart);
			AddPos(&area, m_moveObject[i].posEnd);
		}
		m_moveObject[i] = pState->moveObject[i];
		if ( m_moveObject[i].type == 0 )  continue;
		AddPos(&area, m_moveObject[i].posStart);
		AddPos(&area, m_moveObject[i].posEnd);
		if ( m_moveObject[i].posStart.x != m_moveObject[i].posEnd.x || m_moveObject[i].posStart.y != m_moveObject[i].posEnd.y )  bMove = TRUE;
	}
	if ( bMove )  AscenseurSynchro(0); // like when a new one is there

	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( IsSameStart(&g_now, pState, i) )  continue;
		if ( HasStart(&g_now, i) )  AddPos(&area, g_now.blupiStartPos[i]);
		if ( HasStart(pState, i) )  AddPos(&area, pState->blupiStartPos[i]);
	}
	memcpy(m_blupiStartPos, pState->blupiStartPos, sizeof(m_blupiStartPos));
	memcpy(m_blupiStartDir, pState->blupiStartDir, sizeof(m_blupiStartDir));
	m_startTeams = pState->startTeams;
	m_startCoop  = pState->startCoop;
	free(pState);

	m_liftEnd = -1;
	g_bStroke = FALSE;

	// The player must see what has changed.
	view = GetPosView();
	if ( IsRectEmpty(&area) )  return TRUE;
	if ( area.left*DIMOBJX < view.x+g_viewDim.x && area.right*DIMOBJX > view.x+UNDOMENU &&
		 area.top*DIMOBJY < view.y+g_viewDim.y && area.bottom*DIMOBJY > view.y )  return TRUE;
	move.x = (area.left+area.right)*DIMOBJX/2 - view.x - g_viewDim.x/2;
	move.y = (area.top+area.bottom)*DIMOBJY/2 - view.y - g_viewDim.y/2;
	ScrollView(move.x, move.y);
	m_posCelHili.x = -1;
	return TRUE;
}
