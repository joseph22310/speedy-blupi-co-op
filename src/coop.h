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
// The battles of the original use all of this too, but their rules are those of the original: each player has a
// team and counted lives, and the last one who is left has won.
//
// Who has no life left is out (bOut): his Blupi isn't in the level any more, but his computer still plays it, so
// that he can look at the others (CoopIsWatching, see watch.h). In the levels for one player, this only happens if
// the host has chosen how many lives they have. When all are out, they have lost the level.
//
// A player can also be away (bAway): he is in the lobby while the others are in the level. In a battle, he has gone
// there himself. The host can do this too, but he must stay in the lobby, because the messages of the others go
// through his computer. Or he has come later, when the level was already running. From the lobby he can go
// to the others (CoopEnter). It takes these messages:
//
// - COOPMSG_ENTER from him: he wants to come in
// - COOPMSG_LEVEL: the level as it was in the beginning, with bJoin. He loads it, but it stands still
// - COOPMSG_READY from him
// - COOPMSG_STATE: how the level is now, at the end of a step of the host (CDecor::JoinSave). It goes on with the
//   next step, and from now on he gets everything that the others do. All see that he isn't away any more
//
// With a cheat, a player can bring back those who are out:
//
// - COOPMSG_REVIVE from him to the host, and from the host to all
// - COOPMSG_BACK from each player who was out, as soon as his Blupi is in the level again, and from the host to all.
//   Version 1.1 doesn't know these messages. Such a player just stays out, for himself and for all the others
//
// In the levels for one player, somebody can also be idle (bIdle): he wants to do something else for a while. Then he is
// out too, but he has kept his lives and all that he had, and comes back when he wants (CDecor::IdleStep). He stays idle
// when they go to another level. All can be idle at the same time: then the level just goes on without a Blupi, and
// it is not lost as long as somebody is idle, because he still has his lives.
//
// - COOPMSG_OUT with COOPOUT_IDLE from him, and from the host to all. Version 1.22 and the older ones don't know this
//   reason, but COOPMSG_LOBBY tells them that he is out. With an older host (no COOPOPTION_IDLE), nobody can do it
// - COOPMSG_BACK from him, and from the host to all
// - COOPMSG_WAKE from a host with version 1.23: he has to come back, because there at least one player must be in the
//   level who is not idle
//
// In the lobby, the host can switch between co-op and battle, and all others come with him (CoopSetBattle):
//
// - COOPMSG_MODE from the host to all. Version 1.23 and the older ones don't know it, so as long as somebody has one of
//   them, the host can't switch. In a battle, those versions also don't know the levels that the host has made himself.
//   They get another number for such a level, and play it like all the others, because the level itself comes with it
//
// This file and coop.cpp are about the messages, the players and the clock. The screens are in evcoop.cpp,
// what is in the level is in deccoop.cpp, and what the players change in it is in share.h.

#define MAXCOOP			LINK_MAXPEER	// players in a game. The host is number 0
#define COOP_NAME		20				// longest name
#define COOP_TEXT		90				// longest message of the lobby
#define CHATTEXT		80				// so many letters can be typed. With the name before it, the older versions show 99 of them
#define COOP_LIVES		1				// what CDecor has as long as the lives are not counted
#define COOP_MAXLIVES	10				// CoopSetLives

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
	COOPOPTION_DOORS = 4,	// this bit and the next two: how many players a door needs, see CoopGetDoorNeed
	COOPOPTION_GOAL = 32,	// do all have to reach the goal? See "Everybody at the goal" in decshare.cpp. Version 1.1 doesn't know it
	COOPOPTION_ONCE = 64,	// is it enough if each one has touched it once? Always, but a host with version 1.2 doesn't know it
	COOPOPTION_IDLE = 128	// can a player be idle? Always, but a host with version 1.22 doesn't know it
};

