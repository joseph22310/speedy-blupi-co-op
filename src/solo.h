// Solo.h
//

#ifndef SOLO_H
#define SOLO_H

#include <windows.h>

// Not in the original: the games of one player are recorded too (see record.h).
//
// With others, a recording has the places of all players. For one player there is a shorter way that is exact: a level
// always goes the same way if it begins in the same state, the same keys are pressed at the same moments, its steps
// are divided in the same way (see step.h), and Chance gives the same numbers. So this is what is recorded:
//
// - at the beginning, the state of the whole level (CDecor::StateList). It doesn't matter how the player has come there:
//   from a door, from a saved game or from the editor. No file is needed to show it
// - each part of a step, and the keys when they change
// - what the pictures do to the level, see CDecor::PictureEnd
// - the state again if something else has changed it: a cheat, for example. Everything is compared before each part, so
//   nothing has to be told here
// - the state again every SOLOCHECK steps. If a later version of the program has other rules, what is shown can go
//   another way than it did, but not for long
//
// Only what is different from the last state is packed.

#define SOLOCHECK		600

#define PARTUNIT		250			// the pictures begin at such moments, see NextPicture: 0.25 ms. Any other one is possible too

// Gives everything that belongs to the state of a level, always in the same order. What is new comes behind the rest.
// row: so many bytes further there usually is something similar. bCell: these are blocks.

typedef void (*StateMove)(void* pData, int size, int row, BOOL bCell);

extern void			PictureState(StateMove move);	// what is not in CDecor
extern void			BlupiState(StateMove move);
extern void			LiftState(StateMove move);
extern void			CheatState(StateMove move);
extern void			CheatStateMore(StateMove move);
extern void			WatchState(StateMove move);

// While a level runs.

extern void			SoloNew(int gamer, const char* pName, BOOL bSaved);	// a level begins, or it goes on from a saved game. pName: of the save
extern void			SoloLeave(BOOL bGame);			// it is over. bGame: the whole game
extern void			SoloBefore();					// this part of a step begins (g_stepFrom...)
extern void			SoloAfter();
extern BOOL			SoloPicture(BOOL bNext);		// before PictureNext or PictureEnd does something. TRUE: afterwards, SoloPictureDone
extern void			SoloPictureDone();
extern BOOL			SoloIsRecording();

// The level that is shown.

extern BOOL			SoloOpen(BYTE* pData, int size, int last);	// pData (malloc) belongs to it then
extern void			SoloShut();
extern BYTE*		SoloReadLevel(const BYTE* pData, int size, int* pSize);	// the file of the level, if it is one of the player's own. Free it
extern BOOL			SoloIsOpen();
extern int			SoloGetStep();
extern void			SoloSpeed(int speed, BOOL bStop);	// speed: like g_levelSpeed
extern int			SoloGetSpeed();
extern BOOL			SoloIsStopped();
extern int			SoloGetKeys(int to);			// those of the last step, at this moment of it

#endif
