// Coop.h
//

#ifndef COOP_H
#define COOP_H

#include "def.h"
#include "link.h"

// Not in the original: up to 8 players in the levels for one player, over the network.
//
// Every computer plays the level by itself, with the usual rules, and moves its own Blupi: so nobody has
// to wait for an answer before he can move. It tells the others where its Blupi is, once per step. They
// see him as he was a moment ago, on his way between two of these places (CoopGetPlace).
//
// The levels of all computers run at the same time. The host has the clock, which is counted in steps of
// the level: CoopStepTime makes the level of each computer a little faster or slower to stay with it. The
// host also decides about the speed and the pause.
//
// The host can choose one level, or the hub of a game. There, all players go through the doors together, as in a
// game for one player: from the hub to the areas, and from there to the levels. Each time, the host sends the
// next level, with the doors that are open in his own save. The levels that they win are kept in it.
//
// The battles of the original (up to 4 players) use all of this too, but their rules are those of the original:
// each player has a team and counted lives, and the last one who is left has won. A player who is out goes back
// to the lobby, and the battle goes on without him. With the host it is the same: he only has to stay in the
// lobby, because the messages of the others go through his computer.
//
// This file and coop.cpp are about the messages, the players and the clock. The screens are in evcoop.cpp,
// what is in the level is in deccoop.cpp, and what the players change in it is in share.h.

#define MAXCOOP			LINK_MAXPEER	// players in a game. The host is number 0
#define COOP_NAME		20				// longest name
#define COOP_TEXT		90				// longest message of the lobby
#define COOP_LIVES		1				// the lives are not counted

enum
{
	COOP_OFF,
	COOP_LOBBY,
	COOP_WAIT,			// the level is there, but not all players have it yet
	COOP_PLAY
};

enum // CoopSetOption, the choices of the host
{
	COOPOPTION_WARP = 1,	// is there a key to go to the others?
	COOPOPTION_CHEAT = 2,	// may all players cheat, or only the host?
	COOPOPTION_DOORS = 4	// this bit and the next two: how many players a door needs, see CoopGetDoorNeed
};

enum // CoopGetEvent
{
	COOPEVENT_NONE,
	COOPEVENT_LOBBY,		// something has changed in the lobby
	COOPEVENT_CHAT,			// player, text
	COOPEVENT_LEVEL,		// a level begins: load it (CoopGetLevel), then call CoopReady
	COOPEVENT_NEXT,			// host, with the hub: a player leaves the level. value = a COOPWAY, number = the door
	COOPEVENT_END,			// the level is over for everybody: value = a COOPEND
	COOPEVENT_OUT,			// in a battle, a player is out: player, value = a COOPOUT
	COOPEVENT_JOIN,			// player
	COOPEVENT_LEAVE,		// player, text = his name
	COOPEVENT_LOST			// the connection has ended: value = a LINKEND
};

enum
{
	COOPEND_WIN,			// a player has reached the goal, or has won the battle
	COOPEND_HOST,			// the host doesn't want to go on
	COOPEND_ALL,			// that was the last level of the game
	COOPEND_NOBODY			// nobody has won the battle
};

enum // CoopOut
{
	COOPOUT_LOST,			// he has no life left, or has fallen out of the level
	COOPOUT_LEFT,			// he has given up
	COOPOUT_WON,			// he was the last one
	COOPOUT_MAX
};

enum // CoopFinish
{
	COOPWAY_GOAL,			// he has reached the goal
	COOPWAY_KEY,			// it was the golden key of an area
	COOPWAY_DOOR			// he has gone through a door
};

#define COOP_HUB	1		// the level with the doors to all areas
#define COOP_BATTLE	200		// the levels of the battles are 201..212
#define NBBATTLE	12
#define NBBATTLE_FIRST	10	// the first game has only 201..210: its files are world101..110, see GetWorldPath

typedef struct
{
	int		event;
	int		player;
	int		value;
	int		number;
	char	text[COOP_TEXT + 1];
}
CoopEvent;

#pragma pack(push, 1)

typedef struct				// a Blupi at the end of a step, as it is sent
{
	int		time;			// number of the step
	short	x, y;
	short	icon;			// -1: he can't be seen
	BYTE	channel;
	BYTE	sec;			// SEC_SHIELD...
	BYTE	flags;
	short	lift;			// the object that carries him (ShareGetId), or -1
	short	liftX, liftY;	// his place on it
	short	validX, validY;	// the last place where he was safe
	BYTE	crate;			// the crates that he pushes (SHARE_GRAB), or 0
	short	crateX;			// how far they are from where he has taken them
}
CoopSample;

