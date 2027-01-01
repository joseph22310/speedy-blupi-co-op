// Coop.cpp
//

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "chestdoor.h"
#include "coop.h"
#include "coopsave.h"
#include "decor.h"
#include "deccustom.h"
#include "emote.h"
#include "game.h"
#include "hubcopy.h"
#include "joint.h"
#include "misc.h"
#include "network.h"
#include "record.h"
#include "replay.h"
#include "share.h"
#include "step.h"
#include "watch.h"

#define MAXSAMPLE		32		// places of a player that are kept
#define NBSEND			3		// places in a message: the last ones are sent again, because a message may get lost
#define DELAYSEND		25		// time between two messages of the host, in milliseconds
#define DELAYREADY		20000	// the level begins without those who need more time to load it
#define DELAYHELLO		10000	// time to say hello
#define MAXEVENT		32
#define MAXSPEED		32
#define MAXACTION		1000	// actions in a message
#define MAXWAIT			100000	// actions that wait for their time
#define MAXFUTURE		1000	// steps that an action can wait at most

// The messages.

enum
{
	COOPMSG_HELLO = 1,		// player: his name
	COOPMSG_COLOR,			// player: another color, please
	COOPMSG_CHAT,			// to the host, who sends it to everybody
	COOPMSG_READY,			// player: has loaded the level
	COOPMSG_FINISH,			// player: has reached the goal, or goes through a door
	COOPMSG_ACTION,			// player: what he has done in the level
	COOPMSG_TEAM,			// player: another team, please
	COOPMSG_TICK,			// player: he is ready, or not
	COOPMSG_ENTER,			// player: he wants to come into the level that is running
	COOPMSG_DIED,			// player: he has lost a life. Without one, when he begins: his version tells it
	COOPMSG_LOBBY = 20,		// host: all about the lobby
	COOPMSG_LEVEL,			// host: a level, everybody must load it
	COOPMSG_GO,				// host: everybody has it, it begins
	COOPMSG_CLOCK,			// host: another speed, pause or end of a pause
	COOPMSG_END,			// host: the level is over
	COOPMSG_ACTIONS,		// host: what the others have done in the level
	COOPMSG_OUT,			// player: he is out. The host tells it to everybody
	COOPMSG_STATE,			// host: how the level is now, only for a player who comes in
	COOPMSG_PREVIEW,		// host: the level that is chosen in the lobby, if the others don't have it
	COOPMSG_REVIVE,			// player: all who are out may come back. The host tells it to everybody
	COOPMSG_BACK,			// player: he is not out any more. The host tells it to everybody
	COOPMSG_WAKE,			// host with version 1.23: this player can't be idle any longer
	COOPMSG_RESULT,			// host: how the level was, right before its end
	COOPMSG_MODE,			// host: it's a battle from now on, or it isn't any more. In the lobby
							// 34 is COOPMSG_JOINT, see joint.h, and 35 is COOPMSG_COPY, see hubcopy.h
	COOPMSG_MOVE = 40,		// player: his Blupi (fast)
	COOPMSG_MOVES			// host: the Blupis of all the others (fast)
};

#pragma pack(push, 1)

typedef struct
{
	BYTE	type;
	BYTE	color;
	BYTE	bFirstGame;
	char	name[COOP_NAME + 1];	// the last byte is what his version knows: the older ones ignore it
}
MsgHello;

#define HELLO_TEAMS		1			// LevelTeams
#define HELLO_NEWEST	2			// what is newer than version 1.64, see CustomIsNewestFile
#define HELLO_STARTS	4			// LevelTeams::coop
#define HELLO_MODE		8			// COOPMSG_MODE, and the levels that the host has made himself in a battle
#define HELLO_JOINT		16			// COOPMSG_JOINT
#define HELLO_PAINT		32			// what is newer than version 1.5, see CustomIsNewFile
#define HELLO_LARGE		64			// levels with more than OLDOBJECT objects, with the items of custom.h, and more than OLDCUSTOM own ones

#define HELLO_SWARM		128			// what comes out of a nest that is destroyed
#define HELLO_LATEST	512			// what is newer than version 1.72, see CustomIsLatestFile. It is told together with the color:
#define HELLOCOLOR_LATEST	8		// the older versions ignore this bit (MAXCOLOR)
#define HELLO_TURNED	1024		// what is newer than version 1.73, see CustomIsTurnedFile. The host tells it in the same way
#define HELLOCOLOR_TURNED	16
#define HELLO_FAR		2048		// what is newer than version 1.74, see CustomIsFarObject. It is told in the same way too
#define HELLOCOLOR_FAR	32
#define HELLO_TOLD		256			// only for the host, not in the message: it has been told that he can't watch, see Enter

typedef struct
{
	BYTE	type;
	BYTE	value;				// the number of the level, or if he is ready
}
MsgByte;

typedef struct
{
	BYTE	type;
	BYTE	level;
	BYTE	way;				// COOPWAY
	BYTE	number;				// of the door
}
MsgFinish;

typedef struct					// with this type too, for a door in a hub of the host: all know it who are in it
{
	MsgFinish	finish;
	WORD		door;
}
MsgFinishHub;

typedef struct
{
	BYTE	type;
	BYTE	player;
	char	text[COOP_TEXT + 1];
}
MsgChat;

typedef struct
{
	BYTE	type;
	BYTE	game;
	short	mission;
	BYTE	options;
	BYTE	lives;
	BYTE	bRunning;			// are they in a level?
	struct
	{
		BYTE	bPresent;		// and LOBBY_KEEP, LOBBY_LARGE for the host. An older version doesn't mind: he is always there
		BYTE	color;
		BYTE	bFirstGame;
		BYTE	team;			// the next two are for the battles
		BYTE	bTick;
		BYTE	bOut;			// and LOBBY_IDLE
		BYTE	bAway;
		char	name[COOP_NAME + 1];
	}
	player[MAXCOOP];
}
MsgLobby;

#define LOBBY_IDLE		2
#define LOBBY_KEEP		2
#define LOBBY_LARGE		8			// his version knows HELLO_LARGE (4: see there)
#define LOBBY_SWARM		16			// all know HELLO_SWARM
#define LOBBY_PAINT		32			// his version knows HELLO_PAINT
#define LOBBY_NEWEST	64			// his version knows HELLO_NEWEST
#define LOBBY_LATEST	128			// and HELLO_LATEST

typedef struct
{
	int		step;
	WORD	part;				// of the step, 0..STEPONE - 1
	BYTE	speed;
	BYTE	bPause;
}
Clock;

typedef struct
{
	BYTE	type;
	BYTE	level;				// number of the level: all messages about an older one are ignored
	BYTE	game;
	short	mission;
	BYTE	options;
	BYTE	bOriginal;			// is it as it comes with the game?
	BYTE	hub;				// do they go from level to level? Then it's the number of the save of the host, otherwise 0
	BYTE	bAllDoors;			// see CoopGetAllDoors
	BYTE	lives;
	BYTE	bRefill;			// see CoopGetRefill
	BYTE	bLost;				// see CoopIsLost
	BYTE	bJoin;				// it is already running: a COOPMSG_STATE comes behind it
	BYTE	speed;
	BYTE	team[MAXCOOP];		// see CoopGetStartTeam
	BYTE	doors[200];
	int		size;				// the level comes behind
}
MsgLevel;

typedef struct
{
	BYTE	type;
	BYTE	level;
	Clock	clock;
}
MsgClock;

typedef struct
{
	BYTE	type;
	BYTE	level;
	BYTE	reason;
	BYTE	player;
}
MsgEnd;

typedef struct
{
	BYTE	type;
	BYTE	level;
	BYTE	nb;					// 0 or 1
}
MsgDied;

#define RESULT_NONE		255		// nbChest: he wasn't in the level. nbDied: nobody knows it

typedef struct
{
	BYTE	type;
	BYTE	level;
	short	mission;
	WORD	time;				// in seconds
	struct
	{
		BYTE	nbChest;
		BYTE	nbDied;
	}
	player[MAXCOOP];
}
MsgResult;

typedef struct
{
	BYTE	type;
	BYTE	level;
	BYTE	reason;				// COOPOUT
	BYTE	player;
}
MsgOut;

typedef struct
{
	BYTE	type;
	BYTE	level;
	int		step;				// that the level has made
	Clock	clock;
	int		size;				// then what CDecor::JoinSave has written
}
MsgState;

typedef struct
{
	BYTE	type;
	short	mission;
	int		size;				// the level comes behind
}
MsgPreview;

typedef struct
{
	BYTE	type;
	BYTE	level;
	WORD	nb;					// then the actions
}
MsgAction;

typedef struct
{
	BYTE	type;
	BYTE	level;
	BYTE	nb;					// then the places, the oldest first
}
MsgMove;

typedef struct
{
	BYTE	type;
	BYTE	level;
	Clock	clock;
	BYTE	nbPlayer;			// then, for each player, a MsgMoves2 and his places
}
MsgMoves;

typedef struct
{
	BYTE	player;
	BYTE	nb;
}
MsgMoves2;

#pragma pack(pop)

typedef struct
{
	BOOL		bPresent;
	BOOL		bFirstGame;
	int			know;				// host: HELLO_TEAMS
	BOOL		bLevel;				// does he have to load the level that begins?
	BOOL		bReady;
	int			color;
	int			team;
	BOOL		bTick;				// has he said in the lobby that he is ready?
	BOOL		bOut;				// his Blupi isn't in the level any more
	BOOL		bAway;				// he is in the lobby, and not in the level
	BOOL		bIdle;				// he doesn't want to play at the moment: in a level, he is out then
	BOOL		bJoin;				// host: he comes in, but doesn't have the state of the level yet
	BOOL		bPush;				// host: a game that stands still has made a step for him
	BOOL		bRevive;			// host: he may come back
	char		name[COOP_NAME + 1];
	CoopSample	sample[MAXSAMPLE];	// the oldest first
	int			nbSample;
	BOOL		bNew;				// not yet sent to the others
	double		late;				// how old his newest place is when it arrives, in steps
	double		delay;				// how long ago he is shown, in steps
}
Player;

static CLink*		g_pLink = NULL;
static BOOL			g_bReplay = FALSE;	// a demo: everything comes from a recording, see replay.h
static int			g_state = COOP_OFF;
static BOOL			g_bHost = FALSE;
static BOOL			g_bBattle = FALSE;
static int			g_self = 0;
static Player		g_player[MAXCOOP+1];	// the last one is who looks at a demo
static int			g_game = GAME_SECOND;
static int			g_mission = 0;
static int			g_options = 0;

static BYTE			g_level = 0;		// number of the level that is played
POINT				g_placeDim = POINT(OLDCELX, OLDCELY);
static BYTE*		g_pLevelData = NULL;
static BYTE*		g_pLevelPacked = NULL;	// the same as it is sent and recorded: only a large level has another form there (LevelPack)
static int			g_levelPacked;
static int			g_levelSize = 0;
static BOOL			g_bLevelOriginal = FALSE;
static BYTE			g_doors[200];
static double		g_timeLevel;		// when the host has sent it
static BOOL			g_bFinish;			// this player has already said that he is at the goal
static BOOL			g_bHub = FALSE;		// do they go from level to level?
static int			g_hubMission = COOP_HUB;	// host: where they have begun
static int			g_hubSave = 1;		// the save of the host for this
static BOOL			g_bHubDoors = FALSE;	// player: has g_doors come with such a level?
static int			g_hubGame;				// for which game. In the lobby, the host can choose the other one
static BOOL			g_bAllDoors = FALSE;
static BOOL			g_bNext;			// host: somebody has left this level, the next one comes
static int			g_battleWinner;		// host: who has won, or -1
static int			g_lives = 0;		// of each player, or 0
static BOOL			g_bRefill = FALSE;
static BOOL			g_bAllOut = FALSE;	// host: this level is lost, the next one comes
static BOOL			g_bLost = FALSE;	// it was the one before this level
static BOOL			g_bLate = FALSE;	// see CoopIsLate
static BOOL			g_bHostRuns = FALSE;	// player: the others are in a level

static BOOL			g_bEntering = FALSE;	// this player waits for the state of the level
static BYTE*		g_pState = NULL;		// it is there. Nothing more is taken from the connection until CoopEntered
static int			g_stateSize = 0;
static MsgState		g_stateHead;
static double		g_stateTime;

static BYTE*		g_pPreview = NULL;
static BYTE*		g_pPreviewPacked = NULL;
static int			g_previewPacked;
static int			g_previewSize = 0;
static int			g_previewMission = 0;

static double		g_clock;			// the clock of the host, in steps
static double		g_clockTime;		// when it was right, in milliseconds
static BOOL			g_bClock;			// is it known?
static double		g_speed = 1;		// steps in the time of one step: 1, 1.5, 2 or 3
static BOOL			g_bPause = FALSE;
static int			g_step;				// steps that the level of this computer has made
static int			g_part;				// and how much of the next one
static double		g_timeSend;
static double		g_timeHello[MAXCOOP];	// host: when this computer was connected, 0 after it has said hello
static BOOL			g_bHelloBattle[MAXCOOP];	// host: what the game was at that time
static double		g_timeDelay;
static BOOL			g_bRemoved[MAXCOOP];	// host: he has thrown him out
static char			g_removed[COOP_REMOVED][COOP_NAME+1];	// their names, the last one first
static int			g_nbRemoved = 0;

static CoopEvent	g_event[MAXEVENT];

static int			g_nbChest[MAXCOOP+1];		// in this level, but only the host always knows it. -1: he isn't in it. The last one is like in g_player
static int			g_nbDied[MAXCOOP+1];		// -1: nobody knows it
static double		g_played;					// how long it goes on already, in ms
static BOOL			g_bWon;						// with the hub, somebody has reached the goal
static CoopResult	g_result;
static int			g_nbEvent = 0;

static CoopAction	g_out[MAXCOOP][MAXACTION];	// what has to be sent. A player only sends to the host
static int			g_nbOut[MAXCOOP];
static BYTE			g_startTeam[MAXCOOP];	// or NBTEAM. In co-op, the start places: see StartChoose
static CoopAction*	g_pWait = NULL;		// what has arrived, until it is shown
static int			g_nbWait = 0;
static int			g_maxWait = 0;
static int			g_waitFrom = 0;			// how far CoopGetAction has looked at them
static int			g_waitKept = 0;			// how many of those have to wait longer


static double GetTime()
{
	static LARGE_INTEGER	frequency = { 0 };
	LARGE_INTEGER			counter;

	if ( g_bReplay )  return (g_step + (double)g_part/STEPONE)*50;	// the clock of the level
	if ( frequency.QuadPart == 0 )  QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&counter);
	return counter.QuadPart * 1000.0 / frequency.QuadPart;
}

// A demo has nobody to send something to.

static BOOL LinkSend(int peer, const void* pData, int size, BOOL bSure)
{
	return g_bReplay || g_pLink->Send(peer, pData, size, bSure);
}

static int LinkGetPing(int peer)
{
	return g_bReplay ? -1 : g_pLink->GetPing(peer);
}

static void CopyText(char* pDst, const char* pSrc, int max)
{
	int		i;

	for ( i=0 ; i<max && pSrc[i] != 0 ; i++ )
	{
		pDst[i] = ((BYTE)pSrc[i] < ' ') ? ' ' : pSrc[i];
	}
	pDst[i] = 0;
}

static BOOL IsNeeded(int event)
{
	return event == COOPEVENT_LEVEL || event == COOPEVENT_NEXT || event == COOPEVENT_END || event == COOPEVENT_LOST ||
		   event == COOPEVENT_STATE || event == COOPEVENT_REVIVE || event == COOPEVENT_WAKE || event == COOPEVENT_RESULT || event == COOPEVENT_MODE ||
		   event == COOPEVENT_JOINT;
}

static void PushEvent(int event, int player = 0, int value = 0, const char* pText = "", int number = 0)
{
	CoopEvent*	pEvent;
	int			i;

	// The lobby is only looked at once, however many things have changed.
	if ( event == COOPEVENT_LOBBY && g_nbEvent > 0 && g_event[g_nbEvent-1].event == event )  return;

	// Too many while the window could not look at them: the oldest text is lost, but not the beginning or
	// the end of a level.
	if ( g_nbEvent == MAXEVENT )
	{
		for ( i=0 ; i<MAXEVENT-1 && IsNeeded(g_event[i].event) ; i++ );
		memmove(&g_event[i], &g_event[i+1], (MAXEVENT-1-i)*sizeof(CoopEvent));
		g_nbEvent --;
	}
	pEvent = &g_event[g_nbEvent++];
	pEvent->event  = event;
	pEvent->player = player;
	pEvent->value  = value;
	pEvent->number = number;
	CopyText(pEvent->text, pText, COOP_TEXT);
}

