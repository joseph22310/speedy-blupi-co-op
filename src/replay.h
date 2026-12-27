// Replay.h
//

#ifndef REPLAY_H
#define REPLAY_H

#include <windows.h>
#include "coop.h"

// Not in the original: the demos of the title screen show several players in the levels of the original demos.
//
// Such a demo is a game with others that was recorded: all that the host has sent to a player who only looks at them
// (see coop.h), with the step of the level when it was sent. When it is shown, this computer is a player like that. He
// is number MAXCOOP, so there is place for all the 8 others. No network is used: CoopUpdate gets the messages from
// here, and the clock of the host is that of the level (CoopReplay).
//
// The recordings are resources of the program. They only have what the players do, and not the level: it is read
// from the files of the game. If it isn't the one of the recording, the demo of the original is shown instead.
//
// They are packed, because each Blupi has a place for each step. Every bit has a chance that is learned from those before
// it, with a range coder: usually, a Blupi goes on like before, and then nearly nothing is needed for him.

//
// The games of the player are recorded in the same way (see record.h). Each level of such a recording is packed for itself,
// together with its beginning. The messages are already at the step where they have to be given to the level.

#define REPLAYLEAD		2		// steps: so much earlier, a message is given to the level
#define REPLAY_VIEW		200		// a message that is only in a recording: BYTE type, player. The camera goes to him
#define REPLAY_MISSION	1		// ReplayGetMission for a recording of the player

extern BOOL			ReplayOpen(int mission);	// FALSE: there is no recording for this level
extern void			ReplayClose();
extern BOOL			ReplayIsOn();
extern int			ReplayGetMission();
extern const BYTE*	ReplayGetLevel(int* pSize);	// the file of the level
extern BOOL			ReplayGet(int step, BYTE* pData, int* pSize, BOOL* pbSure);	// the next message for this step
extern BOOL			ReplayIsOver(int step);

extern BOOL			ReplayOpenLevel(BYTE* pData, int size, int last);	// pData (malloc) belongs to it then. last: its last step
extern BOOL			ReplayIsRecord();		// is it a recording of the player?
extern void			ReplayRewind();			// it can be played again from the beginning

// To pack a level: first PackBegin, then the level, and for each step (they only go up) what belongs to it.
extern BOOL			PackBegin();
extern void			PackLevel(const BYTE* pLevel, int size);
extern void			PackStep(int step);
extern void			PackMessage(const void* pData, int size);
extern void			PackPlaces(int nb, const BYTE* pPlayer, const CoopSample* pSample);
extern BYTE*		PackEnd(int* pSize);	// free it. NULL: there was not enough memory

// The levels of one player have something else in them, see solo.h: between PackBegin and PackEnd, only these.
extern void			PackByte(int context, BYTE byte);
extern void			PackBlock(const BYTE* pLevel, int size);	// the file of a level
extern BYTE*		UnpackBlock(int size);	// free it. NULL: it is damaged
extern BOOL			UnpackOpen(const BYTE* pData, int size);
extern BYTE			UnpackByte(int context);
extern BOOL			UnpackIsOver();			// nothing comes any more
extern void			UnpackShut();

extern DWORD		ReplaySum(const BYTE* pData, int size);

#endif
