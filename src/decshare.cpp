// DecShare.cpp
//

#include <windows.h>
#include <limits.h>
#include <stdlib.h>
#include <math.h>
#include "cheats.h"
#include "chestdoor.h"
#include "dectables.h"
#include "decor.h"
#include "chest.h"
#include "deccustom.h"
#include "gravity.h"
#include "hubgame.h"
#include "misc.h"
#include "notice.h"
#include "npc.h"
#include "paint.h"
#include "record.h"
#include "replay.h"
#include "resource.h"
#include "share.h"
#include "step.h"
#include "submarine.h"
#include "view.h"
#include "watch.h"

// Not in the original: the level of several players. See share.h.

#define NBPLAYER		1000				// the players have so many numbers each for what they make, beginning at g_firstId
#define MAXLEVEL		(MAXMOVEOBJECT+1)
#define ID_NONE			0
#define ID_LOCAL		-1					// only on this computer
#define ID_NEW			-2					// just made by this player
#define CRATEHOLD		8					// steps until a crate is given back after it was pushed
#define CRATELATE		20					// so long can the last message of somebody be on its way who holds a crate
#define CRATEPUSH		5					// how fast one player pushes a crate in a step, see BlupiStep
#define CRATESOUND		10					// so many steps without it until the sound of a crate is played again for another player
#define CRATEMORE		2					// so much faster is it with each player more
#define CRATELET		15					// so many steps he lets another one take a crate who works to the same side
#define CRATEMOST		8					// but not faster than Blupi walks: so everybody can keep up and help
#define CRATEWAY		5					// how far a crate is pushed in a step
#define CRATENEAR		(DIMOBJX + DIMOBJX / 2)	// two crates of different players stop at most so far from each other
#define CRATEJUMP		(2 * DIMOBJX)		// further than this, a crate is not pushed any more: it is somewhere else
#define CRATEAHEAD		80					// so far can it go into somebody whose computer hasn't told that he was pushed
#define CRATEDEEP		8					// who is so far in a crate comes out of it, however this has happened
#define CRATEHELD		16					// a crate that comes so far into Blupi waits for him
#define CRATEHAND		7					// from Blupi to the crate that he pushes
#define OUTSIDE			16					// how fast Blupi comes out of a crate, in a step: to the side
#define OUTUP			32
#define CRATEOVER		16					// so high must a crate be beside him, otherwise he is just coming down on it
#define CRATEBACK		12					// the same from behind, when it goes away from him
#define SHIFTBACK		16					// how fast another player comes back to his real place, in a step
#define SHIFTWAIT		8					// so far does he wait for a crate that he moves with others, instead of going back
#define SHIFTCATCH		3					// how much faster than this crate can he be to come to it, in a step
#define FOLLOWSEND		4					// steps between two places of a homing bomb
#define DOORWIDTH		36					// between the first and the last Blupi at a door
#define DOORTELL		100					// steps until the others are told again that somebody is at a door
#define MAXDOOR			199					// see CDecor::IsWorld. In a hub of the host, it is up to HUBBACK
#define NBEARLY			32
#define MAXEARLY		200					// steps
#define MAXLATE			200
#define MAXADVANCE		5000				// steps of the longest way of an object
#define VEHICLENEAR		(5 * DIMOBJX)		// from the place of a vehicle: one that is left here is not needed
#define MAXVEHICLE		20					// vehicles that the players have left somewhere
#define KEEPFREE		10					// places in m_moveObject that the effects of the others leave free
#define NESTFIRSTID		(g_firstId + NBPLAYER * (MAXCOOP + 1))	// behind the numbers of the players: what comes out of the nests
#define MAXSWARMLATE	1200	// steps
#define MAXNEST			((SHRT_MAX - 1 - NESTFIRSTID) / NBNEST)

typedef struct
{
	int		serial;
	int		nb;					// 0: he doesn't push anything
	int		id[MAXMOVEOBJECT];
	int		x[MAXMOVEOBJECT];	// where they were when he took them
	int		offset;				// how far he has pushed them since then
	int		step;				// of the last push (own crates)
}
Grab;

enum // g_out
{
	OUT_NONE,
	OUT_LEFT,
	OUT_RIGHT,
	OUT_UP
};

BOOL			g_bShareMine = FALSE;

// The numbers of the objects depend on the level: all players must use the same ones, also in a message that comes before
// the level is there. With not more than OLDOBJECT places, they are like in the older versions, and with not more than
// OLDMOVEOBJECT like in those up to 1.64.
static int		g_nbLevel = OLDOBJECT + 1;		// the objects of the level have the numbers 1..g_nbLevel - 1
static int		g_firstId = NBPLAYER;			// behind them, those of the players

static BOOL		g_bShare = FALSE;
static int		g_id[MAXMOVEOBJECT];			// numbers of the objects in m_moveObject
static int		g_born[MAXMOVEOBJECT];			// step in which it has come out of a nest
static POINT	g_nestPos[MAXLEVEL];			// where the nests are
static int		g_swarm[MAXLEVEL];				// who has destroyed them, and when, see ShareSwarmIsFirst
static BYTE		g_swarmNumber[MAXLEVEL];
static BOOL		g_bSawOn[MAXLEVEL];				// the saws that move at the beginning of the level
static int		g_nestGone = 0;					// a nest that this player has just destroyed, see NestLost
static int		g_type[MAXMOVEOBJECT];			// what they were at the last look
static int		g_nextId;
static int		g_levelType[MAXLEVEL];
static BYTE		g_levelChest[MAXLEVEL];	// see chest.h
static BOOL		g_bGone[MAXLEVEL];
static int		g_keyUsed[NBKEY], g_keyCheat[NBKEY];
static BOOL		g_bKeyMore;						// does this level have more than the usual keys?
static Grid<int>	g_stamp;					// who has changed this block the last time, and when

// What the host has decided, in the same order for everybody. Known as soon as it arrives.
static int		g_holder[MAXLEVEL];				// who has this crate or homing bomb, or -1
static int		g_holderSerial[MAXLEVEL];
static int		g_holderX[MAXLEVEL];				// where the crate was when he took it
static int		g_truth[MAXLEVEL];				// the place of a crate nobody has, or -1: as in the level

// The last place in all these lists is for who looks at a demo (CoopReplay).

static Grab		g_grab[MAXCOOP + 1];			// the crates as they are shown, and those of this player
static int		g_serial;
static BOOL		g_bCancel;						// somebody else was faster
static BOOL		g_bGhost[MAXLEVEL];
static int		g_out;							// how Blupi comes out of a crate: OUT_LEFT...
static int		g_against;						// the last step when he has pushed or pulled a crate that somebody else has
static int		g_againstId;					// this crate
static int		g_let;							// so many steps he has already let another one take the crate
static int		g_crateHeard[MAXCOOP][2];		// the last step with the sound of pushing or pulling from each player
static int		g_crateWay[MAXCOOP + 1];			// where the crates of each player went at last, not 0
static int		g_shift[MAXCOOP + 1];				// how far the others are shown from their place, because of a crate
static int		g_atId[MAXCOOP];					// the crate that they push or pull together with somebody else, or -1
static int		g_atX[MAXCOOP];						// where it was
static int		g_atWay[MAXCOOP];					// where it goes
static int		g_atStep[MAXCOOP];					// the last step when it has moved
static int		g_shownX[MAXCOOP + 1];				// where they were shown
static POINT	g_target[MAXLEVEL];				// where a homing bomb of another player goes
static int		g_justOut;						// the number of the vehicle where Blupi has got out, or -1
static POINT	g_blupi;						// where Blupi was at the end of the last step

// The first one who has reached the goal, or -1. The others look at him.
static int		g_winner;
static int		g_watchTime;					// since when, in parts of a step, or -1
static POINT	g_watchFrom, g_watchPos;

// The door where each player is, or -1. All go through g_leave.
static int		g_door[MAXCOOP + 1];
static POINT	g_doorPos[MAXCOOP + 1];

// Everybody at the goal, see GoalWait.
static BOOL		g_goal[MAXCOOP + 1];				// he waits there
static BOOL		g_bTouched[MAXCOOP + 1];			// he was there, or still is
static POINT	g_goalPos[MAXCOOP + 1];				// his place
static int		g_goalStep[MAXCOOP + 1];			// when the others have read it
static int		g_goalNum;						// the object where this player waits, or has waited
static int		g_goalTime;						// since when
static int		g_goalKeys;						// the keys that were already down
static BOOL		g_bGoalKey, g_bGoalAir;			// he wants to go on. He was in the air
static POINT	g_goalFrom;						// the way to his place, and since when he is on it
static int		g_goalWay;
static int		g_goalFree;						// he has gone on, and doesn't stop there for so many steps
static int		g_goalAgain;					// see ShareGoalEnter
static BOOL		g_bGoalDance;					// he is glad with the winner, but looks at him
static int		g_doorStep[MAXCOOP + 1];			// when the others were told about it
static int		g_leave;

// The bombs that were taken away here before the one who has put them down is seen doing it.
static int		g_early[NBEARLY], g_earlyStep[NBEARLY], g_nextEarly;

typedef struct
{
	int		stamp;
	short	x, y;
	BOOL	bState;
}
Switch;

#define MAXSWITCH	256

static int		g_slime[MAXCOOP + 1];			// the color of what has hit each player
static int		g_slimeTold;					// what the others know about this player
static NpcTold	g_talkTold;

static Switch	g_switch[MAXSWITCH];			// the switches that were used, in the order of their time
static int		g_nbSwitch;

BOOL ShareIsOn()
{
	return g_bShare && CoopIsPlaying();
}

// Another level comes. ShareInit follows when it is there, but messages about it can arrive before that.

void ShareReset(int nbPlace)
{
	int		i;

	g_nbLevel = nbPlace + 1;
	g_firstId = (nbPlace > OLDOBJECT) ? (((nbPlace > OLDMOVEOBJECT) ? MAXMOVEOBJECT : OLDMOVEOBJECT) / NBPLAYER + 1) * NBPLAYER : NBPLAYER;
	g_bShare = FALSE;
	g_bShareMine = FALSE;
	g_bCancel = FALSE;
	g_winner = -1;
	g_watchTime = -1;
	g_leave = -1;
	g_bGoalDance = FALSE;
	AngelReset();
	for (i = 0; i < MAXCOOP; i++)
	{
		g_door[i] = -1;
		g_doorStep[i] = g_goalStep[i] = -DOORTELL;
	}
	ZeroMemory(g_goal, sizeof(g_goal));
	ZeroMemory(g_bTouched, sizeof(g_bTouched));
	g_goalFree = g_goalAgain = 0;
	for (i = 0; i < MAXLEVEL; i++) g_holder[i] = g_truth[i] = -1;
	ZeroMemory(g_holderSerial, sizeof(g_holderSerial));
	ZeroMemory(g_holderX, sizeof(g_holderX));
	ZeroMemory(g_target, sizeof(g_target));
}

// Another player comes into this level. What was known about an older one with this number is over. bBack: it is still
// the same one, who has got new lives.

void ShareEnter(int player, BOOL bBack)
{
	if (player < 0 || player >= MAXCOOP) return;
	g_door[player] = (player == CoopGetSelf()) ? -2 : -1; // -2: ShareLeave tells the others where he is, also if it is nowhere
	g_doorStep[player] = g_goalStep[player] = -DOORTELL;
	g_goal[player] = FALSE;
	if (!bBack) g_bTouched[player] = FALSE;
	g_grab[player].nb = 0;
}

static void Act(int kind, int id, int type, int x, int y, int value = 0, int endX = 0, int endY = 0)
{
	CoopAction	action;

	ZeroMemory(&action, sizeof(action));
	action.kind = kind;
	action.id = id;
	action.type = type;
	action.x = x;
	action.y = y;
	action.endX = endX;
	action.endY = endY;
	action.value = value;
	// It is over when the step ends. Crates already begin to move where it begins.
	action.step = CoopGetStep() + ((kind == SHARE_GRAB || kind == SHARE_PLACE) ? 0 : 1);
	CoopAct(&action);
}

/////////////////////////////////////////////////////////////////////////////
// Which objects are shared?

static BOOL IsPerso(int type)
{
	return type >= TYPE_BOMBEPERSO1 && type <= TYPE_BOMBEDUO4;
}

static BOOL IsVehicle(int type)
{
	return type == TYPE_HELICO || type == TYPE_OVER || type == TYPE_JEEP || type == TYPE_TANK || type == TYPE_SKATE;
}

static BOOL IsSent(int type);

static BOOL IsNestId(int id)
{
	return id >= NESTFIRSTID && id < NESTFIRSTID + MAXNEST * NBNEST;
}

static BOOL IsShared(int id, int type)
{
	if (IsNestId(id)) return TRUE;
	if (id >= g_firstId) return IsPerso(type) || IsVehicle(type) || type == TYPE_BALLE;
	if (CoopIsBattle()) return IsPerso(type) || IsVehicle(type) || !IsSent(type); // not what vanishes by itself

	switch (type)
	{
	case TYPE_TRESOR:
	case TYPE_CLE1:
	case TYPE_CLE2:
	case TYPE_CLE3:
	case TYPE_CLE4:
	case TYPE_CLE5:
	case TYPE_CLE6:
	case TYPE_CAISSE:
	case TYPE_BOMBEDOWN:
	case TYPE_BOMBEUP:
	case TYPE_BOMBEMOVE:
	case TYPE_BOMBEFOLLOW1:
	case TYPE_BOMBEFOLLOW2:
	case TYPE_BULLDOZER:
	case TYPE_POISSON:
	case TYPE_OISEAU:
	case TYPE_GUEPE:
	case TYPE_CREATURE:
	case TYPE_BLUPIHELICO:
	case TYPE_BLUPITANK:
	case TYPE_BOMBELEFT:
	case TYPE_BOMBERIGHT:
	case TYPE_SAWMOVE:
	case TYPE_NESTBIRD:
	case TYPE_NESTWASP:
	case TYPE_CANNON:
		return TRUE;
	}
	return FALSE;
}

// What the others see when a player makes it.

static BOOL IsSent(int type)
{
	if (IsPerso(type) || IsVehicle(type)) return TRUE;

	switch (type)
	{
	case TYPE_BALLE:
	case TYPE_DYNAMITEf:
	case TYPE_BRIDGE:
	case TYPE_GLU:
	case TYPE_CLEAR:
	case TYPE_ELECTRO:
	case TYPE_PLOUF:
	case TYPE_TIPLOUF:
	case TYPE_BLUP:
	case TYPE_POLLUTION:
	case TYPE_TENTACULE:
	case TYPE_MAGICTRACK:
	case TYPE_SHIELDTRACK:
	case TYPE_TRESORTRACK:
	case TYPE_INVERTSTART:
	case TYPE_INVERTSTOP:
	case TYPE_INVERTSPIN:
	case TYPE_SPLOUTCH1:
	case TYPE_SPLOUTCH2:
	case TYPE_SPLOUTCH3:
	case TYPE_EXPLO1:
	case TYPE_EXPLO2:
	case TYPE_EXPLO3:
	case TYPE_EXPLO4:
	case TYPE_EXPLO5:
	case TYPE_EXPLO6:
	case TYPE_EXPLO7:
	case TYPE_EXPLO8:
	case TYPE_EXPLO9:
	case TYPE_EXPLO10:
		return TRUE;
	}
	return FALSE;
}

static int GetMaker(int id)
{
	return (id >= g_firstId) ? (id - g_firstId) / NBPLAYER : -1;
}

static int Find(int id)
{
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (g_id[i] == id) return i;
	}
	return -1;
}

static BOOL IsLevelId(int id)
{
	return id > 0 && id < g_nbLevel;
}

int ShareGetId(int rank)
{
	return (rank >= 0 && rank < g_nbPlace && IsLevelId(g_id[rank])) ? g_id[rank] : -1;
}

int ShareGetRank(int id)
{
	return IsLevelId(id) ? Find(id) : -1;
}

// All read who has taken a chest or a key. In a battle, each one has his own.

static void ShareTell(int player, int type, int step)
{
	if (type == TYPE_TRESOR)
	{
		NoticeTake(player, NOTICE_CHEST, step);
		CoopCountChest(player);
		if (player == CoopGetSelf()) RecordCount(STAT_CHESTS);
	}
	if (KeyGetRank(type) == -1) return;
	if (player == CoopGetSelf()) RecordCount(STAT_KEYS);
	NoticeTake(player, NOTICE_KEY + KeyGetRank(type), step);
}

// A nest is gone, and this has come out of it. Up to version 1.5, only the first part is known.

static void ActNest(int id, int type)
{
	const NestSwarm*	pSwarm = NestGetSwarm(id);
	CoopAction			action;

	ZeroMemory(&action, sizeof(action));
	action.kind = SHARE_REMOVE;
	action.id = id;
	action.type = type;
	action.step = CoopGetStep() + 1;
	if (pSwarm != NULL)
	{
		action.x.value = (short)pSwarm->way[0];
		action.y.value = (short)pSwarm->way[1];
		action.endX.value = (short)pSwarm->way[2];
		action.value = pSwarm->number + 1;
	}
	CoopAct(&action);
}

// Is one of the chests that are connected with this one gone already? Then all have been told about it.