BOOL CoopGetEvent(CoopEvent* pEvent)
{
	if ( g_nbEvent == 0 )  return FALSE;

	*pEvent = g_event[0];
	g_nbEvent --;
	memmove(&g_event[0], &g_event[1], g_nbEvent*sizeof(CoopEvent));
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Players and lobby

static void ClearPlayer(int player)
{
	ZeroMemory(&g_player[player], sizeof(Player));
	g_nbChest[player] = g_nbDied[player] = -1;
}

static int FindColor(int color, int player)
{
	int		i, j, c;

	for ( i=0 ; i<MAXCOLOR ; i++ )
	{
		c = (color+i)%MAXCOLOR;
		for ( j=0 ; j<MAXCOOP ; j++ )
		{
			if ( j != player && g_player[j].bPresent && g_player[j].color == c )  break;
		}
		if ( j == MAXCOOP )  return c;
	}
	return color;
}

static void AddPlayer(int player, const char* pName, int color, BOOL bFirstGame)
{
	ClearPlayer(player);
	g_player[player].bPresent   = TRUE;
	g_player[player].bFirstGame = bFirstGame;
	g_player[player].color      = FindColor(color%MAXCOLOR, player);
	g_player[player].team       = player%NBTEAM;
	g_player[player].bOut       = g_player[player].bAway = CoopIsRunning();	// this level has begun without him
	CopyText(g_player[player].name, pName, COOP_NAME);
}

// The host tells everything about the lobby after each change (SendLobbyNow).

static BOOL		g_bSendLobby = FALSE;
static BOOL		g_bKeep = FALSE;		// see CoopMayKeep
static BOOL			g_bHostLarge = FALSE;	// see LOBBY_LARGE
static BOOL			g_bAllSwarm = FALSE;	// see LOBBY_SWARM
static BOOL			g_bHostPaint = FALSE;	// see LOBBY_PAINT
static BOOL			g_bHostNewest = FALSE;	// see LOBBY_NEWEST
static BOOL			g_bHostLatest = FALSE;	// see LOBBY_LATEST
static BOOL			g_bHostTurned = FALSE;	// see HELLOCOLOR_TURNED
static BOOL			g_bHostFar = FALSE;		// see HELLOCOLOR_FAR

static void CheckGame()
{
	if ( !g_bHost || g_state != COOP_LOBBY || g_game != GAME_FIRST || CoopHasFirstGame() )  return;
	if ( g_mission > COOP_CUSTOM )  return;		// CEvent::CustomCheck tells it when the host wants to begin
	g_game    = GAME_SECOND;	// somebody doesn't have the pictures of the first game
	if ( !g_bBattle )  g_mission = (g_mission == COOP_HUB) ? COOP_HUB : 10;
}

static void SendLobby()
{
	PushEvent(COOPEVENT_LOBBY);
	g_bSendLobby = g_bHost;
}

// An older version would ignore everything about a level of the host in a battle. It gets the number of another one.

static int GetMissionFor(int player)
{
	if ( g_bBattle && g_mission > COOP_CUSTOM && !(g_player[player].know & HELLO_MODE) )  return COOP_BATTLE+1;
	if ( g_mission > COOP_CUSTOM+OLDCUSTOM && !(g_player[player].know & HELLO_LARGE) )  return COOP_CUSTOM+OLDCUSTOM; // he doesn't know this number
	if ( g_mission > COOP_CUSTOM+NEWCUSTOM && !(g_player[player].know & HELLO_NEWEST) )  return COOP_CUSTOM+NEWCUSTOM;
	return g_mission;
}

static void FillLobby(MsgLobby* pMsg)
{
	int		i;

	ZeroMemory(pMsg, sizeof(MsgLobby));
	pMsg->type    = COOPMSG_LOBBY;
	pMsg->game    = g_game;
	pMsg->mission = g_mission;
	pMsg->options = g_options;
	pMsg->lives   = g_lives;
	pMsg->bRunning = CoopIsRunning();
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		pMsg->player[i].bPresent   = g_player[i].bPresent != FALSE;
		if ( i == 0 && g_bKeep )  pMsg->player[i].bPresent |= LOBBY_KEEP;
		if ( i == 0 )             pMsg->player[i].bPresent |= LOBBY_LARGE|LOBBY_PAINT|LOBBY_NEWEST|LOBBY_LATEST;
		if ( i == 0 && CoopKnowsSwarm() )  pMsg->player[i].bPresent |= LOBBY_SWARM;
		pMsg->player[i].color      = g_player[i].color;
		if ( i == 0 )             pMsg->player[i].color |= HELLOCOLOR_TURNED|HELLOCOLOR_FAR;
		pMsg->player[i].bFirstGame = g_player[i].bFirstGame != FALSE;
		pMsg->player[i].team       = g_player[i].team;
		pMsg->player[i].bTick      = g_player[i].bTick != FALSE;
		pMsg->player[i].bOut       = (g_player[i].bOut != FALSE) + (g_player[i].bIdle ? LOBBY_IDLE : 0);
		pMsg->player[i].bAway      = g_player[i].bAway != FALSE;
		strcpy(pMsg->player[i].name, g_player[i].name);
	}
}

// Only once for everything that has arrived at the same time.

static void RecordLobby(int step);

static void SendLobbyNow()
{
	MsgLobby	msg;
	int			i;

	if ( !g_bSendLobby )  return;
	g_bSendLobby = FALSE;

	FillLobby(&msg);
	RecordLobby(g_step);
	// Only to those who have said hello: the others would not know who they are.
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( !g_player[i].bPresent )  continue;
		msg.mission = GetMissionFor(i);
		LinkSend(i, &msg, sizeof(msg), TRUE);
	}
}

/////////////////////////////////////////////////////////////////////////////
// This game is recorded, see record.h. What the host has told this computer, or this one the others, is put there as it
// would come to somebody who only looks at them. In a recording, the number of the level always is 1.

static void RecordLobby(int step)
{
	MsgLobby	msg;
	int			i;

	if ( g_bReplay || g_state != COOP_PLAY )  return;
	FillLobby(&msg);
	RecordMessage(&msg, sizeof(msg), step);
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !g_player[i].bAway )  RecordPlayer(i, g_player[i].name, CoopGetLook(i));
	}
}

// What these messages tell has happened when the others were where they are shown now.

static void RecordOut(const void* pData, int size)
{
	BYTE	data[max(sizeof(MsgOut), sizeof(MsgChat))];
	MsgOut*	pOut = (MsgOut*)data;
	int		i, step = g_step;

	if ( g_bReplay || g_state != COOP_PLAY || size > sizeof(data) )  return;
	memcpy(data, pData, size);
	switch ( data[0] )
	{
		case COOPMSG_CHAT:
			break;

		case COOPMSG_OUT:
		case COOPMSG_BACK:
		case COOPMSG_REVIVE:
			pOut->level = 1;
			if ( data[0] != COOPMSG_REVIVE && pOut->player < MAXCOOP && pOut->player != g_self )  step -= (int)g_player[pOut->player].delay;
			if ( data[0] == COOPMSG_BACK )  step -= RECORDLEAD;	// he must be there before his first place, see RecordSample
			if ( data[0] != COOPMSG_REVIVE || pOut->player != g_self )  break;
			for ( i=0 ; i<MAXCOOP ; i++ )
			{
				if ( g_player[i].bPresent && g_player[i].bOut && !g_player[i].bAway && !g_player[i].bIdle )  RecordCount(STAT_REVIVED);
			}
			break;

		default:
			return;
	}
	RecordMessage(data, size, max(step, 0));
}

// The level begins for this player. If the others are already in it, it begins as they have changed it until then.

static void FillLevel(MsgLevel* pMsg);
static BOOL IsArea(int mission);

static void RecordLevel(const MsgState* pState)
{
	MsgByte		go = { COOPMSG_GO, 1 };
	MsgState	state;
	MsgLevel	msg;
	BYTE*		pBuffer;
	BOOL		bArea = (!g_bBattle && IsArea(g_mission));	// only doors

	if ( g_bReplay )  return;
	RecordBegin(g_pLevelPacked, g_levelPacked, g_bBattle, g_game, g_mission, bArea, g_step, g_self);
	if ( !bArea && !(g_bBattle && pState != NULL) )  RecordCount(g_bBattle ? STAT_BATTLES : STAT_LEVELS);	// not a battle that he only looks at
	RecordLobby(-1);
	FillLevel(&msg);
	msg.level = 1;
	msg.size  = 0;		// it is there for itself
	msg.bLost = FALSE;
	msg.bJoin = (pState != NULL);
	RecordMessage(&msg, sizeof(msg), -1);
	if ( pState == NULL )
	{
		RecordMessage(&go, sizeof(go), -1);
		RecordView(g_self, TRUE);
		return;
	}
	pBuffer = (BYTE*)malloc(sizeof(state)+g_stateSize);
	if ( pBuffer == NULL )  return;
	state = *pState;
	state.level = 1;
	state.clock.bPause = FALSE;
	memcpy(pBuffer, &state, sizeof(state));
	memcpy(pBuffer+sizeof(state), g_pState, g_stateSize);
	RecordMessage(pBuffer, sizeof(state)+g_stateSize, -1);
	free(pBuffer);
	RecordView(g_self, TRUE);
	RecordLobby(g_step);	// who is out
}

static void Reset(CLink* pLink, BOOL bBattle)
{
	int		i;

	JointClose();
	g_pLink   = pLink;
	g_bReplay = FALSE;
	g_bBattle = bBattle;
	g_state   = COOP_OFF;
	g_nbEvent = 0;
	g_options = 0;
	g_game    = GAME_SECOND;
	g_mission = 0;
	g_speed   = 1;
	g_bPause  = FALSE;
	g_bClock  = FALSE;
	g_bHub    = FALSE;
	g_hubSave = 1;
	g_bHubDoors = FALSE;
	g_lives   = 0;
	g_bHostRuns = FALSE;
	g_bSendLobby = FALSE;
	g_bKeep   = FALSE;
	g_nbRemoved = 0;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		ClearPlayer(i);
		g_timeHello[i] = 0;
		g_bRemoved[i] = FALSE;
	}
}

// The connection is already there in both cases, see CNetwork.

BOOL CoopHost(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle)
{
	Reset(pLink, bBattle);
	g_bHost = TRUE;
	g_self  = 0;
	g_state = COOP_LOBBY;
	AddPlayer(0, pName, color, bFirstGame);
	SendLobby();
	return TRUE;
}

BOOL CoopJoin(CLink* pLink, const char* pName, int color, BOOL bFirstGame, BOOL bBattle)
{
	MsgHello	msg;

	Reset(pLink, bBattle);
	g_bHost = FALSE;
	g_self  = pLink->GetSelf();
	if ( g_self < 1 || g_self >= MAXCOOP )  return FALSE;
	g_state = COOP_LOBBY;

	ZeroMemory(&msg, sizeof(msg));
	msg.type       = COOPMSG_HELLO;
	msg.color      = (color % MAXCOLOR) | HELLOCOLOR_LATEST|HELLOCOLOR_TURNED|HELLOCOLOR_FAR;
	msg.bFirstGame = bFirstGame != FALSE;
	CopyText(msg.name, pName, COOP_NAME);
	msg.name[COOP_NAME] = HELLO_TEAMS|HELLO_STARTS|HELLO_MODE|HELLO_JOINT|HELLO_LARGE|HELLO_SWARM|HELLO_PAINT|HELLO_NEWEST;
	return pLink->Send(0, &msg, sizeof(msg), TRUE);
}

// The demo that ReplayOpen has opened: this computer is somebody who has no Blupi, and only looks at the others.

void CoopReplay(BOOL bBattle)
{
	Reset(NULL, bBattle);
	g_bReplay = TRUE;
	g_bHost   = FALSE;
	g_self    = MAXCOOP;
	g_step    = g_part = 0;
	ClearPlayer(g_self);
	g_player[g_self].bPresent = g_player[g_self].bOut = TRUE;
	g_state   = COOP_LOBBY;
}

BOOL CoopIsReplay()
{
	return g_state != COOP_OFF && g_bReplay;
}

void CoopReplaySpeed(double speed, BOOL bPause)
{
	if ( !CoopIsReplay() )  return;
	g_speed  = speed;
	g_bPause = bPause;
}

static void FreeActions()
{
	if ( g_pWait != NULL )  free(g_pWait);
	g_pWait = NULL;
	g_nbWait = g_maxWait = 0;
	g_waitFrom = g_waitKept = 0;
	ZeroMemory(g_nbOut, sizeof(g_nbOut));
}

static void FreeLevel()
{
	free(g_pLevelData);
	free(g_pLevelPacked);
	g_pLevelData = g_pLevelPacked = NULL;
	g_levelSize  = 0;
}

static void FreeState()
{
	if ( g_pState != NULL )  free(g_pState);
	g_pState    = NULL;
	g_stateSize = 0;
	g_bEntering = FALSE;
}

static void FreePreview()
{
	free(g_pPreview);
	free(g_pPreviewPacked);
	g_pPreview = g_pPreviewPacked = NULL;
	g_previewSize = g_previewMission = 0;
}

static BOOL KeepPreview(int mission, const void* pLevel, int size);

void CoopClose()
{
	if ( g_state == COOP_OFF )  return;

	if ( !g_bReplay )  RecordClose();
	JointClose();
	if ( !g_bReplay )  HubCopyClose();
	g_state = COOP_OFF;
	if ( !g_bReplay )  g_pLink->Close();
	g_bReplay = FALSE;
	g_nbEvent = 0;
	FreeLevel();
	FreeState();
	FreePreview();
	FreeActions();
}

int CoopGetState()
{
	return g_state;
}

BOOL CoopIsOn()
{
	return g_state != COOP_OFF;
}

BOOL CoopIsRunning()
{
	return g_state == COOP_WAIT || g_state == COOP_PLAY;
}

BOOL CoopIsPlaying()
{
	return CoopIsRunning() && !g_player[g_self].bAway;
}

BOOL CoopIsWatching()
{
	return CoopIsPlaying() && g_player[g_self].bOut;
}

BOOL CoopIsLate()
{
	return g_bLate;
}

BOOL CoopIsAway()
{
	return g_state != COOP_OFF && ((CoopIsRunning() && g_player[g_self].bAway) || (g_state == COOP_LOBBY && !g_bHost && g_bHostRuns));
}

BOOL CoopIsBattle()
{
	return g_state != COOP_OFF && g_bBattle;
}

BOOL CoopIsTogether()
{
	return CoopIsPlaying() && !g_bBattle;
}

BOOL CoopIsHost()
{
	return g_state != COOP_OFF && g_bHost;
}

int CoopGetSelf()
{
	return g_self;
}

BOOL CoopIsPlayer(int player)
{
	return g_state != COOP_OFF && player >= 0 && player < MAXCOOP && g_player[player].bPresent;
}

int CoopGetNbPlayer()
{
	int		i, nb = 0;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( CoopIsPlayer(i) )  nb ++;
	}
	return nb;
}

const char* CoopGetName(int player)
{
	return (player >= 0 && player < MAXCOOP) ? g_player[player].name : "";
}

int CoopGetColor(int player)
{
	return (player >= 0 && player < MAXCOOP) ? g_player[player].color : 0;
}

int CoopGetLook(int player)
{
	return CoopIsBattle() ? CoopGetTeam(player) : CoopGetColor(player);
}

int CoopGetOwnColor()
{
	return CoopGetColor(g_self);
}

// The host knows it for everybody, the others only for him.

int CoopGetPing(int player)
{
	if ( g_state == COOP_OFF || player == g_self )  return -1;
	return (!g_bReplay && g_pLink->IsPeer(player)) ? LinkGetPing(player) : -1;
}

// Each color is only for one player. The host decides who gets it.

static void ChangeColor(int player)
{
	if ( g_state != COOP_LOBBY && !g_player[player].bAway )  return;	// all know him with this one now
	g_player[player].color = FindColor((g_player[player].color+1)%MAXCOLOR, player);
	SendLobby();
}

void CoopNextColor()
{
	MsgByte		msg = { COOPMSG_COLOR, 0 };

	if ( g_state != COOP_LOBBY )  return;
	if ( g_bHost )  ChangeColor(0);
	else            LinkSend(0, &msg, sizeof(msg), TRUE);
}

int CoopGetTeam(int player)
{
	return (player >= 0 && player < MAXCOOP) ? g_player[player].team : 0;
}

// The teams when the level has begun, also for who comes in later: the places of the teams and the colors of their
// bombs depend on them (see decbattle.cpp), and must be the same for all. In the other levels, it is the start place of
// this player (StartChoose), or -1.

int CoopGetStartTeam(int player)
{
	if ( player < 0 || player >= MAXCOOP || g_startTeam[player] >= NBTEAM )  return -1;
	return g_startTeam[player];
}

BOOL CoopIsTicked(int player)
{
	return CoopIsPlayer(player) && g_player[player].bTick;
}

// Who has gone away from the battle can already get ready for the next one.

static BOOL IsInLobby(int player)
{
	return g_bBattle && (g_state == COOP_LOBBY || (CoopIsRunning() && g_player[player].bAway));
}

