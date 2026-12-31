// HubGame.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <set>
#include <vector>
#include "coop.h"
#include "coopsave.h"
#include "def.h"
#include "folders.h"
#include "hub.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"

// Not in the original, see hubgame.h: where the player is in his hub, and which doors are open.

BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew);	// evcopy.cpp

#define MISSING		(HUB_SHUT|HUB_DONE)		// there is no such level: it never opens, not even with the cheat

HubGame	g_hubGame;

/////////////////////////////////////////////////////////////////////////////
// The files of the levels

// Only looks at the beginning of the file. Returns NULL if there is none.

static DescFile* ReadBegin(int owner, int level)
{
	static DescFile	desc;
	char	path[MAX_PATH];
	FILE*	file;
	BOOL	bOK;

	if ( !ISCUSTOM(level) )  return NULL;
	LevelGetPath(owner, level, path);
	file = fopen(path, "rb");
	if ( file == NULL )  return NULL;
	bOK = (fread(&desc, sizeof(desc), 1, file) == 1);
	fclose(file);
	return bOK ? &desc : NULL;
}

BOOL HubIsLevel(int owner, int level)
{
	DescFile*	pDesc = ReadBegin(owner, level);

	return pDesc != NULL && pDesc->LEVELHUB != 0 && !IsBattleFile(pDesc);
}

// A file can come from somebody else, or from a version with other levels: what is too short has no objects where they should be.

static BOOL IsWhole(const BYTE* pLevel, int size)
{
	return size >= (int)sizeof(DescFile) && LevelGetSize(pLevel, size) <= size;
}

static BYTE* ReadLevel(const char* pPath, int* pSize)
{
	BYTE*	pLevel = LevelReadFile(pPath, MAXLEVELFILE, pSize);

	if ( pLevel == NULL || IsWhole(pLevel, *pSize) )  return pLevel;
	free(pLevel);
	return NULL;
}

BOOL HubReadDoors(int owner, int level, std::vector<HubDoor>* pList, BOOL* pbGoal)
{
	char		path[MAX_PATH];
	BYTE*		pLevel;
	MoveObject*	pObject;
	HubDoor		door;
	int			i, nb, size;

	pList->clear();
	if ( pbGoal != NULL )  *pbGoal = FALSE;
	LevelGetPath(owner, level, path);
	pLevel = ReadLevel(path, &size);
	if ( pLevel == NULL )  return FALSE;
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		pObject = LevelGetObject(pLevel, i);
		if ( pObject->type == TYPE_GOAL && pbGoal != NULL )  *pbGoal = TRUE;
		if ( pObject->type != TYPE_HUBDOOR )  continue;
		HubGetDoor(pObject, &door);
		pList->push_back(door);
	}
	free(pLevel);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The levels of a saved game have other numbers

static BOOL ChangeDoor(MoveObject* pObject, const int* pNew)
{
	HubDoor	door;
	int		level;

	if ( pObject->type != TYPE_HUBDOOR )  return FALSE;
	HubGetDoor(pObject, &door);
	level = pNew[door.level];
	if ( door.bBack || door.level == 0 || level == door.level )  return FALSE;
	door.level = level;
	HubSetDoor(pObject, &door);
	return TRUE;
}

BOOL HubChangeDoors(BYTE* pLevel, int size, const int* pNew)
{
	int		i, nb;
	BOOL	bChange = FALSE;

	if ( !IsWhole(pLevel, size) )  return FALSE;
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		if ( ChangeDoor(LevelGetObject(pLevel, i), pNew) )  bChange = TRUE;
	}
	return bChange;
}

// Returns FALSE if it can't be written.

static BOOL ChangeLevel(const char* pPath, const int* pNew)
{
	BYTE*	pLevel;
	int		size;
	BOOL	bOK = TRUE;

	pLevel = LevelReadFile(pPath, MAXLEVELFILE, &size);
	if ( pLevel == NULL )  return TRUE;
	if ( HubChangeDoors(pLevel, size, pNew) )  bOK = LevelWriteFile(pPath, pLevel, size);
	free(pLevel);
	return bOK;
}

