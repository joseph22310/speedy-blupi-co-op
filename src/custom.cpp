// Custom.cpp
//

#include <windows.h>
#include <math.h>
#include "def.h"
#include "custom.h"
#include "ice.h"
#include "paint.h"
#include "submarine.h"
#include "surface.h"

/////////////////////////////////////////////////////////////////////////////

// Not in the original: the pictures of the items for own levels, see custom.h. Most of them are made from the pictures of
// the game, so they look like the rest of it. The others are painted here, with the light from the same side.

#define TRANSPARENT_PIXEL	0x0000FF	// blue, as in all pictures of the game
#define CELL				64
#define NBROW				16			// icons in a row
#define SMALLITEM			30			// size in the menu

#define RED(c)		((int)((c) >> 16) & 0xFF)
#define GREEN(c)	((int)((c) >>  8) & 0xFF)
#define BLUE(c)		((int)( c)        & 0xFF)
#define PIXEL(r,g,b)	(((DWORD)Byte(r) << 16) | ((DWORD)Byte(g) << 8) | (DWORD)Byte(b))

extern short table_icon_object[];
extern short table_icon_element[];
extern short table_icon_blupi[];

typedef DWORD	Cell[CELL][CELL];		// [y][x]

static int Byte(int value)
{
	return max(0, min(255, value));
}

static const DWORD table_custom[NBCUSTOMCOLOR] = { 0xE82020, 0x28C828, 0x3078FF, 0xFFD020 };

static const DWORD table_key[NBKEYMORE] = { 0x9838F0, 0xFF60B8, 0xE8ECF4 };

static const DWORD table_water[NBWATER] = { 0x40D040, 0xFF4030, 0xB060FF, 0xFFD030 };

static const DWORD table_slime[NBSLIME] = { 0x10D010, 0xF02020, 0xFF8010, 0xFFE010, 0x20A0FF, 0xA040F0, 0xFF70C0, 0xF0F0F0 };

/////////////////////////////////////////////////////////////////////////////

int KeyGetRank(int type)
{
	if ( type >= TYPE_CLE1 && type < TYPE_CLE1+NBKEYUSUAL )  return type-TYPE_CLE1;
	if ( type >= TYPE_CLE4 && type < TYPE_CLE4+NBKEYMORE )   return type-TYPE_CLE4+NBKEYUSUAL;
	return -1;
}

int KeyGetType(int rank)
{
	return (rank < NBKEYUSUAL) ? TYPE_CLE1+rank : TYPE_CLE4+rank-NBKEYUSUAL;
}

int KeyGetIcon(int rank, int* pChannel)
{
	*pChannel = (rank < NBKEYUSUAL) ? CHELEMENT : CHOBJECT;
	return (rank < NBKEYUSUAL) ? 215+rank*7 : ICON_KEYMORE+(rank-NBKEYUSUAL)*7+6;
}

POINT KeyGetPlace(int rank)
{
	POINT	pos = { 520+rank%NBKEYUSUAL*10, 418-rank/NBKEYUSUAL*30 };	// the new ones are above the others

	return pos;
}

int DoorGetKey(int icon)
{
	if ( icon >= 334 && icon < 334+NBKEYUSUAL )                       return icon-334;
	if ( icon >= ICON_KEYDOOR && icon < ICON_KEYDOOR+NBKEYMORE )  return icon-ICON_KEYDOOR+NBKEYUSUAL;
	return -1;
}

int WaterGetColor(int icon)
{
	return (icon >= ICON_WATER && icon < ICON_WATER + 2*NBWATER) ? (icon - ICON_WATER) / 2 : -1;
}

BOOL WaterIsDeep(int icon)
{
	return icon == 91 || (WaterGetColor(icon) != -1 && (icon - ICON_WATER) % 2 == 0);
}

BOOL WaterIsSurf(int icon)
{
	return icon == 92 || (WaterGetColor(icon) != -1 && (icon - ICON_WATER) % 2 == 1);
}

// It moves like the usual water (table_decor_eau1, table_decor_eau2). time: see CDecor::Build.

int WaterGetPicture(int icon, int time)
{
	static const int	frame[6] = { 0, 1, 2, 3, 2, 1 };
	int					now = frame[time % 6], color = WaterGetColor(icon);

	if ( color == -1 || now == 0 )  return icon;
	return ICON_WATERMOVE + color * 6 + (WaterIsSurf(icon) ? 3 : 0) + now - 1;
}

COLORREF CustomGetColor(int color)
{
	DWORD	pixel = table_custom[color % NBCUSTOMCOLOR];

	return RGB(RED(pixel), GREEN(pixel), BLUE(pixel));
}

COLORREF KeyGetColor(int key)
{
	DWORD	pixel = table_key[key % NBKEYMORE];

	return RGB(RED(pixel), GREEN(pixel), BLUE(pixel));
}

// The color of slime is a number of this table, or PAINT_ON and any color (see paint.h). 0 is the usual one.

int SlimeCheck(int slime)
{
	if ( slime & PAINT_ON )  return slime & (PAINT_ON|0xFFFFFF);
	return (slime > 0 && slime < NBSLIME) ? slime : 0;
}

static DWORD SlimeGetPixel(int slime)
{
	return (slime & PAINT_ON) ? slime & 0xFFFFFF : table_slime[SlimeCheck(slime)];
}

COLORREF SlimeGetColor(int slime)
{
	DWORD	pixel = SlimeGetPixel(slime);

	return RGB(RED(pixel), GREEN(pixel), BLUE(pixel));
}

/////////////////////////////////////////////////////////////////////////////
// Colors

static DWORD Shade(DWORD color, double light)	// 1: as it is, 0: black, 2: white
{
	int		r = RED(color), g = GREEN(color), b = BLUE(color);

	if ( light <= 1 )  return PIXEL((int)(r * light), (int)(g * light), (int)(b * light));
	light -= 1;
	return PIXEL((int)(r + (255 - r) * light), (int)(g + (255 - g) * light), (int)(b + (255 - b) * light));
}

// A pixel that belongs to something with one color (its brightest part is top) gets another one, with the same light: from
// black to the color, and then to white for a reflection.

static DWORD Tint(DWORD pixel, DWORD color, int top)
{
	int		high = max(RED(pixel), max(GREEN(pixel), BLUE(pixel)));
	int		low  = min(RED(pixel), min(GREEN(pixel), BLUE(pixel)));
	double	light = (double)high / top;

	if ( light > 1 )  light = 1;
	if ( high > 0 && low * 2 > high )  light += (double)(low * 2 - high) / high * high / 255;
	return Shade(color, light);
}

static BOOL IsBluePart(DWORD pixel)			// the panels of the game
{
	return pixel != TRANSPARENT_PIXEL && BLUE(pixel) > RED(pixel) + 16 && GREEN(pixel) > RED(pixel) + 8;
}

static BOOL IsRedPart(DWORD pixel)			// the red key and its door
{
	return pixel != TRANSPARENT_PIXEL && RED(pixel) > GREEN(pixel) + 24 && RED(pixel) > BLUE(pixel) + 24;
}

static BOOL IsGoldPart(DWORD pixel)			// the doors for chests
{
	return RED(pixel) > BLUE(pixel) + 24 && GREEN(pixel) > BLUE(pixel) + 8;
}

DWORD SlimeChange(DWORD pixel, int slime)
{
	int		r = RED(pixel), g = GREEN(pixel), b = BLUE(pixel);

	if ( SlimeCheck(slime) == 0 || pixel == TRANSPARENT_PIXEL )  return pixel;
	if ( g < 24 || g * 7 < r * 8 || g * 3 < b * 4 )  return pixel;
	pixel = Tint(pixel, SlimeGetPixel(slime), 208);
	return (pixel == TRANSPARENT_PIXEL) ? pixel + 0x000100 : pixel;
}

/////////////////////////////////////////////////////////////////////////////
// Cells

static void Empty(Cell cell)
{
	int		x, y;

	for ( y=0 ; y<CELL ; y++ )  for ( x=0 ; x<CELL ; x++ )  cell[y][x] = TRANSPARENT_PIXEL;
}

static void Put(Cell cell, int x, int y, DWORD pixel)
{
	if ( x >= 0 && x < CELL && y >= 0 && y < CELL )  cell[y][x] = pixel;
}

static void Box(Cell cell, int left, int top, int right, int bottom, DWORD pixel)
{
	int		x, y;

	for ( y=top ; y<bottom ; y++ )  for ( x=left ; x<right ; x++ )  Put(cell, x, y, pixel);
}

// Takes an icon of the game, where it is in its cell.