// In a team, there can be as many as they want. After the tick, it stays the same.

static void ChangeTeam(int player)
{
	if ( !IsInLobby(player) || g_player[player].bTick )  return;
	g_player[player].team = (g_player[player].team+1)%NBTEAM;
	SendLobby();
}

void CoopNextTeam()
{
	MsgByte		msg = { COOPMSG_TEAM, 0 };

	if ( !IsInLobby(g_self) )  return;
	if ( g_bHost )  ChangeTeam(0);
	else            LinkSend(0, &msg, sizeof(msg), TRUE);
}

// In co-op, it only tells the host who is ready. He can begin without waiting for it. Up to version 1.64, only the battles had it.

static BOOL MayTick(int player)
{
	return IsInLobby(player) || (!g_bBattle && g_state == COOP_LOBBY);
}

static void ChangeTick(int player, BOOL bTick)
{
	if ( !MayTick(player) )  return;
	g_player[player].bTick = bTick;
	SendLobby();
}

void CoopTick()
{
	MsgByte		msg = { COOPMSG_TICK, (BYTE)!g_player[g_self].bTick };

	if ( !MayTick(g_self) )  return;
	if ( g_bHost )  ChangeTick(0, msg.value);
	else            LinkSend(0, &msg, sizeof(msg), TRUE);
}

BOOL CoopIsFighting(int player)
{
	return CoopIsRunning() && CoopIsPlayer(player) && !g_player[player].bOut;
}

int CoopGetNbFighter()
{
	int		i, nb = 0;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( CoopIsFighting(i) )  nb ++;
	}
	return nb;
}

// Host: to all the others. Who has only just connected and has not said his name yet must get the welcome first.

static void SendSure(const void* pData, int size)
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent )  LinkSend(i, pData, size, TRUE);
	}
	RecordOut(pData, size);
}

static void SendChat(int player, const char* pText)
{
	MsgChat		msg;

	ZeroMemory(&msg, sizeof(msg));
	msg.type   = COOPMSG_CHAT;
	msg.player = player;
	CopyText(msg.text, pText, COOP_TEXT);
	if ( player == g_self )  RecordCount(STAT_CHATS);
	if ( !g_bHost )
	{
		LinkSend(0, &msg, sizeof(msg), TRUE);
		return;
	}
	SendSure(&msg, sizeof(msg));
	PushEvent(COOPEVENT_CHAT, player, 0, msg.text);
}

void CoopChat(const char* pText)
{
	if ( g_state != COOP_OFF )  SendChat(g_self, pText);
}

int CoopGetGame()
{
	return g_game;
}

int CoopGetMission()
{
	return g_mission;
}

void CoopSetMission(int game, int mission)
{
	if ( !CoopIsHost() || g_state != COOP_LOBBY )  return;
	g_game    = game;
	g_mission = mission;
	SendLobby();
}

BOOL CoopGetOption(int option)
{
	return (g_options & option) != 0;
}

void CoopSetOption(int option, BOOL bOn)
{
	if ( !CoopIsHost() )  return;
	if ( bOn )  g_options |= option;
	else        g_options &= ~option;
	SendLobby();
}

int CoopGetDoorChoice()
{
	return g_options/COOPOPTION_DOORS%MAXCOOP + 1;
}

int CoopGetDoorNeed()
{
	return max(min(CoopGetDoorChoice(), CoopIsRunning() ? CoopGetNbFighter() : CoopGetNbPlayer()), 1);
}

void CoopSetDoorChoice(int nb)
{
	if ( !CoopIsHost() || nb < 1 || nb > MAXCOOP )  return;
	g_options = (g_options & ~((MAXCOOP-1)*COOPOPTION_DOORS)) + (nb-1)*COOPOPTION_DOORS;
	SendLobby();
}

int CoopGetLives()
{
	return g_lives;
}

BOOL CoopMayKeep()
{
	return g_bKeep;
}

void CoopSetKeep(BOOL bKeep)
{
	if ( !CoopIsHost() )  return;
	g_bKeep = bKeep;
	SendLobby();
}

BOOL CoopReplayMayKeep()
{
	BYTE*	pData = (BYTE*)malloc(LINK_MAXSURE);
	int		size;
	BOOL	bSure, bKeep = FALSE;

	while ( pData != NULL )
	{
		size = LINK_MAXSURE;
		if ( !ReplayGet(-1, pData, &size, &bSure) )  break;
		if ( pData[0] == COOPMSG_LOBBY && size == sizeof(MsgLobby) )  bKeep = (((MsgLobby*)pData)->player[0].bPresent & LOBBY_KEEP) != 0;
	}
	free(pData);
	return bKeep;
}

void CoopSetLives(int nb)
{
	if ( !CoopIsHost() || g_state != COOP_LOBBY || nb < 0 || nb > COOP_MAXLIVES )  return;
	g_lives = nb;
	SendLobby();
}

BOOL CoopGetRefill()
{
	return g_bRefill;
}

BOOL CoopIsLost()
{
	return CoopIsPlaying() && g_bLost;
}

int CoopGetPlayerLives(int player)
{
	if ( !CoopIsRunning() || !CoopIsPlayer(player) )  return -1;
	if ( g_player[player].bOut && !g_player[player].bIdle )  return g_player[player].bAway ? -1 : 0;
	if ( g_player[player].nbSample == 0 )  return -1;
	// Up to version 1.23, a second egg could give him an eleventh one: he sends it, but nobody has more than the others.
	return min(g_player[player].sample[g_player[player].nbSample-1].lives, COOP_MAXLIVES);
}

int CoopGetNbBattle(int game)
{
	return (game == GAME_FIRST) ? NBBATTLE_FIRST : NBBATTLE;
}

BOOL CoopHasFirstGame()
{
	int		i;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !g_player[i].bFirstGame )  return FALSE;
	}
	return TRUE;
}

int CoopFindOld()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !(g_player[i].know & (g_bBattle ? HELLO_TEAMS : HELLO_STARTS)) )  return i;
	}
	return -1;
}

// Host: somebody who couldn't come along if it becomes a battle, or co-op again. Or -1.

int CoopFindOldMode()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !(g_player[i].know & HELLO_MODE) )  return i;
	}
	return -1;
}

/////////////////////////////////////////////////////////////////////////////
// They build a level together: see joint.cpp

BOOL CoopHasGame()
{
	return g_player[g_self].bFirstGame;
}

int CoopFindOldJoint()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !(g_player[i].know & HELLO_JOINT) )  return i;
	}
	return -1;
}

// While a level runs, somebody who is in the lobby doesn't count: he doesn't get the next one, and can't come in (see Enter).

static BOOL IsAsked(int i)
{
	return g_player[i].bPresent && !(CoopIsRunning() && g_player[i].bAway && !g_player[i].bJoin);
}

int CoopFindOldLarge()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( IsAsked(i) && !(g_player[i].know & HELLO_LARGE) )  return i;
	}
	return -1;
}

int CoopFindOldPaint()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( IsAsked(i) && !(g_player[i].know & HELLO_PAINT) )  return i;
	}
	return -1;
}

BOOL CoopKnowsPaint(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_PAINT) != 0 : (player == 0 && g_bHostPaint);
}

int CoopFindOldNewest()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( IsAsked(i) && !(g_player[i].know & HELLO_NEWEST) )  return i;
	}
	return -1;
}

BOOL CoopKnowsNewest(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_NEWEST) != 0 : (player == 0 && g_bHostNewest);
}

int CoopFindOldLatest()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( IsAsked(i) && !(g_player[i].know & HELLO_LATEST) )  return i;
	}
	return -1;
}

BOOL CoopKnowsLatest(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_LATEST) != 0 : (player == 0 && g_bHostLatest);
}

int CoopFindOldTurned()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( IsAsked(i) && !(g_player[i].know & HELLO_TURNED) )  return i;
	}
	return -1;
}

BOOL CoopKnowsTurned(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_TURNED) != 0 : (player == 0 && g_bHostTurned);
}

BOOL CoopKnowsFar(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_FAR) != 0 : (player == 0 && g_bHostFar);
}

// If somebody has an older version, nothing comes out of a nest that is destroyed, for nobody: he wouldn't see it.

BOOL CoopKnowsSwarm()
{
	int		i;

	if ( g_state == COOP_OFF )  return TRUE;
	if ( !g_bHost )  return g_bAllSwarm;
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !(g_player[i].know & HELLO_SWARM) )  return FALSE;
	}
	return TRUE;
}

BOOL CoopKnowsLarge(int player)
{
	if ( player == g_self )  return TRUE;
	return g_bHost ? (g_player[player].know & HELLO_LARGE) != 0 : (player == 0 && g_bHostLarge);
}

void CoopSendJoint(int player, const void* pData, int size, BOOL bSure)
{
	int		i;

	if ( g_state != COOP_LOBBY )  return;
	if ( !g_bHost )
	{
		LinkSend(0, pData, size, bSure);
		return;
	}
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( player != -1 && player != i )  continue;
		if ( g_player[i].bPresent && (g_player[i].know & HELLO_JOINT) && !JointIsOut(i) )  LinkSend(i, pData, size, bSure);
	}
}

void CoopSendCopy(int player, const void* pData, int size)
{
	if ( g_state != COOP_OFF && !g_bReplay )  LinkSend(g_bHost ? player : 0, pData, size, TRUE);
}

int CoopGetBacklog(int player)
{
	return (g_state != COOP_OFF && !g_bReplay) ? g_pLink->GetBacklog(player) : 0;
}

void CoopTellJoint(int what, int player)
{
	PushEvent(COOPEVENT_JOINT, player, what);
}

/////////////////////////////////////////////////////////////////////////////

static void TakeMode(BOOL bBattle)
{
	int		i;

	g_bBattle = bBattle;
	g_options = 0;		// the battles have none
	g_lives   = 0;
	for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].bTick = g_player[i].bIdle = FALSE;
	PushEvent(COOPEVENT_MODE);
}

// Host: the same players do something else from now on. The level and the options must be chosen again.

BOOL CoopSetBattle(BOOL bBattle)
{
	MsgByte	msg = { COOPMSG_MODE, (BYTE)(bBattle != FALSE) };

	if ( !CoopIsHost() || g_state != COOP_LOBBY || CoopFindOldMode() != -1 )  return FALSE;
	SendLobbyNow();
	TakeMode(bBattle);
	g_game    = GAME_SECOND;
	g_mission = bBattle ? COOP_BATTLE+1 : COOP_HUB;
	SendSure(&msg, sizeof(msg));
	SendLobby();
	return TRUE;
}

BOOL CoopCanCheat()
{
	return g_state == COOP_OFF || g_bHost || CoopGetOption(COOPOPTION_CHEAT);
}

/////////////////////////////////////////////////////////////////////////////
// The clock

// Where the level of this computer is, in steps.

static double GetOwnClock()
{
	return g_step + (double)g_part/STEPONE;
}

// The clock of the host at this moment. It goes on even if the host can't play for a while, for example
// because he moves his window: his level will catch up like the others.

static double GetClock()
{
	if ( g_bReplay )  return GetOwnClock();
	if ( g_state != COOP_PLAY || g_bPause )  return g_clock;
	return g_clock + (GetTime()-g_clockTime)*g_speed/50.0;
}

static void SetClock(double clock)
{
	if ( g_state == COOP_PLAY && !g_bPause )  g_played += GetTime()-g_clockTime;	// also with another speed
	g_clock     = clock;
	g_clockTime = GetTime();
}

// The speed in a message. There is only place for whole numbers in it: x1.5 is a 0. For version 1.1, this is the usual
// speed. It then follows the clock of the host as well as it can.

static BYTE PackSpeed()
{
	return (g_speed == 1.5) ? 0 : (BYTE)g_speed;
}

static double UnpackSpeed(BYTE speed)
{
	return (speed == 0) ? 1.5 : min(speed, MAXSPEED);
}

static void FillClock(Clock* pClock)
{
	double	clock = GetClock();

	pClock->step   = (int)clock;
	pClock->part   = (WORD)min((clock-pClock->step)*STEPONE, STEPONE-1);
	pClock->speed  = PackSpeed();
	pClock->bPause = g_bPause != FALSE;
}

// The places of the others are older or newer with another speed.

static void ChangeSpeed(double speed)
{
	int		i;

	if ( speed == g_speed )  return;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		g_player[i].late  = g_player[i].late*speed/g_speed;
		g_player[i].delay = g_player[i].delay*speed/g_speed;
	}
	g_speed = speed;
}

// The clock of the host has arrived. It was on its way for half of the time that a message needs to go
// there and back. This time is not always the same, so only a part of the difference is taken.

static void ReceiveClock(const Clock* pClock)
{
	double	clock, old, speed = UnpackSpeed(pClock->speed);
	BOOL	bChange = (speed != g_speed || (pClock->bPause != 0) != g_bPause || !g_bClock);

	if ( g_bReplay )  return;	// the player chooses it, see CoopReplaySpeed
	if ( pClock->step < 0 || pClock->part >= STEPONE )  return;

	clock = pClock->step + (double)pClock->part/STEPONE;
	if ( !pClock->bPause )  clock += max(LinkGetPing(0), 0)*speed/100.0;

	old = GetClock();
	ChangeSpeed(speed);
	g_bPause = (pClock->bPause != 0);
	if ( !bChange && !g_bPause && fabs(clock-old) < 5*speed )  clock = old + (clock-old)*0.1;	// during a pause, it is exact
	SetClock(clock);
	g_bClock = TRUE;
}

static void SendClock()
{
	MsgClock	msg;

	msg.type  = COOPMSG_CLOCK;
	msg.level = g_level;
	FillClock(&msg.clock);
	SendSure(&msg, sizeof(msg));
}

int CoopGetSpeed()
{
	return (int)(g_speed * SPEEDONE);
}

void CoopSetSpeed(int nb)
{
	double	speed = min(max(nb, SPEEDONE), MAXSPEED * SPEEDONE) / (double)SPEEDONE;

	if ( !CoopIsHost() || speed == g_speed )  return;

	SetClock(GetClock());
	ChangeSpeed(speed);
	if ( g_state == COOP_PLAY )  SendClock();
}

BOOL CoopGetPause()
{
	return g_bPause;
}

void CoopSetPause(BOOL bPause)
{
	bPause = (bPause != FALSE);
	if ( !CoopIsHost() || bPause == g_bPause )  return;

	SetClock(GetClock());
	g_bPause = bPause;
	if ( g_state == COOP_PLAY )  SendClock();
}

// The level should go on for a time (STEPONE is the time of a step, see step.h). Returns how long it
// really has to go on, so that it always is where the clock of the host is. With the pictures of the
// original (bWhole), there are only whole steps: one more or one less from time to time.

static BOOL g_bWhole = FALSE;		// does this computer make whole steps?

int CoopStepTime(int time, BOOL bWhole)
{
	double	late, factor;
	int		rest;

	g_bWhole = bWhole;
	if ( g_state == COOP_WAIT || (g_bReplay && g_bPause) )  return 0;
	if ( g_state != COOP_PLAY || g_bReplay )  return time;

	late = GetClock() - GetOwnClock();
	if ( bWhole )
	{
		if ( g_levelClock != 0 )  return time;	// the rest of a step
		if ( late < (g_bPause ? 1 : -1)*g_speed )  return 0;
		return (late > 3*g_speed) ? 4*STEPONE : (late > 1.5*g_speed) ? 2*STEPONE : STEPONE;
	}

	factor = 1 + 0.05*late/g_speed;
	factor = min(max(factor, 0.25), 4);
	time   = (int)(time*factor);
	if ( g_bPause )
	{
		rest = (int)(min(max(late, 0), 1000)*STEPONE/g_speed);
		time = min(time, rest);
	}
	return time;
}

/////////////////////////////////////////////////////////////////////////////
// The Blupis

// The level has made a step, this is what the others must know about its Blupi (NULL: nothing).

void CoopStepDone(const CoopSample* pSample)
{
	Player*		pPlayer = &g_player[g_self];

	if ( pSample != NULL )
	{
		if ( pPlayer->nbSample == MAXSAMPLE )
		{
			memmove(&pPlayer->sample[0], &pPlayer->sample[1], (MAXSAMPLE-1)*sizeof(CoopSample));
			pPlayer->nbSample --;
		}
		pPlayer->sample[pPlayer->nbSample] = *pSample;
		pPlayer->sample[pPlayer->nbSample].time = g_step+1;
		if ( !g_bReplay )  RecordSample(g_self, &pPlayer->sample[pPlayer->nbSample]);
		pPlayer->nbSample ++;
		pPlayer->bNew = TRUE;
	}
	g_step ++;
	g_part = 0;
	if ( g_bReplay )  return;
	RecordView(CoopIsWatching() ? WatchGetPlayer() : g_self);
	RecordStep(g_step);
}

