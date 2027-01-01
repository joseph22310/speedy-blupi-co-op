// DecUndo.cpp
//

#include <windows.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
#include "cannon.h"
#include "buildview.h"
#include "resource.h"
#include "chest.h"
#include "decor.h"
#include "game.h"
#include "joint.h"
#include "paint.h"
#include "view.h"

// Not in the original: undo and redo in the editor.
//
// One step is all that has changed between pressing a button of the mouse and releasing it. A lift needs two clicks,
// for its start and its end: this is one step too. Before each step, the whole level is kept, but packed (KeptState). The name
// of the level, its music, its background and its size are not a part of it, because they are not changed here.
//
// The steps stay when the player tries the level out, or looks at its page. If it isn't the same level any more when he
// comes back, they are forgotten.
//
// If several players build the level together, each one only undoes his own changes: these are kept in joint.cpp.

#define MAXUNDO		100
#define MAXROOM		128000000	// all steps together don't need more than this: with a very large level, there can be fewer of them
#define UNDOMENU	60		// width of the menu at the left, which hides the level

typedef struct					// a level. Behind it, there are its objects, then its cells as CellRun
{
	POINT		dim;
	int			startOffset;		// what a BuildState has between its cells and its objects
	int			nbPlace;
	int			nbRun;
	int			size;				// all of it
}
KeptState;

typedef struct					// so many cells that are the same, one after the other
{
	WORD		nb;
	Cellule		cell;
}
CellRun;

typedef struct
{
	KeptState*	pState[MAXUNDO];	// the next one is the last
	int			nb;
}
BuildList;

static BuildList	g_undo = { 0 };
static BuildList	g_redo = { 0 };
static BuildState	g_before;			// before this click, or this movement of the mouse
static BuildState	g_now;
static BuildState	g_left;				// when the player has left the editor
static BuildState	g_top;				// what is in g_pTop, see GetTop
static const KeptState*	g_pTop = NULL;
static int			g_room = 0;			// so many bytes are kept
static int			g_level = -1;		// in which level this was
static BOOL			g_bStroke = FALSE;	// is this step already in the list?
static BOOL			g_bLift = FALSE;	// before this click, did a lift still need its end?
static int			g_step = 0;			// another number after each change that this player has made
static int			g_change = 0;		// and after each change that somebody has made

static KeptState*	g_pTurnFrom = NULL;	// before the first turn of an area (buildturn.cpp)...
static KeptState*	g_pTurnTo = NULL;	// ...and after the last one
static int			g_turnStep = -1;

#define STARTSIZE	(offsetof(BuildState, moveObject)-offsetof(BuildState, blupiStartPos))

void BuildCopyState(BuildState* pDest, const BuildState* pSource)
{
	int		nb = min(max(pDest->nbPlace, 0), MAXMOVEOBJECT);

	pDest->decor.Copy(pSource->decor);
	pDest->bigDecor.Copy(pSource->bigDecor);
	memcpy(pDest->blupiStartPos, pSource->blupiStartPos, STARTSIZE+pSource->nbPlace*sizeof(MoveObject));
	if ( nb > pDest->nbPlace )  ZeroMemory(&pDest->moveObject[pDest->nbPlace], (nb-pDest->nbPlace)*sizeof(MoveObject));
}

static int PackCells(const Grid<Cellule>* pCells, CellRun* pRun)
{
	const Cellule*	p = pCells->cell;
	const Cellule*	pEnd = p+pCells->GetNb();
	int				i, nb = 0;

	while ( p < pEnd )
	{
		for ( i=1 ; i<0xFFFF && p+i<pEnd && CellIsSame(&p[i], p) ; i++ );
		if ( pRun != NULL )
		{
			pRun[nb].nb   = i;
			pRun[nb].cell = *p;
		}
		p += i;
		nb ++;
	}
	return nb;
}