static BOOL IsRest(int id, int type)
{
	int		i;

	if (type != TYPE_TRESOR || !IsLevelId(id) || g_levelChest[id] == 0) return FALSE;
	for (i = 1; i < g_nbLevel && !(i != id && g_bGone[i] && g_levelChest[i] == g_levelChest[id]); i++);
	return i < g_nbLevel;
}

// An object has disappeared on this computer.

static void Gone(int id, int type)
{
	CoopAction	own;
	BOOL		bRest;

	if (id <= 0) return;
	if (!IsShared(id, type))
	{
		if (!IsLevelId(id)) return;
		ZeroMemory(&own, sizeof(own)); // a life or a shield: the others still have theirs
		own.kind = SHARE_REMOVE;
		own.id = id;
		own.type = type;
		own.step = CoopGetStep() + 1;
		CoopKeep(&own);
		return;
	}
	bRest = IsRest(id, type);
	if (IsLevelId(id))
	{
		if (g_bGone[id]) return;
		g_bGone[id] = TRUE;
	}
	if (type == TYPE_BALLE) return; // its way ends at the same place for all, see also ShareHit
	if (NestIs(type))
	{
		ActNest(id, type);
		g_nestGone = id;
	}
	else Act(SHARE_REMOVE, id, type, 0, 0);
	if (IsLevelId(id) && !bRest) ShareTell(CoopGetSelf(), type, CoopGetStep());
}

void ShareFree(int rank)
{
	if (!ShareIsOn()) return;
	if (g_id[rank] > 0) Gone(g_id[rank], g_type[rank]);
	g_id[rank] = g_bShareMine ? ID_NEW : ID_LOCAL;
	g_type[rank] = 0;
}

void ShareSwap(int rank1, int rank2)
{
	int		id = g_id[rank1], type = g_type[rank1], born = g_born[rank1];

	if (!ShareIsOn()) return;
	g_id[rank1] = g_id[rank2];
	g_type[rank1] = g_type[rank2];
	g_id[rank2] = id;
	g_type[rank2] = type;
	g_born[rank1] = g_born[rank2];
	g_born[rank2] = born;
	if (g_goalNum == rank1) g_goalNum = rank2;
	else if (g_goalNum == rank2) g_goalNum = rank1;
}

BOOL ShareIsForeign(int rank)
{
	return ShareIsOn() && g_id[rank] >= g_firstId && !IsNestId(g_id[rank]) && GetMaker(g_id[rank]) != CoopGetSelf();
}

// Does this computer decide what a shot or a stick of dynamite does? It is the one of the player who has made it. The host
// decides about the shots of the enemies.

BOOL ShareIsMine(int rank)
{
	if (!ShareIsOn()) return TRUE;
	if (CoopIsReplay()) return FALSE;
	return (GetMaker(g_id[rank]) == -1 ? 0 : GetMaker(g_id[rank])) == CoopGetSelf();
}

BOOL ShareIsFromNest(int rank)
{
	return ShareIsOn() && IsNestId(g_id[rank]);
}

int ShareGetColor(int rank)
{
	return CoopGetColor(GetMaker(g_id[rank]));
}

// The shot of a player ends where it hits an enemy. Only his own computer looks for this. In a battle, it also
// ends where it hits a player, and only the computer of this player looks for it.

BOOL ShareHit(int rank)
{
	if (!ShareIsOn() || g_id[rank] < g_firstId) return FALSE;
	Act(SHARE_REMOVE, g_id[rank], TYPE_BALLE, 0, 0);
	g_id[rank] = ID_LOCAL;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Blocks, doors, sounds

static BOOL IsNewer(int x, int y, int step, int player)
{
	int		stamp = step * MAXCOOP + player + 1;

	if (x < 0 || x >= g_celX || y < 0 || y >= g_celY || stamp <= g_stamp[x][y]) return FALSE;
	g_stamp[x][y] = stamp;
	return TRUE;
}

void ShareBlock(int x, int y, int icon)
{
	if (!g_bShareMine || !ShareIsOn()) return;
	if (IsNewer(x, y, CoopGetStep() + 1, CoopGetSelf())) Act(SHARE_BLOCK, 0, icon, x, y);
}

// Switches change blocks in a wide range. If an older one arrives after a newer one, the newer ones must be
// used again after it, so that all computers have the same in the end. Returns its place, or -1.

static int AddSwitch(int step, int player, int x, int y, BOOL bState)
{
	int		i, stamp = step * MAXCOOP + player + 1;

	if (g_nbSwitch == MAXSWITCH) memmove(&g_switch[0], &g_switch[1], --g_nbSwitch * sizeof(Switch));
	for (i = g_nbSwitch; i > 0 && g_switch[i - 1].stamp > stamp; i--);
	if (i > 0 && g_switch[i - 1].stamp == stamp) return -1;
	memmove(&g_switch[i + 1], &g_switch[i], (g_nbSwitch - i) * sizeof(Switch));
	g_nbSwitch++;
	g_switch[i].stamp = stamp;
	g_switch[i].x = x;
	g_switch[i].y = y;
	g_switch[i].bState = bState;
	return i;
}

void ShareSwitch(int x, int y, BOOL bState)
{
	if (!g_bShareMine || !ShareIsOn()) return;
	AddSwitch(CoopGetStep() + 1, CoopGetSelf(), x, y, bState);
	Act(SHARE_SWITCH, 0, 0, x, y, bState != FALSE);
}

static int SwitchGetStep(int index)
{
	return (g_switch[index].stamp - 1) / MAXCOOP;
}

static BOOL SwitchIsFor(int index, POINT cel)
{
	return g_switch[index].y == cel.y && abs(g_switch[index].x - cel.x) <= SWITCHFAR;
}

// How many steps has the saw of this cell moved since then? bOn: did it move before all this? without: not with this
// one of the switches. *pbOn: does it move now?

#define MAXSAWTIMED		16		// timed switches for the same saw that are used together

int CDecor::SawCount(POINT cel, BOOL bOn, int from, int without, BOOL* pbOn)
{
	int		rank[MAXSAWTIMED], end[MAXSAWTIMED];
	int		i, j, k, step, timed, nb = 0, last = from, count = 0;

	for (i = 0; i <= g_nbSwitch; i++)
	{
		if (i < g_nbSwitch && (i == without || !SwitchIsFor(i, cel))) continue;
		step = (i < g_nbSwitch) ? min(SwitchGetStep(i), CoopGetStep()) : CoopGetStep();
		while (nb > 0)		// the timed ones that are over before it
		{
			for (j = 1, k = 0; j < nb; j++)
			{
				if (end[j] < end[k]) k = j;
			}
			if (end[k] > step) break;
			if (bOn) count += max(end[k] - last, 0);
			last = max(last, end[k]);
			nb--;
			rank[k] = rank[nb];
			end[k] = end[nb];
			if (nb == 0) bOn = TRUE;
		}
		if (bOn) count += max(step - last, 0);
		last = max(last, step);
		if (i == g_nbSwitch) break;

		timed = TimedFindCel(POINT(g_switch[i].x, g_switch[i].y));
		bOn = (timed == -1 && g_switch[i].bState);
		if (timed == -1) continue;
		for (j = 0; j < nb && rank[j] != timed; j++);
		if (j == MAXSAWTIMED) continue;
		if (j == nb) end[nb++] = 0;
		rank[j] = timed;
		end[j] = max(end[j], step + min(max(m_moveObject[timed].timeStopEnd, 1), TIMEDMAX) * 20);
	}
	*pbOn = bOn;
	return count;
}

// Everybody hears of a switch a bit later than the one who has used it. In the meantime, he may have used it too, or another
// one for the same saws. So they are put to where they are if everything has happened in the order of its time.

void CDecor::SawCorrect(int index)
{
	POINT	cel;
	BOOL	bOn, bFirst;
	int		i, count, from = SwitchGetStep(index);

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_SAWMOVE || !IsLevelId(g_id[i])) continue;
		cel = ObjectGetCel(m_moveObject[i].posStart);
		if (!SwitchIsFor(index, cel)) continue;
		bFirst = g_bSawOn[g_id[i]];
		count = -SawCount(cel, bFirst, from, index, &bOn);
		count += SawCount(cel, bFirst, from, -1, &bOn);
		SawShift(i, count);
		SawSwitch(i, bOn);
	}
}

static BOOL IsDoorIcon(int icon)
{
	return DoorGetKey(icon) != -1 || ChestDoorGet(icon) != 0 || (icon >= ICON_TEAMDOOR && icon < ICON_TEAMDOOR + NBCUSTOMCOLOR);
}

void ShareOpen(int x, int y, int icon)
{
	if (!ShareIsOn()) return;
	if (DoorGetKey(icon) != -1) g_keyUsed[DoorGetKey(icon)]++;
	if (g_bShareMine) Act(SHARE_OPEN, 0, 0, x, y);
}

void ShareSound(int sound, POINT pos)
{
	if (g_bShareMine && ShareIsOn()) Act(SHARE_SOUND, 0, sound, pos.x, pos.y);
}

// A sound of an emote (see emote.cpp). Blupi does nothing that goes with it, so it is told in any case.

void ShareEmote(int sound, POINT pos)
{
	if (g_bShareMine && ShareIsOn()) Act(SHARE_SOUND, 0, sound, pos.x, pos.y, SOUND_EMOTE);
}

// The engines are not told like this, see CDecor::CoopSounds.

void ShareStopSound(int sound)
{
	if (!g_bShareMine || !ShareIsOn()) return;
	if (sound == SOUND_HELICOHIGH || sound == SOUND_HELICOLOW || sound == SOUND_JEEPHIGH || sound == SOUND_JEEPLOW) return;
	Act(SHARE_SOUND, 0, sound, 0, 0, SOUND_STOP);
}

// Is it so near that the picture shakes?

BOOL CDecor::ShareIsNear(POINT pos)
{
	if (!ShareIsOn()) return TRUE;
	pos = GetPosSound(pos);
	return pos.x > -LXIMAGE / 2 && pos.x < LXIMAGE * 3 / 2 && pos.y > -LYIMAGE / 2 && pos.y < LYIMAGE * 3 / 2;
}

/////////////////////////////////////////////////////////////////////////////
// The goal

// As soon as a player has reached the goal, the level is won. While he is glad about it, all the others look
// at him: their cameras go there, but their Blupis stay where they are, and don't obey any more. When he is
// ready, the level ends for everybody (CoopFinish).

#define WATCHSTEPS	16		// until the camera is there
#define WATCHMAX	160		// he should be ready long before: his computer doesn't answer any more

BOOL ShareIsWatching()
{
	return ShareIsOn() && g_winner != -1 && g_winner != CoopGetSelf() && CoopIsPlayer(g_winner) && g_watchTime < WATCHMAX * STEPONE;
}

void CDecor::ShareWatch()
{
	CoopSample	sample;
	POINT		pos;
	double		part;

	if (g_winner != -1 && g_winner != CoopGetSelf() && !CoopIsPlayer(g_winner))
	{
		g_winner = -1; // he has left the game: it goes on without him
		g_watchTime = -1;
	}
	if (!ShareIsWatching() || (m_blupiAction == ACTION_WIN && !g_bGoalDance)) return; // both can reach it at the same time
	if (g_watchTime == -1)
	{
		g_watchTime = 0;
		g_watchFrom = m_posDecor;
	}
	g_watchTime += g_stepTo - g_stepFrom;
	if (CoopGetBlupi(g_winner, &pos, &sample)) g_watchPos = pos;

	part = min((double)g_watchTime / (WATCHSTEPS * STEPONE), 1);
	part = part * part * (3 - 2 * part);
	pos = GetPosDecor(g_watchPos);
	m_posDecor.x = g_watchFrom.x + (int)floor((pos.x - g_watchFrom.x) * part + 0.5);
	m_posDecor.y = g_watchFrom.y + (int)floor((pos.y - g_watchFrom.y) * part + 0.5);
}

/////////////////////////////////////////////////////////////////////////////
// Everybody at the goal

// With COOPOPTION_GOAL, a level is only won as soon as all have touched the goal who have a life left. Once is enough
// for each player, they don't have to be there together. Who gets there before the others stops and waits, and nothing
// can happen to him. With an arrow or the key to jump, he goes on, for example to help somebody, and it still counts.
// Many goals hang in the air or are under water: without this, nobody could wait there. When nobody is missing any
// more, the host tells it to all, and they are glad together: who has gone on comes back, and who is in a vehicle gets
// out. If the host has version 1.71 or an older one, those who have gone on only look at the others.
//
// If the host has version 1.2 (no COOPOPTION_ONCE), it only counts as long as somebody waits.

#define WINDANCE	1		// SHARE_WIN: all are glad. Up to version 1.71, only the winner was
#define WINKEY		2		// it was the golden key
#define GOALNEAR	22		// from one to the next
#define GOALWAY		5		// steps until he is at his place
#define GOALHOLD	15		// so long, the keys that have brought him there do nothing
#define GOALAGAIN	10		// he has gone on, but only stands there: then he waits again
#define GOALREST	20		// the same if it has already counted. Who only comes past, also with a jump, is not stopped
#define GOALAIR		45		// so near, he needs no air under water
#define GOALKEYS	(KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_JUMP)

BOOL ShareIsGoalForAll()
{
	return ShareIsOn() && CoopIsTogether() && CoopGetOption(COOPOPTION_GOAL);
}

BOOL ShareIsWaiting()
{
	return ShareIsOn() && g_goal[CoopGetSelf()];
}

static BOOL IsGoalDone(int player)
{
	return CoopGetOption(COOPOPTION_ONCE) ? g_bTouched[player] : g_goal[player];
}

static int CountGoal()
{
	int		i, nb = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (CoopIsFighting(i) && IsGoalDone(i)) nb++;
	}
	return nb;
}

int ShareCountGoal(int* pNb)
{
	*pNb = CoopGetNbFighter();
	if (!ShareIsWaiting() || g_winner != -1 || g_leave != -1) return 0;
	return CountGoal();
}

void ShareGoalEnter()
{
	g_goalAgain = 20; // he is only just there
}

static void TellGoal(BOOL bWait)
{
	POINT	pos = g_goalPos[CoopGetSelf()];

	g_goal[CoopGetSelf()] = bWait;
	if (bWait) g_bTouched[CoopGetSelf()] = TRUE;
	Act(SHARE_GOAL, 0, 0, max(pos.x, 0), max(pos.y, 0), bWait);
}

BOOL CDecor::GoalIsPlace(POINT pos, BOOL bGround)
{
	RECT	rect = BlupiRect(pos);
	int		detectIcon = m_detectIcon;
	BOOL	bPlace;

	if (pos.x < 0 || pos.y < 0 || pos.x > g_celX * DIMOBJX - DIMBLUPIX || pos.y > g_celY * DIMOBJY - DIMBLUPIY) return FALSE;
	bPlace = !DecorDetect(rect);
	rect.top = pos.y + DIMBLUPIY - 2;
	rect.bottom = pos.y + DIMBLUPIY + 4;
	if (bPlace && bGround) bPlace = DecorDetect(rect);
	m_detectIcon = detectIcon;
	return bPlace;
}

// Where does this player wait, who comes from there? In the middle, or next to those who are already there, all on the
// ground or none.

POINT CDecor::GoalPlace(int num, int player, POINT from)
{
	GravityStand	stand;		// he is on his feet there
	POINT	goal = m_moveObject[num].posCurrent, pos;
	BOOL	bGround, bEnd[2] = { FALSE, FALSE };
	int		i, j, side;

	pos = POINT(goal.x, goal.y / (DIMOBJY / 2) * (DIMOBJY / 2) + BLUPIOFFY);
	bGround = GoalIsPlace(pos, TRUE);
	if (bGround) goal.y = pos.y;

	for (i = 0; i <= 2 * MAXCOOP; i++)
	{
		side = ((i % 2 != 0) == (from.x > goal.x)) ? 1 : -1; // at first the one from where he comes
		if (bEnd[i % 2] && i > 0) continue;
		pos = POINT(goal.x + side * ((i + 1) / 2) * GOALNEAR, goal.y);
		if (!GoalIsPlace(pos, bGround))
		{
			if (i > 0) bEnd[i % 2] = TRUE;
			continue;
		}
		for (j = 0; j < MAXCOOP; j++)
		{
			if (j != player && CoopIsFighting(j) && g_goal[j] && abs(g_goalPos[j].x - pos.x) < GOALNEAR && abs(g_goalPos[j].y - pos.y) < DIMBLUPIY) break;
		}
		if (j == MAXCOOP) return pos;
	}
	pos = POINT(from.x, goal.y);
	return GoalIsPlace(pos, bGround) ? pos : from;
}

BOOL CDecor::GoalTouches()
{
	POINT	pos = m_moveObject[g_goalNum].posCurrent;
	RECT	rect = BlupiRect(m_blupiPos), goal, dst;

	rect.left = m_blupiPos.x + 16; // like in MoveObjectDetect
	rect.right = m_blupiPos.x + DIMBLUPIX - 16;
	goal = RECT(pos.x + 16, pos.y + 36, pos.x + DIMBLUPIX - 16, pos.y + DIMBLUPIY);
	return IntersectRect(&dst, &rect, &goal);
}

// A goal under water: who has to be there until the others come doesn't need any air, also if he swims around in it. It
// is enough that one sees him at it: a part of his picture is on that of the goal.

