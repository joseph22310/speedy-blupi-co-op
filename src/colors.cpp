// Colors.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "def.h"
#include "surface.h"
#include "colors.h"

#define TRANSPARENT_PIXEL	0x0000FF	// blue, as in all pictures of the game

#define RED(c)		((int)((c) >> 16) & 0xFF)
#define GREEN(c)	((int)((c) >>  8) & 0xFF)
#define BLUE(c)		((int)( c)        & 0xFF)

#define MAXSHADE	511		// from black over the pure color (255) to white

// Shades of each color, from the darkest to the lightest, for some values of GetShade. The first four
// were measured in the pictures of the game: their shadows are never as dark as those of the yellow
// Blupi, and only the reflections of the light are pale.

#define NBSHADE		8

static const int table_shade[NBSHADE] = { 0, 48, 96, 168, 240, 288, 336, MAXSHADE-1 };

static const DWORD table_color[MAXCOLOR][NBSHADE] =
{
	{ 0x281C06, 0x464206, 0x6A6800, 0xACAA00, 0xF8F400, 0xFFFA3C, 0xFFF88C, 0xFFFFF5 },	// yellow
	{ 0x4A2C0E, 0x6C480D, 0x99630F, 0xCF8510, 0xEEA434, 0xF0B454, 0xF4D090, 0xFFFAF0 },	// orange
	{ 0x084260, 0x0C5670, 0x0F7A9D, 0x10A1D0, 0x39C0EB, 0x5CD0EC, 0x92DCEE, 0xF0FCFF },	// blue
	{ 0x0E2212, 0x123A18, 0x0B730C, 0x11AC18, 0x1FE626, 0x48F04C, 0x8CF890, 0xF0FFF0 },	// green
	{ 0x38060E, 0x5C0810, 0x860A14, 0xBE121A, 0xF02C28, 0xFC584C, 0xFF9E90, 0xFFF6F2 },	// red
	{ 0x240C42, 0x381262, 0x541E92, 0x7A34CA, 0xA458F6, 0xBA7CFC, 0xD6B0FF, 0xFAF4FF },	// purple
	{ 0x5C143C, 0x802256, 0xAA3876, 0xE062A6, 0xFF90CC, 0xFFAEDC, 0xFFD0EC, 0xFFF8FC },	// pink
	{ 0x30323E, 0x505466, 0x7A7E92, 0xB4B8C8, 0xE4E7F2, 0xF2F4FC, 0xFCFDFF, 0xFFFFFF },	// white
};

// The discs with the numbers have one color without shades. This is also the one for GetBlupiColor.

static const DWORD table_disc[MAXCOLOR] =
{
	0xFFFF00, 0xEDA83C, 0x3FC2ED, 0x26E92E, 0xF23A32, 0xB06CFA, 0xFF90CC, 0xF0F2FA
};

/////////////////////////////////////////////////////////////////////////////

// Returns the channel with the pictures of Blupi in a color.

int GetBlupiChannel(int color)
{
	if ( color > 0 && color < MAXTEAM )          return CHBLUPI1 + color - 1;
	if ( color >= MAXTEAM && color < MAXCOLOR )  return CHBLUPI4 + color - MAXTEAM;
	return CHBLUPI;
}

// Returns a bright shade of a color, for a text or a frame.

COLORREF GetBlupiColor(int color)
{
	DWORD	c;

	if ( color < 0 || color >= MAXCOLOR )  color = 0;
	c = table_disc[color];
	return RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
}

// Returns the icon in CHARROW that points to something which is dx to the right and dy below.

int GetArrowIcon(int color, double dx, double dy)
{
	int		direction;

	direction = (int)floor(atan2(dy, dx) * MAXARROW / (2 * 3.14159265358979) + 0.5);
	if ( color < 0 || color >= MAXCOLOR )  color = 0;
	return color * MAXARROW + (direction + MAXARROW) % MAXARROW;
}

/////////////////////////////////////////////////////////////////////////////

// Mixes two colors. With 0 it is the first one, with 256 the second one.

static DWORD Mix(DWORD color1, DWORD color2, int part)
{
	DWORD	result = 0;
	int		c, a, b;

	for ( c=0 ; c<24 ; c+=8 )
	{
		a = (color1 >> c) & 0xFF;
		b = (color2 >> c) & 0xFF;
		result |= (DWORD)(a + (((b - a) * part) >> 8)) << c;
	}
	return result;
}

// Fills a table with all shades of a color.

static void MakeShades(int color, DWORD* pShade)
{
	int		i, j;

	for ( i=0 ; i<NBSHADE-1 ; i++ )
	{
		for ( j=table_shade[i] ; j<=table_shade[i+1] ; j++ )
		{
			pShade[j] = Mix(table_color[color][i], table_color[color][i+1],
							(j - table_shade[i]) * 256 / (table_shade[i+1] - table_shade[i]));
		}
	}
}

// The same for any color: like the colors above, on average.

void BodyMakeShades(DWORD color, DWORD* pShade)
{
	static const int	dark[NBSHADE]  = { 44, 78, 120, 190, 256, 256, 256, 256 };	// of 256
	static const int	white[NBSHADE] = { 0, 0, 0, 0, 0, 50, 124, 248 };
	DWORD	shade[NBSHADE];
	int		i, j;

	for ( i=0 ; i<NBSHADE ; i++ )  shade[i] = Mix(Mix(0, color, dark[i]), 0xFFFFFF, white[i]);
	for ( i=0 ; i<NBSHADE-1 ; i++ )
	{
		for ( j=table_shade[i] ; j<=table_shade[i+1] ; j++ )  pShade[j] = Mix(shade[i], shade[i+1], (j-table_shade[i])*256/(table_shade[i+1]-table_shade[i]));
	}
}

// Finds out how light a yellow pixel is, and how much of it is yellow (from 0 to 256). The rest is
// the grey or white of something next to Blupi, for the smooth edges of his eyes for example.

static int GetShade(DWORD color, int* pPart)
{
	int		r, g, b, top;

	r = RED(color);
	g = GREEN(color);
	b = BLUE(color);
	top = max(r, g);
	if ( b * 5 <= top * 2 )  *pPart = 256;
	else                     *pPart = max((top - b) * 256 * 5 / (top * 3 + 1), 0);
	return (r + g) / 2 + b;
}

// Tests if a pixel has the yellow of Blupi, and not that of a skateboard. The amount of blue in it
// must be less than 1/blue.

static BOOL IsYellow(DWORD color, int blue)
{
	int		r, g;

	r = RED(color);
	g = GREEN(color);
	return r * 10 <= g * 11 && g * 10 <= r * 11 && BLUE(color) * blue <= max(r, g);
}

// Marks the pixels of a sheet that belong to Blupi: 2 if it is certain, 1 if it is only possible.
// They are those that have another color in each one of the four sheets of the game: less blue with
// the yellow Blupi than with the blue one, more green with the green one than with the orange one.
// What is around him does not have exactly the same pixels in each sheet, but there the difference is
// small. pMark has a border of BORDER pixels.

#define BORDER	2

static void MarkBlupi(CSurface** ppSheet, BYTE* pMark)
{
	int		x, y, dx, dy, diff;
	DWORD	*pYellow, *pOrange, *pBlue, *pGreen;
	DWORD	c0, c1, c2, c3;

	dx = ppSheet[0]->GetDx();
	dy = ppSheet[0]->GetDy();
	pMark += BORDER * (dx + 2*BORDER) + BORDER;
	for ( y=0 ; y<dy ; y++, pMark += dx + 2*BORDER )
	{
		pYellow = ppSheet[0]->GetRow(y);
		pOrange = ppSheet[1]->GetRow(y);
		pBlue   = ppSheet[2]->GetRow(y);
		pGreen  = ppSheet[3]->GetRow(y);
		for ( x=0 ; x<dx ; x++ )
		{
			c0 = pYellow[x];
			c1 = pOrange[x];
			c2 = pBlue[x];
			c3 = pGreen[x];
			if ( c0 == c2 || c1 == c3 || c0 == TRANSPARENT_PIXEL || c1 == TRANSPARENT_PIXEL ||
				 c2 == TRANSPARENT_PIXEL || c3 == TRANSPARENT_PIXEL )  continue;

			diff = (RED(c0) + GREEN(c0) - 2 * BLUE(c0) - RED(c2) - GREEN(c2) + 2 * BLUE(c2)) / 2 +
				   (GREEN(c3) - RED(c3)) - (GREEN(c1) - RED(c1));
			if ( diff >= 45 )  pMark[x] = (diff >= 160) ? 2 : 1;
		}
	}
}

// Counts the pixels around one that belong to Blupi for certain. n is the width of a row.

static int CountMarks(const BYTE* pMark, int n, int radius)
{
	int		i, j, nb = 0;

	for ( j=-radius ; j<=radius ; j++ )
	{
		for ( i=-radius ; i<=radius ; i++ )
		{
			if ( pMark[j*n+i] == 2 && (i != 0 || j != 0) )  nb ++;
		}
	}
	return nb;
}

// Decides if a pixel is really one of Blupi, with the marks around it.

static BOOL IsBlupi(DWORD color, const BYTE* pMark, int n)
{
	// Without a mark, it can be a yellow pixel that was forgotten in the sheets of the game. They are
	// at the edges of the tank and of the helicopter.
	if ( *pMark == 0 )
	{
		return color != TRANSPARENT_PIXEL && IsYellow(color, 2) &&
			   max(RED(color), GREEN(color)) >= 64 && CountMarks(pMark, n, 1) >= 2;
	}
	if ( *pMark == 1 )  return CountMarks(pMark, n, 1) >= 2;

	// His arms are so thin that they are only dots, but these are always pure yellow. Any other dot
	// that is far from him is in a propeller or so.
	return pMark[-1] == 2 || pMark[1] == 2 || IsYellow(color, 8) || CountMarks(pMark, n, 2) > 0;
}

DWORD BodyChange(DWORD pixel, DWORD other, const DWORD* pShade)
{
	int		shade, part;

	pixel &= 0xFFFFFF;
	if ( pixel == (other & 0xFFFFFF) || pixel == TRANSPARENT_PIXEL )  return pixel;		// it isn't a part of him
	shade = min(GetShade(pixel, &part), NBBODYSHADE-1);
	pixel = (part == 256) ? pShade[shade] : Mix(pixel, pShade[shade], part);
	return (pixel == TRANSPARENT_PIXEL) ? TRANSPARENT_PIXEL+0x000100 : pixel;
}

// Makes the sheets of the other colors. ppSheet are the four ones of the game, ppColor receives the
// MAXCOLOR-MAXTEAM new ones.