static void Take(Cell cell, CSurface* pSrc, const short* pTable, int icon)
{
	const short*	p = pTable + 1 + icon * 6;
	int				x, y;

	Empty(cell);
	if ( icon >= pTable[0] || p[0] + p[4] > pSrc->GetDx() || p[1] + p[5] > pSrc->GetDy() )  return;
	for ( y=0 ; y<p[5] ; y++ )
	{
		for ( x=0 ; x<p[4] ; x++ )  Put(cell, p[2] + x, p[3] + y, pSrc->GetRow(p[1] + y)[p[0] + x] & 0xFFFFFF);
	}
}

static void Keep(CSurface* pDst, int icon, Cell cell)
{
	int		x, y, rank = icon - ICON_CUSTOM;

	for ( y=0 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )  pDst->GetRow(rank / NBROW * CELL + y)[rank % NBROW * CELL + x] = cell[y][x];
	}
}

// All pixels of one kind get another color.

static void Change(Cell cell, BOOL (*pIs)(DWORD), DWORD color)
{
	int		x, y, top = 1;

	for ( y=0 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			if ( cell[y][x] != TRANSPARENT_PIXEL && (*pIs)(cell[y][x]) )  top = max(top, max(RED(cell[y][x]), max(GREEN(cell[y][x]), BLUE(cell[y][x]))));
		}
	}
	for ( y=0 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			if ( cell[y][x] != TRANSPARENT_PIXEL && (*pIs)(cell[y][x]) )  cell[y][x] = Tint(cell[y][x], color, top * 7 / 8);
		}
	}
}

// Always the same numbers, so that the pictures always look the same.

static DWORD	g_chance;

static int Chance(int nb)
{
	g_chance = g_chance * 1103515245 + 12345;
	return (int)((g_chance >> 16) & 0x7FFF) % nb;
}

// A round thing with the light from the left and from above. Only the rows from top to bottom are drawn.

static void Ball(Cell cell, double cx, double cy, double rx, double ry, DWORD color, int top = 0, int bottom = CELL)
{
	double	nx, ny, nz, light;
	int		x, y;

	for ( y=max(top, 0) ; y<min(bottom, CELL) ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			nx = (x + 0.5 - cx) / rx;
			ny = (y + 0.5 - cy) / ry;
			nz = 1 - nx*nx - ny*ny;
			if ( nz < 0 )  continue;
			nz = sqrt(nz);
			light = max(0.0, -0.45*nx - 0.55*ny + 0.70*nz);
			Put(cell, x, y, Shade(color, (light > 0.96) ? 1 + (light - 0.96) * 12 : 0.30 + 0.75 * light));
		}
	}
}

// A plate that stands out a bit, as with the numbers on the doors.

static void Plate(Cell cell, int left, int top, int right, int bottom, DWORD color)
{
	int		x, y;

	Box(cell, left, top, right, bottom, 0x000000);
	for ( y=top+1 ; y<bottom-1 ; y++ )
	{
		for ( x=left+1 ; x<right-1 ; x++ )
		{
			Put(cell, x, y, Shade(color, (x == left+1 || y == top+1) ? 1.5 : (x == right-2 || y == bottom-2) ? 0.6 : 1));
		}
	}
}

static void Draw(Cell cell, int left, int top, const char* const* ppRow, int nb, DWORD color)
{
	int		x, y;

	for ( y=0 ; y<nb ; y++ )
	{
		for ( x=0 ; ppRow[y][x] != 0 ; x++ )  if ( ppRow[y][x] == '#' )  Put(cell, left + x, top + y, color);
	}
}

/////////////////////////////////////////////////////////////////////////////

static const char* const table_two[13] =	// two players
{
	"...###.....###...",
	"..#####...#####..",
	".#######.#######.",
	".#######.#######.",
	".#######.#######.",
	"..#####...#####..",
	"...###.....###...",
	"..#####...#####..",
	".#######.#######.",
	"########.########",
	"########.########",
	"########.########",
	"########.########",
};

static const char* const table_star[9] =
{
	"....#....",
	"....#....",
	"...###...",
	"#########",
	".#######.",
	"..#####..",
	"..#####..",
	".###.###.",
	".#.....#.",
};

static const char* const table_in[8] =
{
	"####..##...##",
	".##...###..##",
	".##...####.##",
	".##...#######",
	".##...##.####",
	".##...##..###",
	".##...##...##",
	"####..##...##",
};

static const char* const table_out[8] =
{
	".####..##..##.######",
	"##..##.##..##...##..",
	"##..##.##..##...##..",
	"##..##.##..##...##..",
	"##..##.##..##...##..",
	"##..##.##..##...##..",
	"##..##.##..##...##..",
	".####...####....##..",
};

/////////////////////////////////////////////////////////////////////////////

static void MakeWater(CSurface* pDst, CSurface* pObject)
{
	static const int	from[8] = { 91, 96, 97, 98, 92, 93, 94, 95 };
	Cell				cell;
	int					i, color, x, y, top = 1;
	DWORD				pixel;

	Take(cell, pObject, table_icon_object, 91);
	for ( y=0 ; y<CELL ; y++ )  for ( x=0 ; x<CELL ; x++ )  if ( cell[y][x] != TRANSPARENT_PIXEL )  top = max(top, max(GREEN(cell[y][x]), BLUE(cell[y][x])));

	for ( color=0 ; color<NBWATER ; color++ )
	{
		for ( i=0 ; i<8 ; i++ )
		{
			Take(cell, pObject, table_icon_object, from[i]);
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=0 ; x<CELL ; x++ )
				{
					pixel = cell[y][x];
					if ( pixel != TRANSPARENT_PIXEL )  cell[y][x] = Tint(pixel, table_water[color], top);
				}
			}
			Keep(pDst, (i % 4 == 0) ? ICON_WATER + color*2 + i/4 : ICON_WATERMOVE + color*6 + i/4*3 + i%4 - 1, cell);
		}
	}
}

static void MakeTeleporters(CSurface* pDst, CSurface* pObject)
{
	Cell	cell;
	int		color, i;

	for ( color=0 ; color<NBCUSTOMCOLOR ; color++ )
	{
		for ( i=0 ; i<2 ; i++ )
		{
			Take(cell, pObject, table_icon_object, 330);
			Change(cell, IsBluePart, table_custom[color]);
			Plate(cell, 30, 2, 61, 19, 0xD0D0D0);
			if ( i == 0 )  Draw(cell, 39, 6, table_in, 8, 0x000000);
			else           Draw(cell, 35, 6, table_out, 8, 0x000000);
			Keep(pDst, (i == 0 ? ICON_ENTER : ICON_EXIT) + color, cell);
		}
	}
}

static void MakeTeam(CSurface* pDst, CSurface* pObject)
{
	Cell	cell;
	int		color, i, x, y;
	DWORD	panel;

	for ( color=0 ; color<NBCUSTOMCOLOR ; color++ )
	{
		Take(cell, pObject, table_icon_object, 421);
		Change(cell, IsGoldPart, table_custom[color]);
		Plate(cell, 19, 20, 44, 45, 0xD0D0D0);
		Draw(cell, 23, 26, table_two, 13, 0x000000);
		Keep(pDst, ICON_TEAMDOOR + color, cell);

		// A panel like that of the usual switch, but with the two players on it. The lamp tells if somebody is there.
		for ( i=0 ; i<2 ; i++ )
		{
			Take(cell, pObject, table_icon_object, 384);
			panel = cell[20][13];
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=0 ; x<CELL ; x++ )  if ( cell[y][x] != TRANSPARENT_PIXEL )  cell[y][x] = panel;
			}
			Change(cell, IsBluePart, table_custom[color]);
			panel = cell[20][13];
			Box(cell, 12, 0, 52, 1, Shade(panel, 1.4));
			Box(cell, 12, 0, 13, 64, Shade(panel, 1.4));
			Box(cell, 51, 0, 52, 64, Shade(panel, 0.5));
			Box(cell, 12, 63, 52, 64, Shade(panel, 0.5));
			Ball(cell, 32, 10, 7, 7, 0x202020);
			Ball(cell, 32, 10, 6, 6, (i == 0) ? 0x505050 : 0x40FF40);
			Plate(cell, 17, 24, 47, 50, 0xD0D0D0);
			Draw(cell, 24, 31, table_two, 13, (i == 0) ? 0x000000 : 0x008000);
			Keep(pDst, (i == 0 ? ICON_TEAMSWITCH : ICON_TEAMHELD) + color, cell);
		}
	}
}