BOOL CDecor::GoalIsAir()
{
	int		i;

	if (!ShareIsGoalForAll() || m_nbTresor < m_totalTresor) return FALSE;
	if (ShareIsWaiting()) return TRUE;
	for (i = 0; i < g_nbPlace; i++)
	{
		if ((m_moveObject[i].type == TYPE_GOAL || m_moveObject[i].type == TYPE_CLE) &&
			abs(m_moveObject[i].posCurrent.x - m_blupiPos.x) < GOALAIR &&
			abs(m_moveObject[i].posCurrent.y - m_blupiPos.y) < GOALAIR) return TRUE;
	}
	return FALSE;
}

// He is there: this is his goal (an object). bAgain: also if he has just gone on.

void CDecor::GoalWait(int num, BOOL bAgain)
{
	if (bAgain) g_goalFree = 0;
	if (g_goalFree != 0 || g_winner != -1 || g_leave != -1 || !m_blupiFocus) return;

	StopSound(SOUND_PUSH);
	StopSound(SOUND_POP);
	if (m_bHelicoMarch) // the engine turns slowly
	{
		StopSound(SOUND_HELICOHIGH);
		PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
	}
	if (m_bJeepMarch)
	{
		StopSound(SOUND_JEEPHIGH);
		PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
	}
	g_goalNum = num;
	g_goalFrom = m_blupiPos;
	g_goalPos[CoopGetSelf()] = GoalPlace(num, CoopGetSelf(), m_blupiPos);
	g_goalTime = g_goalWay = 0;
	g_goalKeys = m_keyPress;
	g_bGoalKey = FALSE;
	g_bGoalAir = m_blupiAir;
	m_blupiAir = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiRestart = FALSE;
	m_blupiTransport = -1;
	m_blupiActionOuf = 0;
	m_blupiVitesse = m_blupiVector = POINT(0, 0);
	m_scrollAdd = POINT(0, 0);
	StopBlupi();
	m_blupiFocus = FALSE;
	TellGoal(TRUE);
}

void CDecor::GoalLeave()
{
	if (!ShareIsWaiting()) return;
	TellGoal(FALSE);
	g_goalFree = IsGoalDone(CoopGetSelf()) ? GOALREST : GOALAGAIN;
	StopBlupi(TRUE);
	m_blupiAir = (m_blupiNage || m_blupiSurf || m_blupiBalloon || m_blupiEcrase) ? g_bGoalAir : !GoalIsPlace(m_blupiPos, TRUE);
	if (m_blupiAir && !IsBlupiVehicle() && !m_blupiBalloon && !m_blupiEcrase) m_blupiAction = ACTION_AIR;
}

// Before BlupiStep, for each part of a step: does he want to go on?

void CDecor::GoalBegin()
{
	int		keys = m_keyPress & GOALKEYS;

	if (!ShareIsWaiting() || g_winner != -1 || g_leave != -1) return;
	g_goalKeys &= keys;
	if (g_goalTime < GOALHOLD * STEPONE) g_goalKeys |= keys;
	if (keys & ~g_goalKeys) g_bGoalKey = TRUE;
	if (g_bGoalKey && g_bStepBegin) GoalLeave();
}

// After BlupiStep.

void CDecor::GoalMove()
{
	POINT	to = g_goalPos[CoopGetSelf()];
	double	part;

	if (!ShareIsWaiting() || g_winner == CoopGetSelf() || g_leave != -1) return;
	if (m_blupiFocus || m_blupiAction != ACTION_STOP) // a cheat has done something with him
	{
		TellGoal(FALSE);
		return;
	}
	g_goalTime = min(g_goalTime + g_stepTo - g_stepFrom, GOALHOLD * STEPONE);
	g_goalWay = min(g_goalWay + g_stepTo - g_stepFrom, GOALWAY * STEPONE);
	part = (double)g_goalWay / (GOALWAY * STEPONE);
	part = part * part * (3 - 2 * part);
	m_blupiPos.x = g_goalFrom.x + (int)floor((to.x - g_goalFrom.x) * part + 0.5);
	m_blupiPos.y = g_goalFrom.y + (int)floor((to.y - g_goalFrom.y) * part + 0.5);
}

// At the end of a step. The host looks if somebody is missing.

void CDecor::GoalStepEnd()
{
	int		i, first = -1, rest = 0;
	BOOL	bWait = ShareIsWaiting();

	if (!bWait && ShareIsGoalForAll() && IsGoalDone(CoopGetSelf())) rest = GOALREST;
	if (!bWait && (g_goalFree != 0 || rest != 0))
	{
		if (!GoalTouches()) g_goalFree = rest;
		else if (m_keyPress & GOALKEYS) g_goalFree = max(rest, GOALAGAIN);
		else if (g_goalFree != 0) g_goalFree--;
	}
	if (g_goalAgain != 0 && --g_goalAgain == 0 && (bWait || rest != 0))
	{
		TellGoal(TRUE);
		if (!bWait) TellGoal(FALSE); // he was there, and has gone on
	}

	if (!CoopIsHost() || !ShareIsGoalForAll() || g_leave != -1 || g_winner != -1) return;
	for (i = MAXCOOP - 1; i >= 0; i--)
	{
		if (!CoopIsFighting(i)) continue;
		if (!IsGoalDone(i)) return;
		if (first == -1 || g_goal[i] || !g_goal[first]) first = i; // rather one who is still there
	}
	if (first == -1) return;
	Act(SHARE_ALLGOAL, first, 0, max(g_goalPos[first].x, 0), max(g_goalPos[first].y, 0), TRUE);
	GoalAll(first, TRUE);
}

// His dance. He gets out of his vehicle for it.

void CDecor::GoalGlad()
{
	BOOL	bMine = g_bShareMine;

	if (IsBlupiVehicle() && !m_blupiFocus) // otherwise, ShareTakeBlupi does it
	{
		g_bShareMine = TRUE; // the others see it too
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		g_bShareMine = bMine;
	}
	ShareTakeBlupi();
	m_blupiAction = ACTION_WIN;
	m_blupiPhase = 0;
	m_blupiFocus = FALSE;
	m_blupiFront = TRUE;
}

// One is enough, and somebody else has reached the goal. This player is glad where he is, if he can.

void CDecor::GoalDance(BOOL bKey)
{
	BOOL	bMine = g_bShareMine;

	if (CoopIsWatching() || !m_blupiFocus) return;
	if (bKey) m_bFoundCle = TRUE; // if the winner leaves the game now, the level is over all the same
	g_bGoalDance = TRUE;
	g_bShareMine = TRUE;
	StopBlupi();
	GoalGlad();
	g_bShareMine = bMine;
}

// The level is won. Who is not there any more comes back to the goal where he was. Without bDance, he looks at those who are
// there. If nobody is, because the last one who was missing has left the game or has no life any more, only this player
// comes back.

void CDecor::GoalAll(int player, BOOL bDance)
{
	BOOL	bMine = g_bShareMine;
	int		i, num;

	if (g_winner != -1 || g_leave != -1) return;
	if (!ShareIsWaiting() && player != CoopGetSelf() && (!bDance || CoopIsWatching()))
	{
		g_winner = player;
		g_watchPos = g_goalPos[player];
		m_pSound->PlayOther(player, SOUND_ENDOK, POINT(LXIMAGE / 2, LYIMAGE / 2));
		return;
	}
	if (!ShareIsWaiting())
	{
		if (CoopIsWatching()) return;
		for (i = 0; i <= CoopGetSelf(); i++) // in this order for all, so that each one gets another place
		{
			if (!CoopIsFighting(i) || g_goal[i]) continue;
			num = GoalFind(i);
			if (num == -1) continue;
			g_goalPos[i] = GoalPlace(num, i, g_goalPos[i]);
			g_goal[i] = TRUE;
			if (i == CoopGetSelf()) g_goalNum = num;
		}
		g_bShareMine = TRUE; // the others see it too
		ShareTakeBlupi();
		m_blupiPos = g_goalPos[CoopGetSelf()];
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		g_bShareMine = bMine;
	}
	g_winner = CoopGetSelf();
	if (m_moveObject[g_goalNum].type == TYPE_CLE) m_bFoundCle = TRUE;
	GoalGlad();
	PlaySound(SOUND_ENDOK, m_moveObject[g_goalNum].posCurrent);
}

// The goal at which this player was, or -1.

int CDecor::GoalFind(int player)
{
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_GOAL && m_moveObject[i].type != TYPE_CLE) continue;
		if (abs(m_moveObject[i].posCurrent.x - g_goalPos[player].x) > (MAXCOOP + 2) * GOALNEAR) continue;
		if (abs(m_moveObject[i].posCurrent.y - g_goalPos[player].y) > DIMOBJY) continue;
		return i;
	}
	return -1;
}

// Where this player waits: another one comes to him, and waits there too. Otherwise -1.

int CDecor::GoalGet(int player)
{
	int		i;

	if (!ShareIsGoalForAll() || player == CoopGetSelf() || !CoopIsFighting(player) || !g_goal[player] || m_nbTresor < m_totalTresor) return -1;
	i = GoalFind(player);
	if (i != -1) g_goalFree = 0;
	return i;
}

/////////////////////////////////////////////////////////////////////////////
// Battles

void ShareStopCloud(int player)
{
	if (ShareIsOn()) Act(SHARE_CLOUD, player, 0, 0, 0);
}

void ShareDie(int nbVies)
{
	if (ShareIsOn() && CoopIsTogether()) CoopDied();
	if (ShareIsOn() && CoopIsBattle()) Act(SHARE_DIE, 0, 0, 0, 0, max(nbVies, 0));
}

void ShareSize(int size, BOOL bDisco)
{
	if (ShareIsOn() && CoopIsTogether()) Act(SHARE_SIZE, 0, 0, bDisco, 0, size); // version 1.3 doesn't look at bDisco
}

void ShareBring(POINT pos, POINT valid)
{
	if (ShareIsOn() && CoopIsTogether()) Act(SHARE_BRING, 0, 0, max(pos.x, 0), max(pos.y, 0), 0, max(valid.x, 0), max(valid.y, 0));
}

// Version 1.23 and the older ones ignore the whole message if there is a cheat in the value that they don't know. Version 1.3
// does the same with the next number. It doesn't look at the third one.

#define GIVENOLD	9		// cheats that the first ones know
#define GIVENMORE	10		// and version 1.3

void ShareGiven(int given)
{
	if (ShareIsOn() && CoopIsTogether() && CoopIsHost()) Act(SHARE_GIVEN, 0, 0, (given >> GIVENOLD) & ((1 << (GIVENMORE - GIVENOLD)) - 1), given >> GIVENMORE, given & ((1 << GIVENOLD) - 1));
}

void ShareGift(int cheat)
{
	if (ShareIsOn() && CoopIsTogether() && CoopIsHost()) Act(SHARE_GIFT, 0, 0, 0, 0, cheat);
}

/////////////////////////////////////////////////////////////////////////////
// Doors to other levels
//
// As soon as there are enough players at a door (CoopGetDoorNeed), the host tells it to all. Then everybody is
// brought there, and all their Blupis wave before they go through it together. Until then, those who are there
// wait, and can go away again. If one player is enough, he begins at once.

int ShareGetDoor(int door)
{
	if (!ShareIsOn() || !CoopIsHub()) return door;
	if (g_leave != -1) return g_leave;
	return (CoopGetDoorNeed() == 1) ? door : -1;
}

static int CountDoor(int door)
{
	int		i, nb = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (CoopIsFighting(i) && g_door[i] == door) nb++;
	}
	return nb;
}

int ShareCountDoor(int* pNb)
{
	*pNb = CoopGetDoorNeed();
	if (!ShareIsOn() || !CoopIsHub() || *pNb == 1 || g_leave != -1 || g_door[CoopGetSelf()] < 0) return 0;
	return CountDoor(g_door[CoopGetSelf()]);
}

BOOL ShareAcceptDoor(int door)
{
	return (g_leave != -1) ? (door == g_leave) : (g_winner == -1);
}

// This level is nearly over: nobody comes in any more, but gets the next one with all the others.

BOOL ShareIsLeaving()
{
	return g_leave != -1 || g_winner != -1;
}

void ShareStay()
{
	g_leave = g_winner = g_watchTime = -1;
	g_bGoalDance = FALSE;
}

void ShareAllDoors(BOOL bOpen)
{
	if (ShareIsOn() && CoopIsHub()) Act(SHARE_ALLDOORS, 0, 0, 0, 0, bOpen != FALSE);
}

// At the end of a step.

void CDecor::ShareLeave()
{
	int		i, door = -1;

	if (!CoopIsHub()) return;
	if (m_blupiFocus || m_blupiAction == ACTION_BYE) door = IsWorld(m_blupiPos);
	if (door != g_door[CoopGetSelf()])
	{
		g_door[CoopGetSelf()] = door;
		g_doorPos[CoopGetSelf()] = m_blupiPos;
		Act(SHARE_DOOR, 0, 0, m_blupiPos.x, m_blupiPos.y, door);
	}

	if (!CoopIsHost() || g_leave != -1 || g_winner != -1) return;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsFighting(i) || g_door[i] == -1 || CountDoor(g_door[i]) < CoopGetDoorNeed()) continue;
		Act(SHARE_LEAVE, i, 0, g_doorPos[i].x, g_doorPos[i].y, g_door[i]);
		ShareGoToDoor(g_door[i], i, g_doorPos[i]);
		return;
	}
}

// Host: the last player can go idle at the same moment at which the group begins to leave the level. Then nobody is there
// any more who ends it, and nobody could come back: the host does it.

void CDecor::ShareLeaveIdle()
{
	int		num;

	if (!CoopIsHost() || CoopIsBattle()) return;
	if (g_leave != -1)
	{
		if (CoopGetNbFighter() == 0) CoopFinishFor(CoopGetSelf(), COOPWAY_DOOR, g_leave);
	}
	else if (g_winner != -1 && CoopIsIdle(g_winner))
	{
		num = GoalFind(g_winner);
		CoopFinishFor(g_winner, (num != -1 && m_moveObject[num].type == TYPE_CLE) ? COOPWAY_KEY : COOPWAY_GOAL, 0);
	}
}

// He goes somewhere else now, whatever he is doing.

void CDecor::ShareTakeBlupi()
{
	StopVehicleSound();
	if (m_blupiFocus)
	{
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
	}
	if (m_voyageIcon == 48) m_voyageIcon = -1; // the life that brings him back
	m_blupiFifoNb = 0;
	m_blupiVitesse = POINT(0, 0);
	m_blupiTransport = -1;
	m_blupiAir = FALSE;
	m_blupiHelico = FALSE;
	m_blupiOver = FALSE;
	m_blupiJeep = FALSE;
	m_blupiTank = FALSE;
	m_blupiSkate = FALSE;
	m_blupiNage = FALSE;
	m_blupiSurf = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	m_blupiHide = FALSE;
}

// All go through this door, where this player is. Those who are not there yet stand next to him, each one at
// another place, whatever they were doing.