static KeptState* Keep(const BuildState* pState)
{
	KeptState	kept;
	KeptState*	pKept;
	BYTE*		p;
	int			nb = PackCells(&pState->decor, NULL);

	kept.dim         = POINT(pState->decor.dimX, pState->decor.dimY);
	kept.startOffset = sizeof(KeptState);
	kept.nbPlace     = pState->nbPlace;
	kept.nbRun       = nb+PackCells(&pState->bigDecor, NULL);
	kept.size        = sizeof(KeptState)+STARTSIZE+kept.nbPlace*sizeof(MoveObject)+kept.nbRun*sizeof(CellRun);
	pKept = (KeptState*)malloc(kept.size);
	if ( pKept == NULL )  return NULL;
	*pKept = kept;
	p = (BYTE*)pKept+kept.startOffset;
	memcpy(p, pState->blupiStartPos, STARTSIZE+kept.nbPlace*sizeof(MoveObject));
	p += STARTSIZE+kept.nbPlace*sizeof(MoveObject);
	PackCells(&pState->decor, (CellRun*)p);
	PackCells(&pState->bigDecor, (CellRun*)p+nb);
	return pKept;
}

static void Unkeep(const KeptState* pKept, BuildState* pState)
{
	const BYTE*		p = (const BYTE*)pKept+pKept->startOffset;
	const CellRun*	pRun = (const CellRun*)(p+STARTSIZE+pKept->nbPlace*sizeof(MoveObject));
	Grid<Cellule>*	pCells = &pState->decor;
	int				i, j, n = 0, nb = min(max(pState->nbPlace, 0), MAXMOVEOBJECT);

	pState->decor.SetDim(pKept->dim.x, pKept->dim.y);
	pState->bigDecor.SetDim(pKept->dim.x, pKept->dim.y);
	memcpy(pState->blupiStartPos, p, STARTSIZE+pKept->nbPlace*sizeof(MoveObject));
	if ( nb > pState->nbPlace )  ZeroMemory(&pState->moveObject[pState->nbPlace], (nb-pState->nbPlace)*sizeof(MoveObject));
	for ( i=0 ; i<pKept->nbRun ; i++, pRun++ )
	{
		if ( n == pCells->GetNb() )
		{
			pCells = &pState->bigDecor;
			n = 0;
		}
		for ( j=0 ; j<pRun->nb ; j++ )  pCells->cell[n++] = pRun->cell;
	}
}

static const MoveObject* GetKept(const BuildState* pState, int rank)
{
	static const MoveObject	none = { 0 };

	return (rank < pState->nbPlace) ? &pState->moveObject[rank] : &none;
}

static void Pop(BuildList* pList)
{
	KeptState*	pKept = pList->pState[--pList->nb];

	if ( g_pTop == pKept )  g_pTop = NULL;
	g_room -= pKept->size;
	free(pKept);
}

static void Empty(BuildList* pList)
{
	while ( pList->nb > 0 )  Pop(pList);
}

static void DropFirst(BuildList* pList)
{
	KeptState*	pKept = pList->pState[0];

	memmove(&pList->pState[0], &pList->pState[1], (pList->nb-1)*sizeof(pList->pState[0]));
	pList->pState[pList->nb-1] = pKept;
	Pop(pList);
}

static void Push(BuildList* pList, const BuildState* pState)
{
	KeptState*	pNew = Keep(pState);

	if ( pNew == NULL )  return;
	while ( pList->nb > 0 && (pList->nb == MAXUNDO || g_room+pNew->size > MAXROOM) )  DropFirst(pList);
	g_room += pNew->size;
	pList->pState[pList->nb++] = pNew;
}

// The last one of a list. It is asked for again and again while the mouse moves.

static const BuildState* GetTop(const BuildList* pList)
{
	const KeptState*	pKept = pList->pState[pList->nb-1];

	if ( g_pTop != pKept )  Unkeep(pKept, &g_top);
	g_pTop = pKept;
	return &g_top;
}

// Is it the same block? Dripping water has two numbers, and the game changes them all the time (CDecor::Build).

BOOL BuildIsSameCell(const Cellule* pA, const Cellule* pB)
{
	if ( CellGetPaint(pA) != CellGetPaint(pB) )  return FALSE;
	return pA->icon == pB->icon || (pA->icon == 404 && pB->icon == 410) || (pA->icon == 410 && pB->icon == 404);
}