BOOL MakeColorSheets(CSurface** ppSheet, CSurface** ppColor)
{
	const int	NB = MAXCOLOR-MAXTEAM;
	DWORD		table[NB][MAXSHADE];
	DWORD*		pDest[NB];
	DWORD*		pSrc;
	BYTE		*pMarks, *pMark;
	int			i, x, y, dx, dy, n, shade, part;

	for ( i=0 ; i<MAXTEAM ; i++ )
	{
		if ( ppSheet[i] == NULL ||
			 ppSheet[i]->GetDx() != ppSheet[0]->GetDx() ||
			 ppSheet[i]->GetDy() != ppSheet[0]->GetDy() )  return FALSE;
	}
	dx = ppSheet[0]->GetDx();
	dy = ppSheet[0]->GetDy();

	pMarks = (BYTE*)calloc(dx + 2*BORDER, dy + 2*BORDER);
	if ( pMarks == NULL )  return FALSE;
	MarkBlupi(ppSheet, pMarks);

	for ( i=0 ; i<NB ; i++ )
	{
		ppColor[i] = new CSurface(dx, dy);
		if ( ppColor[i]->GetDx() == 0 )
		{
			for ( ; i>=0 ; i-- )
			{
				delete ppColor[i];
				ppColor[i] = NULL;
			}
			free(pMarks);
			return FALSE;
		}
		MakeShades(MAXTEAM + i, table[i]);
	}

	n = dx + 2*BORDER;
	for ( y=0 ; y<dy ; y++ )
	{
		pSrc = ppSheet[0]->GetRow(y);
		pMark = pMarks + (y + BORDER) * n + BORDER;
		for ( i=0 ; i<NB ; i++ )
		{
			pDest[i] = ppColor[i]->GetRow(y);
			memcpy(pDest[i], pSrc, dx * sizeof(DWORD));
		}
		for ( x=0 ; x<dx ; x++, pMark++ )
		{
			if ( !IsBlupi(pSrc[x], pMark, n) )  continue;

			shade = GetShade(pSrc[x], &part);
			for ( i=0 ; i<NB ; i++ )
			{
				pDest[i][x] = (part == 256) ? table[i][shade] : Mix(pSrc[x], table[i][shade], part);
			}
		}
	}
	free(pMarks);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

// The numbers on the discs, as the part of black (from 1 to 9). The game only has those from 1 to 4.

static const char* table_mark[MAXCOLOR-MAXTEAM][8] =
{
	{
		".89999.",
		".99555.",
		"19865..",
		"399996.",
		".32.892",
		"243.793",
		"398399.",
		".69994.",
	},
	{
		".17996.",
		".893692",
		"297....",
		"499995.",
		"4982793",
		"397.694",
		".893891",
		".17995.",
	},
	{
		"3999994",
		"2555893",
		"....87.",
		"...493.",
		"...89..",
		"..297..",
		"..495..",
		"..694..",
	},
	{
		".38995.",
		".993793",
		".993792",
		".49996.",
		".983693",
		"397.496",
		"2993794",
		".49996.",
	},
};

static const char* table_disc_number[MAXCOLOR-MAXTEAM][12] =
{
	{
		"..2222222.",
		".19999999.",
		".39999999.",
		".4992.....",
		".5996862..",
		".79999994.",
		".69613998.",
		"......799.",
		".246..799.",
		".79933998.",
		".39999993.",
		"..268862..",
	},
	{
		"...1221...",
		"..389983..",
		".39999993.",
		".89921774.",
		"1998464...",
		"29999997..",
		"399923996.",
		"3998..799.",
		"1998..799.",
		".89933997.",
		".29999992.",
		"..268862..",
	},
	{
		".222222221",
		".999999994",
		".999999994",
		".....2997.",
		".....8981.",
		"....4993..",
		"....899...",
		"...2996...",
		"...5993...",
		"...7991...",
		"...899....",
		"...455....",
	},
	{
		"..12221...",
		".1799982..",
		".6999998..",
		".898.5991.",
		".698.598..",
		".1899993..",
		".5999998..",
		"2997.4995.",
		"4996.2997.",
		"299947995.",
		".69999981.",
		"..368741..",
	},
};

// Gives an icon another color. There is nothing to compare it with, but everything that is yellow
// in it belongs to Blupi.

static void ColorIcon(CSurface* pSurface, RECT rect, int color)
{
	DWORD	table[MAXSHADE];
	DWORD*	p;
	int		x, y, r, g, shade, part;

	MakeShades(color, table);
	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		p = pSurface->GetRow(y) + rect.left;
		for ( x=rect.left ; x<rect.right ; x++, p++ )
		{
			r = RED(*p);
			g = GREEN(*p);
			if ( min(r, g) - BLUE(*p) < 12 || min(r, g) * 3 < max(r, g) * 2 )  continue;
			shade = GetShade(*p, &part);
			*p = Mix(*p, table[shade], part);
		}
	}
}

// Draws a new disc over an old one, with the same outline. The number is in the middle.

static void ColorDisc(CSurface* pSurface, RECT rect, int color, const char** ppNumber, int rows)
{
	RECT	disc = { rect.right, rect.bottom, rect.left, rect.top };
	DWORD	rim;
	DWORD*	p;
	int		x, y, i, j, dx, columns;

	#define ISOUT(x, y)	((x) < rect.left || (x) >= rect.right || (y) < rect.top || (y) >= rect.bottom || \
						 pSurface->GetRow(y)[x] == TRANSPARENT_PIXEL)

	rim = Mix(table_disc[color], table_color[color][3], 200);
	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		for ( x=rect.left ; x<rect.right ; x++ )
		{
			if ( ISOUT(x, y) )  continue;
			disc.left   = min(disc.left, x);
			disc.top    = min(disc.top, y);
			disc.right  = max(disc.right, x + 1);
			disc.bottom = max(disc.bottom, y + 1);
			pSurface->GetRow(y)[x] = (ISOUT(x-1, y) || ISOUT(x+1, y) || ISOUT(x, y-1) || ISOUT(x, y+1)) ? rim : table_disc[color];
		}
	}

	columns = strlen(ppNumber[0]);
	dx = disc.left + (disc.right - disc.left - columns + 1) / 2;
	for ( j=0 ; j<rows ; j++ )
	{
		y = disc.top + (disc.bottom - disc.top - rows + 1) / 2 + j;
		for ( i=0 ; i<columns ; i++ )
		{
			x = dx + i;
			if ( ppNumber[j][i] == '.' || ISOUT(x, y) )  continue;
			p = pSurface->GetRow(y) + x;
			*p = Mix(*p, 0, (ppNumber[j][i] - '0') * 256 / 9);
		}
	}
}

// Makes the icons in CHCOLOR from the buttons.

CSurface* MakeColorIcons(CSurface* pButton)
{
	static const int table_icon[ICON_COLORMAX/MAXCOLOR][MAXTEAM] = // in CHBUTTON
	{
		{  11 },
		{ 120, 121, 122, 123 },
		{ 114, 115, 116, 117 },
		{ 108, 109, 110, 111 },
	};
	CSurface*	pSurface;
	RECT		src, dst;
	int			kind, color, icon, nbReady;

	if ( pButton == NULL || pButton->GetDx() != 6 * DIMBUTTONX || pButton->GetDy() < 21 * DIMBUTTONY )  return NULL;

	pSurface = new CSurface(MAXCOLOR * DIMBUTTONX, ICON_COLORMAX / MAXCOLOR * DIMBUTTONY);
	if ( pSurface->GetDx() == 0 )
	{
		delete pSurface;
		return NULL;
	}
	for ( kind=0 ; kind<ICON_COLORMAX/MAXCOLOR ; kind++ )
	{
		for ( color=0 ; color<MAXCOLOR ; color++ )
		{
			// The game has a thinner drawing of the orange, blue and green Blupi for the buttons, although
			// all are the same in the levels. So they are made from the yellow one here, like the others.
			nbReady = (kind * MAXCOLOR == ICON_COLORHEAD) ? 1 : MAXTEAM;
			icon = table_icon[kind][(color < nbReady) ? color : 0];
			SetRect(&src, icon % 6 * DIMBUTTONX, icon / 6 * DIMBUTTONY, (icon % 6 + 1) * DIMBUTTONX, (icon / 6 + 1) * DIMBUTTONY);
			SetRect(&dst, color * DIMBUTTONX, kind * DIMBUTTONY, (color + 1) * DIMBUTTONX, (kind + 1) * DIMBUTTONY);
			pSurface->BltFast(dst.left, dst.top, pButton, src, FALSE);
			if ( color < nbReady )  continue;

			if ( kind * MAXCOLOR == ICON_COLORMARK )       ColorDisc(pSurface, dst, color, table_mark[color-MAXTEAM], 8);
			else if ( kind * MAXCOLOR == ICON_COLORDISC )  ColorDisc(pSurface, dst, color, table_disc_number[color-MAXTEAM], 12);
			else                                           ColorIcon(pSurface, dst, color);
		}
	}
	return pSurface;
}

/////////////////////////////////////////////////////////////////////////////

// The outline of an arrow that points to the right, before its corners become round. The corners are
// all nearly as far from the middle, around which it turns: so it does not seem to move.

#define NBARROW		7

static const double table_arrow[NBARROW][2] =
{
	{ 10.5, 0 }, { -0.4, 9.6 }, { -0.4, 3 }, { -10, 3 }, { -10, -3 }, { -0.4, -3 }, { -0.4, -9.6 }
};

#define ARROWROUND		2.2		// radius of the corners
#define ARROWBORDER		2.0		// width of the dark line around

// Returns the distance to the outline. It is negative inside.

static double ArrowDistance(double x, double y)
{
	double	px, py, ex, ey, wx, wy, t, dist = 1000;
	int		i, j, side = 1;

	for ( i=0, j=NBARROW-1 ; i<NBARROW ; j=i, i++ )
	{
		px = table_arrow[i][0];
		py = table_arrow[i][1];
		ex = table_arrow[j][0] - px;
		ey = table_arrow[j][1] - py;
		wx = x - px;
		wy = y - py;
		t = min(max((wx * ex + wy * ey) / (ex * ex + ey * ey), 0.0), 1.0);
		dist = min(dist, (wx - ex * t) * (wx - ex * t) + (wy - ey * t) * (wy - ey * t));
		if ( (y >= py) != (y < table_arrow[j][1]) )  continue;
		if ( (ex * wy > ey * wx) == (ey > 0) )  side = -side;
	}
	return side * sqrt(dist);
}

// Makes the arrows in CHARROW. They look like small cushions with the light from above, as Blupi
// himself. There is no half transparent pixel, so the outer edge is sharp.

CSurface* MakeColorArrows()
{
	CSurface*	pSurface;
	DWORD		table[MAXCOLOR][MAXSHADE];
	DWORD		line[MAXCOLOR];
	double		angle, dx, dy, x, y, dist, slope, light;
	int			color, dir, i, j, shade, part;

	pSurface = new CSurface(MAXARROW * DIMARROW, MAXCOLOR * DIMARROW);
	if ( pSurface->GetDx() == 0 )
	{
		delete pSurface;
		return NULL;
	}
	for ( color=0 ; color<MAXCOLOR ; color++ )
	{
		MakeShades(color, table[color]);
		line[color] = Mix(table_color[color][0], 0, 160);
	}

	#define DISTANCE(x, y)	ArrowDistance((x) * dx + (y) * dy, (y) * dx - (x) * dy)

	for ( dir=0 ; dir<MAXARROW ; dir++ )
	{
		angle = dir * 2 * 3.14159265358979 / MAXARROW;
		dx = cos(angle);
		dy = sin(angle);
		for ( j=0 ; j<DIMARROW ; j++ )
		{
			for ( i=0 ; i<DIMARROW ; i++ )
			{
				x = i + 0.5 - DIMARROW/2;
				y = j + 0.5 - DIMARROW/2;
				dist = DISTANCE(x, y) - ARROWROUND;
				if ( dist > ARROWBORDER )
				{
					for ( color=0 ; color<MAXCOLOR ; color++ )
					{
						pSurface->GetRow(color * DIMARROW + j)[dir * DIMARROW + i] = TRANSPARENT_PIXEL;
					}
					continue;
				}

				// The surface goes down to the edge everywhere, and most of all at the edge itself.
				part = 256;
				shade = 0;
				if ( dist < 0.5 )
				{
					part = (int)(max(dist + 0.5, 0.0) * 256);
					slope = DISTANCE(x + 0.6, y + 2) - DISTANCE(x - 0.6, y - 2);	// > 0 -> looks down
					slope = slope / 4.2 * max(1 + dist / 5, 0.35);
					light = 226 - slope * 118;
					shade = min(max((int)light, 0), MAXSHADE-1);
				}
				for ( color=0 ; color<MAXCOLOR ; color++ )
				{
					pSurface->GetRow(color * DIMARROW + j)[dir * DIMARROW + i] = Mix(table[color][shade], line[color], part);
				}
			}
		}
	}
	return pSurface;
}