enum // CoopGetEvent
{
	COOPEVENT_NONE,
	COOPEVENT_LOBBY,		// something has changed in the lobby
	COOPEVENT_CHAT,			// player, text
	COOPEVENT_LEVEL,		// a level begins: load it (CoopGetLevel), then call CoopReady
	COOPEVENT_NEXT,			// host, with the hub: a player leaves the level. value = a COOPWAY, number = the door
	COOPEVENT_END,			// the level is over for everybody: value = a COOPEND
	COOPEVENT_OUT,			// a player is out: player, value = a COOPOUT
	COOPEVENT_JOIN,			// player
	COOPEVENT_LEAVE,		// player, text = his name, value = has the host removed him? Only the host knows it
	COOPEVENT_ENTER,		// a player has come into the level that is already running
	COOPEVENT_STATE,		// this is what he gets for it: take it (CoopTakeState), then call CoopEntered
	COOPEVENT_PREVIEW,		// the level is there that the host has chosen in the lobby: CoopGetPreview
	COOPEVENT_REVIVE,		// a cheat of this player: who is out comes back (CoopComeBack)
	COOPEVENT_BACK,			// player is not idle any more
	COOPEVENT_WAKE,			// this player can't be idle any longer: only from a host with version 1.23
	COOPEVENT_OLD,			// host: player wants to watch the battle, but his version doesn't know its start places
	COOPEVENT_RESULT,		// a level has been won, it ends right after this one: CoopGetResult
	COOPEVENT_MODE,			// the host has switched between co-op and battle: CoopIsBattle
	COOPEVENT_JOINT,		// they build a level together: player, value = a COOPJOINT. See joint.h
	COOPEVENT_LOST			// the connection has ended: value = a LINKEND
};

enum
{
	COOPEND_WIN,			// a player has reached the goal, or has won the battle
	COOPEND_HOST,			// the host doesn't want to go on
	COOPEND_ALL,			// that was the last level of the game
	COOPEND_NOBODY,			// nobody has won the battle
	COOPEND_LOST			// nobody has a life left
};

enum // CoopOut
{
	COOPOUT_LOST,			// he has no life left, or has fallen out of the level
	COOPOUT_LEFT,			// he has given up, or doesn't want to look at the others any more: he goes to the lobby
	COOPOUT_WON,			// he was the last one
	COOPOUT_IDLE,			// he only looks at the others until he wants to come back: see CoopSetIdle
	COOPOUT_MAX
};

enum // CoopFinish
{
	COOPWAY_GOAL,			// he has reached the goal
	COOPWAY_KEY,			// it was the golden key of an area
	COOPWAY_DOOR,			// he has gone through a door
	COOPWAY_LOST			// all have lost: only in COOPEVENT_NEXT
};

enum // COOPEVENT_JOINT
{
	COOPJOINT_BEGIN,		// the host has begun with it
	COOPJOINT_END,			// it's over
	COOPJOINT_OUT,			// it's over, and this player has taken part
	COOPJOINT_HERE,			// this one takes part now
	COOPJOINT_AWAY,			// or he is in the lobby again
	COOPJOINT_OLD			// host: this one can't take part any more, see JointIsLarge
};

#define COOP_HUB	1		// the level with the doors to all areas
#define COOP_BATTLE	200		// the levels of the battles are 201..212
#define NBBATTLE	12
#define NBBATTLE_FIRST	10	// the first game has only 201..210: its files are world101..110, see GetWorldPath
#define COOP_CUSTOM	300		// the levels that the host has made himself are 301..30300
#define NBCUSTOM	30000	// so many can be in a save: in many places the number of a mission has 16 bits
#define TESTCUSTOM	999		// no level has this number: like in the original, the editor keeps the level in this file while it is tried out
#define ISCUSTOM(number)	((number) >= 1 && (number) <= NBCUSTOM && (number) != TESTCUSTOM)
#define NEWCUSTOM	500		// up to version 1.64
#define OLDCUSTOM	20		// original, and up to version 1.41

typedef struct
{
	int		event;
	int		player;
	int		value;
	int		number;
	char	text[COOP_TEXT + 1];
}
CoopEvent;

typedef struct				// how a level was, the best player first
{
	int		mission;
	int		time;			// in seconds, without the pauses
	int		nb;				// players
	struct
	{
		char	name[COOP_NAME + 1];
		int		look;		// see CoopGetLook
		int		nbChest;
		int		nbDied;		// lives that he has lost. -1: his version doesn't tell it
	}
	player[MAXCOOP];
}
CoopResult;

#pragma pack(push, 1)

// A place in a level, in pixels, with only two bytes. A large level goes further than a short: but nobody is that far to the left
// of it or above it, so these numbers stand for the places from 32768 on. FARLEFT is the last one that is really there. With a
// level of the usual size (g_placeDim), it is a usual short.

