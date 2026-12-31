// Record.h
//

#ifndef RECORD_H
#define RECORD_H

#include <windows.h>
#include "coop.h"

// Not in the original: all games with others are recorded, on the computer of each player, and can be seen again later
// (WM_PHASE_RECORDS, see evrecord.cpp). It isn't a film: like in a demo with several players (see replay.h), there is only
// what each player has done, and the level is played again with it. What is shown is what this player has seen: his own
// Blupi, or the one that he has looked at while he was out or idle.
//
// A game is one file (data\records), from its first level until the players are back in the lobby. Each level is packed
// for itself and written when it is over, so if the program stops there, only this level is missing. No address and no
// code is in it.
//
// - RecordHead: what the list shows. It is written again after each level
// - for each level: RecordPart, then what is packed
//
// coop.cpp tells everything here (RecordBegin...). The others are always a moment late when they arrive here. So all of it
// waits for a while, until it can be packed in the right order.
//
// The games of one player are here as well, but what is packed is something else: see solo.h. Such a game lasts from the save
// that he has chosen until he comes back to the list of the saves.
//
// The statistics are counted here too, for each game and for all together (data\stats.def). They also count when the
// player doesn't want any recordings, and stay when he deletes them.

enum // what is counted, for this player if it doesn't say something else
{
	STAT_TIME,			// steps
	STAT_GAMES,
	STAT_LEVELS,		// without the areas with the doors
	STAT_LEVELSWON,
	STAT_BATTLES,
	STAT_BATTLESWON,
	STAT_CHESTS,
	STAT_CHESTSALL,		// of all players together, also what was already taken when he has come
	STAT_CHESTSTOTAL,	// how many were in these levels
	STAT_KEYS,
	STAT_LIVES,			// that he has found
	STAT_WAY,			// how far he has gone, in pixels
	STAT_VEHICLES,
	STAT_SHOTS,
	STAT_BOMBS,			// dynamite and personal bombs
	STAT_EMOTES,
	STAT_CHATS,
	STAT_REVIVED,		// others that he has brought back
	STAT_DIED,			// all together, and then what it was
	STAT_DIEDBOMB,
	STAT_DIEDLAVA,
	STAT_DIEDWATER,
	STAT_DIEDSLIME,
	STAT_DIEDSAW,
	STAT_DIEDELECTRO,
	STAT_DIEDFAN,
	STAT_DIEDFALL,
	STAT_DIEDBULLDOZER,
	STAT_DIEDFISH,
	STAT_DIEDBIRD,
	STAT_DIEDCREATURE,
	STAT_DIEDSHOT,		// of an enemy or of another player
	STAT_MAX			// their texts are TX_STAT + this number
};

#define NBSTATFILE		64		// place for more of them in a file
#define RECORDLEAD		4		// steps: a place is given to the level so much earlier. With x3, there only is one for every third step

enum { RECORD_COOP, RECORD_BATTLE, RECORD_SOLO };	// with others, a battle, or one player

#pragma pack(push, 1)

typedef struct
{
	DWORD		magic;
	WORD		version;
	WORD		sizeHead;
	int			size;			// how much of the file can be used
	WORD		year, month, day, hour, minute;
	BYTE		kind;			// RECORD_COOP...
	BYTE		game;
	BYTE		self;			// the number of this player
	BYTE		bPresent[MAXCOOP];
	BYTE		look[MAXCOOP];	// see CoopGetLook
	char		name[MAXCOOP][COOP_NAME + 1];
	short		mission;		// the last level. An area only if there was nothing else
	short		nbLevel;		// how many are in it, also the areas
	short		nbReal;			// without them
	char		title[40];		// of the last level, or empty
	int			steps;			// of all levels together
	int			stat[NBSTATFILE];
}
RecordHead;

typedef struct
{
	DWORD		magic;
	int			size;			// what is packed comes behind it
	int			first;			// the step when it begins: 0 if the player was there from the beginning
	int			last;
	BYTE		game;
	BYTE		kind;
	short		mission;
	char		title[40];
}
RecordPart;

#pragma pack(pop)

// While a game runs.

extern BOOL		RecordIsOn();			// does the player want it?
extern void		RecordBegin(const BYTE* pLevel, int size, BOOL bBattle, int game, int mission, BOOL bArea, int step, int self);	// a level begins for him
extern void		RecordPlayer(int player, const char* pName, int look);
extern void		RecordMessage(const void* pData, int size, int step);	// what the host tells all
extern void		RecordSample(int player, const CoopSample* pSample);
extern void		RecordView(int player, BOOL bBegin = FALSE);	// this one is in the middle of the picture. -1: nobody
extern void		RecordStep(int step);		// so many steps are over
extern void		RecordEnd();				// the level is over for him
extern void		RecordClose();				// and the game
extern BOOL		RecordBeginSolo(int game, int mission, BOOL bArea, const char* pTitle, const char* pName, int look);	// TRUE: it is recorded
extern BOOL		RecordStepSolo();		// one more step. FALSE: it isn't recorded any more
extern void		RecordCloseSolo();
extern void		RecordCount(int stat, int nb = 1);
extern void		RecordChests(int nb, int total);
extern void		RecordDied(int stat);		// what it was. It counts when he has lost the life
extern void		RecordLost();

// The list of the files, and the one that is open.

extern int		RecordFind();				// how many there are
extern const RecordHead*	RecordGetHead(int index);	// the newest is the first one. NULL: it is of another version
extern int		RecordGetSize(int index);	// of the file
extern double	RecordGetAllSize();
extern BOOL		RecordDelete(int index);	// into the recycle bin
extern BOOL		RecordOpen(int index);
extern void		RecordShut();
extern BOOL		RecordIsOpen();
extern const RecordHead*	RecordGetOpen();
extern int		RecordGetNbPart();
extern const RecordPart*	RecordGetPart(int part);
extern BOOL		RecordLoad(int part);		// for ReplayGet
extern BYTE*	RecordGetLevel(int part, int* pSize, BOOL* pbMayKeep);	// the file of the level, or NULL. Free it. See CoopMayKeep

extern const int*	RecordGetStats();		// of all games together

extern BOOL		RecIsShown();				// evrecord.cpp: is one of them shown now?
extern BOOL		RecIsSolo();				// and is it one of these?
extern int		RecGetLook();				// the color of this player then

// A video of it, see evvideo.cpp. All levels of the recording are one line, with 20 steps for a second.

extern int		RecGetBegin(int part);		// where this level begins. The number of levels: where the last one ends
extern int		RecGetPartAt(int step);
extern int		RecGetNow();
extern BOOL		RecIsEnd();
extern BOOL		RecIsStopped();
extern void		RecHold(BOOL bStop);		// it stands still, or it goes on with its usual speed
extern void		RecForget();				// the next RecSeek begins the level again, with its music
extern int		RecGetChoice();				// whom the player wants to follow, or -1
extern void		GetLevelText(int mission, int kind, const char* pTitle, char* pText);
extern BOOL		VideoHidesNames();			// neither the names of the players nor what they say are drawn

#define VIDEOROWY		94			// the table in event.cpp has the same places
#define VIDEODOY		339
#define VIDEOFOLDERX	474

#endif
