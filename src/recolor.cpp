// Recolor.cpp
//

#include <windows.h>
#include "chestdoor.h"
#include "custom.h"
#include "def.h"
#include "game.h"
#include "recolor.h"

#define NOTHING			0x0000FF	// transparent, like in all pictures

#define RED(pixel)		((int)((pixel) >> 16 & 0xFF))
#define GREEN(pixel)	((int)((pixel) >> 8 & 0xFF))
#define BLUE(pixel)		((int)((pixel) & 0xFF))

enum
{
	PART_ALL,
	PART_SHINY,		// all, but its reflections stay white
	PART_ICE,		// all. Its light can be seen best in the red part
	PART_BLUE,
	PART_GREEN,
	PART_RED,
	PART_YELLOW,
	PART_BRICK,		// without what is between them
	PART_GRAY,
	PART_VIOLET,
	PART_LAVA		// all. It goes from dark red to bright yellow: the red part says nothing about how bright it is
};

// Not here: dream blocks, balls and candy, lightning, signs, books and houses, because they have many colors. Keys,
// their doors, and what is for a team: there, the color says what belongs together.

static const PaintRule table_rule[] =
{
	{ CHOBJECT,   1,  29,   5, PART_BLUE, 75 },		// technical
	{ CHOBJECT,  32,  33,  32, PART_ALL, 70 },		// crates
	{ CHOBJECT,  34,  34,  34, PART_ALL, 70 },
	{ CHOBJECT,  35,  40,  36, PART_ALL, 70 },		// stone
	{ CHOBJECT,  41,  47,  41, PART_ALL, 70 },		// wood
	{ CHOBJECT,  68,  72,  70, PART_LAVA, 60 },		// lava
	{ CHOBJECT,  73,  73,   5, PART_BLUE, 75 },
	{ CHOBJECT,  74,  75,  36, PART_ALL, 70 },
	{ CHOBJECT,  76,  76,  76, PART_ALL, 70 },		// pillars
	{ CHOBJECT,  77,  77,  77, PART_ALL, 70 },
	{ CHOBJECT,  78,  90,  80, PART_ALL, 70 },		// metal
	{ CHOBJECT,  91,  98,  91, PART_ALL, 70 },		// water
	{ CHOBJECT, 107, 109, 107, PART_GREEN, 85 },	// grass
	{ CHOBJECT, 126, 138,   5, PART_BLUE, 75 },		// fans
	{ CHOBJECT, 144, 156,  36, PART_ALL, 70 },
	{ CHOBJECT, 157, 157, 107, PART_GREEN, 85 },
	{ CHOBJECT, 182, 182,   5, PART_BLUE, 75 },
	{ CHOBJECT, 183, 183, 183, PART_ALL, 70 },
	{ CHOBJECT, 185, 185,  36, PART_ALL, 70 },
	{ CHOBJECT, 198, 198, 198, PART_ALL, 70 },
	{ CHOBJECT, 199, 199, 199, PART_ALL, 70 },
	{ CHOBJECT, 200, 201, 200, PART_ALL, 70 },
	{ CHOBJECT, 202, 202,   5, PART_BLUE, 75 },
	{ CHOBJECT, 203, 208, 204, PART_ALL, 70 },		// plants
	{ CHOBJECT, 209, 213,   5, PART_BLUE, 75 },		// spring
	{ CHOBJECT, 246, 249, 246, PART_ALL, 70 },		// cheese
	{ CHOBJECT, 250, 260, 250, PART_BLUE, 75 },		// pipes
	{ CHOBJECT, 261, 263, 261, PART_BRICK, 85 },
	{ CHOBJECT, 264, 282, 246, PART_ALL, 70 },
	{ CHOBJECT, 283, 283, 261, PART_BRICK, 85 },
	{ CHOBJECT, 284, 303, 284, PART_ALL, 70 },		// rock
	{ CHOBJECT, 304, 304,   5, PART_BLUE, 75 },
	{ CHOBJECT, 311, 316, 311, PART_BLUE, 75 },		// belt
	{ CHOBJECT, 317, 323, 317, PART_RED, 88 },		// crusher
	{ CHOBJECT, 324, 329, 324, PART_BLUE, 75 },
	{ CHOBJECT, 330, 333,   5, PART_BLUE, 75 },		// teleporter
	{ CHOBJECT, 337, 338, 284, PART_ALL, 70 },
	{ CHOBJECT, 339, 340, 246, PART_ALL, 70 },
	{ CHOBJECT, 341, 363, 353, PART_SHINY, 80 },	// slime
	{ CHOBJECT, 364, 372, 284, PART_ALL, 70 },
	{ CHOBJECT, 373, 374, 353, PART_SHINY, 80 },
	{ CHOBJECT, 375, 376, 375, PART_ALL, 70 },
	{ CHOBJECT, 378, 383, 378, PART_ALL, 70 },		// saw
	{ CHOBJECT, 384, 385, 384, PART_BLUE, 75 },		// switch
	{ CHOBJECT, 386, 400, 397, PART_ALL, 70 },		// palace
	{ CHOBJECT, 401, 403, 401, PART_ALL, 70 },		// webs
	{ CHOBJECT, 404, 410, 353, PART_SHINY, 80 },
	{ CHOBJECT, 421, 440, 421, PART_YELLOW, 85 },	// doors for chests
	{ CHOBJECT, ICON_LAVAFIRST, ICON_LAVAFIRST+4, ICON_LAVAFIRST, PART_LAVA, 60 },
	{ CHOBJECT, ICON_WALLBOMB, ICON_TEAMHELD-1, ICON_WALLBOMB, PART_RED, 88 },
	{ CHOBJECT, ICON_TIMED,    ICON_TIMED+1,    ICON_TIMED,    PART_BRICK, 85 },
	{ CHOBJECT, ICON_HEAVY,    ICON_HEAVY,      ICON_HEAVY,    PART_YELLOW, 85 },
	{ CHOBJECT, ICON_ENTER,    ICON_EXIT+NBCUSTOMCOLOR-1, ICON_ENTER+2, PART_BLUE, 75 },	// see PaintFind
	{ CHOBJECT, ICON_NESTBIRD, ICON_SIGN,       ICON_SIGN,     PART_YELLOW, 85 },
	{ CHOBJECT, ICON_SAWMOVE,  ICON_SAWSTILL-1, 378,           PART_ALL, 70 },
	{ CHOBJECT, ICON_ICE,      ICON_ICE+NBICE-1, ICON_ICE,     PART_ICE, 70 },
	{ CHOBJECT, ICON_ONEWAY,   ICON_ONEWAY+NBONEWAY-1,     ICON_ONEWAY, PART_GRAY, 75 },
	{ CHOBJECT, ICON_FIELD,    ICON_FIELDOFF,  ICON_FIELDFLASH, PART_ALL, 70 },
	{ CHOBJECT, ICON_FIELDFLASH, ICON_FIELDRAIL-1, ICON_FIELDFLASH, PART_ALL, 70 },
	{ CHOBJECT, ICON_GRAVITY,  ICON_GRAVITYMORE+NBGRAVITYMORE-1, ICON_GRAVITY, PART_VIOLET, 85 },
	{ CHOBJECT, ICON_GRAVITYTURN, ICON_GRAVITYPOINT+NBGRAVITYMORE-1, ICON_GRAVITY, PART_VIOLET, 85 },
	{ CHOBJECT, ICON_SPRINGDOWN, ICON_SPRINGSIDE+1, 5, PART_BLUE, 75 },
	{ CHOBJECT, ICON_SPRINGMOVE, ICON_SPRINGMOVE+5, 5, PART_BLUE, 75 },
	{ CHOBJECT, ICON_LIGHTNINGMORE, ICON_LIGHTNINGMORE, 5, PART_BLUE, 75 },
	{ CHOBJECT, ICON_LIGHTNINGMORE+2, ICON_LIGHTNINGMORE+2, 5, PART_BLUE, 75 },
	{ CHOBJECT, ICON_LIGHTNINGMORE+4, ICON_LIGHTNINGMORE+4, 5, PART_BLUE, 75 },
	{ CHOBJECT, ICON_CANNON, ICON_CANNONAIM+NBCANNON-1, ICON_CANNON, PART_GRAY, 75 },
	{ CHOBJECT, ICON_GRAVITYMOVE, ICON_GRAVITYARROW, ICON_GRAVITY, PART_VIOLET, 85 },
	{ CHOBJECT, ICON_ONEWAYOPEN, ICON_ONEWAYOPEN+NBONEWAY-1, ICON_ONEWAY, PART_GRAY, 75 },

	{ CHELEMENT,   0,  11,   6, PART_YELLOW, 85 },	// chest
	{ CHELEMENT,  12,  20,  12, PART_SHINY, 80 },	// bombs
	{ CHELEMENT,  21,  28,  21, PART_ALL, 70 },		// egg
	{ CHELEMENT,  29,  36,  29, PART_RED, 95 },		// goal
	{ CHELEMENT,  48,  56,  12, PART_SHINY, 80 },
	{ CHELEMENT,  57,  67,  57, PART_YELLOW, 85 },	// bulldozer
	{ CHELEMENT,  69,  77,  12, PART_SHINY, 80 },
	{ CHELEMENT,  78,  88,  78, PART_BLUE, 75 },	// fish
	{ CHELEMENT,  90, 121,  94, PART_BLUE, 75 },	// bird
	{ CHELEMENT, 195, 207, 195, PART_YELLOW, 85 },	// wasp
	{ CHELEMENT, 242, 251, 244, PART_GREEN, 85 },	// slime creature
	{ CHELEMENT, 252, 255, 252, PART_RED, 88 },		// dynamite
	{ CHELEMENT, 256, 265,  12, PART_SHINY, 80 },

	{ CHEXPLO,  16,  19,  16, PART_GREEN, 85 },		// trees
	{ CHEXPLO,  20,  22,  20, PART_GREEN, 85 },
	{ CHEXPLO,  23,  25,  16, PART_GREEN, 85 },
	{ CHEXPLO,  28,  31,  29, PART_ALL, 70 },		// machines
	{ CHEXPLO,  66,  69,  67, PART_SHINY, 80 },
	{ CHEXPLO,  70,  86,  78, PART_GREEN, 85 },		// what the slime creature catches Blupi with
	{ CHEXPLO,  87,  88,  87, PART_ALL, 70 },
	{ CHEXPLO,  89,  89,  89, PART_GRAY, 75 },		// statue
};

