// Ghost.h
//

#ifndef GHOST_H
#define GHOST_H

#include <windows.h>

class CPixmap;

// Not in the original: the best run of each level for one player, and a race against it.
//
// The time of a run is counted in steps, from the beginning of the level until it is won. So a pause is not in it, and a
// faster game makes no difference. The best run of each level is always kept (data\best), with the place of Blupi at the end
// of each step. It doesn't count with a cheat, or when the level goes on from a saved game.
//
// If the player wants it (SET_RACE), this run goes along with him: a Blupi that one can look through, and the two times at
// the top. The level itself doesn't know anything about it.

#pragma pack(push, 1)

typedef struct				// the beginning of such a file
{
	DWORD	magic;
	WORD	version;
	WORD	sizeHead;
	int		size;			// what is packed comes behind it
	DWORD	sum;			// of what is packed
	DWORD	level;			// of the level: if somebody has changed it, this isn't its time any more
	int		steps;
	int		nb;				// how many places there are: one for the beginning, and one after each step
	BYTE	game;
	BYTE	look;
	short	mission;		// one of the player's own: COOP_CUSTOM + its number
	WORD	year, month, day;
	char	name[40];		// of the save
	char	title[40];		// of the level, or empty
}
GhostHead;

#pragma pack(pop)

#define RACEMENUX		300		// the switch in the pause menu
#define RACEMENUY		252

// While a level runs.

extern void		GhostStep();					// it has made a part of a step
extern void		GhostLeave(BOOL bWon);			// it is over
extern void		GhostCheat();					// this run doesn't count
extern BOOL		RaceIsOn();
extern int		RaceGetBest();					// steps, or 0: for the level that is running
extern void		RaceDraw(CPixmap* pPixmap);		// the times, and how the last level was
extern BOOL		RaceGetResult(char* pText);		// how it was
extern void		RaceGetTime(int steps, char* pText, BOOL bShort = FALSE);

// The list of all of them, in the order of the levels.

extern int		BestFind();						// how many there are
extern const GhostHead*	BestGet(int index);

#endif
