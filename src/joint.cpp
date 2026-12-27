// Joint.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "def.h"
#include "game.h"
#include "joint.h"

#define MAXUNDO			100
#define MOUSESEND		50			// ms
#define MOUSEKEEP		1000		// it is sent at least so often
#define MOUSETIME		4000		// without a message for so long, it isn't shown any more
#define MOUSEGLIDE		60.0		// how fast it goes to its new place (ms)
#define SAVETIME		10000		// the host writes the file at most so often
#define AGAINTIME		3000		// ms between two JOINTMSG_AGAIN
#define WAITTIME		10000		// the host has never sent back an own edit after this time (ms): something is wrong
#define BEGINTIME		1000		// ms between two JOINTMSG_BEGIN for the same player, if his level is damaged
#define MAXID			0x7FFFFFFF

/////////////////////////////////////////////////////////////////////////////
// The messages. All of them begin with COOPMSG_JOINT and one of these.

enum
{
	JOINTMSG_BEGIN,
	JOINTMSG_END,
	JOINTMSG_EDIT,
	JOINTMSG_HERE,
	JOINTMSG_AGAIN,
	JOINTMSG_MOUSE,
	JOINTMSG_EDITLARGE
};

#pragma pack(push, 1)

typedef struct
{
	BYTE	type;
	BYTE	kind;
	BYTE	session;		// see g_session
	BYTE	player;
	BYTE	value;
}
MsgJoint;

typedef struct				// JOINTMSG_AGAIN
{
	BYTE	type;
	BYTE	kind;
	BYTE	session;
	int		id;				// the last edit that this player has sent: the host has got it before this message
}
MsgAgain;

typedef struct				// an object, with all that the player chooses
{
	BYTE	type;
	BYTE	channel;
	short	icon;
	short	x, y;			// posStart
	short	endX, endY;
	int		advance, recede;
	int		stopStart, stopEnd;
}
SmallObject;

typedef struct				// a start place
{
	BYTE	bTeams;			// its bit in BuildState::startTeams
	BYTE	bCoop;			// and startCoop
	BYTE	dir;
	short	x, y;
}
StartPlace;

typedef struct
{
	BYTE	x, y;
	short	icon, big;
}
SmallCell;

typedef struct				// how often is this picture there, one cell after the other?
{
	WORD	nb;
	short	icon;
}
CellRun;

typedef struct				// JOINTMSG_BEGIN. The cells come behind it as CellRun, then the objects
{
	BYTE		type;
	BYTE		kind;
	BYTE		session;
	BYTE		game;
	short		mission;
	BYTE		here[MAXCOOP];
	int			lastId[MAXCOOP];	// the last edit of each player that is in it
	DescFile	desc;
	StartPlace	start[NBTEAM];
	WORD		nbRun;
	short		nbObject;
}
MsgBegin;

typedef struct				// JOINTMSG_EDIT. The cells come behind it, then the start places, what is taken away and what is new
{
	BYTE	type;
	BYTE	kind;
	BYTE	session;
	BYTE	player;
	int		id;				// counted by this player
	DWORD	sum;			// from the host: of the whole level after it
	WORD	nbCell;
	BYTE	starts;			// one bit for each
	BYTE	nbRemoved, nbAdded;	// JOINTMSG_EDITLARGE: both are 0, and MsgLarge comes behind it
}
MsgEdit;

typedef struct
{
	WORD	nbRemoved, nbAdded;
}
MsgLarge;

typedef struct				// JOINTMSG_MOUSE from the host
{
	BYTE	type;
	BYTE	kind;
	BYTE	mask;			// which ones come behind it
}
MsgMouse;

typedef struct
{
	short	x, y;
}
MousePlace;

#pragma pack(pop)

/////////////////////////////////////////////////////////////////////////////

typedef struct
{
	BYTE	x, y;
	short	oldIcon, oldBig;
	short	icon, big;
}
CellChange;

typedef struct Edit
{
	Edit*		pNext;		// for the ones that wait for the host
	SmallObject*	pRemoved;	// these three are in the tables for g_edit..., or behind this one (KeepEdit)
	SmallObject*	pAdded;
	CellChange*	pCell;
	int			id;
	int			nbRemoved, nbAdded, nbCell;
	int			starts;
	StartPlace	oldStart[NBTEAM];
	StartPlace	start[NBTEAM];
}
Edit;

typedef struct
{
	Edit*	pEdit[MAXUNDO];
	int		nb;
}
EditList;

static BOOL			g_bOn = FALSE;
static BYTE			g_session = 0;		// another number each time that the host begins: late edits must not come into another level
static int			g_game;
static int			g_mission;
static DescFile		g_desc;
static BuildState	g_sure;				// the level of the host
static BuildState	g_level;			// with the own edits that he has not sent back yet
static Edit*		g_pFirst = NULL;	// these ones
static Edit*		g_pLast = NULL;
static int			g_id = 0;
static EditList		g_undo = { 0 };
static EditList		g_redo = { 0 };
static BOOL			g_bChanged = FALSE;
static BOOL			g_bSave = FALSE;
static DWORD		g_timeSave;
static BOOL			g_bAgain = FALSE;		// this player needs the level again
static BOOL			g_bAsked = FALSE;		// he has asked for it, and hasn't got it yet
static DWORD		g_timeAgain = 0;
static DWORD		g_timeWait;				// since when g_pFirst is the first one
static BYTE			g_here[MAXCOOP];
static BOOL			g_bBegin[MAXCOOP];		// host: this player needs the level again
static DWORD		g_timeBegin[MAXCOOP];
static int			g_lastId[MAXCOOP];	// host: of the edits that have come from this player

static struct
{
	POINT	pos;			// the last one that is known
	double	x, y;			// what is shown
	DWORD	time;			// of the last message, 0: none
	DWORD	timeShown;
}
g_mouse[MAXCOOP];
static DWORD		g_timeMouse = 0;	// when it was sent
static POINT		g_sentMouse;

static BYTE			g_buffer[LINK_MAXSURE];

// These ones have room for everything.
static SmallObject	g_removed[3][MAXMOVEOBJECT];
static SmallObject	g_added[3][MAXMOVEOBJECT];
static CellChange	g_cell[3][MAXCELX*MAXCELY];
static Edit			g_edit  = { NULL, g_removed[0], g_added[0], g_cell[0] };
static Edit			g_other = { NULL, g_removed[1], g_added[1], g_cell[1] };
static Edit			g_check = { NULL, g_removed[2], g_added[2], g_cell[2] };

static BOOL			g_bOut[MAXCOOP];		// see JointIsOut

static void SendHere(int player);

/////////////////////////////////////////////////////////////////////////////
// Edits