void CDecor::ShareGoToDoor(int door, int player, POINT pos)
{
	POINT	center;
	int		i, rank = 0, nb = 0, offset;
	BOOL	bMine = g_bShareMine;
	char	res[100], text[200];

	if (player != CoopGetSelf() && CoopGetDoorNeed() == 1) CoopTell(TX_COOPGOES, CoopGetName(player));
	g_leave = door;
	g_winner = -1;
	for (i = 0; i < MAXCOOP; i++) // nobody waits any more
	{
		LoadString(TX_COOPATDOOR, res, 100);
		sprintf(text, res, CoopGetName(i));
		NotifRemove(text);
	}
	g_goal[CoopGetSelf()] = FALSE;
	g_watchTime = -1;
	if (CoopIsWatching()) // he has no Blupi here, but he comes with them
	{
		WatchPlayer(player);
		return;
	}
	if (IsWorld(m_blupiPos) == door)
	{
		if (m_blupiAction == ACTION_BYE) return; // he has already begun
		StopVehicleSound();
	}
	if (IsWorld(m_blupiPos) != door || !m_blupiFocus)
	{
		for (i = 0; i < MAXCOOP; i++)
		{
			if (!CoopIsPlayer(i) || i == player) continue;
			if (i < CoopGetSelf()) rank++;
			nb++;
		}

		g_bShareMine = TRUE; // the others see it too
		ShareTakeBlupi();

		center.x = (pos.x + 30) / DIMOBJX * DIMOBJX + 2; // see IsWorld
		center.y = (pos.y + 30) / DIMOBJY * DIMOBJY + 6;
		offset = (nb < 2) ? 0 : rank * DOORWIDTH / (nb - 1) - DOORWIDTH / 3;
		if (pos.x > center.x) offset = -offset;
		center.x += offset;
		// Not in a wall, and not beside the ground.
		for (; offset != 0 && (DecorDetect(BlupiRect(center)) || !DecorDetect(BlupiRect(POINT(center.x, center.y + 4)))); offset += (offset < 0) ? 1 : -1)
		{
			center.x += (offset < 0) ? 1 : -1;
		}
		m_blupiPos = m_blupiValidPos = center;
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		g_bShareMine = bMine;
	}
	PlaySound(SOUND_BYE, m_blupiPos); // like in BlupiStep
	m_blupiAction = ACTION_BYE;
	m_blupiPhase = 0;
	m_blupiFocus = FALSE;
	m_blupiFront = TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Vehicles
//
// Those of the level stay at their places, so that each player can take one, as often as he wants. One that is left
// somewhere else can be taken by anybody, but only once. Close to its place it is not needed, and goes away. In a
// battle, there is only this one, like in the original.

BOOL ShareIsEndless(int rank)
{
	return ShareIsOn() && !CoopIsBattle() && IsLevelId(g_id[rank]) && IsVehicle(g_type[rank]);
}

BOOL ShareIsJustOut(int rank)
{
	return ShareIsOn() && g_justOut != -1 && g_id[rank] == g_justOut;
}

// Blupi gets out of his vehicle.

void CDecor::ShareGetOut(POINT pos, int type)
{
	LONGLONG	dist, most = -1, least = VEHICLENEAR * VEHICLENEAR + 1;
	int			i, nb = 0, place = -1, far_ = -1;

	if (ShareIsOn())
	{
		for (i = 0; i < g_nbPlace; i++)
		{
			if (m_moveObject[i].type == 0 || !IsVehicle(m_moveObject[i].type)) continue;
			dist = GetFar(m_moveObject[i].posCurrent.x - pos.x, m_moveObject[i].posCurrent.y - pos.y);
			if (!ShareIsEndless(i))
			{
				nb++;
				if (dist <= most) continue;
				most = dist;
				far_ = i;
			}
			else if (m_moveObject[i].type == type && SubIs(&m_moveObject[i]) == (m_blupiHelico == VEHICLE_SUB) && dist < least)
			{
				least = dist;
				place = i;
			}
		}
		if (place != -1)
		{
			g_justOut = g_id[place]; // ShareScan forgets it if he does not stand there
			ObjectStart(pos, TYPE_MAGICTRACK, 20);
			ObjectStart(pos, TYPE_MAGICTRACK, -20);
			return;
		}
		if (nb >= MAXVEHICLE) m_moveObject[far_].type = 0; // the others need places too
	}
	ObjectStart(pos, type, 0, TRUE);
}

/////////////////////////////////////////////////////////////////////////////
// Homing bombs

BOOL ShareWake(int rank)
{
	int		id;

	if (!ShareIsOn() || !IsLevelId(g_id[rank])) return TRUE;
	id = g_id[rank];
	if (g_holder[id] != -1 && g_holder[id] != CoopGetSelf()) return FALSE; // another player was faster
	g_holder[id] = CoopGetSelf();
	Act(SHARE_WAKE, id, 0, 0, 0);
	return TRUE;
}

BOOL ShareIsFollower(int rank)
{
	if (!ShareIsOn() || !IsLevelId(g_id[rank])) return TRUE;
	return g_holder[g_id[rank]] == CoopGetSelf();
}

/////////////////////////////////////////////////////////////////////////////
// Crates
//
// The original has only one player, and nothing else that a crate can meet. Here, a crate of another player pushes Blupi
// along, and takes him with it if he stands on it. Each computer moves its own Blupi, so that he always touches the
// crate as it is shown there. If he can't go any further because there is a wall or another crate behind him, or if he
// pushes against it himself, then the crate stops like at a wall: this is decided by the computer of the one who
// pushes it (ShareHasRoom), which knows where the others were a moment ago.
//
// So a crate never crushes anybody. But it can happen that somebody comes between a crate and a wall so late that
// the other computer doesn't know it yet. Then the crate becomes a ghost for him, and he is brought out of it.

BOOL ShareIsGhost(int rank)
{
	return ShareIsOn() && IsLevelId(g_id[rank]) && g_bGhost[g_id[rank]];
}

BYTE ShareGetCrate(short* pOffset)
{
	Grab*	pGrab = &g_grab[CoopGetSelf()];

	*pOffset = 0;
	if (!ShareIsOn() || pGrab->nb == 0) return 0;
	*pOffset = pGrab->offset;
	return pGrab->serial;
}

static int FindCrate(const Grab* pGrab, int id)
{
	int		i;

	for (i = 0; i < pGrab->nb; i++)
	{
		if (pGrab->id[i] == id) return i;
	}
	return -1;
}

static BOOL IsShown(int id)
{
	int		i;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (i != CoopGetSelf() && FindCrate(&g_grab[i], id) != -1) return TRUE;
	}
	return FALSE;
}

// Has another player this crate?

static BOOL IsTaken(int id)
{
	return (g_holder[id] != -1 && g_holder[id] != CoopGetSelf()) || IsShown(id);
}

static RECT CrateRect(POINT pos)
{
	return RECT(pos.x, pos.y, pos.x + DIMOBJX, pos.y + DIMOBJY);
}

static RECT BodyRect(POINT pos, const CoopSample* pSample)
{
	return RECT(pos.x + pSample->bodyLeft, pos.y + pSample->bodyTop, pos.x + DIMBLUPIX - pSample->bodyLeft, pos.y + pSample->bodyBottom);
}

static BOOL IsTouching(RECT rect1, RECT rect2)
{
	RECT	rect;

	return IntersectRect(&rect, &rect1, &rect2);
}

// What of Blupi can't go through anything, see the end of the move in BlupiStep.

RECT CDecor::ShareRect(POINT pos)
{
	RECT	rect = BlupiRect(pos);

	if (HasFirstRules() && (m_blupiNage || m_blupiSurf) && !FlyIsOn())
	{
		rect.top = pos.y + 15;
		rect.bottom = pos.y + DIMBLUPIY - 10;
	}
	return rect;
}

// Is he in this crate, further than most?

BOOL CDecor::ShareIntersect(int rank, int most)
{
	RECT	rect = ShareRect(m_blupiPos);

	InflateRect(&rect, -most, -most);
	return IsTouching(CrateRect(m_moveObject[rank].posCurrent), rect);
}

// Is he there? After an accident or at the end of the level, everything goes through him.

BOOL CDecor::ShareHasBody()
{
	return !CoopIsWatching() && !ShareIsWaiting() && !FlyIsGhost() && !IsDeadAction(m_blupiAction) && m_blupiAction != ACTION_DROWN && m_blupiAction != ACTION_GLU && m_blupiAction != ACTION_ELECTRO && m_blupiAction != ACTION_HIDE && m_blupiAction != ACTION_WIN && m_blupiAction != ACTION_BYE;
}

// Does he stand on this crate, if it is at x? If there are two below him, it is the one in the middle that counts.

BOOL CDecor::ShareIsOnCrate(int rank, int x)
{
	RECT	rect = ShareRect(m_blupiPos);
	POINT	pos = m_moveObject[rank].posCurrent;
	int		middle = m_blupiPos.x + DIMBLUPIX / 2, detectIcon = m_detectIcon;
	BOOL	bEmpty;

	if (m_blupiAir || m_blupiTransport != -1 || m_blupiNage || m_blupiSurf || m_blupiSuspend || m_blupiBalloon) return FALSE;
	if (rect.bottom != pos.y || rect.right <= x || rect.left >= x + DIMOBJX) return FALSE;
	if (middle >= x && middle < x + DIMOBJX) return TRUE;
	bEmpty = !DecorDetect(RECT(middle, rect.bottom, middle + 1, rect.bottom + 1));
	m_detectIcon = detectIcon;
	return bEmpty;
}

// Tells the others about his body, and on which crate he stands, or which one he pushes together with somebody else.

void CDecor::ShareGetBody(CoopSample* pSample)
{
	RECT	rect = ShareRect(POINT(0, 0)), crate;
	int		i, rank, id, gap;
	BOOL	bOn;

	if (!ShareIsOn() || !ShareHasBody()) return;
	for (i = 0; i < m_nbRankCaisse; i++)
	{
		if (ShareIsGhost(m_rankCaisse[i]) && g_out == OUT_NONE) return; // he can't come out: nobody has to wait for him
	}
	pSample->bodyLeft = (BYTE)rect.left;
	pSample->bodyTop = (BYTE)rect.top;
	pSample->bodyBottom = (BYTE)rect.bottom;
	if (m_blupiAction == ACTION_TELEPORTE) // it needs him where he is
	{
		pSample->flags |= COOPFLAG_LEFT | COOPFLAG_RIGHT;
		return;
	}
	if (g_against == CoopGetStep()) pSample->flags |= ((m_blupiDir == DIR_LEFT) != (m_blupiAction == ACTION_POP)) ? COOPFLAG_LEFT : COOPFLAG_RIGHT;

	rect = ShareRect(m_blupiPos);
	for (i = 0; i < m_nbRankCaisse; i++)
	{
		rank = m_rankCaisse[i];
		id = g_id[rank];
		if (!IsLevelId(id)) continue;
		bOn = ShareIsOnCrate(rank, m_moveObject[rank].posCurrent.x);
		if (!bOn)
		{
			crate = CrateRect(m_moveObject[rank].posCurrent);
			gap = max(crate.left - rect.right, rect.left - crate.right);
			if (g_against != CoopGetStep() || id != g_againstId || gap < 0 || gap > CRATEHAND + 1 || crate.top >= rect.bottom || crate.bottom <= rect.top) continue;
		}
		pSample->lift = (short)id;
		pSample->liftX = (short)(m_blupiPos.x - m_moveObject[rank].posCurrent.x);
		pSample->liftY = (short)(m_blupiPos.y - m_moveObject[rank].posCurrent.y);
		if (bOn) break;
	}
}

// How far can this go to the side? Up to way.

int CDecor::ShareGetWay(RECT rect, int way, BOOL bCaisse)
{
	int		i, move = (way < 0) ? -1 : 1, detectIcon = m_detectIcon;

	for (i = 0; i != way; i += move)
	{
		if (move < 0) rect.right = rect.left--;
		else rect.left = rect.right++;
		if (DecorDetect(rect, bCaisse)) break;
	}
	m_detectIcon = detectIcon;
	return i;
}

// Crates have moved by way, and are already there. Those that move together are together in pId. Returns how far they
// are still in Blupi, because he can't go away.

int CDecor::ShareMoveBlupi(const int* pId, int nb, int way)
{
	RECT	rect, crate;
	int		i, rank, move, need = 0, rest = 0;
	BOOL	bOn = FALSE;
	static BOOL	bGhost[MAXMOVEOBJECT];

	if (way == 0 || abs(way) > CRATEJUMP || !ShareHasBody()) return 0;
	for (i = 0; i < nb && !bOn; i++)
	{
		rank = Find(pId[i]);
		if (rank != -1 && !g_bGhost[pId[i]]) bOn = ShareIsOnCrate(rank, m_moveObject[rank].posCurrent.x - way);
	}
	rect = ShareRect(m_blupiPos);
	if (bOn) OffsetRect(&rect, way, 0);
	for (i = 0; i < nb; i++)
	{
		rank = Find(pId[i]);
		if (rank == -1 || g_bGhost[pId[i]]) continue;
		crate = CrateRect(m_moveObject[rank].posCurrent);
		if (!bOn && way > 0) crate.left -= way; // all where it was
		if (!bOn && way < 0) crate.right -= way;
		if (!IsTouching(crate, rect)) continue;
		move = (way > 0) ? crate.right - rect.left : crate.left - rect.right;
		if (abs(move) > abs(need)) need = move;
	}

	// A wall or another crate can be in his way.
	for (i = 0; i < nb; i++)
	{
		bGhost[i] = g_bGhost[pId[i]];
		g_bGhost[pId[i]] = TRUE;
	}
	m_blupiPos.x += ShareGetWay(ShareRect(m_blupiPos), bOn ? way + need : need, TRUE);
	for (i = 0; i < nb; i++) g_bGhost[pId[i]] = bGhost[i];

	rect = ShareRect(m_blupiPos);
	for (i = 0; i < nb; i++)
	{
		rank = Find(pId[i]);
		if (rank == -1 || g_bGhost[pId[i]]) continue;
		crate = CrateRect(m_moveObject[rank].posCurrent);
		if (!IsTouching(crate, rect)) continue;
		move = (way > 0) ? crate.right - rect.left : crate.left - rect.right;
		if (abs(move) > abs(rest)) rest = move;
	}
	return rest;
}

// From now on, these crates go through him where they are in him.

void CDecor::ShareSetGhost(const int* pId, int nb)
{
	int		i, rank;

	for (i = 0; i < nb; i++)
	{
		rank = Find(pId[i]);
		if (rank != -1 && ShareIntersect(rank)) g_bGhost[pId[i]] = TRUE;
	}
}

// How far must he go like this to be out of all crates? -1: there is a wall.

int CDecor::ShareFindOut(int out)
{
	POINT	pos = m_blupiPos;
	int		i, dist;

	for (dist = 0; dist <= 2 * DIMOBJX; dist++)
	{
		if (DecorDetect(ShareRect(pos), FALSE)) return -1;
		for (i = 0; i < m_nbRankCaisse && !IsTouching(CrateRect(m_moveObject[m_rankCaisse[i]].posCurrent), ShareRect(pos)); i++);
		if (i == m_nbRankCaisse) return dist;
		if (out == OUT_UP) pos.y--;
		else pos.x += (out == OUT_LEFT) ? -1 : 1;
	}
	return -1;
}

// He is in a crate: he comes out of it at the nearest side.

void CDecor::ShareGetFree()
{
	int		i, id, dist, best = 0, detectIcon = m_detectIcon;
	BOOL	bIn = FALSE;

	for (i = 0; i < m_nbRankCaisse; i++)
	{
		id = g_id[m_rankCaisse[i]];
		if (!IsLevelId(id) || !g_bGhost[id]) continue;
		if (ShareIntersect(m_rankCaisse[i])) bIn = TRUE;
		else g_bGhost[id] = FALSE;
	}
	if (!bIn || !ShareHasBody())
	{
		g_out = OUT_NONE;
		return;
	}

	dist = (g_out == OUT_NONE) ? -1 : ShareFindOut(g_out);
	if (dist == -1)
	{
		g_out = OUT_NONE;
		for (i = OUT_LEFT; i <= OUT_UP; i++)
		{
			dist = ShareFindOut(i);
			if (dist == -1 || (g_out != OUT_NONE && dist >= best)) continue;
			g_out = i;
			best = dist;
		}
		dist = best;
	}
	m_detectIcon = detectIcon;
	if (g_out == OUT_LEFT) m_blupiPos.x -= min(dist, StepPart(OUTSIDE));
	if (g_out == OUT_RIGHT) m_blupiPos.x += min(dist, StepPart(OUTSIDE));
	if (g_out == OUT_UP) m_blupiPos.y -= min(dist, StepPart(OUTUP));
	for (i = 0; i < m_nbRankCaisse; i++) // now he can stand on it
	{
		id = g_id[m_rankCaisse[i]];
		if (IsLevelId(id) && !ShareIntersect(m_rankCaisse[i])) g_bGhost[id] = FALSE;
	}
}

// Returns how far the crate has moved. ShareMoveBlupi must follow.

int CDecor::ShareMoveCrate(int id, int x)
{
	int		way, rank = Find(id);

	if (!IsLevelId(id) || rank == -1 || m_moveObject[rank].type != TYPE_CAISSE) return 0;
	way = x - m_moveObject[rank].posCurrent.x;
	m_moveObject[rank].posCurrent.x = x;
	m_moveObject[rank].posStart.x = x;
	m_moveObject[rank].posEnd.x = x;
	return way;
}

void CDecor::ShareSetCrate(int id, int x)
{
	if (!IsLevelId(id)) return;
	ShareMoveBlupi(&id, 1, ShareMoveCrate(id, x));
	ShareSetGhost(&id, 1);
}

// This player gives his crates back. bBack: another player was faster, they have never moved for the others.

void CDecor::ShareRelease(BOOL bBack)
{
	Grab*	pGrab = &g_grab[CoopGetSelf()];
	int		i, rank;

	for (i = 0; i < pGrab->nb; i++)
	{
		rank = Find(pGrab->id[i]);
		if (g_holder[pGrab->id[i]] == CoopGetSelf() && !CoopIsHost()) g_holder[pGrab->id[i]] = -1;
		Act(SHARE_PLACE, pGrab->id[i], 0, bBack ? -1 : (rank == -1) ? pGrab->x[i] + pGrab->offset : m_moveObject[rank].posCurrent.x, 0, pGrab->serial);
		if (bBack) ShareSetCrate(pGrab->id[i], g_truth[pGrab->id[i]]);
	}
	pGrab->nb = 0;
}

// Where is a crate that this player doesn't push, as far as it is known? The one who pushes it may have come closer
// since then: pMore is how much more, for a crate that is pushed towards it (move).

static int GetNewest(int id, int x, int move, int* pMore)
{
	CoopSample	last, before;
	Grab*		pGrab;
	int			i, way, speed = CRATEWAY, holder = g_holder[id];

	*pMore = 0;
	if (holder == -1 || holder == CoopGetSelf()) return IsShown(id) ? g_truth[id] : x;
	if (!CoopGetLast(holder, 0, &last)) return x;

	pGrab = &g_grab[holder];
	i = FindCrate(pGrab, id);
	if (i != -1 && last.crate == pGrab->serial) x = PlaceOfCrate(pGrab->x[i], last.crateX);
	if (CoopGetLast(holder, 1, &before) && before.crate == last.crate)
	{
		way = (short)(last.crateX - before.crateX);
		if ((way < 0) == (move < 0) && way != 0) return x; // it goes away
		speed = max(speed, abs(way) / max(last.time - before.time, 1));
	}
	*pMore = min(speed * (max(CoopGetStep() - last.time, 0) + 1), CRATENEAR);
	return x;
}

