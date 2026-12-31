// Share.h
//

#ifndef SHARE_H
#define SHARE_H

#include "coop.h"

// Not in the original: what several players do to the same level (see coop.h).
//
// Every computer plays the whole level. The lifts, the enemies and their shots only depend on the clock of the
// level, which is the same for all: nothing has to be sent about them. Only what a player does is told to
// the others, as actions with the number of the step. They wait until the Blupi of this player has come to this
// step on the screen of the others, so a chest disappears when he touches it.
//
// - Chests, keys, crates, enemies and doors are for all. When they are gone, they are gone for everybody. It
//   doesn't matter if this is told twice, or if two players take the same chest at the same time.
// - Vehicles, shields and the like are not shared: each player has his own ones.
// - A crate belongs to the player who pushes it. He tells how far it is together with his own place, so
//   both move together for the others. If two begin at the same time, the host decides who has it, and
//   where it is in the end (g_truth).
// - A homing bomb belongs to the player who has woken it up, and follows him.
//
// In a battle, all that a player takes is gone for the others, also vehicles and shields. The shots of the
// others are dangerous: the computer of the player who is hit finds out about it.
//
// The number of an object is not its place in m_moveObject, which can be different on each computer.

enum // CoopAction::kind
{
	SHARE_START = 1,	// id, type, x, y, endX, endY, value = stepAdvance (+ SLIMEVALUE * color of its slime): a new object. See StartGetSlime
	SHARE_REMOVE,		// id, type. A nest: value, x, y, endX = what comes out of it (NestSwarm). Up to version 1.5, nobody knows this
	SHARE_BLOCK,		// x, y (cell), type = icon
	SHARE_SWITCH,		// x, y (cell), value = on or off
	SHARE_OPEN,			// x, y (cell): a door
	SHARE_KEY,			// value = color, x = how many: keys from a cheat
	SHARE_SOUND,		// type = sound, x, y, value = SOUND_STOP...
	SHARE_GRAB,			// id, x, value = serial: takes a crate. All that move together come one after the other
	SHARE_PLACE,		// id, x, value = serial: leaves it there. x = -1: where it was before
	SHARE_WAKE,			// id: a homing bomb
	SHARE_GO,			// id, x, y: where it is
	SHARE_SLEEP,		// id: the player has left the game (only from the host)
	SHARE_WIN,			// x, y: he has reached the goal
	SHARE_DOOR,			// value: he is at this door, or -1. x, y: his place
	SHARE_LEAVE,		// value: all go through this door now (only from the host). id, x, y: a player who is there
	SHARE_ALLDOORS,		// value: a cheat opens all doors
	SHARE_CLOUD,		// battle: id: the cloud of this player has hit somebody, and is used up
	SHARE_DIE,			// battle: value = how many lives he still has
	SHARE_SIZE,			// value = SIZE_TINY..., see cheats.h, x: his color changes. Version 1.1 doesn't know this one and the next one
	SHARE_BRING,		// a cheat: all come to him. x, y: his place, endX, endY: the last one where he was safe
	SHARE_GOAL,			// value: he waits at the goal, or not any more. x, y: his place. Version 1.1 doesn't know this one and the next one
	SHARE_ALLGOAL,		// all have reached the goal: the level is won (only from the host). id, x, y: one of them
	SHARE_GIVEN,		// value: the cheats that the host has switched on for everybody, see cheats.h. Version 1.1 doesn't know this one and the next one
	SHARE_GIFT,			// value: a cheat of the host that everybody gets now
	SHARE_SLIME,		// value: the color of the slime that has hit him, or SLIMEOWN + its number in g_slimeOwn. Only in levels with items of custom.h
	SHARE_TALK,			// his conversation with a talking Blupi: value = box + 1, or -1 at its end, 0 = none. type = answer + 16 * (said + 1), x, y: see NpcTold. Version 1.7 doesn't know this one
	SHARE_MAX
};

enum // the value of SHARE_SOUND
{
	SOUND_START,
	SOUND_STOP,
	SOUND_EMOTE			// it starts, but only belongs to an emote
};

// Writes or reads how a level is, for a player who comes in later (CDecor::JoinSave). The same calls do both, so
// what is read always is what was written. All numbers have limits. If one that comes from the network is not in
// them, or if something is missing, nothing of it can be used (IsOK).

class CState
{
public:
	CState(BYTE* pData, int size, BOOL bLoad);

