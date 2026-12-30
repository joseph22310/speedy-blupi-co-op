// Cheats.h
//

#ifndef CHEATS_H
#define CHEATS_H

#include <windows.h>

// Not in the original: more cheats. Those of the original are 0..24, their words are in cheat_code (event.cpp).
//
// - Most of them stay on until the player switches them off, also in the next level, like "megablupi". The free camera
//   ends with the level. They do nothing during a demo.
// - With others, they follow the choice of the host (CoopCanCheat). In a battle, they do nothing.
// - The host can also choose that his cheats, old and new ones, are for all players (CheatIsForAll).
// - Who flies is swimming in the air: m_blupiNage is TRUE, and what is different from the water is asked with
//   CDecor::FlyIsOn. So all the rest of the level knows what to do with him, also on the computers of the others.
// - A tiny or giant Blupi only looks like this. Whatever he touches, he has his usual size. But who stands on his head is
//   where this head can be seen.

enum
{
	CHEAT_FREECAM = 25,		// the player moves the camera, and Blupi stands still
	CHEAT_FLY,				// he flies
	CHEAT_GHOST,			// he flies through everything
	CHEAT_AIRJUMP,			// he can jump again in the air
	CHEAT_MOONJUMP,			// he jumps higher and falls slowly
	CHEAT_LUNGS,			// he always has air under water
	CHEAT_REVIVE,			// the players without lives come back
	CHEAT_BRING,			// the others come to this player
	CHEAT_TINY,
	CHEAT_GIANT,
	CHEAT_COPTER,			// the helicopter doesn't blow up when it touches a ceiling
	CHEAT_FAST,				// he runs twice as fast
	CHEAT_WATER,			// he walks on the water
	CHEAT_STEADY,			// the wind and the conveyor belts don't move him
	CHEAT_DISCO,			// his color changes all the time
	CHEAT_HEADS,			// he can stand on the heads of the others
	NBCHEAT
};

#define NBGIVEN		15							// see table_given in cheats.cpp
#define GIVENALL	((1 << NBGIVEN) - 1)

enum // how large a Blupi is drawn. SHARE_SIZE tells it to the others
{
	SIZE_NORMAL,
	SIZE_TINY,
	SIZE_GIANT,
	NBSIZE
};

extern BOOL		CheatGet(int cheat);			// has the player switched it on?
extern DWORD	g_cheatTime;					// when the last letter of a word was typed, see CEvent::IsCheatKey
extern void		CheatSet(int cheat, BOOL bOn);
extern BOOL		CheatIsOn(int cheat);			// does it do something at the moment?
extern void		CheatsClear();
extern void		CheatsKeep(BOOL bBegin);		// see CEvent::CoopKeepCheats
extern void		CheatsDemo(BOOL bDemo);
extern int		CheatGetSize();
extern BOOL		CheatIsDisco(int player);		// -1: this one
extern int		CheatGetColor(int player);		// the color that he has at the moment then
extern void		CheatsEnter();					// a player has come into the level: he has to know everything
extern BOOL		CheatIsOut();					// is there a player without lives who could come back?
extern BOOL		CheatCanBeForAll();				// is this the host of a game where he can choose it?
extern BOOL		CheatIsForAll();				// has he?
extern BOOL		CheatIsGift(int cheat);			// does everybody get it for himself then?
extern int		CheatGetName(int cheat);		// its text. It can have a %d for the lives

extern BOOL		g_bNoWalls;						// see CDecor::FlyBegin

// As long as there is one of these, the water is like the ground for whoever comes from above: see CDecor::WaterIsFloor.

class WaterFloor
{
public:
	WaterFloor(BOOL bOn, int y);				// y: where the feet of Blupi are
	~WaterFloor();

private:
	int		m_before;
};

// Who stands on the head of a player has this in m_blupiTransport, plus the number of this player. Up to there, it is a lift.

#define HEADFIRST		((g_nbPlace > OLDMOVEOBJECT) ? MAXMOVEOBJECT : OLDMOVEOBJECT)	// the same as in version 1.64, for the recordings

#endif