// The crates of m_linkCaisse go by move: can those who are in their way go with them?

BOOL CDecor::ShareHasRoom(int move)
{
	CoopSample	sample, now;
	static RECT	crate[MAXMOVEOBJECT], other[MAXMOVEOBJECT];
	static BOOL	bComing[MAXMOVEOBJECT];
	RECT		rect;
	POINT		pos, shown;
	int			i, j, k, way, more, nb = 0;

	for (i = 0; i < m_nbLinkCaisse; i++)
	{
		crate[i] = CrateRect(m_moveObject[m_linkCaisse[i]].posCurrent);
		if (move > 0) crate[i].right += move; // where it is and where it goes
		else crate[i].left += move;
	}
	for (i = 0; i < m_nbRankCaisse; i++)
	{
		for (j = 0; j < m_nbLinkCaisse && m_linkCaisse[j] != m_rankCaisse[i]; j++);
		if (j < m_nbLinkCaisse) continue;
		pos = m_moveObject[m_rankCaisse[i]].posCurrent;
		more = 0;
		if (IsLevelId(g_id[m_rankCaisse[i]])) pos.x = GetNewest(g_id[m_rankCaisse[i]], pos.x, move, &more);
		other[nb] = CrateRect(pos);
		// While he comes out of a crate, he could pull another one into it.
		for (j = 0; j < m_nbLinkCaisse && pos.y == m_moveObject[m_linkCaisse[0]].posCurrent.y; j++)
		{
			if (IsTouching(other[nb], crate[j]) && !IsTouching(other[nb], CrateRect(m_moveObject[m_linkCaisse[j]].posCurrent))) return FALSE;
		}
		if (move > 0) other[nb].left -= more;
		else other[nb].right += more;
		bComing[nb] = (more != 0);
		// Two crates of different players don't go into each other.
		for (j = 0; j < m_nbLinkCaisse && more != 0; j++)
		{
			if (IsTouching(other[nb], crate[j])) return FALSE;
		}
		nb++;
	}

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsFighting(i) || !CoopGetLast(i, 0, &sample) || sample.icon == -1 || sample.bodyLeft == 0) continue;
		if (!CoopGetBlupi(i, &shown, &now)) continue;
		pos = CoopGetPos(&sample);
		rect = BodyRect(pos, &sample);
		// If a crate on the other side of him pushes him too, he comes closer.
		for (j = 0; j < nb; j++)
		{
			if (!bComing[j] || !IsTouching(rect, other[j])) continue;
			k = (move > 0) ? other[j].left - rect.right : other[j].right - rect.left;
			if ((k < 0) == (move > 0) && abs(k) < CRATEJUMP) OffsetRect(&rect, k, 0);
		}
		for (j = 0, way = 0; j < m_nbLinkCaisse; j++)
		{
			if (!IsTouching(rect, crate[j])) continue;
			// It has already come to where he was. Or is he behind it, and it was there a moment ago? He is always
			// shown on the right side of it.
			k = shown.x + DIMBLUPIX / 2 - (crate[j].left + crate[j].right) / 2;
			if ((k < 0) == (move > 0)) continue;
			k = (move > 0) ? crate[j].right - rect.left : crate[j].left - rect.right;
			if (abs(k) > abs(way)) way = k;
		}
		if (way == 0) continue;
		if (abs(way) > CRATEAHEAD) return FALSE;
		if (sample.flags & ((move > 0) ? COOPFLAG_LEFT : COOPFLAG_RIGHT))
		{
			// Does he push against it, but there are more on this side? See ShareGetSide. A teleporter tells both.
			for (j = 0; j < m_nbLinkCaisse && g_id[m_linkCaisse[j]] != sample.lift; j++);
			if (j == m_nbLinkCaisse || (sample.flags & COOPFLAG_LEFT && sample.flags & COOPFLAG_RIGHT)) return FALSE;
		}

		if (move > 0) rect.left = rect.right, rect.right += way;
		else rect.right = rect.left, rect.left += way;
		if (DecorDetect(rect, FALSE)) return FALSE;
		for (j = 0; j < nb; j++)
		{
			if (IsTouching(rect, other[j])) return FALSE;
		}
	}
	return TRUE;
}

// The other players who push or pull one of the crates of m_linkCaisse to the side of move, without those who do it to the
// other side. pPush: does one of them push it? pFirst: the first one, or -1. Older versions only tell it when they push.

int CDecor::ShareGetSide(int move, BOOL* pPush, int* pFirst)
{
	CoopSample	sample;
	int			i, j, flag, nb = 0;

	*pPush = FALSE;
	if (pFirst != NULL) *pFirst = -1;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsFighting(i) || !CoopGetLast(i, 0, &sample) || sample.icon == -1 || sample.bodyLeft == 0) continue;
		flag = sample.flags & (COOPFLAG_LEFT | COOPFLAG_RIGHT);
		if ((flag != COOPFLAG_LEFT && flag != COOPFLAG_RIGHT) || !IsLevelId(sample.lift)) continue;
		if (CoopGetStep() - sample.time > CRATELATE * CoopGetSpeed() / SPEEDONE) continue; // nothing comes from him any more
		for (j = 0; j < m_nbLinkCaisse && g_id[m_linkCaisse[j]] != sample.lift; j++);
		if (j == m_nbLinkCaisse) continue;
		if (flag != ((move > 0) ? COOPFLAG_RIGHT : COOPFLAG_LEFT))
		{
			nb--;
			continue;
		}
		nb++;
		if (pFirst != NULL && *pFirst == -1) *pFirst = i;
		if ((move > 0) == (sample.liftX < 0)) *pPush = TRUE;
	}
	return nb;
}

// How many players help Blupi with his crate? pMax: how fast it goes, it is faster if one of them pushes while he pulls.

int CDecor::ShareGetHelp(int* pMax)
{
	BOOL	bPush;
	int		nb;

	if (!ShareIsOn() || (m_blupiAction != ACTION_PUSH && m_blupiAction != ACTION_POP)) return 0;
	nb = ShareGetSide(((m_blupiDir == DIR_LEFT) != (m_blupiAction == ACTION_POP)) ? -1 : 1, &bPush, NULL);
	if (nb <= 0) return 0;
	if (bPush) *pMax = max(*pMax, CRATEPUSH);
	return nb;
}

int CDecor::ShareGetFast(int max, int help)
{
	return max(max, min(max + help * CRATEMORE, (help > 0) ? CRATEMOST : 0));
}

// Blupi pushes the crates of m_linkCaisse. Returns FALSE if another player already does it with one of them, or if
// somebody is in the way who can't go away.

BOOL CDecor::ShareCanPush(int move)
{
	Grab*	pGrab;
	int		i, id, side, first;
	BOOL	bPush, bMine, bHand = (m_blupiAction == ACTION_PUSH || m_blupiAction == ACTION_POP);

	if (!ShareIsOn()) return TRUE;
	pGrab = &g_grab[CoopGetSelf()];

	// It comes to his hands from wherever it is. So not while he is in one of them, or comes out of it.
	if (g_out != OUT_NONE || abs(move) > DIMOBJX / 2) return FALSE;
	for (i = 0; i < m_nbLinkCaisse; i++)
	{
		id = g_id[m_linkCaisse[i]];
		if (IsLevelId(id) && g_bGhost[id]) return FALSE;
	}
	for (i = 0; i < m_nbLinkCaisse; i++)
	{
		id = g_id[m_linkCaisse[i]];
		if (!IsLevelId(id) || !IsTaken(id)) continue;
		if (bHand)
		{
			g_against = CoopGetStep();
			g_againstId = g_id[m_linkCaisse[0]];
		}
		return FALSE;
	}
	if (move == 0) return TRUE;
	side = 1 + ShareGetSide(move, &bPush, &first);
	for (i = 0; i < m_nbLinkCaisse && FindCrate(pGrab, g_id[m_linkCaisse[i]]) != -1; i++);
	bMine = (i == m_nbLinkCaisse);

	// A heavy one only moves when two push or pull it. Until then, he tells the others that he does. Who is alone can do it.
	for (i = 0; i < m_nbLinkCaisse && m_moveObject[m_linkCaisse[i]].icon != ICON_HEAVY; i++);
	if (i < m_nbLinkCaisse && side == 1 && CoopGetNbFighter() > 1)
	{
		if (bMine) pGrab->step = CoopGetStep();
		if (bHand)
		{
			g_against = CoopGetStep();
			g_againstId = g_id[m_linkCaisse[0]];
		}
		return FALSE;
	}

	// Two who work to the same side don't both take it when it gets free: the first one does, and the other goes along.
	if (side > 0 && (bMine || !bHand || first == -1 || first > CoopGetSelf() || g_let >= CRATELET) && ShareHasRoom(move))
	{
		g_let = 0;
		return TRUE;
	}
	if (side > 0 && !bMine && g_bStepEnd) g_let++;

	// He still has it as long as he wants to go on, so that the one on the other side can't push it back. But if there are
	// more on the other side, one of them has it from now on.
	if (bMine && side >= 0) pGrab->step = CoopGetStep();
	else if (bHand)
	{
		if (bMine) ShareRelease(FALSE);
		g_against = CoopGetStep();
		g_againstId = g_id[m_linkCaisse[0]];
	}
	return FALSE;
}

// He can't push this crate because another player has it. If this player pushes it to the same side, they go together.
// x is where Blupi was, returns where he goes.

int CDecor::ShareFollow(int rank, int x)
{
	POINT	start = m_blupiPos, end = m_blupiPos;

	if (!ShareIsOn() || g_out != OUT_NONE || !IsLevelId(g_id[rank]) || (!IsTaken(g_id[rank]) && g_against != CoopGetStep())) return x;
	start.x = x;
	if (m_blupiDir == DIR_LEFT) end.x = min(x, m_moveObject[rank].posCurrent.x + DIMOBJX - 12 + CRATEHAND);
	else end.x = max(x, m_moveObject[rank].posCurrent.x - DIMBLUPIX + 12 - CRATEHAND);
	if (end.x == x) return x;
	TestPath(BlupiRect(start), start, &end);
	return end.x;
}

// The same for one who pulls. He doesn't let go: if the other one is stronger, it takes him along, and if nobody is, all
// stand still. x is where Blupi was. Returns FALSE if this has nothing to do with other players.

BOOL CDecor::ShareHoldOn(int rank, int x)
{
	Grab*	pGrab = &g_grab[CoopGetSelf()];
	POINT	start = m_blupiPos, end = m_blupiPos;

	if (!ShareIsOn() || g_out != OUT_NONE || !IsLevelId(g_id[rank])) return FALSE;
	start.x = end.x = x;
	if (g_against == CoopGetStep()) end.x = m_moveObject[rank].posCurrent.x + ((m_blupiDir == DIR_LEFT) ? DIMOBJX - 12 + CRATEHAND : 12 - CRATEHAND - DIMBLUPIX);
	else if (FindCrate(pGrab, g_id[rank]) == -1 || pGrab->step != CoopGetStep()) return FALSE;
	if (end.x != x) TestPath(BlupiRect(start), start, &end);
	m_blupiPos.x = end.x;
	return TRUE;
}

void CDecor::SharePush(int move)
{
	Grab*	pGrab;
	int		i, id;
	BOOL	bSame;

	if (!ShareIsOn() || move == 0) return;
	pGrab = &g_grab[CoopGetSelf()];

	bSame = (pGrab->nb == m_nbLinkCaisse);
	for (i = 0; i < m_nbLinkCaisse && bSame; i++)
	{
		if (FindCrate(pGrab, g_id[m_linkCaisse[i]]) == -1) bSame = FALSE;
	}
	if (!bSame)
	{
		ShareRelease(FALSE);
		g_serial = g_serial % 250 + 1;
		pGrab->serial = g_serial;
		pGrab->offset = 0;
		for (i = 0; i < m_nbLinkCaisse; i++)
		{
			id = g_id[m_linkCaisse[i]];
			if (!IsLevelId(id)) continue;
			pGrab->id[pGrab->nb] = id;
			pGrab->x[pGrab->nb] = m_moveObject[m_linkCaisse[i]].posCurrent.x;
			g_holder[id] = CoopGetSelf();
			Act(SHARE_GRAB, id, 0, pGrab->x[pGrab->nb], 0, g_serial);
			pGrab->nb++;
		}
	}
	pGrab->offset += move;
	pGrab->step = CoopGetStep();
	g_crateWay[CoopGetSelf()] = move;
}

// The others are shown as they were a moment ago. So a crate can come to the place where somebody was, before his
// computer has told that he was pushed: until then, he is shown beside it. The one who stands on it goes with it.
// Returns how far away from his place. pHold: he only goes with a crate.

int CDecor::ShareFindShift(int player, POINT pos, const CoopSample* pSample, BOOL* pHold)
{
	RECT	rect, crate;
	int		i, j, rank, left, right, way, lift, need = 0;
	BOOL	bLeft;

	*pHold = FALSE;
	if (!ShareIsOn() || pSample->bodyLeft == 0) return 0;
	rank = ShareGetRank(pSample->lift);
	if (rank != -1 && m_moveObject[rank].type != TYPE_CAISSE) rank = -1;
	lift = (rank == -1) ? 0 : m_moveObject[rank].posCurrent.x + pSample->liftX - pos.x;
	if (abs(lift) > CRATEJUMP) rank = -1, lift = 0;
	*pHold = (rank != -1);
	rect = BodyRect(pos, pSample);
	if (rank != -1 && pSample->liftY + pSample->bodyBottom <= 0) return ShareGetWay(rect, lift, FALSE);

	// He stands at it. If nothing else is in his way there, this is his place.
	if (*pHold)
	{
		crate = rect;
		OffsetRect(&crate, lift, 0);
		for (i = 0; i < m_nbRankCaisse && !IsTouching(CrateRect(m_moveObject[m_rankCaisse[i]].posCurrent), crate); i++);
		if (i == m_nbRankCaisse) return lift;
	}
	*pHold = FALSE;

	for (i = 0; i < m_nbRankCaisse; i++)
	{
		pos = m_moveObject[m_rankCaisse[i]].posCurrent;
		crate = CrateRect(pos);
		if (g_shift[player] < 0) crate.right -= g_shift[player]; // it can even be further than him
		if (g_shift[player] > 0) crate.left -= g_shift[player];
		if (crate.bottom - rect.top < CRATEOVER || rect.bottom - crate.top < CRATEOVER || !IsTouching(rect, crate)) continue;

		// Who pushes it? Afterwards, it stays there while he still comes.
		for (j = 0; j < MAXCOOP && FindCrate(&g_grab[j], g_id[m_rankCaisse[i]]) == -1; j++);
		if (j == player || (j == MAXCOOP && g_shift[player] == 0)) continue;
		if (g_shift[player] != 0 && (pos.x + DIMOBJX / 2 < g_shownX[player] + DIMBLUPIX / 2) != (g_shift[player] > 0)) continue; // it is another one
		left = pos.x - rect.right;
		right = pos.x + DIMOBJX - rect.left;
		// It has come from the other side, except if he walks behind it.
		if (g_shift[player] != 0) bLeft = (g_shift[player] < 0);
		else if (g_crateWay[j] > 0) bLeft = (-left < CRATEBACK);
		else bLeft = (right >= CRATEBACK);
		way = bLeft ? left : right;
		if (abs(way) > abs(need)) need = way;
	}
	if (need == 0) return lift;
	way = ShareGetWay(rect, need, FALSE); // the crate can be shown a bit too far, like in ShareShow
	return (abs(need - way) <= CRATEHELD) ? way : 0;
}

// If this changes suddenly, he comes there bit by bit. If it is his place that has changed, he doesn't jump at all.
// Whoever holds a crate stays exactly at it, however his own place comes here.

static int GetHold(int player, POINT pos, int need, int most)
{
	int		move = pos.x + need - g_shownX[player];

	if (abs(move) > CRATEJUMP) return need;
	return g_shownX[player] + max(-most, min(most, move)) - pos.x;
}

int CDecor::ShareGetShift(int player, POINT pos, const CoopSample* pSample)
{
	BOOL	bHold;
	int		need = ShareFindShift(player, pos, pSample, &bHold), shown = pos.x - g_shownX[player];

	if (bHold) return GetHold(player, pos, need, 0); // the crate doesn't move between two parts of a step either
	return (abs(shown + need) <= abs(shown + g_shift[player]) + 1) ? need : g_shift[player];
}

// Where is somebody who moves this crate together with others? The crate is shown as it is now, but his place, and how far
// he is from the crate, were told a moment ago. This doesn't fit together exactly when it changes, and he would shake.

