// Watch.h
//

#ifndef WATCH_H
#define WATCH_H

#include <windows.h>

// Not in the original: how many lives each player has in the levels for one player that they play together, and what
// he can do when he has none left. The host chooses the number in the lobby (CoopSetLives). Unlike in a game for one
// player, the life that Blupi has at the moment is one of them: with 1, the first accident is the last one.
//
// Who has no life left, or has lost a battle, stays in the level and looks at the others (CoopIsWatching). WatchStep
// takes the place of BlupiStep, and WatchMove moves the camera: it follows one of them, or goes where the player wants.

extern BOOL		LivesAreCounted();		// in this level, for all players
extern void		LivesReset();			// a game with others begins
extern int		LivesBegin();			// a level begins: how many this player has
extern void		LivesKeep(int nb);		// how many he has now
extern int		LivesGetTop();			// where the place begins that shows them, on the original screen

extern void		WatchReset();			// a level begins
extern void		WatchPlayer(int player);	// all must look at this one now
extern POINT	WatchGetPlace();		// where Blupi would be to see the same

#endif
