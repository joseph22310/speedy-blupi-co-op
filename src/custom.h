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

// The blocks. The numbers from 441 to 447 are not used: see ICON_LAVAFIRST.

#define ICON_CUSTOM		448
#define ICON_WATER		448		// two for each color: below the surface (like 91), and the surface (like 92)
#define ICON_ENTER		456		// a teleporter that only goes to the exit with the same color
#define ICON_EXIT		460
#define ICON_TEAMDOOR	464
#define ICON_TEAMSWITCH	468		// 471 is the last block: MAXQUART is 472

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
#define ICON_CUSTOMEND	531
#define ICON_SAWSTILL	531		// no picture: a moving saw that a switch has stopped

enum // the kinds of water: how long the air of Blupi lasts in it
{
	WATER_HALF,
	WATER_QUARTER,
	WATER_DOUBLE,
	WATER_AIR		// he can breathe
};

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
	NBCUSTOMITEM
}
CustomItem;

extern int			WaterGetColor(int icon);	// of a block: the color from 0 on, or -1: no colored water
extern BOOL			WaterIsDeep(int icon);		// any water: below the surface
extern BOOL			WaterIsSurf(int icon);		// any water: the surface
extern BOOL			WaterIs(int icon);
extern int			WaterGetPicture(int icon, int time);

extern COLORREF		CustomGetColor(int color);
extern COLORREF		SlimeGetColor(int slime);
extern DWORD		SlimeChange(DWORD pixel, int slime);	// the slime in a picture gets this color

extern CSurface*	MakeCustomIcons(CSurface* pObject, CSurface* pElement);
extern CSurface*	MakeCustomMenu(CSurface* pCustom, CSurface* pObject);

#endif