/////////////////////////////////////////////////////////////////////////////

// The picture with the buttons has free places at its end. Some of them get symbols that the original does not have:
// - an arrow that goes down into a box: a black one for the newest version of this program, and a yellow one when there
//   is a newer version, like the two crosses
// - an eye, for what the host sees of the code and the address of his game, and the same one with a red line
//
// The new cheats come below them, so the picture gets longer: a camera, arrows to all sides, a ghost, two arrows that go
// up, the moon, bubbles, a heart, arrows to the middle, Blupi with two other sizes, and three of them for all players.

#define DIMSYMBOL	20

static const char* table_version[DIMSYMBOL] =
{
	".......######.......",
	".......######.......",
	".......######.......",
	".......######.......",
	".......######.......",
	".......######.......",
	"..################..",
	"...##############...",
	"....############....",
	".....##########.....",
	"......########......",
	".......######.......",
	"###.....####.....###",
	"###......##......###",
	"###..............###",
	"###..............###",
	"###..............###",
	"####################",
	"####################",
	"####################",
};

static const char* table_show[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"........####........",
	".....##########.....",
	"....###oooooo###....",
	"...##oooo##oooo##...",
	"..##ooo######ooo##..",
	".##oooo###oo#oooo##.",
	"##oooo########oooo##",
	"##oooo########oooo##",
	".##oooo######oooo##.",
	"..##ooo######ooo##..",
	"...##oooo##oooo##...",
	"....###oooooo###....",
	".....##########.....",
	"........####........",
	"....................",
	"....................",
	"....................",
};

static const char* table_hide[DIMSYMBOL] =
{
	"..................r.",
	".................rr.",
	"................rrr.",
	"........####...rrr..",
	".....#########rrr...",
	"....###oooooorrr....",
	"...##oooo##orrr##...",
	"..##ooo####rrroo##..",
	".##oooo###rrroooo##.",
	"##oooo###rrr##oooo##",
	"##oooo##rrr###oooo##",
	".##oooorrr###oooo##.",
	"..##oorrr####ooo##..",
	"...##rrro##oooo##...",
	"....rrroooooo###....",
	"...rrr#########.....",
	"..rrr...####........",
	".rrr................",
	".rr.................",
	".r..................",
};

static const char* table_camera[DIMSYMBOL] =
{
	"....####...####.....",
	"...##oo##.##oo##....",
	"..##oooo###oooo##...",
	"..#oo##oo#oo##oo#...",
	"..#oo##oo#oo##oo#...",
	"..##oooo###oooo##...",
	"...##oo##.##oo##....",
	"....############....",
	".###############...#",
	".#############.#..##",
	".#############.#.###",
	".###############.###",
	".###############.###",
	".#############.#.###",
	".#############.#..##",
	".###############...#",
	".....##..##.........",
	"....##....##........",
	"...##......##.......",
	"...#........#.......",
};

static const char* table_fly[DIMSYMBOL] =
{
	".........##.........",
	"........####........",
	".......######.......",
	"......########......",
	".........##.........",
	".........##.........",
	"...#.....##.....#...",
	"..##.....##.....##..",
	".###.....##.....###.",
	"####################",
	"####################",
	".###.....##.....###.",
	"..##.....##.....##..",
	"...#.....##.....#...",
	".........##.........",
	".........##.........",
	"......########......",
	".......######.......",
	"........####........",
	".........##.........",
};

static const char* table_copter[DIMSYMBOL] = // under a ceiling
{
	"####################",
	"#oooo#oooo#oooo#ooo#",
	"####################",
	"....................",
	"....................",
	"..################..",
	".........##.........",
	".........##.........",
	"......########......",
	"#...####bbbb####....",
	"##..###bbbbbb###....",
	"#######bbbbbb####...",
	"#######bbbbbb#####..",
	"##..##############..",
	"#...#############...",
	"......#########.....",
	".......#....#.......",
	".......#....#.......",
	".....###########....",
	"....................",
};

static const char* table_ghost[DIMSYMBOL] =
{
	"......########......",
	"....###oooooo###....",
	"...##oooooooooo##...",
	"..##oooooooooooo##..",
	"..#oooooooooooooo#..",
	".##ooo##oooo##ooo##.",
	".#ooo####oo####ooo#.",
	".#ooo####oo####ooo#.",
	".#ooo####oo####ooo#.",
	".#oooo##oooo##oooo#.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".#ooooooo##ooooooo#.",
	".#ooooooo##ooooooo#.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".#ooo#ooo##ooo#ooo#.",
	".#oo###o####o###oo#.",
	".#o#..#oo##oo#..#o#.",
	".##....##..##....##.",
};

static const char* table_airjump[DIMSYMBOL] =
{
	".........##.........",
	"........####........",
	".......######.......",
	"......########......",
	".....##########.....",
	"....############....",
	"...####.####.####...",
	".......######.......",
	".......######.......",
	"....................",
	".........##.........",
	"........####........",
	".......######.......",
	"......########......",
	".....##########.....",
	"....############....",
	"...####.####.####...",
	".......######.......",
	".......######.......",
	".......######.......",
};

static const char* table_moon[DIMSYMBOL] =
{
	"....................",
	".....######.........",
	"...######...........",
	"..###yy#............",
	".##yyy##............",
	".##yyy#.............",
	"##yyy##.............",
	"##yyy##.............",
	"#yyyy##.............",
	"#yyyy##.............",
	"#yyyy##.............",
	"#yyyyy#.............",
	"##yyyy##............",
	"##yyyyy##...........",
	".##yyyy###..........",
	".##yyyyyy##.........",
	"..###yyyyy######....",
	"...####yyyy####.....",
	".....########.......",
	"....................",
};

static const char* table_lungs[DIMSYMBOL] =
{
	"......#.............",
	"....#####...........",
	"....#bb##...........",
	"....#bbb#....#####..",
	"....#####...##bb###.",
	".....###...##bobb##.",
	"...........##obbbb#.",
	".....####..##bbbbb#.",
	"...##########bbbb##.",
	"..##bbbbbb####bb###.",
	".##bbobbbbb#.#####..",
	".#bboobbbbb##.......",
	".#bbobbbbbbb#.......",
	".#bbbbbbbbbb#.......",
	".#bbbbbbbbb##.......",
	".#bbbbbbbbb##.......",
	".##bbbbbbb##........",
	"..##bbbbb###........",
	"...#######..........",
	".....###............",
};

static const char* table_revive[DIMSYMBOL] =
{
	"...######..######...",
	"...#rrrrr##rrrrr#...",
	"..#rrrrrrrrrrrrrr#..",
	"..#rrrrrrrrrrrrrr#..",
	"..#rrrrrrrrrrrrrr#..",
	"..#rrrrrrrrrrrrrr#..",
	"..#rroorrrrrrrrrr#..",
	"..#rrorrrrrrrrrrr#..",
	"...#rrrrrrrrrrrr#...",
	"...#rrrrrrrrrrrr#...",
	"....#rrrrrrrrrr#....",
	"....#rrrrrrrrrr#....",
	".....#rrrrrrrr#.....",
	"......#rrrrrr#......",
	".......#rrrr#.......",
	"........#rr#........",
	".........##.........",
	"....................",
	"....................",
	"....................",
};

static const char* table_bring[DIMSYMBOL] =
{
	"##................##",
	"###..............###",
	".###............###.",
	"..###..#....#..###..",
	"...###.#....#.###...",
	"....####....####....",
	".....###....###.....",
	"...#####....#####...",
	"....................",
	".........##.........",
	".........##.........",
	"....................",
	"...#####....#####...",
	".....###....###.....",
	"....####....####....",
	"...###.#....#.###...",
	"..###..#....#..###..",
	".###............###.",
	"###..............###",
	"##................##",
};

static const char* table_idle[DIMSYMBOL] =
{
	"....................",
	"...........########.",
	"...........#oooooo#.",
	"...........####oo##.",
	"..............#oo#..",
	".............#oo#...",
	"............#oo#....",
	"...........##oo####.",
	"...######..#oooooo#.",
	"...#oooo#..########.",
	"...###oo#...........",
	".....#o#............",
	"....#o#.............",
	"...#oo####..........",
	"...#ooooo#..........",
	"...#######..........",
	"....................",
	"....................",
	"....................",
	"....................",
};

static const char* table_undo[DIMSYMBOL] =
{
	"....................",
	"......##............",
	".....###............",
	"....####............",
	"...##########.......",
	"..#############.....",
	".###############....",
	"..###############...",
	"...##############...",
	"....####....#####...",
	".....###......####..",
	"......##.......###..",
	"...............###..",
	"...............###..",
	"..............####..",
	".............####...",
	"......##########....",
	"......#########.....",
	"......#######.......",
	"....................",
};

static const char* table_redo[DIMSYMBOL] =
{
	"....................",
	"............##......",
	"............###.....",
	"............####....",
	".......##########...",
	".....#############..",
	"....###############.",
	"...###############..",
	"...##############...",
	"...#####....####....",
	"..####......###.....",
	"..###.......##......",
	"..###...............",
	"..###...............",
	"..####..............",
	"...####.............",
	"....##########......",
	".....#########......",
	".......#######......",
	"....................",
};