// The level makes a part of a step now. What is shown of the others in it is for the end of this part. It must never
// go back, otherwise a crate that is pushed by somebody else would pull at Blupi.

void CoopStepPart()
{
	g_part = g_stepTo;
}

// With a higher speed, the places of all steps would be too many messages.

BOOL CoopIsSampleTime()
{
	return (g_step+1)%(int)g_speed == 0;
}

// Checks a place that has arrived: whatever comes from the network, it must be possible to draw it.

static BOOL CheckSample(CoopSample* pSample)
{
	if ( pSample->time < 0 || pSample->time > max(GetClock(), 0)+MAXFUTURE )  return FALSE;
	if ( pSample->x < -2000 || pSample->x > g_placeDim.x*DIMOBJX+2000 )  return FALSE;
	if ( pSample->y < -2000 || pSample->y > g_placeDim.y*DIMOBJY+2000 )  return FALSE;
	if ( pSample->icon < -1 )  return FALSE;
	if ( pSample->channel > CHMAX )  return FALSE;
	if ( pSample->lift < -1 || pSample->lift > MAXMOVEOBJECT )  return FALSE;
	if ( pSample->lift == LIFT_HEAD && (pSample->crateX < 0 || pSample->crateX >= MAXCOOP) )  pSample->lift = -1;
	if ( !EmoteCheckSample(pSample->emote, pSample->emoteTime) )  return FALSE;
	if ( pSample->bodyLeft >= DIMBLUPIX/2 || pSample->bodyTop >= pSample->bodyBottom || pSample->bodyBottom > DIMBLUPIY )
	{
		pSample->bodyLeft = 0;
	}
	if ( pSample->validX < 0 || pSample->validX > g_placeDim.x*DIMOBJX-DIMBLUPIX ||
		 pSample->validY < 0 || pSample->validY > g_placeDim.y*DIMOBJY-DIMBLUPIY )
	{
		pSample->flags &= ~COOPFLAG_SAFE;
	}
	return TRUE;
}

static void ReceiveSamples(int player, const BYTE* pData, int nb)
{
	Player*		pPlayer = &g_player[player];
	CoopSample	sample;
	double		late;
	int			i;

	if ( !pPlayer->bPresent || pPlayer->bOut || player == g_self )  return;

	for ( i=0 ; i<nb ; i++ )
	{
		memcpy(&sample, pData+i*sizeof(CoopSample), sizeof(CoopSample));
		if ( !CheckSample(&sample) )  return;
		if ( pPlayer->nbSample > 0 && sample.time <= pPlayer->sample[pPlayer->nbSample-1].time )  continue;
		if ( pPlayer->nbSample == MAXSAMPLE )
		{
			memmove(&pPlayer->sample[0], &pPlayer->sample[1], (MAXSAMPLE-1)*sizeof(CoopSample));
			pPlayer->nbSample --;
		}
		pPlayer->sample[pPlayer->nbSample++] = sample;
		pPlayer->bNew = TRUE;
		if ( !g_bReplay )  RecordSample(player, &sample);
	}
	if ( pPlayer->nbSample == 0 || g_state != COOP_PLAY || g_bPause )  return;

	// The delay follows the slowest messages, and only gets shorter bit by bit.
	late = GetClock() - pPlayer->sample[pPlayer->nbSample-1].time;
	late = min(max(late, 0), 40*g_speed);
	pPlayer->late += (late-pPlayer->late)*(late > pPlayer->late ? 0.5 : 0.02);
}

// A higher delay makes sure that there always is a next place to go to. It changes slowly, because this
// makes the other Blupis faster or slower.

static void UpdateDelay()
{
	double	time = GetTime(), steps, target, change;
	int		i;

	if ( g_bReplay )	// the next places are always there
	{
		for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].delay = 0;
		return;
	}
	steps = min((time-g_timeDelay)*g_speed/50.0, g_speed);
	g_timeDelay = time;
	if ( g_state != COOP_PLAY || g_bPause )  return;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		target = g_player[i].late + 1.3*g_speed;
		change = target - g_player[i].delay;
		if ( fabs(change) < 10*g_speed )  change = min(max(change, -0.05*steps), 0.15*steps);
		g_player[i].delay += change;
	}
}

static BOOL FindPlace(int player, CoopSample* pFrom, CoopSample* pTo, double* pPart)
{
	Player*		pPlayer;
	double		time;
	int			i;

	if ( !CoopIsPlayer(player) || player == g_self )  return FALSE;
	pPlayer = &g_player[player];
	if ( pPlayer->nbSample == 0 || pPlayer->bOut )  return FALSE;

	time = GetOwnClock() - pPlayer->delay;
	for ( i=pPlayer->nbSample-1 ; i>0 && pPlayer->sample[i].time > time ; i-- );

	*pFrom = pPlayer->sample[i];
	*pTo   = pPlayer->sample[min(i+1, pPlayer->nbSample-1)];
	*pPart = 0;
	if ( pTo->time > pFrom->time )
	{
		*pPart = min(max((time-pFrom->time)/(pTo->time-pFrom->time), 0), 1);
	}
	else if ( i > 0 && time > pFrom->time )
	{
		// The next place has not arrived: he goes on like before for a short time.
		*pTo = *pFrom;
		if ( pPlayer->sample[i-1].lift == pFrom->lift && pPlayer->sample[i-1].icon != -1 )
		{
			int		gap = max(pFrom->time-pPlayer->sample[i-1].time, 1);
			int		dx = pFrom->x-pPlayer->sample[i-1].x;
			int		dy = pFrom->y-pPlayer->sample[i-1].y;

			if ( abs(dx) < 40*gap && abs(dy) < 40*gap )
			{
				pTo->x += (short)(dx*g_speed/gap);
				pTo->y += (short)(dy*g_speed/gap);
				pTo->liftX += pFrom->liftX-pPlayer->sample[i-1].liftX;
				pTo->liftY += pFrom->liftY-pPlayer->sample[i-1].liftY;
				pTo->emoteTime = EmoteGoOn(pFrom->emote, pFrom->emoteTime, (pPlayer->sample[i-1].emote == pFrom->emote) ? (int)(g_speed+0.5) : 0);
				if ( pTo->crate == pPlayer->sample[i-1].crate )
				{
					pTo->crateX += (short)((short)(pFrom->crateX-pPlayer->sample[i-1].crateX)*g_speed/gap);
				}
				*pPart = min((time-pFrom->time)/g_speed, 1);
			}
		}
	}
	return TRUE;
}

// Returns between which two places a player has to be drawn, and how far on the way (0..1). With bHidden, also while
// he can't be seen because he comes back after an accident.

BOOL CoopGetPlace(int player, CoopSample* pFrom, CoopSample* pTo, double* pPart, BOOL bHidden)
{
	return FindPlace(player, pFrom, pTo, pPart) && (bHidden || pFrom->icon != -1);
}

// Returns the newest place of a player that is known, which is not shown yet, or one of those before it.

BOOL CoopGetLast(int player, int before, CoopSample* pSample)
{
	Player*		pPlayer;

	if ( !CoopIsPlayer(player) || player == g_self )  return FALSE;
	pPlayer = &g_player[player];
	if ( pPlayer->bOut || before < 0 || before >= pPlayer->nbSample )  return FALSE;
	*pSample = pPlayer->sample[pPlayer->nbSample-1-before];
	return TRUE;
}

// How far has he pushed the crates that he has taken with this number? bLast: up to now, not up to the
// moment that is shown. Returns FALSE if it is not known.

BOOL CoopGetCrate(int player, int serial, int* pOffset, BOOL bLast)
{
	CoopSample	from, to;
	double		part;
	int			i, start, end;

	if ( player < 0 || player >= MAXCOOP )  return FALSE;
	if ( bLast )
	{
		for ( i=g_player[player].nbSample-1 ; i>=0 ; i-- )
		{
			if ( g_player[player].sample[i].crate != serial )  continue;
			*pOffset = g_player[player].sample[i].crateX;
			return TRUE;
		}
		return FALSE;
	}

	if ( !FindPlace(player, &from, &to, &part) )  return FALSE;
	if ( from.crate != serial && to.crate != serial )  return FALSE;
	start = (from.crate == serial) ? from.crateX : 0;
	end   = (to.crate == serial) ? start+(short)(to.crateX-start) : start;	// in a large level, it can go around
	*pOffset = start + (int)floor((end-start)*part + 0.5);
	return TRUE;
}

static int AddSamples(BYTE* pBuffer, Player* pPlayer)
{
	int		nb = min(pPlayer->nbSample, NBSEND);

	memcpy(pBuffer, &pPlayer->sample[pPlayer->nbSample-nb], nb*sizeof(CoopSample));
	return nb;
}

static void SendMove()
{
	BYTE		buffer[LINK_MAXFAST];
	MsgMove*	pMsg = (MsgMove*)buffer;

	if ( !g_player[g_self].bNew )  return;
	g_player[g_self].bNew = FALSE;

	pMsg->type  = COOPMSG_MOVE;
	pMsg->level = g_level;
	pMsg->nb    = AddSamples(buffer+sizeof(MsgMove), &g_player[g_self]);
	LinkSend(0, buffer, sizeof(MsgMove)+pMsg->nb*sizeof(CoopSample), FALSE);
}

// Each player only gets the places of the others.

static void SendMoves()
{
	BYTE		buffer[LINK_MAXFAST];
	MsgMoves*	pMsg = (MsgMoves*)buffer;
	MsgMoves2*	pMoves;
	int			peer, i, size;
	BOOL		bNew = FALSE;
	double		time = GetTime();

	if ( time-g_timeSend < DELAYSEND )  return;
	for ( i=0 ; i<MAXCOOP ; i++ )  bNew |= g_player[i].bNew;
	if ( !bNew && time-g_timeSend < 100 )  return;
	g_timeSend = time;

	for ( peer=1 ; peer<MAXCOOP ; peer++ )
	{
		if ( !g_player[peer].bPresent || g_player[peer].bAway )  continue;

		pMsg->type     = COOPMSG_MOVES;
		pMsg->level    = g_level;
		pMsg->nbPlayer = 0;
		FillClock(&pMsg->clock);
		size = sizeof(MsgMoves);
		for ( i=0 ; i<MAXCOOP ; i++ )
		{
			if ( i == peer || !g_player[i].bPresent || (!g_player[i].bNew && !g_bPause) )  continue; // who comes in during a pause needs them
			if ( size+sizeof(MsgMoves2)+NBSEND*sizeof(CoopSample) > sizeof(buffer) )  break;
			pMoves = (MsgMoves2*)(buffer+size);
			pMoves->player = i;
			pMoves->nb     = AddSamples(buffer+size+sizeof(MsgMoves2), &g_player[i]);
			size += sizeof(MsgMoves2)+pMoves->nb*sizeof(CoopSample);
			pMsg->nbPlayer ++;
		}
		LinkSend(peer, buffer, size, FALSE);
	}
	for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].bNew = FALSE;
}

// The same as SendMoves has sent it, for a demo: one place for each of these players.

int CoopPackMoves(BYTE* pBuffer, int step, int nb, const BYTE* pPlayer, const CoopSample* pSample)
{
	MsgMoves	msg;
	MsgMoves2	moves;
	int			i, size = sizeof(msg);

	ZeroMemory(&msg, sizeof(msg));
	msg.type  = COOPMSG_MOVES;
	msg.level = 1;		// a demo only has one
	msg.clock.step  = max(step, 0);
	msg.clock.speed = 1;
	msg.nbPlayer = nb;
	memcpy(pBuffer, &msg, sizeof(msg));
	for ( i=0 ; i<nb ; i++ )
	{
		moves.player = pPlayer[i];
		moves.nb     = 1;
		memcpy(pBuffer+size, &moves, sizeof(moves));
		size += sizeof(moves);
		memcpy(pBuffer+size, &pSample[i], sizeof(CoopSample));
		size += sizeof(CoopSample);
	}
	return size;
}

/////////////////////////////////////////////////////////////////////////////
// What the players do in the level, see share.h
//
// The host tells everybody what the others have done, in the order in which it has arrived.

int CoopGetStep()
{
	return g_step;
}

static void SendActions(int peer)
{
	static BYTE	buffer[sizeof(MsgAction)+sizeof(g_out[0])];
	MsgAction	msg;
	int			size = g_nbOut[peer]*sizeof(CoopAction);

	if ( g_nbOut[peer] == 0 )  return;
	msg.type  = g_bHost ? COOPMSG_ACTIONS : COOPMSG_ACTION;
	msg.level = g_level;
	msg.nb    = g_nbOut[peer];
	memcpy(buffer, &msg, sizeof(msg));
	memcpy(buffer+sizeof(msg), g_out[peer], size);
	g_nbOut[peer] = 0;
	LinkSend(peer, buffer, sizeof(msg)+size, TRUE);
}

static void AddOut(int peer, const CoopAction* pAction)
{
	if ( g_nbOut[peer] == MAXACTION )  SendActions(peer);
	g_out[peer][g_nbOut[peer]++] = *pAction;
}

static void AddWait(const CoopAction* pAction)
{
	CoopAction*	pWait;

	if ( !CoopIsPlaying() )  return;	// this computer doesn't play the level
	if ( g_nbWait == g_maxWait )
	{
		if ( g_maxWait >= MAXWAIT )  return;
		pWait = (CoopAction*)realloc(g_pWait, (g_maxWait+500)*sizeof(CoopAction));
		if ( pWait == NULL )  return;
		g_pWait = pWait;
		g_maxWait += 500;
	}
	g_pWait[g_nbWait++] = *pAction;
}

// Where a crate is in the end is also told to the one who has pushed it, and that a homing bomb sleeps again to the one
// that it has followed: he can still be there, and look at the others.

static void RecordAct(const CoopAction* pAction)
{
	struct
	{
		MsgAction	msg;
		CoopAction	action;
	}
	data;

	if ( g_bReplay )  return;
	data.msg.type  = COOPMSG_ACTIONS;
	data.msg.level = 1;
	data.msg.nb    = 1;
	data.action    = *pAction;
	RecordMessage(&data, sizeof(data), max(pAction->step-RECORDLEAD, 0));
}

static void SendToAll(const CoopAction* pAction)
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( !g_player[i].bPresent || g_player[i].bAway )  continue;
		if ( i != pAction->player || pAction->kind == SHARE_PLACE || pAction->kind == SHARE_SLEEP )  AddOut(i, pAction);
	}
	RecordAct(pAction);
}

void CoopAct(const CoopAction* pAction)
{
	CoopAction	action = *pAction;

	if ( g_state != COOP_PLAY )  return;
	action.player = g_self;
	if ( !ShareCheck(&action) )  return;
	if ( !g_bHost )
	{
		AddOut(0, &action);
		if ( action.kind != SHARE_PLACE )  RecordAct(&action);	// it comes back from the host, with the right place
	}
	else if ( ShareAccept(0, &action, 1) == 1 )  SendToAll(&action);
}

void CoopKeep(const CoopAction* pAction)
{
	CoopAction	action = *pAction;

	if ( g_state != COOP_PLAY )  return;
	action.player = g_self;
	RecordAct(&action);
}

void CoopAnswer(int player, const CoopAction* pAction)
{
	if ( g_bHost && player > 0 && player < MAXCOOP )  AddOut(player, pAction);
}

// Is called until there are no more: only then, those that have to wait longer are together again.

BOOL CoopGetAction(CoopAction* pAction)
{
	double	clock = GetOwnClock();
	int		i;

	while ( g_waitFrom < g_nbWait )
	{
		i = g_waitFrom ++;
		// He is shown as he was a moment ago: what he does must not come before him.
		if ( g_pWait[i].player != g_self && clock-g_player[g_pWait[i].player].delay < g_pWait[i].step )
		{
			g_pWait[g_waitKept++] = g_pWait[i];
			continue;
		}
		*pAction = g_pWait[i];
		return TRUE;
	}
	g_nbWait = g_waitKept;
	g_waitFrom = g_waitKept = 0;
	return FALSE;
}

// Does something wait there that still comes for this object?

BOOL CoopIsComing(int kind, int id)
{
	int		i;

	for ( i=0 ; i<g_nbWait ; i++ )
	{
		if ( g_pWait[i].kind == kind && g_pWait[i].id == id )  return TRUE;
	}
	return FALSE;
}