void HubMapDoors(const char* pPath, const int* pNew)
{
	static const int	none[NBCUSTOM+1] = { 0 };

	ChangeLevel(pPath, (pNew != NULL) ? pNew : none);
}

// Two hubs that are otherwise the same. pLevel is the one that isn't here yet: the numbers in it are old ones.

BOOL HubSameDoors(const char* pPath, const BYTE* pLevel, int size, const int* pNew)
{
	HubDoor	door, other;
	BYTE*	pHere;
	int		i, nb, sizeHere;
	BOOL	bSame;

	pHere = ReadLevel(pPath, &sizeHere);
	if ( pHere == NULL )  return FALSE;
	nb    = LevelGetNbObject(pLevel, size);
	bSame = (LevelGetNbObject(pHere, sizeHere) == nb);
	for ( i=0 ; bSame && i<nb ; i++ )
	{
		if ( LevelGetObject(pHere, i)->type != TYPE_HUBDOOR )  continue;
		HubGetDoor(LevelGetObject(pHere, i), &door);
		HubGetDoor(LevelGetObject((void*)pLevel, i), &other);
		if ( !door.bBack && door.level != pNew[other.level] )  bSame = FALSE;
	}
	free(pHere);
	return bSame;
}

// The games that were saved in one of these hubs: where he is, and the doors of the level that is in it.

struct Change
{
	int			owner;			// these levels...
	const int*	pLevel;			// ...have other numbers. NULL: they stay the same
	const int*	pSave;			// the saved games have other numbers. Or NULL
};

static BOOL ChangeKeep(short* pKeep, int gamer, const Change* pChange)
{
	int		i, owner = (pKeep[1] == 0) ? gamer : pKeep[1];

	if ( pKeep[0] != 1 || owner < 1 || owner > MAXGAMER )  return FALSE;
	if ( pChange->pSave != NULL )
	{
		if ( pKeep[1] == 0 || pChange->pSave[owner] == owner )  return FALSE;	// his own ones: they have moved with him
		pKeep[1] = pChange->pSave[owner];
		if ( pKeep[1] == 0 )  pKeep[0] = 0;
		if ( pKeep[1] == gamer )  pKeep[1] = 0;
		return TRUE;
	}
	if ( owner != pChange->owner )  return FALSE;
	for ( i=2 ; i<HUBKEEP ; i++ )
	{
		if ( i != 5 && i != 6 && pKeep[i] >= 1 && pKeep[i] <= NBCUSTOM )  pKeep[i] = pChange->pLevel[pKeep[i]];
	}
	return TRUE;
}

static BYTE* ReadWhole(const char* pPath, int* pSize)
{
	FILE*	file = fopen(pPath, "rb");
	BYTE*	pData;

	if ( file == NULL )  return NULL;
	fseek(file, 0, SEEK_END);
	*pSize = ftell(file);
	fseek(file, 0, SEEK_SET);
	pData = (*pSize > 0) ? (BYTE*)malloc(*pSize) : NULL;
	if ( pData != NULL && fread(pData, *pSize, 1, file) != 1 )
	{
		free(pData);
		pData = NULL;
	}
	fclose(file);
	return pData;
}

static BOOL ChangeGame(BYTE* pData, int size, int gamer, const Change* pChange)
{
	DescGameFile*	pDesc = (DescGameFile*)pData;
	MoreObjects*	pMore = (MoreObjects*)(pDesc+1);
	MoveObject*		pObject = (MoveObject*)(pMore+1);
	int				i;

	if ( size < (int)sizeof(DescGameFile) || !ChangeKeep(&pDesc->reseve1[HUBKEEPAT], gamer, pChange) )  return FALSE;
	if ( pChange->pLevel == NULL )  return TRUE;
	for ( i=0 ; i<OLDOBJECT ; i++ )  ChangeDoor(&pDesc->moveObject[i], pChange->pLevel);
	size -= sizeof(DescGameFile)+sizeof(MoreObjects);
	if ( abs(pDesc->lg) <= sizeof(DescGameFile) || size < 0 || pMore->magic != MORE_MAGIC )  return TRUE;
	for ( i=0 ; i<pMore->nb && i<size/(int)sizeof(MoveObject) ; i++ )  ChangeDoor(&pObject[i], pChange->pLevel);
	return TRUE;
}