static const char* table_record[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	".##################.",
	".#..#..#..#..#..#.#.",
	".##################.",
	".#ooooooooooooooo##.",
	".#ooooorrrrrooooo##.",
	".#oooorrrrrrroooo##.",
	".#ooorrrrrrrrrooo##.",
	".#ooorrrrrrrrrooo##.",
	".#ooorrrrrrrrrooo##.",
	".#oooorrrrrrroooo##.",
	".#ooooorrrrrooooo##.",
	".#ooooooooooooooo##.",
	".##################.",
	".#..#..#..#..#..#.#.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_race[DIMSYMBOL] =
{
	"........####........",
	"........####........",
	".........##...##....",
	".......######.###...",
	".....##oooooo####...",
	"....#oooooooooo#....",
	"...#oooooo#ooooo#...",
	"..#ooooooo#oooooo#..",
	"..#ooooooo#oooooo#..",
	".#oooooooo#ooooooo#.",
	".#oooooooo#ooooooo#.",
	".#oooooooo#rrrroooo#",
	".#ooooooooooooooooo#",
	".#oooooooooooooooo#.",
	"..#oooooooooooooo#..",
	"..#oooooooooooooo#..",
	"...#oooooooooooo#...",
	"....#oooooooooo#....",
	".....##oooooo##.....",
	".......######.......",
};

static const char* table_key[DIMSYMBOL] =
{
	"....................",
	"..################..",
	".#oooooooooooooooo#.",
	".#o##############o#.",
	".#o#oooooooooooo#o#.",
	".#o#oooooooooooo#o#.",
	".#o#oooooooooooo#o#.",
	".#o#ooooo##ooooo#o#.",
	".#o#oooo####oooo#o#.",
	".#o#oooo#oo#oooo#o#.",
	".#o#ooo##oo##ooo#o#.",
	".#o#ooo######ooo#o#.",
	".#o#oo##oooo##oo#o#.",
	".#o#oooooooooooo#o#.",
	".#o#oooooooooooo#o#.",
	".#o##############o#.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	"..################..",
	"....................",
};

static const char* table_keyboard[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"....................",
	"####################",
	"#oooooooooooooooooo#",
	"#o##o##o##o##o##oo##",
	"#o##o##o##o##o##oo##",
	"#oooooooooooooooooo#",
	"#oo##o##o##o##o##oo#",
	"#oo##o##o##o##o##oo#",
	"#oooooooooooooooooo#",
	"#o##oo########oo##o#",
	"#o##oo########oo##o#",
	"#oooooooooooooooooo#",
	"####################",
	"....................",
	"....................",
	"....................",
	"....................",
};

static const char* table_pad[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"....####....####....",
	"...#oooo####oooo#...",
	"..#oooooooooooooo#..",
	".#ooo#oooooooobooo#.",
	".#ooo#oooooooooooo#.",
	".#o#####ooooobobob#.",
	"#oooo#oooooooooooo##",
	"#oooo#oooooooobooo##",
	"#oooooooooooooooooo#",
	"#oooooo######oooooo#",
	"#ooooo#......#ooooo#",
	"#oooo#........#oooo#",
	".#oo#..........#oo#.",
	"..##............##..",
	"....................",
	"....................",
	"....................",
};

static const char* table_stats[DIMSYMBOL] =
{
	"....................",
	"....................",
	"..............####..",
	"..............#bb#..",
	"..............#bb#..",
	"..............#bb#..",
	"..............#bb#..",
	"........####..#bb#..",
	"........#yy#..#bb#..",
	"........#yy#..#bb#..",
	"........#yy#..#bb#..",
	"........#yy#..#bb#..",
	"..####..#yy#..#bb#..",
	"..#rr#..#yy#..#bb#..",
	"..#rr#..#yy#..#bb#..",
	"..#rr#..#yy#..#bb#..",
	"..#rr#..#yy#..#bb#..",
	"..####..####..####..",
	"####################",
	"....................",
};

static const char* table_recplay[DIMSYMBOL] =
{
	"....................",
	"....................",
	".....#..............",
	".....##.............",
	".....####...........",
	".....######.........",
	".....#######........",
	".....#########......",
	".....##########.....",
	".....############...",
	".....############...",
	".....##########.....",
	".....#########......",
	".....#######........",
	".....######.........",
	".....####...........",
	".....##.............",
	".....#..............",
	"....................",
	"....................",
};

static const char* table_recpause[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....####....####....",
	"....................",
	"....................",
	"....................",
};

static const char* table_levelback[DIMSYMBOL] =
{
	"....................",
	"....................",
	"...###..........#...",
	"...###.........##...",
	"...###.......####...",
	"...###......#####...",
	"...###....#######...",
	"...###...########...",
	"...###.##########...",
	"...##############...",
	"...##############...",
	"...###.##########...",
	"...###...########...",
	"...###....#######...",
	"...###......#####...",
	"...###.......####...",
	"...###.........##...",
	"...###..........#...",
	"....................",
	"....................",
};

static const char* table_levelnext[DIMSYMBOL] =
{
	"....................",
	"....................",
	"...#..........###...",
	"...##.........###...",
	"...####.......###...",
	"...#####......###...",
	"...#######....###...",
	"...########...###...",
	"...##########.###...",
	"...##############...",
	"...##############...",
	"...##########.###...",
	"...########...###...",
	"...#######....###...",
	"...#####......###...",
	"...####.......###...",
	"...##.........###...",
	"...#..........###...",
	"....................",
	"....................",
};

// The editor (evbuild.cpp).

static const char* table_buildarea[DIMSYMBOL] =
{
	"....................",
	"....................",
	"..##.###.##.###.##..",
	"..#..............#..",
	"....................",
	"..#..............#..",
	"..#..............#..",
	"..#..............#..",
	"....................",
	"..#..............#..",
	"..#..............#..",
	"....................",
	"..#..............#..",
	"..#..............#..",
	"..#..............#..",
	"....................",
	"..#..............#..",
	"..##.###.##.###.##..",
	"....................",
	"....................",
};

static const char* table_buildpieces[DIMSYMBOL] =
{
	"....................",
	"....................",
	".......######.......",
	".......#yyyy#.......",
	".......#yyyy#.......",
	".......#yyyy#.......",
	".......#yyyy#.......",
	".......######.......",
	"....................",
	".######......######.",
	".#bbbb#......#rrrr#.",
	".#bbbb#......#rrrr#.",
	".#bbbb#......#rrrr#.",
	".#bbbb#......#rrrr#.",
	".######......######.",
	"....................",
	".##################.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_folder[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"..#######...........",
	".#yyyyyyy#..........",
	".#yyyyyyyy########..",
	".#yyyyyyyyyyyyyyyy#.",
	".#yyyyyyyyyyyyyyyy#.",
	".#yyyyyyy####yyyyy#.",
	".#yyyyyyy#oo#yyyyy#.",
	".#yyyyy###oo###yyy#.",
	".#yyyyy#oooooo#yyy#.",
	".#yyyyy#oooooo#yyy#.",
	".#yyyyy###oo###yyy#.",
	".#yyyyyyy#oo#yyyyy#.",
	".#yyyyyyy####yyyyy#.",
	".#yyyyyyyyyyyyyyyy#.",
	"..################..",
	"....................",
	"....................",
};
static const char* table_open[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"..#######...........",
	".#yyyyyyy#..........",
	".#yyyyyyyy#######...",
	".#yyyyyyyyyyyyyyy#..",
	".#yyyyyyyyyyyyyyy#..",
	".#yyyy##############",
	".#yyyy#oooooooooooo#",
	".#yyy#oooooooooooo#.",
	".#yyy#oooooooooooo#.",
	".#yy#oooooooooooo#..",
	".#yy#oooooooooooo#..",
	".#y#oooooooooooo#...",
	".#y#oooooooooooo#...",
	".##oooooooooooo#....",
	"..#############.....",
	"....................",
	"....................",
};
static const char* table_files[DIMSYMBOL] =
{
	"....................",
	"......#######.......",
	"......#ooooo##......",
	"......#ooooo#o#.....",
	"..#######ooo####....",
	"..#ooooo##oooooo#...",
	"..#ooooo#o#ooooo#...",
	"..#ooooo####bbbo#...",
	"..#oooooooo#oooo#...",
	"..#obbbbbbo#bbbo#...",
	"..#oooooooo#oooo#...",
	"..#obbbbbbo#bbbo#...",
	"..#oooooooo#oooo#...",
	"..#obbbbbbo#oooo#...",
	"..#oooooooo######...",
	"..#obbbbbbo#........",
	"..#oooooooo#........",
	"..##########........",
	"....................",
	"....................",
};
static const char* table_discord[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	".....##......##.....",
	"...##############...",
	"..################..",
	"..################..",
	".##################.",
	".####ooo####ooo####.",
	"#####ooo####ooo#####",
	"#####ooo####ooo#####",
	"######o######o######",
	"####################",
	"###.############.###",
	"..####........####..",
	"...##..........##...",
	"....................",
	"....................",
	"....................",
	"....................",
};
static const char* table_buildmap[DIMSYMBOL] =
{
	"....................",
	"....................",
	".####..........####.",
	".#oo####....####oo#.",
	".#oo#oo######oo#oo#.",
	".#oo#oo#oooo#oo#oo#.",
	".#oo#oo#oooo#oo#oo#.",
	".#oo#oo#orro#oo#oo#.",
	".#bo#oo#orro#oo#oo#.",
	".#bb#oo#oooo#oo#oo#.",
	".#ob#bo#oooo#oo#oo#.",
	".#oo#bb#oooo#oo#oo#.",
	".#oo#ob#boob#bb#oo#.",
	".#oo#oo#bbbb#ob#bb#.",
	".#oo#oo#oooo#oo#ob#.",
	".#oo#oo######oo#oo#.",
	".#oo####....####oo#.",
	".####..........####.",
	"....................",
	"....................",
};

static const char* table_buildhere[DIMSYMBOL] =
{
	"....................",
	".......######.......",
	".....##rrrrrr##.....",
	"....#rrrrrrrrrr#....",
	"...#rrr######rrr#...",
	"...#rr#oooooo#rr#...",
	"...#rr#oo#ooo#rr#...",
	"...#rr#oo##oo#rr#...",
	"...#rr#oo###o#rr#...",
	"...#rr#oo##oo#rr#...",
	"...#rr#oo#ooo#rr#...",
	"...#rr#oooooo#rr#...",
	"....#rr######rr#....",
	".....#rrrrrrrr#.....",
	"......#rrrrrr#......",
	".......#rrrr#.......",
	"........#rr#........",
	".........##.........",
	"....................",
	"....................",
};

static const char* table_stack[DIMSYMBOL] =
{
	"....................",
	"....................",
	"......############..",
	"......#bbbbbbbbbb#..",
	"......#bbbbbbbbbb#..",
	"......#bbbbbbbbbb#..",
	"..############bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#bbb#..",
	"..#yyyyyyyyyy#####..",
	"..#yyyyyyyyyy#......",
	"..#yyyyyyyyyy#......",
	"..#yyyyyyyyyy#......",
	"..############......",
	"....................",
	"....................",
};

static const char* table_free[DIMSYMBOL] =
{
	"....................",
	"........####........",
	".......##oo##.......",
	"......##oooo##......",
	".....##oooooo##.....",
	"....##oooooooo##....",
	"...##o###oo###o##...",
	"..##oo#.#oo#.#oo##..",
	".##ooo###oo###ooo##.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".##ooo###oo###ooo##.",
	"..##oo#.#oo#.#oo##..",
	"...##o###oo###o##...",
	"....##oooooooo##....",
	".....##oooooo##.....",
	"......##oooo##......",
	".......##oo##.......",
	"........####........",
	"....................",
};

static const char* table_grid64[DIMSYMBOL] =
{
	"....................",
	".bbbbbbbbbbbbbbbbb..",
	".b...............b..",
	".b...............b..",
	".boooooooooooooooo..",
	".bo######oo##oo##o..",
	".bo######oo##oo##o..",
	".bo##oooooo##oo##o..",
	".bo##oooooo##oo##o..",
	".bo######oo######o..",
	".bo######oo######o..",
	".bo##oo##oooooo##o..",
	".bo##oo##oooooo##o..",
	".bo######oooooo##o..",
	".bo######oooooo##o..",
	".boooooooooooooooo..",
	".b...............b..",
	".bbbbbbbbbbbbbbbbb..",
	"....................",
	"....................",
};

static const char* table_grid32[DIMSYMBOL] =
{
	"....................",
	".bbbbbbbbbbbbbbbbb..",
	".b.......b.......b..",
	".b.......b.......b..",
	".boooooooooooooooo..",
	".bo######oo######o..",
	".bo######oo######o..",
	".booooo##oooooo##o..",
	".booooo##oooooo##o..",
	".booo####oo######o..",
	".booo####oo######o..",
	".booooo##oo##ooooo..",
	".booooo##oo##ooooo..",
	".bo######oo######o..",
	".bo######oo######o..",
	".boooooooooooooooo..",
	".b.......b.......b..",
	".bbbbbbbbbbbbbbbbb..",
	"....................",
	"....................",
};

static const char* table_grid16[DIMSYMBOL] =
{
	"....................",
	".bbbbbbbbbbbbbbbbb..",
	".b...b...b...b...b..",
	".b...b...b...b...b..",
	".boooooooooooooooo..",
	".booo##oooo######o..",
	".booo##oooo######o..",
	".bo####oooo##ooooo..",
	".bo####oooo##ooooo..",
	".booo##oooo######o..",
	".booo##oooo######o..",
	".booo##oooo##oo##o..",
	".booo##oooo##oo##o..",
	".bo######oo######o..",
	".bo######oo######o..",
	".boooooooooooooooo..",
	".b...b...b...b...b..",
	".bbbbbbbbbbbbbbbbb..",
	"....................",
	"....................",
};

static const char* table_grid8[DIMSYMBOL] =
{
	"....................",
	".bbbbbbbbbbbbbbbbb..",
	".b...b...b...b...b..",
	".b...b...b...b...b..",
	".b...boooooooo...b..",
	".bbbbbo######obbbb..",
	".b...bo######o...b..",
	".b...bo##oo##o...b..",
	".b...bo##oo##o...b..",
	".bbbbbo######obbbb..",
	".b...bo######o...b..",
	".b...bo##oo##o...b..",
	".b...bo##oo##o...b..",
	".bbbbbo######obbbb..",
	".b...bo######o...b..",
	".b...boooooooo...b..",
	".b...b...b...b...b..",
	".bbbbbbbbbbbbbbbbb..",
	"....................",
	"....................",
};

static const char* table_buildcopy[DIMSYMBOL] =
{
	"....................",
	"....................",
	"...##########.......",
	"...#oooooooo#.......",
	"...#oooooooo#.......",
	"...#ooo##########...",
	"...#ooo#oooooooo#...",
	"...#ooo#oooooooo#...",
	"...#ooo#o######o#...",
	"...#ooo#oooooooo#...",
	"...#ooo#o######o#...",
	"...#ooo#oooooooo#...",
	"...#####o######o#...",
	".......#oooooooo#...",
	".......#o####ooo#...",
	".......#oooooooo#...",
	".......#oooooooo#...",
	".......##########...",
	"....................",
	"....................",
};

static const char* table_buildcut[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....#..........#....",
	"....##........##....",
	".....##......##.....",
	"......##....##......",
	".......##..##.......",
	"........####........",
	".........##.........",
	"........####........",
	".......##..##.......",
	"....####....####....",
	"...#rrr##..##rrr#...",
	"..#rr#rr#..#rr#rr#..",
	"..#r###r#..#r###r#..",
	"..#rr#rr#..#rr#rr#..",
	"...#rrr#....#rrr#...",
	"....###......###....",
	"....................",
	"....................",
};

static const char* table_buildmirror[DIMSYMBOL] =
{
	"....................",
	".........##.........",
	".........##.........",
	".......#....#.......",
	"......##.##.##......",
	".....#b#.##.#o#.....",
	"....#bb#....#oo#....",
	"...#bbb#.##.#ooo#...",
	"..#bbbb#.##.#oooo#..",
	".#bbbbb#....#ooooo#.",
	".#bbbbb#.##.#ooooo#.",
	"..#bbbb#.##.#oooo#..",
	"...#bbb#....#ooo#...",
	"....#bb#.##.#oo#....",
	".....#b#.##.#o#.....",
	"......##....##......",
	".......#.##.#.......",
	".........##.........",
	".........##.........",
	"....................",
};

static const char* table_fast[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	".####....####.......",
	"..####....####......",
	"...####....####.....",
	"....####....####....",
	".....####....####...",
	"......####....####..",
	".......####....####.",
	".......####....####.",
	"......####....####..",
	".....####....####...",
	"....####....####....",
	"...####....####.....",
	"..####....####......",
	".####....####.......",
	"....................",
	"....................",
	"....................",
};

static const char* table_waterwalk[DIMSYMBOL] = // Blupi on the waves
{
	".......######.......",
	".....##yyyyyy##.....",
	"....#yyyyyyyyyy#....",
	"....#yyooyyooyy#....",
	"....#yyo#yyo#yy#....",
	"....#yyyyyyyyyy#....",
	"....#yyy####yyy#....",
	".....#yyyyyyyy#.....",
	"......##yyyy##......",
	".......#y##y#.......",
	".....###y##y###.....",
	".....#rrr##rrr#.....",
	".....####..####.....",
	"....................",
	"..##...##...##...##.",
	".#bb#.#bb#.#bb#.#bb#",
	"#bbbb#bbbb#bbbb#bbbb",
	"bbbbbbbbbbbbbbbbbbbb",
	"bbbbbbbbbbbbbbbbbbbb",
	"bbbbbbbbbbbbbbbbbbbb",
};

static const char* table_steady[DIMSYMBOL] = // an anchor
{
	"........####........",
	".......##..##.......",
	".......##..##.......",
	"........####........",
	".........##.........",
	".....##########.....",
	".....##########.....",
	".........##.........",
	".........##.........",
	".........##.........",
	".#.......##.......#.",
	"###......##......###",
	"####.....##.....####",
	".##......##......##.",
	".###.....##.....###.",
	"..###....##....###..",
	"...####..##..####...",
	"....############....",
	"......########......",
	"........####........",
};

static const char* table_disco[DIMSYMBOL] = // the ball under the ceiling
{
	".........##.........",
	".........##.........",
	".........##.........",
	".........##.........",
	".......######.......",
	".....##oooobo##.....",
	"....##boooobbo##....",
	"...##############...",
	"...#yybbbrryyybr#...",
	"..#ryybbrrryyybbr#..",
	"..################..",
	"..#boooobbbboooob#..",
	"..#boooobbbboooob#..",
	"..################..",
	"..#ybbrryyybbbrry#..",
	"...#bbrrryybbbry#...",
	"...##############...",
	"....##obboooob##....",
	".....##oboooo##.....",
	".......######.......",
};

static const char* table_buildturn[DIMSYMBOL] =
{
	"....................",
	"........###.........",
	".....###bbb###......",
	"....#bbbbbbbbb#.....",
	"...#bbbbbbbbbbb#....",
	"..#bbbb#####bbbb#...",
	".#bbb##.....##bbb#..",
	".#bb#.........#bb#..",
	"#bbb#.........#bbb#.",
	"#bb#.#######...#bb#.",
	"#bb##ooooooo####bb##",
	"#bb##ooooooobbbbbbbb",
	".##.#ooooooo#bbbbbbb",
	"....#ooooooo##bbbbb#",
	"....#ooooooo#.#bbb#.",
	"....#ooooooo#..#b#..",
	"....#ooooooo#...#...",
	".....#######........",
	"....................",
	"....................",
};

static const char* table_tour[DIMSYMBOL] =
{
	"....................",
	".##################.",
	".#bbbbbbbbbbbbbbbb#.",
	".#bbbbb#bbbbbbbbbb#.",
	".#bbbbb##bbbbbbbbb#.",
	".#bbbbb#y#bbbbbbbb#.",
	".#bbbbb#yy#bbbbbbb#.",
	".#bbbbb#yyy#bbbbbb#.",
	".#bbbbb#yyyy#bbbbb#.",
	".#bbbbb#yyy#bbbbbb#.",
	".#bbbbb#yy#bbbbbbb#.",
	".#bbbbb#y#bbbbbbbb#.",
	".#bbbbb##bbbbbbbbb#.",
	".#bbbbb#bbbbbbbbbb#.",
	".#bbbbbbbbbbbbbbbb#.",
	".##################.",
	"........####........",
	".......######.......",
	".....##########.....",
	"....................",
};

static const char* table_ai[DIMSYMBOL] =
{
	"....................",
	"...............#....",
	"..............#y#...",
	".............#yyy#..",
	"....####....#yyyyy#.",
	"...#oooo#....#yyy#..",
	"...#oooo#.....#y#...",
	"..#oo##oo#.....#....",
	"..#oo##oo#...####...",
	"..#oo##oo#...#oo#...",
	".#oo#..#oo#..#oo#...",
	".#oo####oo#..#oo#...",
	".#oooooooo#..#oo#...",
	"#oooooooooo#.#oo#...",
	"#oo######oo#.#oo#...",
	"#oo#....#oo#.#oo#...",
	"#oo#....#oo#.#oo#...",
	"####....####.####...",
	"....................",
	"....................",
};

static const char* table_fill[DIMSYMBOL] =
{
	"....................",
	".#############......",
	".#############......",
	".##ooooooooo##......",
	".##ooooooooo##......",
	".##ooooooooo##......",
	".##ooooooooo#######.",
	".##ooooo###########.",
	".##oooo#bbbb#bbbb##.",
	".##oooo#bbbb#bbbb##.",
	".##oooo#bbbb#bbbb##.",
	".##oooo#bbbb#bbbb##.",
	".##################.",
	".##bbbb#bbbb#bbbb##.",
	".##bbbb#bbbb#bbbb##.",
	".##bbbb#bbbb#bbbb##.",
	".##bbbb#bbbb#bbbb##.",
	".##################.",
	".##################.",
	"....................",
};

static const char* table_unlock[DIMSYMBOL] =
{
	"....................",
	".......#####........",
	".....###ooo###......",
	"....##oo###oo##.....",
	"....#oo##.##oo#.....",
	"....#oo#...#oo#.....",
	"....####...#oo#.....",
	"...........#oo#.....",
	"...........#oo#.....",
	"...##############...",
	"...#yyyyyyyyyyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyy####yyyy#...",
	"...#yyyy####yyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyyyyyyyyyy#...",
	"...##############...",
	"....................",
	"....................",
};

static const char* table_lock[DIMSYMBOL] =
{
	"....................",
	".......######.......",
	".....###oooo###.....",
	"....##oo####oo##....",
	"....#oo##..##oo#....",
	"....#oo#....#oo#....",
	"....#oo#....#oo#....",
	"....#oo#....#oo#....",
	"...##############...",
	"...#yyyyyyyyyyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyy####yyyy#...",
	"...#yyyy####yyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyyy##yyyyy#...",
	"...#yyyyyyyyyyyy#...",
	"...##############...",
	"....................",
	"....................",
	"....................",
};

static const char* table_looks[DIMSYMBOL] =		// the same block in four colors
{
	"....................",
	".########..########.",
	".#rrrrrr#..#bbbbbb#.",
	".#rooorr#..#booobb#.",
	".#rorrrr#..#bobbbb#.",
	".#rorrrr#..#bobbbb#.",
	".#rrrrrr#..#bbbbbb#.",
	".#rrrrrr#..#bbbbbb#.",
	".########..########.",
	"....................",
	"....................",
	".########..########.",
	".#yyyyyy#..#gggggg#.",
	".#yoooyy#..#gooogg#.",
	".#yoyyyy#..#gogggg#.",
	".#yoyyyy#..#gogggg#.",
	".#yyyyyy#..#gggggg#.",
	".#yyyyyy#..#gggggg#.",
	".########..########.",
	"....................",
};

static const char* table_tools[DIMSYMBOL] =		// a box for tools
{
	"....................",
	"......########......",
	".....#oooooooo#.....",
	".....#oo####oo#.....",
	".....#oo#..#oo#.....",
	"..################..",
	".#rrrrrrrrrrrrrrrr#.",
	".#rrrrrrrrrrrrrrrr#.",
	".#rrrrrrrrrrrrrrrr#.",
	".#######oooo#######.",
	".######ooyyoo######.",
	".#rrrr#ooyyoo#rrrr#.",
	".#rrrr##oooo##rrrr#.",
	".#rrrrr######rrrrr#.",
	".#rrrrrrrrrrrrrrrr#.",
	".#rrrrrrrrrrrrrrrr#.",
	".#rrrrrrrrrrrrrrrr#.",
	"..################..",
	"....................",
	"....................",
};

static const char* table_options[DIMSYMBOL] =		// sliders
{
	"....................",
	"...#####............",
	"...#yyy#............",
	".###yyy############.",
	".#y#yyy#oooooooooo#.",
	".###yyy############.",
	"...#yyy#....#####...",
	"...#####....#bbb#...",
	".############bbb###.",
	".#bbbbbbbbbb#bbb#o#.",
	".############bbb###.",
	"............#bbb#...",
	"......#####.#####...",
	"......#ggg#.........",
	".######ggg#########.",
	".#gggg#ggg#ooooooo#.",
	".######ggg#########.",
	"......#ggg#.........",
	"......#####.........",
	"....................",
};

static const char* table_versions[DIMSYMBOL] =		// a clock that goes back
{
	"....................",
	".........####.......",
	"......####oo####....",
	".....##oooooooo##...",
	"....##oooooooooo##..",
	"...##ooooo##ooooo##.",
	"...#oooooo##oooooo#.",
	"...#oooooo##oooooo#.",
	"..##oooooo##oooooo##",
	"..#ooooooo##ooooooo#",
	"..#ooooooo###oooooo#",
	".#####ooooo###oooo##",
	".#yyyyyooooo###ooo#.",
	".#yyyyyoooooo##ooo#.",
	".#yyyyooooooooooo##.",
	".#yyyyyooooooooo##..",
	".#yy#yyyooooooo##...",
	".#yy##yyy#oo####....",
	".#####yyyyyy#.......",
	".....###yyyy#.......",
};

static const char* table_check[DIMSYMBOL] =		// a page with a mark
{
	"....................",
	"..#############.....",
	"..#ooooooooooo#.....",
	"..#ooooooooooo#.....",
	"..#ooooooooooo#.....",
	"..#oo#######oo######",
	"..#ooooooooooo##ggg#",
	"..#ooooooooooo#gggg#",
	"..#oo#######o##gggg#",
	"..#oooooooooo#gggg##",
	"..#ooooooooo##gggg#.",
	"..#oo########gggg##.",
	"..#oooo#ggg##gggg#..",
	"..#oooo#gggggggg##..",
	"..#oo###gggggggg#...",
	"..#oooo##gggggg##...",
	"..#ooooo##ggggg#....",
	"..#oooooo##ggg##....",
	"..#############.....",
	"....................",
};

static const char* table_count[DIMSYMBOL] =		// a list
{
	"....................",
	".#######............",
	".#rrrrr############.",
	".#rrrrr##ooooooooo#.",
	".#rrrrr##ooooooooo#.",
	".#rrrrr############.",
	".#######............",
	".#######............",
	".#yyyyy############.",
	".#yyyyy##ooooooooo#.",
	".#yyyyy##ooooooooo#.",
	".#yyyyy############.",
	".#######............",
	".#######............",
	".#bbbbb############.",
	".#bbbbb##ooooooooo#.",
	".#bbbbb##ooooooooo#.",
	".#bbbbb############.",
	".#######............",
	"....................",
};

static const char* table_hub[DIMSYMBOL] =		// a sign with an arrow on its way into a door
{
	"....................",
	"..############......",
	"..#bbbbbbbbbb#......",
	"..#bb######bb#......",
	"..#b##oooo##b#......",
	"..#b#oooooo#b#......",
	"..#b#oooooo#b#......",
	"..#b#oooooo#b#......",
	"..#b#oooo#######....",
	"..#b#oooo#yyyyy##...",
	"..#b#oooo#yyyyyy##..",
	"..#b#oooo#yyyyyyy#..",
	"..#b#oooo#yyyyyy##..",
	"..#b#oooo#yyyyy##...",
	"..#b#oooo#######....",
	"..#b#oooooo#b#......",
	"..#b#oooooo#b#......",
	"..#b#oooooo#b#......",
	"..############......",
	"....................",
};

static const char* table_layers[DIMSYMBOL] =		// three sheets
{
	"....................",
	".....##############.",
	"....##oooooooooooo#.",
	"...##oooooooooooo##.",
	"..##oooooooooooo##..",
	".##oooooooooooo##...",
	".#oooooooooooo#####.",
	".##############yyy#.",
	"...##yyyyyyyyyyyy##.",
	"..##yyyyyyyyyyyy##..",
	".##yyyyyyyyyyyy##...",
	".#yyyyyyyyyyyy#####.",
	".##############bbb#.",
	"...##bbbbbbbbbbbb##.",
	"..##bbbbbbbbbbbb##..",
	".##bbbbbbbbbbbb##...",
	".#bbbbbbbbbbbb##....",
	".##############.....",
	"....................",
	"....................",
};

static const char* table_line[DIMSYMBOL] =		// blocks in a line
{
	"....................",
	".............#####..",
	".............#ooo#..",
	".............#ooo#..",
	"..........####ooo#..",
	"..........#bb#####..",
	"..........#bbb#.....",
	".......####bbb#.....",
	".......#bb#####.....",
	".......#bbb#........",
	"....####bbb#........",
	"....#bb#####........",
	"....#bbb#...........",
	".####bbb#...........",
	".#oo#####...........",
	".#ooo#..............",
	".#ooo#..............",
	".#####..............",
	"....................",
	"....................",
};

static const char* table_place[DIMSYMBOL] =		// a cross
{
	"........####........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	".......######.......",
	"########rrrr########",
	"#oooooo#rrrr#oooooo#",
	"#oooooo#rrrr#oooooo#",
	"########rrrr########",
	".......######.......",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........#oo#........",
	"........####........",
};

static const char* table_picture[DIMSYMBOL] =		// a picture of a level
{
	"....................",
	"....................",
	".##################.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".#oobbbbbbbbbbbboo#.",
	".#oobbbbbbbbyybboo#.",
	".#oobbbbbbbyyyyboo#.",
	".#oobbbbbbbyyyyboo#.",
	".#oobbbbbbbbyybboo#.",
	".#ooggbbbbbbbbbboo#.",
	".#ooggggbbbggggboo#.",
	".#ooggggggggggggoo#.",
	".#ooggggggggggggoo#.",
	".#ooggggggggggggoo#.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_pictureclear[DIMSYMBOL] =		// without its background
{
	"....................",
	"....................",
	".##################.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".#oowwoowwoowwoooo#.",
	".#oooowwoowwyywwoo#.",
	".#oooowwoowyyyywoo#.",
	".#oowwoowwoyyyyooo#.",
	".#oowwoowwooyyoooo#.",
	".#ooggwwoowwoowwoo#.",
	".#ooggggoowggggwoo#.",
	".#ooggggggggggggoo#.",
	".#ooggggggggggggoo#.",
	".#ooggggggggggggoo#.",
	".#oooooooooooooooo#.",
	".#oooooooooooooooo#.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_picturepart[DIMSYMBOL] =		// only an area
{
	"....................",
	".##..##..##..##..##.",
	".#................#.",
	"....................",
	"....############....",
	".#..#bbbbbbbbbb#..#.",
	".#..#bbbbbyyybb#..#.",
	"....#bbbbbyyybb#....",
	"....#bbbbbyyybb#....",
	".#..#bbbbbbbbbb#..#.",
	".#..#bbbbbbbbbb#..#.",
	"....#gggbbbbbbb#....",
	"....#gggggggggg#....",
	".#..#gggggggggg#..#.",
	".#..#gggggggggg#..#.",
	"....############....",
	"....................",
	".#................#.",
	".##..##..##..##..##.",
	"....................",
};

static const char* table_picturepartclear[DIMSYMBOL] =
{
	"....................",
	".##..##..##..##..##.",
	".#................#.",
	"....................",
	"....############....",
	".#..#woowwoowwo#..#.",
	".#..#owwooyyyow#..#.",
	"....#owwooyyyow#....",
	"....#woowwyyywo#....",
	".#..#woowwoowwo#..#.",
	".#..#owwoowwoow#..#.",
	"....#gggoowwoow#....",
	"....#gggggggggg#....",
	".#..#gggggggggg#..#.",
	".#..#gggggggggg#..#.",
	"....############....",
	"....................",
	".#................#.",
	".##..##..##..##..##.",
	"....................",
};

static const char* table_corner[DIMSYMBOL] =		// a small map in the corner
{
	"....................",
	"....................",
	".##################.",
	".#oooooooooooooooo#.",
	".#o##############o#.",
	".#o######obbbbbb#o#.",
	".#o######obbbyyb#o#.",
	".#o######obbbyyb#o#.",
	".#o######ogggbbb#o#.",
	".#o######ogggbbb#o#.",
	".#o######ooooooo#o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#oooooooooooooooo#.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_status[DIMSYMBOL] =		// a line at the bottom
{
	"....................",
	"....................",
	".##################.",
	".#oooooooooooooooo#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o##############o#.",
	".#o#yyyyyyyyyyyy#o#.",
	".#o#yy###y####yy#o#.",
	".#o#yyyyyyyyyyyy#o#.",
	".#o##############o#.",
	".#oooooooooooooooo#.",
	".##################.",
	"....................",
	"....................",
};

static const char* table_trace[DIMSYMBOL] =		// a way, and its end
{
	"....................",
	"....................",
	"....................",
	"....................",
	"....................",
	"....................",
	".........####.......",
	".........#yy#.......",
	"......####yy####....",
	"......#yy####yy#....",
	"......#yy#..#yy#....",
	"...#######..####....",
	"...#yy#......#######",
	"...#yy#......#rr#rr#",
	"#######......#rrrrr#",
	"#yy#.........##rrr##",
	"#yy#.........#rrrrr#",
	"####.........#rr#rr#",
	".............#######",
	"....................",
};

static const char* table_align[DIMSYMBOL] =		// two bars at a line
{
	"..####..............",
	"..#oo#..............",
	"..#oo#..............",
	"..#oo#############..",
	"..#oo#bbbbbbbbbbb#..",
	"..#oo#bbbbbbbbbbb#..",
	"..#oo#bbbbbbbbbbb#..",
	"..#oo#bbbbbbbbbbb#..",
	"..#oo#############..",
	"..#oo#..............",
	"..#oo#..............",
	"..#oo#########......",
	"..#oo#yyyyyyy#......",
	"..#oo#yyyyyyy#......",
	"..#oo#yyyyyyy#......",
	"..#oo#yyyyyyy#......",
	"..#oo#########......",
	"..#oo#..............",
	"..#oo#..............",
	"..####..............",
};

static const char* table_pick[DIMSYMBOL] =		// a pipette
{
	"..............####..",
	".............######.",
	"............#######.",
	"..........#########.",
	"..........########..",
	"...........######...",
	"..........#o####....",
	".........#ooo###....",
	"........#oooo##.....",
	".......#oooo#.......",
	"......#oooo#........",
	".....#rrro#.........",
	"....#rrrr#..........",
	"...#rrrr#...........",
	"...#rrr#............",
	"..##rr#.............",
	"..#r##..............",
	"..##................",
	"....................",
	"....................",
};

static const char* table_speed0[DIMSYMBOL] =
{
	"....................",
	"..###########..###..",
	"..#bbbbbbbbb#.##b#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb#.##b#..",
	"..###########..###..",
	"....................",
	"....###..#######....",
	"...##o#..#o#ooo#....",
	"...#oo#.##o###o#....",
	"...##o###o##ooo#....",
	"...##o##o###o###....",
	"...#ooo#o#.#ooo#....",
	"...#######.#####....",
	"....................",
	"....................",
};

static const char* table_speed1[DIMSYMBOL] =
{
	"....................",
	"..###########..###..",
	"..#bbbbbbbbb#.##b#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb#.##b#..",
	"..###########..###..",
	"....................",
	".....########.......",
	".....#o#o##o#.......",
	".....#o#o#oo#.......",
	".....##o###o#.......",
	".....#o#o##o##......",
	".....#o#o#ooo#......",
	".....#########......",
	"....................",
	"....................",
};

static const char* table_speed2[DIMSYMBOL] =
{
	"....................",
	"..###########..###..",
	"..#bbbbbbbbb#.##b#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb#.##b#..",
	"..###########..###..",
	"....................",
	".....#########......",
	".....#o#o#ooo#......",
	".....#o#o###o#......",
	".....##o##ooo#......",
	".....#o#o#o###......",
	".....#o#o#ooo#......",
	".....#########......",
	"....................",
	"....................",
};

static const char* table_speed3[DIMSYMBOL] =
{
	"....................",
	"..###########..###..",
	"..#bbbbbbbbb#.##b#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb#.##b#..",
	"..###########..###..",
	"....................",
	".....#########......",
	".....#o#o#ooo#......",
	".....#o#o###o#......",
	".....##o###oo#......",
	".....#o#o###o#......",
	".....#o#o#ooo#......",
	".....#########......",
	"....................",
	"....................",
};

static const char* table_speed4[DIMSYMBOL] =
{
	"....................",
	"..###########..###..",
	"..#bbbbbbbbb#.##b#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbb##bbb#..",
	"..#bbbbbbbbb###bb#..",
	"..#bbbbbbbbb#.##b#..",
	"..###########..###..",
	"....................",
	".....#########......",
	".....#o#o#o#o#......",
	".....#o#o#o#o#......",
	".....##o##ooo#......",
	".....#o#o###o#......",
	".....#o#o#.#o#......",
	".....#####.###......",
	"....................",
	"....................",
};

static const char* table_pencil[DIMSYMBOL] =
{
	"................#...",
	"..............##r#..",
	".............#rrrr#.",
	"............#rrrrrr#",
	"...........#orrrrr#.",
	"..........#yoorrrr#.",
	".........#yyyoorr#..",
	"........#yyyyyoo#...",
	".......#yyyyyyy#....",
	"......#yyyyyyy#.....",
	".....#yyyyyyy#......",
	"....#yyyyyyy#.......",
	"...#yyyyyyy#........",
	"...#oyyyyy#.........",
	"..#oooyyy#..........",
	"..#ooooy#...........",
	".###oo##............",
	".#####..............",
	"..##................",
	"....................",
};

static const char* table_alignleft[DIMSYMBOL] =
{
	"....................",
	".rr.................",
	".rr.................",
	".rr.##############..",
	".rr.#bbbbbbbbbbbb#..",
	".rr.#bbbbbbbbbbbb#..",
	".rr.#bbbbbbbbbbbb#..",
	".rr.#bbbbbbbbbbbb#..",
	".rr.##############..",
	".rr.................",
	".rr.................",
	".rr.#########.......",
	".rr.#yyyyyyy#.......",
	".rr.#yyyyyyy#.......",
	".rr.#yyyyyyy#.......",
	".rr.#yyyyyyy#.......",
	".rr.#########.......",
	".rr.................",
	".rr.................",
	"....................",
};

static const char* table_aligncenter[DIMSYMBOL] =
{
	"....................",
	".........rr.........",
	".........rr.........",
	"..################..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..#bbbbbbbbbbbbbb#..",
	"..################..",
	".........rr.........",
	".........rr.........",
	".....##########.....",
	".....#yyyyyyyy#.....",
	".....#yyyyyyyy#.....",
	".....#yyyyyyyy#.....",
	".....#yyyyyyyy#.....",
	".....##########.....",
	".........rr.........",
	".........rr.........",
	"....................",
};

static const char* table_alignright[DIMSYMBOL] =
{
	"....................",
	".................rr.",
	".................rr.",
	"..##############.rr.",
	"..#bbbbbbbbbbbb#.rr.",
	"..#bbbbbbbbbbbb#.rr.",
	"..#bbbbbbbbbbbb#.rr.",
	"..#bbbbbbbbbbbb#.rr.",
	"..##############.rr.",
	".................rr.",
	".................rr.",
	".......#########.rr.",
	".......#yyyyyyy#.rr.",
	".......#yyyyyyy#.rr.",
	".......#yyyyyyy#.rr.",
	".......#yyyyyyy#.rr.",
	".......#########.rr.",
	".................rr.",
	".................rr.",
	"....................",
};

static const char* table_aligntop[DIMSYMBOL] =
{
	"....................",
	".rrrrrrrrrrrrrrrrrr.",
	".rrrrrrrrrrrrrrrrrr.",
	"....................",
	"...######..######...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..######...",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...######...........",
	"....................",
	"....................",
};

static const char* table_alignmiddle[DIMSYMBOL] =
{
	"....................",
	"....................",
	"...######...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#..######...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	".rr#bbbb#rr#yyyy#rr.",
	".rr#bbbb#rr#yyyy#rr.",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..######...",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...######...........",
	"....................",
	"....................",
};

static const char* table_alignbottom[DIMSYMBOL] =
{
	"....................",
	"....................",
	"...######...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#...........",
	"...#bbbb#..######...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...#bbbb#..#yyyy#...",
	"...######..######...",
	"....................",
	".rrrrrrrrrrrrrrrrrr.",
	".rrrrrrrrrrrrrrrrrr.",
	"....................",
};

static const char* table_alignspreadx[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	".#####.######.#####.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#bbb#.#yyyy#.#bbb#.",
	".#####.######.#####.",
	"....................",
	"....................",
	"....................",
};

static const char* table_alignspready[DIMSYMBOL] =
{
	"....................",
	"...##############...",
	"...#bbbbbbbbbbbb#...",
	"...#bbbbbbbbbbbb#...",
	"...#bbbbbbbbbbbb#...",
	"...##############...",
	"....................",
	"...##############...",
	"...#yyyyyyyyyyyy#...",
	"...#yyyyyyyyyyyy#...",
	"...#yyyyyyyyyyyy#...",
	"...#yyyyyyyyyyyy#...",
	"...##############...",
	"....................",
	"...##############...",
	"...#bbbbbbbbbbbb#...",
	"...#bbbbbbbbbbbb#...",
	"...#bbbbbbbbbbbb#...",
	"...##############...",
	"....................",
};

static const char* table_video[DIMSYMBOL] =		// a piece of film
{
	"....................",
	"....................",
	"####################",
	"#oo#oo#oo##oo#oo#oo#",
	"#oo#oo#oo##oo#oo#oo#",
	"####################",
	"#bbbbbbbbbbbbbbbbbb#",
	"#bbbbbb##bbbbbbyybb#",
	"#bbbbbb#o##bbbbyybb#",
	"#bbbbbb#ooo##bbbbbb#",
	"#bbbbbb#ooooo#bbbbb#",
	"#gggbbb#ooo##bbbggg#",
	"#gggggg#o##gggggggg#",
	"#gggggg##gggggggggg#",
	"####################",
	"#oo#oo#oo##oo#oo#oo#",
	"#oo#oo#oo##oo#oo#oo#",
	"####################",
	"....................",
	"....................",
};

static const char* table_find[DIMSYMBOL] =			// a magnifying glass
{
	"....................",
	"......#####.........",
	"....##bbbbb##.......",
	"...#bboobbbbb#......",
	"..#bboobbbbbbb#.....",
	"..#boobbbbbbbb#.....",
	".#bbobbbbbbbbbb#....",
	".#bbbbbbbbbbbbb#....",
	".#bbbbbbbbbbbbb#....",
	".#bbbbbbbbbbbbb#....",
	".#bbbbbbbbbbbbb#....",
	"..#bbbbbbbbbbb#.....",
	"..#bbbbbbbbbbb##....",
	"...#bbbbbbbbb##y#...",
	"....##bbbbb####yy#..",
	"......#####..#yyyy#.",
	"..............#yyyy#",
	"...............#yyy#",
	"................###.",
	"....................",
};

static const char* table_findoff[DIMSYMBOL] =
{
	"....................",
	"....................",
	"....................",
	"....##........##....",
	"...#rr#......#rr#...",
	"...#rrr#....#rrr#...",
	"....#rrr#..#rrr#....",
	".....#rrr##rrr#.....",
	"......#rrrrrr#......",
	".......#rrrr#.......",
	".......#rrrr#.......",
	"......#rrrrrr#......",
	".....#rrr##rrr#.....",
	"....#rrr#..#rrr#....",
	"...#rrr#....#rrr#...",
	"...#rr#......#rr#...",
	"....##........##....",
	"....................",
	"....................",
	"....................",
};

static const char* table_alignsnap[DIMSYMBOL] =
{
	"....................",
	".##################.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".##################.",
	".#.....#yyyyy#....#.",
	".#.....#yyyyy#....#.",
	".#.....#yyyyy#....#.",
	".#.....#yyyyy#....#.",
	".#.....#yyyyy#....#.",
	".##################.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".#.....#.....#....#.",
	".##################.",
	"....................",
};

// Draws icons of the picture again, with another size: all of them in the same place.

typedef struct
{
	int		from;		// the icon
	double	zoom;
	int		x, y;		// x: how far from the middle
}
SizedIcon;

static void DrawSized(CSurface* pButton, int icon, const SizedIcon* pList, int nb)
{
	CSurface	cell(DIMBUTTONX, DIMBUTTONY);
	RECT		src, all = { 0, 0, DIMBUTTONX, DIMBUTTONY };
	int			i, x, from;
	DWORD*		pPixel = cell.GetRow(0);

	icon += 6;
	pButton->SetColorKey(RGB(0, 0, 255));
	cell.Clear();
	for ( i=0 ; i<nb ; i++ )
	{
		from = pList[i].from + 6;
		SetRect(&src, from % 6 * DIMBUTTONX, from / 6 * DIMBUTTONY, (from % 6 + 1) * DIMBUTTONX, (from / 6 + 1) * DIMBUTTONY);
		x = DIMBUTTONX/2 - (int)(DIMBUTTONX/2 * pList[i].zoom) + pList[i].x;
		cell.BltZoom(x, pList[i].y, pButton, src, pList[i].zoom, all, 256, NOPIXEL, FALSE);
	}
	for ( i=0 ; i<DIMBUTTONX*DIMBUTTONY ; i++ )  pPixel[i] = ((pPixel[i] >> 24) > 128) ? TRANSPARENT_PIXEL : pPixel[i] & 0xFFFFFF;
	pButton->BltFast(icon % 6 * DIMBUTTONX, icon / 6 * DIMBUTTONY, &cell, all, FALSE);
}

// Returns the picture that takes its place.

CSurface* DrawOwnIcons(CSurface* pButton)
{
	static const struct
	{
		int				icon;
		const char**	pTable;
		DWORD			color;		// of '#'
	}
	symbol[] =
	{
		{ IC_BT_NEWEST,	table_version,	0x000000 },
		{ IC_BT_UPDATE,	table_version,	0xFFFF00 },
		{ IC_BT_SHOW,	table_show,		0x000000 },
		{ IC_BT_HIDE,	table_hide,		0x000000 },
		{ IC_BT_FREECAM,	table_camera,	0x000000 },
		{ IC_BT_FLY,		table_fly,		0x000000 },
		{ IC_BT_GHOST,		table_ghost,	0x000000 },
		{ IC_BT_AIRJUMP,	table_airjump,	0x000000 },
		{ IC_BT_MOONJUMP,	table_moon,		0x000000 },
		{ IC_BT_LUNGS,		table_lungs,	0x000000 },
		{ IC_BT_REVIVE,		table_revive,	0x000000 },
		{ IC_BT_BRING,		table_bring,	0x000000 },
		{ IC_BT_IDLE,		table_idle,		0x000000 },
		{ IC_BT_UNDO,		table_undo,		0x000000 },
		{ IC_BT_REDO,		table_redo,		0x000000 },
		{ IC_BT_SAFECOPTER,	table_copter,	0x000000 },
		{ IC_BT_RECORD,		table_record,	0x000000 },
		{ IC_BT_STATS,		table_stats,	0x000000 },
		{ IC_BT_RECPLAY,	table_recplay,	0x000000 },
		{ IC_BT_RECPAUSE,	table_recpause,	0x000000 },
		{ IC_BT_LEVELBACK,	table_levelback,	0x000000 },
		{ IC_BT_LEVELNEXT,	table_levelnext,	0x000000 },
		{ IC_BT_RACE,		table_race,		0x000000 },
		{ IC_BT_KEYCAP,		table_key,		0x000000 },
		{ IC_BT_KEYBOARD,	table_keyboard,	0x000000 },
		{ IC_BT_PAD,		table_pad,		0x000000 },
		{ IC_BT_AREA,	table_buildarea,	0x000000 },
		{ IC_BT_PIECES,	table_buildpieces,	0x000000 },
		{ IC_BT_MAP,	table_buildmap,	0x000000 },
		{ IC_BT_TESTHERE,	table_buildhere,	0x000000 },
		{ IC_BT_COPY,	table_buildcopy,	0x000000 },
		{ IC_BT_STACK,	table_stack,	0x000000 },
		{ IC_BT_GRID64,	table_grid64,	0x000000 },
		{ IC_BT_GRID32,	table_grid32,	0x000000 },
		{ IC_BT_GRID16,	table_grid16,	0x000000 },
		{ IC_BT_GRID8,	table_grid8,	0x000000 },
		{ IC_BT_FREE,	table_free,		0x000000 },
		{ IC_BT_PENCIL,	table_pencil,	0x000000 },
		{ IC_BT_TURN,	table_buildturn,	0x000000 },
		{ IC_BT_TOUR,	table_tour,		0x000000 },
		{ IC_BT_AI,		table_ai,		0x000000 },
		{ IC_BT_FILL,	table_fill,		0x000000 },
		{ IC_BT_UNLOCK,	table_unlock,	0x000000 },
		{ IC_BT_LOCK,	table_lock,		0x000000 },
		{ IC_BT_LOOKS,	table_looks,	0x000000 },
		{ IC_BT_PICK,	table_pick,		0x000000 },
		{ IC_BT_TOOLS,	table_tools,	0x000000 },
		{ IC_BT_OPTIONS,	table_options,	0x000000 },
		{ IC_BT_VERSIONS,	table_versions,	0x000000 },
		{ IC_BT_CHECK,	table_check,	0x000000 },
		{ IC_BT_COUNT,	table_count,	0x000000 },
		{ IC_BT_LAYERS,	table_layers,	0x000000 },
		{ IC_BT_HUB,	table_hub,		0x000000 },
		{ IC_BT_LINE,	table_line,	0x000000 },
		{ IC_BT_PLACE,	table_place,	0x000000 },
		{ IC_BT_PICTURE,	table_picture,	0x000000 },
		{ IC_BT_PICTURECLEAR,		table_pictureclear,	0x000000 },
		{ IC_BT_PICTUREPART,		table_picturepart,	0x000000 },
		{ IC_BT_PICTUREPARTCLEAR,	table_picturepartclear,	0x000000 },
		{ IC_BT_VIDEO,	table_video,	0x000000 },
		{ IC_BT_CORNER,	table_corner,	0x000000 },
		{ IC_BT_FIND,	table_find,		0x000000 },
		{ IC_BT_FINDOFF,	table_findoff,	0x000000 },
		{ IC_BT_STATUS,	table_status,	0x000000 },
		{ IC_BT_TRACE,	table_trace,	0x000000 },
		{ IC_BT_ALIGN,	table_align,	0x000000 },
		{ IC_BT_ALIGNLEFT,		table_alignleft,	0x000000 },
		{ IC_BT_ALIGNCENTER,	table_aligncenter,	0x000000 },
		{ IC_BT_ALIGNRIGHT,		table_alignright,	0x000000 },
		{ IC_BT_ALIGNTOP,		table_aligntop,		0x000000 },
		{ IC_BT_ALIGNMIDDLE,	table_alignmiddle,	0x000000 },
		{ IC_BT_ALIGNBOTTOM,	table_alignbottom,	0x000000 },
		{ IC_BT_ALIGNSPREADX,	table_alignspreadx,	0x000000 },
		{ IC_BT_ALIGNSPREADY,	table_alignspready,	0x000000 },
		{ IC_BT_ALIGNGRID,		table_alignsnap,	0x000000 },
		{ IC_BT_SPEED0,	table_speed0,	0x000000 },
		{ IC_BT_SPEED1,	table_speed1,	0x000000 },
		{ IC_BT_SPEED2,	table_speed2,	0x000000 },
		{ IC_BT_SPEED3,	table_speed3,	0x000000 },
		{ IC_BT_SPEED4,	table_speed4,	0x000000 },
		{ IC_BT_FOLDER,	table_folder,	0x000000 },
		{ IC_BT_OPEN,	table_open,		0x000000 },
		{ IC_BT_FILES,	table_files,	0x000000 },
		{ IC_BT_DISCORD,	table_discord,	0x5865F2 },
		{ IC_BT_CUT,	table_buildcut,	0x000000 },
		{ IC_BT_MIRROR,	table_buildmirror,	0x000000 },
		{ IC_BT_FAST,		table_fast,		0x000000 },
		{ IC_BT_WATERWALK,	table_waterwalk,	0x000000 },
		{ IC_BT_STEADY,		table_steady,	0x000000 },
		{ IC_BT_DISCO,		table_disco,	0x000000 },
	};
	static const SizedIcon sized[] =
	{
		{ IC_BT_BLUPI, 0.5, 0, 14 },
		{ IC_BT_BLUPI, 1.4, 0, -8 },
		{ IC_BT_BLUPI1, 0.6, -9, 5 }, // for all players: three of them
		{ IC_BT_BLUPI2, 0.6, 9, 5 },
		{ IC_BT_BLUPI, 0.6, 0, 12 },
		{ IC_BT_BLUPI1, 0.75, 7, 4 }, // co-op: two of them
		{ IC_BT_BLUPI, 0.75, -7, 4 },
		{ IC_BT_BLUPI, 0.75, -8, 4 }, // a battle: one with a bomb
		{ IC_BT_PERSO, 0.75, 8, 6 },
		{ IC_BT_BLUPI1, 0.6, 0, 14 }, // one on the head of the other
		{ IC_BT_BLUPI, 0.6, 0, -1 },
	};
	CSurface*	pOld = pButton;
	int		i, x, y, icon;
	char	c;
	RECT	rect;
	DWORD*	pRow;

	if ( pButton == NULL || pButton->GetDx() != 6 * DIMBUTTONX || pButton->GetDy() < ((IC_BT_HIDE+6) / 6 + 1) * DIMBUTTONY )  return pButton;

	pButton = new CSurface(6 * DIMBUTTONX, max(pOld->GetDy(), ((IC_BT_MAX-1+6) / 6 + 1) * DIMBUTTONY));
	pButton->Fill(TRANSPARENT_PIXEL);
	SetRect(&rect, 0, 0, pOld->GetDx(), pOld->GetDy());
	pButton->BltFast(0, 0, pOld, rect, FALSE);
	delete pOld;

	for ( i=0 ; i<sizeof(symbol)/sizeof(symbol[0]) ; i++ )
	{
		icon = symbol[i].icon + 6;
		SetRect(&rect, icon % 6 * DIMBUTTONX, icon / 6 * DIMBUTTONY, (icon % 6 + 1) * DIMBUTTONX, (icon / 6 + 1) * DIMBUTTONY);
		for ( y=0 ; y<DIMBUTTONY ; y++ )
		{
			pRow = pButton->GetRow(rect.top + y) + rect.left;
			for ( x=0 ; x<DIMBUTTONX ; x++ )  pRow[x] = TRANSPARENT_PIXEL;
		}
		for ( y=0 ; y<DIMSYMBOL ; y++ )
		{
			pRow = pButton->GetRow(rect.top + (DIMBUTTONY-DIMSYMBOL)/2 + y) + rect.left + (DIMBUTTONX-DIMSYMBOL)/2;
			for ( x=0 ; x<DIMSYMBOL ; x++ )
			{
				c = symbol[i].pTable[y][x];
				if ( c == '#' )  pRow[x] = symbol[i].color;
				if ( c == 'o' )  pRow[x] = 0xFFFFFF;
				if ( c == 'w' )  pRow[x] = 0xB8B8B8;
				if ( c == 'r' )  pRow[x] = 0xFF0000;
				if ( c == 'y' )  pRow[x] = 0xFFDC30;
				if ( c == 'b' )  pRow[x] = 0x60B0FF;
				if ( c == 'g' )  pRow[x] = 0x58C838;
			}
		}
	}
	DrawSized(pButton, IC_BT_BLUPITINY, &sized[0], 1);
	DrawSized(pButton, IC_BT_BLUPIGIANT, &sized[1], 1);
	DrawSized(pButton, IC_BT_FORALL, &sized[2], 3);
	DrawSized(pButton, IC_BT_TOGETHER, &sized[5], 2);
	DrawSized(pButton, IC_BT_BATTLE, &sized[7], 2);
	DrawSized(pButton, IC_BT_HEADS, &sized[9], 2);
	return pButton;
}