static BOOL IsSameSmall(const SmallObject* pA, const SmallObject* pB)
{
	if ( BuildHasIcon(pA->type) && pA->icon != pB->icon )  return FALSE;
	if ( BuildHasColor(pA->type) && pA->channel != pB->channel )  return FALSE;
	return pA->type == pB->type && pA->x == pB->x && pA->y == pB->y && pA->endX == pB->endX && pA->endY == pB->endY &&
		pA->advance == pB->advance && pA->recede == pB->recede && pA->stopStart == pB->stopStart && pA->stopEnd == pB->stopEnd;
}

static SmallObject PackObject(const MoveObject* pObject)
{
	SmallObject	item;

	item.type      = (BYTE)pObject->type;
	item.channel   = (BYTE)pObject->channel;
	item.icon      = (short)pObject->icon;
	item.x         = (short)pObject->posStart.x;
	item.y         = (short)pObject->posStart.y;
	item.endX      = (short)pObject->posEnd.x;
	item.endY      = (short)pObject->posEnd.y;
	item.advance   = pObject->stepAdvance;
	item.recede    = pObject->stepRecede;
	item.stopStart = pObject->timeStopStart;
	item.stopEnd   = pObject->timeStopEnd;
	return item;
}

// Returns FALSE if there can't be such an object.

static BOOL UnpackObject(const SmallObject* pSmall, MoveObject* pObject)
{
	ZeroMemory(pObject, sizeof(*pObject));
	pObject->type          = pSmall->type;
	pObject->channel       = pSmall->channel;
	pObject->icon          = pSmall->icon;
	pObject->posStart      = POINT(pSmall->x, pSmall->y);
	pObject->posEnd        = POINT(pSmall->endX, pSmall->endY);
	pObject->stepAdvance   = pSmall->advance;
	pObject->stepRecede    = pSmall->recede;
	pObject->timeStopStart = pSmall->stopStart;
	pObject->timeStopEnd   = pSmall->stopEnd;
	return BuildCheckObject(pObject);
}

static StartPlace GetStart(const BuildState* pState, int team)
{
	StartPlace	start;

	start.bTeams = (pState->startTeams & 1<<team) != 0;
	start.bCoop  = (pState->startCoop & 1<<team) != 0;
	start.dir    = (pState->blupiStartDir[team] == DIR_LEFT) ? DIR_LEFT : DIR_RIGHT;
	start.x      = (short)pState->blupiStartPos[team].x;
	start.y      = (short)pState->blupiStartPos[team].y;
	if ( team >= MAXTEAM && !start.bTeams && !start.bCoop )  ZeroMemory(&start, sizeof(start));	// there is none
	return start;
}

static void SetStart(BuildState* pState, int team, const StartPlace* pStart)
{
	int		bit = 1<<team;

	pState->startTeams = (pState->startTeams & ~bit) | ((pStart->bTeams && team >= MAXTEAM) ? bit : 0);
	pState->startCoop  = (pState->startCoop & ~bit) | ((pStart->bCoop && team > 0) ? bit : 0);
	pState->blupiStartPos[team].x = min(max(pStart->x, 0), MAXCELX*DIMOBJX-1);
	pState->blupiStartPos[team].y = min(max(pStart->y, 0), MAXCELY*DIMOBJY-1);
	pState->blupiStartDir[team]   = (pStart->dir == DIR_LEFT) ? DIR_LEFT : DIR_RIGHT;
}

static BOOL IsBattle()
{
	return g_desc.reserve2[1] == FILE_BATTLE;
}

// Who has no start place of his own begins where the first one is, like in CDecor::SameStarts.

static void SameStarts(BuildState* pState)
{
	int		i;

	if ( IsBattle() )  return;
	pState->startTeams = 0;
	for ( i=1 ; i<NBTEAM ; i++ )
	{
		if ( pState->startCoop & 1<<i )  continue;
		pState->blupiStartPos[i] = pState->blupiStartPos[0];
		pState->blupiStartDir[i] = pState->blupiStartDir[0];
	}
}

static BOOL IsSameStart(const StartPlace* pA, const StartPlace* pB)
{
	return memcmp(pA, pB, sizeof(StartPlace)) == 0;
}

static BOOL IsEmpty(const Edit* pEdit)
{
	return pEdit->nbCell == 0 && pEdit->nbRemoved == 0 && pEdit->nbAdded == 0 && pEdit->starts == 0;
}

static void Clear(Edit* pEdit)
{
	pEdit->pNext = NULL;
	pEdit->id = pEdit->nbRemoved = pEdit->nbAdded = pEdit->starts = pEdit->nbCell = 0;
}

// pDest must have the room for it.

static void CopyEdit(Edit* pDest, const Edit* pEdit)
{
	pDest->pNext     = NULL;
	pDest->id        = pEdit->id;
	pDest->nbRemoved = pEdit->nbRemoved;
	pDest->nbAdded   = pEdit->nbAdded;
	pDest->nbCell    = pEdit->nbCell;
	pDest->starts    = pEdit->starts;
	memcpy(pDest->oldStart, pEdit->oldStart, sizeof(pDest->oldStart));
	memcpy(pDest->start, pEdit->start, sizeof(pDest->start));
	memcpy(pDest->pRemoved, pEdit->pRemoved, pEdit->nbRemoved*sizeof(SmallObject));
	memcpy(pDest->pAdded, pEdit->pAdded, pEdit->nbAdded*sizeof(SmallObject));
	memcpy(pDest->pCell, pEdit->pCell, pEdit->nbCell*sizeof(CellChange));
}

static Edit* KeepEdit(const Edit* pEdit)
{
	Edit*	pNew = (Edit*)malloc(sizeof(Edit)+pEdit->nbCell*sizeof(CellChange)+(pEdit->nbRemoved+pEdit->nbAdded)*sizeof(SmallObject));

	if ( pNew == NULL )  return NULL;
	pNew->pCell    = (CellChange*)(pNew+1);
	pNew->pRemoved = (SmallObject*)(pNew->pCell+pEdit->nbCell);
	pNew->pAdded   = pNew->pRemoved+pEdit->nbRemoved;
	CopyEdit(pNew, pEdit);
	return pNew;
}

static void AddCell(Edit* pEdit, int x, int y, int oldIcon, int oldBig, int icon, int big)
{
	CellChange*	pCell = &pEdit->pCell[pEdit->nbCell++];

	pCell->x = x;
	pCell->y = y;
	pCell->oldIcon = oldIcon;
	pCell->oldBig  = oldBig;
	pCell->icon    = icon;
	pCell->big     = big;
}

// What has changed from one to the other?

