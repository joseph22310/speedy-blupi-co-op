// game.cpp
//

#include <windows.h>
#include <stdio.h>
#include "coop.h"
#include "game.h"
#include "settings.h"

static int	g_game = GAME_SECOND;	// the game that is played
static int	g_gameDemo = GAME_SECOND;	// the game of the demo


BOOL IsFile(const char* pFilename)
{
	DWORD	attributes = GetFileAttributes(pFilename);

	return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

BOOL HasFirstGame()
{
	static int	has = -1;

	if ( has == -1 )
	{
		has = IsFile("game1\\data\\world001.blp") && IsFile("game1\\image08\\object.blp");
	}
	return has;
}

int GetGame()
{
	return g_game;
}

void SetGame(int game)
{
	g_game = (game == GAME_FIRST && HasFirstGame()) ? GAME_FIRST : GAME_SECOND;
}

// The menus can look like those of either game, whichever is played.

int GetLook()
{
	return (GetSetting(SET_LOOK) == GAME_FIRST && HasFirstGame()) ? GAME_FIRST : GAME_SECOND;
}

void SetLook(int game)
{
	SetSetting(SET_LOOK, game);
}

// The level behind the last door of the game.

int GetLastWorld()
{
	return (g_game == GAME_FIRST) ? 99 : 199;
}

// While a demo is played, its levels are those of this game.

void SetDemoGame(int game)
{
	g_gameDemo = game;
}

// Both games have levels for several players: in a battle, those of the first game are 201..210 here, like
// in the second game. Those of the demos of the first game have the same numbers.

static BOOL IsFirstBattle(int world)
{
	return g_game == GAME_FIRST && CoopIsBattle() && world > COOP_BATTLE && world <= COOP_BATTLE+NBBATTLE_FIRST;
}

int GetWorldGame(int world)
{
	if ( g_gameDemo == GAME_FIRST && world >= DEMO_FIRST )  return GAME_FIRST;
	if ( IsFirstBattle(world) )  return GAME_FIRST;
	return (g_game == GAME_FIRST && world <= 99) ? GAME_FIRST : GAME_SECOND;
}

// A level as it comes with the game.

void GetWorldPath(char* pFilename, int world)
{
	const char*	pFormat = (GetWorldGame(world) == GAME_FIRST) ? "game1\\data\\world%.3d.blp" : "data\\world%.3d.blp";

	if ( IsFirstBattle(world) )  world += 100-COOP_BATTLE; // the files are world101..110
	sprintf(pFilename, pFormat, world);
}

// The same level when it has been changed with the editor. The original writes over the level of the
// game; here, it is there again as soon as the changed one is deleted.

void GetWorldCopyPath(char* pFilename, int world)
{
	sprintf(pFilename, "data\\world%.3d-%d.blp", world, GetWorldGame(world));
}

// The progress of a player in the first game. That of the second one is where it has always been.

void GetProgressPath(char* pFilename, int gamer)
{
	sprintf(pFilename, "data\\info%.3d-1.blp", gamer);
}