	BOOL	IsLoad();
	BOOL	IsOK();
	void	Fail();
	int		GetSize();							// what was written or read until now
	void	Number(int* pValue, int min, int max);
	void	List(int* pList, int nb, int min, int max);	// short, if many of them are the same one after the other

	template <class T> void Num(T& value, int min, int max)
	{
		int		number = (int)value;

		Number(&number, min, max);
		value = (T)number;
	}

private:
	BYTE*	m_pData;
	int		m_size;
	int		m_pos;
	BOOL	m_bLoad;
	BOOL	m_bOK;
};

extern BOOL	g_bShareMine;	// is it this player who changes the level at the moment?

extern BOOL	ShareIsOn();
extern int	ShareGetId(int rank);				// number of an object of the level, or -1
extern int	ShareGetRank(int id);				// its place in m_moveObject, or -1
extern void	ShareFree(int rank);				// this place of m_moveObject gets a new object
extern void	ShareSwap(int rank1, int rank2);
extern BOOL	ShareIsForeign(int rank);			// has another player made this object?
extern BOOL	ShareIsJustOut(int rank);			// Blupi has got out of one here, and has not gone away since then
extern BOOL	ShareIsEndless(int rank);			// is this a vehicle that stays at its place for the next player?
extern BOOL	ShareIsMine(int rank);				// is what it destroys up to this computer?
extern BOOL	ShareIsFromNest(int rank);			// has it come out of a nest?
extern int	ShareGetColor(int rank);			// the color of this player
extern int	ShareGetSlime(int player);			// the color of the slime that covers him
extern void	ShareForget(int rank);				// this object goes away by itself for all, nobody is told about it
extern BOOL	ShareHit(int rank);					// a shot has hit something: is it one of this player?
extern BOOL	ShareIsGhost(int rank);				// a crate that somebody has moved into Blupi
extern BOOL	ShareWake(int rank);
extern BOOL	ShareIsFollower(int rank);			// does this homing bomb follow this player?
extern void	ShareBlock(int x, int y, int icon);
extern void	ShareSwitch(int x, int y, BOOL bState);
extern void	ShareOpen(int x, int y, int icon);
extern void	ShareSound(int sound, POINT pos);
extern void	ShareStopSound(int sound);
extern void	ShareEmote(int sound, POINT pos);
extern BOOL	ShareIsWatching();					// does this player only look at the one who has reached the goal?
extern int	ShareGetDoor(int door);				// Blupi is at this door: which one does he go through now?
extern int	ShareCountDoor(int* pNb);			// how many wait where this player waits, or 0
extern BOOL	ShareIsGoalForAll();				// do all have to reach the goal?
extern BOOL	ShareIsWaiting();					// does this player wait there for the others?
extern int	ShareCountGoal(int* pNb);			// if he waits: how many have reached it, or 0
extern void	ShareGoalEnter();					// somebody has come into the level: he has to know who has reached the goal
extern BOOL	ShareAcceptDoor(int door);			// host: may the group go through it?
extern void	ShareAllDoors(BOOL bOpen);
extern void	AngelReset();						// deccoop.cpp: another player has died, and his angel flies up
extern void	AngelStart(int player, POINT pos, BOOL bLava);
extern void	AngelStep();
extern void	ShareStopCloud(int player);
extern void	ShareDie(int nbVies);
extern void	ShareSize(int size, BOOL bDisco);
extern void	ShareBring(POINT pos, POINT valid);
extern void	ShareGiven(int given);
extern void	ShareGift(int cheat);
extern BOOL	ShareIsLeaving();					// has somebody reached the goal, or does the group go through a door?
extern void	ShareStay();						// it goes on, because they are not there any more
extern void	ShareEnter(int player, BOOL bBack = FALSE);	// this player comes into the level, or he is back with new lives
extern BYTE	ShareGetCrate(short* pOffset);		// the crates that this player moves

// For the messages (coop.cpp).
extern BOOL	ShareIsMissed(int rank);
extern BOOL	ShareCheck(CoopAction* pAction);
extern int	ShareAccept(int player, CoopAction* pList, int nb);	// host: returns how many are left
extern void	ShareArrive(const CoopAction* pList, int nb);
extern int	ShareLeft(int player, CoopAction* pList, int max);	// host: he leaves the game
extern void	ShareReset(int nbPlace);			// another level comes. nbPlace: see g_nbPlace, it will be the same

#endif