static void Compare(const BuildState* pBefore, const BuildState* pNow, Edit* pEdit)
{
	int			x, y, i, j;

	Clear(pEdit);
	for ( x=0 ; x<MAXCELX ; x++ )
	{
		for ( y=0 ; y<MAXCELY ; y++ )
		{
			if ( BuildIsSameCell(&pBefore->decor[x][y], &pNow->decor[x][y]) && pBefore->bigDecor[x][y].icon == pNow->bigDecor[x][y].icon )  continue;
			AddCell(pEdit, x, y, pBefore->decor[x][y].icon, pBefore->bigDecor[x][y].icon, pNow->decor[x][y].icon, pNow->bigDecor[x][y].icon);
		}
	}
	for ( i=0 ; i<max(pBefore->nbPlace, pNow->nbPlace) ; i++ )
	{
		if ( BuildIsSameObject(&pBefore->moveObject[i], &pNow->moveObject[i]) )  continue;
		if ( pBefore->moveObject[i].type != 0 )  pEdit->pRemoved[pEdit->nbRemoved++] = PackObject(&pBefore->moveObject[i]);
		if ( pNow->moveObject[i].type != 0 )     pEdit->pAdded[pEdit->nbAdded++] = PackObject(&pNow->moveObject[i]);
	}
	for ( i=0 ; i<pEdit->nbRemoved ; i++ )		// some only have another place in the table
	{
		for ( j=0 ; j<pEdit->nbAdded && !IsSameSmall(&pEdit->pRemoved[i], &pEdit->pAdded[j]) ; j++ );
		if ( j == pEdit->nbAdded )  continue;
		pEdit->pAdded[j]     = pEdit->pAdded[--pEdit->nbAdded];
		pEdit->pRemoved[i--] = pEdit->pRemoved[--pEdit->nbRemoved];
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		pEdit->oldStart[i] = GetStart(pBefore, i);
		pEdit->start[i]    = GetStart(pNow, i);
		if ( i > 0 && !IsBattle() && !pEdit->oldStart[i].bCoop && !pEdit->start[i].bCoop )  continue;	// see SameStarts
		if ( !IsSameStart(&pEdit->oldStart[i], &pEdit->start[i]) )  pEdit->starts |= 1<<i;
	}
}

// Without the first game, a player sees another picture for some lifts, see CDecor::UndoTake. With bAny, the pictures don't
// matter: somebody else can have chosen another one in the meantime.

static int FindObject(const MoveObject* pObject, int nb, const SmallObject* pSmall, BOOL bAny)
{
	SmallObject	item;
	int			i, found = -1;

	for ( i=0 ; i<nb ; i++, pObject++ )
	{
		if ( pObject->type != pSmall->type )  continue;
		item = PackObject(pObject);
		if ( IsSameSmall(&item, pSmall) )  return i;
		if ( !bAny && (pSmall->icon != Object::KidsSquare_1 || item.icon < Object::Dream_1 || item.icon > Object::Dream_20) )  continue;
		item.icon = pSmall->icon;
		if ( found == -1 && IsSameSmall(&item, pSmall) )  found = i;
	}
	return found;
}

static int FindFree(BuildState* pState)
{
	int		i;

	for ( i=0 ; i<pState->nbPlace ; i++ )
	{
		if ( pState->moveObject[i].type == 0 )  return i;
	}
	if ( i >= (JointIsLarge() ? MAXMOVEOBJECT : OLDOBJECT) )  return -1;
	pState->nbPlace ++;
	return i;
}

static int CountObjects(const BuildState* pState)
{
	int		i, nb = 0;

	for ( i=0 ; i<pState->nbPlace ; i++ )  nb += (pState->moveObject[i].type != 0);
	return nb;
}

// Changes a level. The same edits in the same order must give the same level on each computer: so the places of the objects in
// the table, which can be different, don't matter.

static void Apply(const Edit* pEdit, BuildState* pState)
{
	const CellChange*	pCell = pEdit->pCell;
	int					i, rank;

	for ( i=0 ; i<pEdit->nbCell ; i++, pCell++ )
	{
		pState->decor[pCell->x][pCell->y].icon    = pCell->icon;
		pState->bigDecor[pCell->x][pCell->y].icon = pCell->big;
	}
	for ( i=0 ; i<pEdit->nbRemoved ; i++ )
	{
		rank = FindObject(pState->moveObject, pState->nbPlace, &pEdit->pRemoved[i], TRUE);
		if ( rank != -1 )  ZeroMemory(&pState->moveObject[rank], sizeof(MoveObject));
	}
	for ( i=0 ; i<pEdit->nbAdded ; i++ )
	{
		if ( FindObject(pState->moveObject, pState->nbPlace, &pEdit->pAdded[i], TRUE) != -1 )  continue;	// two players have had the same idea
		rank = FindFree(pState);
		if ( rank == -1 )  break;
		if ( !UnpackObject(&pEdit->pAdded[i], &pState->moveObject[rank]) )  ZeroMemory(&pState->moveObject[rank], sizeof(MoveObject));
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( pEdit->starts & 1<<i )  SetStart(pState, i, &pEdit->start[i]);
	}
	SameStarts(pState);
}

// Makes the edit that takes this one back. What somebody else has changed since then stays as it is.

static void Invert(const Edit* pEdit, const BuildState* pState, Edit* pDest)
{
	static MoveObject	left[MAXMOVEOBJECT];
	const CellChange*	pCell = pEdit->pCell;
	Cellule				cell;
	StartPlace			start;
	int					i, icon, big, rank;

	Clear(pDest);
	for ( i=0 ; i<pEdit->nbCell ; i++, pCell++ )
	{
		icon = pState->decor[pCell->x][pCell->y].icon;
		big  = pState->bigDecor[pCell->x][pCell->y].icon;
		cell.icon = pCell->icon;
		if ( !BuildIsSameCell(&pState->decor[pCell->x][pCell->y], &cell) || big != pCell->big )  continue;
		AddCell(pDest, pCell->x, pCell->y, icon, big, pCell->oldIcon, pCell->oldBig);
	}
	memcpy(left, pState->moveObject, pState->nbPlace*sizeof(MoveObject));
	for ( i=0 ; i<pEdit->nbAdded ; i++ )
	{
		rank = FindObject(left, pState->nbPlace, &pEdit->pAdded[i], FALSE);
		if ( rank == -1 )  continue;
		pDest->pRemoved[pDest->nbRemoved++] = pEdit->pAdded[i];
		ZeroMemory(&left[rank], sizeof(MoveObject));	// what comes back can be at the same place, with another picture
	}
	for ( i=0 ; i<pEdit->nbRemoved ; i++ )
	{
		if ( FindObject(left, pState->nbPlace, &pEdit->pRemoved[i], TRUE) == -1 )  pDest->pAdded[pDest->nbAdded++] = pEdit->pRemoved[i];
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(pEdit->starts & 1<<i) )  continue;
		start = GetStart(pState, i);
		if ( !IsSameStart(&start, &pEdit->start[i]) )  continue;
		pDest->starts |= 1<<i;
		pDest->oldStart[i] = start;
		pDest->start[i]    = pEdit->oldStart[i];
	}
}

// Puts both together: first pA, then pB. pA must have all its room, see KeepEdit.

