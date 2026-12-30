// Keys.h
//

#ifndef KEYS_H
#define KEYS_H

#include <windows.h>

// Not in the original: the player can choose the keys for the level, and the buttons of the controller (WM_PHASE_KEYS, see
// evkeys.cpp). Everything else still works with the usual keys: a chosen one is turned into them as soon as it arrives, but
// only in a level. The menus and the editor always have the usual keys, and so has a text.

enum
{
	KEYS_LEFT,
	KEYS_RIGHT,
	KEYS_UP,
	KEYS_DOWN,
	KEYS_JUMP,		// the first one that the controller has too: it moves with the stick
	KEYS_FIRE,
	KEYS_CHAT,
	KEYS_EMOTE,
	KEYS_WARP,
	KEYS_IDLE,
	KEYS_PAUSE,		// the last one of the keyboard: the key for the menu is always Esc
	KEYS_MENU,
	KEYS_HIGH,		// the controller has buttons for the three kinds of jumps
	KEYS_SMALL,
	KEYS_MAX
};

#define PADBUTTONS		32

extern int		KeysGet(BOOL bPad, int action);		// the key, or the button (1..PADBUTTONS). 0 -> none
extern int		KeysSet(BOOL bPad, int action, int key);	// returns the action that had it before and has another one now, or -1
extern void		KeysUsual(BOOL bPad);
extern BOOL		KeysIsUsual(BOOL bPad, int action);
extern BOOL		KeysIsAllowed(int key);
extern UINT		KeysGetUsual(int action);
extern BOOL		KeysSpaceIsFire();					// and it isn't there for something else

extern UINT		KeysDown(UINT key, BOOL bRepeat, BOOL bLevel);	// returns the usual key, or 0
extern UINT		KeysUp(UINT key);
extern UINT		KeysReal();							// the one that is really down
extern BOOL		KeysIsMove(UINT key);				// a usual one
extern void		KeysPress(UINT key, BOOL bDown);	// a button of the controller does the same as this usual key

extern void		KeysUsePad(BOOL bPad);				// the player has chosen it as the device
extern BOOL		PadIsDown(DWORD buttons, int action);

extern void		KeysGetName(BOOL bPad, int action, char* pName);
extern BOOL		KeysIsPad();						// he plays with a controller
extern BOOL		KeysGetHint(int action, char* pName);	// for the device of the player. FALSE -> it is the usual key
extern void		KeysFix(char* pText);				// puts the chosen keys into a text (100 characters) that has the usual ones

#endif