static void MakeTimed(CSurface* pDst, CSurface* pObject)
{
	Cell	cell;
	int		i, x, y, d;

	for ( i=0 ; i<2 ; i++ )
	{
		Take(cell, pObject, table_icon_object, 384 + i);
		Change(cell, IsBluePart, 0xF08818);
		Box(cell, 14, 2, 50, 19, cell[30][13]);			// there is a clock in the place of the two lamps
		for ( y=0 ; y<20 ; y++ )
		{
			for ( x=20 ; x<44 ; x++ )
			{
				d = (x*2-63)*(x*2-63) + (y*2-21)*(y*2-21);
				if ( d <= 19*19 )  Put(cell, x, y, (d >= 15*15) ? 0x000000 : 0xFFFFFF);
			}
		}
		Box(cell, 31, 5, 33, 12, 0x000000);
		if ( i == 0 )  Box(cell, 31, 10, 37, 12, 0x000000);
		else           Box(cell, 26, 10, 33, 12, 0xE00000);
		Keep(pDst, ICON_TIMED + i, cell);
	}
}

static void MakeBombs(CSurface* pDst, CSurface* pElement)
{
	Cell	from, cell;
	int		i, side, x, y, sx, sy;

	for ( i=0 ; i<9 ; i++ )
	{
		Take(from, pElement, table_icon_element, 12 + i);
		for ( side=0 ; side<2 ; side++ )
		{
			Empty(cell);
			for ( y=0 ; y<60 ; y++ )
			{
				for ( x=0 ; x<60 ; x++ )
				{
					sx = (side == 0) ? 59 - y : y;		// so that its light is above
					sy = 59 - x;
					if ( from[sy][sx] != TRANSPARENT_PIXEL )  Put(cell, (side == 0) ? x : 63 - x, y + 2, from[sy][sx]);
				}
			}
			Keep(pDst, ICON_WALLBOMB + side*9 + i, cell);
		}
	}
}

// Both halves of the blade.

static void MakeSaw(CSurface* pDst, CSurface* pObject)
{
	Cell	from, cell;
	int		i, x, y;

	for ( i=0 ; i<6 ; i++ )
	{
		Take(from, pObject, table_icon_object, 378 + i);
		Empty(cell);
		for ( y=33 ; y<CELL ; y++ )
		{
			for ( x=0 ; x<CELL ; x++ )
			{
				if ( from[y][x] == TRANSPARENT_PIXEL )  continue;
				Put(cell, x, y - 32, from[y][x]);
				Put(cell, 63 - x, 95 - y, Shade(from[y][x], 0.85));
			}
		}
		Ball(cell, 32, 32, 9, 9, 0x606468);
		Ball(cell, 32, 32, 4, 4, 0x282828);
		Keep(pDst, ICON_SAWMOVE + i, cell);
	}
}

static void MakeHeavy(CSurface* pDst)
{
	Cell	cell;
	int		x, y, i, d;
	double	light;
	DWORD	color = 0x8C98A8;

	Empty(cell);
	g_chance = 1;
	for ( y=1 ; y<CELL ; y++ )
	{
		for ( x=1 ; x<CELL ; x++ )
		{
			light = 1.10 - (x + y) * 0.0035 + (Chance(9) - 4) * 0.01;
			d = min(min(x - 1, 63 - x), min(y - 1, 63 - y));
			if ( d >= 9 )
			{
				light -= 0.30;								// the middle lies deeper
				if ( abs(x - y) < 5 || abs(x + y - 64) < 5 )  light += 0.22;
				if ( x - y == 5 || x + y - 64 == 5 )  light -= 0.25;
				if ( d == 9 && (x - 1 == 9 || y - 1 == 9) )  light = 0.35;
			}
			if ( d == 0 && (x == 1 || y == 1) )  light = 1.4;
			if ( d == 0 && (x == 63 || y == 63) )  light = 0.30;
			if ( d == 8 && (63 - x == 8 || 63 - y == 8) )  light = 1.35;
			Put(cell, x, y, Shade(color, light));
		}
	}
	for ( i=0 ; i<4 ; i++ )
	{
		for ( d=0 ; d<4 ; d++ )
		{
			x = 6 + d * 17 + (d > 1);
			if ( i == 0 )  Ball(cell, x, 5.5, 2.6, 2.6, 0xD0D8E0);
			if ( i == 1 )  Ball(cell, x, 59.0, 2.6, 2.6, 0xD0D8E0);
			if ( i == 2 )  Ball(cell, 5.5, x, 2.6, 2.6, 0xD0D8E0);
			if ( i == 3 )  Ball(cell, 59.0, x, 2.6, 2.6, 0xD0D8E0);
		}
	}
	Plate(cell, 18, 20, 47, 45, 0xF8D030);
	Draw(cell, 24, 26, table_two, 13, 0x000000);
	Keep(pDst, ICON_HEAVY, cell);
}

// Twigs over a bowl. Each one is a line that bends a bit.

static void Twigs(Cell cell, int nb, double cx, double cy, double rx, double ry, int top, int bottom)
{
	static const DWORD	wood[5] = { 0xA87038, 0x8C5828, 0xC08848, 0x704018, 0xB07C40 };
	double	a, r, x, y, dx, dy, nx, ny;
	int		i, j, long_;
	DWORD	color;

	for ( i=0 ; i<nb ; i++ )
	{
		a = Chance(628) * 0.01;
		r = sqrt(Chance(1000) * 0.001) * 0.98;
		x = cx + cos(a) * r * rx;
		y = cy + sin(a) * r * ry;
		dx = 1;
		dy = (x - cx) / rx * -0.55 + (Chance(100) - 50) * 0.007;
		color = wood[Chance(5)];
		long_ = 7 + Chance(9);
		for ( j=-long_ ; j<=long_ ; j++ )
		{
			nx = (x + dx*j - cx) / rx;
			ny = (y + dy*j - cy) / ry;
			if ( nx*nx + ny*ny > 1.06 || y + dy*j < top || y + dy*j >= bottom )  continue;
			Put(cell, (int)(x + dx*j), (int)(y + dy*j), Shade(color, 1.12 - 0.32*nx - 0.45*max(0.0, ny)));
			Put(cell, (int)(x + dx*j), (int)(y + dy*j) + 1, Shade(color, 0.40));
		}
	}
}

static void MakeNests(CSurface* pDst)
{
	Cell	cell;
	int		x, y;
	double	half, nx, light;

	// The one of the birds, with three eggs in it.
	Empty(cell);
	g_chance = 7;
	Ball(cell, 32, 46, 28, 6, 0x301808);
	Ball(cell, 21, 41, 7, 9, 0xE8F0F8);
	Ball(cell, 43, 41, 7, 9, 0xE8F0F8);
	Ball(cell, 32, 39, 7, 9, 0xE8F0F8);
	for ( y=45 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			nx = (x + 0.5 - 32) / 29;
			light = (y + 0.5 - 45) / 18.5;
			if ( nx*nx + light*light <= 1 )  Put(cell, x, y, 0x4C2C10);
		}
	}
	Twigs(cell, 190, 32, 45, 29, 18.5, 45, CELL);
	Twigs(cell, 40, 32, 47, 30, 4, 43, 52);
	Keep(pDst, ICON_NESTBIRD, cell);

	// The one of the wasps hangs from the ceiling. It is made of layers like paper.
	Empty(cell);
	g_chance = 3;
	for ( y=0 ; y<58 ; y++ )
	{
		half = (y < 6) ? 7 + y * 0.6 : 23 * sqrt(max(0.0, 1 - (y - 30.0) * (y - 30.0) / (27.5 * 27.5)));
		half += ((y % 8) < 4 ? (y % 8) : 7 - (y % 8)) * 0.8 - 1.0;
		for ( x=0 ; x<CELL ; x++ )
		{
			nx = (x + 0.5 - 32) / max(half, 1.0);
			if ( nx < -1 || nx > 1 )  continue;
			light = 1.18 - 0.35 * (nx + 0.35) * (nx + 0.35) - 0.30 * max(0.0, nx) - ((y + (int)(nx*nx*4)) % 8) * 0.055 + (Chance(9) - 4) * 0.012;
			if ( (y + (int)(nx*nx*4)) % 8 == 7 )  light *= 0.55;
			Put(cell, x, y, Shade((((y + (int)(nx*nx*4)) / 8) % 2 == 0) ? 0xD8A850 : 0xB88840, light));
		}
	}
	Ball(cell, 31, 39, 10, 8, 0x8C6428);
	Ball(cell, 31.5, 39.5, 7.5, 6, 0x140A04);
	Keep(pDst, ICON_NESTWASP, cell);
}