static int GetPlaceAt(int player, int id, int x, POINT pos, int lift)
{
	int		holder = IsLevelId(id) ? g_holder[id] : -1;
	int		shown = g_shownX[player], place = x + lift, hand, move, way, with = 0;

	if (id != g_atId[player])
	{
		g_atId[player] = id;
		g_atWay[player] = (holder == -1) ? 0 : g_crateWay[holder];
		g_atStep[player] = CoopGetStep();
	}
	else if (x != g_atX[player])
	{
		with = x - g_atX[player];
		g_atWay[player] = with;
		g_atStep[player] = CoopGetStep();
	}
	g_atX[player] = x;
	way = g_atWay[player];
	if (way == 0 || CoopGetStep() - g_atStep[player] > 2) return place; // it stands still

	if ((lift < 0) == (way > 0)) // he pushes it: he only goes along when it is too far for his hands, see ShareFollow
	{
		hand = (lift < 0) ? 12 - CRATEHAND - DIMBLUPIX : DIMOBJX - 12 + CRATEHAND;
		place = (way > 0) ? max(pos.x, x + min(lift, hand)) : min(pos.x, x + max(lift, hand));
	}
	move = place - shown;
	if (move != 0 && (move < 0) == (way > 0)) return (abs(move) <= SHIFTWAIT) ? shown : place;
	move -= with;
	if (abs(move) > SHIFTWAIT) return place;
	move = shown + with + max(-StepPart(SHIFTCATCH), min(StepPart(SHIFTCATCH), move));
	return (way > 0) ? min(move, place) : max(move, place);
}

void CDecor::ShareShift()
{
	CoopSample	sample;
	POINT		pos;
	int			i, need, slow, shown, most = StepPart(SHIFTBACK);
	BOOL		bHold;

	if (!ShareIsOn()) return;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopGetBlupiPos(i, &pos, &sample))
		{
			g_shift[i] = 0;
			continue;
		}
		need = ShareFindShift(i, pos, &sample, &bHold);
		slow = g_shift[i] + max(-most, min(most, need - g_shift[i]));
		shown = pos.x - g_shownX[i];
		if (!bHold || sample.liftY + sample.bodyBottom <= 0) g_atId[i] = -1; // he may walk on it
		else need = GetPlaceAt(i, sample.lift, m_moveObject[ShareGetRank(sample.lift)].posCurrent.x, pos, sample.liftX) - pos.x;
		g_shift[i] = bHold ? GetHold(i, pos, need, most) : (abs(shown + need) <= abs(shown + slow) + 1 || abs(shown) > CRATEJUMP) ? need : slow;
		g_shownX[i] = pos.x + g_shift[i];
	}
}

/////////////////////////////////////////////////////////////////////////////
// Slime with any color (see SlimeGet) doesn't fit in the numbers of an action. But the level of all players has the same
// colors in the same order, and slime only gets its color from there: so the number of the color is enough.

#define SLIMEOWN	0x100
#define MAXOWN		120

static int	g_slimeOwn[MAXOWN];
static int	g_nbSlimeOwn = 0;

static int OwnFind(int slime)
{
	int		i;

	for (i = 0; i < g_nbSlimeOwn && g_slimeOwn[i] != slime; i++);
	return (i < g_nbSlimeOwn) ? i : -1;
}

static void OwnInit()
{
	BOOL	bOriginal;
	int		i, j, slime, size;
	void*	pLevel = (void*)CoopGetLevel(&size, &bOriginal);

	g_nbSlimeOwn = 0;
	for (j = 0; j < 2; j++)	// those of the slime creatures come last: up to version 1.64, they are not there
	{
		for (i = 0; pLevel != NULL && i < LevelGetNbObject(pLevel, size) && g_nbSlimeOwn < MAXOWN; i++)
		{
			slime = (j == 0) ? SlimeGet(LevelGetObject(pLevel, i)) : SlimeGetCreature(LevelGetObject(pLevel, i));
			if ((slime & PAINT_ON) && OwnFind(slime) == -1) g_slimeOwn[g_nbSlimeOwn++] = slime;
		}
	}
}

// As it is in an action. A level with more colors than that: the usual slime.

static int SlimePack(int slime)
{
	int		own = (slime & PAINT_ON) ? OwnFind(slime) : -1;

	return (own != -1) ? SLIMEOWN + own : (slime & PAINT_ON) ? 0 : slime;
}

static int SlimeUnpack(int value)
{
	return (value < SLIMEOWN) ? value : (value - SLIMEOWN < g_nbSlimeOwn) ? g_slimeOwn[value - SLIMEOWN] : 0;
}

static BOOL SlimeIsPacked(int value)
{
	return value >= 0 && (value < NBSLIME || (value >= SLIMEOWN && value < SLIMEOWN + g_nbSlimeOwn));
}

// SHARE_START: above its lower 8 bits, the type has the number of such a color + 1.

static int StartGetType(const CoopAction* pAction)
{
	return pAction->type & 0xFF;
}

static int StartGetSlime(const CoopAction* pAction)
{
	return (pAction->type > 0xFF) ? SLIMEOWN + (pAction->type >> 8) - 1 : pAction->value / SLIMEVALUE;
}

/////////////////////////////////////////////////////////////////////////////
// The step of the level

void CDecor::ShareInit()
{
	int		i;

	g_bShare = CoopIsPlaying();
	g_bShareMine = FALSE;
	if (!g_bShare) return;

	ZeroMemory(g_bGone, sizeof(g_bGone));
	ZeroMemory(g_keyUsed, sizeof(g_keyUsed));
	ZeroMemory(g_keyCheat, sizeof(g_keyCheat));
	g_stamp.SetDim(g_celX, g_celY);
	ZeroMemory(g_stamp.cell, g_stamp.GetSize());
	ZeroMemory(g_grab, sizeof(g_grab));
	ZeroMemory(g_bGhost, sizeof(g_bGhost));
	g_out = OUT_NONE;
	g_against = -1;
	g_let = 0;
	ZeroMemory(g_crateWay, sizeof(g_crateWay));
	memset(g_crateHeard, -1, sizeof(g_crateHeard));
	ZeroMemory(g_shift, sizeof(g_shift));
	memset(g_atId, -1, sizeof(g_atId));
	ZeroMemory(g_levelType, sizeof(g_levelType));
	ZeroMemory(g_levelChest, sizeof(g_levelChest));
	g_nextId = 0;
	g_serial = 0;
	g_nbSwitch = 0;
	ZeroMemory(g_early, sizeof(g_early));
	g_nextEarly = 0;
	ZeroMemory(g_born, sizeof(g_born));
	g_nestGone = 0;
	ZeroMemory(g_swarm, sizeof(g_swarm));
	g_justOut = -1;
	ZeroMemory(g_slime, sizeof(g_slime));
	g_slimeTold = 0;
	ZeroMemory(&g_talkTold, sizeof(g_talkTold));
	g_talkTold.bKnown = TRUE;
	g_blupi = m_blupiPos;
	for (i = 0; i < g_nbPlace; i++)
	{
		if (g_truth[i + 1] == -1) g_truth[i + 1] = m_moveObject[i].posCurrent.x;
		g_type[i] = m_moveObject[i].type;
		g_id[i] = (g_type[i] == 0) ? ID_NONE : i + 1;
		g_levelType[i + 1] = g_type[i];
		g_levelChest[i + 1] = ChestGetGroup(&m_moveObject[i]);
		g_bSawOn[i + 1] = (m_moveObject[i].icon != ICON_SAWSTILL);
		if (NestIs(g_type[i])) g_nestPos[i + 1] = m_moveObject[i].posStart;
	}
	g_bKeyMore = KeyGetAll() >= (1 << NBKEYUSUAL);
	OwnInit();
}

// What all players know about the level, for one who comes in later (see CDecor::JoinState). The host writes it at the
// end of a step. He has already done everything of the others that was shown to him until then. What still waits
// comes behind the state (CoopSendState), and has to find the same as here.
//
// Not in it, because it is only for this player: g_nextId, g_serial, g_bCancel, g_bGhost, g_justOut, g_blupi and his
// own g_grab. Only the host needs g_holderSerial and g_holderX. g_levelType comes with the level. g_winner, g_watch...
// and g_leave: nobody comes in then (ShareIsLeaving).

#define MAXLEVELX	((g_celX - 1) * DIMOBJX)	// the last place of a crate

void CDecor::ShareState(CState* pState)
{
	static BYTE	seen[SHRT_MAX + 1];
	Grab*	pGrab;
	Switch*	pSwitch;
	static int	id[MAXMOVEOBJECT];
	int		i, j, type, last = SHRT_MAX - 1;

	// The numbers of the objects: of the level, or of the players.
	for (i = 0; i < g_nbPlace; i++) id[i] = (g_id[i] == ID_NEW) ? ID_LOCAL : g_id[i];
	pState->List(id, g_nbPlace, ID_LOCAL, last);
	ZeroMemory(seen, sizeof(seen));
	for (i = 0; i < g_nbPlace && pState->IsLoad(); i++)
	{
		g_id[i] = id[i];
		type = g_type[i] = m_moveObject[i].type;
		if ((type == 0) != (g_id[i] == ID_NONE)) pState->Fail();
		if (g_id[i] <= 0) continue;
		if (seen[g_id[i]]) pState->Fail();
		seen[g_id[i]] = TRUE;
		if (IsLevelId(g_id[i]))
		{
			if (type != g_levelType[g_id[i]] && !(type == TYPE_BOMBEFOLLOW2 && g_levelType[g_id[i]] == TYPE_BOMBEFOLLOW1)) pState->Fail();
		}
		else if (g_id[i] < g_firstId || (g_id[i] >= g_firstId + NBPLAYER * MAXCOOP && !IsNestId(g_id[i]))) pState->Fail();
	}

	pState->List(g_bGone, g_nbLevel, FALSE, TRUE);
	for (i = 0; i < (g_bKeyMore ? NBKEY : NBKEYUSUAL); i++) // up to version 1.5, there are only the usual ones
	{
		pState->Num(g_keyUsed[i], 0, 0xFFFF);
		pState->Num(g_keyCheat[i], 0, 0xFFFF);
	}
	pState->List(g_stamp.cell, g_celX * g_celY, 0, INT_MAX);

	pState->Num(g_nbSwitch, 0, MAXSWITCH);
	for (i = 0; i < g_nbSwitch; i++)
	{
		pSwitch = &g_switch[i];
		pState->Num(pSwitch->stamp, 0, INT_MAX);
		pState->Num(pSwitch->x, 0, g_celX - 1);
		pState->Num(pSwitch->y, 0, g_celY - 1);
		pState->Num(pSwitch->bState, FALSE, TRUE);
	}

	// Crates and homing bombs.
	pState->List(g_holder, g_nbLevel, -1, MAXCOOP - 1);
	for (i = 1; i < g_nbLevel; i++)
	{
		if (g_levelType[i] == TYPE_CAISSE) pState->Num(g_truth[i], 0, MAXLEVELX);
	}
	for (i = 0; i < MAXCOOP; i++)
	{
		pGrab = &g_grab[i];
		pState->Num(pGrab->nb, 0, g_nbPlace);
		if (pGrab->nb == 0) continue;
		pState->Num(pGrab->serial, 0, 255);
		pState->Num(pGrab->offset, -g_celX * DIMOBJX, g_celX * DIMOBJX);
		for (j = 0; j < pGrab->nb; j++)
		{
			pState->Num(pGrab->id[j], 1, g_nbLevel - 1);
			pState->Num(pGrab->x[j], 0, MAXLEVELX);
		}
	}
	for (i = 1; i < g_nbLevel; i++)
	{
		if (g_levelType[i] != TYPE_BOMBEFOLLOW1 && g_levelType[i] != TYPE_BOMBEFOLLOW2) continue;
		pState->Num(g_target[i].x, 0, g_celX * DIMOBJX - 1);
		pState->Num(g_target[i].y, 0, g_celY * DIMOBJY - 1);
	}

	for (i = 0; i < NBEARLY; i++)
	{
		pState->Num(g_early[i], 0, last);
		pState->Num(g_earlyStep[i], 0, INT_MAX);
	}
	pState->Num(g_nextEarly, 0, NBEARLY - 1);
	for (i = 0; i < MAXCOOP; i++)
	{
		type = max(g_door[i], -1);
		pState->Num(type, -1, (HubFind(-1) != -1) ? HUBBACK : MAXDOOR);
		if (pState->IsLoad()) g_door[i] = type;
		if (type == -1) continue;
		pState->Num(g_doorPos[i].x, -DIMOBJX, g_celX * DIMOBJX - 1);
		pState->Num(g_doorPos[i].y, -DIMOBJY, g_celY * DIMOBJY - 1);
	}

	if (!pState->IsLoad()) return;
	ShareEnter(CoopGetSelf());
	g_nextId = m_time % NBPLAYER; // a player before him with the same number could have left something behind
	for (i = 1; i < g_nbLevel; i++)
	{
		if (g_holder[i] == CoopGetSelf()) g_holder[i] = -1;
	}
}

// After CDecor::JoinLoad, with a level that was saved: other players come into it now. What the ones from then had in their
// hands is free, and nobody is at a door or at the goal.

void CDecor::ShareAlone()
{
	int		i, id;

	for (i = 0; i < g_nbPlace; i++)
	{
		id = g_id[i];
		if (IsLevelId(id) && g_holder[id] != -1 && g_levelType[id] == TYPE_CAISSE) g_truth[id] = min(max(m_moveObject[i].posCurrent.x, 0), MAXLEVELX);
	}
	for (i = 1; i < g_nbLevel; i++) g_holder[i] = -1;
	for (i = 0; i < MAXCOOP; i++) ShareEnter(i);
}

// The number of the first thing that comes out of a nest, or -1

static int GetNestId(int id)
{
	int		i, nest = 0;

	for (i = 1; i < id; i++) nest += NestIs(g_levelType[i]);
	return (nest < MAXNEST) ? NESTFIRSTID + nest * NBNEST : -1;
}

// Something comes out of a nest, at the same moment on every computer (see CDecor::NestStep). All give it the same number,
// so that they know which one is meant when somebody has shot it. born: the first step when it is there. bReplace: also
// if there still is one with this number. Returns its place, or -1.

int CDecor::ShareNest(int nest, int number, int type, int born, BOOL bReplace)
{
	int		i, id;

	if (!ShareIsOn()) return MoveObjectFree();
	if (!IsLevelId(nest)) return -1;
	id = GetNestId(nest);
	if (id == -1) return -1;
	id += number;
	for (i = 0; i < NBEARLY && (g_early[i] != id || CoopGetStep() - g_earlyStep[i] > MAXEARLY); i++);
	if (i < NBEARLY)
	{
		g_early[i] = 0;
		return -1;
	}
	i = Find(id);
	if (i != -1 && !bReplace) return -1;
	if (i == -1) i = ShareFindPlace(TRUE);
	if (i == -1) return -1;
	g_id[i] = id;
	g_type[i] = type;
	g_born[i] = born;
	return i;
}

// If two players have destroyed the same nest before they knew of each other, the first one counts. What has come out of it
// for the other one goes away again. Returns FALSE if this isn't the first one.

BOOL CDecor::ShareSwarmIsFirst(int id, int step, int player, int number)
{
	int		i, stamp = step * MAXCOOP + player + 1, first;

	if (!IsLevelId(id) || (g_swarm[id] != 0 && g_swarm[id] <= stamp)) return FALSE;
	first = GetNestId(id);
	for (i = 0; i < g_nbPlace && g_swarm[id] != 0; i++)
	{
		if (g_id[i] < first || g_id[i] >= first + NBNEST || (g_id[i] - first - g_swarmNumber[id] + NBNEST) % NBNEST >= NBSWARM) continue;
		g_id[i] = ID_NONE;
		g_type[i] = 0;
		m_moveObject[i].type = 0;
	}
	g_swarm[id] = stamp;
	g_swarmNumber[id] = (BYTE)number;
	return TRUE;
}

// Somebody has destroyed a nest. What has come out of it for him comes out of it here too, and is where it is for him.

static BOOL	g_bAfter = FALSE;		// the objects have already moved, see ShareLate

void CDecor::ShareSwarm(const CoopAction* pAction)
{
	NestSwarm	swarm;
	int			id = pAction->id, late = CoopGetStep() - pAction->step + (g_bAfter && g_bStepEnd);

	if (pAction->value < 1 || pAction->value > NBNEST || !IsLevelId(id) || !NestIs(g_levelType[id])) return;
	swarm.number = pAction->value - 1;
	swarm.way[0] = (WORD)pAction->x.value;
	swarm.way[1] = (WORD)pAction->y.value;
	swarm.way[2] = (WORD)pAction->endX.value;
	if (!ShareSwarmIsFirst(id, pAction->step, pAction->player, swarm.number)) return;
	SwarmPut(id, g_levelType[id], g_nestPos[id], &swarm, min(max(late, -1), MAXSWARMLATE));
}

// Somebody has destroyed a nest. The others hear of it a bit later. What has come out of it since then is not there for him.

void CDecor::NestLost(int id, int step)
{
	int		i, first = GetNestId(id);

	if (first == -1) return;
	for (i = 0; i < g_nbPlace; i++)
	{
		if (g_id[i] < first || g_id[i] >= first + NBNEST || g_born[i] < step) continue;
		g_id[i] = ID_NONE;
		g_type[i] = 0;
		m_moveObject[i].type = 0;
	}
}

void ShareForget(int rank)
{
	if (ShareIsOn()) g_id[rank] = ID_LOCAL;
}

int ShareGetSlime(int player)
{
	return (ShareIsOn() && player >= 0 && player <= MAXCOOP) ? g_slime[player] : 0;
}

// Looks for what has appeared or disappeared.