static void Join(Edit* pA, const Edit* pB)
{
	static short	place[MAXCELX][MAXCELY];	// where is this cell in pA? 0: not there, otherwise its number + 1
	CellChange		cell;
	Cellule			before, after;
	int				i, j, nb;

	ZeroMemory(place, sizeof(place));
	for ( i=0 ; i<pA->nbCell ; i++ )  place[pA->pCell[i].x][pA->pCell[i].y] = i+1;
	for ( i=0 ; i<pB->nbCell ; i++ )
	{
		cell = pB->pCell[i];
		j = place[cell.x][cell.y]-1;
		if ( j == -1 )
		{
			pA->pCell[pA->nbCell++] = cell;
			continue;
		}
		before.icon = pA->pCell[j].icon;
		after.icon  = cell.oldIcon;
		if ( !BuildIsSameCell(&before, &after) || pA->pCell[j].big != cell.oldBig )	// somebody else has changed it since then
		{
			pA->pCell[j].oldIcon = cell.oldIcon;
			pA->pCell[j].oldBig  = cell.oldBig;
		}
		pA->pCell[j].icon = cell.icon;
		pA->pCell[j].big  = cell.big;
	}
	for ( i=nb=0 ; i<pA->nbCell ; i++ )		// some are like before now
	{
		before.icon = pA->pCell[i].oldIcon;
		after.icon  = pA->pCell[i].icon;
		if ( !BuildIsSameCell(&before, &after) || pA->pCell[i].oldBig != pA->pCell[i].big )  pA->pCell[nb++] = pA->pCell[i];
	}
	pA->nbCell = nb;

	for ( i=0 ; i<pB->nbRemoved ; i++ )
	{
		for ( j=0 ; j<pA->nbAdded && !IsSameSmall(&pA->pAdded[j], &pB->pRemoved[i]) ; j++ );
		if ( j < pA->nbAdded )                      pA->pAdded[j] = pA->pAdded[--pA->nbAdded];
		else if ( pA->nbRemoved < MAXMOVEOBJECT )  pA->pRemoved[pA->nbRemoved++] = pB->pRemoved[i];
	}
	for ( i=0 ; i<pB->nbAdded ; i++ )
	{
		for ( j=0 ; j<pA->nbRemoved && !IsSameSmall(&pA->pRemoved[j], &pB->pAdded[i]) ; j++ );
		if ( j < pA->nbRemoved )                  pA->pRemoved[j] = pA->pRemoved[--pA->nbRemoved];
		else if ( pA->nbAdded < MAXMOVEOBJECT )  pA->pAdded[pA->nbAdded++] = pB->pAdded[i];
	}

	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(pB->starts & 1<<i) )  continue;
		if ( !(pA->starts & 1<<i) )  pA->oldStart[i] = pB->oldStart[i];
		pA->start[i] = pB->start[i];
		pA->starts |= 1<<i;
		if ( IsSameStart(&pA->start[i], &pA->oldStart[i]) )  pA->starts &= ~(1<<i);
	}
}

static DWORD Hash(DWORD sum, const void* pData, int size)
{
	const BYTE*	p = (const BYTE*)pData;

	while ( size-- > 0 )  sum = (sum ^ *p++)*16777619;
	return sum;
}

static DWORD GetSum(const BuildState* pState)
{
	DWORD		sum = 2166136261u, objects = 0;
	SmallObject	item;
	StartPlace	start;
	int			i;

	sum = Hash(sum, pState->decor, sizeof(pState->decor));
	sum = Hash(sum, pState->bigDecor, sizeof(pState->bigDecor));
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		start = GetStart(pState, i);
		sum = Hash(sum, &start, sizeof(start));
	}
	for ( i=0 ; i<pState->nbPlace ; i++ )		// in any order
	{
		if ( pState->moveObject[i].type == 0 )  continue;
		item = PackObject(&pState->moveObject[i]);
		if ( !BuildHasIcon(item.type) )   item.icon = 0;	// it moves
		if ( !BuildHasColor(item.type) )  item.channel = 0;
		objects += Hash(2166136261u, &item, sizeof(item));
	}
	return sum+objects;
}

/////////////////////////////////////////////////////////////////////////////
// Edits as messages

// An older version doesn't know such a message.

static BOOL IsLarge(const Edit* pEdit)
{
	return pEdit->nbRemoved > 255 || pEdit->nbAdded > 255;
}

// Returns the size.

static int PackEdit(const Edit* pEdit, int player, DWORD sum)
{
	MsgEdit		msg;
	MsgLarge	large;
	SmallCell	cell;
	BYTE*		p = g_buffer+sizeof(msg);
	int			i;

	ZeroMemory(&msg, sizeof(msg));
	msg.type   = COOPMSG_JOINT;
	msg.kind   = JOINTMSG_EDIT;
	msg.session = g_session;
	msg.player = player;
	msg.id     = pEdit->id;
	msg.sum    = sum;
	msg.nbCell = pEdit->nbCell;
	msg.starts = pEdit->starts;
	if ( IsLarge(pEdit) )
	{
		msg.kind = JOINTMSG_EDITLARGE;
		large.nbRemoved = pEdit->nbRemoved;
		large.nbAdded   = pEdit->nbAdded;
		memcpy(p, &large, sizeof(large));
		p += sizeof(large);
	}
	else
	{
		msg.nbRemoved = pEdit->nbRemoved;
		msg.nbAdded   = pEdit->nbAdded;
	}
	memcpy(g_buffer, &msg, sizeof(msg));
	for ( i=0 ; i<pEdit->nbCell ; i++ )
	{
		cell.x    = pEdit->pCell[i].x;
		cell.y    = pEdit->pCell[i].y;
		cell.icon = pEdit->pCell[i].icon;
		cell.big  = pEdit->pCell[i].big;
		memcpy(p, &cell, sizeof(cell));
		p += sizeof(cell);
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(pEdit->starts & 1<<i) )  continue;
		memcpy(p, &pEdit->start[i], sizeof(StartPlace));
		p += sizeof(StartPlace);
	}
	memcpy(p, pEdit->pRemoved, pEdit->nbRemoved*sizeof(SmallObject));
	p += pEdit->nbRemoved*sizeof(SmallObject);
	memcpy(p, pEdit->pAdded, pEdit->nbAdded*sizeof(SmallObject));
	p += pEdit->nbAdded*sizeof(SmallObject);
	return p-g_buffer;
}

static BOOL CheckCell(int icon)
{
	return icon >= -1 && icon < MAXQUART;
}

// Returns FALSE if it is damaged.