static void MakeSign(CSurface* pDst, CSurface* pObject)
{
	static const int	line[3][4] = { { 12, 26, 29, 50 }, { 12, 34, 37, 46 }, { 12, 22, 25, 41 } };
	Cell	wood, cell;
	int		x, y, i;
	DWORD	pixel;

	Empty(cell);
	Take(wood, pObject, table_icon_object, 32);
	for ( y=36 ; y<CELL ; y++ )
	{
		for ( x=28 ; x<36 ; x++ )  Put(cell, x, y, (x == 28 || x == 35) ? 0x281800 : Shade(0x9C6C20, 1.25 - (x - 28) * 0.09));
	}
	for ( y=6 ; y<42 ; y++ )
	{
		for ( x=4 ; x<60 ; x++ )
		{
			pixel = wood[8 + y % 24][28 + x % 20];			// a part without gaps
			if ( pixel == TRANSPARENT_PIXEL || GREEN(pixel) < 60 )  pixel = 0xB88C10;
			pixel = Shade(pixel, (y % 12 == 5) ? 0.45 : 1.18);
			if ( y == 7 || x == 5 )  pixel = Shade(pixel, 1.4);
			if ( y == 40 || x == 58 )  pixel = Shade(pixel, 0.6);
			if ( y == 6 || y == 41 || x == 4 || x == 59 )  pixel = 0x281800;
			Put(cell, x, y, pixel);
		}
	}
	for ( i=0 ; i<3 ; i++ )
	{
		Box(cell, line[i][0], 13 + i*9, line[i][1], 16 + i*9, 0x382000);
		Box(cell, line[i][2], 13 + i*9, line[i][3], 16 + i*9, 0x382000);
	}
	Keep(pDst, ICON_SIGN, cell);
}

// Stones on the ground, with a hole between them. The bubbles come from the game (table_blup).

static void MakeAir(CSurface* pDst)
{
	Cell	cell;

	Empty(cell);
	Ball(cell, 32, 64, 22, 12, 0x788088, 0, CELL);
	Ball(cell, 32, 54.5, 11, 4.5, 0x303438);
	Ball(cell, 32, 55.5, 8.5, 3, 0x50D0F0);
	Ball(cell, 15, 64, 10, 9, 0x8C949C, 0, CELL);
	Ball(cell, 49, 64, 11, 10, 0x68707C, 0, CELL);
	Ball(cell, 33, 65, 9, 6, 0x9CA4AC, 0, CELL);
	Keep(pDst, ICON_AIR, cell);
}

// Blocks of ice are made in ice.cpp, because they depend on what is next to them. These are the ones that stand alone.

static void MakeIce(CSurface* pDst)
{
	Cell	cell;
	int		i, x;

	for ( i=0 ; i<NBICE ; i++ )
	{
		IceMake(cell[0], i, 0);
		for ( x=0 ; x<CELL*CELL ; x++ )  cell[0][x] &= 0xFFFFFF;
		Keep(pDst, ICON_ICE + i, cell);
	}
	IceAhead();
}

// A door with an arrow. The other pictures are for as long as somebody goes through it: then it is drawn in.

static void Arrow(Cell cell, int cx, int cy, int way, DWORD color)
{
	int		a, b, x, y;

	for ( a=-9 ; a<=9 ; a++ )			// along the arrow
	{
		for ( b=-9 ; b<=9 ; b++ )		// across it
		{
			if ( a <= 0 ? abs(b) > 3 : abs(b) > 9 - a )  continue;
			x = (way == ONEWAY_RIGHT) ? a : (way == ONEWAY_LEFT) ? -a : b;
			y = (way == ONEWAY_DOWN) ? a : (way == ONEWAY_UP) ? -a : b;
			Put(cell, cx + x, cy + y, color);
		}
	}
}

static void MakeOneWay(CSurface* pDst, CSurface* pObject)
{
	Cell	door, cell;
	int		way, i, x, y, from;
	BOOL	bSide;
	DWORD	pixel;

	for ( way=0 ; way<NBONEWAY ; way++ )
	{
		bSide = (way == ONEWAY_RIGHT || way == ONEWAY_LEFT);
		for ( i=0 ; i<2 ; i++ )
		{
			Take(door, pObject, table_icon_object, 421);
			Change(door, IsGoldPart, 0x98A8B8);
			for ( y=18 ; y<46 ; y++ )							// without the number
			{
				for ( x=16 ; x<48 ; x++ )  door[y][x] = door[14][x];
			}
			Empty(cell);
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=0 ; x<CELL ; x++ )
				{
					from = y;
					if ( i == 1 )								// half of it goes up, the other one down
					{
						from = (y < 10) ? y + 22 : (y >= 54) ? y - 22 : -1;
						if ( from == -1 )  continue;
					}
					pixel = door[from][x];
					if ( pixel == TRANSPARENT_PIXEL )  continue;
					if ( bSide )  Put(cell, x, y, pixel);
					else          Put(cell, y, x - 16, pixel);	// it lies in the upper half of the cell
				}
			}
			if ( i == 0 )
			{
				if ( bSide )  Plate(cell, 19, 19, 45, 45, 0x203040);
				else          Plate(cell, 19, 3, 45, 29, 0x203040);
				Arrow(cell, (way == ONEWAY_LEFT) ? 32 : 31, bSide ? 32 : (way == ONEWAY_UP) ? 16 : 15, way, 0x40FF60);
			}
			Keep(pDst, (i == 0 ? ICON_ONEWAY : ICON_ONEWAYOPEN) + way, cell);
		}
	}
}

static void MakeKeys(CSurface* pDst, CSurface* pObject, CSurface* pElement)
{
	Cell	cell;
	int		key, i;

	for ( key=0 ; key<NBKEYMORE ; key++ )
	{
		Take(cell, pObject, table_icon_object, 334);
		Change(cell, IsRedPart, table_key[key]);
		Keep(pDst, ICON_KEYDOOR + key, cell);
		for ( i=0 ; i<7 ; i++ )
		{
			Take(cell, pElement, table_icon_element, 209 + i);
			Change(cell, IsRedPart, table_key[key]);
			Keep(pDst, ICON_KEYMORE + key*7 + i, cell);
		}
	}
}

// A flash through these points: white inside, blue outside. Brighter parts stay in front of darker ones.

static void Flash(Cell cell, const double (*pPoint)[2], int nb, double thick)
{
	double	dx, dy, t, far_, d;
	int		x, y, i;
	DWORD	pixel;

	for ( y=0 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			far_ = 1000;
			for ( i=0 ; i<nb-1 ; i++ )
			{
				dx = pPoint[i+1][0]-pPoint[i][0];
				dy = pPoint[i+1][1]-pPoint[i][1];
				t  = ((x+0.5-pPoint[i][0])*dx + (y+0.5-pPoint[i][1])*dy) / max(dx*dx+dy*dy, 0.01);
				t  = min(max(t, 0.0), 1.0);
				d  = hypot(x+0.5-pPoint[i][0]-t*dx, y+0.5-pPoint[i][1]-t*dy);
				far_ = min(far_, d);
			}
			if ( far_ >= thick+1.9 )  continue;
			pixel = (far_ < thick) ? 0xF0FCFF : (far_ < thick+0.9) ? 0x80CCFF : 0x2868F0;
			if ( cell[y][x] == TRANSPARENT_PIXEL || GREEN(cell[y][x]) < GREEN(pixel) )  cell[y][x] = pixel;
		}
	}
}

// The flashes of an electric field, up and down. bFree: at this end (0: the upper one), the two meet before the edge of the cell.

static void MakeFlashes(Cell cell, int frame, BOOL bFree0, BOOL bFree1)
{
	static const int	middle[4][2] = { { -7, 5 }, { 6, -5 }, { -3, -8 }, { 8, 7 } };
	double	line[9][2], twig[4][2];
	int		i, k, half, x;
	BOOL	bFree;

	Empty(cell);
	for ( k=0 ; k<2 ; k++ )
	{
		x = 16+32*k;
		for ( half=0 ; half<2 ; half++ )
		{
			g_chance = 1000+frame*100+k*10+half;		// the same with and without bFree
			bFree = half ? bFree1 : bFree0;
			line[0][0] = x+middle[frame][k];
			line[0][1] = 32;
			for ( i=1 ; i<4 ; i++ )
			{
				line[i][0] = x+middle[frame][k]*(4-i)/4.0+(Chance(11)-5);
				line[i][1] = 32-i*8;
			}
			line[4][0] = x;
			line[4][1] = -2;
			if ( bFree )
			{
				line[2][0] = (x+32)/2.0+(k == 0 ? -2 : 2);
				line[2][1] = 17;
				line[3][0] = 32+(k == 0 ? -4 : 4);
				line[3][1] = 13+frame%2*2;
				line[4][0] = 32;
				line[4][1] = 14+frame%2;
			}
			twig[0][0] = line[1][0];
			twig[0][1] = line[1][1];
			for ( i=1 ; i<4 ; i++ )
			{
				twig[i][0] = twig[i-1][0]+((frame+k+half)%2 ? 1 : -1)*(2+Chance(4));
				twig[i][1] = twig[i-1][1]-2+Chance(6);
			}
			for ( i=0 ; i<5 && half==1 ; i++ )  line[i][1] = 64-line[i][1];
			for ( i=0 ; i<4 && half==1 ; i++ )  twig[i][1] = 64-twig[i][1];
			Flash(cell, twig, 4, -0.6);
			Flash(cell, line, 5, 1.0);
		}
	}
}