void CDecor::ShareScan()
{
	int		i, type, id, slime;

	if (!ShareIsOn()) return;
	i = (g_justOut == -1) ? -1 : Find(g_justOut);
	if (i == -1 || ((abs(m_blupiPos.x - m_moveObject[i].posCurrent.x) > 30 || abs(m_blupiPos.y - m_moveObject[i].posCurrent.y) > 30) && !SubIsNear(i))) g_justOut = -1; // as m_blupiPosHelico
	for (i = 0; i < g_nbPlace; i++)
	{
		type = m_moveObject[i].type;
		if (g_id[i] > 0 && type != g_type[i])
		{
			if (g_type[i] == TYPE_BOMBEFOLLOW1 && type == TYPE_BOMBEFOLLOW2)
			{
				g_type[i] = type;
				continue;
			}
			Gone(g_id[i], g_type[i]);
			g_id[i] = g_bShareMine ? ID_NEW : ID_LOCAL;
		}
		if (type == 0) g_id[i] = ID_NONE;
		if (g_id[i] != ID_NEW) continue;

		g_id[i] = ID_LOCAL;
		g_type[i] = type;
		if (!IsSent(type)) continue;
		id = 0;
		if (IsPerso(type) || IsVehicle(type) || type == TYPE_BALLE || type == TYPE_DYNAMITEf)
		{
			do
			{
				id = g_firstId + CoopGetSelf() * NBPLAYER + g_nextId;
				g_nextId = (g_nextId + 1) % NBPLAYER;
			}
			while (Find(id) != -1);
			g_id[i] = id;
		}
		slime = SlimePack(SlimeGet(&m_moveObject[i]));
		if (slime >= SLIMEOWN)
		{
			type |= (slime - SLIMEOWN + 1) << 8;
			slime = 0;
		}
		Act(SHARE_START, id, type, m_moveObject[i].posStart.x, m_moveObject[i].posStart.y, m_moveObject[i].stepAdvance + SLIMEVALUE * slime, m_moveObject[i].posEnd.x, m_moveObject[i].posEnd.y);
	}
	if (g_nestGone != 0) NestLost(g_nestGone, CoopGetStep() + 1);
	g_nestGone = 0;
}

// Some levels are almost full of objects. What another player only does for the eye must not take the last
// places, and has to go away for something that is needed.

int CDecor::ShareFindPlace(BOOL bNeeded)
{
	int		i, nb = 0, old = -1;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == 0) nb++;
		else if (g_id[i] == ID_LOCAL && IsSent(m_moveObject[i].type) && m_moveObject[i].type != TYPE_BALLE && m_moveObject[i].type != TYPE_BRIDGE && !IsVehicle(m_moveObject[i].type)) old = i;
	}
	if (!bNeeded && nb < KEEPFREE) return -1;
	if (nb == 0 && old != -1) m_moveObject[old].type = 0;
	return MoveObjectFree();
}

void CDecor::SharePlace(int rank, POINT pos)
{
	m_moveObject[rank].posCurrent = m_moveObject[rank].posStart = m_moveObject[rank].posEnd = pos;
}

// What the players have taken or destroyed in a step has disappeared after the objects have moved. It is the same in a
// recording: else a shot would miss the enemy that it has hit, and fly on to the next one.

static CoopAction	g_late[MAXLATE];
static int			g_nbLate = 0;

static BOOL AddLate(const CoopAction* pAction)
{
	if (!CoopIsReplay() || !ReplayIsRecord() || pAction->kind != SHARE_REMOVE || !IsLevelId(pAction->id) || g_nbLate == MAXLATE) return FALSE;
	g_late[g_nbLate++] = *pAction;
	return TRUE;
}

// In a recording, the shot of an enemy can be there a bit longer than in the game, where it has ended at one of the players.
// It then must not destroy an enemy that nobody has lost.

BOOL ShareIsMissed(int rank)
{
	int		i, id = g_id[rank];

	if (!CoopIsReplay() || !ReplayIsRecord() || !IsLevelId(id)) return FALSE;
	for (i = 0; i < g_nbLate && g_late[i].id != id; i++);
	return i == g_nbLate && !CoopIsComing(SHARE_REMOVE, id);
}

void CDecor::ShareLate()
{
	int		i;

	g_bAfter = TRUE;
	for (i = 0; i < g_nbLate; i++) ShareApply(&g_late[i]);
	g_bAfter = FALSE;
	g_nbLate = 0;
}

// Another player has done something.

void CDecor::ShareApply(const CoopAction* pAction)
{
	Grab*	pGrab = &g_grab[pAction->player];
	POINT	pos = { pAction->x, pAction->y };
	int		i, icon, rank, type, id = pAction->id;
	BOOL	bOld, bRest = FALSE;
	char	res[100], text[200];
	NpcTold	talk;

	switch (pAction->kind)
	{
	case SHARE_START:
		type = StartGetType(pAction);
		if (type == TYPE_BRIDGE && (pos.x < 0 || pos.y < 0 || m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon != 364)) break; // it already falls
		for (i = 0; i < NBEARLY && (id == 0 || g_early[i] != id || CoopGetStep() - g_earlyStep[i] > MAXEARLY); i++);
		if (i < NBEARLY)
		{
			g_early[i] = 0;
			break;
		}
		i = (id != 0) ? Find(id) : -1; // the numbers begin again after a while
		if (i == -1) i = ShareFindPlace(id != 0 || type == TYPE_BRIDGE);
		if (i == -1) break;
		ObjectSetRaw(&m_moveObject[i], 0); // of what was there before
		m_moveObject[i].type = type;
		m_moveObject[i].posCurrent = pos;
		m_moveObject[i].posStart = pos;
		m_moveObject[i].posEnd = POINT(pAction->endX, pAction->endY);
		m_moveObject[i].stepAdvance = max(SlimeHas(type) ? pAction->value % SLIMEVALUE : pAction->value, 1);
		SlimeSet(&m_moveObject[i], SlimeUnpack(StartGetSlime(pAction)));
		SubAdapt(&m_moveObject[i]);
		m_moveObject[i].step = STEP_STOPSTART;
		g_type[i] = type;
		g_id[i] = (id >= g_firstId) ? id : ID_LOCAL;
		MoveObjectStepIcon(i);
		MoveObjectPriority(i);
		break;

	case SHARE_REMOVE:
		i = Find(id);
		if (IsLevelId(id))
		{
			if (!IsShared(id, g_levelType[id]))
			{
				if (!CoopIsReplay() || i == -1) break; // only a recording has this: what he has taken for himself
				g_id[i] = ID_NONE;
				m_moveObject[i].type = 0;
				break;
			}
			bRest = IsRest(id, g_levelType[id]);
			g_bGone[id] = TRUE;
		}
		else if (i == -1)
		{
			g_early[g_nextEarly] = id;
			g_earlyStep[g_nextEarly] = CoopGetStep();
			g_nextEarly = (g_nextEarly + 1) % NBEARLY;
		}
		if (i == -1 && IsLevelId(id) && NestIs(g_levelType[id]) && (pAction->value != 0 || !CoopIsReplay()))	// the same dynamite has already destroyed it here
		{
			NestLost(id, pAction->step);
			ShareSwarm(pAction);
		}
		if (i == -1 || !IsShared(id, g_type[i])) break;
		if (g_type[i] == TYPE_TRESOR && IsLevelId(id) && !bRest)
		{
			// Everybody hears it like the one who has it, wherever he is.
			icon = ChestCount();
			m_pSound->PlayOther(pAction->player, (icon == 1) ? SOUND_LASTTRESOR : SOUND_TRESOR, POINT(LXIMAGE / 2, LYIMAGE / 2));
		}
		if (IsLevelId(id) && !bRest) ShareTell(pAction->player, g_type[i], pAction->step);
		if (KeyGetRank(g_type[i]) != -1)
		{
			m_pSound->PlayOther(pAction->player, SOUND_TRESOR, GetPosSound(m_moveObject[i].posCurrent));
		}
		g_id[i] = ID_NONE;
		m_moveObject[i].type = 0;
		if (g_type[i] == TYPE_CAISSE) UpdateCaisse();
		if (NestIs(g_type[i]))
		{
			NestLost(id, pAction->step);
			ShareSwarm(pAction);
		}
		break;

	case SHARE_BLOCK:
		if (IsNewer(pos.x, pos.y, pAction->step, pAction->player)) ModifDecor(POINT(pos.x * DIMOBJX, pos.y * DIMOBJY), pAction->type);
		break;

	case SHARE_SWITCH:
		i = AddSwitch(pAction->step, pAction->player, pos.x, pos.y, pAction->value);
		if (i == -1) break;
		for (rank = i; rank < g_nbSwitch; rank++) ActiveSwitch(g_switch[rank].bState, POINT(g_switch[rank].x, g_switch[rank].y), CoopGetStep() - SwitchGetStep(rank));
		SawCorrect(i);
		break;

	case SHARE_OPEN:
		icon = m_decor[pos.x][pos.y].icon;
		if (IsDoorIcon(icon)) OpenDoor(pos);
		break;

	case SHARE_KEY:
		g_keyCheat[pAction->value] += pos.x;
		break;

	case SHARE_SOUND:
		if (pAction->type == SOUND_ANGEL && pAction->value != SOUND_STOP && pAction->value != SOUND_EMOTE) AngelStart(pAction->player, pos, IsLave(pos));
		if ((pAction->type == SOUND_PUSH || pAction->type == SOUND_POP) && pAction->value != SOUND_STOP && pAction->value != SOUND_EMOTE)
		{
			// Up to version 1.23, one who pulled a crate that somebody else had let it go and took it again all the time.
			i = g_crateHeard[pAction->player][pAction->type == SOUND_POP];
			g_crateHeard[pAction->player][pAction->type == SOUND_POP] = CoopGetStep();
			if (i != -1 && CoopGetStep() >= i && CoopGetStep() - i < CRATESOUND * CoopGetSpeed() / SPEEDONE) break;
		}
		if (pAction->value == SOUND_STOP) m_pSound->StopOther(pAction->player, pAction->type);
		else if (pAction->value == SOUND_EMOTE || (pAction->type != SOUND_ENDOK && pAction->type != SOUND_BYE && pAction->type != SOUND_TRESOR)) m_pSound->PlayOther(pAction->player, pAction->type, GetPosSound(pos)); // see SHARE_WIN, ShareGoToDoor and SHARE_REMOVE
		break;

	case SHARE_WIN:
		if (g_winner != -1 || g_leave != -1 || CoopIsBattle()) break; // somebody else was faster
		g_winner = pAction->player;
		g_watchPos = pos;
		m_pSound->PlayOther(pAction->player, SOUND_ENDOK, POINT(LXIMAGE / 2, LYIMAGE / 2));
		if (pAction->value & WINDANCE) GoalDance((pAction->value & WINKEY) != 0);
		break;

	case SHARE_DOOR:
		g_door[pAction->player] = pAction->value;
		g_doorPos[pAction->player] = pos;
		if (pAction->value == -1 || g_leave != -1 || CountDoor(pAction->value) >= CoopGetDoorNeed()) break; // now they go through it
		if (CoopGetStep() - g_doorStep[pAction->player] < DOORTELL * CoopGetSpeed() / SPEEDONE) break;
		g_doorStep[pAction->player] = CoopGetStep();
		CoopTell(TX_COOPATDOOR, CoopGetName(pAction->player));
		break;

	case SHARE_LEAVE:
		ShareGoToDoor(pAction->value, id, pos);
		break;

	case SHARE_GOAL:
		bOld = g_bTouched[pAction->player];
		g_goal[pAction->player] = pAction->value;
		g_goalPos[pAction->player] = pos;
		if (pAction->value) g_bTouched[pAction->player] = TRUE;
		if (!pAction->value || g_winner != -1 || g_leave != -1) break;
		if (ShareIsWaiting() && pAction->player < CoopGetSelf() && abs(pos.x - g_goalPos[CoopGetSelf()].x) < GOALNEAR && abs(pos.y - g_goalPos[CoopGetSelf()].y) < DIMBLUPIY)
		{
			g_goalPos[CoopGetSelf()] = GoalPlace(g_goalNum, CoopGetSelf(), m_blupiPos); // both have come at the same time
			g_goalFrom = m_blupiPos;
			g_goalWay = 0;
			TellGoal(TRUE);
		}
		if (CountGoal() == CoopGetNbFighter()) break; // now the level is won
		if (bOld && CoopGetOption(COOPOPTION_ONCE)) break; // they have already read it
		if (CoopGetStep() - g_goalStep[pAction->player] < DOORTELL * CoopGetSpeed() / SPEEDONE) break;
		g_goalStep[pAction->player] = CoopGetStep();
		LoadString(TX_COOPATGOAL, res, 100);
		sprintf(text, res, CoopGetName(pAction->player), CountGoal(), CoopGetNbFighter());
		NotifPush(text);
		break;

	case SHARE_ALLGOAL:
		g_goalPos[id] = pos;
		GoalAll(id, pAction->value);
		break;

	case SHARE_ALLDOORS:
		SetAllMissions(pAction->value);
		break;

	case SHARE_CLOUD:
		if (id != CoopGetSelf()) break;
		m_blupiCloud = FALSE;
		m_jauges[JAUGE_POWER].SetHide(TRUE);
		break;

	case SHARE_DIE:
		LoadString((pAction->value == 0) ? 261 : (pAction->value == 1) ? 260 : 259, res, 100);
		sprintf(text, res, CoopGetName(pAction->player), pAction->value);
		NotifPush(text);
		break;

	case SHARE_SIZE:
		SizeSet(pAction->player, pAction->value, pAction->x == TRUE);
		break;

	case SHARE_BRING:
		BringAsk(pAction->player, pos, POINT(pAction->endX, pAction->endY));
		break;

	case SHARE_GIVEN:
		GivenSet(pAction->value | (pAction->x << GIVENOLD) | (pAction->y << GIVENMORE));
		break;

	case SHARE_GIFT:
		GiftAsk(pAction->value);
		break;

	case SHARE_SLIME:
		g_slime[pAction->player] = SlimeUnpack(pAction->value);
		break;

	case SHARE_TALK:
		ZeroMemory(&talk, sizeof(talk));
		talk.bKnown = TRUE;
		if (pAction->value != 0)
		{
			talk.bOn    = TRUE;
			talk.place  = pos;
			talk.box    = (pAction->value == -1) ? NPC_END : pAction->value - 1;
			talk.answer = pAction->type % 16;
			talk.said   = pAction->type / 16 - 1;
		}
		NpcTell(pAction->player, &talk);
		break;

	case SHARE_GRAB:
		if (pGrab->nb == 0 || pGrab->serial != pAction->value)
		{
			pGrab->nb = 0;
			pGrab->offset = 0;
			pGrab->serial = pAction->value;
		}
		if (pGrab->nb == g_nbPlace) break;
		pGrab->id[pGrab->nb] = id;
		pGrab->x[pGrab->nb++] = pos.x;
		ShareSetCrate(id, pos.x);
		break;

	case SHARE_PLACE:
		// Its place is the last one that the host has told, however many have arrived since then.
		if (pAction->player == CoopGetSelf())
		{
			if (pGrab->nb != 0 && pGrab->serial == pAction->value) ShareRelease(TRUE); // the host has refused it
		}
		else if (pGrab->serial == pAction->value) pGrab->nb = 0;
		for (i = 0; i < g_grab[CoopGetSelf()].nb && g_grab[CoopGetSelf()].id[i] != id; i++);
		if (i == g_grab[CoopGetSelf()].nb) ShareSetCrate(id, g_truth[id]);
		break;

	case SHARE_WAKE:
		i = Find(id);
		if (i == -1) break;
		g_target[id] = m_moveObject[i].posCurrent;
		if (m_moveObject[i].type == TYPE_BOMBEFOLLOW1) m_moveObject[i].type = g_type[i] = TYPE_BOMBEFOLLOW2;
		break;

	case SHARE_GO:
		g_target[id] = pos;
		i = Find(id);
		if (i != -1 && m_moveObject[i].type == TYPE_BOMBEFOLLOW1) SharePlace(i, pos);
		break;

	case SHARE_SLEEP:
		i = Find(id);
		if (i == -1 || m_moveObject[i].type != TYPE_BOMBEFOLLOW2) break;
		m_moveObject[i].type = g_type[i] = TYPE_BOMBEFOLLOW1;
		if (g_target[id].x != 0 || g_target[id].y != 0) SharePlace(i, g_target[id]);
		break;
	}
}

// The crates of the others are where they were when their Blupis were where they are shown.

void CDecor::ShareShow()
{
	Grab*	pGrab;
	int		i, j, move, way, rest;

	if (!ShareIsOn()) return;
	for (i = 0; i < MAXCOOP; i++)
	{
		pGrab = &g_grab[i];
		if (i == CoopGetSelf() || pGrab->nb == 0) continue;
		CoopGetCrate(i, pGrab->serial, &pGrab->offset);
		for (j = 0, way = 0; j < pGrab->nb; j++)
		{
			move = ShareMoveCrate(pGrab->id[j], min(max(PlaceOfCrate(pGrab->x[j], pGrab->offset), 0), (g_celX - 1) * DIMOBJX));
			if (abs(move) > abs(way)) way = move;
		}
		if (way == 0) continue;
		g_crateWay[i] = way;
		rest = ShareMoveBlupi(pGrab->id, pGrab->nb, way);
		if (rest != 0 && abs(rest) <= CRATEHELD)
		{
			// It is only shown too far because the newest place of it has not arrived, see FindPlace.
			for (j = 0; j < pGrab->nb; j++)
			{
				if (Find(pGrab->id[j]) != -1) ShareMoveCrate(pGrab->id[j], m_moveObject[Find(pGrab->id[j])].posCurrent.x - rest);
			}
		}
		ShareSetGhost(pGrab->id, pGrab->nb);
	}
	ShareGetFree();
}

