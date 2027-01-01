// Custom.h
//

#ifndef CUSTOM_H
#define CUSTOM_H

#include <windows.h>
#include "def.h"

class CSurface;

// Not in the original: items that neither of the two games has. They are only for own levels, and have a menu of their
// own in the editor. No file has their pictures: they are made from those of the game when it starts (custom.cpp).
//
// Some are blocks. Their icons come after those of the game, up to MAXQUART (see decor.h). The others are objects, with
// the types from TYPE_CUSTOM on (see def.h). What a player can choose for one of them (seconds, a color, a text) is kept
// in timeStopEnd or in the other numbers that each object has. So everything that knows how to copy, send, save, or undo
// an object does it with these too.

#define NBCUSTOMCOLOR	4		// red, green, blue, yellow: for teleporters and team doors
#define NBWATER			4		// the kinds of water, see WATER_HALF...
#define NBSLIME			8		// the colors of the slime. 0 is the usual one
#define NBKEYUSUAL		3		// red, green, blue
#define NBKEYMORE		3		// purple, pink, white: only in own levels
#define NBKEY			(NBKEYUSUAL + NBKEYMORE)
#define NBICE			4

// The blocks. The numbers from 441 to 447 are not used: see ICON_LAVAFIRST.

#define ICON_CUSTOM		448
#define ICON_WATER		448		// two for each color: below the surface (like 91), and the surface (like 92)
#define ICON_ENTER		456		// a teleporter that only goes to the exit with the same color
#define ICON_EXIT		460
#define ICON_TEAMDOOR	464
#define ICON_TEAMSWITCH	468
#define ICON_ICE		544		// 3 blocks and a thin one: Blupi slides on it
#define ICON_ONEWAY		548		// doors that only let him through to the right, to the left, up, down (see ONEWAY_RIGHT...)
#define ICON_KEYDOOR	552		// the doors for the keys TYPE_CLE4...
#define ICON_FIELD		580		// an electric field, see electric.h
#define ICON_FIELDOFF	581
#define ICON_GRAVITY	582		// see gravity.h: its field goes up
#define ICON_GRAVITYMORE	583	// those to the right, to the left, down
#define NBGRAVITYMORE	3
#define ICON_SPRINGDOWN	586		// a spring below a ceiling, see CDecor::SpringThrows
#define ICON_SPRINGSIDE	587		// at a wall: it throws to the right, to the left
#define ICON_LIGHTNINGMORE	589	// to the right, to the left, up: for each one the machine and its lightning, see lightning.h
#define ICON_BLOCKEND	595		// after the last block, like MAXQUART. Those from 555 to 579 are only pictures

// These are only pictures.

#define ICON_WATERMOVE	472		// for each color: 3 more pictures below the surface, and 3 of the surface
#define ICON_WALLBOMB	496		// 9 at a wall on the left, and 9 at one on the right
#define ICON_TEAMHELD	514		// a team switch where somebody stands
#define ICON_TIMED		518		// a timed switch: on and off
#define ICON_HEAVY		520		// the crate for two players
#define ICON_NESTBIRD	521
#define ICON_NESTWASP	522
#define ICON_SIGN		523
#define ICON_AIR		524
#define ICON_SAWMOVE	525		// 6
#define ICON_SAWSTILL	531		// no picture: a moving saw that a switch has stopped
#define ICON_ONEWAYOPEN	555		// somebody is in it
#define ICON_KEYMORE	559		// the keys TYPE_CLE4...: 7 pictures for each one
#define ICON_BOMBMORE	623		// slime bombs and electric bombs: for each place 9 pictures, like the usual ones
#define NBBOMBPLACE		5			// on the ground, below a ceiling, on a way, at a wall on the left, on the right
#define ICON_FISHBITE	713		// the fish with the red eyes: like the usual ones from FISHFIRST on
#define FISHFIRST		78
#define NBFISH			11
#define ICON_SUBMARINE	724		// see submarine.h
#define ICON_FISHEYE	746		// only the eyes of the fish: see CDecor::FishDrawEyes
#define ICON_GRAVITYMOVE	757	// 3 more pictures of the machine
#define ICON_GRAVITYARROW	760	// what goes up in its field
#define ICON_FIELDFLASH	761		// for each half of a cell (up, down, left, right) 8 pictures: 4 go on, 4 end there
#define ICON_FIELDRAIL	793		// at each side: off and on
#define ICON_GRAVITYTURN	801	// 3 more pictures for each one of ICON_GRAVITYMORE
#define ICON_GRAVITYPOINT	810	// and its arrow
#define ICON_SPRINGMOVE	813		// for each of the three springs 2 more: it is a bit shorter
#define ICON_LIGHTNINGSIDE	819	// 4 pictures, like those from 305 on
#define ICON_CANNON		823		// see cannon.h
#define NBCANNON		24			// directions
#define ICON_CANNONAIM	847		// the same, for one that aims at Blupi
#define ICON_CUSTOMEND	871