// The rail at an end of the field, here at the upper one.

static void MakeRail(Cell cell, BOOL bOn)
{
	int		x, k;
	DWORD	metal = 0x2C94C0;

	Empty(cell);
	for ( x=0 ; x<CELL ; x++ )
	{
		Put(cell, x, 0, Shade(metal, 1.35));
		Put(cell, x, 1, Shade(metal, 1.05));
		Put(cell, x, 2, metal);
		Put(cell, x, 3, Shade(metal, 0.8));
		Put(cell, x, 4, Shade(metal, 0.45));
	}
	for ( k=0 ; k<2 ; k++ )
	{
		x = 16+32*k;
		Box(cell, x-7, 4, x+7, 6, 0x481818);
		Box(cell, x-6, 4, x+6, 5, 0x8C3030);
		Box(cell, x-5, 6, x+5, 7, 0x481818);
		Ball(cell, x, 7.5, 4.5, 3.8, bOn ? 0xB8F0FF : 0x707C84, 6);
	}
}

static void Turn(Cell to, Cell from, int side)		// 0: up, 1: down, 2: left, 3: right
{
	int		x, y;

	for ( y=0 ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			to[y][x] = (side == 0) ? from[y][x] : (side == 1) ? from[CELL-1-y][x] : (side == 2) ? from[x][y] : from[CELL-1-x][y];
		}
	}
}

static void Over(Cell cell, Cell from, int top = 0, int bottom = CELL)
{
	int		x, y;

	for ( y=top ; y<bottom ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )  if ( from[y][x] != TRANSPARENT_PIXEL )  cell[y][x] = from[y][x];
	}
}

static void MakeField(CSurface* pDst)
{
	Cell	cell, half, turned, one[2];
	int		frame, side, i;

	Empty(one[0]);
	Empty(one[1]);
	for ( frame=0 ; frame<4 ; frame++ )
	{
		for ( side=0 ; side<4 ; side++ )
		{
			for ( i=0 ; i<2 ; i++ )
			{
				MakeFlashes(cell, frame, i && side%2 == 0, i && side%2 == 1);
				if ( frame == 0 && side == 0 && i == 0 )  Over(one[0], cell);
				Empty(half);
				Over(half, cell, (side%2)*CELL/2, (side%2+1)*CELL/2);
				Turn(turned, half, side/2*2);			// the lower half becomes the right one
				Keep(pDst, ICON_FIELDFLASH + side*8 + i*4 + frame, turned);
			}
		}
	}
	for ( side=0 ; side<4 ; side++ )
	{
		for ( i=0 ; i<2 ; i++ )
		{
			MakeRail(cell, i);
			Turn(turned, cell, side);
			Keep(pDst, ICON_FIELDRAIL + side*2 + i, turned);
			if ( side < 2 )  Over(one[!i], turned);
		}
	}
	Keep(pDst, ICON_FIELD, one[0]);
	Keep(pDst, ICON_FIELDOFF, one[1]);
}

// Bombs of slime, and electric ones. They are made from the usual ones: green with slime that drips from them, or blue with
// flashes from one thorn to the next.

static void MakeMoreBombs(CSurface* pDst, CSurface* pElement)
{
	static const int	first[NBBOMBPLACE] = { 12, 48, 69, ICON_WALLBOMB, ICON_WALLBOMB+9 };
	static const double	middle[NBBOMBPLACE][2] = { { 28.5, 57 }, { 28.5, 3 }, { 29.5, 31 }, { 2.5, 33 }, { 61.5, 33 } };
	static const int	drop[3][2] = { { -8, 0 }, { 1, 4 }, { 9, 7 } };			// x, when it begins
	Cell	cell, spark;
	double	cx, cy, a, r, long_, line[5][2];
	int		place, i, k, j, x, y, t, rank;

	for ( place=0 ; place<NBBOMBPLACE ; place++ )
	{
		cx = middle[place][0];
		cy = middle[place][1];
		for ( i=0 ; i<9 ; i++ )
		{
			if ( first[place] < ICON_CUSTOM )  Take(cell, pElement, table_icon_element, first[place]+i);
			else
			{
				rank = first[place]+i-ICON_CUSTOM;
				for ( y=0 ; y<CELL ; y++ )
				{
					for ( x=0 ; x<CELL ; x++ )  cell[y][x] = pDst->GetRow(rank/NBROW*CELL + y)[rank%NBROW*CELL + x] & 0xFFFFFF;
				}
			}
			for ( y=0 ; y<CELL ; y++ )  for ( x=0 ; x<CELL ; x++ )  spark[y][x] = cell[y][x];

			// Slime
			Change(cell, IsRedPart, 0x3CC83C);
			if ( place == 0 )
			{
				Ball(cell, cx, 60, 21, 5.5, 0x34B034, 0, 60);
				Ball(cell, cx-13, 60, 8, 3.5, 0x40C840, 0, 60);
				Ball(cell, cx+14, 60, 7, 3, 0x40C840, 0, 60);
			}
			for ( k=0 ; k<3 ; k++ )
			{
				t = (i+drop[k][1])%9;
				if ( place == 0 )				// it runs down from the top
				{
					Ball(cell, cx+drop[k][0]*0.8, cy-9+t*1.1+abs(drop[k][0])*0.3, 2.4, 3.4, 0x58E858, 0, 60);
					continue;
				}
				x     = (int)(cx+drop[k][0]+((place == 3) ? 5 : (place == 4) ? -5 : 0));
				y     = (int)(cy+9-abs(drop[k][0])*0.4);
				long_ = (t < 6) ? 2+t*1.6 : 3;			// it hangs, and falls off
				for ( j=0 ; j<long_ ; j++ )  Box(cell, x-1, y+j, x+2, y+j+1, 0x30A830);
				Ball(cell, x+0.5, y+long_+1, 2.6, 3.2, 0x48D848);
				if ( t >= 6 )  Ball(cell, x+0.5, y+13+(t-6)*5, 2.4, 3.2, 0x48D848);
			}
			Keep(pDst, ICON_BOMBMORE + place*9 + i, cell);

			// Electric
			Change(spark, IsRedPart, 0x2490E8);
			for ( k=0 ; k<3 ; k++ )
			{
				g_chance = 5000+i*50+k;
				a = (i*77%360 + k*120 + Chance(40)) * 0.0174533;
				for ( j=0 ; j<5 ; j++ )
				{
					r = (j == 0 || j == 4) ? 17 : 16+Chance(8);
					line[j][0] = cx+cos(a+j*0.2)*r;
					line[j][1] = cy+sin(a+j*0.2)*r;
				}
				Flash(spark, line, 5, 0.3);
			}
			for ( x=0 ; x<CELL ; x++ )			// not in the ground
			{
				for ( y=60 ; y<CELL && place==0 ; y++ )  spark[y][x] = TRANSPARENT_PIXEL;
			}
			Keep(pDst, ICON_BOMBMORE + (NBBOMBPLACE+place)*9 + i, spark);
		}
	}
}

// The fish that bites: the usual one with red eyes. The white of an eye reaches the uppermost rows of the head. There are teeth
// too, but they are separate, and further down.

static BOOL IsWhitePart(DWORD pixel)
{
	int		high = max(RED(pixel), max(GREEN(pixel), BLUE(pixel))), low = min(RED(pixel), min(GREEN(pixel), BLUE(pixel)));

	return pixel != TRANSPARENT_PIXEL && high - low < 14 && high > 70;
}

static void MakeFish(CSurface* pDst, CSurface* pElement)
{
	Cell	cell, only;
	BYTE	eye[CELL][CELL];
	BOOL	bMore;
	int		i, x, y, light;

	for ( i=0 ; i<NBFISH ; i++ )
	{
		Take(cell, pElement, table_icon_element, FISHFIRST+i);
		for ( y=0 ; y<CELL ; y++ )  for ( x=0 ; x<CELL ; x++ )  eye[y][x] = ((y == 15 || y == 16) && IsWhitePart(cell[y][x]));
		do
		{
			bMore = FALSE;
			for ( y=1 ; y<CELL-1 ; y++ )
			{
				for ( x=1 ; x<CELL-1 ; x++ )
				{
					if ( eye[y][x] || !IsWhitePart(cell[y][x]) || !(eye[y-1][x] || eye[y+1][x] || eye[y][x-1] || eye[y][x+1]) )  continue;
					eye[y][x] = bMore = TRUE;
				}
			}
		}
		while ( bMore );
		for ( y=0 ; y<CELL ; y++ )
		{
			for ( x=0 ; x<CELL ; x++ )
			{
				only[y][x] = TRANSPARENT_PIXEL;
				if ( !eye[y][x] )  continue;
				light = GREEN(cell[y][x]);
				only[y][x] = cell[y][x] = PIXEL(light + 30, light / 8, light / 10);
			}
		}
		Keep(pDst, ICON_FISHBITE + i, cell);
		Keep(pDst, ICON_FISHEYE + i, only);
	}
}