const PaintRule* PaintGetRule(int channel, int rank)
{
	int		i;

	if ( channel == CHOBJECT )  rank = BlockGetRule(rank);
	for ( i=0 ; i<sizeof(table_rule)/sizeof(table_rule[0]) ; i++ )
	{
		if ( table_rule[i].channel == channel && rank >= table_rule[i].from && rank <= table_rule[i].to )  return &table_rule[i];
	}
	return NULL;
}

static int GetHigh(DWORD pixel)
{
	return max(RED(pixel), max(GREEN(pixel), BLUE(pixel)));
}

static int GetLow(DWORD pixel)
{
	return min(RED(pixel), min(GREEN(pixel), BLUE(pixel)));
}

BOOL PaintIsPart(const PaintRule* pRule, DWORD pixel)
{
	int		r = RED(pixel), g = GREEN(pixel), b = BLUE(pixel);

	if ( pixel == NOTHING )  return FALSE;
	switch ( pRule->part )
	{
		case PART_BLUE:    return b > r+16 && b*4 > g*3 && g*4 > r*5;
		case PART_GREEN:   return g > r+4 && g > b+4;
		case PART_RED:     return r > g+24 && r > b+24 && r*2 > g*3;
		case PART_YELLOW:  return r > b+24 && g > b+8;
		case PART_BRICK:   return r > b+16 && r*2 > g*3;
		case PART_VIOLET:  return b > g+24 && r > g+8;
		case PART_GRAY:    return (GetHigh(pixel)-GetLow(pixel)) * 4 < GetHigh(pixel);
	}
	return TRUE;
}