static void ReceiveActions(int peer, const BYTE* pData, int size)
{
	static CoopAction	list[MAXACTION];
	CoopAction			action;
	MsgAction			msg;
	int					i, nb = 0;

	if ( size < sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( msg.level != g_level || g_bEntering || (g_bHost ? g_state != COOP_PLAY : !CoopIsPlaying()) )  return;
	if ( g_bHost && g_player[peer].bOut )  return;
	if ( msg.nb > MAXACTION || size != sizeof(msg)+msg.nb*sizeof(CoopAction) )  return;

	for ( i=0 ; i<msg.nb ; i++ )
	{
		memcpy(&action, pData+sizeof(msg)+i*sizeof(CoopAction), sizeof(CoopAction));
		if ( g_bHost )  action.player = peer;
		if ( action.player >= MAXCOOP || !ShareCheck(&action) )  continue;
		action.step = min(action.step, (int)max(GetClock(), 0)+MAXFUTURE);
		list[nb++] = action;
	}
	if ( g_bHost )  nb = ShareAccept(peer, list, nb);
	else            ShareArrive(list, nb);

	for ( i=0 ; i<nb ; i++ )
	{
		if ( g_bHost )  SendToAll(&list[i]);
		else            RecordAct(&list[i]);
		AddWait(&list[i]);
	}
}

/////////////////////////////////////////////////////////////////////////////
// The level

// How it was: who has taken how many chests, who has lost how many lives, and the time. The host counts it.

void CoopCountChest(int player)
{
	if ( CoopIsRunning() && player >= 0 && player < MAXCOOP )  g_nbChest[player] = max(g_nbChest[player], 0)+1;
}

static void SendDied(int nb)
{
	MsgDied		msg = { COOPMSG_DIED, g_level, (BYTE)nb };

	if ( g_bBattle )  return;
	if ( g_bHost )  g_nbDied[0] = max(g_nbDied[0], 0)+nb;
	else            LinkSend(0, &msg, sizeof(msg), TRUE);
}

void CoopDied()
{
	if ( CoopIsPlaying() )  SendDied(1);
}

const CoopResult* CoopGetResult()
{
	return &g_result;
}

// The names are kept too: somebody can go away while it is shown.

static void TakeResult(const MsgResult* pMsg)
{
	int		i, j, nbChest, nbDied;

	ZeroMemory(&g_result, sizeof(g_result));
	g_result.mission = pMsg->mission;
	g_result.time    = pMsg->time;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( !g_player[i].bPresent || pMsg->player[i].nbChest == RESULT_NONE )  continue;
		nbChest = pMsg->player[i].nbChest;
		if ( nbChest == RESULT_NONE-1 )  nbChest = max(nbChest, g_nbChest[i]);	// there is no room for more in the message
		nbDied  = (pMsg->player[i].nbDied == RESULT_NONE) ? -1 : pMsg->player[i].nbDied;
		for ( j=g_result.nb++ ; j>0 ; j-- )
		{
			if ( g_result.player[j-1].nbChest > nbChest )  break;
			if ( g_result.player[j-1].nbChest == nbChest && (nbDied == -1 || (g_result.player[j-1].nbDied != -1 && g_result.player[j-1].nbDied <= nbDied)) )  break;
			g_result.player[j] = g_result.player[j-1];
		}
		strcpy(g_result.player[j].name, g_player[i].name);
		g_result.player[j].look    = CoopGetLook(i);
		g_result.player[j].nbChest = nbChest;
		g_result.player[j].nbDied  = nbDied;
	}
	if ( pMsg->player[min(g_self, MAXCOOP-1)].nbChest != RESULT_NONE )  RecordCount(STAT_LEVELSWON);
	if ( g_result.nb > 0 )  PushEvent(COOPEVENT_RESULT);
}

static void SendResult()
{
	MsgResult	msg;
	int			i;

	SetClock(GetClock());
	msg.type    = COOPMSG_RESULT;
	msg.level   = g_level;
	msg.mission = g_mission;
	msg.time    = (WORD)min(g_played/1000, 65535.0);
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		msg.player[i].nbChest = (g_nbChest[i] == -1) ? RESULT_NONE : min(g_nbChest[i], RESULT_NONE-1);
		msg.player[i].nbDied  = (g_nbDied[i] == -1) ? RESULT_NONE : min(g_nbDied[i], RESULT_NONE-1);
	}
	SendSure(&msg, sizeof(msg));
	TakeResult(&msg);
}

// The level begins again at 0 for everybody.

static void InitLevel()
{
	int		i;

	if ( !g_bReplay )  RecordEnd();
	CoopSaveForget();
	g_state   = COOP_WAIT;
	g_step    = 0;
	g_part    = 0;
	g_clock   = 0;
	g_bClock  = FALSE;
	g_bPause  = FALSE;
	g_bFinish = FALSE;
	g_bNext   = FALSE;
	g_bAllOut = FALSE;
	g_bWon    = FALSE;
	g_bLate   = FALSE;
	g_battleWinner = -1;
	FreeActions();
	ShareReset((g_pLevelData != NULL) ? LevelGetPlaces(g_pLevelData, g_levelSize) : OLDOBJECT);
	g_timeSend = g_timeDelay = g_timeLevel = GetTime();
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		g_player[i].nbSample = 0;
		g_player[i].bNew     = FALSE;
		g_player[i].bReady   = FALSE;
		g_player[i].bTick    = FALSE;	// for the next battle, each one has to say it again
		g_player[i].bOut     = g_player[i].bAway || g_player[i].bIdle;
		g_nbChest[i] = CoopIsInLevel(i) ? 0 : -1;
		g_nbDied[i]  = (i == g_self) ? 0 : -1;
		g_player[i].bRevive  = FALSE;
		g_player[i].late     = 1.0*g_speed;
		g_player[i].delay    = 2.5*g_speed;
	}
}

static BOOL SetLevel(const void* pData, int size)
{
	FreeLevel();
	g_pLevelPacked = LevelPack(pData, size, &g_levelPacked);
	g_pLevelData   = (BYTE*)malloc(size);
	if ( g_pLevelPacked == NULL || g_pLevelData == NULL )  return FALSE;
	memcpy(g_pLevelData, pData, size);
	g_levelSize = size;
	g_placeDim  = LevelGetDim(g_pLevelData);
	return TRUE;
}

// The same for one that comes from another computer or from a recording. Returns FALSE if it is damaged.

static BOOL TakeLevel(const void* pData, int size)
{
	FreeLevel();
	g_pLevelData   = LevelUnpack(pData, size, &g_levelSize);
	g_pLevelPacked = (BYTE*)malloc(size);
	if ( g_pLevelPacked == NULL || g_pLevelData == NULL )  return FALSE;
	memcpy(g_pLevelPacked, pData, size);
	g_levelPacked = size;
	g_placeDim    = LevelGetDim(g_pLevelData);
	return TRUE;
}

BOOL CoopIsHub()
{
	return CoopIsPlaying() && g_bHub;
}

BOOL CoopIsOwnHub()
{
	return CoopIsHub() && g_mission > COOP_CUSTOM;
}

BOOL CoopGetAllDoors()
{
	return g_bAllDoors;
}

// Sends the level to those who are in it, or only to this player, who comes in while it is running.

static void FillLevel(MsgLevel* pMsg)
{
	int		i;

	ZeroMemory(pMsg, sizeof(MsgLevel));
	pMsg->type      = COOPMSG_LEVEL;
	pMsg->level     = g_level;
	pMsg->game      = g_game;
	pMsg->mission   = g_mission;
	pMsg->options   = g_options;
	pMsg->bOriginal = g_bLevelOriginal != FALSE;
	pMsg->hub       = g_bHub ? g_hubSave : 0;
	pMsg->bAllDoors = g_bAllDoors != FALSE;
	pMsg->lives     = g_lives;
	pMsg->bRefill   = g_bRefill != FALSE;
	pMsg->speed     = PackSpeed();
	pMsg->size      = g_levelPacked;
	for ( i=0 ; i<MAXCOOP ; i++ )  pMsg->team[i] = g_startTeam[i];
	memcpy(pMsg->doors, g_doors, sizeof(pMsg->doors));
}

static BOOL SendLevel(int player)
{
	MsgLevel	msg;
	BYTE*		pBuffer;
	int			i, size, tune = LevelGetTail(g_pLevelData, g_levelSize);

	pBuffer = (BYTE*)malloc(sizeof(msg)+g_levelPacked);
	if ( pBuffer == NULL )  return FALSE;

	FillLevel(&msg);
	msg.bLost = g_bLost && player == -1;	// not for who comes in later
	msg.bJoin = (player != -1);
	memcpy(pBuffer, &msg, sizeof(msg));
	memcpy(pBuffer+sizeof(msg), g_pLevelPacked, g_levelPacked);
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( player == -1 )  g_player[i].bLevel = g_player[i].bPresent && !g_player[i].bAway;
		if ( (player == -1) ? !g_player[i].bLevel : (i != player) )  continue;
		size = sizeof(msg)+g_levelPacked;
		if ( !CoopKnowsNewest(i) || size > LINK_MAXSURE )  size -= tune;	// an older version hears the usual music
		((MsgLevel*)pBuffer)->mission = GetMissionFor(i);
		((MsgLevel*)pBuffer)->size    = size-sizeof(msg);
		LinkSend(i, pBuffer, size, TRUE);
	}
	free(pBuffer);
	return TRUE;
}

// Host: gives a start place to everybody in this level, or only to this player, who comes in while it is running.

static void ChooseStarts(int player)
{
	int		i, color[MAXCOOP];

	if ( g_bBattle )
	{
		for ( i=0 ; i<MAXCOOP && player == -1 ; i++ )  g_startTeam[i] = g_player[i].bPresent ? g_player[i].team : NBTEAM;
		return;
	}
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		color[i] = (g_player[i].bPresent && (player == i || (player == -1 && !g_player[i].bAway))) ? g_player[i].color : -1;
		if ( player == -1 || player == i || !g_player[i].bPresent )  g_startTeam[i] = NBTEAM;
	}
	StartChoose(g_pLevelData, color, g_startTeam);
}

// An area only has doors that lead to the levels. The level 10 is one like the others: the first one of all.

static BOOL IsArea(int mission)
{
	if ( mission > COOP_CUSTOM )  return g_bHub && g_pLevelData != NULL && ((const DescFile*)g_pLevelData)->LEVELHUB != 0;
	return (mission == COOP_HUB || (mission%10 == 0 && mission != 10));
}

// bSaved: the host goes on with a level that he has saved (coopsave.h). For him it begins at once, and all others come in
// as if they came later, see Enter.

static BOOL Start(int mission, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors, BOOL bRefill, BOOL bSaved)
{
	BOOL	bEnter[MAXCOOP], bArea = IsArea(g_mission);
	int		i;

	if ( size <= 0 || !SetLevel(pLevel, size) )  return FALSE;
	if ( g_levelPacked+sizeof(MsgLevel) > LINK_MAXSURE )  return FALSE;

	SendLobbyNow();
	if ( g_bWon && !bArea )  SendResult();
	g_bWon = FALSE;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		// Who was just coming in gets this level like all the others. Who is in the lobby can stay there.
		bEnter[i] = g_player[i].bJoin && !bSaved;
		if ( g_player[i].bJoin || g_state == COOP_LOBBY )  g_player[i].bAway = FALSE;
		g_player[i].bJoin = FALSE;
		if ( bSaved )  g_player[i].bIdle = FALSE;
	}
	if ( g_state == COOP_LOBBY && !bSaved )
	{
		g_bHub = (mission == COOP_HUB) || (mission > COOP_CUSTOM && !g_bBattle && ((const DescFile*)g_pLevelData)->LEVELHUB != 0);
		g_hubMission = mission;
		g_player[0].bIdle = FALSE;	// he has just chosen it
	}
	if ( mission > COOP_CUSTOM )  KeepPreview(mission, pLevel, size);	// all have it now
	g_mission = mission;
	g_bAllDoors = bAllDoors;
	g_bRefill = bRefill;
	g_bLost = g_bAllOut && g_state != COOP_LOBBY && !bSaved;
	g_level ++;
	g_bLevelOriginal = bOriginal;
	memcpy(g_doors, pDoors, sizeof(g_doors));
	ChooseStarts(-1);
	if ( !bSaved && !SendLevel(-1) )  return FALSE;
	for ( i=1 ; i<MAXCOOP && bSaved ; i++ )
	{
		if ( !g_player[i].bPresent || g_player[i].bAway || !SendLevel(i) )  continue;
		g_player[i].bAway = TRUE;
		g_player[i].bJoin = TRUE;
		g_player[i].bPush = FALSE;
	}

	InitLevel();
	PushEvent(COOPEVENT_LEVEL);
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( bEnter[i] )  PushEvent(COOPEVENT_ENTER, i);
	}
	SendLobby();
	return TRUE;
}

// From the lobby, or with the hub also from another level.

BOOL CoopStart(int mission, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors, BOOL bRefill)
{
	if ( !CoopIsHost() || (g_state != COOP_LOBBY && !CoopIsHub()) )  return FALSE;
	return Start(mission, pLevel, size, bOriginal, pDoors, bAllDoors, bRefill, FALSE);
}

// From the lobby, or from any level. As soon as it is as it was then: CoopReadySaved.

static BOOL IsMission(int game, int mission);

// hub: the mission where they have begun, or 0

BOOL CoopStartSaved(int game, int mission, int hub, const void* pLevel, int size, BOOL bOriginal, const BYTE* pDoors, BOOL bAllDoors)
{
	int		i, oldGame = g_game, oldMission = g_hubMission;
	BOOL	bOldHub = g_bHub;

	if ( !CoopIsHost() || g_bBattle || g_bReplay || !IsMission(game, mission) )  return FALSE;
	for ( i=0 ; i<MAXCOOP && game == GAME_FIRST ; i++ )
	{
		if ( g_player[i].bPresent && !g_player[i].bFirstGame )  return FALSE;
	}
	g_game = game;
	g_bHub = (hub != 0);
	g_hubMission = hub;
	if ( Start(mission, pLevel, size, bOriginal, pDoors, bAllDoors, TRUE, TRUE) )  return TRUE;
	g_game = oldGame;
	g_bHub = bOldHub;
	g_hubMission = oldMission;
	return FALSE;
}

const void* CoopGetLevel(int* pSize, BOOL* pbOriginal)
{
	if ( !CoopIsPlaying() || g_pLevelData == NULL )  return NULL;
	*pSize      = g_levelSize;
	*pbOriginal = g_bLevelOriginal;
	return g_pLevelData;
}

const BYTE* CoopGetDoors()
{
	return g_doors;
}

void CoopSetSave(int gamer)
{
	g_hubSave = gamer;
}

const BYTE* CoopGetHubDoors(int* pGame, int* pSave)
{
	*pGame = g_hubGame;
	*pSave = g_hubSave;
	return g_bHubDoors ? g_doors : NULL;
}

// This computer has loaded the level. As soon as all are ready, it begins.

void CoopReady()
{
	MsgByte		msg = { COOPMSG_READY, g_level };

	if ( g_state != COOP_WAIT )  return;
	g_step = 0;
	g_part = 0;
	g_player[g_self].bReady = TRUE;
	if ( !g_bHost )  LinkSend(0, &msg, sizeof(msg), TRUE);
}


// Host: the level is as it was after so many steps, and goes on. pState: the same for the recording of it (CDecor::JoinSave).

void CoopReadySaved(int step, const void* pState, int size)
{
	if ( !g_bHost || g_state != COOP_WAIT || size <= 0 )  return;
	FreeState();
	g_pState = (BYTE*)malloc(size);
	if ( g_pState == NULL )  return;
	memcpy(g_pState, pState, size);
	g_stateSize = size;
	ZeroMemory(&g_stateHead, sizeof(g_stateHead));
	g_stateHead.type  = COOPMSG_STATE;
	g_stateHead.level = g_level;
	g_stateHead.step  = step;
	g_stateHead.size  = size;
	g_stateHead.clock.speed = PackSpeed();
	g_stateHead.clock.step  = step;
	g_stateTime = GetTime();
	g_player[g_self].bReady = TRUE;
	CoopEntered();
	g_played = step*50.0;		// for the result: also the time before it was saved
}

static void Go()
{
	g_state = COOP_PLAY;
	g_bPause = FALSE;
	SetClock(0);
	g_played = 0;
	SendDied(0);
	g_timeSend = g_timeDelay = GetTime();
	RecordLevel(NULL);
}

static void CheckReady()
{
	MsgByte		msg = { COOPMSG_GO, g_level };
	int			i;

	if ( !g_bHost || g_state != COOP_WAIT || !g_player[0].bReady )  return;
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bLevel && !g_player[i].bReady && (!g_player[i].bOut || g_player[i].bIdle) && GetTime()-g_timeLevel < DELAYREADY )  return;
	}
	SendSure(&msg, sizeof(msg));
	Go();
}

static void End(int reason, int player)
{
	MsgEnd	msg;
	int		i;

	if ( g_bHost )
	{
		if ( !g_bBattle && (reason == COOPEND_WIN || reason == COOPEND_ALL) )  SendResult();
		msg.type   = COOPMSG_END;
		msg.level  = g_level;
		msg.reason = reason;
		msg.player = player;
		SendSure(&msg, sizeof(msg));
	}
	if ( !g_bReplay )  RecordClose();
	CoopSaveForget();
	g_state  = COOP_LOBBY;
	g_bHostRuns = FALSE;
	FreeState();
	for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].bOut = g_player[i].bAway = g_player[i].bJoin = FALSE;
	g_bPause = FALSE;
	if ( g_bHub && g_bHost )  g_mission = g_hubMission;
	else if ( g_bHub && g_mission < COOP_CUSTOM )  g_mission = COOP_HUB;	// otherwise the host tells it
	g_bHub   = FALSE;
	CheckGame();
	PushEvent(COOPEVENT_END, player, reason);
	SendLobby();
}

