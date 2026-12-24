// game.h
//
#ifndef GAME_H
#define GAME_H

#include <windows.h>

// Not in the original: both games in one. The files of the first game (Speedy Blupi) are in a
// folder of their own, because most of the levels have the same numbers in both games: game1\data,
// game1\image08 and game1\image16 are copies of the folders of its CD. Without them, there is only
// the second game.

#define GAME_FIRST		1
#define GAME_SECOND		2

// The backgrounds of the first game come after those of the second one. The levels with one of them
// also have the lava, the signs of the worlds and the shields of the first game.

#define REGION_FIRST	32
#define NBREGION_FIRST	24

// Numbers of the first demos and of their levels.

#define DEMO_FIRST		200
#define DEMO_SECOND		300

// Beginning of the name of a picture of the first game, for CPixmap::BackgroundCache.

#define PICTURE_FIRST	"game1\\"

// The lava of the first game, for a level with any background. This is the number of a cell; it is
// one of the pictures of the usual lava, and no level of the games has it. ICON_LAVAFIRST is the
// first of the five pictures that show it, after the last one of CHOBJECT.

#define CEL_LAVAFIRST	69
#define ICON_LAVAFIRST	441

extern BOOL		HasFirstGame();
extern int		GetGame();
extern void		SetGame(int game);
extern void		SetDemoGame(int game);
extern int		GetLastWorld();
extern int		GetLook();
extern void		SetLook(int game);
extern BOOL		IsFile(const char* pFilename);
extern int		GetWorldGame(int world);
extern void		GetWorldPath(char* pFilename, int world);
extern void		GetWorldCopyPath(char* pFilename, int world);
extern void		GetProgressPath(char* pFilename, int gamer);

#endif