static BOOL UnpackEdit(const BYTE* pData, int size, Edit* pEdit, MsgEdit* pMsg)
{
	SmallCell	cell;
	MoveObject	object;
	StartPlace	start;
	MsgLarge	large;
	int			i, nbStart = 0;

	Clear(pEdit);
	if ( size < (int)sizeof(*pMsg) )  return FALSE;
	memcpy(pMsg, pData, sizeof(*pMsg));
	pData += sizeof(*pMsg);
	size  -= sizeof(*pMsg);
	large.nbRemoved = pMsg->nbRemoved;
	large.nbAdded   = pMsg->nbAdded;
	if ( pMsg->kind == JOINTMSG_EDITLARGE )
	{
		if ( size < (int)sizeof(large) )  return FALSE;
		memcpy(&large, pData, sizeof(large));
		pData += sizeof(large);
		size  -= sizeof(large);
	}
	for ( i=0 ; i<NBTEAM ; i++ )  nbStart += (pMsg->starts & 1<<i) != 0;
	if ( pMsg->player >= MAXCOOP || pMsg->nbCell > MAXCELX*MAXCELY || large.nbRemoved > MAXMOVEOBJECT || large.nbAdded > MAXMOVEOBJECT )  return FALSE;
	if ( size != (int)(pMsg->nbCell*sizeof(SmallCell)+nbStart*sizeof(StartPlace)+(large.nbRemoved+large.nbAdded)*sizeof(SmallObject)) )  return FALSE;

	pEdit->id = pMsg->id;
	for ( i=0 ; i<pMsg->nbCell ; i++ )
	{
		memcpy(&cell, pData, sizeof(cell));
		pData += sizeof(cell);
		if ( cell.x >= MAXCELX || cell.y >= MAXCELY || !CheckCell(cell.icon) || !CheckCell(cell.big) )  return FALSE;
		AddCell(pEdit, cell.x, cell.y, -1, -1, cell.icon, cell.big);
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(pMsg->starts & 1<<i) )  continue;
		memcpy(&start, pData, sizeof(start));
		pData += sizeof(start);
		pEdit->start[i] = start;
		pEdit->starts |= 1<<i;
	}
	memcpy(pEdit->pRemoved, pData, large.nbRemoved*sizeof(SmallObject));
	pEdit->nbRemoved = large.nbRemoved;
	pData += large.nbRemoved*sizeof(SmallObject);
	for ( i=0 ; i<large.nbAdded ; i++ )
	{
		memcpy(&pEdit->pAdded[pEdit->nbAdded], pData, sizeof(SmallObject));
		pData += sizeof(SmallObject);
		if ( !UnpackObject(&pEdit->pAdded[pEdit->nbAdded], &object) )  continue;
		pEdit->pAdded[pEdit->nbAdded++] = PackObject(&object);
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

static void Empty(EditList* pList)
{
	while ( pList->nb > 0 )  free(pList->pEdit[--pList->nb]);
}

static void Push(EditList* pList, const Edit* pEdit)
{
	Edit*	pNew = KeepEdit(pEdit);

	if ( pNew == NULL )  return;
	if ( pList->nb == MAXUNDO )
	{
		free(pList->pEdit[0]);
		memmove(&pList->pEdit[0], &pList->pEdit[1], --pList->nb*sizeof(pList->pEdit[0]));
	}
	pList->pEdit[pList->nb++] = pNew;
}

// The host has got all edits up to this one.

static void FreeWaiting(int id)
{
	Edit*	pNext;

	while ( g_pFirst != NULL && g_pFirst->id <= id )
	{
		g_timeWait = GetTickCount();
		pNext = g_pFirst->pNext;
		free(g_pFirst);
		g_pFirst = pNext;
	}
	if ( g_pFirst == NULL )  g_pLast = NULL;
}

// Host: the level has become too large for these players. bLarge: they don't even know the message that would come now. They
// can take part again when they come into the lobby again.

static void PutOut(BOOL bLarge)
{
	MsgJoint	msg = { COOPMSG_JOINT, JOINTMSG_END, g_session };
	int			i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_bOut[i] || !CoopIsPlayer(i) || CoopKnowsLarge(i) )  continue;
		if ( !bLarge && CountObjects(&g_sure) <= OLDOBJECT )  return;
		CoopSendJoint(i, &msg, sizeof(msg), TRUE);
		g_bOut[i]   = TRUE;
		g_bBegin[i] = FALSE;
		if ( g_here[i] != JOINT_AWAY )
		{
			g_here[i] = JOINT_AWAY;
			SendHere(i);
		}
		ZeroMemory(&g_mouse[i], sizeof(g_mouse[i]));
		CoopTellJoint(COOPJOINT_OLD, i);
	}
}

static void MakeLevel()
{
	Edit*	pEdit;

	BuildCopyState(&g_level, &g_sure);
	for ( pEdit=g_pFirst ; pEdit!=NULL ; pEdit=pEdit->pNext )  Apply(pEdit, &g_level);
}

// The host has got an edit from a player, or has made it himself.

static void HostEdit(int player, const Edit* pEdit)
{
	int		size;

	Apply(pEdit, &g_sure);
	BuildCopyState(&g_level, &g_sure);
	g_bSave = TRUE;
	PutOut(IsLarge(pEdit));
	size = PackEdit(pEdit, player, GetSum(&g_sure));
	CoopSendJoint(-1, g_buffer, size, TRUE);
}

// This player has changed something.

static void Send(Edit* pEdit)
{
	MsgEdit	msg;
	Edit*	pNew;
	int		size;

	pEdit->id = ++g_id;
	size = PackEdit(pEdit, CoopGetSelf(), 0);
	if ( CoopIsHost() )
	{
		// Everybody must do the same with it, so it goes through the same checks.
		if ( UnpackEdit(g_buffer, size, &g_check, &msg) )  HostEdit(0, &g_check);
		return;
	}
	CoopSendJoint(0, g_buffer, size, TRUE);
	Apply(pEdit, &g_level);
	pNew = KeepEdit(pEdit);
	if ( pNew == NULL )  return;
	pNew->pNext = NULL;
	if ( g_pLast != NULL )  g_pLast->pNext = pNew;
	else
	{
		g_pFirst   = pNew;
		g_timeWait = GetTickCount();
	}
	g_pLast = pNew;
}

BOOL JointEdit(const BuildState* pBefore, const BuildState* pNow, BOOL bSame)
{
	Edit*	pStep;

	if ( !g_bOn )  return FALSE;
	Compare(pBefore, pNow, &g_edit);
	if ( IsEmpty(&g_edit) )  return bSame;
	Send(&g_edit);
	Empty(&g_redo);

	if ( !bSame || g_undo.nb == 0 )
	{
		Push(&g_undo, &g_edit);
		return TRUE;
	}
	pStep = g_undo.pEdit[g_undo.nb-1];
	CopyEdit(&g_other, pStep);
	Join(&g_other, &g_edit);
	free(pStep);
	g_undo.nb --;
	if ( IsEmpty(&g_other) )  return FALSE;
	Push(&g_undo, &g_other);
	return TRUE;
}

BOOL JointCanUndo(BOOL bRedo)
{
	return (bRedo ? g_redo.nb : g_undo.nb) > 0;
}

static void AddRect(RECT* pArea, int x, int y)
{
	RECT	cell = { x, y, x+1, y+1 };

	UnionRect(pArea, pArea, &cell);
}

