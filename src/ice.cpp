// Ice.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include "custom.h"
#include "ice.h"

#define NOTHING			0x0000FF	// transparent, like in all pictures

#define DIMTILE			(2*DIMICE)	// after so many pixels, the pattern begins again
#define NBFACET			13			// the ice has flat parts that lie in different directions
#define ROUND			13.0		// so far from the outside, it is not round any more
#define CLEARMOST		92			// of 255: how much one sees through it where it is clear
#define PI2				6.283185307

typedef struct
{
	double	x, y;
}
Vector;

static Vector	g_slope[DIMTILE][DIMTILE];	// how the surface lies, without the edges
static double	g_haze[DIMTILE][DIMTILE];	// where it is less clear
static double	g_gloss[DIMTILE][DIMTILE];	// a reflection, as on glass
static double	g_ridge[DIMTILE][DIMTILE];	// where two of its flat parts meet
static BOOL		g_bReady = FALSE;

static double Near(double way)				// the shorter one of the two ways around
{
	way = fmod(way, DIMTILE);
	if ( way < -DIMICE )  way += DIMTILE;
	if ( way > DIMICE )   way -= DIMTILE;
	return way;
}

static double Limit(double value)			// from 0 to 1
{
	return (value < 0) ? 0 : (value > 1) ? 1 : value;
}

// Waves that go on without a gap from one tile to the next.

static double Wave(double x, double y, int nx, int ny, double begin)
{
	return sin((x*nx + y*ny) * PI2 / DIMTILE + begin);
}

static void MakePattern()
{
	static const double	table[NBFACET][4] =		// place, slope
	{
		{  12,  20, -0.23, -0.11 }, {  54,   8,  0.14, -0.20 }, {  90,  24, -0.08,  0.22 }, { 120,   4,  0.20,  0.05 },
		{  36,  42,  0.08,  0.23 }, {  70,  52, -0.24,  0.03 }, { 108,  58,  0.11, -0.22 }, {   8,  66,  0.23,  0.04 },
		{  42,  84, -0.12, -0.20 }, {  80,  92,  0.22,  0.09 }, { 116,  98, -0.20, -0.08 }, {  20, 110,  0.04,  0.22 },
		{  60, 118, -0.18,  0.14 },
	};
	double	dx, dy, part, sum, sx, sy, first, second;
	int		x, y, i;

	for ( y=0 ; y<DIMTILE ; y++ )
	{
		for ( x=0 ; x<DIMTILE ; x++ )
		{
			sum = sx = sy = 0;
			first = second = 100000;
			for ( i=0 ; i<NBFACET ; i++ )
			{
				dx = Near(x - table[i][0] + 3*Wave(x, y, 1, 2, i));		// their borders are not straight
				dy = Near(y - table[i][1] + 3*Wave(x, y, 2, -1, i*2));
				part = dx*0.55 + dy*0.83;							// they are longer in one direction
				dx -= part*0.55*0.42;
				dy -= part*0.83*0.42;
				part = dx*dx + dy*dy;
				if ( part < first )        second = first, first = part;
				else if ( part < second )  second = part;
				part = exp(-part / 40);
				sum += part;
				sx  += part * table[i][2];
				sy  += part * table[i][3];
			}
			if ( sum > 0 )  sx /= sum, sy /= sum;
			sx += 0.05*Wave(x, y, 3, 1, 0.4) + 0.04*Wave(x, y, -2, 5, 2.0);
			sy += 0.05*Wave(x, y, 1, 4, 1.1) + 0.04*Wave(x, y, 5, 2, 0.2);
			g_slope[y][x].x = sx;
			g_slope[y][x].y = sy;
			dx = x + 4*Wave(x, y, 1, -2, 0);
			g_gloss[y][x] = (pow(0.5 + 0.5*Wave(dx, y, 1, 1, 0.2), 26) + 0.7*pow(0.5 + 0.5*Wave(dx, y, 1, 1, 1.35), 90)) * Limit(0.42 + 0.75*Wave(x, y, 1, -1, 2.2));
			g_ridge[y][x] = pow(1 - Limit((sqrt(second)-sqrt(first)) / 5), 2);
			g_haze[y][x] = Limit(0.5 + 0.28*Wave(x, y, 1, 1, 0.7) + 0.22*Wave(x, y, 2, -1, 2.6) + 0.18*Wave(x, y, -1, 3, 4.0));
		}
	}
	g_bReady = TRUE;
}

// Everything here asks for places that are a multiple of half a pixel.

static double	g_edge[3][2*DIMTILE];		// above, at a side, below

enum { EDGE_ABOVE, EDGE_SIDE, EDGE_BELOW };