int PaintGetLevel(const PaintRule* pRule, DWORD pixel)
{
	if ( pRule->part == PART_LAVA )  return (RED(pixel) + GREEN(pixel)) / 2;
	return (pRule->part == PART_ICE) ? RED(pixel) : GetHigh(pixel);
}

// From black to the color, and then to white.

DWORD PaintChange(DWORD pixel, const PaintRule* pRule, int top, DWORD color)
{
	int		high, low, level, white = 0, part, i, value;
	DWORD	result = 0;

	if ( !PaintIsPart(pRule, pixel) )  return pixel;
	high  = GetHigh(pixel);
	low   = GetLow(pixel);
	level = PaintGetLevel(pRule, pixel);
	top   = min(max(top, 1), 254);
	if ( level > top )  white = (level-top) * 256 / (255-top);
	if ( pRule->part == PART_LAVA )       white = white * 3 / 4;	// what glows most isn't quite white
	else if ( pRule->part != PART_ICE )  white = white * min(low*3/2, high) / max(high, 1);		// a strong color isn't a reflection
	if ( pRule->part == PART_SHINY && low*2 > high )  white = max(white, (low*2-high) * high / 255 * 256 / 255);
	white = min(white, 256);
	level = min(level * 256 / top, 256);
	for ( i=16 ; i>=0 ; i-=8 )
	{
		part  = color >> i & 0xFF;
		value = part * level / 256;
		value += (255-value) * white / 256;
		result |= (DWORD)min(value, 255) << i;
	}
	return (result == NOTHING) ? NOTHING + 0x000100 : result;		// this one would be transparent
}