// With the hub, the host looks for the next level (COOPEVENT_NEXT). If two players leave at the same time, the
// first one decides where they go.

static void Finish(int player, int way, int number)
{
	if ( !g_bHub )
	{
		End(COOPEND_WIN, player);
		return;
	}
	if ( g_bNext )  return;
	if ( way == COOPWAY_DOOR && !ShareAcceptDoor(number) )  return; // the group goes somewhere else
	g_bNext = TRUE;
	g_bWon  = (way != COOPWAY_DOOR);
	PushEvent(COOPEVENT_NEXT, player, way, "", number);
}

void CoopFinish(int way, int number)
{
	MsgFinish		msg = { COOPMSG_FINISH, g_level, (BYTE)way, (BYTE)number };
	MsgFinishHub	hub = { msg, (WORD)number };

	if ( g_state != COOP_PLAY || g_bFinish || g_bBattle || g_player[g_self].bOut )  return;
	g_bFinish = TRUE;
	if ( g_bHost )              Finish(0, way, number);
	else if ( CoopIsOwnHub() )  LinkSend(0, &hub, sizeof(hub), TRUE);
	else                        LinkSend(0, &msg, sizeof(msg), TRUE);
}

// Host: the player who should do it is idle.

void CoopFinishFor(int player, int way, int number)
{
	if ( g_bHost && g_state == COOP_PLAY && !g_bBattle )  Finish(player, way, number);
}

void CoopStop(int reason)
{
	if ( CoopIsHost() && CoopIsRunning() )  End(reason, 0);
}

/////////////////////////////////////////////////////////////////////////////
// Who is out

// Host: a player goes out of the level. What he was holding is free again.

static void Release(int player)
{
	static CoopAction	list[MAXMOVEOBJECT];
	int			i, nb;

	if ( !CoopIsRunning() )  return;
	nb = ShareLeft(player, list, MAXMOVEOBJECT);
	for ( i=0 ; i<nb ; i++ )
	{
		SendToAll(&list[i]);
		AddWait(&list[i]);
	}
}

// Host: a battle is over when nobody is left in it. The last one tells that he has won, and is out too. The other
// levels are lost then, but not as long as somebody is idle.

static void CheckOut()
{
	int		i;

	if ( !CoopIsRunning() || CoopGetNbFighter() > 0 )  return;
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && g_player[i].bIdle )  return;	// he still has his lives, and can come back
	}
	if ( g_bBattle )
	{
		End((g_battleWinner == -1) ? COOPEND_NOBODY : COOPEND_WIN, max(g_battleWinner, 0));
	}
	else if ( !g_bHub )
	{
		End(COOPEND_LOST, 0);
	}
	else if ( !g_bNext )
	{
		g_bNext = g_bAllOut = TRUE;
		PushEvent(COOPEVENT_NEXT, 0, COOPWAY_LOST);
	}
}

static void StopEntering();
static void InitSamples(int player, BOOL bBack = FALSE);

static void SetOut(int player, int reason)
{
	MsgOut	msg = { COOPMSG_OUT, g_level, (BYTE)reason, (BYTE)player };
	int		i;

	if ( !CoopIsRunning() || !CoopIsPlayer(player) )  return;
	if ( g_player[player].bJoin && reason == COOPOUT_LEFT )
	{
		g_player[player].bJoin = g_player[player].bReady = FALSE;	// he has gone away before he was there
		return;
	}
	if ( g_player[player].bAway )  return;
	if ( reason != COOPOUT_LOST && !g_bBattle )  return;
	if ( g_player[player].bOut )
	{
		if ( reason != COOPOUT_LEFT )  return;
		g_player[player].bAway = TRUE;	// the others know that he is out
		g_player[player].bJoin = FALSE;
		StopEntering();
		SendLobby();
		return;
	}
	g_player[player].bOut  = TRUE;
	g_player[player].bAway = (reason != COOPOUT_LOST);
	Release(player);
	if ( g_player[player].bAway )  g_nbOut[player] = 0;
	for ( i=1 ; i<MAXCOOP ; i++ )  SendActions(i);	// the last that he has done comes before it
	SendSure(&msg, sizeof(msg));
	if ( reason == COOPOUT_WON )  g_battleWinner = player;
	StopEntering();
	PushEvent(COOPEVENT_OUT, player, reason);
	SendLobby();
	CheckOut();
}

void CoopOut(int reason)
{
	MsgOut	msg = { COOPMSG_OUT, g_level, (BYTE)reason, (BYTE)g_self };

	if ( !CoopIsPlaying() || (reason != COOPOUT_LOST && !g_bBattle) )  return;
	if ( g_player[g_self].bOut && reason != COOPOUT_LEFT )  return;
	if ( reason == COOPOUT_WON )  RecordCount(STAT_BATTLESWON);
	if ( reason != COOPOUT_LOST )  RecordClose();	// he doesn't see the rest of it
	if ( g_bHost )
	{
		if ( reason != COOPOUT_LOST )  CoopSetPause(FALSE);	// the others go on without him
		SetOut(0, reason);
		return;
	}
	SendActions(0);
	g_player[g_self].bOut  = TRUE;
	g_player[g_self].bAway = (reason != COOPOUT_LOST);
	g_player[g_self].bNew  = FALSE;
	FreeState();
	LinkSend(0, &msg, sizeof(msg), TRUE);
	RecordOut(&msg, sizeof(msg));
}

// Host: this player brings back all who are out.

static void Revive(int player)
{
	MsgOut	msg = { COOPMSG_REVIVE, g_level, 0, (BYTE)player };
	int		i;

	if ( g_state != COOP_PLAY || g_bBattle || g_lives == 0 || g_bNext )  return;
	if ( player != 0 && !CoopGetOption(COOPOPTION_CHEAT) )  return;
	for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].bRevive = !g_player[i].bAway; // perhaps he is out, and this computer doesn't know it yet
	SendSure(&msg, sizeof(msg));
	PushEvent(COOPEVENT_REVIVE, player);
}

void CoopRevive()
{
	MsgOut	msg = { COOPMSG_REVIVE, g_level, 0, (BYTE)g_self };

	if ( g_state != COOP_PLAY || g_bBattle )  return;
	if ( g_bHost )  Revive(0);
	else            LinkSend(0, &msg, sizeof(msg), TRUE);
}

// Host: he is there again.

static void SetBack(int player)
{
	MsgOut	msg = { COOPMSG_BACK, g_level, 0, (BYTE)player };

	if ( g_state != COOP_PLAY || !CoopIsPlayer(player) || !g_player[player].bRevive || !g_player[player].bOut || g_bNext )  return;
	g_player[player].bRevive = FALSE;
	g_player[player].bOut = FALSE;
	InitSamples(player, TRUE);
	SendSure(&msg, sizeof(msg));
	SendLobby();
}

void CoopComeBack()
{
	MsgOut	msg = { COOPMSG_BACK, g_level, 0, (BYTE)g_self };

	if ( g_state != COOP_PLAY || g_bBattle || !g_player[g_self].bOut )  return;
	if ( g_bHost )
	{
		SetBack(0);
		return;
	}
	g_player[g_self].bOut = FALSE;
	InitSamples(g_self, TRUE);
	LinkSend(0, &msg, sizeof(msg), TRUE);
	RecordOut(&msg, sizeof(msg));
}

/////////////////////////////////////////////////////////////////////////////
// Who is idle

BOOL CoopIsIdle(int player)
{
	return CoopIsPlayer(player) && g_player[player].bIdle;
}

// Host. The player has already done it on his own computer. This can have been in the level before this one, or he is
// back in the lobby: it counts all the same.

static void SetIdle(int player, BOOL bIdle)
{
	MsgOut	msg = { (BYTE)(bIdle ? COOPMSG_OUT : COOPMSG_BACK), g_level, (BYTE)(bIdle ? COOPOUT_IDLE : 0), (BYTE)player };
	int		i;

	if ( g_bBattle || !CoopIsPlayer(player) || (g_player[player].bIdle != FALSE) == (bIdle != FALSE) )  return;
	if ( CoopIsRunning() && (g_player[player].bAway || (bIdle && g_player[player].bOut)) )  return;

	g_player[player].bIdle = bIdle;
	if ( CoopIsRunning() )
	{
		g_player[player].bOut = bIdle;
		if ( bIdle )
		{
			Release(player);
			for ( i=1 ; i<MAXCOOP ; i++ )  SendActions(i);	// the last that he has done comes before it
		}
		else
		{
			InitSamples(player, TRUE);
		}
		SendSure(&msg, sizeof(msg));
		PushEvent(bIdle ? COOPEVENT_OUT : COOPEVENT_BACK, player, COOPOUT_IDLE);
	}
	SendLobby();
}

void CoopSetIdle(BOOL bIdle)
{
	MsgOut	msg = { (BYTE)(bIdle ? COOPMSG_OUT : COOPMSG_BACK), g_level, (BYTE)(bIdle ? COOPOUT_IDLE : 0), (BYTE)g_self };

	if ( g_state == COOP_OFF || g_bBattle || CoopIsIdle(g_self) == (bIdle != FALSE) )  return;
	if ( bIdle && (g_state != COOP_PLAY || !CoopIsFighting(g_self) || !CoopGetOption(COOPOPTION_IDLE)) )  return;
	if ( g_bHost )
	{
		SetIdle(0, bIdle);
		return;
	}
	if ( bIdle )  SendActions(0);
	g_player[g_self].bIdle = bIdle;
	if ( CoopIsPlaying() )
	{
		g_player[g_self].bOut = bIdle;
		if ( bIdle )  g_player[g_self].bNew = FALSE;
		else          InitSamples(g_self, TRUE);
	}
	LinkSend(0, &msg, sizeof(msg), TRUE);
	RecordOut(&msg, sizeof(msg));
	PushEvent(COOPEVENT_LOBBY);
}

/////////////////////////////////////////////////////////////////////////////
// To come into a level that is running

// With the host in the lobby, nobody could tell how the level is.

BOOL CoopIsInLevel(int player)
{
	if ( !CoopIsRunning() && !g_bHostRuns )  return FALSE;
	return CoopIsPlayer(player) && !g_player[player].bAway && !(g_bBattle && g_player[player].bOut);
}

BOOL CoopCanEnter()
{
	if ( !CoopIsAway() || g_bHost || g_player[0].bAway )  return FALSE;
	return g_game != GAME_FIRST || g_player[g_self].bFirstGame;
}

void CoopEnter()
{
	MsgByte		msg = { COOPMSG_ENTER, 0 };

	if ( CoopCanEnter() )  LinkSend(0, &msg, sizeof(msg), TRUE);
}

static void Enter(int player)
{
	LevelTeams*	pTeams;

	if ( !CoopIsRunning() || !g_player[player].bAway || g_player[player].bJoin || g_player[0].bAway )  return;
	if ( g_game == GAME_FIRST && !g_player[player].bFirstGame )  return;
	if ( g_pLevelData == NULL )  return;
	pTeams = GetLevelTeams((DescFile*)g_pLevelData);
	if ( (pTeams != NULL && pTeams->bUse && !(g_player[player].know & HELLO_TEAMS)) ||
		 ((LevelIsBig(g_pLevelData) || LevelIsLarge(g_pLevelData, g_levelSize) || CustomIsFile(g_pLevelData, g_levelSize) || g_mission > COOP_CUSTOM+OLDCUSTOM) && !(g_player[player].know & HELLO_LARGE)) ||
		 (CustomIsNewFile(g_pLevelData, g_levelSize) && !(g_player[player].know & HELLO_PAINT)) ||
		 ((CustomIsNewestFile(g_pLevelData, g_levelSize) || g_mission > COOP_CUSTOM+NEWCUSTOM) && !(g_player[player].know & HELLO_NEWEST)) ||
		 ((CustomIsLatestFile(g_pLevelData, g_levelSize) || CoopIsOwnHub()) && !(g_player[player].know & HELLO_LATEST)) ||
		 (CustomIsTurnedFile(g_pLevelData, g_levelSize) && !(g_player[player].know & HELLO_TURNED)) )
	{
		// His version would have other bombs in it, and lose the connection.
		if ( !(g_player[player].know & HELLO_TOLD) )  PushEvent(COOPEVENT_OLD, player);
		g_player[player].know |= HELLO_TOLD;
		return;
	}
	ChooseStarts(player);
	if ( !SendLevel(player) )  return;
	g_player[player].bJoin  = TRUE;
	g_player[player].bReady = FALSE;
	g_player[player].bPush  = FALSE;
}

// Host: he has just left the battle, and doesn't have the level any more. Those who were coming in go back to the
// lobby.

static void StopEntering()
{
	MsgOut	msg = { COOPMSG_OUT, g_level, COOPOUT_LEFT, 0 };
	int		i;

	for ( i=1 ; i<MAXCOOP && g_player[0].bAway ; i++ )
	{
		if ( !g_player[i].bJoin )  continue;
		g_player[i].bJoin = FALSE;
		msg.player = i;
		LinkSend(i, &msg, sizeof(msg), TRUE);
	}
}

BOOL CoopIsEntering()
{
	return g_bEntering;
}

int CoopGetEntering()
{
	int		i;

	if ( !g_bHost || g_state != COOP_PLAY )  return -1;
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && g_player[i].bJoin && g_player[i].bReady )  return i;
	}
	return -1;
}

// bBack: he had no life left, and is there again.

static void InitSamples(int player, BOOL bBack)
{
	g_player[player].nbSample = 0;
	g_player[player].bNew     = FALSE;
	g_player[player].late     = 1.0*g_speed;
	g_player[player].delay    = 2.5*g_speed;
	ShareEnter(player, bBack);
}

// pState is how the level is after CoopGetStep() steps. What this computer has got from the others but has not
// done yet comes behind it.

void CoopSendState(int player, const void* pState, int size)
{
	MsgState	msg;
	BYTE*		pBuffer;
	int			i;

	if ( !g_bHost || g_state != COOP_PLAY || !CoopIsPlayer(player) || !g_player[player].bJoin )  return;
	if ( size <= 0 || size+sizeof(msg) > LINK_MAXSURE )  return;
	pBuffer = (BYTE*)malloc(sizeof(msg)+size);
	if ( pBuffer == NULL )  return;

	ZeroMemory(&msg, sizeof(msg));
	msg.type  = COOPMSG_STATE;
	msg.level = g_level;
	msg.step  = g_step;
	msg.size  = size;
	FillClock(&msg.clock);
	memcpy(pBuffer, &msg, sizeof(msg));
	memcpy(pBuffer+sizeof(msg), pState, size);
	LinkSend(player, pBuffer, sizeof(msg)+size, TRUE);
	free(pBuffer);

	g_player[player].bJoin = FALSE;
	g_player[player].bAway = FALSE;
	g_nbChest[player] = max(g_nbChest[player], 0);
	g_player[player].bOut  = g_bBattle;		// he can only look at the others
	InitSamples(player);
	g_nbOut[player] = 0;
	for ( i=0 ; i<g_nbWait ; i++ )  AddOut(player, &g_pWait[i]);
	for ( i=0 ; i<MAXCOOP ; i++ )  g_player[i].bNew |= (g_player[i].nbSample != 0);	// he sees them at once
	PushEvent(COOPEVENT_ENTER, player);
	SendLobby();
}

// Host: a pause can be in the middle of a step, but only at its end is it clear how the level is. For somebody who
// wants to come in, or if he saves it, all levels go on for one more step.

static void PushPause()
{
	int		player = CoopGetEntering();

	if ( player != -1 && g_player[player].bPush )  player = -1;
	if ( (player == -1 && !CoopSaveIsWaiting()) || !g_bPause || ShareIsLeaving() )  return;
	if ( g_levelClock != 0 && g_bWhole )  return;
	if ( GetClock()-GetOwnClock() >= (g_bWhole ? g_speed : 0.01) )  return;	// the level still goes on up to the pause
	if ( player != -1 )  g_player[player].bPush = TRUE;
	SetClock(GetOwnClock()+g_speed+0.001);
	SendClock();
}