static double GetEdge(int side, double place)
{
	return g_edge[side][(int)(2*place) & 2*DIMTILE-1];
}

// The outside isn't straight. Below, it has melted and frozen again.

static double EdgeAbove(double x)
{
	return 1.1 + 0.7*Wave(x, 0, 2, 0, 0.3) + 0.5*Wave(x, 0, 5, 0, 1.0);
}

static double EdgeSide(double y)
{
	return 1.6 + 0.9*Wave(y, 0, 2, 0, 1.7) + 0.7*Wave(y, 0, 5, 0, 0.5);
}

static double EdgeBelow(double x)
{
	double	drop = pow(0.5 + 0.5*Wave(x, 0, 5, 0, 0.9), 2.2)*0.75 + pow(0.5 + 0.5*Wave(x, 0, 3, 0, 2.4), 3)*0.5;

	return 1 + 7.5*(1 - Limit(drop));
}

// How far it is from this place to the outside. A negative one is outside.

static double GetDepth(double x, double y, int shape, int high, int atX, int atY)
{
	double	n = 1000, e = 1000, s = 1000, w = 1000, depth, dx, dy, edge;
	double	side[4][2];
	int		i;

	if ( !(shape & ICESHAPE_N) )  n = y - GetEdge(EDGE_ABOVE, x+atX);
	if ( !(shape & ICESHAPE_S) )  s = high - y - GetEdge(EDGE_BELOW, x+atX);
	if ( !(shape & ICESHAPE_W) )  w = x - GetEdge(EDGE_SIDE, y+atY);
	if ( !(shape & ICESHAPE_E) )  e = DIMICE - x - GetEdge(EDGE_SIDE, y+atY+40);
	depth = min(min(n, s), min(w, e));

	side[0][0] = n; side[0][1] = e;
	side[1][0] = e; side[1][1] = s;
	side[2][0] = s; side[2][1] = w;
	side[3][0] = w; side[3][1] = n;
	for ( i=0 ; i<4 ; i++ )				// round corners
	{
		if ( side[i][0] < ROUND && side[i][1] < ROUND )
		{
			depth = min(depth, ROUND - sqrt((ROUND-side[i][0])*(ROUND-side[i][0]) + (ROUND-side[i][1])*(ROUND-side[i][1])));
		}
	}
	for ( i=0 ; i<4 ; i++ )				// the ice goes around a corner that is free
	{
		static const int	free_[4] = { ICESHAPE_NE, ICESHAPE_SE, ICESHAPE_SW, ICESHAPE_NW };
		static const int	near_[4] = { ICESHAPE_N|ICESHAPE_E, ICESHAPE_S|ICESHAPE_E, ICESHAPE_S|ICESHAPE_W, ICESHAPE_N|ICESHAPE_W };

		if ( (shape & free_[i]) || (shape & near_[i]) != near_[i] )  continue;
		dx = max((i < 2) ? DIMICE - x : x, 0.0);
		dy = max((i == 0 || i == 3) ? y : high - y, 0.0);
		edge = ((i == 0 || i == 3) ? GetEdge(EDGE_ABOVE, atX + (i < 2 ? DIMICE : 0)) : GetEdge(EDGE_BELOW, atX + (i < 2 ? DIMICE : 0))) * dy;
		edge += GetEdge(EDGE_SIDE, atY + (i == 0 || i == 3 ? 0 : high) + (i < 2 ? 40 : 0)) * dx;
		if ( dx+dy > 0 )  edge /= dx+dy;
		depth = min(depth, sqrt(dx*dx + dy*dy) - edge);
	}
	return depth;
}

// From the dark side to a reflection.

static void GetColor(double light, double* pColor)
{
	static const double	table[6][4] =
	{
		{ 0.00,  20,  62, 118 },
		{ 0.30,  54, 124, 190 },
		{ 0.52, 112, 184, 232 },
		{ 0.72, 166, 220, 248 },
		{ 0.90, 220, 244, 255 },
		{ 1.00, 255, 255, 255 },
	};
	double	part;
	int		i, j;

	light = Limit(light);
	for ( i=0 ; i<4 && light > table[i+1][0] ; i++ );
	part = (light - table[i][0]) / (table[i+1][0] - table[i][0]);
	for ( j=0 ; j<3 ; j++ )  pColor[j] = table[i][1+j]*(1-part) + table[i+1][1+j]*part;
}

// A crack in the ice: how much light it has at this place.

static double GetLine(double x, double y, double ax, double ay, double bx, double by, double width)
{
	double	dx = bx-ax, dy = by-ay, part = Limit(((x-ax)*dx + (y-ay)*dy) / (dx*dx + dy*dy)), way;

	way = sqrt((x-ax-part*dx)*(x-ax-part*dx) + (y-ay-part*dy)*(y-ay-part*dy));
	return Limit(width*(1 - 0.7*part) + 0.5 - way) * (1 - 0.5*part);
}

