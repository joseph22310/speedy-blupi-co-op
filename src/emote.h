// Emote.h
//

#ifndef EMOTE_H
#define EMOTE_H

#include <windows.h>

// Not in the original: in a game with others, Blupi can show how he feels. As long as the key V is down, a
// bubble above him has a picture of each emote. The arrow keys or the mouse wheel choose one, and he does it
// when the key comes up. The next time, it is enough to press V for a moment.
//
// The emotes only have animations and sounds of the game, but not its rules: only the picture of Blupi is
// another one. For everything else, he just stands there, and can be hit like always. As soon as he does
// something, or something happens to him, the emote is over. The levels of the first game have all of them too,
// also those with animations and sounds that only the second game has.

extern void		EmoteReset();						// another level comes
extern void		EmoteClose();						// the keys are for something else now
extern BOOL		EmoteHush(int sound);				// Blupi makes this sound: returns TRUE if it doesn't go with his emote
extern void		EmoteGetSample(BYTE* pEmote, BYTE* pTime);	// for the others
extern BOOL		EmoteCheckSample(int emote, int time);
extern BYTE		EmoteGoOn(int emote, int time, int step);	// the time that comes after this one
extern UINT		EmoteStick(UINT key);				// what the joystick does without the bubble

// For a Blupi who is no player, see npc.h. emote is from 0 on.

extern BOOL		EmoteIsOpen();						// the bubble: the arrow keys are for it
extern int		EmoteGetNb();
extern int		EmoteGetName(int emote);			// a text
extern int		EmoteGetPicture(int emote, int* pChannel);
extern int		EmoteGetSteps(int emote, BOOL* pbEndless);	// how long: without an end, until it begins again
extern int		EmoteGetIcon(int emote, int time, BOOL bLeft, int* pChannel);
extern POINT	EmoteGetShift(int emote, double time);
extern int		EmoteGetCue(int emote, int time);	// this sound begins now, or 0
extern BOOL		EmoteIsLong(int sound);				// it must end with the emote

#endif