// The same for several players. The level itself is packed: see HubGameTake.

static BOOL ChangeCoop(BYTE* pData, int size, int gamer, const Change* pChange)
{
	CoopSaveHead*	pHead = (CoopSaveHead*)pData;
	short*			pKeep = (short*)(pData+size)-HUBKEEP;

	if ( size < (int)(sizeof(CoopSaveHead)+HUBKEEP*sizeof(short)) || pHead->reserve[0] != HUBKEEP || !ChangeKeep(pKeep, gamer, pChange) )  return FALSE;
	if ( pChange->pLevel != NULL )  pHead->mission = COOP_CUSTOM+pKeep[3];
	return TRUE;
}

static BOOL ChangeSaved(const Change* pChange)
{
	char	path[MAX_PATH];
	BYTE*	pData;
	int		gamer, i, size;
	BOOL	bOK = TRUE;

	for ( gamer=1 ; gamer<=MAXGAMER ; gamer++ )
	{
		for ( i=0 ; i<2*MAXSAVE ; i++ )
		{
			sprintf(path, "data\\s%.3d-%.3d.blp", gamer, (i < MAXSAVE) ? i : COOPSAVE_FIRST+i-MAXSAVE);
			AddUserPath(path);
			if ( GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES )  continue;
			pData = ReadWhole(path, &size);
			if ( pData == NULL )  continue;
			if ( (i < MAXSAVE) ? ChangeGame(pData, size, gamer, pChange) : ChangeCoop(pData, size, gamer, pChange) )
			{
				if ( !WriteWhole(path, pData, size, FALSE) )  bOK = FALSE;
			}
			free(pData);
		}
	}
	return bOK;
}

BOOL HubRenumber(int owner, const int* pNew)
{
	LevelFile*	pList;
	Change		change = { owner, pNew, NULL };
	std::set<DWORD>	seen;		// somebody can have copied a file: then two levels have the same older versions
	DescFile*	pDesc;
	DWORD		number;
	char		path[MAX_PATH];
	int			i, nb;
	BOOL		bOK = TRUE;

	for ( i=1 ; i<=NBCUSTOM && pNew[i] == i ; i++ );
	if ( i > NBCUSTOM )  return TRUE;
	nb = LevelsFind(owner, &pList);
	for ( i=0 ; i<nb ; i++ )
	{
		pDesc = ReadBegin(owner, pList[i].number);
		if ( pDesc == NULL )  continue;
		number = LevelGetNumber(pDesc);
		if ( number != 0 && seen.insert(number).second && !VersionsRenumber(number, pNew) )  bOK = FALSE;
		if ( pDesc->LEVELHUB == 0 )  continue;				// also if it is for battles just now
		LevelGetPath(owner, pList[i].number, path);
		if ( !ChangeLevel(path, pNew) )  bOK = FALSE;
	}
	free(pList);
	if ( !ChangeSaved(&change) )  bOK = FALSE;
	HubKeptMoves(owner, pNew, NULL);
	return HubsRenumber(owner, pNew) && bOK;
}

BOOL HubMoveSave(const int* pNew)
{
	Change	change = { 0, NULL, pNew };
	BOOL	bOK = ChangeSaved(&change);

	HubKeptMoves(0, NULL, pNew);
	return HubsMoveSave(pNew) && bOK;
}

/////////////////////////////////////////////////////////////////////////////
// Which doors are open?

struct Chain					// the doors of a hub, in the order of their numbers
{
	int			owner;
	const HubSave*	pSave;
	const int*	pPath;			// doors to these hubs only lead back
	int			nbPath;
	const int*	pFresh;			// not yet done
	int			nbFresh;
};

static BOOL IsIn(int level, const int* pList, int nb)
{
	int		i;

	for ( i=0 ; i<nb && pList[i] != level ; i++ );
	return i < nb;
}