// If the others have changed everything that belongs to a step, it goes on to the one before it.

BOOL JointUndo(BOOL bRedo, RECT* pArea)
{
	EditList*	pFrom = bRedo ? &g_redo : &g_undo;
	Edit*		pStep;
	int			i;

	SetRectEmpty(pArea);
	Clear(&g_edit);
	while ( g_bOn && pFrom->nb > 0 && IsEmpty(&g_edit) )
	{
		pStep = pFrom->pEdit[--pFrom->nb];
		Invert(pStep, &g_level, &g_edit);
		free(pStep);
	}
	if ( IsEmpty(&g_edit) )  return FALSE;
	Send(&g_edit);
	Push(bRedo ? &g_undo : &g_redo, &g_edit);

	for ( i=0 ; i<g_edit.nbCell ; i++ )     AddRect(pArea, g_edit.pCell[i].x, g_edit.pCell[i].y);
	for ( i=0 ; i<g_edit.nbRemoved ; i++ )  AddRect(pArea, g_edit.pRemoved[i].x/DIMOBJX, g_edit.pRemoved[i].y/DIMOBJY);
	for ( i=0 ; i<g_edit.nbAdded ; i++ )    AddRect(pArea, g_edit.pAdded[i].x/DIMOBJX, g_edit.pAdded[i].y/DIMOBJY);
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( g_edit.starts & 1<<i )  AddRect(pArea, g_edit.start[i].x/DIMOBJX, g_edit.start[i].y/DIMOBJY);
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

BOOL JointIsOn()
{
	return g_bOn;
}

BOOL JointIsHere()
{
	return g_bOn && g_here[CoopGetSelf()] != JOINT_AWAY;
}

BOOL JointIsLarge()
{
	return CoopKnowsLarge(0);
}

BOOL JointIsOut(int player)
{
	return g_bOut[player];
}

int JointGetPlayer(int player)
{
	return (g_bOn && player >= 0 && player < MAXCOOP && CoopIsPlayer(player)) ? g_here[player] : JOINT_AWAY;
}

int JointGetGame()
{
	return g_game;
}

int JointGetMission()
{
	return g_mission;
}

const BuildState* JointGetLevel()
{
	return &g_level;
}

BOOL JointHasChanged()
{
	BOOL	bChanged = g_bChanged;

	g_bChanged = FALSE;
	return bChanged;
}

BOOL JointMustSave(BOOL bNow)
{
	if ( !g_bOn || !CoopIsHost() || !g_bSave )  return FALSE;
	if ( !bNow && GetTickCount()-g_timeSave < SAVETIME )  return FALSE;
	g_bSave = FALSE;
	g_timeSave = GetTickCount();
	return TRUE;
}

void JointSaveFailed()
{
	g_bSave = TRUE;
}

BYTE* JointGetFile(int* pSize)
{
	static MoveObject	object[MAXMOVEOBJECT];
	MoreObjects	more = { MORE_MAGIC };
	int			cells = MAXCELX*MAXCELY*sizeof(Cellule);
	BYTE*		pFile;
	BYTE*		p;

	memcpy(object, g_level.moveObject, sizeof(object));
	more.nb = ObjectsPack(object);
	*pSize = sizeof(DescFile)+2*cells+OLDOBJECT*sizeof(MoveObject);
	if ( more.nb >= 0 )  *pSize += sizeof(more)+more.nb*sizeof(MoveObject);
	pFile = (BYTE*)malloc(*pSize);
	if ( pFile == NULL )  return NULL;
	memcpy(pFile, &g_desc, sizeof(DescFile));
	BuildWriteTeams((DescFile*)pFile, object, &g_level);
	p = pFile+sizeof(DescFile);
	memcpy(p, g_level.decor, cells);
	memcpy(p+cells, g_level.bigDecor, cells);
	p += 2*cells;
	memcpy(p, object, OLDOBJECT*sizeof(MoveObject));
	p += OLDOBJECT*sizeof(MoveObject);
	if ( more.nb >= 0 )
	{
		memcpy(p, &more, sizeof(more));
		memcpy(p+sizeof(more), &object[OLDOBJECT], more.nb*sizeof(MoveObject));
	}
	return pFile;
}

/////////////////////////////////////////////////////////////////////////////

// Most cells of a level are empty: so it is much smaller, and nobody has to wait for it with a slow connection.

static BYTE* PackCells(const Cellule* pCell, BYTE* p, WORD* pNbRun)
{
	CellRun		run = { 0 };
	int			i;

	for ( i=0 ; i<MAXCELX*MAXCELY ; i++ )
	{
		if ( run.nb > 0 && run.icon != pCell[i].icon )
		{
			memcpy(p, &run, sizeof(run));
			p += sizeof(run);
			(*pNbRun) ++;
			run.nb = 0;
		}
		run.icon = pCell[i].icon;
		run.nb ++;
	}
	memcpy(p, &run, sizeof(run));
	(*pNbRun) ++;
	return p+sizeof(run);
}

// Writes the level of the host to g_buffer, and returns the size.

static int PackBegin()
{
	static MsgBegin	msg;
	SmallObject		item;
	BYTE*			p = g_buffer+sizeof(msg);
	int				i;

	ZeroMemory(&msg, sizeof(msg));
	msg.type    = COOPMSG_JOINT;
	msg.kind    = JOINTMSG_BEGIN;
	msg.session = g_session;
	msg.game    = g_game;
	msg.mission = g_mission;
	msg.desc    = g_desc;
	memcpy(msg.here, g_here, sizeof(msg.here));
	memcpy(msg.lastId, g_lastId, sizeof(msg.lastId));
	for ( i=0 ; i<NBTEAM ; i++ )  msg.start[i] = GetStart(&g_sure, i);
	p = PackCells(&g_sure.decor[0][0], p, &msg.nbRun);
	p = PackCells(&g_sure.bigDecor[0][0], p, &msg.nbRun);
	for ( i=0 ; i<g_sure.nbPlace ; i++ )
	{
		if ( g_sure.moveObject[i].type == 0 )  continue;
		item = PackObject(&g_sure.moveObject[i]);
		memcpy(p, &item, sizeof(item));
		p += sizeof(item);
		msg.nbObject ++;
	}
	memcpy(g_buffer, &msg, sizeof(msg));
	return p-g_buffer;
}

static void SendBegin(int player)
{
	int		i, size = PackBegin();

	CoopSendJoint(player, g_buffer, size, TRUE);
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( (player != -1 && player != i) || g_bOut[i] )  continue;
		g_bBegin[i]    = FALSE;
		g_timeBegin[i] = GetTickCount();
	}
}

// Takes such a level. Returns FALSE if it is damaged.