typedef struct				// what a player has done in the level, see share.h
{
	int		step;			// when
	BYTE	player;
	BYTE	kind;
	short	id;
	short	type;
	short	x, y;
	short	endX, endY;
	short	value;
}
CoopAction;

#pragma pack(pop)

#define COOPFLAG_FRONT	1	// he is in front of everything
#define COOPFLAG_SAFE	2	// validX, validY can be used
#define COOPFLAG_ENGINE	4	// 4, 8, 16, 32: which engine is heard, see CDecor::CoopSounds

extern BOOL		CoopHost(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle = FALSE);
extern BOOL		CoopJoin(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle = FALSE);
extern void		CoopClose();
extern void		CoopUpdate();
extern BOOL		CoopGetEvent(CoopEvent* pEvent);

extern BOOL		CoopCheckLevel(BYTE* pData, int size);	// makes a level safe that comes from somewhere else
extern void		CoopSetProgress(BOOL bProgress);		// evcoop.cpp
extern BOOL		CoopGetProgress();

extern int		CoopGetState();
extern BOOL		CoopIsOn();				// is there a game with other players?
extern BOOL		CoopIsRunning();		// is it in a level?
extern BOOL		CoopIsPlaying();		// is this player in it? He can already be out of a battle
extern BOOL		CoopIsBattle();
extern BOOL		CoopIsTogether();		// is he in a level for one player, with the others?
extern BOOL		CoopIsHost();

extern int		CoopGetSelf();
extern int		CoopGetNbPlayer();
extern BOOL		CoopIsPlayer(int player);
extern const char*	CoopGetName(int player);
extern int		CoopGetColor(int player);
extern int		CoopGetOwnColor();
extern int		CoopGetPing(int player);

extern void		CoopNextColor();
extern void		CoopChat(const char* pText);
extern int		CoopGetGame();
extern int		CoopGetMission();
extern void		CoopSetMission(int game, int mission);		// host
extern BOOL		CoopGetOption(int option);
extern void		CoopSetOption(int option, BOOL bOn);		// host
extern int		CoopGetDoorNeed();		// how many players must be at a door until all go through it (not more than there are)
extern int		CoopGetDoorChoice();	// what the host has chosen: 1..MAXCOOP, MAXCOOP = all of them
extern void		CoopSetDoorChoice(int nb);
extern BOOL		CoopHasFirstGame();		// do all players have it?
extern int		CoopGetNbBattle(int game);	// how many levels for battles does this game have?
extern BOOL		CoopCanCheat();

extern BOOL		CoopIsHub();			// do they go from level to level, beginning at the hub?
extern BOOL		CoopStart(int mission, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors);	// host
extern BOOL		CoopGetAllDoors();		// has a cheat opened all doors? They stay open in the next level
extern const void*	CoopGetLevel(int* pSize, BOOL* pbOriginal);
extern const BYTE*	CoopGetDoors();
extern void		CoopReady();
extern void		CoopFinish(int way, int number);	// this player has reached the goal, or goes through a door
extern void		CoopStop(int reason = COOPEND_HOST);	// host: back to the lobby

// For the battles.
extern int		CoopGetTeam(int player);		// 0..MAXTEAM - 1. Several players can have the same one
extern BOOL		CoopIsTicked(int player);		// has he said in the lobby that he is ready?
extern void		CoopNextTeam();
extern void		CoopTick();
extern BOOL		CoopIsFighting(int player);		// is he still in the battle?
extern int		CoopGetNbFighter();
extern void		CoopOut(int reason);			// this player is out, or has won

extern int		CoopGetSpeed();
extern void		CoopSetSpeed(int speed);	// host
extern BOOL		CoopGetPause();
extern void		CoopSetPause(BOOL bPause);	// host
extern int		CoopStepTime(int time, BOOL bWhole);
extern void		CoopStepDone(const CoopSample* pSample);
extern BOOL		CoopIsSampleTime();
extern BOOL		CoopGetPlace(int player, CoopSample* pFrom, CoopSample* pTo, double* pPart);

extern int		CoopGetStep();			// steps that the level of this computer has made
extern void		CoopAct(const CoopAction* pAction);		// this player has done something, all the others must know it
extern void		CoopAnswer(int player, const CoopAction* pAction);	// host: only for this player
extern BOOL		CoopGetAction(CoopAction* pAction);		// what the others have done until now
extern BOOL		CoopGetCrate(int player, int serial, int* pOffset, BOOL bLast = FALSE);

#endif