static BOOL IsUsed(const Chain* pChain, const HubDoor* pDoor)
{
	return !pDoor->bBack && pDoor->level != 0 && !IsIn(pDoor->level, pChain->pPath, pChain->nbPath) && LevelIsThere(pChain->owner, pDoor->level);
}

static BOOL IsDone(const Chain* pChain, int level)
{
	return HubsIsDone(pChain->pSave, level) && !IsIn(level, pChain->pFresh, pChain->nbFresh);
}

// The highest number that is open. pbAll: all of them are done.

static int FindLast(const Chain* pChain, const HubDoor* pDoor, int nb, BOOL* pbAll)
{
	static int	left[HUBNUMBERMOST+1], all[HUBNUMBERMOST+1];
	int		i, last = 0;

	*pbAll = FALSE;
	ZeroMemory(left, sizeof(left));
	ZeroMemory(all, sizeof(all));
	for ( i=0 ; i<nb ; i++ )
	{
		if ( !IsUsed(pChain, &pDoor[i]) )  continue;
		all[pDoor[i].number] ++;
		left[pDoor[i].number] += !IsDone(pChain, pDoor[i].level);
	}
	for ( i=1 ; i<=HUBNUMBERMOST ; i++ )
	{
		if ( all[i] == 0 )  continue;
		last = i;
		if ( left[i] > 0 )  return last;
	}
	*pbAll = (last != 0);
	return last;
}

static Chain MakeChain(int nbPath, BOOL bFresh)
{
	Chain	chain;

	chain.owner   = g_hubGame.owner;
	chain.pSave   = HubsFind(g_hubGame.gamer, g_hubGame.owner, g_hubGame.root, FALSE);
	chain.pPath   = g_hubGame.path;
	chain.nbPath  = nbPath;
	chain.pFresh  = g_hubGame.fresh;
	chain.nbFresh = bFresh ? 0 : g_hubGame.nbFresh;
	return chain;
}

void HubGameFind(HubDoor* pDoor, int nb)
{
	Chain	now = MakeChain(g_hubGame.nbPath, TRUE), before = MakeChain(g_hubGame.nbPath, FALSE);
	int		last, lastBefore, i;
	BOOL	bAll;

	last       = FindLast(&now, pDoor, nb, &bAll);
	lastBefore = FindLast(&before, pDoor, nb, &bAll);
	for ( i=0 ; i<nb ; i++ )
	{
		if ( pDoor[i].bBack || IsIn(pDoor[i].level, now.pPath, now.nbPath) )  pDoor[i].state = 0;
		else if ( !IsUsed(&now, &pDoor[i]) )          pDoor[i].state = MISSING;
		else if ( IsDone(&now, pDoor[i].level) )      pDoor[i].state = HUB_DONE;
		else if ( pDoor[i].bFree )                    pDoor[i].state = 0;
		else if ( pDoor[i].number > last )            pDoor[i].state = HUB_SHUT;
		else if ( pDoor[i].number > lastBefore )      pDoor[i].state = HUB_SHUT|HUB_NEW;
		else                                          pDoor[i].state = 0;
	}
	g_hubGame.nbFresh = 0;		// he has seen it now
}

// How far is he? All levels count that he can get to from the main hub, but not the hubs in between.