// Is it the same object in the level? Its picture and the place where it is at the moment don't matter: they also move in
// the editor. Only usual lifts, crates and cannons can have several pictures, which the player chooses, and only two enemies several
// colors. These can also have another number there (FireGet).

BOOL BuildHasIcon(int type)
{
	return type == TYPE_ASCENSEUR || type == TYPE_CAISSE || type == TYPE_CANNON;
}

BOOL BuildHasColor(int type)
{
	return type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK;
}

BOOL BuildIsSameObject(const MoveObject* pA, const MoveObject* pB)
{
	if ( pA->type != pB->type )  return FALSE;
	if ( pA->type == 0 )  return TRUE;
	if ( BuildHasIcon(pA->type) && pA->icon != pB->icon )  return FALSE;
	if ( BuildHasColor(pA->type) && (pA->channel != pB->channel || FireGet(pA) != FireGet(pB)) )  return FALSE;
	if ( ChestGetGroup(pA) != ChestGetGroup(pB) )  return FALSE;
	if ( ObjectGetDepth(pA) != ObjectGetDepth(pB) || ObjectGetRaw(pA) != ObjectGetRaw(pB) )  return FALSE;
	return pA->stepAdvance == pB->stepAdvance && pA->stepRecede == pB->stepRecede &&
		pA->timeStopStart == pB->timeStopStart && pA->timeStopEnd == pB->timeStopEnd &&
		pA->posStart.x == pB->posStart.x && pA->posStart.y == pB->posStart.y &&
		pA->posEnd.x == pB->posEnd.x && pA->posEnd.y == pB->posEnd.y;
}