static void ReceiveState(const BYTE* pData, int size)
{
	MsgState	msg;

	if ( size < sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( !g_bEntering || g_state != COOP_WAIT || msg.level != g_level || g_pState != NULL )  return;
	if ( msg.size != size-(int)sizeof(msg) || msg.size <= 0 )  return;
	if ( msg.step < 0 || msg.clock.step < 0 || msg.clock.part >= STEPONE )  return;

	g_pState = (BYTE*)malloc(msg.size);
	if ( g_pState == NULL )  return;
	memcpy(g_pState, pData+sizeof(msg), msg.size);
	g_stateSize = msg.size;
	g_stateHead = msg;
	g_stateTime = GetTime();
	PushEvent(COOPEVENT_STATE);
}

const void* CoopTakeState(int* pSize)
{
	*pSize = g_stateSize;
	return g_pState;
}

// The level is now as it was then: it goes on from there, and catches up with the host.

void CoopEntered()
{
	Clock	clock = g_stateHead.clock;
	double	now;

	if ( g_pState == NULL || g_state != COOP_WAIT )  return;
	ChangeSpeed(UnpackSpeed(clock.speed));
	g_bPause = (clock.bPause != 0);
	now = clock.step + (double)clock.part/STEPONE;
	if ( !g_bPause )  now += (GetTime()-g_stateTime+max(LinkGetPing(0), 0)/2.0)*g_speed/50.0;
	g_step  = g_stateHead.step;
	g_part  = 0;
	g_state = COOP_PLAY;
	SetClock(now);
	g_bClock = TRUE;
	g_timeSend = g_timeDelay = GetTime();
	g_player[g_self].bOut = g_bLate = g_bBattle;
	if ( g_bReplay )  g_player[g_self].bOut = TRUE;
	InitSamples(g_self);
	RecordLevel(&g_stateHead);
	FreeState();
	SendDied(0);
	PushEvent(COOPEVENT_ENTER, g_self);
}

/////////////////////////////////////////////////////////////////////////////
// The level that is chosen in the lobby

enum { OLDER_NOT, OLDER_TURNED, OLDER_LATEST, OLDER_NEWEST };		// he knows everything, he doesn't know HELLO_TURNED, not HELLO_LATEST, and not HELLO_NEWEST either

// To this one, or to all (-1), but only to those whose version is as old as that.

static BOOL IsPreviewFor(int i, int player, int older)
{
	if ( !g_player[i].bPresent || (player != -1 && player != i) || GetMissionFor(i) != g_mission )  return FALSE;
	return older == ((g_player[i].know & HELLO_TURNED) ? OLDER_NOT : (g_player[i].know & HELLO_LATEST) ? OLDER_TURNED : (g_player[i].know & HELLO_NEWEST) ? OLDER_LATEST : OLDER_NEWEST);
}

static void SendPreviewTo(int player, const void* pLevel, int sizeLevel, const BYTE* pPacked, int packed, int older)
{
	MsgPreview	msg;
	BYTE*		pBuffer;
	BOOL		bOld = FALSE, bNew;
	int			i, size;

	bNew = CustomIsNewFile(pLevel, sizeLevel);
	pBuffer = (BYTE*)malloc(sizeof(msg)+packed);
	if ( pBuffer == NULL )  return;
	msg.type    = COOPMSG_PREVIEW;
	msg.mission = g_previewMission;
	msg.size    = packed;
	memcpy(pBuffer, &msg, sizeof(msg));
	memcpy(pBuffer+sizeof(msg), pPacked, packed);
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( !IsPreviewFor(i, player, older) )  continue;
		if ( (g_player[i].know & HELLO_LARGE) && (!bNew || (g_player[i].know & HELLO_PAINT)) )  LinkSend(i, pBuffer, sizeof(msg)+packed, TRUE);
		else  bOld = TRUE;
	}
	if ( bOld && bNew )		// version 1.5 shows it without the colors, and leaves out the blocks that it doesn't know
	{
		size = LevelIsBig(pLevel) ? 0 : LevelGetPaint(pBuffer+sizeof(msg), packed);
		if ( size == 0 )  size = packed;
		((MsgPreview*)pBuffer)->size = size;
		for ( i=1 ; i<MAXCOOP ; i++ )
		{
			if ( !IsPreviewFor(i, player, older) || (g_player[i].know & (HELLO_LARGE|HELLO_PAINT)) != HELLO_LARGE )  continue;
			LinkSend(i, pBuffer, sizeof(msg)+size, TRUE);
		}
	}
	if ( bOld )		// an older version at least shows the first objects
	{
		((MsgPreview*)pBuffer)->size = LevelGetSize(pBuffer+sizeof(msg), 0);	// of a large level, its upper left part
		CustomRemove(pBuffer+sizeof(msg));
		for ( i=1 ; i<MAXCOOP ; i++ )
		{
			if ( !IsPreviewFor(i, player, older) || (g_player[i].know & HELLO_LARGE) )  continue;
			LinkSend(i, pBuffer, sizeof(msg)+((MsgPreview*)pBuffer)->size, TRUE);
		}
	}
	free(pBuffer);
}

static void SendPreviewOlder(int player, int older)
{
	BYTE	*pLevel, *pPacked;
	int		i, packed, size, tune;

	for ( i=1 ; i<MAXCOOP && !IsPreviewFor(i, player, older) ; i++ );
	if ( i == MAXCOOP )  return;
	tune = (older == OLDER_NEWEST) ? LevelGetTail(g_pPreview, g_previewSize) : 0;
	size = g_previewSize-tune;
	if ( (older == OLDER_NEWEST) ? !CustomIsNewestFile(g_pPreview, g_previewSize) : (older == OLDER_LATEST) ? !CustomIsLatestFile(g_pPreview, g_previewSize) : !CustomIsTurnedFile(g_pPreview, g_previewSize) )
	{
		SendPreviewTo(player, g_pPreview, size, g_pPreviewPacked, g_previewPacked-tune, older);
		return;
	}
	pLevel = (BYTE*)malloc(size);		// version 1.64 gets it with usual bombs and chests, version 1.72 without the gravity machines and the doors to other levels, version 1.73 without those in other directions and the cannons
	if ( pLevel == NULL )  return;
	memcpy(pLevel, g_pPreview, size);
	if ( older == OLDER_NEWEST )       CustomRemoveNewest(pLevel, size);
	else if ( older == OLDER_LATEST )  CustomRemoveLatest(pLevel, size);
	else                               CustomRemoveTurned(pLevel, size);
	pPacked = LevelPack(pLevel, size, &packed);
	if ( pPacked != NULL )  SendPreviewTo(player, pLevel, size, pPacked, packed, older);
	free(pPacked);
	free(pLevel);
}

static void SendPreview(int player)
{
	if ( g_pPreview == NULL )  return;
	SendPreviewTo(player, g_pPreview, g_previewSize, g_pPreviewPacked, g_previewPacked, OLDER_NOT);
	SendPreviewOlder(player, OLDER_TURNED);
	SendPreviewOlder(player, OLDER_LATEST);
	SendPreviewOlder(player, OLDER_NEWEST);
}

#define MAXSENDING		300000		// bytes, some usual levels

static BOOL KeepPreview(int mission, const void* pLevel, int size)
{
	FreePreview();
	if ( pLevel == NULL || size <= 0 )  return FALSE;
	g_pPreviewPacked = LevelPack(pLevel, size, &g_previewPacked);
	g_pPreview = (BYTE*)malloc(size);
	if ( g_pPreview == NULL || g_pPreviewPacked == NULL || g_previewPacked+sizeof(MsgPreview) > LINK_MAXSURE )
	{
		FreePreview();
		return FALSE;
	}
	memcpy(g_pPreview, pLevel, size);
	g_previewSize    = size;
	g_previewMission = mission;
	return TRUE;
}

// Does somebody still wait for so much that another level should come later? A large one can take some seconds.

BOOL CoopIsSending()
{
	int		i;

	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_player[i].bPresent && !g_bReplay && g_pLink->GetBacklog(i) > MAXSENDING )  return TRUE;
	}
	return FALSE;
}

void CoopSetPreview(int mission, const void* pLevel, int size)
{
	if ( CoopIsHost() && KeepPreview(mission, pLevel, size) )  SendPreview(-1);
}

const void* CoopGetPreview(int mission, int* pSize)
{
	*pSize = g_previewSize;
	return (mission == g_previewMission) ? g_pPreview : NULL;
}