static BOOL TakeBegin(const BYTE* pData, int size)
{
	static MsgBegin		msg;
	static BuildState	state;
	const int	cells = MAXCELX*MAXCELY;
	SmallObject	item;
	CellRun		run;
	Cellule*	pCell;
	int			i, nb = 0;

	if ( size < (int)sizeof(msg) )  return FALSE;
	memcpy(&msg, pData, sizeof(msg));
	if ( msg.nbObject < 0 || msg.nbObject > MAXMOVEOBJECT || size != (int)(sizeof(msg)+msg.nbRun*sizeof(run)+msg.nbObject*sizeof(item)) )  return FALSE;
	if ( msg.mission <= COOP_CUSTOM || msg.mission > COOP_CUSTOM+NBCUSTOM )  return FALSE;
	if ( msg.game == GAME_FIRST && !CoopHasGame() )  return FALSE;

	ZeroMemory(&state, sizeof(state));
	pData += sizeof(msg);
	for ( i=0 ; i<msg.nbRun ; i++ )
	{
		memcpy(&run, pData, sizeof(run));
		pData += sizeof(run);
		if ( nb+run.nb > 2*cells )  return FALSE;
		if ( !CheckCell(run.icon) )  run.icon = -1;
		for ( ; run.nb>0 ; run.nb--, nb++ )
		{
			pCell = (nb < cells) ? &state.decor[0][0]+nb : &state.bigDecor[0][0]+nb-cells;
			pCell->icon = run.icon;
		}
	}
	if ( nb != 2*cells )  return FALSE;
	nb = 0;
	for ( i=0 ; i<msg.nbObject ; i++ )
	{
		memcpy(&item, pData, sizeof(item));
		pData += sizeof(item);
		if ( UnpackObject(&item, &state.moveObject[nb]) )  nb ++;
		else  ZeroMemory(&state.moveObject[nb], sizeof(MoveObject));
	}
	state.nbPlace = nb;
	for ( i=0 ; i<NBTEAM ; i++ )  SetStart(&state, i, &msg.start[i]);
	if ( !CoopCheckDesc(&msg.desc) )  return FALSE;

	g_game    = (msg.game == GAME_FIRST) ? GAME_FIRST : GAME_SECOND;
	g_mission = msg.mission;
	g_session = msg.session;
	g_desc    = msg.desc;
	BuildCopyState(&g_sure, &state);
	SameStarts(&g_sure);
	g_bAgain  = g_bAsked = FALSE;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( i != CoopGetSelf() )  g_here[i] = min(msg.here[i], JOINT_TESTS);
	}
	FreeWaiting(msg.lastId[CoopGetSelf()]);
	return TRUE;
}

static void Reset()
{
	FreeWaiting(MAXID);
	Empty(&g_undo);
	Empty(&g_redo);
	ZeroMemory(g_here, sizeof(g_here));
	ZeroMemory(g_lastId, sizeof(g_lastId));
	ZeroMemory(g_bBegin, sizeof(g_bBegin));
	ZeroMemory(g_bOut, sizeof(g_bOut));
	ZeroMemory(g_mouse, sizeof(g_mouse));
	g_bOn = g_bChanged = g_bSave = g_bAgain = g_bAsked = FALSE;
	g_timeAgain = g_timeMouse = 0;
}

void JointClose()
{
	Reset();
}

BOOL JointHost(const DescFile* pDesc, const BuildState* pState, int game, int mission)
{
	if ( !CoopIsHost() || CoopGetState() != COOP_LOBBY )  return FALSE;
	Reset();
	g_session = g_session%255+1;
	g_game    = game;
	g_mission = mission;
	g_desc    = *pDesc;
	BuildCopyState(&g_sure, pState);
	if ( !TakeBegin(g_buffer, PackBegin()) )  return FALSE;	// he takes it with the same checks as the others
	g_bOn = TRUE;
	g_timeSave = GetTickCount();
	MakeLevel();
	PutOut(FALSE);
	SendBegin(-1);
	return TRUE;
}

void JointEnd()
{
	MsgJoint	msg = { COOPMSG_JOINT, JOINTMSG_END, g_session };

	if ( !g_bOn || !CoopIsHost() )  return;
	CoopSendJoint(-1, &msg, sizeof(msg), TRUE);
	Reset();
}

static void SendHere(int player)
{
	MsgJoint	msg = { COOPMSG_JOINT, JOINTMSG_HERE, g_session, (BYTE)player, g_here[player] };

	CoopSendJoint(CoopIsHost() ? -1 : 0, &msg, sizeof(msg), TRUE);
}

void JointSetHere(int here)
{
	if ( !g_bOn || g_here[CoopGetSelf()] == here )  return;
	g_here[CoopGetSelf()] = here;
	SendHere(CoopGetSelf());
}

// The others learn about these two from the lobby.

void JointJoin(int player)
{
	if ( !g_bOn || !CoopIsHost() )  return;
	PutOut(FALSE);
	SendBegin(player);
}

void JointLeft(int player)
{
	if ( !g_bOn || player < 0 || player >= MAXCOOP || player == CoopGetSelf() )  return;
	g_here[player]   = JOINT_AWAY;
	g_lastId[player] = 0;
	g_bBegin[player] = FALSE;
	g_bOut[player]   = FALSE;
	ZeroMemory(&g_mouse[player], sizeof(g_mouse[player]));
}

static void SetMouse(int player, POINT pos)
{
	pos.x = min(max(pos.x, 0), MAXCELX*DIMOBJX);
	pos.y = min(max(pos.y, 0), MAXCELY*DIMOBJY);
	if ( g_mouse[player].time == 0 )
	{
		g_mouse[player].x = pos.x;
		g_mouse[player].y = pos.y;
	}
	g_mouse[player].pos  = pos;
	g_mouse[player].time = max(GetTickCount(), (DWORD)1);
}

// The level of this player is not like that of the host any more.

static void SendAgain()
{
	MsgAgain	msg = { COOPMSG_JOINT, JOINTMSG_AGAIN, g_session, g_id };

	if ( !g_bAgain || (g_timeAgain != 0 && GetTickCount()-g_timeAgain < (DWORD)(g_bAsked ? WAITTIME : AGAINTIME)) )  return;
	g_bAgain = FALSE;
	g_bAsked = TRUE;
	g_timeAgain = max(GetTickCount(), (DWORD)1);
	CoopSendJoint(0, &msg, sizeof(msg), TRUE);
}

static void ReceiveEdit(int player, const BYTE* pData, int size)
{
	MsgEdit		msg;
	BOOL		bOK;

	if ( !g_bOn )  return;
	bOK = UnpackEdit(pData, size, &g_other, &msg);
	if ( CoopIsHost() )
	{
		if ( size >= (int)sizeof(msg) )  g_lastId[player] = msg.id;
		if ( bOK )  HostEdit(player, &g_other);
		else        g_bBegin[player] = TRUE;
		g_bChanged = TRUE;
		return;
	}

	if ( bOK )
	{
		Apply(&g_other, &g_sure);
		if ( msg.player == CoopGetSelf() )
		{
			if ( g_pFirst != NULL && g_pFirst->id == msg.id )  FreeWaiting(msg.id);
			else  bOK = FALSE;
		}
		if ( msg.sum != GetSum(&g_sure) )  bOK = FALSE;
	}
	MakeLevel();
	g_bChanged = TRUE;
	if ( !bOK )  g_bAgain = TRUE;
}