#define FARLEFT		-1000
#define FARRIGHT	(0x10000+FARLEFT-1)

extern POINT	g_placeDim;		// the size of the level, in cells

inline BOOL PlaceIsFar()		{ return g_placeDim.x > OLDCELX || g_placeDim.y > OLDCELY; }

struct Place16
{
	short	value;

	operator int() const			{ return (value < FARLEFT && PlaceIsFar()) ? value+0x10000 : value; }
	void operator=(int newValue)	{ value = (short)(PlaceIsFar() ? min(max(newValue, FARLEFT), FARRIGHT) : newValue); }
	void operator+=(int more)		{ value = (short)(value+more); }
};

// The same for how far a crate is from where it was (x): there is only one possible place.

inline int PlaceOfCrate(int x, int offset)
{
	if ( PlaceIsFar() && x+offset < FARLEFT )   return x+offset+0x10000;
	if ( PlaceIsFar() && x+offset > FARRIGHT )  return x+offset-0x10000;
	return x+offset;
}

typedef struct				// a Blupi at the end of a step, as it is sent
{
	int		time;			// number of the step
	Place16	x, y;
	short	icon;			// -1: he can't be seen
	BYTE	channel;
	BYTE	sec;			// SEC_SHIELD...
	BYTE	flags;
	short	lift;			// the object that carries him (ShareGetId), or a crate that touches him, or -1
	short	liftX, liftY;	// his place on it
	Place16	validX, validY;	// the last place where he was safe
	BYTE	crate;			// the crates that he pushes (SHARE_GRAB), or 0
	short	crateX;			// how far they are from where he has taken them
	BYTE	lives;			// how many he has left
	BYTE	emote;			// what he shows, or 0: see emote.cpp
	BYTE	emoteTime;		// for how many steps
	BYTE	bodyLeft;		// his body, see CDecor::ShareRect. The right side is like the left one. 0: crates go through him
	BYTE	bodyTop, bodyBottom;
}
CoopSample;

typedef struct				// what a player has done in the level, see share.h
{
	int		step;			// when
	BYTE	player;
	BYTE	kind;
	short	id;
	short	type;
	Place16	x, y;
	Place16	endX, endY;
	short	value;
}
CoopAction;

#pragma pack(pop)

#define LIFT_HEAD		0	// in lift: he stands on the head of the player crateX, and moves no crate. Older versions only use x, y

#define COOPFLAG_FRONT	1	// he is in front of everything
#define COOPFLAG_SAFE	2	// validX, validY can be used
#define COOPFLAG_ENGINE	4	// 4, 8, 16, 32: which engine is heard, see CDecor::CoopSounds
#define COOPFLAG_LEFT	64	// he pushes to the left against a crate of another player: it can't move him to the right
#define COOPFLAG_RIGHT	128

#define COOP_REMOVED	6		// names that CoopGetRemoved knows

extern BOOL		CoopHost(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle = FALSE);
extern BOOL		CoopJoin(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle = FALSE);
extern void		CoopReplay(BOOL bBattle = FALSE);	// a demo or a recording: see replay.h
extern BOOL		CoopIsReplay();
extern void		CoopReplaySpeed(double speed, BOOL bPause);	// how fast it is shown
extern int		CoopPackMoves(BYTE* pBuffer, int step, int nb, const BYTE* pPlayer, const CoopSample* pSample);
extern void		CoopClose();
extern void		CoopUpdate();
extern BOOL		CoopGetEvent(CoopEvent* pEvent);

// The host counts who has taken the chests and who has lost lives, and tells it when a level has been won.

extern void		CoopCountChest(int player);
extern void		CoopDied();				// this player has lost a life
extern const CoopResult* CoopGetResult();

extern BOOL		CoopCheckLevel(BYTE* pData, int size);	// makes a level safe that comes from somewhere else
extern BOOL		CoopCheckDesc(void* pData);				// only its beginning
extern void		CoopSetProgress(BOOL bProgress);		// evcoop.cpp
extern BOOL		CoopGetProgress();

