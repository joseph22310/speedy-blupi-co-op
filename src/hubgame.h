// HubGame.h
//

#ifndef HUBGAME_H
#define HUBGAME_H

#include <windows.h>
#include <vector>
#include "def.h"
#include "hub.h"

// Not in the original: a hub of the player is played (see hub.h).
//
// The doors open in the order of their numbers: first those with the smallest one. As soon as all levels behind them are done, it is
// the turn of the next number. A hub behind a door is done when the player has found the golden key in one of its levels or has
// reached a goal in the hub itself, or when he has done all its levels.
//
// What is done is kept for each saved game, in the file data\hubs001.blp. The levels can be those of another saved game.

#define HUBTERM			100000		// CDecor::IsTerminated: he goes through a door. That door (a level, or HUBBACK) is added
#define HUBPATH			40			// so many hubs, one in the other
#define HUBFRESH		(HUBPATH+2)
#define HUBKEEP			(HUBPATH+7)	// so many numbers are in the file of a saved game
#define HUBKEEPAT		4				// in DescGameFile::reseve1, after them

struct HubSave						// hubfile.cpp
{
	int		owner;					// the saved game that has the levels
	int		root;					// the main hub
	BOOL	bChosen;				// is it one of the games of this saved game? If not, only what he has done is kept
	int		lives;
	BYTE	done[NBCUSTOM/8+1];
};

extern int		HubsGetNb(int gamer);
extern HubSave*	HubsGet(int gamer, int rank);
extern HubSave*	HubsFind(int gamer, int owner, int root, BOOL bMake);
extern BOOL		HubsWrite();						// the ones that were asked for last
extern void		HubsForget();						// the files are other ones now
extern BOOL		HubsIsDone(const HubSave* pSave, int level);
extern void		HubsSetDone(HubSave* pSave, int level, BOOL bDone);
extern BOOL		HubsRenumber(int owner, const int* pNew);	// the levels of a saved game have other numbers. FALSE: not all could be written
extern void		HubsLevelGone(int owner, int level);
extern BOOL		HubsMoveSave(const int* pNew);				// the saved games have other numbers: 0 if one is gone

struct HubGame						// hubgame.cpp
{
	BOOL	bOn;
	int		gamer;					// he plays in this saved game
	int		owner;
	int		root;
	int		level;					// where he is: in a hub, or in a level behind one of its doors
	int		nbPath;
	int		path[HUBPATH];			// the hubs on the way to it. The first one is the main hub
	int		from;					// he comes out of the door that leads there. 0: he begins where the level begins
	int		nbFresh;
	int		fresh[HUBFRESH];		// done since he was in a hub: other doors open before his eyes
	BOOL	bPage;					// he has begun on the page of the games, not on that of the level
	BOOL	bCoop;					// several players: only the host has it, and keeps what they do in his saved game
};

struct HubTarget						// one of its levels, see HubList
{
	int		level;
	BOOL	bHub;
	BOOL	bShut;
	BOOL	bDone;
	char	label[40];				// the numbers of the doors that lead to it: "2-5"
	int		nbPath;					// like in HubGame
	int		path[HUBPATH];
};

extern HubGame	g_hubGame;

extern BOOL		HubGameIsOn();						// one player
extern BOOL		HubGameIsCoop();					// several
extern BOOL		HubGameIsHub();						// he is in a hub, not in a level
extern BOOL		HubGameIsRoot();
extern BOOL		HubGameBegin(int gamer, int owner, int root, BOOL bPage);
extern void		HubGameEnd();
extern int		HubGameGetLives();
extern void		HubGameSetLives(int lives);
extern BOOL		HubGameDoor(int door);				// FALSE: it leads out of the main hub
extern BOOL		HubGameBack();						// the same
extern BOOL		HubGameWin(BOOL bKey);				// TRUE: now all of it is done
extern void		HubGameLost(BOOL bClose);
extern void		HubGameFind(HubDoor* pDoor, int nb);	// their states
extern void		HubGameGo(const HubTarget* pLevel);
extern void		HubGamePut(BYTE* pLevel, int size, BOOL bAll, BOOL bSaved, BYTE* pPlace);	// host: the states of the doors, before the others get this level
extern BOOL		HubGetPlace(const BYTE* pPlace, POINT* pCel);
extern void		HubGameTake(HubDoor* pDoor, const POINT* pCel, int nb);	// a saved level: where its doors lead now
extern int		HubFindStart(const std::vector<HubDoor>* pDoor, int from);
extern void		HubForget(BYTE* pLevel, int size, BOOL bLevels);	// the level becomes one of another player
extern void		HubGameWrite(short* pKeep);			// for a saved game (HUBKEEP numbers), like the next one
extern void		HubGameRead(const short* pKeep, int gamer);

extern BOOL		HubIsOn();							// hubplay.cpp, like the next one: the doors of this level lead somewhere
extern BOOL		HubIsHere();						// and it is a hub, not only a level with a way back
extern void		HubState(void (*move)(void* pData, int size, int row, BOOL bCell));	// see solo.h

extern BOOL		HubRenumber(int owner, const int* pNew);	// the doors in the files of its levels, the games that were saved in them, and HubsRenumber
extern BOOL		HubMoveSave(const int* pNew);				// the games that were saved in the hub of another saved game, and HubsMoveSave
extern BOOL		HubChangeDoors(BYTE* pLevel, int size, const int* pNew);	// for a level in the memory
extern void		HubKeptMoves(int owner, const int* pLevel, const int* pSave);	// evcoop.cpp: the one in the host's next lobby
extern void		HubMapDoors(const char* pPath, const int* pNew);	// for one file. NULL: they lead nowhere
extern BOOL		HubSameDoors(const char* pPath, const BYTE* pLevel, int size, const int* pNew);	// evimport.cpp
extern int		HubGetAll(int gamer, int root, std::vector<int>* pLevel);	// hubzip.cpp, like the next one: the numbers of its levels, itself too
extern BOOL		HubExport(const char* pPath, int gamer, int root, const char* pMaker, int* pBad);	// pBad: the level that can't be read, or 0
extern BOOL		HubIsLevel(int owner, int level);	// is it a hub?
extern BOOL		HubReadDoors(int owner, int level, std::vector<HubDoor>* pList, BOOL* pbGoal);
extern void		HubList(int gamer, int owner, int root, std::vector<HubTarget>* pList);
extern int		HubsGetChosen(int gamer);			// evhubs.cpp, like the next one: so many are on the page of its games
extern BOOL		HubsHasAny(int gamer);				// has he made one?
extern void		HubCount(int owner, int root, const HubSave* pSave, int* pDone, int* pAll);

#endif