// How Blupi slides on ice, or after a spring at a wall has thrown him: see CDecor::IceGetWay.

#define ICEONE			16		// CDecor::m_iceSpeed counts in these parts of a pixel, for a step
#define ICETHROWN		2		// CDecor::m_iceAir: by a spring. TRUE: he takes the speed of the ice with him

// Where he touches a spring, see CDecor::SpringIsAt.

#define SPRING_UNDER	0
#define SPRING_ABOVE	1
#define SPRING_LEFT		2
#define SPRING_RIGHT	3

enum // the kinds of water: how long the air of Blupi lasts in it
{
	WATER_HALF,
	WATER_QUARTER,
	WATER_DOUBLE,
	WATER_AIR		// he can breathe
};

enum // ICON_ONEWAY
{
	ONEWAY_RIGHT,
	ONEWAY_LEFT,
	ONEWAY_UP,
	ONEWAY_DOWN,
	NBONEWAY
};

// The shield of the first game next to that of the second one. It is a usual TYPE_SHIELD, with the same rules, that only looks
// like in the first game, and so does the light around Blupi who has it. It is known by its pictures: these numbers come after
// all others of CHELEMENT. In a level with a background of the first game, both look the same.

#define ICON_SHIELDFIRST	289		// 8, like the usual ones from 144 on
#define ICON_SHIELDFIRSTEND	297
#define SHIELD_FIRST		2		// CDecor::m_blupiShield, TRUE: the usual one
#define ITEM_SHIELDFIRST	9		// for CDecor::PlaceDecor7

// The menu of the editor, in this order.

typedef enum
{
	CUSTOM_WATER = 0,					// four of them
	CUSTOM_AIR = CUSTOM_WATER+NBWATER,
	CUSTOM_WALLBOMB,
	CUSTOM_SAW,
	CUSTOM_NESTBIRD,
	CUSTOM_NESTWASP,
	CUSTOM_SLIME,
	CUSTOM_TIMED,
	CUSTOM_TEAMSWITCH,
	CUSTOM_TEAMDOOR,
	CUSTOM_ENTER,
	CUSTOM_EXIT,
	CUSTOM_HEAVY,
	CUSTOM_SIGN,
	CUSTOM_ICE,
	CUSTOM_ONEWAY,
	CUSTOM_KEY,
	CUSTOM_KEYDOOR,
	CUSTOM_GHOST,						// no item: a tool, see CDecor::GhostSet
	CUSTOM_CHEST,						// a usual chest with a number, see chest.h
	CUSTOM_FIELD,						// see electric.h, like the next ones
	CUSTOM_SLIMEBOMB,
	CUSTOM_SLIMEMOVE,
	CUSTOM_ELECBOMB,
	CUSTOM_ELECMOVE,
	CUSTOM_NPC,							// see npc.h
	CUSTOM_FISH,						// see electric.h
	CUSTOM_SUBMARINE,					// see submarine.h
	CUSTOM_GRAVITY,						// see gravity.h
	CUSTOM_HUBLEVEL,					// see hub.h, like the next ones
	CUSTOM_HUBWORLD,
	CUSTOM_HUBBACK,
	CUSTOM_HUBGATE,						// blocks of the original
	CUSTOM_SPRING,						// in all directions. The one that throws up is that of the original, like the lightning that goes down
	CUSTOM_LIGHTNING,					// see lightning.h
	CUSTOM_CANNON,						// see cannon.h
	NBCUSTOMITEM
}
CustomItem;

// All keys have a rank, from 0 on: it is also their bit in CDecor::m_blupiCle.

extern int			KeyGetRank(int type);		// of an object: -1 if it is no key for a door
extern int			KeyGetType(int rank);
extern int			KeyGetIcon(int rank, int* pChannel);	// as it is shown when Blupi has it
extern POINT		KeyGetPlace(int rank);		// there, in the picture of 640 x 480 pixels
extern int			DoorGetKey(int icon);		// of a block: the key that opens it, or -1

extern int			WaterGetColor(int icon);	// of a block: the color from 0 on, or -1: no colored water
extern BOOL			WaterIsDeep(int icon);		// any water: below the surface
extern BOOL			WaterIsSurf(int icon);		// any water: the surface
extern BOOL			WaterIs(int icon);
extern int			WaterGetPicture(int icon, int time);

extern COLORREF		CustomGetColor(int color);
extern COLORREF		KeyGetColor(int key);			// of the keys and doors that are not in the original
extern int			SlimeCheck(int slime);		// 0 if there is no such color
extern COLORREF		SlimeGetColor(int slime);
extern DWORD		SlimeChange(DWORD pixel, int slime);	// the slime in a picture gets this color

extern CSurface*	MakeCustomIcons(CSurface* pObject, CSurface* pElement);
extern CSurface*	MakeCustomMenu(CSurface* pCustom, CSurface* pObject, CSurface* pElement, CSurface* pBlupi);

#endif