static BOOL HasAllObjects(const BuildState* pA, const BuildState* pB)
{
	int		i, j;

	for ( i=0 ; i<pB->nbPlace ; i++ )
	{
		if ( pB->moveObject[i].type == 0 || BuildIsSameObject(GetKept(pA, i), &pB->moveObject[i]) )  continue;
		for ( j=0 ; j<pA->nbPlace && !BuildIsSameObject(&pA->moveObject[j], &pB->moveObject[i]) ; j++ );
		if ( j == pA->nbPlace )  return FALSE;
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

	if ( !pA->decor.IsSameDim(pB->decor) )  return FALSE;
	if ( memcmp(pA->bigDecor.cell, pB->bigDecor.cell, pA->bigDecor.GetSize()) != 0 )  return FALSE;
	for ( i=0 ; i<pA->decor.GetNb() ; i++ )
	{
		if ( !BuildIsSameCell(&pA->decor.cell[i], &pB->decor.cell[i]) )  return FALSE;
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

void CDecor::UndoKeep(BuildState* pState)
{
	if ( pState->nbPlace > g_nbPlace )  ZeroMemory(&pState->moveObject[g_nbPlace], (pState->nbPlace-g_nbPlace)*sizeof(MoveObject));
	pState->nbPlace = g_nbPlace;
	pState->decor.Copy(m_decor);
	pState->bigDecor.Copy(m_bigDecor);
	memcpy(pState->moveObject, m_moveObject, g_nbPlace*sizeof(MoveObject));
	memcpy(pState->blupiStartPos, m_blupiStartPos, sizeof(pState->blupiStartPos));
	memcpy(pState->blupiStartDir, m_blupiStartDir, sizeof(pState->blupiStartDir));
	pState->startTeams = m_startTeams;
	pState->startCoop  = m_startCoop;
}

// The editor appears. The number is another one for each level.

void CDecor::UndoOpen(int level)
{
	g_bStroke = FALSE;
	g_step ++;
	g_change ++;
	LayersOpen(level);
	if ( JointIsHere() )  return;
	UndoKeep(&g_now);
	if ( level != g_level || !IsSameState(&g_now, &g_left) )
	{
		Empty(&g_undo);
		Empty(&g_redo);
	}
	g_level = level;
}

// Nothing can be taken back any more.

void CDecor::UndoForget()
{
	Empty(&g_undo);
	Empty(&g_redo);
	g_level = -1;
	g_turnStep = -1;
}

void CDecor::UndoClose()
{
	if ( !JointIsHere() )  UndoKeep(&g_left);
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

// Where there is no block any more, there is no color either.

void CDecor::PaintClean()
{
	int		i;

	for ( i=0 ; i<m_decor.GetNb() ; i++ )
	{
		if ( m_decor.cell[i].icon == -1 )     CellSetPaint(&m_decor.cell[i], 0);
		if ( m_bigDecor.cell[i].icon == -1 )  CellSetPaint(&m_bigDecor.cell[i], 0);
	}
}

// The layers that the player has closed are like before this change again (see buildlayer.cpp). Returns TRUE if they were not.

BOOL CDecor::LayersKeep()
{
	static BuildState	level;
	BOOL				bSame;

	if ( !LayersAreUsed() || !g_before.decor.IsSameDim(m_decor) )  return FALSE;
	UndoKeep(&g_now);
	BuildCopyState(&level, LayerIsClosed(LAYER_OBJECTS) ? &g_before : &g_now);
	level.decor.Copy(LayerIsClosed(LAYER_BLOCKS) ? g_before.decor : g_now.decor);
	level.bigDecor.Copy(LayerIsClosed(LAYER_BACK) ? g_before.bigDecor : g_now.bigDecor);
	bSame = IsSameState(&level, &g_now);
	if ( bSame && (!LayerIsClosed(LAYER_OBJECTS) || (g_before.nbPlace == g_now.nbPlace &&
		 memcmp(g_before.moveObject, g_now.moveObject, g_now.nbPlace*sizeof(MoveObject)) == 0)) )  return FALSE;
	UndoTake(&level);
	if ( LayerIsClosed(LAYER_OBJECTS) )		// also in the same order, and where they are at the moment
	{
		SetPlaces(g_before.nbPlace);
		memcpy(m_moveObject, g_before.moveObject, g_nbPlace*sizeof(MoveObject));
	}
	return !bSame;
}

void CDecor::UndoAfter(BOOL bDelete, BOOL bEdges)
{
	BOOL	bKept;

	if ( JointIsHere() && !JointIsNew() )          CustomRemoveAll(JointIsLarge());
	else if ( JointIsHere() && !JointIsNewest() )  CustomRemoveNewest();
	else if ( JointIsHere() && !JointIsLatest() )  CustomRemoveLatest();
	else if ( JointIsHere() && !JointIsTurned() )  CustomRemoveTurned();
	else if ( JointIsHere() && !JointIsFar() )     CustomRemoveFar();
	PaintClean();
	TeleAdapt();
	if ( bEdges )  EdgeFollow(&g_before);
	bKept = LayersKeep();
	UndoKeep(&g_now);
	if ( IsSameState(&g_before, &g_now) )
	{
		if ( bKept )  ShowNote(TX_LAYERNOTE);
		return;
	}
	g_step ++;
	g_change ++;
	if ( g_bLift && !bDelete )  g_bStroke = TRUE; // the second click
	if ( JointIsHere() )
	{
		g_bStroke = JointEdit(&g_before, &g_now, g_bStroke);
		UndoTake(JointGetLevel());
		return;
	}
	Empty(&g_redo);
	if ( !g_bStroke )  Push(&g_undo, &g_before);
	g_bStroke = TRUE;

	// Is everything like it was before this step? Then there is nothing to undo.
	if ( g_undo.nb > 0 && IsSameState(GetTop(&g_undo), &g_now) )
	{
		Pop(&g_undo);
		g_bStroke = FALSE;
	}
}

// Another number after each change that this player has made.

int CDecor::UndoGetStep()
{
	return g_step;
}

// The same for those of all players. The windows with lists (buildside.h) ask for it.

int CDecor::UndoGetChange()
{
	return g_change;
}

// What has happened since UndoBefore doesn't count: it was not possible to do all of it.

void CDecor::UndoCancel()
{
	g_change ++;
	m_decor.Copy(g_before.decor);
	m_bigDecor.Copy(g_before.bigDecor);
	SetPlaces(g_before.nbPlace);
	memcpy(m_moveObject, g_before.moveObject, g_nbPlace*sizeof(MoveObject));
	memcpy(m_blupiStartPos, g_before.blupiStartPos, sizeof(m_blupiStartPos));
	memcpy(m_blupiStartDir, g_before.blupiStartDir, sizeof(m_blupiStartDir));
	m_startTeams = g_before.startTeams;
	m_startCoop  = g_before.startCoop;
	m_liftEnd = -1;
}

BOOL CDecor::UndoIsPossible(BOOL bRedo)
{
	if ( JointIsHere() )  return JointCanUndo(bRedo);
	return (bRedo ? g_redo.nb : g_undo.nb) > 0;
}

// The level is like this from now on, except for its page. What is still the same goes on moving from where it is.

void CDecor::UndoTake(const BuildState* pLevel)
{
	static BuildState	level;
	static BOOL			bFound[MAXMOVEOBJECT];
	BOOL	bMove = FALSE;
	int		i, j, x, y;

	if ( !pLevel->decor.IsSameDim(m_decor) )  return;		// it can't change here
	g_change ++;
	BuildCopyState(&level, pLevel);
	ZeroMemory(bFound, sizeof(bFound));
	SetPlaces(max(g_nbPlace, level.nbPlace));
	for ( x=0 ; x<g_celX ; x++ )
	{
		for ( y=0 ; y<g_celY ; y++ )
		{
			// Without the first game, there are no pictures for these blocks: see CDecor::Read.
			if ( !HasFirstGame() && level.decor[x][y].icon >= Object::Dream_1 && level.decor[x][y].icon <= Object::Dream_20 )  level.decor[x][y].icon = Object::KidsSquare_1;
			if ( !BuildIsSameCell(&m_decor[x][y], &level.decor[x][y]) )  m_decor[x][y] = level.decor[x][y];
		}
	}
	m_bigDecor.Copy(level.bigDecor);

	for ( i=0 ; i<level.nbPlace && !HasFirstGame() ; i++ )
	{
		if ( (level.moveObject[i].type == TYPE_ASCENSEUR || level.moveObject[i].type == TYPE_CAISSE) && level.moveObject[i].icon >= Object::Dream_1 && level.moveObject[i].icon <= Object::Dream_20 )  level.moveObject[i].icon = Object::KidsSquare_1;
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == 0 )  continue;
		j = 0;
		if ( !bFound[i] && BuildIsSameObject(&m_moveObject[i], &level.moveObject[i]) )  j = i;	// most of them have the same place
		for ( ; j<level.nbPlace && (bFound[j] || !BuildIsSameObject(&m_moveObject[i], &level.moveObject[j])) ; j++ );
		if ( j < level.nbPlace )
		{
			bFound[j] = TRUE;
			continue;
		}
		ZeroMemory(&m_moveObject[i], sizeof(MoveObject));
		if ( m_liftEnd == i )     m_liftEnd = -1;		// somebody has removed it before it had an end
		if ( g_build.lift == i )  g_build.lift = -1;	// or while this player was moving its end
	}
	for ( i=j=0 ; j<level.nbPlace ; j++ )
	{
		if ( level.moveObject[j].type == 0 || bFound[j] )  continue;
		while ( i < g_nbPlace && m_moveObject[i].type != 0 )  i ++;
		if ( i == g_nbPlace )  break;
		m_moveObject[i] = level.moveObject[j];
		m_moveObject[i].posCurrent = m_moveObject[i].posStart;
		m_moveObject[i].step  = STEP_STOPSTART;
		m_moveObject[i].time  = 0;
		m_moveObject[i].phase = 0;
		if ( m_moveObject[i].posStart.x != m_moveObject[i].posEnd.x || m_moveObject[i].posStart.y != m_moveObject[i].posEnd.y )  bMove = TRUE;
	}
	if ( bMove )  AscenseurSynchro(0);

	memcpy(m_blupiStartPos, level.blupiStartPos, sizeof(m_blupiStartPos));
	memcpy(m_blupiStartDir, level.blupiStartDir, sizeof(m_blupiStartDir));
	m_startTeams = level.startTeams;
	m_startCoop  = level.startCoop;
}

BOOL CDecor::Undo(BOOL bRedo)
{
	BuildList*	pFrom = bRedo ? &g_redo : &g_undo;
	const BuildState*	pState;
	RECT		area;
	int			i, x, y;
	BOOL		bMove = FALSE;

	g_step ++;
	g_change ++;
	if ( JointIsHere() )
	{
		if ( !JointUndo(bRedo, &area) )  return FALSE;
		UndoTake(JointGetLevel());
		m_liftEnd = -1;
		g_bStroke = FALSE;
		UndoLook(area);
		return TRUE;
	}
	if ( pFrom->nb == 0 )  return FALSE;
	UndoKeep(&g_now);
	Push(bRedo ? &g_undo : &g_redo, &g_now);
	pState = GetTop(pFrom);
	if ( !pState->decor.IsSameDim(m_decor) )
	{
		UndoForget();
		return FALSE;
	}

	SetRectEmpty(&area);
	for ( x=0 ; x<g_celX ; x++ )
	{
		for ( y=0 ; y<g_celY ; y++ )
		{
			if ( !BuildIsSameCell(&m_decor[x][y], &pState->decor[x][y]) || !CellIsSame(&m_bigDecor[x][y], &pState->bigDecor[x][y]) )  AddCell(&area, x, y);
		}
	}
	m_decor.Copy(pState->decor);
	m_bigDecor.Copy(pState->bigDecor);

	// What is still the same goes on moving from where it is.
	SetPlaces(max(g_nbPlace, pState->nbPlace));
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( BuildIsSameObject(&m_moveObject[i], GetKept(pState, i)) )  continue;
		if ( m_moveObject[i].type != 0 )
		{
			AddPos(&area, m_moveObject[i].posStart);
			AddPos(&area, m_moveObject[i].posEnd);
		}
		m_moveObject[i] = *GetKept(pState, i);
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
	Pop(pFrom);

	m_liftEnd = -1;
	g_bStroke = FALSE;
	UndoLook(area);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// When an area turns again, the last turn is taken back first. If others build here too, what they have changed since then stays.

void CDecor::TurnBegin()
{
	free(g_pTurnFrom);
	UndoKeep(&g_now);
	g_pTurnFrom = Keep(&g_now);
}

void CDecor::TurnEnd()
{
	free(g_pTurnTo);
	UndoKeep(&g_now);
	g_pTurnTo  = Keep(&g_now);
	g_turnStep = g_step;
}

// Has he changed nothing else since then?

BOOL CDecor::TurnIsLast()
{
	return g_turnStep == g_step && g_pTurnFrom != NULL && g_pTurnTo != NULL && g_pTurnTo->dim.x == g_celX && g_pTurnTo->dim.y == g_celY;
}

static void MatchObjects(const BuildState* pA, const BuildState* pB, BOOL* pFoundA, BOOL* pFoundB)
{
	int		i, j;

	ZeroMemory(pFoundA, MAXMOVEOBJECT*sizeof(BOOL));
	ZeroMemory(pFoundB, MAXMOVEOBJECT*sizeof(BOOL));
	for ( i=0 ; i<min(pA->nbPlace, pB->nbPlace) ; i++ )		// most of them have the same place
	{
		if ( BuildIsSameObject(&pA->moveObject[i], &pB->moveObject[i]) )  pFoundA[i] = pFoundB[i] = TRUE;
	}
	for ( i=0 ; i<pA->nbPlace ; i++ )
	{
		if ( pFoundA[i] || pA->moveObject[i].type == 0 )  continue;
		for ( j=0 ; j<pB->nbPlace && (pFoundB[j] || !BuildIsSameObject(&pA->moveObject[i], &pB->moveObject[j])) ; j++ );
		if ( j < pB->nbPlace )  pFoundA[i] = pFoundB[j] = TRUE;
	}
}

void CDecor::TurnBack()
{
	static BOOL	bFrom[MAXMOVEOBJECT], bTo[MAXMOVEOBJECT];
	const BuildState*	pFrom = &g_now;
	const BuildState*	pTo   = &g_top;
	int		i, j, bits;

	g_pTop = NULL;
	Unkeep(g_pTurnFrom, &g_now);
	Unkeep(g_pTurnTo, &g_top);

	for ( i=0 ; i<m_decor.GetNb() ; i++ )
	{
		if ( !BuildIsSameCell(&pFrom->decor.cell[i], &pTo->decor.cell[i]) && BuildIsSameCell(&m_decor.cell[i], &pTo->decor.cell[i]) )  m_decor.cell[i] = pFrom->decor.cell[i];
		if ( !CellIsSame(&pFrom->bigDecor.cell[i], &pTo->bigDecor.cell[i]) && CellIsSame(&m_bigDecor.cell[i], &pTo->bigDecor.cell[i]) )  m_bigDecor.cell[i] = pFrom->bigDecor.cell[i];
	}
	MatchObjects(pFrom, pTo, bFrom, bTo);
	for ( i=0 ; i<pTo->nbPlace ; i++ )
	{
		if ( bTo[i] || pTo->moveObject[i].type == 0 )  continue;
		for ( j=0 ; j<g_nbPlace && !BuildIsSameObject(&m_moveObject[j], &pTo->moveObject[i]) ; j++ );
		if ( j < g_nbPlace )  ZeroMemory(&m_moveObject[j], sizeof(MoveObject));
	}
	for ( i=0 ; i<pFrom->nbPlace ; i++ )
	{
		if ( bFrom[i] || pFrom->moveObject[i].type == 0 )  continue;
		j = MoveObjectFree();
		if ( j == -1 )  break;
		m_moveObject[j] = pFrom->moveObject[i];
		m_moveObject[j].posCurrent = m_moveObject[j].posStart;
		m_moveObject[j].step  = STEP_STOPSTART;
		m_moveObject[j].time  = 0;
		m_moveObject[j].phase = 0;
	}
	AscenseurSynchro(0);
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( IsSameStart(pFrom, pTo, i) )  continue;
		m_blupiStartPos[i] = pFrom->blupiStartPos[i];
		m_blupiStartDir[i] = pFrom->blupiStartDir[i];
	}
	bits = pFrom->startTeams^pTo->startTeams;
	m_startTeams = (m_startTeams & ~bits) | (pFrom->startTeams & bits);
	bits = pFrom->startCoop^pTo->startCoop;
	m_startCoop = (m_startCoop & ~bits) | (pFrom->startCoop & bits);
	m_liftEnd = -1;
}

// The player must see what has changed.

void CDecor::UndoLook(RECT area)
{
	POINT	view = GetPosView(), move;

	if ( IsRectEmpty(&area) )  return;
	if ( area.left*DIMOBJX < view.x+g_viewDim.x && area.right*DIMOBJX > view.x+UNDOMENU*GetToolsZoom() &&
		 area.top*DIMOBJY < view.y+g_viewDim.y && area.bottom*DIMOBJY > view.y )  return;
	move.x = (area.left+area.right)*DIMOBJX/2 - view.x - g_viewDim.x/2;
	move.y = (area.top+area.bottom)*DIMOBJY/2 - view.y - g_viewDim.y/2;
	ScrollView(move.x, move.y);
	m_posCelHili.x = -1;
}

/////////////////////////////////////////////////////////////////////////////
// For the tutorial (buildtour.h): the level of the player is put away with its undo steps, and an empty one is here instead.
// Nothing of this is written to a file.

BOOL CDecor::LevelTour(int what)
{
	static struct
	{
		KeptState*	pLevel;
		BuildList	undo, redo;
		int			room, level, step, turnStep;
		KeptState*	pTurnFrom;
		KeptState*	pTurnTo;
		BOOL		bStroke, bLift;
		int			nbPlace;
		POINT		posDecor, dimDecor, posCelHili, dimCelHili;
		int			iconLift, liftEnd;
		int			last[sizeof(m_lastDecorIndexes)/sizeof(m_lastDecorIndexes[0])];
	}
	kept = { NULL };
	int		i;

	g_change ++;
	if ( what == TOUR_KEEP )
	{
		UndoKeep(&g_now);
		kept.pLevel = Keep(&g_now);
		if ( kept.pLevel == NULL )  return FALSE;
		kept.undo       = g_undo;
		kept.redo       = g_redo;
		kept.room       = g_room;
		kept.level      = g_level;
		kept.step       = g_step;
		kept.turnStep   = g_turnStep;
		kept.pTurnFrom  = g_pTurnFrom;
		kept.pTurnTo    = g_pTurnTo;
		kept.bStroke    = g_bStroke;
		kept.bLift      = g_bLift;
		kept.nbPlace    = g_nbPlace;
		kept.posDecor   = m_posDecor;
		kept.dimDecor   = m_dimDecor;
		kept.posCelHili = m_posCelHili;
		kept.dimCelHili = m_dimCelHili;
		kept.iconLift   = m_iconLift;
		kept.liftEnd    = m_liftEnd;
		memcpy(kept.last, m_lastDecorIndexes, sizeof(kept.last));
		g_undo.nb   = 0;
		g_redo.nb   = 0;
		g_room      = 0;
		g_pTop      = NULL;
		g_pTurnFrom = NULL;
		g_pTurnTo   = NULL;
		return TRUE;
	}

	UndoForget();
	free(g_pTurnFrom);
	free(g_pTurnTo);
	g_pTurnFrom = NULL;
	g_pTurnTo   = NULL;
	g_bStroke   = FALSE;
	if ( what == TOUR_CLEAN )
	{
		m_dimDecor = POINT(OLDCELX, OLDCELY);
		SetCells(m_dimDecor);
		CellClear(m_decor.cell, m_decor.GetNb());
		CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
		SetPlaces(OLDOBJECT);
		ZeroMemory(m_moveObject, OLDOBJECT*sizeof(MoveObject));
		for ( i=0 ; i<NBTEAM ; i++ )
		{
			m_blupiStartPos[i] = POINT(2*DIMOBJX, (OLDCELY-4)*DIMOBJY);		// the first ones always are somewhere: far away
			m_blupiStartDir[i] = DIR_RIGHT;
		}
		m_startTeams = 0;
		m_startCoop  = 0;
		m_posCelHili = POINT(-1, -1);
		m_iconLift   = 0;
		m_liftEnd    = -1;
		ZeroMemory(m_lastDecorIndexes, sizeof(m_lastDecorIndexes));
	}
	if ( what == TOUR_BACK && kept.pLevel != NULL )
	{
		Unkeep(kept.pLevel, &g_now);
		free(kept.pLevel);
		kept.pLevel = NULL;
		m_dimDecor  = kept.dimDecor;
		SetCells(POINT(g_now.decor.dimX, g_now.decor.dimY));
		m_decor.Copy(g_now.decor);
		m_bigDecor.Copy(g_now.bigDecor);
		SetPlaces(kept.nbPlace);
		memcpy(m_moveObject, g_now.moveObject, g_nbPlace*sizeof(MoveObject));
		memcpy(m_blupiStartPos, g_now.blupiStartPos, sizeof(m_blupiStartPos));
		memcpy(m_blupiStartDir, g_now.blupiStartDir, sizeof(m_blupiStartDir));
		m_startTeams = g_now.startTeams;
		m_startCoop  = g_now.startCoop;
		m_posDecor   = kept.posDecor;
		m_posCelHili = kept.posCelHili;
		m_dimCelHili = kept.dimCelHili;
		m_iconLift   = kept.iconLift;
		m_liftEnd    = kept.liftEnd;
		memcpy(m_lastDecorIndexes, kept.last, sizeof(kept.last));
		g_undo      = kept.undo;
		g_redo      = kept.redo;
		g_room      = kept.room;
		g_level     = kept.level;
		g_step      = kept.step;
		g_turnStep  = kept.turnStep;
		g_pTurnFrom = kept.pTurnFrom;
		g_pTurnTo   = kept.pTurnTo;
		g_bStroke   = kept.bStroke;
		g_bLift     = kept.bLift;
		g_pTop      = NULL;
	}
	PictureReset();
	return TRUE;
}