static void ReceivePreview(const BYTE* pData, int size)
{
	MsgPreview	msg;
	BYTE*		pLevel;
	int			sizeLevel;
	BOOL		bOK;

	if ( size < sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( msg.size != size-(int)sizeof(msg) || msg.size > LINK_MAXSURE )  return;
	if ( msg.mission <= COOP_CUSTOM || msg.mission > COOP_CUSTOM+NBCUSTOM )  return;
	pLevel = LevelUnpack(pData+sizeof(msg), msg.size, &sizeLevel);
	bOK = KeepPreview(msg.mission, pLevel, sizeLevel);
	free(pLevel);
	if ( !bOK )  return;
	if ( CoopCheckLevel(g_pPreview, g_previewSize) )  PushEvent(COOPEVENT_PREVIEW);
	else                                              FreePreview();
}

/////////////////////////////////////////////////////////////////////////////
// The messages

// A level that comes from another computer: nothing in it may lead the game out of its tables. All that
// can be in a level of the games stays as it is.

static BOOL CheckPos(POINT* pPos, POINT dim)
{
	POINT	pos = *pPos;

	pPos->x = min(max(pPos->x, -DIMOBJX), dim.x*DIMOBJX-1);
	pPos->y = min(max(pPos->y, -DIMOBJY), dim.y*DIMOBJY-1);
	return pos.x == pPos->x && pos.y == pPos->y;
}

BOOL CoopCheckDesc(void* pData)
{
	DescFile*	pDesc = (DescFile*)pData;
	POINT		dim = LevelGetDim(pDesc);
	int			i;

	LevelSetDim(pDesc, dim);

	pDesc->name[sizeof(pDesc->name)-1] = 0;
	pDesc->dimDecor.x = (pDesc->dimDecor.x == 0) ? 0 : dim.x;
	pDesc->dimDecor.y = (pDesc->dimDecor.y == 0) ? 0 : dim.y;
	pDesc->music  = min(max(pDesc->music, 0), 50);
	pDesc->region = min(max(pDesc->region, 0), REGION_FIRST+NBREGION_FIRST-1);
	CheckPos(&pDesc->posDecor, dim);
	for ( i=0 ; i<4 ; i++ )
	{
		CheckPos(&pDesc->blupiPos[i], dim);
		if ( pDesc->blupiDir[i] != DIR_LEFT )  pDesc->blupiDir[i] = DIR_RIGHT;
	}

	GetLevelTeams(pDesc);

	// Another version has less in it, see CDecor::Read.
	return pDesc->majRev == 1 && pDesc->minRev >= 2;
}

BOOL CoopCheckLevel(BYTE* pData, int size)
{
	FileCell*	pCell;
	MoveObject*	pObject;
	int			i;

	if ( size != LevelGetSize(pData, size) )  return FALSE;
	if ( !CoopCheckDesc((DescFile*)pData) )  return FALSE;

	pCell = (FileCell*)(pData+sizeof(DescFile));
	for ( i=0 ; i<2*LevelGetNbCell(pData) ; i++ )
	{
		if ( !BlockIsKnown(pCell[i].icon) )  pCell[i].icon = -1;
	}

	for ( i=0 ; i<LevelGetNbObject(pData, size) ; i++ )
	{
		pObject = LevelGetObject(pData, i);
		if ( pObject->type == 0 )
		{
			ZeroMemory(pObject, sizeof(MoveObject));
			continue;
		}
		if ( pObject->type < 0 || pObject->type > ((i < OLDOBJECT) ? TYPE_BOMBEPERSO4 : TYPE_BOMBEPERSO8) ||
			 pObject->channel < 0 || pObject->channel > CHMAX || pObject->icon < 0 ||
			 !CheckPos(&pObject->posStart, LevelGetDim(pData)) || !CheckPos(&pObject->posEnd, LevelGetDim(pData)) )
		{
			pObject->type = 0;
			continue;
		}
		pObject->stepAdvance   = max(pObject->stepAdvance, 1);
		pObject->stepRecede    = max(pObject->stepRecede, 1);
		pObject->timeStopStart = max(pObject->timeStopStart, 0);
		pObject->timeStopEnd   = max(pObject->timeStopEnd, 0);
		CustomCheck(pObject);
		pObject->posCurrent = pObject->posStart;
	}
	return TRUE;
}

static BOOL IsMission(int game, int mission)
{
	if ( g_bReplay && !ReplayIsRecord() )  return TRUE;
	if ( mission > COOP_CUSTOM && mission <= COOP_CUSTOM+NBCUSTOM )  return TRUE;
	if ( g_bBattle )  return mission > COOP_BATTLE && mission <= COOP_BATTLE+CoopGetNbBattle(game);
	return mission > 0 && mission < COOP_BATTLE;
}

static void ReceiveLevel(const BYTE* pData, int size)
{
	MsgLevel	msg;
	BOOL		bEntering = g_bEntering;
	const BYTE*	pLevel = pData+sizeof(msg);

	if ( size < sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( msg.size != size-(int)sizeof(msg) || msg.size > LINK_MAXSURE )  return;
	if ( g_bReplay )  pLevel = ReplayGetLevel(&msg.size);
	if ( !IsMission(msg.game, msg.mission) )  return;
	if ( !TakeLevel(pLevel, msg.size) )
	{
		FreeLevel();
		return;
	}
	if ( !CoopCheckLevel(g_pLevelData, g_levelSize) )
	{
		FreeLevel();
		return;
	}

	if ( msg.mission > COOP_CUSTOM && !g_bReplay )  KeepPreview(msg.mission, g_pLevelData, g_levelSize);	// for the lobby after it
	g_level   = msg.level;
	g_game    = (msg.game == GAME_FIRST) ? GAME_FIRST : GAME_SECOND;
	g_mission = msg.mission;
	g_options = msg.options;
	g_speed   = UnpackSpeed(msg.speed);
	g_bLevelOriginal = msg.bOriginal != 0;
	g_bHub    = msg.hub != 0;
	if ( g_bHub )  g_hubSave = min(msg.hub, MAXGAMER);
	g_bAllDoors = msg.bAllDoors != 0;
	g_lives   = min(msg.lives, COOP_MAXLIVES);
	g_bRefill = msg.bRefill != 0;
	g_bLost   = msg.bLost != 0;
	memcpy(g_doors, msg.doors, sizeof(g_doors));
	g_bHubDoors = g_bHub && !g_bBattle && g_mission < COOP_CUSTOM;
	g_hubGame = g_game;
	memcpy(g_startTeam, msg.team, sizeof(g_startTeam));
	FreeState();
	g_bEntering = msg.bJoin != 0;
	if ( g_bEntering )  g_player[g_self].bIdle = FALSE;	// a level that the host has saved: see Start
	g_player[g_self].bAway = FALSE;
	InitLevel();
	g_bLate = g_bEntering && g_bBattle;		// it can be over before he is there
	PushEvent(COOPEVENT_LEVEL);
	if ( bEntering && !g_bEntering )  PushEvent(COOPEVENT_ENTER, g_self);	// the group has gone to this one before he was there
}

static void ReceiveLobby(const BYTE* pData, int size)
{
	MsgLobby	msg;
	int			i;

	if ( size != sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( !IsMission(msg.game, msg.mission) )  return;

	g_options = msg.options;
	g_bHostRuns = msg.bRunning != 0;
	g_bKeep   = (msg.player[0].bPresent & LOBBY_KEEP) != 0;
	g_bHostLarge = (msg.player[0].bPresent & LOBBY_LARGE) != 0;
	g_bAllSwarm  = (msg.player[0].bPresent & LOBBY_SWARM) != 0;
	g_bHostPaint = (msg.player[0].bPresent & LOBBY_PAINT) != 0;
	g_bHostNewest = (msg.player[0].bPresent & LOBBY_NEWEST) != 0;
	g_bHostLatest = (msg.player[0].bPresent & LOBBY_LATEST) != 0;
	g_bHostTurned = (msg.player[0].color & HELLOCOLOR_TURNED) != 0;
	g_bHostFar    = (msg.player[0].color & HELLOCOLOR_FAR) != 0;
	if ( !CoopIsRunning() )  g_lives = min(msg.lives, COOP_MAXLIVES);
	if ( g_state == COOP_LOBBY )
	{
		g_game    = (msg.game == GAME_FIRST) ? GAME_FIRST : GAME_SECOND;
		g_mission = msg.mission;
	}
	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( !msg.player[i].bPresent )
		{
			if ( g_player[i].bPresent && i != g_self )  PushEvent(COOPEVENT_LEAVE, i, 0, g_player[i].name);
			ClearPlayer(i);
			JointLeft(i);
			continue;
		}
		if ( !g_player[i].bPresent )
		{
			ClearPlayer(i);
			g_player[i].bPresent = TRUE;
			if ( i != g_self )  PushEvent(COOPEVENT_JOIN, i);
		}
		msg.player[i].name[COOP_NAME] = 0;
		CopyText(g_player[i].name, msg.player[i].name, COOP_NAME);
		g_player[i].color      = msg.player[i].color%MAXCOLOR;
		g_player[i].bFirstGame = msg.player[i].bFirstGame;
		g_player[i].team       = msg.player[i].team%NBTEAM;
		g_player[i].bTick      = msg.player[i].bTick != 0;
		if ( i == g_self && CoopIsRunning() )  continue;	// he knows the rest before the host
		g_player[i].bIdle = (msg.player[i].bOut & LOBBY_IDLE) != 0 && !g_bBattle;
		if ( CoopIsRunning() && g_player[i].bAway && !msg.player[i].bAway )
		{
			InitSamples(i);
			PushEvent(COOPEVENT_ENTER, i);
		}
		g_player[i].bOut  = msg.player[i].bOut != 0;
		g_player[i].bAway = msg.player[i].bAway != 0;
	}
	RecordLobby(g_step);
	PushEvent(COOPEVENT_LOBBY);
}

// Messages for the host.

static void ReceiveHost(int peer, const BYTE* pData, int size)
{
	MsgHello	hello;
	int			know;
	MsgChat		chat;
	MsgFinish	finish;
	MsgFinishHub	finishHub;
	MsgOut		out;
	MsgDied		died;
	MsgByte		msg;

	if ( pData[0] == COOPMSG_HELLO && size == sizeof(hello) && !g_player[peer].bPresent )
	{
		memcpy(&hello, pData, sizeof(hello));
		know = (BYTE)hello.name[COOP_NAME];
		if ( hello.color & HELLOCOLOR_LATEST )  know |= HELLO_LATEST;
		if ( hello.color & HELLOCOLOR_TURNED )  know |= HELLO_TURNED;
		if ( hello.color & HELLOCOLOR_FAR )     know |= HELLO_FAR;
		hello.name[COOP_NAME] = 0;
		if ( g_bHelloBattle[peer] != g_bBattle )	// the host has switched since then
		{
			msg.type  = COOPMSG_MODE;
			msg.value = g_bBattle != FALSE;
			if ( know & HELLO_MODE )  LinkSend(peer, &msg, sizeof(msg), TRUE);
			else
			{
				g_pLink->Kick(peer);	// he can come again, but not with the wrong lobby
				return;
			}
		}
		AddPlayer(peer, hello.name, hello.color, hello.bFirstGame != 0);
		g_player[peer].know = know;
		g_timeHello[peer] = 0;
		CheckGame();
		PushEvent(COOPEVENT_JOIN, peer);
		SendLobby();
		SendLobbyNow();		// he must know who is there before anything else
		SendPreview(peer);
		JointJoin(peer);
	}
	if ( !g_player[peer].bPresent )  return;
	if ( pData[0] == COOPMSG_JOINT )
	{
		JointReceive(peer, pData, size);
		return;
	}
	if ( pData[0] == COOPMSG_COPY )
	{
		HubCopyReceive(peer, pData, size);
		return;
	}

	if ( pData[0] == COOPMSG_CHAT && size == sizeof(chat) )
	{
		memcpy(&chat, pData, sizeof(chat));
		chat.text[COOP_TEXT] = 0;
		SendChat(peer, chat.text);
	}
	if ( pData[0] == COOPMSG_ACTION )
	{
		ReceiveActions(peer, pData, size);
		return;
	}
	if ( pData[0] == COOPMSG_FINISH && size == sizeof(finish) )
	{
		memcpy(&finish, pData, sizeof(finish));
		if ( g_bBattle || finish.level != g_level || g_state != COOP_PLAY || finish.way > COOPWAY_DOOR || g_player[peer].bOut )  return;
		Finish(peer, finish.way, finish.number);
		return;
	}
	if ( pData[0] == COOPMSG_FINISH && size == sizeof(finishHub) )
	{
		memcpy(&finishHub, pData, sizeof(finishHub));
		if ( !CoopIsOwnHub() || finishHub.finish.level != g_level || g_state != COOP_PLAY || finishHub.finish.way > COOPWAY_DOOR || g_player[peer].bOut )  return;
		Finish(peer, finishHub.finish.way, finishHub.door);
		return;
	}
	if ( pData[0] == COOPMSG_OUT && size == sizeof(out) )
	{
		memcpy(&out, pData, sizeof(out));
		if ( out.reason == COOPOUT_IDLE )  SetIdle(peer, TRUE);
		else if ( out.level == g_level && out.reason < COOPOUT_MAX )  SetOut(peer, out.reason);
		return;
	}
	if ( (pData[0] == COOPMSG_REVIVE || pData[0] == COOPMSG_BACK) && size == sizeof(out) )
	{
		memcpy(&out, pData, sizeof(out));
		if ( out.type == COOPMSG_BACK && g_player[peer].bIdle )  SetIdle(peer, FALSE);
		if ( out.level != g_level )  return;
		if ( out.type == COOPMSG_BACK )  SetBack(peer);
		else if ( CoopIsInLevel(peer) )  Revive(peer);
		return;
	}

	if ( pData[0] == COOPMSG_DIED && size == sizeof(died) )
	{
		memcpy(&died, pData, sizeof(died));
		if ( died.level == g_level && CoopIsRunning() )  g_nbDied[peer] = max(g_nbDied[peer], 0)+(died.nb != 0);
		return;
	}

	if ( size != sizeof(msg) )  return;
	memcpy(&msg, pData, sizeof(msg));
	if ( msg.type == COOPMSG_COLOR )  ChangeColor(peer);
	if ( msg.type == COOPMSG_ENTER )  Enter(peer);
	if ( msg.type == COOPMSG_TEAM )  ChangeTeam(peer);
	if ( msg.type == COOPMSG_TICK )  ChangeTick(peer, msg.value != 0);
	if ( msg.type == COOPMSG_READY && msg.value == g_level )
	{
		g_player[peer].bReady = TRUE;
	}
}

// Messages of the host.

static void ReceivePlayer(const BYTE* pData, int size)
{
	MsgChat		chat;
	MsgByte		msg;
	MsgClock	clock;
	MsgEnd		end;
	MsgResult	result;
	MsgOut		out;

	if ( pData[0] == COOPMSG_COPY )
	{
		HubCopyReceive(0, pData, size);
		return;
	}

	// What this player has done himself was already recorded then.
	if ( size == sizeof(out) )  memcpy(&out, pData, sizeof(out));
	if ( pData[0] == COOPMSG_CHAT ? size == sizeof(chat) : size == sizeof(out) && out.level == g_level && (out.player != g_self || out.type == COOPMSG_REVIVE) )
	{
		RecordOut(pData, size);
	}

	switch ( pData[0] )
	{
		case COOPMSG_JOINT:
			JointReceive(0, pData, size);
			break;

		case COOPMSG_LOBBY:
			ReceiveLobby(pData, size);
			break;

		case COOPMSG_LEVEL:
			ReceiveLevel(pData, size);
			break;

		case COOPMSG_CHAT:
			if ( size != sizeof(chat) )  break;
			memcpy(&chat, pData, sizeof(chat));
			chat.text[COOP_TEXT] = 0;
			if ( chat.player < MAXCOOP )  PushEvent(COOPEVENT_CHAT, chat.player, 0, chat.text);
			break;

		case COOPMSG_GO:
			if ( size != sizeof(msg) )  break;
			memcpy(&msg, pData, sizeof(msg));
			if ( msg.value != g_level || g_state != COOP_WAIT || g_bEntering )  break;
			Go();
			SetClock(max(LinkGetPing(0), 0)*g_speed/100.0);
			break;

		case COOPMSG_CLOCK:
			if ( size != sizeof(clock) )  break;
			memcpy(&clock, pData, sizeof(clock));
			if ( clock.level == g_level && g_state == COOP_PLAY )  ReceiveClock(&clock.clock);
			break;

		case COOPMSG_ACTIONS:
			ReceiveActions(0, pData, size);
			break;

		case COOPMSG_END:
			if ( size != sizeof(end) )  break;
			memcpy(&end, pData, sizeof(end));
			if ( end.level == g_level && end.player < MAXCOOP && CoopIsRunning() )  End(end.reason, end.player);
			break;

		case COOPMSG_RESULT:
			if ( size != sizeof(result) )  break;
			memcpy(&result, pData, sizeof(result));
			if ( result.level == g_level && CoopIsRunning() && !g_bBattle )  TakeResult(&result);
			break;

		case COOPMSG_OUT:
			if ( size != sizeof(out) )  break;
			memcpy(&out, pData, sizeof(out));
			if ( out.level != g_level || out.player >= MAXCOOP || out.reason >= COOPOUT_MAX || !CoopIsRunning() )  break;
			if ( out.player == g_self && out.reason == COOPOUT_LOST && CoopIsPlaying() )  break;	// see CoopOut. Perhaps he is already back
			if ( out.reason == COOPOUT_IDLE && (out.player == g_self || g_bBattle) )  break;	// he knows it already
			g_player[out.player].bOut = TRUE;
			if ( out.reason == COOPOUT_IDLE )
			{
				g_player[out.player].bIdle = TRUE;
				PushEvent(COOPEVENT_OUT, out.player, out.reason);
				break;
			}
			if ( out.reason != COOPOUT_LOST )  g_player[out.player].bAway = TRUE;
			if ( out.player == g_self && out.reason != COOPOUT_LOST )  FreeState();	// see StopEntering
			PushEvent(COOPEVENT_OUT, out.player, out.reason);
			break;

		case COOPMSG_REVIVE:
		case COOPMSG_BACK:
			if ( size != sizeof(out) )  break;
			memcpy(&out, pData, sizeof(out));
			if ( out.level != g_level || out.player >= MAXCOOP || g_state != COOP_PLAY || g_bBattle )  break;
			if ( out.type == COOPMSG_REVIVE )
			{
				PushEvent(COOPEVENT_REVIVE, out.player);
			}
			else if ( out.player != g_self && g_player[out.player].bOut )
			{
				if ( g_player[out.player].bIdle )  PushEvent(COOPEVENT_BACK, out.player);
				g_player[out.player].bOut = g_player[out.player].bIdle = FALSE;
				InitSamples(out.player, TRUE);
			}
			break;

		case COOPMSG_WAKE:
			if ( size != sizeof(out) )  break;
			memcpy(&out, pData, sizeof(out));
			if ( out.level == g_level && out.player == g_self && CoopIsIdle(g_self) )  PushEvent(COOPEVENT_WAKE);
			break;

		case COOPMSG_STATE:
			ReceiveState(pData, size);
			break;

		case COOPMSG_PREVIEW:
			ReceivePreview(pData, size);
			break;

		case COOPMSG_MODE:
			if ( size != sizeof(msg) || g_state != COOP_LOBBY )  break;
			memcpy(&msg, pData, sizeof(msg));
			TakeMode(msg.value != 0);
			g_mission = 0;		// COOPMSG_LOBBY comes right behind it
			break;
	}
}

static void ReceiveFast(int peer, const BYTE* pData, int size)
{
	MsgMove		move;
	MsgMoves	moves;
	MsgMoves2	moves2;
	int			i, pos;

	if ( pData[0] == COOPMSG_JOINT )
	{
		if ( g_player[peer].bPresent )  JointReceive(peer, pData, size);
		return;
	}
	if ( g_state != COOP_PLAY )  return;

	if ( g_bHost )
	{
		if ( size < sizeof(move) )  return;
		memcpy(&move, pData, sizeof(move));
		if ( move.type != COOPMSG_MOVE || move.level != g_level )  return;
		if ( move.nb > NBSEND || size != sizeof(move)+move.nb*sizeof(CoopSample) )  return;
		ReceiveSamples(peer, pData+sizeof(move), move.nb);
		return;
	}

	if ( size < sizeof(moves) )  return;
	memcpy(&moves, pData, sizeof(moves));
	if ( moves.type != COOPMSG_MOVES || moves.level != g_level )  return;
	ReceiveClock(&moves.clock);
	pos = sizeof(moves);
	for ( i=0 ; i<moves.nbPlayer ; i++ )
	{
		if ( pos+(int)sizeof(moves2) > size )  return;
		memcpy(&moves2, pData+pos, sizeof(moves2));
		pos += sizeof(moves2);
		if ( moves2.player >= MAXCOOP || moves2.nb > NBSEND )  return;
		if ( pos+moves2.nb*(int)sizeof(CoopSample) > size )  return;
		ReceiveSamples(moves2.player, pData+pos, moves2.nb);
		pos += moves2.nb*sizeof(CoopSample);
	}
}

static void PeerLeave(int peer)
{
	char	name[COOP_NAME+1];
	int		end;
	BOOL	bRemoved;

	if ( !g_bHost )
	{
		end = g_pLink->GetEnd();
		CoopClose();
		PushEvent(COOPEVENT_LOST, 0, end);
		return;
	}
	if ( peer < 1 || peer >= MAXCOOP )  return;
	g_timeHello[peer] = 0;
	bRemoved = g_bRemoved[peer];
	g_bRemoved[peer] = FALSE;
	if ( !g_player[peer].bPresent )  return;
	strcpy(name, g_player[peer].name);
	Release(peer);
	ClearPlayer(peer);
	JointLeft(peer);
	HubSendLeft(peer);
	g_nbOut[peer] = 0;
	PushEvent(COOPEVENT_LEAVE, peer, bRemoved, name);
	SendLobby();
	CheckOut();
}

// Everything else comes with PeerLeave, like for somebody who goes away himself.

void CoopRemove(int player)
{
	if ( !g_bHost || g_state == COOP_OFF || player < 1 || player >= MAXCOOP )  return;
	if ( !g_player[player].bPresent || g_bRemoved[player] || !g_pLink->IsPeer(player) )  return;

	memmove(g_removed[1], g_removed[0], (COOP_REMOVED-1)*sizeof(g_removed[0]));
	strcpy(g_removed[0], g_player[player].name);
	g_nbRemoved ++;
	g_bRemoved[player] = TRUE;
	g_pLink->Ban(player);
}

int CoopGetNbRemoved()
{
	return CoopIsHost() ? g_nbRemoved : 0;
}

const char* CoopGetRemoved(int index)
{
	return (index >= 0 && index < min(CoopGetNbRemoved(), COOP_REMOVED)) ? g_removed[index] : NULL;
}

void CoopLetBack()
{
	if ( !CoopIsHost() )  return;
	g_nbRemoved = 0;
	g_pLink->Unban();
}

// The next message, for a demo from its recording. The level must be there before the ones that follow it.

static int Receive(int* pPeer, BYTE* pData, int* pSize)
{
	int		size = *pSize;
	BOOL	bSure;

	if ( !g_bReplay )  return g_pLink->Receive(pPeer, pData, pSize);

	*pPeer = 0;
	while ( g_state != COOP_WAIT || g_player[g_self].bReady )
	{
		*pSize = size;
		if ( !ReplayGet((g_state == COOP_PLAY) ? g_step : -REPLAYLEAD, pData, pSize, &bSure) )  break;
		if ( pData[0] != REPLAY_VIEW )  return bSure ? LINKEVENT_SURE : LINKEVENT_FAST;
		WatchTold(pData[1]);
	}
	*pSize = 0;
	return LINKEVENT_NONE;
}

// Must be called for every picture.

void CoopUpdate()
{
	static BYTE		buffer[LINK_MAXSURE];
	int				event, peer, size, i;

	if ( g_state == COOP_OFF )  return;

	while ( g_state != COOP_OFF && g_pState == NULL )	// what comes behind the state needs a level that has taken it
	{
		size = sizeof(buffer);
		event = Receive(&peer, buffer, &size);
		if ( event == LINKEVENT_NONE )  break;
		if ( event == LINKEVENT_JOIN && g_bHost )
		{
			NetSendWelcome(g_pLink, peer, g_bBattle ? NETKIND_BATTLE : NETKIND_COOP);
			if ( peer > 0 && peer < MAXCOOP )
			{
				g_timeHello[peer] = GetTime();
				g_bHelloBattle[peer] = g_bBattle;
			}
		}
		if ( event == LINKEVENT_LEAVE )  PeerLeave(peer);
		if ( size < 1 || peer < 0 || peer >= MAXCOOP )  continue;
		if ( event == LINKEVENT_SURE )
		{
			if ( g_bHost )  ReceiveHost(peer, buffer, size);
			else            ReceivePlayer(buffer, size);
		}
		if ( event == LINKEVENT_FAST )  ReceiveFast(peer, buffer, size);
	}
	if ( g_state == COOP_OFF )  return;

	// Somebody who is connected but doesn't say who he is would take a place from the others.
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( g_bHost && g_timeHello[i] != 0 && GetTime()-g_timeHello[i] > DELAYHELLO )
		{
			g_timeHello[i] = 0;
			if ( !g_player[i].bPresent )  g_pLink->Kick(i);
		}
	}
	SendLobbyNow();
	CheckReady();
	PushPause();
	UpdateDelay();
	JointUpdate();
	if ( g_state == COOP_PLAY )
	{
		for ( i=0 ; i<MAXCOOP ; i++ )  SendActions(i);
		if ( g_bHost )  SendMoves();
		else if ( CoopIsPlaying() && !g_player[g_self].bOut )  SendMove();
	}
}