static void MakeSubmarine(CSurface* pDst)
{
	Cell	cell;
	int		i;

	for ( i=0 ; i<NBSUBPICTURE ; i++ )
	{
		SubGetPicture(i, cell);
		Keep(pDst, ICON_SUBMARINE + i, cell);
	}
}

// The gravity machine: a block of metal with two coils. Three arrows light up one after the other, from below, and there is light
// where the field comes out of it. What shines is the only part with a strong color: PART_VIOLET, see recolor.cpp.

#define GRAVITYCOLOR	0xA050FF

static void Chevron(Cell cell, int cx, int y, int wide, int thick, DWORD color, DWORD edge)
{
	int		x, k;

	for ( x=-wide ; x<=wide ; x++ )
	{
		for ( k=-1 ; k<=thick ; k++ )
		{
			if ( edge != TRANSPARENT_PIXEL || (k >= 0 && k < thick) )  Put(cell, cx+x, y+abs(x)+k, (k < 0 || k == thick || abs(x) == wide) ? edge : (k == 0) ? Shade(color, 1.45) : color);
		}
	}
}

static void MakeGravity(CSurface* pDst)
{
	static const int	lit[4] = { 7, 1, 3, 6 };		// which arrows, 1 is the lowest one
	DWORD	metal = 0x7C8088, dark = 0x201828;
	static const int	turn[NBGRAVITYMORE] = { 3, 2, 1 };	// to the right, to the left, down
	Cell	cell, turned;
	int		i, k, x, y, side;
	double	light;

	for ( i=0 ; i<4 ; i++ )
	{
		Empty(cell);
		Plate(cell, 0, 0, CELL, CELL, metal);
		Box(cell, 2, 8, CELL-2, 9, Shade(metal, 0.45));
		Box(cell, 2, 9, CELL-2, 10, Shade(metal, 1.4));
		for ( y=1 ; y<7 ; y++ )							// the slit
		{
			for ( x=4 ; x<CELL-4 ; x++ )
			{
				light = 1.75 - abs(y-3)*0.22 - abs(2*x-CELL+1)/120.0;
				Put(cell, x, y, (y == 6 || x == 4 || x == CELL-5) ? dark : Shade(GRAVITYCOLOR, (i == 0) ? light : light - 0.12));
			}
		}
		for ( side=0 ; side<2 ; side++ )				// the coils
		{
			x = side ? CELL-13 : 3;
			Box(cell, x, 12, x+10, 60, 0x101010);
			for ( y=13 ; y<59 ; y++ )
			{
				for ( k=0 ; k<8 ; k++ )
				{
					light = ((y-13)%5 == 4) ? 0.25 : (0.55 + 0.75*sin((k+0.8)/8*3.14)) * ((y-13)%5 == 1 ? 1 : (y-13)%5 == 3 ? 0.6 : 0.85);
					Put(cell, x+1+k, y, Shade(0xB87840, light));
				}
			}
		}
		Box(cell, 15, 12, CELL-15, 60, 0x101010);		// the window
		for ( y=13 ; y<59 ; y++ )
		{
			for ( x=16 ; x<CELL-16 ; x++ )
			{
				light = 0.18 + 0.20*(59-y)/46;
				Put(cell, x, y, Shade(GRAVITYCOLOR, (y == 13 || x == 16) ? 0.10 : light));
			}
		}
		for ( k=0 ; k<3 ; k++ )
		{
			Chevron(cell, 31, 45-k*14, 11, 6, (lit[i] & 1<<k) ? 0xC490FF : 0x502880, dark);
			for ( y=0 ; y<6 && (lit[i] & 1<<k) ; y++ )  Put(cell, 31, 45-k*14+y, 0xE8D0FF);
		}
		for ( k=0 ; k<4 ; k++ )  Put(cell, (k%2) ? CELL-3 : 2, (k/2) ? CELL-3 : 11, Shade(metal, 1.8));
		Keep(pDst, (i == 0) ? ICON_GRAVITY : ICON_GRAVITYMOVE+i-1, cell);
		for ( k=0 ; k<NBGRAVITYMORE ; k++ )
		{
			Turn(turned, cell, turn[k]);
			for ( x=1 ; x<CELL-1 ; x++ )				// but the light still comes from above and from the left
			{
				for ( side=0 ; side<4 ; side++ )
				{
					DWORD*	p = (side == 0) ? &turned[1][x] : (side == 1) ? &turned[CELL-2][x] : (side == 2) ? &turned[x][1] : &turned[x][CELL-2];
					if ( *p == Shade(metal, 1.5) || *p == Shade(metal, 0.6) )  *p = Shade(metal, (side%2) ? 0.6 : 1.5);
				}
			}
			Keep(pDst, (i == 0) ? ICON_GRAVITYMORE+k : ICON_GRAVITYTURN+k*3+i-1, turned);
		}
	}

	Empty(cell);										// the arrow of the field
	Chevron(cell, 31, 4, 15, 7, 0xC490FF, TRANSPARENT_PIXEL);
	Keep(pDst, ICON_GRAVITYARROW, cell);
	for ( k=0 ; k<NBGRAVITYMORE ; k++ )
	{
		Turn(turned, cell, turn[k]);
		Keep(pDst, ICON_GRAVITYPOINT+k, turned);
	}
}

/////////////////////////////////////////////////////////////////////////////

// The spring of the game, at a ceiling and at a wall.

static void MakeSprings(CSurface* pDst, CSurface* pObject)
{
	static const int	turn[3] = { 1, 3, 2 };		// it throws down, to the right, to the left
	Cell	cell, turned;
	int		i, k;

	for ( k=0 ; k<3 ; k++ )
	{
		for ( i=0 ; i<3 ; i++ )
		{
			Take(cell, pObject, table_icon_object, 211-i);
			Turn(turned, cell, turn[k]);
			Keep(pDst, (i == 0) ? ICON_SPRINGDOWN+k : ICON_SPRINGMOVE+k*2+i-1, turned);
		}
	}
}

// The machine with the lightning, for the other directions. Its ball isn't turned, because of its light.

#define BALLX		31
#define BALLY		47
#define BALLRADIUS	17.5

static void MakeLightning(CSurface* pDst, CSurface* pObject)
{
	static const int	turn[3] = { 2, 3, 1 };		// it goes to the right, to the left, up
	static const POINT	ball[3] = { { 47, 31 }, { 16, 31 }, { 31, 16 } };
	Cell	cell, turned;
	int		k, x, y;

	Take(cell, pObject, table_icon_object, 304);
	for ( k=0 ; k<3 ; k++ )
	{
		Turn(turned, cell, turn[k]);
		for ( y=-18 ; y<=18 ; y++ )
		{
			for ( x=-18 ; x<=18 ; x++ )
			{
				if ( x*x+y*y <= BALLRADIUS*BALLRADIUS && BALLY+y < CELL && cell[BALLY+y][BALLX+x] != TRANSPARENT_PIXEL )  Put(turned, ball[k].x+x, ball[k].y+y, cell[BALLY+y][BALLX+x]);
			}
		}
		Keep(pDst, ICON_LIGHTNINGMORE+k*2, turned);
	}
	for ( k=0 ; k<4 ; k++ )
	{
		Take(cell, pObject, table_icon_object, 305+k);
		if ( k == 0 )  Keep(pDst, ICON_LIGHTNINGMORE+2*2+1, cell);
		Turn(turned, cell, 2);
		if ( k == 0 )
		{
			Keep(pDst, ICON_LIGHTNINGMORE+1, turned);
			Keep(pDst, ICON_LIGHTNINGMORE+3, turned);
		}
		Keep(pDst, ICON_LIGHTNINGSIDE+k, turned);
	}
}

// The cannon: a plate at the wall behind it, something round, and a barrel for each direction. Everything is drawn with 4 times 4
// points for each pixel.