static double GetInside(double x, double y, int kind, int high)
{
	static const double	crack[8][4] =
	{
		{ 26, 25, 13, 15 }, { 26, 25, 24, 40 }, { 26, 25, 43, 20 }, { 24, 40, 14, 50 },
		{ 24, 40, 33, 53 }, { 43, 20, 53, 27 }, { 43, 20, 47, 11 }, { 24, 40, 40, 43 },
	};
	static const double	air[8][3] =
	{
		{ 20, 44, 3.4 }, { 28, 36, 2.2 }, { 25, 50, 1.8 }, { 38, 25, 3.0 }, { 44, 33, 1.9 }, { 34, 16, 2.0 }, { 46, 47, 2.6 }, { 15, 28, 1.7 },
	};
	double	light = 0, dx, dy, way;
	int		i;

	if ( kind == 1 )
	{
		for ( i=0 ; i<8 ; i++ )
		{
			light = max(light, 0.30*GetLine(x, y, crack[i][0], crack[i][1], crack[i][2], crack[i][3], 1.3));
			if ( light == 0 )  light = -0.12*GetLine(x-1.2, y-1.4, crack[i][0], crack[i][1], crack[i][2], crack[i][3], 1.3);
		}
	}
	if ( kind == 2 )
	{
		for ( i=0 ; i<8 ; i++ )
		{
			dx  = (x-air[i][0]) / air[i][2];
			dy  = (y-air[i][1]) / air[i][2];
			way = sqrt(dx*dx + dy*dy);
			if ( way > 1.25 )  continue;
			light += (0.10 - 0.16*(dx+dy)) * Limit((1.25-way)*3);								// light from the left and from above, ...
			light += 0.50 * Limit(1 - 2.4*sqrt((dx+0.4)*(dx+0.4) + (dy+0.45)*(dy+0.45)));	// ...a small reflection there
			light += 0.22 * Limit(1 - 2.0*sqrt((dx-0.45)*(dx-0.45) + (dy-0.5)*(dy-0.5)));	// and it comes through on the other side
		}
	}
	return light;
}