void HubCount(int owner, int root, const HubSave* pSave, int* pDone, int* pAll)
{
	std::vector<int>		hub;
	std::vector<HubDoor>	door;
	static BYTE		bSeen[NBCUSTOM+1];
	int				i, j;

	*pDone = *pAll = 0;
	ZeroMemory(bSeen, sizeof(bSeen));
	hub.push_back(root);
	bSeen[root] = TRUE;
	for ( i=0 ; i<(int)hub.size() ; i++ )
	{
		HubReadDoors(owner, hub[i], &door, NULL);
		for ( j=0 ; j<(int)door.size() ; j++ )
		{
			if ( door[j].bBack || door[j].level == 0 || bSeen[door[j].level] || !LevelIsThere(owner, door[j].level) )  continue;
			bSeen[door[j].level] = TRUE;
			if ( HubIsLevel(owner, door[j].level) )
			{
				hub.push_back(door[j].level);
				continue;
			}
			(*pAll) ++;
			*pDone += HubsIsDone(pSave, door[j].level);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// Where he is

BOOL HubGameIsOn()
{
	return g_hubGame.bOn && !g_hubGame.bCoop;
}

BOOL HubGameIsCoop()
{
	return g_hubGame.bOn && g_hubGame.bCoop;
}

static int Top()
{
	return g_hubGame.path[g_hubGame.nbPath-1];
}

BOOL HubGameIsHub()
{
	return g_hubGame.bOn && g_hubGame.level == Top();
}

BOOL HubGameIsRoot()
{
	return HubGameIsHub() && g_hubGame.nbPath == 1;
}

static HubSave* GetSave(BOOL bMake)
{
	return HubsFind(g_hubGame.gamer, g_hubGame.owner, g_hubGame.root, bMake);
}

BOOL HubGameBegin(int gamer, int owner, int root, BOOL bPage)
{
	if ( !HubIsLevel(owner, root) )  return FALSE;
	ZeroMemory(&g_hubGame, sizeof(g_hubGame));
	g_hubGame.bOn     = TRUE;
	g_hubGame.gamer   = gamer;
	g_hubGame.owner   = owner;
	g_hubGame.root    = root;
	g_hubGame.level   = root;
	g_hubGame.path[0] = root;
	g_hubGame.nbPath  = 1;
	g_hubGame.bPage   = bPage;
	return TRUE;
}

void HubGameEnd()
{
	g_hubGame.bOn = FALSE;
}

int HubGameGetLives()
{
	HubSave*	pSave = GetSave(FALSE);

	return (pSave != NULL) ? pSave->lives : 3;
}

void HubGameSetLives(int lives)
{
	HubSave*	pSave = GetSave(TRUE);

	if ( pSave == NULL || pSave->lives == lives )  return;
	pSave->lives = min(max(lives, 1), 10);
	HubsWrite();
}

BOOL HubGameBack()
{
	if ( g_hubGame.level != Top() )
	{
		g_hubGame.from  = g_hubGame.level;
		g_hubGame.level = Top();
		return TRUE;
	}
	if ( g_hubGame.nbPath == 1 )  return FALSE;
	g_hubGame.nbPath --;
	g_hubGame.from  = g_hubGame.level;
	g_hubGame.level = Top();
	return TRUE;
}

BOOL HubGameDoor(int door)
{
	int		i;

	if ( door == HUBBACK )  return HubGameBack();
	for ( i=0 ; i<g_hubGame.nbPath ; i++ )		// it leads to a hub where he has come from
	{
		if ( g_hubGame.path[i] != door )  continue;
		g_hubGame.from   = (i+1 < g_hubGame.nbPath) ? g_hubGame.path[i+1] : 0;
		g_hubGame.nbPath = i+1;
		g_hubGame.level  = door;
		return TRUE;
	}
	g_hubGame.level = door;
	g_hubGame.from  = 0;
	if ( !HubIsLevel(g_hubGame.owner, door) )  return TRUE;
	if ( g_hubGame.nbPath == HUBPATH )
	{
		memmove(&g_hubGame.path[1], &g_hubGame.path[2], (HUBPATH-2)*sizeof(int));	// the main hub stays
		g_hubGame.nbPath --;
	}
	g_hubGame.path[g_hubGame.nbPath++] = door;
	return TRUE;
}

static void SetDone(int level)
{
	HubSave*	pSave = GetSave(TRUE);

	if ( HubsIsDone(pSave, level) )  return;
	HubsSetDone(pSave, level, TRUE);
	if ( g_hubGame.nbFresh < HUBFRESH )  g_hubGame.fresh[g_hubGame.nbFresh++] = level;
}

// If all doors of a hub are done, it is done too. That can also be the last one of the hub before it, and so on. Returns TRUE if
// this is the end of all of it.

static BOOL FinishHubs()
{
	std::vector<HubDoor>	door;
	Chain	chain;
	int		i;
	BOOL	bGoal, bAll;

	for ( i=g_hubGame.nbPath-1 ; i>=0 ; i-- )
	{
		if ( HubsIsDone(GetSave(FALSE), g_hubGame.path[i]) )  continue;
		if ( !HubReadDoors(g_hubGame.owner, g_hubGame.path[i], &door, &bGoal) || door.empty() )  return FALSE;
		chain = MakeChain(i+1, TRUE);
		FindLast(&chain, &door[0], (int)door.size(), &bAll);
		if ( !bAll || (i == 0 && bGoal) )  return FALSE;
		SetDone(g_hubGame.path[i]);
		if ( i == 0 )  return TRUE;
	}
	return FALSE;
}

BOOL HubGameWin(BOOL bKey)
{
	BOOL	bEnd;

	SetDone(g_hubGame.level);
	if ( g_hubGame.level == Top() )		// a goal in the hub itself
	{
		if ( g_hubGame.nbPath == 1 )
		{
			HubsWrite();
			return TRUE;
		}
	}
	else if ( bKey && g_hubGame.nbPath > 1 )
	{
		SetDone(Top());
		g_hubGame.level = Top();
	}
	HubGameBack();
	bEnd = FinishHubs();
	HubsWrite();
	return bEnd;
}

// All lives are lost: the doors to the levels of this hub close again, like in the original. Those to other hubs stay open. With
// several players nothing closes, also like in the hubs of the games.

void HubGameLost(BOOL bClose)
{
	std::vector<HubDoor>	door;
	HubSave*	pSave = GetSave(TRUE);
	int			i;

	g_hubGame.level = Top();
	g_hubGame.from  = 0;
	g_hubGame.nbFresh = 0;
	if ( !bClose )  return;
	HubReadDoors(g_hubGame.owner, g_hubGame.level, &door, NULL);
	for ( i=0 ; i<(int)door.size() && pSave != NULL ; i++ )
	{
		if ( door[i].bKeep )  break;
		if ( !door[i].bBack && HubsIsDone(pSave, door[i].level) && !HubIsLevel(g_hubGame.owner, door[i].level) )  HubsSetDone(pSave, door[i].level, FALSE);
	}
	if ( pSave != NULL )  pSave->lives = 3;
	HubsWrite();
}

/////////////////////////////////////////////////////////////////////////////
// The place where he begins

// Where he begins when he hasn't been here for a while: at the door whose turn it is, like in the hubs of the games. If he hasn't done
// anything yet, he begins where the level begins.

static int GetNextDoor(const std::vector<HubDoor>* pDoor)
{
	int		i, best = -1;
	BOOL	bDone = FALSE;

	for ( i=0 ; i<(int)pDoor->size() ; i++ )
	{
		const HubDoor*	p = &(*pDoor)[i];

		if ( p->bBack )  continue;
		if ( p->state == HUB_DONE )  bDone = TRUE;
		if ( p->state == 0 && p->level != 0 && (best == -1 || p->number < (*pDoor)[best].number) )  best = i;
	}
	return bDone ? best : -1;
}

// from: he comes out of the door that leads there. Returns this door, or -1: where the level begins.

int HubFindStart(const std::vector<HubDoor>* pDoor, int from)
{
	int		i;

	if ( from == 0 )  return GetNextDoor(pDoor);
	for ( i=0 ; i<(int)pDoor->size() ; i++ )
	{
		if ( ((*pDoor)[i].bBack ? HUBBACK : (*pDoor)[i].level) == from && !((*pDoor)[i].state & HUB_SHUT) )  return i;
	}
	return -1;
}

/////////////////////////////////////////////////////////////////////////////
// Several players
//
// Only the host has the levels, and only he knows what is done. So he writes the states of the doors into each level before the others
// get it. The place where they all begin comes in the numbers for the doors of the games (MsgLevel), which are not used in a level
// of the player.

#define PLACEMARK	0x48

static void PutPlace(BYTE* pPlace, POINT cel)
{
	pPlace[0] = PLACEMARK;
	pPlace[1] = (BYTE)(cel.x & 0xFF);
	pPlace[2] = (BYTE)(cel.x >> 8);
	pPlace[3] = (BYTE)(cel.y & 0xFF);
	pPlace[4] = (BYTE)(cel.y >> 8);
}

BOOL HubGetPlace(const BYTE* pPlace, POINT* pCel)
{
	if ( pPlace[0] != PLACEMARK )  return FALSE;
	pCel->x = pPlace[1] | pPlace[2]<<8;
	pCel->y = pPlace[3] | pPlace[4]<<8;
	return TRUE;
}

static POINT GetCel(const MoveObject* pObject)
{
	POINT	cel;

	cel.x = pObject->posStart.x/DIMOBJX;
	cel.y = pObject->posStart.y/DIMOBJY;
	return cel;
}

void HubGameTake(HubDoor* pDoor, const POINT* pCel, int nb)
{
	char		path[MAX_PATH];
	BYTE*		pLevel;
	MoveObject*	pObject;
	HubDoor		door;
	POINT		cel;
	int			i, j, nbObject, size;

	LevelGetPath(g_hubGame.owner, g_hubGame.level, path);
	pLevel = ReadLevel(path, &size);
	if ( pLevel == NULL )  return;
	for ( i=0, nbObject=LevelGetNbObject(pLevel, size) ; i<nbObject ; i++ )
	{
		pObject = LevelGetObject(pLevel, i);
		if ( pObject->type != TYPE_HUBDOOR )  continue;
		HubGetDoor(pObject, &door);
		cel = GetCel(pObject);
		for ( j=0 ; j<nb ; j++ )
		{
			if ( pCel[j].x == cel.x && pCel[j].y == cel.y && !pDoor[j].bBack && !door.bBack )  pDoor[j].level = door.level;
		}
	}
	free(pLevel);
}

void HubGamePut(BYTE* pLevel, int size, BOOL bAll, BOOL bSaved, BYTE* pPlace)
{
	std::vector<HubDoor>	door;
	std::vector<POINT>		cel;
	std::vector<MoveObject*>	object;
	HubDoor	one;
	int		i, nb;

	pPlace[0] = 0;
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		if ( LevelGetObject(pLevel, i)->type != TYPE_HUBDOOR )  continue;
		object.push_back(LevelGetObject(pLevel, i));
		HubGetDoor(object.back(), &one);
		door.push_back(one);
		cel.push_back(GetCel(object.back()));
	}
	if ( door.empty() )  return;
	if ( bSaved )  HubGameTake(&door[0], &cel[0], (int)door.size());
	HubGameFind(&door[0], (int)door.size());
	for ( i=0 ; i<(int)door.size() ; i++ )
	{
		if ( bAll && (door[i].state & HUB_SHUT) && !(door[i].state & HUB_DONE) )  door[i].state = 0;
		HubSetDoor(object[i], &door[i]);
	}
	i = HubFindStart(&door, g_hubGame.from);
	if ( i != -1 )  PutPlace(pPlace, cel[i]);
}

// In the saved game of somebody else, these numbers would be those of other levels.

void HubForget(BYTE* pLevel, int size, BOOL bLevels)
{
	HubDoor	door;
	int		i, nb;

	if ( !IsWhole(pLevel, size) )  return;
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		if ( LevelGetObject(pLevel, i)->type != TYPE_HUBDOOR )  continue;
		HubGetDoor(LevelGetObject(pLevel, i), &door);
		door.state = 0;
		if ( bLevels )  door.level = 0;
		HubSetDoor(LevelGetObject(pLevel, i), &door);
	}
}

/////////////////////////////////////////////////////////////////////////////
// All of its levels, for the page of the games

static void AddLevels(const char* pLabel, BOOL bShut, BYTE* pSeen, std::vector<HubTarget>* pList)
{
	std::vector<HubDoor>	door;
	std::vector<HubTarget>	hub;
	HubTarget	level;
	int			i, j, number, next;

	if ( !HubReadDoors(g_hubGame.owner, Top(), &door, NULL) || door.empty() )  return;
	HubGameFind(&door[0], (int)door.size());
	for ( number=0 ; ; number=next )
	{
		next = HUBNUMBERMOST+1;			// in the order of the numbers
		for ( i=0 ; i<(int)door.size() ; i++ )
		{
			if ( door[i].number > number )  next = min(next, door[i].number);
		}
		if ( next > HUBNUMBERMOST )  return;
		for ( i=0 ; i<(int)door.size() ; i++ )
		{
			if ( door[i].number != next || door[i].bBack || door[i].level == 0 || door[i].state == MISSING || IsIn(door[i].level, g_hubGame.path, g_hubGame.nbPath) )  continue;
			for ( j=0 ; j<i && (door[j].bBack || door[j].level != door[i].level) ; j++ );
			if ( j < i )  continue;		// two doors to the same one
			ZeroMemory(&level, sizeof(level));
			level.level  = door[i].level;
			level.bHub   = HubIsLevel(g_hubGame.owner, level.level);
			level.bDone  = (door[i].state == HUB_DONE);
			level.bShut  = bShut || (door[i].state & HUB_SHUT);
			level.nbPath = g_hubGame.nbPath;
			memcpy(level.path, g_hubGame.path, sizeof(level.path));
			_snprintf(level.label, sizeof(level.label)-1, "%s%s%d", pLabel, (pLabel[0] == 0) ? "" : "-", next);
			pList->push_back(level);
			if ( !level.bHub || pSeen[level.level] || g_hubGame.nbPath == HUBPATH )  continue;
			pSeen[level.level] = TRUE;
			g_hubGame.path[g_hubGame.nbPath++] = level.level;
			AddLevels(level.label, level.bShut, pSeen, pList);
			g_hubGame.nbPath --;
		}
	}
}

void HubList(int gamer, int owner, int root, std::vector<HubTarget>* pList)
{
	static BYTE	bSeen[NBCUSTOM+1];
	HubGame		old = g_hubGame;

	pList->clear();
	ZeroMemory(bSeen, sizeof(bSeen));
	bSeen[root] = TRUE;
	if ( HubGameBegin(gamer, owner, root, TRUE) )  AddLevels("", FALSE, bSeen, pList);
	g_hubGame = old;
}

// The game begins in this one of them.

void HubGameGo(const HubTarget* pLevel)
{
	g_hubGame.nbPath = pLevel->nbPath;
	memcpy(g_hubGame.path, pLevel->path, sizeof(g_hubGame.path));
	g_hubGame.level = Top();
	HubGameDoor(pLevel->level);
}

/////////////////////////////////////////////////////////////////////////////
// Saved games

void HubGameWrite(short* pKeep)
{
	int		i;

	ZeroMemory(pKeep, HUBKEEP*sizeof(short));
	if ( !g_hubGame.bOn )  return;
	pKeep[0] = 1;
	pKeep[1] = (g_hubGame.owner == g_hubGame.gamer) ? 0 : g_hubGame.owner;
	pKeep[2] = g_hubGame.root;
	pKeep[3] = g_hubGame.level;
	pKeep[4] = g_hubGame.from;
	pKeep[5] = g_hubGame.bPage;
	pKeep[6] = g_hubGame.nbPath;
	for ( i=0 ; i<g_hubGame.nbPath ; i++ )  pKeep[7+i] = g_hubGame.path[i];
}

void HubGameRead(const short* pKeep, int gamer)
{
	int		i, owner = (pKeep[1] == 0) ? gamer : pKeep[1], nbPath = pKeep[6];

	HubGameEnd();
	if ( pKeep[0] != 1 || owner < 1 || owner > MAXGAMER || nbPath < 1 || nbPath > HUBPATH || !ISCUSTOM(pKeep[3]) || pKeep[7] != pKeep[2] )  return;
	for ( i=0 ; i<nbPath ; i++ )
	{
		if ( !ISCUSTOM(pKeep[7+i]) || (i < 2 && !HubIsLevel(owner, pKeep[7+i])) )  return;	// then it goes on as a usual level
	}
	HubGameBegin(gamer, owner, pKeep[2], pKeep[5] != 0);
	g_hubGame.level  = pKeep[3];
	g_hubGame.from   = pKeep[4];
	g_hubGame.nbPath = nbPath;
	for ( i=0 ; i<nbPath ; i++ )  g_hubGame.path[i] = pKeep[7+i];
}