// Before the objects move.

void CDecor::ShareStepBegin()
{
	CoopAction	action;
	POINT		pos;
	int			i, id;

	if (CoopIsPlaying()) CoopStepPart();
	if (!ShareIsOn()) return;

	if (g_bCancel) ShareRelease(TRUE);
	g_bCancel = FALSE;
	while (CoopGetAction(&action))
	{
		if (!AddLate(&action)) ShareApply(&action);
	}
	ShareShow();
	CoopSounds();

	if (!g_bStepEnd) return;
	AngelStep();
	for (i = 0; i < g_nbPlace; i++)
	{
		id = g_id[i];
		if (!IsLevelId(id) || m_moveObject[i].type != TYPE_BOMBEFOLLOW2 || g_holder[id] == -1 || g_holder[id] == CoopGetSelf()) continue;
		pos = m_moveObject[i].posCurrent;
		if (abs(g_target[id].x - pos.x) > DIMOBJX || abs(g_target[id].y - pos.y) > DIMOBJY) pos = g_target[id];
		pos.x += min(max(g_target[id].x - pos.x, -2), 2);
		pos.y += min(max(g_target[id].y - pos.y, -2), 2);
		SharePlace(i, pos);
	}
}

// How many there are for everybody. What still flies to the counter of this player is not counted yet.

int CDecor::ShareGetNb(int type)
{
	int		i, nb = 0, icon = 6, channel = CHELEMENT; // see VoyageStep
	BYTE	bSeen[MAXCHESTGROUP + 1] = { 0 };

	for (i = 1; i < g_nbLevel; i++)
	{
		if (!g_bGone[i] || g_levelType[i] != type) continue;
		if (g_levelChest[i] == 0 || !bSeen[g_levelChest[i]]) nb++;
		bSeen[g_levelChest[i]] = TRUE;
	}
	if (type != TYPE_TRESOR)
	{
		i = KeyGetRank(type);
		nb += g_keyCheat[i] - g_keyUsed[i];
		icon = KeyGetIcon(i, &channel);
	}
	if (m_voyageIcon == icon && m_voyageChannel == channel) nb--;
	return nb;
}

void CDecor::ShareCount()
{
	int		i, nb = ShareGetNb(TYPE_TRESOR);

	if (nb != m_nbTresor)
	{
		if (nb > m_nbTresor) m_pSound->PlayImage(SOUND_JUMPEND, POINT(572, 436), -1);
		m_nbTresor = nb;
		OpenDoorsTresor();
	}
	for (i = 0; i < NBKEY; i++)
	{
		if (ShareGetNb(KeyGetType(i)) > 0) m_blupiCle |= 1 << i;
		else m_blupiCle &= ~(1 << i);
	}
}

// After Blupi, at the end of a step.

void CDecor::ShareStepEnd()
{
	Grab*	pGrab;
	NpcTold	talk;
	int		i, id;
	BOOL	bFar;

	if (!ShareIsOn()) return;

	// In a battle, each player has his own treasures and keys, and the last one has no others to look at him.
	if (!CoopIsBattle()) ShareCount();

	if (m_blupiAction == ACTION_WIN && g_winner == -1 && !CoopIsBattle())
	{
		g_winner = CoopGetSelf();
		Act(SHARE_WIN, 0, 0, m_blupiPos.x, m_blupiPos.y, WINDANCE | (m_bFoundCle ? WINKEY : 0));
		if (IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase) GoalGlad();
	}
	ShareLeave();
	GoalStepEnd();
	ShareLeaveIdle();
	if (m_slimeOn != g_slimeTold)
	{
		g_slimeTold = m_slimeOn;
		Act(SHARE_SLIME, 0, 0, 0, 0, SlimePack(m_slimeOn));
	}
	NpcGetTold(&talk);
	if (memcmp(&talk, &g_talkTold, sizeof(talk)) != 0)
	{
		g_talkTold = talk;
		Act(SHARE_TALK, 0, talk.answer + 16 * (talk.said + 1), talk.place.x, talk.place.y, !talk.bOn ? 0 : (talk.box == NPC_END) ? -1 : talk.box + 1);
	}

	// Has a teleporter brought him here?
	bFar = (abs(m_blupiPos.x - g_blupi.x) > DIMOBJX || abs(m_blupiPos.y - g_blupi.y) > DIMOBJY);
	g_blupi = m_blupiPos;

	pGrab = &g_grab[CoopGetSelf()];
	if (pGrab->nb != 0 && CoopGetStep() - pGrab->step > CRATEHOLD * CoopGetSpeed() / SPEEDONE) ShareRelease(FALSE);

	for (i = 0; i < g_nbPlace; i++)
	{
		id = g_id[i];
		if (!IsLevelId(id)) continue;
		if (m_moveObject[i].type == TYPE_CAISSE)
		{
			// Where he comes back after an accident or out of a teleporter, there can be a crate now.
			if (g_bGhost[id] || !m_blupiFocus || bFar) g_bGhost[id] = ShareIntersect(i);
			else if (ShareIntersect(i, CRATEDEEP)) g_bGhost[id] = TRUE;
		}
		if (m_moveObject[i].type == TYPE_BOMBEFOLLOW2 && g_holder[id] == CoopGetSelf() && CoopGetStep() % FOLLOWSEND == 0)
		{
			if (g_target[id].x == m_moveObject[i].posCurrent.x && g_target[id].y == m_moveObject[i].posCurrent.y) continue;
			g_target[id] = m_moveObject[i].posCurrent;
			Act(SHARE_GO, id, 0, g_target[id].x, g_target[id].y);
		}
	}
}

// A cheat has changed the level.

void CDecor::ShareCheat()
{
	int		i, nb;

	if (!ShareIsOn()) return;
	ShareScan();
	if (CoopIsBattle()) return;
	for (i = 0; i < NBKEY; i++)
	{
		nb = ShareGetNb(KeyGetType(i));
		if ((m_blupiCle & (1 << i)) == 0 || nb > 0) continue;
		g_keyCheat[i] += 1 - nb;
		Act(SHARE_KEY, 0, 0, 1 - nb, 0, i);
	}
	ShareCount();
}

/////////////////////////////////////////////////////////////////////////////
// The messages

// Whatever comes from the network, it must be possible to do it.

BOOL ShareCheck(CoopAction* pAction)
{
	int		type, id = pAction->id;

	if (pAction->step < 0) return FALSE;
	switch (pAction->kind)
	{
	case SHARE_START:
		type = StartGetType(pAction);
		if (pAction->type < 0 || !IsSent(type)) return FALSE;
		// These only end when they have arrived.
		if ((type == TYPE_BALLE || type == TYPE_BLUP) && pAction->x == pAction->endX && pAction->y == pAction->endY) return FALSE;
		if (pAction->value > MAXADVANCE && !SlimeHas(type)) return FALSE;
		if (pAction->value < 0 || !SlimeIsPacked(StartGetSlime(pAction))) return FALSE;
		if (type != pAction->type && !SlimeHas(type)) return FALSE;
		if (pAction->x < -2 * DIMOBJX || pAction->x >= g_placeDim.x * DIMOBJX || pAction->y < -2 * DIMOBJY || pAction->y >= g_placeDim.y * DIMOBJY) return FALSE;
		if (pAction->endX < -2 * DIMOBJX || pAction->endX >= g_placeDim.x * DIMOBJX || pAction->endY < -2 * DIMOBJY || pAction->endY >= g_placeDim.y * DIMOBJY) return FALSE;
		if (id == 0) return !IsVehicle(type);
		return id >= g_firstId && GetMaker(id) == pAction->player;

	case SHARE_REMOVE:
		return IsLevelId(id) || IsNestId(id) || (id >= g_firstId && GetMaker(id) < MAXCOOP);

	case SHARE_BLOCK:
		if (!BlockIsKnown(pAction->type)) return FALSE;
	case SHARE_SWITCH:
	case SHARE_OPEN:
		return pAction->x >= 0 && pAction->x < g_placeDim.x && pAction->y >= 0 && pAction->y < g_placeDim.y;

	case SHARE_KEY:
		return pAction->value >= 0 && pAction->value < NBKEY && pAction->x > 0 && pAction->x <= MAXMOVEOBJECT;

	case SHARE_SOUND:
		return pAction->value >= 0 && pAction->value <= SOUND_EMOTE && pAction->type >= 0 && pAction->type < MAXSOUND && abs(pAction->x) < 4 * g_placeDim.x * DIMOBJX && abs(pAction->y) < 4 * g_placeDim.y * DIMOBJY;

	case SHARE_WIN:
		return pAction->x >= 0 && pAction->x < g_placeDim.x * DIMOBJX && pAction->y >= 0 && pAction->y < g_placeDim.y * DIMOBJY;

	case SHARE_DOOR:
		if (pAction->value == -1) return TRUE;
	case SHARE_LEAVE:
		if (pAction->x < -30 || pAction->x >= g_placeDim.x * DIMOBJX - 30 || pAction->y < -30 || pAction->y >= g_placeDim.y * DIMOBJY - 30) return FALSE; // see IsWorld
		if (pAction->kind == SHARE_LEAVE && (pAction->player != 0 || id < 0 || id >= MAXCOOP)) return FALSE;
		return pAction->value > 0 && pAction->value <= (CoopIsOwnHub() ? HUBBACK : MAXDOOR);

	case SHARE_GOAL:
	case SHARE_ALLGOAL:
		if (CoopIsBattle() || pAction->x < 0 || pAction->x >= g_placeDim.x * DIMOBJX || pAction->y < 0 || pAction->y >= g_placeDim.y * DIMOBJY) return FALSE;
		if (pAction->kind == SHARE_ALLGOAL) return pAction->player == 0 && id >= 0 && id < MAXCOOP;
		return pAction->value == FALSE || pAction->value == TRUE;

	case SHARE_ALLDOORS:
		return pAction->value == FALSE || pAction->value == TRUE;

	case SHARE_CLOUD:
		return CoopIsBattle() && id >= 0 && id < MAXCOOP;

	case SHARE_DIE:
		return CoopIsBattle() && pAction->value >= 0 && pAction->value < 100;

	case SHARE_SIZE:
		return !CoopIsBattle() && pAction->value >= 0 && pAction->value < NBSIZE;

	case SHARE_BRING:
		if (pAction->endX < 0 || pAction->endX >= g_placeDim.x * DIMOBJX || pAction->endY < 0 || pAction->endY >= g_placeDim.y * DIMOBJY) return FALSE;
		return !CoopIsBattle() && pAction->x >= 0 && pAction->x < g_placeDim.x * DIMOBJX && pAction->y >= 0 && pAction->y < g_placeDim.y * DIMOBJY;

	case SHARE_GIVEN:
		return !CoopIsBattle() && pAction->player == 0 && pAction->value >= 0 && pAction->value < (1 << GIVENOLD) && pAction->x >= 0 && pAction->x < (1 << (GIVENMORE - GIVENOLD)) && pAction->y >= 0 && pAction->y <= (GIVENALL >> GIVENMORE);

	case SHARE_GIFT:
		return !CoopIsBattle() && pAction->player == 0 && CheatIsGift(pAction->value);

	case SHARE_SLIME:
		return SlimeIsPacked(pAction->value);

	case SHARE_TALK:
		if (pAction->x < 0 || pAction->x >= g_placeDim.x * DIMOBJX || pAction->y < 0 || pAction->y >= g_placeDim.y * DIMOBJY) return FALSE;
		return pAction->value >= -1 && pAction->value <= MAXNPCBOX && pAction->type >= 0 && pAction->type % 16 < MAXNPCANSWER && pAction->type / 16 <= MAXNPCANSWER;

	case SHARE_GRAB:
	case SHARE_PLACE:
		return IsLevelId(id) && pAction->x >= ((pAction->kind == SHARE_PLACE) ? -1 : 0) && pAction->x <= (g_placeDim.x - 1) * DIMOBJX && pAction->value > 0 && pAction->value <= 255;

	case SHARE_WAKE:
	case SHARE_GO:
	case SHARE_SLEEP:
		return IsLevelId(id) && pAction->x >= 0 && pAction->x < g_placeDim.x * DIMOBJX && pAction->y >= 0 && pAction->y < g_placeDim.y * DIMOBJY;
	}
	return FALSE;
}

static BOOL IsFollow(int id)
{
	return g_levelType[id] == TYPE_BOMBEFOLLOW1 || g_levelType[id] == TYPE_BOMBEFOLLOW2;
}

// The host decides who has a crate or a homing bomb: the first one whose message arrives.

int ShareAccept(int player, CoopAction* pList, int nb)
{
	CoopAction	answer;
	int			i, j, k, n = 0, id;
	BOOL		bOK;

	for (i = 0; i < nb; i = j)
	{
		j = i + 1;
		id = pList[i].id;
		bOK = (pList[i].kind != SHARE_SLEEP);
		if (pList[i].kind == SHARE_GRAB)
		{
			while (j < nb && pList[j].kind == SHARE_GRAB && pList[j].value == pList[i].value) j++;
			for (k = i; k < j; k++)
			{
				if (g_levelType[pList[k].id] != TYPE_CAISSE) bOK = FALSE;
				if (g_holder[pList[k].id] != -1 && g_holder[pList[k].id] != player) bOK = FALSE;
			}
			for (k = i; k < j; k++)
			{
				id = pList[k].id;
				if (bOK)
				{
					g_holder[id] = player;
					g_holderSerial[id] = pList[k].value;
					g_holderX[id] = pList[k].x;
					continue;
				}
				answer = pList[k];
				answer.kind = SHARE_PLACE;
				answer.x = max(g_truth[id], 0);
				CoopAnswer(player, &answer);
			}
		}
		if (pList[i].kind == SHARE_PLACE)
		{
			bOK = (g_levelType[id] == TYPE_CAISSE && g_holder[id] == player && g_holderSerial[id] == pList[i].value);
			if (bOK)
			{
				if (pList[i].x == -1) pList[i].x = max(g_truth[id], 0);
				g_truth[id] = pList[i].x;
				g_holder[id] = -1;
			}
		}
		if (pList[i].kind == SHARE_WAKE)
		{
			bOK = (IsFollow(id) && (g_holder[id] == -1 || g_holder[id] == player));
			if (bOK) g_holder[id] = player;
		}
		if (pList[i].kind == SHARE_BRING) bOK = (player == 0 || CoopGetOption(COOPOPTION_CHEAT));
		if (pList[i].kind == SHARE_GO) bOK = (IsFollow(id) && g_holder[id] == player);

		for (k = i; k < j && bOK; k++) pList[n++] = pList[k];
	}
	return n;
}

// The others hear from the host who has them. If it is not the one who thought so, he gives them back.

void ShareArrive(const CoopAction* pList, int nb)
{
	int		i, j, id;
	Grab*	pGrab = &g_grab[CoopGetSelf()];

	for (i = 0; i < nb; i++)
	{
		id = pList[i].id;
		if (pList[i].kind == SHARE_GRAB)
		{
			for (j = 0; j < pGrab->nb && g_bShare; j++)
			{
				if (pGrab->id[j] == id) g_bCancel = TRUE;
			}
			g_holder[id] = pList[i].player;
		}
		if (pList[i].kind == SHARE_PLACE)
		{
			g_truth[id] = max(pList[i].x, 0);
			if (pList[i].player != CoopGetSelf() && g_holder[id] == pList[i].player) g_holder[id] = -1;
		}
		if (pList[i].kind == SHARE_WAKE) g_holder[id] = pList[i].player;
		if (pList[i].kind == SHARE_SLEEP) g_holder[id] = -1;
	}
}

// Somebody leaves the game: the host tells where the crates are now that he was pushing, and the bombs that
// have followed him fall asleep.

int ShareLeft(int player, CoopAction* pList, int max)
{
	int		i, offset, nb = 0;

	// The host can be out of the battle himself, but he still knows who has what.
	for (i = 1; i < g_nbLevel && nb < max; i++)
	{
		if (g_holder[i] != player) continue;
		g_holder[i] = -1;
		ZeroMemory(&pList[nb], sizeof(CoopAction));
		pList[nb].player = player;
		pList[nb].step = CoopGetStep();
		pList[nb].id = i;
		pList[nb].kind = SHARE_SLEEP;
		if (g_levelType[i] == TYPE_CAISSE)
		{
			offset = 0;
			CoopGetCrate(player, g_holderSerial[i], &offset, TRUE);
			offset = PlaceOfCrate(g_holderX[i], offset);
			g_truth[i] = (offset < 0) ? 0 : (offset > (g_celX - 1) * DIMOBJX) ? (g_celX - 1) * DIMOBJX : offset;
			pList[nb].kind = SHARE_PLACE;
			pList[nb].x = g_truth[i];
			pList[nb].value = g_holderSerial[i];
		}
		nb++;
	}
	return nb;
}
