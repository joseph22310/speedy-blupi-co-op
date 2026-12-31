// CoopSave.h
//

#ifndef COOPSAVE_H
#define COOPSAVE_H

#include <windows.h>

// Not in the original: the host of a co-op game saves a level in the middle, and goes on with it later. The file has what
// somebody gets who comes in while a level is running (CDecor::JoinState), and also the Blupi of the host with everything that
// he has. When the host opens it, the level goes on at once for him, and all others come in as if they came later. So this also
// works with others than before, and with older versions.
//
// The files belong to the save of the player, like those of a single player (CDecor::CurrentWrite): data\s001-101.blp and so on.

#define COOPSAVE_FIRST	101			// the number in the name of the first file

typedef struct
{
	DWORD	magic;
	int		version;
	int		game, mission;			// see coop.h
	BOOL	bHub;					// after this level they go back to the area
	BOOL	bOriginal;
	BOOL	bAllDoors;
	int		step;
	int		nbTresor, totalTresor;
	int		nbPlayer;
	int		date[5];				// year, month, day, hour, minute
	POINT	pos;					// where the host is
	BOOL	bBlupi;					// his Blupi is in it. Not if he was dying, idle or only looking at the others
	int		nbVies;
	int		level;					// bytes: the level as it is in a file, see LevelPack
	int		now;					// the same as it is now, for the small picture
	int		state;					// see CDecor::JoinSave
	int		unit;					// numbers of 4 bytes: see CDecor::StateList. They are the last part
	int		reserve[8];				// [0]: HUBKEEP if a hub of the host is played. Then so many numbers (short) are at the end of the file: HubGameWrite
}
CoopSaveHead;

extern void					CoopSaveAsk(int gamer, int rank);	// host: at the end of the next step
extern BOOL					CoopSaveIsWaiting();
extern void					CoopSaveForget();
extern BOOL					CoopSaveIsThere(int gamer);			// is there any?
extern BOOL					CoopSaveGetText(int gamer, int rank, char* pText);	// two lines. FALSE: there is no file
extern const CoopSaveHead*	CoopSaveOpen(int gamer, int rank);	// it stays in the memory until CoopSaveClose, or NULL
extern const CoopSaveHead*	CoopSaveGet();						// the one that is open, or NULL
extern BYTE*				CoopSaveGetLevel(BOOL bNow, int* pSize);	// of the one that is open. Free it
extern const BYTE*			CoopSaveGetState();
extern const short*			CoopSaveGetHub();					// NULL: it isn't one of his hubs
extern void					CoopSaveClose();

#endif
