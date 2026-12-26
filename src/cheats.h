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
// - Who flies is swimming in the air: m_blupiNage is TRUE, and what is different from the water is asked with
//   CDecor::FlyIsOn. So all the rest of the level knows what to do with him, also on the computers of the others.
// - A tiny or giant Blupi only looks like this. Whatever he touches, he has his usual size.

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
	NBCHEAT
};

enum // how large a Blupi is drawn. SHARE_SIZE tells it to the others
{
	SIZE_NORMAL,
	SIZE_TINY,
	SIZE_GIANT,
	NBSIZE
};

extern BOOL		CheatGet(int cheat);			// has the player switched it on?
extern void		CheatSet(int cheat, BOOL bOn);
extern BOOL		CheatIsOn(int cheat);			// does it do something at the moment?
extern void		CheatsClear();
extern void		CheatsKeep(BOOL bBegin);		// see CEvent::CoopKeepCheats
extern void		CheatsDemo(BOOL bDemo);
extern int		CheatGetSize();
extern void		CheatsEnter();					// a player has come into the level: he has to know everything
extern BOOL		CheatIsOut();					// is there a player without lives who could come back?

extern BOOL		g_bNoWalls;						// see CDecor::FlyBegin

#endif
