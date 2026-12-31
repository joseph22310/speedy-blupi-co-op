// settings.h
//
#ifndef SETTINGS_H
#define SETTINGS_H

// Not in the original: the choices of the settings screens. They are kept in data\settings.def as
// soon as they are changed, and are the same for all players.

#define OWNBATTLE	10000000	// for SET_BATTLE: + OWNSAVE * the number of the save + the number of the level
#define OWNSAVE		100000		// (up to version 1.41: 1000 + 100 * ..., and up to 1.64: 100000 + 1000 * ...)

enum
{
	SET_ZOOM,
	SET_ORIGINALVIEW,
	SET_FIXEDRATIO,
	SET_INTEGERSCALE,
	SET_FULLSCREEN,
	SET_SOUND,			// volume (0..20)
	SET_MUSIC,
	SET_COLORBACK,		// 1 -> 16 bits, 0 -> 8 bits
	SET_COLORDECOR,
	SET_INPUT,			// 0 -> keyboard, otherwise the number of the joystick in Windows + 1
	SET_LOOK,			// 1 -> menus of the first game, 2 -> of the second one
	SET_BLUPICOLOR,		// of a single player (0..MAXCOLOR - 1)
	SET_FRAMERATE,		// pictures per second in a level, 0 -> like the screen
	SET_COOPWARP,		// 1 -> a game for several players has a key to go to the others
	SET_COOPCHEAT,		// 1 -> everybody can cheat in it, and not only the host
	SET_COOPCOLOR,		// the color of the player in it (0..MAXCOLOR - 1)
	SET_COOPDOORS,		// how many players a door needs in it (1..MAXCOOP, MAXCOOP = all)
	SET_COOPLIVES,		// how many lives each player has in it, 0 -> they are not counted
	SET_COOPNET,		// is the port of the router opened for the others?
	SET_HOSTPORT,		// the UDP port of the games that the player makes, see NetGetPort
	SET_BATTLE,			// the last battle that he has chosen (1..NBBATTLE, in the first game 101.., one of his own: OWNBATTLE)
	SET_COOPCOPY,		// 0 -> no copy of the save of the host, see evcopy.cpp
	SET_LASTSAVE,		// the save (1..MAXGAMER) that the player has used last: his next game with others begins with it
	SET_COOPLEVEL,		// the level in the lobby: 1000 + its number for the first game
	SET_COOPGOAL,		// 1 -> in it, a level only ends when all players are at the goal
	SET_COOPCHEATALL,	// 1 -> in it, the cheats of the host are for all players
	SET_HOSTBATTLE,		// 1 -> the last game with others that the player has made was a battle
	SET_RECORD,			// 0 -> the games are not recorded, see record.h
	SET_COOPKEEP,		// 0 -> the others can't keep the levels that he has made and plays with them, see CoopMayKeep
	SET_RACE,			// 1 -> the best run of a level goes along, see ghost.h
	SET_BUILDFREE,		// how the editor places items, see buildfree.cpp
	SET_BUILDGRID,
	SET_BUILDSTACK,
	SET_BUILDLOCK,		// a click on an item keeps its look, see BuildIsLock
	SET_BUILDCORNER,	// what else the editor shows, see buildview.h
	SET_BUILDSTATUS,
	SET_BUILDTRACE,
	SET_PENCILCOLOR,	// the color pencil of the editor, see buildpencil.cpp
	SET_PENCILALL,
	SET_PENCILRANGE,
	SET_BUILDZOOM,		// SET_ZOOM is for playing, and this one for the editor. One less for those below 0, see SetZoom
	SET_BUILDSPEED,		// how fast its view moves, see BuildGetSpeed
	SET_TOURSEEN,		// 1 -> the tutorial of the editor has already been shown, see buildtour.cpp
	SET_BUILDAI,		// 1 -> an AI app may build in the editor. Only the player writes it into the file, see aihelp.h
	SET_VIDEOSIZE,		// how the last video was made, see evvideo.cpp
	SET_VIDEORATE,
	SET_VIDEOQUALITY,
	SET_VIDEOZOOM,
	SET_VIDEONAMES,
	SET_VIDEOSOUND,
	SET_VIDEOCARD,		// 0 -> the graphics card doesn't make them. Only the player writes it into the file
	SET_HOSTID,			// for the others who have copies of his hubs, see hubcopy.cpp. Nobody else has this number
	SET_KEY,			// the first of the keys that he has chosen: 11 of the keyboard, and then 10 of the controller, see keys.h
	SET_PAD = SET_KEY + 11,
	SET_PADLAST = SET_PAD + 9,
	SET_MAX
};

#define NOSETTING		(-1)	// never changed by the player

extern void		ReadSettings();
extern int		GetSetting(int setting);
extern int		GetBattle();
extern void	SetSetting(int setting, int value);
extern void	RefreshSettings(int first, int last);
extern void	SettingsLend(BOOL bLend);			// the tutorial of the editor has other ones for a while

#endif