static DWORD CannonGet(double x, double y, double dx, double dy, BOOL bAim)	// from its middle. (dx, dy): where it shoots to
{
	DWORD	metal = 0x8C9298;
	double	along = x*dx+y*dy, across = y*dx-x*dy, half, s, nx, ny, nz, light, far_ = sqrt(x*x+y*y);
	int		k;

	if ( bAim && far_ < 7 )		// a lamp: this one looks for Blupi
	{
		if ( far_ > 6 )  return 0x141418;
		return (x+2)*(x+2)+(y+2)*(y+2) < 2.5 ? 0xFFD8C8 : Shade(0xE82020, 1.15-far_*0.09);
	}
	half = (along > 23 && along < 30) ? 9 : (along >= 0 && along <= 23) ? 7 : 0;
	if ( half > 0 && abs(across) < half )
	{
		s     = across/half;
		nz    = sqrt(1-s*s);
		nx    = -dy*s;
		ny    = dx*s;
		light = max(0.0, -0.45*nx-0.55*ny+0.70*nz);
		if ( abs(across) > half-1 || along > 29 || (along > 23 && along < 24) )  return 0x141418;
		return Shade(metal, (light > 0.95) ? 1.5 : 0.25+0.95*light);
	}
	if ( far_ < 16 )
	{
		if ( far_ > 15 )  return 0x141418;
		nx    = x/16;
		ny    = y/16;
		nz    = sqrt(1-nx*nx-ny*ny);
		light = max(0.0, -0.45*nx-0.55*ny+0.70*nz);
		if ( far_ > 10 && far_ < 11 )  return Shade(metal, 0.35);
		return Shade(metal, (light > 0.97) ? 1.4 : 0.28+0.80*light);
	}
	if ( abs(x) < 20 && abs(y) < 20 )
	{
		if ( abs(x) > 19 || abs(y) > 19 )  return 0x141418;
		for ( k=0 ; k<4 ; k++ )
		{
			nx = x-((k%2) ? 15 : -15);
			ny = y-((k/2) ? 15 : -15);
			if ( nx*nx+ny*ny < 2.5*2.5 )  return Shade(metal, (nx+ny < 0) ? 1.1 : 0.3);
		}
		return Shade(metal, (x < -18 || y < -18) ? 0.95 : (x > 18 || y > 18) ? 0.38 : 0.62);
	}
	return TRANSPARENT_PIXEL;
}

static void MakeCannon(CSurface* pDst)
{
	Cell	cell;
	int		i, k, x, y, nb, sum[3];
	double	angle;
	DWORD	color;

	for ( i=0 ; i<2*NBCANNON ; i++ )		// ICON_CANNON, and then ICON_CANNONAIM
	{
		Empty(cell);
		angle = i*2*3.14159265/NBCANNON;
		for ( y=0 ; y<CELL ; y++ )
		{
			for ( x=0 ; x<CELL ; x++ )
			{
				nb = sum[0] = sum[1] = sum[2] = 0;
				for ( k=0 ; k<16 ; k++ )
				{
					color = CannonGet(x+(k%4+0.5)/4-CELL/2, y+(k/4+0.5)/4-CELL/2, cos(angle), sin(angle), i >= NBCANNON);
					if ( color == TRANSPARENT_PIXEL )  continue;
					nb ++;
					sum[0] += RED(color);
					sum[1] += GREEN(color);
					sum[2] += BLUE(color);
				}
				if ( nb >= 8 )  cell[y][x] = PIXEL(sum[0]/nb, sum[1]/nb, sum[2]/nb);
			}
		}
		Keep(pDst, ICON_CANNON+i, cell);
	}
}

/////////////////////////////////////////////////////////////////////////////

// Makes the picture with all of them.

CSurface* MakeCustomIcons(CSurface* pObject, CSurface* pElement)
{
	CSurface*	pDst;

	if ( pObject == NULL || pElement == NULL )  return NULL;
	pDst = new CSurface(NBROW * CELL, ((ICON_CUSTOMEND-1 - ICON_CUSTOM) / NBROW + 1) * CELL);
	if ( pDst->GetDx() == 0 )
	{
		delete pDst;
		return NULL;
	}
	pDst->Fill(TRANSPARENT_PIXEL);
	MakeWater(pDst, pObject);
	MakeTeleporters(pDst, pObject);
	MakeTeam(pDst, pObject);
	MakeTimed(pDst, pObject);
	MakeBombs(pDst, pElement);
	MakeSaw(pDst, pObject);
	MakeHeavy(pDst);
	MakeNests(pDst);
	MakeSign(pDst, pObject);
	MakeAir(pDst);
	MakeIce(pDst);
	MakeOneWay(pDst, pObject);
	MakeKeys(pDst, pObject, pElement);
	MakeField(pDst);
	MakeMoreBombs(pDst, pElement);
	MakeFish(pDst, pElement);
	MakeSubmarine(pDst);
	MakeGravity(pDst);
	MakeSprings(pDst, pObject);
	MakeLightning(pDst, pObject);
	MakeCannon(pDst);
	return pDst;
}

/////////////////////////////////////////////////////////////////////////////
// The menu of the editor

// Which ones it has, and what they look like. They are smaller there. See CustomItem in custom.h.

#define MENUOBJECT(icon)	(-100-(icon))		// a picture of the game

static const int table_menu[NBCUSTOMITEM] =
{
	ICON_WATER+1, ICON_WATER+3, ICON_WATER+5, ICON_WATER+7, ICON_AIR,
	ICON_WALLBOMB, ICON_SAWMOVE, ICON_NESTBIRD, ICON_NESTWASP, -1,
	ICON_TIMED, ICON_TEAMSWITCH, ICON_TEAMDOOR, ICON_ENTER, ICON_EXIT, ICON_HEAVY, ICON_SIGN,
	ICON_ICE, ICON_ONEWAY, ICON_KEYMORE, ICON_KEYDOOR, -2, -3,
	ICON_FIELD, ICON_BOMBMORE+2, ICON_BOMBMORE+2*9+2, ICON_BOMBMORE+NBBOMBPLACE*9+2, ICON_BOMBMORE+(NBBOMBPLACE+2)*9+2, -4,
	ICON_FISHBITE+4, ICON_SUBMARINE+NBSUBPICTURE-1, ICON_GRAVITY,
	MENUOBJECT(174), MENUOBJECT(158), MENUOBJECT(184), MENUOBJECT(182),
	ICON_SPRINGSIDE, ICON_LIGHTNINGMORE, ICON_CANNON+NBCANNON-3,
};

// How long the air lasts in the water.

static const char* const table_air[NBWATER][9] =
{
	{
		"..##......##..####..",
		".###......##.##..##.",
		"####.....##..##..##.",
		"..##.....##......##.",
		"..##....##......##..",
		"..##....##.....##...",
		"..##...##.....##....",
		"..##...##....##.....",
		"######......######..",
	},
	{
		"..##......##.....##.",
		".###......##....###.",
		"####.....##....####.",
		"..##.....##...##.##.",
		"..##....##...##..##.",
		"..##....##...######.",
		"..##...##........##.",
		"..##...##........##.",
		"######...........##.",
	},
	{
		".............####...",
		"............##..##..",
		".##...##....##..##..",
		"..##.##.........##..",
		"...###.........##...",
		"...###........##....",
		"..##.##......##.....",
		".##...##....##......",
		"............######..",
	},
	{
		"....................",
		"..#####.....#####...",
		".##...##...##...##..",
		"##.....##.##.....##.",
		"##......###......##.",
		"##.....##.##.....##.",
		".##...##...##...##..",
		"..#####.....#####...",
		"....................",
	},
};