void IceMake(DWORD* pPixel, int kind, int shape)
{
	int		high = (kind == NBICE-1) ? DIMICE/2 : DIMICE;	// the last one is thin
	int		atX = (shape & ICESHAPE_ODDX) ? DIMICE : 0, atY = (shape & ICESHAPE_ODDY) ? DIMICE : 0;
	int		x, y;
	double	depth, dx, dy, way, part, sx, sy, nz, light, shine, haze, color[3];

	if ( !g_bReady )
	{
		MakePattern();
		for ( x=0 ; x<2*DIMTILE ; x++ )
		{
			g_edge[EDGE_ABOVE][x] = EdgeAbove(x*0.5);
			g_edge[EDGE_SIDE][x]  = EdgeSide(x*0.5);
			g_edge[EDGE_BELOW][x] = EdgeBelow(x*0.5);
		}
	}
	if ( high != DIMICE )  shape &= ICESHAPE_E | ICESHAPE_W;
	for ( y=0 ; y<DIMICE ; y++ )
	{
		for ( x=0 ; x<DIMICE ; x++ )
		{
			*pPixel++ = NOTHING;
			if ( y >= high )  continue;
			depth = GetDepth(x+0.5, y+0.5, shape, high, atX, atY);
			if ( depth < 0 )  continue;
			sx = g_slope[atY+y][atX+x].x;
			sy = g_slope[atY+y][atX+x].y;
			haze = g_haze[atY+y][atX+x];
			if ( depth < ROUND )
			{
				dx  = GetDepth(x+1.0, y+0.5, shape, high, atX, atY) - GetDepth(x, y+0.5, shape, high, atX, atY);
				dy  = GetDepth(x+0.5, y+1.0, shape, high, atX, atY) - GetDepth(x+0.5, y, shape, high, atX, atY);
				way = sqrt(dx*dx + dy*dy);
				if ( way > 0 )  dx /= way, dy /= way;
				part = 1 - depth/ROUND;
				way  = min(part / sqrt(1 - part*part + 0.02), 2.6);
				sx   = sx*(1-part*0.6) + dx*way*0.9;
				sy   = sy*(1-part*0.6) + dy*way*0.9;
			}
			nz    = 1 / sqrt(sx*sx + sy*sy + 1);								// the surface lies in the direction (-sx, -sy, 1)
			light = (0.46*sx + 0.58*sy + 0.67) * nz;							// the light comes from the left and from above
			shine = pow(Limit((0.25*sx + 0.32*sy + 0.914) * nz), 60);
			light = 0.02 + 0.72*light + 0.13*haze - 0.05 + 0.10*g_ridge[atY+y][atX+x]*haze + GetInside(x+0.5, y+0.5, kind, high) + 0.14*shine + 0.24*g_gloss[atY+y][atX+x]*Limit(depth/ROUND);
			if ( depth < 1.2 )  light *= 0.72;									// like around everything in the game
			GetColor(light, color);
			pPixel[-1] = (int)color[0]<<16 | (int)color[1]<<8 | (int)color[2];
			if ( pPixel[-1] == NOTHING )  pPixel[-1] += 0x000100;
			pPixel[-1] |= (DWORD)(CLEARMOST * Limit(depth/ROUND) * (1-0.55*haze) * (1-Limit((light-0.62)*2.6)))<<24;	// not at its edge, and not where it shines
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// One picture takes up to half a millisecond. With many new ones at the same time, the game would stop for a moment. So a
// thread makes them all when the game starts. It only takes a fifth of a second, because many shapes look the same.

#define NBPIXEL			(DIMICE*DIMICE)

enum { PICTURE_NONE, PICTURE_BUSY, PICTURE_READY };

static DWORD*			g_pPicture = NULL;		// NBPIXEL for each one
static short			g_place[NBICE][NBICESHAPE];
static volatile LONG	g_state[NBICE*NBICESHAPE];
static int				g_nbPicture = 0;

// A free corner is only seen if there is ice at both of its sides, and the thin ice has no corners.

int IceSimplify(int kind, int shape)
{
	shape &= NBICESHAPE-1;
	if ( kind == NBICE-1 )  return shape & (ICESHAPE_E | ICESHAPE_W | ICESHAPE_ODDX | ICESHAPE_ODDY);
	if ( (shape & (ICESHAPE_N|ICESHAPE_E)) != (ICESHAPE_N|ICESHAPE_E) )  shape &= ~ICESHAPE_NE;
	if ( (shape & (ICESHAPE_S|ICESHAPE_E)) != (ICESHAPE_S|ICESHAPE_E) )  shape &= ~ICESHAPE_SE;
	if ( (shape & (ICESHAPE_S|ICESHAPE_W)) != (ICESHAPE_S|ICESHAPE_W) )  shape &= ~ICESHAPE_SW;
	if ( (shape & (ICESHAPE_N|ICESHAPE_W)) != (ICESHAPE_N|ICESHAPE_W) )  shape &= ~ICESHAPE_NW;
	return shape;
}

// Makes this one, unless somebody else is doing it.

static void MakePicture(int kind, int shape)
{
	int		place = g_place[kind][shape];

	if ( InterlockedCompareExchange(&g_state[place], PICTURE_BUSY, PICTURE_NONE) != PICTURE_NONE )  return;
	IceMake(g_pPicture + place*NBPIXEL, kind, shape);
	InterlockedExchange(&g_state[place], PICTURE_READY);
}

static DWORD WINAPI AheadThread(LPVOID)
{
	int		kind, shape;

	for ( kind=0 ; kind<NBICE ; kind++ )
	{
		for ( shape=0 ; shape<NBICESHAPE ; shape++ )
		{
			if ( IceSimplify(kind, shape) == shape )  MakePicture(kind, shape);
		}
	}
	return 0;
}

void IceAhead()
{
	static DWORD	first[NBPIXEL];
	HANDLE	hThread;
	DWORD	id;
	int		kind, shape;

	if ( g_pPicture != NULL )  return;
	IceMake(first, 0, 0);		// the pattern must be there before
	for ( kind=0 ; kind<NBICE ; kind++ )
	{
		for ( shape=0 ; shape<NBICESHAPE ; shape++ )
		{
			if ( IceSimplify(kind, shape) == shape )  g_place[kind][shape] = g_nbPicture++;
		}
	}
	g_pPicture = (DWORD*)malloc(g_nbPicture*NBPIXEL*sizeof(DWORD));
	if ( g_pPicture == NULL )
	{
		g_nbPicture = 0;
		return;
	}
	hThread = CreateThread(NULL, 0, AheadThread, NULL, 0, &id);
	if ( hThread == NULL )  return;		// they are made when they are needed
	SetThreadPriority(hThread, THREAD_PRIORITY_BELOW_NORMAL);
	CloseHandle(hThread);
}

const DWORD* IceGet(int kind, int shape)
{
	int		place;

	if ( g_pPicture == NULL )  return NULL;
	shape = IceSimplify(kind, shape);
	place = g_place[kind][shape];
	MakePicture(kind, shape);
	return (g_state[place] == PICTURE_READY) ? g_pPicture + place*NBPIXEL : NULL;
}