extern int		CoopGetState();
extern BOOL		CoopIsOn();				// is there a game with other players?
extern BOOL		CoopIsRunning();		// is it in a level?
extern BOOL		CoopIsPlaying();		// is this computer in it? The player can be in the lobby while the others play
extern BOOL		CoopIsWatching();		// is it in it, but the player is out and only looks at the others?
extern BOOL		CoopIsLate();			// has he come into this battle after its beginning? Then he has not lost it. Also when it is over
extern BOOL		CoopIsBattle();
extern BOOL		CoopIsTogether();		// is this computer in a level for one player, with the others?
extern BOOL		CoopIsAway();			// do the others play while this player is in the lobby?
extern BOOL		CoopIsFighting(int player);		// is he in the level, and not out?
extern int		CoopGetNbFighter();
extern BOOL		CoopIsHost();

extern int		CoopGetSelf();
extern int		CoopGetNbPlayer();
extern BOOL		CoopIsPlayer(int player);
extern const char*	CoopGetName(int player);
extern int		CoopGetColor(int player);
extern int		CoopGetLook(int player);		// the color that he has in the level: in a battle, that of his team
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
extern int		CoopFindOld();			// host: somebody whose version doesn't know the start places of the teams 5 to 8 or for co-op (LevelTeams), or -1
extern int		CoopFindOldMode();		// host: somebody whose version doesn't know CoopSetBattle, or -1

// For joint.cpp, which has the messages about a level that they build together.
#define COOPMSG_JOINT	34
extern BOOL		CoopHasGame();			// does this player have the first game?
extern int		CoopFindOldJoint();		// host: somebody whose version doesn't know it, or -1
extern int		CoopFindOldLarge();		// host: the same for a level with more than OLDOBJECT objects
extern BOOL		CoopKnowsSwarm();		// does everybody know what comes out of a nest that is destroyed?
extern int		CoopFindOldPaint();		// host: the same for a level with something that is newer than version 1.5 (CustomIsNewFile)
extern int		CoopFindOldNewest();	// host: the same for what is newer than version 1.64 (CustomIsNewestFile)
extern int		CoopFindOldLatest();	// host: the same for what is newer than version 1.72 (CustomIsLatestFile)
extern BOOL		CoopKnowsLatest(int player);	// like the next ones
extern int		CoopFindOldTurned();	// host: the same for what is newer than version 1.73 (CustomIsTurnedFile)
extern BOOL		CoopKnowsTurned(int player);
extern BOOL		CoopKnowsFar(int player);
extern BOOL		CoopKnowsNewest(int player);
extern BOOL		CoopKnowsPaint(int player);
extern BOOL		CoopKnowsLarge(int player);	// does his version know it? A player who isn't the host only knows it of the host and of himself
extern void		CoopSendJoint(int player, const void* pData, int size, BOOL bSure);	// player: only for the host, -1 = all
extern void		CoopSendCopy(int player, const void* pData, int size);	// the same, but always to one of them. See hubcopy.h
extern int		CoopGetBacklog(int player);		// host: so many bytes are still on their way to him
extern void		CoopTellJoint(int what, int player = 0);
extern BOOL		CoopSetBattle(BOOL bBattle);	// host, in the lobby
extern int		CoopGetNbBattle(int game);	// how many levels for battles does this game have?
extern BOOL		CoopCanCheat();
extern int		CoopGetLives();			// how many each player has at the beginning, 0: they are not counted
extern void		CoopSetLives(int nb);	// host, in the lobby
extern BOOL		CoopMayKeep();			// can the others keep the level that the host has made? An older version doesn't tell it: no
extern void		CoopSetKeep(BOOL bKeep);	// host
extern BOOL		CoopReplayMayKeep();	// was it so in the recording that is open? See ReplayOpenLevel
extern BOOL		CoopGetRefill();		// does everybody get at least so many again with this level?
extern BOOL		CoopIsLost();			// does this level begin because nobody had a life left in the last one?
extern int		CoopGetPlayerLives(int player);	// how many he has left, -1 if it's not known

extern void		CoopSetPreview(int mission, const void* pLevel, int size);	// host: a level that the others don't have
extern BOOL		CoopIsSending();	// host: somebody hasn't got the last ones yet
extern const void*	CoopGetPreview(int mission, int* pSize);	// NULL if it hasn't arrived