CSurface* MakeCustomMenu(CSurface* pCustom, CSurface* pObject, CSurface* pElement, CSurface* pBlupi)
{
	static const int	bubble[4][3] = { { 103, 22, 30 }, { 104, 30, 18 }, { 105, 20, 6 }, { 106, 34, 2 } };	// icon, x, y
	static const int	ball[4][3] = { { 0, 12, 13 }, { 1, 27, 13 }, { 4, 12, 28 }, { 3, 27, 28 } };			// color, x, y
	CSurface*	pDst;
	CSurface*	pCell;
	Cell		cell, icon;
	DWORD		small_[SMALLITEM * SMALLITEM];
	RECT		rect = { 0, 0, CELL, CELL };
	POINT		zero = { 0, 0 };
	int			i, j, x, y;
	int			part;
	DWORD		pixel;

	pDst  = new CSurface((NBCUSTOMITEM + 1) * DIMBUTTONX, DIMBUTTONY);
	pCell = new CSurface(CELL, CELL);
	if ( pDst->GetDx() == 0 || pCell->GetDx() == 0 )
	{
		delete pDst;
		delete pCell;
		return NULL;
	}
	pDst->Fill(TRANSPARENT_PIXEL);
	pCell->SetColorKey(RGB(0, 0, 255));
	for ( i=0 ; i<NBCUSTOMITEM ; i++ )
	{
		if ( table_menu[i] == -1 )					// the color of the slime
		{
			for ( j=0 ; j<4 ; j++ )
			{
				Empty(icon);
				Ball(icon, ball[j][1], ball[j][2], 7, 7, 0x000000);
				Ball(icon, ball[j][1], ball[j][2], 6, 6, table_slime[ball[j][0]]);
				for ( y=0 ; y<DIMBUTTONY ; y++ )
				{
					for ( x=0 ; x<DIMBUTTONX ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  pDst->GetRow(y)[i*DIMBUTTONX + x] = icon[y][x];
				}
			}
			continue;
		}
		if ( table_menu[i] == -3 )					// two chests, and dots from one to the other
		{
			Take(cell, pElement, table_icon_element, 6);
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=0 ; x<CELL ; x++ )  pCell->GetRow(y)[x] = cell[y][x];
			}
			for ( j=0 ; j<3 ; j++ )
			{
				for ( y=-2 ; y<2 ; y++ )
				{
					for ( x=-2 ; x<2 ; x++ )  pDst->GetRow(15+j*5 + y)[i*DIMBUTTONX + 15+j*5 + x] = (abs(2*x+1) < 3 && abs(2*y+1) < 3) ? 0xFFE040 : 0x000000;
				}
			}
			pCell->GetSmall(small_, SMALLITEM, rect, zero, 24.0 / CELL);
			for ( j=0 ; j<2 ; j++ )
			{
				for ( y=0 ; y<24 ; y++ )
				{
					for ( x=0 ; x<24 ; x++ )
					{
						pixel = small_[y*SMALLITEM + x];
						if ( pixel >> 24 >= 128 )  pDst->GetRow(y - 1 + j*17)[i*DIMBUTTONX + x - 2 + j*19] = pixel & 0xFFFFFF;
					}
				}
			}
			continue;
		}
		if ( table_menu[i] == -4 )					// Blupi, and what he says
		{
			Empty(cell);
			if ( pBlupi != NULL )  Take(cell, pBlupi, table_icon_blupi, 0);
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=0 ; x<CELL ; x++ )  pCell->GetRow(y)[x] = cell[y][x];
			}
			pCell->GetSmall(small_, SMALLITEM, rect, zero, 28.0 / CELL);
			for ( y=0 ; y<28 ; y++ )
			{
				for ( x=0 ; x<28 ; x++ )
				{
					pixel = small_[y*SMALLITEM + x];
					if ( pixel >> 24 >= 128 && y + 12 < DIMBUTTONY )  pDst->GetRow(y + 12)[i*DIMBUTTONX + x] = pixel & 0xFFFFFF;
				}
			}
			Empty(icon);
			Ball(icon, 27, 11, 11, 8, 0x000000);
			for ( y=0 ; y<8 ; y++ )
			{
				for ( x=0 ; x<=7-y ; x++ )  icon[16+y][19+x-y/3] = 0x000000;
			}
			Ball(icon, 27, 11, 9.5, 6.5, 0xFFFFFA);
			for ( y=0 ; y<5 ; y++ )
			{
				for ( x=0 ; x<=3-y ; x++ )  icon[16+y][21+x-y/3] = 0xFFFFFA;
			}
			for ( j=0 ; j<3 ; j++ )
			{
				for ( y=0 ; y<2 ; y++ )  for ( x=0 ; x<2 ; x++ )  icon[10+y][21+j*5+x] = 0x000000;
			}
			for ( y=0 ; y<DIMBUTTONY ; y++ )
			{
				for ( x=0 ; x<DIMBUTTONX ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  pDst->GetRow(y)[i*DIMBUTTONX + x] = icon[y][x];
			}
			continue;
		}
		if ( table_menu[i] == -2 )					// a block with holes, and an arrow that goes through it
		{
			Empty(icon);
			Take(cell, pObject, table_icon_object, 153);
			for ( y=0 ; y<30 ; y++ )
			{
				for ( x=0 ; x<30 ; x++ )
				{
					if ( x > 2 && x < 27 && y > 2 && y < 27 && (x/2 + y/2) % 2 )  continue;
					icon[y+5][x+5] = cell[y*2+2][x*2+2];
				}
			}
			for ( y=-7 ; y<=7 ; y++ )
			{
				for ( x=0 ; x<34 ; x++ )
				{
					if ( x < 21 ? abs(y) <= 3 : abs(y) <= 7 - (x-21) * 7 / 12 )  icon[y+20][x+3] = 0x000000;
				}
			}
			for ( y=-5 ; y<=5 ; y++ )
			{
				for ( x=1 ; x<32 ; x++ )
				{
					if ( x < 23 ? abs(y) <= 2 : abs(y) <= 5 - (x-23) * 5 / 8 )  icon[y+20][x+3] = 0xFFD820;
				}
			}
			for ( y=0 ; y<DIMBUTTONY ; y++ )
			{
				for ( x=0 ; x<DIMBUTTONX ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  pDst->GetRow(y)[i*DIMBUTTONX + x] = icon[y][x];
			}
			continue;
		}
		if ( table_menu[i] <= MENUOBJECT(0) )  Take(cell, pObject, table_icon_object, MENUOBJECT(table_menu[i]));
		for ( y=0 ; y<CELL && table_menu[i]>0 ; y++ )
		{
			for ( x=0 ; x<CELL ; x++ )  cell[y][x] = pCustom->GetRow((table_menu[i] - ICON_CUSTOM) / NBROW * CELL + y)[(table_menu[i] - ICON_CUSTOM) % NBROW * CELL + x] & 0xFFFFFF;
		}
		if ( table_menu[i] == ICON_AIR )
		{
			for ( j=0 ; j<4 ; j++ )
			{
				Take(icon, pObject, table_icon_object, bubble[j][0]);
				for ( y=0 ; y<CELL ; y++ )
				{
					for ( x=0 ; x<CELL ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  Put(cell, x + bubble[j][1] - 32, y + bubble[j][2] - 12, icon[y][x]);
				}
			}
		}
		if ( table_menu[i] == ICON_WALLBOMB )		// with a piece of the wall, and larger
		{
			for ( y=0 ; y<CELL ; y++ )
			{
				for ( x=CELL-1 ; x>=10 ; x-- )  cell[y][x] = cell[y][x - 10];
				for ( x=0 ; x<12 ; x++ )  cell[y][x] = (x > 9 || y % 22 < 2 || (x + y/22*6) % 12 == 5) ? 0x503828 : Shade(0xB87848, 1.1 - (y % 22) * 0.012);
			}
		}
		for ( y=0 ; y<CELL ; y++ )
		{
			for ( x=0 ; x<CELL ; x++ )  pCell->GetRow(y)[x] = cell[y][x];
		}
		pCell->GetSmall(small_, SMALLITEM, rect, zero, (double)SMALLITEM / CELL);
		for ( y=0 ; y<SMALLITEM ; y++ )
		{
			for ( x=0 ; x<SMALLITEM ; x++ )
			{
				pixel = small_[y*SMALLITEM + x];
				part  = pixel >> 24;						// the rest is the button, which is light grey
				if ( part < 24 )  continue;
				if ( i < NBWATER )  part = 255;
				pDst->GetRow(y + (DIMBUTTONY-SMALLITEM)/2)[i*DIMBUTTONX + (DIMBUTTONX-SMALLITEM)/2 + x] =
					PIXEL((RED(pixel)*part + 200*(255-part)) / 255, (GREEN(pixel)*part + 200*(255-part)) / 255, (BLUE(pixel)*part + 200*(255-part)) / 255);
			}
		}
	}

	for ( i=0 ; i<NBWATER ; i++ )
	{
		Empty(icon);
		for ( y=-1 ; y<=1 ; y++ )  for ( x=-1 ; x<=1 ; x++ )  Draw(icon, 11 + x, 18 + y, table_air[i], 9, 0x000000);
		Draw(icon, 11, 18, table_air[i], 9, 0xFFFFFF);
		for ( y=0 ; y<DIMBUTTONY ; y++ )
		{
			for ( x=0 ; x<DIMBUTTONX ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  pDst->GetRow(y)[i*DIMBUTTONX + x] = icon[y][x];
		}
	}

	// The star that marks the button of this menu.
	Empty(icon);
	for ( y=-1 ; y<=1 ; y++ )  for ( x=-1 ; x<=1 ; x++ )  Draw(icon, 26 + x, 4 + y, table_star, 9, 0x000000);
	Draw(icon, 26, 4, table_star, 9, 0xFFD820);
	for ( y=0 ; y<DIMBUTTONY ; y++ )
	{
		for ( x=0 ; x<DIMBUTTONX ; x++ )  if ( icon[y][x] != TRANSPARENT_PIXEL )  pDst->GetRow(y)[NBCUSTOMITEM*DIMBUTTONX + x] = icon[y][x];
	}
	delete pCell;
	return pDst;
}