static void ReceiveMouse(int player, const BYTE* pData, int size)
{
	MsgJoint	head;
	MsgMouse	msg;
	MousePlace	place;
	int			i;

	if ( !g_bOn )  return;
	if ( CoopIsHost() )
	{
		if ( size != sizeof(head)+sizeof(place) )  return;
		memcpy(&place, pData+sizeof(head), sizeof(place));
		SetMouse(player, POINT(place.x, place.y));
		return;
	}
	if ( size < (int)sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	pData += sizeof(msg);
	size  -= sizeof(msg);
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( !(msg.mask & 1<<i) )  continue;
		if ( size < (int)sizeof(place) )  return;
		memcpy(&place, pData, sizeof(place));
		pData += sizeof(place);
		size  -= sizeof(place);
		if ( i != CoopGetSelf() )  SetMouse(i, POINT(place.x, place.y));
	}
}

// For the host, player is the one who has sent it. For the others, everything comes from the host.

void JointReceive(int player, const BYTE* pData, int size)
{
	MsgJoint	msg;
	MsgAgain	again;
	BOOL		bOn = g_bOn, bHere;

	if ( size < 2 || CoopGetState() != COOP_LOBBY )  return;
	ZeroMemory(&msg, sizeof(msg));
	memcpy(&msg, pData, min(size, (int)sizeof(msg)));
	if ( CoopIsHost() && (msg.session != g_session || g_bOut[player]) )  return;
	switch ( msg.kind )
	{
		case JOINTMSG_BEGIN:
			if ( CoopIsHost() || !TakeBegin(pData, size) )  break;
			g_bOn = TRUE;
			MakeLevel();
			g_bChanged = TRUE;
			if ( !bOn )  CoopTellJoint(COOPJOINT_BEGIN);
			break;

		case JOINTMSG_END:
			if ( CoopIsHost() || !g_bOn )  break;
			bHere = JointIsHere();
			Reset();
			CoopTellJoint(bHere ? COOPJOINT_OUT : COOPJOINT_END);
			break;

		case JOINTMSG_EDIT:
		case JOINTMSG_EDITLARGE:
			ReceiveEdit(player, pData, size);
			break;

		case JOINTMSG_HERE:
			if ( !g_bOn || size != sizeof(msg) )  break;
			if ( !CoopIsHost() )  player = msg.player;
			if ( player >= MAXCOOP || player == CoopGetSelf() )  break;
			if ( (g_here[player] == JOINT_AWAY) != (msg.value == JOINT_AWAY) )  CoopTellJoint((msg.value == JOINT_AWAY) ? COOPJOINT_AWAY : COOPJOINT_HERE, player);
			g_here[player] = min(msg.value, JOINT_TESTS);
			ZeroMemory(&g_mouse[player], sizeof(g_mouse[player]));
			if ( CoopIsHost() )  SendHere(player);
			break;

		case JOINTMSG_AGAIN:
			if ( !g_bOn || !CoopIsHost() || size != sizeof(again) )  break;
			memcpy(&again, pData, sizeof(again));
			g_lastId[player] = again.id;
			g_bBegin[player] = TRUE;
			break;

		case JOINTMSG_MOUSE:
			ReceiveMouse(player, pData, size);
			break;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The mice

void JointSetMouse(POINT pos)
{
	if ( JointIsHere() )  SetMouse(CoopGetSelf(), pos);
}

static BOOL HasMouse(int player)
{
	return JointGetPlayer(player) == JOINT_BUILDS && g_mouse[player].time != 0 && GetTickCount()-g_mouse[player].time < MOUSETIME;
}

BOOL JointGetMouse(int player, POINT* pPos)
{
	DWORD	time = GetTickCount();
	double	part;

	if ( player < 0 || player >= MAXCOOP || !HasMouse(player) )  return FALSE;
	part = 1-exp(-(double)(time-g_mouse[player].timeShown)/MOUSEGLIDE);
	g_mouse[player].timeShown = time;
	g_mouse[player].x += (g_mouse[player].pos.x-g_mouse[player].x)*part;
	g_mouse[player].y += (g_mouse[player].pos.y-g_mouse[player].y)*part;
	*pPos = POINT((int)floor(g_mouse[player].x+0.5), (int)floor(g_mouse[player].y+0.5));
	return TRUE;
}

static MousePlace GetPlace(int player)
{
	MousePlace	place = { (short)g_mouse[player].pos.x, (short)g_mouse[player].pos.y };

	return place;
}

// Must be called for every picture.

void JointUpdate()
{
	BYTE		data[sizeof(MsgMouse)+sizeof(MsgJoint)+MAXCOOP*sizeof(MousePlace)];
	MsgMouse	msg = { COOPMSG_JOINT, JOINTMSG_MOUSE, 0 };
	MsgJoint	head = { COOPMSG_JOINT, JOINTMSG_MOUSE, g_session, (BYTE)CoopGetSelf(), 0 };
	MousePlace	place;
	int			i, size;

	if ( !g_bOn )  return;
	for ( i=1 ; i<MAXCOOP && CoopIsHost() ; i++ )
	{
		if ( g_bBegin[i] && GetTickCount()-g_timeBegin[i] >= BEGINTIME )  SendBegin(i);
	}
	if ( g_pFirst != NULL && GetTickCount()-g_timeWait > WAITTIME )
	{
		g_timeWait = GetTickCount();
		g_bAgain = TRUE;
	}
	SendAgain();
	if ( GetTickCount()-g_timeMouse < MOUSESEND )  return;
	if ( CoopIsHost() )
	{
		size = sizeof(msg);
		for ( i=0 ; i<MAXCOOP ; i++ )
		{
			if ( !HasMouse(i) )  continue;
			msg.mask |= 1<<i;
			place = GetPlace(i);
			memcpy(data+size, &place, sizeof(place));
			size += sizeof(place);
		}
		memcpy(data, &msg, sizeof(msg));
		g_timeMouse = GetTickCount();
		if ( msg.mask != 0 )  CoopSendJoint(-1, data, size, FALSE);
		return;
	}

	if ( !HasMouse(CoopGetSelf()) )  return;
	place = GetPlace(CoopGetSelf());
	if ( place.x == g_sentMouse.x && place.y == g_sentMouse.y && GetTickCount()-g_timeMouse < MOUSEKEEP )  return;
	g_sentMouse = POINT(place.x, place.y);
	g_timeMouse = GetTickCount();
	memcpy(data, &head, sizeof(head));
	memcpy(data+sizeof(head), &place, sizeof(place));
	CoopSendJoint(0, data, sizeof(head)+sizeof(place), FALSE);
}