extern BOOL		CoopIsHub();			// do they go from level to level, beginning at the hub?
extern BOOL		CoopIsOwnHub();			// and it is one of the host, not one of the games: see hubgame.h
extern BOOL		CoopStart(int mission, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors, BOOL bRefill);	// host
extern BOOL		CoopGetAllDoors();		// has a cheat opened all doors? They stay open in the next level
extern const void*	CoopGetLevel(int* pSize, BOOL* pbOriginal);
extern const BYTE*	CoopGetDoors();
extern void		CoopSetSave(int gamer);		// host: the save that a game from the hub is played with, before CoopStart
extern const BYTE*	CoopGetHubDoors(int* pGame, int* pSave);	// for the others: those of the host, and the number of his save. Also after the game. NULL if it doesn't begin at the hub
extern BOOL		CoopStartSaved(int game, int mission, int hub, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors);	// host
extern void		CoopReadySaved(int step, const void* pState, int size);	// instead of CoopReady
extern void		CoopReady();
extern void		CoopFinish(int way, int number);	// this player has reached the goal, or goes through a door
extern void		CoopFinishFor(int player, int way, int number);	// host: the same for a player who has gone idle at this moment
extern void		CoopStop(int reason = COOPEND_HOST);	// host: back to the lobby
extern void		CoopOut(int reason);			// this player is out, or has won a battle
extern void		CoopRevive();			// a cheat: all who are out in this level come back. Not in a battle
extern void		CoopComeBack();			// this player does it
extern BOOL		CoopIsIdle(int player);	// also in the lobby, between two levels
extern void		CoopSetIdle(BOOL bIdle);	// this player is idle from now on, or not any more

// The host can throw somebody out. Then nobody can come back from the same address, until the host allows it or begins
// another game.
extern void		CoopRemove(int player);
extern int		CoopGetNbRemoved();
extern const char*	CoopGetRemoved(int index);	// his name, the last one first. NULL if it is not known
extern void		CoopLetBack();			// all of them may come back

// To come into a level that is already running, see above.
extern BOOL		CoopIsInLevel(int player);	// does he play at the moment? Also for those who are in the lobby
extern BOOL		CoopCanEnter();
extern void		CoopEnter();
extern BOOL		CoopIsEntering();		// is the level there, but not yet what they have done in it?
extern int		CoopGetEntering();		// host: a player who is ready for it, or -1
extern void		CoopSendState(int player, const void* pState, int size);	// host, at the end of a step
extern const void*	CoopTakeState(int* pSize);
extern void		CoopEntered();

// For the battles.
extern int		CoopGetTeam(int player);		// 0..NBTEAM - 1. Several players can have the same one
extern int		CoopGetStartTeam(int player);	// the same when the level has begun, or -1 if he was not there. Not in a battle: see StartChoose
extern void		StartChoose(void* pLevel, const int* pColor, BYTE* pPlace);		// decbattle.cpp
extern BOOL		CoopIsTicked(int player);		// has he said in the lobby that he is ready?
extern void		CoopNextTeam();
extern void		CoopTick();

extern int		CoopGetSpeed();			// SPEEDONE for the usual one, see step.h
extern void		CoopSetSpeed(int speed);	// host
extern BOOL		CoopGetPause();
extern void		CoopSetPause(BOOL bPause);	// host
extern int		CoopStepTime(int time, BOOL bWhole);
extern void		CoopStepDone(const CoopSample* pSample);
extern void		CoopStepPart();
extern BOOL		CoopIsSampleTime();
extern BOOL		CoopGetPlace(int player, CoopSample* pFrom, CoopSample* pTo, double* pPart, BOOL bHidden = FALSE);

extern int		CoopGetStep();			// steps that the level of this computer has made
extern void		CoopAct(const CoopAction* pAction);		// this player has done something, all the others must know it
extern void		CoopKeep(const CoopAction* pAction);	// nobody else has to know it, it is only for the recording
extern void		CoopAnswer(int player, const CoopAction* pAction);	// host: only for this player
extern BOOL		CoopGetAction(CoopAction* pAction);		// what the others have done until now
extern BOOL		CoopIsComing(int kind, int id);			// after CoopGetAction: what waits until it is time for it
extern BOOL		CoopGetCrate(int player, int serial, int* pOffset, BOOL bLast = FALSE);
extern BOOL		CoopGetLast(int player, int before, CoopSample* pSample);

#endif
