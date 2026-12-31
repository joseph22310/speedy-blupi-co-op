// HubSign.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unordered_map>
#include "colors.h"
#include "def.h"
#include "hub.h"
#include "paint.h"
#include "pixmap.h"
#include "recolor.h"
#include "surface.h"

// Not in the original, see hub.h: the signs of the doors. They are made of those of the games.
//
// - a door with a number is the blue sign of the first level, with other digits. These come from the signs 1 to 8
// - one with a picture is the golden sign that has nothing on it, with a small copy of the picture
// - if what is behind it is done, it is the dark sign of the games, in the same color
// - if it isn't open yet, it is dark and has a padlock

#define NOTHING			0x0000FF	// transparent, like in all pictures
#define DIMSIGN			64
#define SIGNLEVEL		174			// 1. The next ones are 2 to 8
#define NBSIGNLEVEL		8
#define SIGNWORLD		415
#define SIGNDONE		420
#define PLATELEFT		15			// of the blue sign
#define PLATERIGHT		49
#define PLATETOP		11
#define PLATEBOTTOM		38
#define DIGITMIDDLE		24
#define DIGITWIDTH		32			// so much room is there for all of them
#define DIGITGAP		2
#define PICTURELEFT		19			// on the golden sign
#define PICTURETOP		11
#define PICTUREDIM		26
#define DONEBELOW		11			// the dark sign is so much lower
#define FINE			4			// a pixel of a digit is made of so many parts, in both directions

struct HubSign
{
	int		number;			// 0: it has a picture
	int		channel;
	int		icon;
	DWORD	paint;
	int		state;
	DWORD	serial;
	DWORD	time;
};

struct Digit
{
	BYTE	mask[DIMSIGN][DIMSIGN];
	RECT	rect;			// this part of it
};

static HubSign	g_sign[NBHUBSIGN];
static int		g_nbSign = 0;
static DWORD	g_serial = 0;
static DWORD	g_time = 0;
static std::unordered_map<DWORD64, int>	g_place;		// where each one is

BOOL HubSignIs(int icon)
{
	return icon >= ICON_HUBSIGN && icon < ICON_HUBSIGN+NBHUBSIGN;
}

DWORD HubSignGetSerial(int icon)
{
	return HubSignIs(icon) ? g_sign[icon-ICON_HUBSIGN].serial : 0;
}

static DWORD64 GetKey(const HubSign* pSign)
{
	DWORD64	key = (DWORD64)pSign->paint;

	if ( pSign->number != 0 )  key = (DWORD64)1<<59 | pSign->number;
	else                       key |= (DWORD64)(pSign->icon & 0x7FFF)<<32 | (DWORD64)(pSign->channel & 0xFF)<<47;
	return key | (DWORD64)pSign->state<<60;
}

// The oldest one goes if there is no more place.

static int Keep(const HubSign* pSign)
{
	DWORD64	key = GetKey(pSign);
	std::unordered_map<DWORD64, int>::iterator	it = g_place.find(key);
	int		i, best = 0;

	if ( it != g_place.end() )
	{
		g_sign[it->second].time = ++g_time;
		return ICON_HUBSIGN+it->second;
	}
	if ( g_nbSign < NBHUBSIGN )  best = g_nbSign++;
	else
	{
		for ( i=1 ; i<NBHUBSIGN ; i++ )  if ( g_sign[i].time < g_sign[best].time )  best = i;
		g_place.erase(GetKey(&g_sign[best]));
	}
	g_sign[best] = *pSign;
	g_sign[best].serial = ++g_serial;
	g_sign[best].time   = ++g_time;
	g_place[key] = best;
	return ICON_HUBSIGN+best;
}

int HubFindSign(const HubDoor* pDoor, DWORD paint)
{
	HubSign	sign;

	if ( pDoor->bBack )  return ICON_HUBBACK;
	ZeroMemory(&sign, sizeof(sign));
	sign.state = (pDoor->state & HUB_SHUT) ? HUB_SHUT : (pDoor->state & HUB_DONE);
	if ( pDoor->channel == NOPICTURE )  sign.number = max(pDoor->number, 1);
	else
	{
		sign.channel = pDoor->channel;
		sign.icon    = pDoor->icon;
		sign.paint   = (paint & PAINT_ON) ? paint & (PAINT_ON|0xFFFFFF) : 0;
		if ( sign.paint != 0 && sign.channel >= CHBLUPI1 && sign.channel <= CHBLUPI3 )  sign.channel = CHBLUPI;	// see ObjectGetChannel
	}
	return Keep(&sign);
}

int HubGetIcon(const MoveObject* pObject)
{
	HubDoor	door;

	HubGetDoor(pObject, &door);
	return HubFindSign(&door, ObjectGetPaint(pObject));
}

/////////////////////////////////////////////////////////////////////////////
// The picture

static DWORD Mix(DWORD a, DWORD b, int part)		// 0: a, 255: b
{
	DWORD	pixel = 0;
	int		c;

	for ( c=0 ; c<24 ; c+=8 )  pixel |= ((a>>c & 0xFF)*(255-part)+(b>>c & 0xFF)*part+127)/255 << c;
	return (pixel == NOTHING) ? NOTHING-1 : pixel;
}

// How much of a red digit is there on the blue sign? Its edges are soft. 0: nothing, 255: only the digit

static int GetRed(DWORD pixel)
{
	int		red;

	if ( pixel == NOTHING )  return 0;
	red = (int)(pixel>>16 & 0xFF)-(int)(pixel>>8 & 0xFF)*3/5;
	return (red < 24) ? 0 : min(red, 255);
}

static void FindRect(Digit* pDigit)
{
	int		x, y;

	pDigit->rect = RECT(DIMSIGN, DIMSIGN, 0, 0);
	for ( y=0 ; y<DIMSIGN ; y++ )
	{
		for ( x=0 ; x<DIMSIGN ; x++ )
		{
			if ( !pDigit->mask[y][x] )  continue;
			pDigit->rect.left   = min(pDigit->rect.left, x);
			pDigit->rect.top    = min(pDigit->rect.top, y);
			pDigit->rect.right  = max(pDigit->rect.right, x+1);
			pDigit->rect.bottom = max(pDigit->rect.bottom, y+1);
		}
	}
	if ( pDigit->rect.left >= pDigit->rect.right )  pDigit->rect = RECT(24, 14, 40, 34);
}

// The games have no 0 and no 9.

void CPixmap::HubReadDigit(int value, void* pResult)
{
	static DWORD	pixel[DIMSIGN*DIMSIGN];
	Digit*	pDigit = (Digit*)pResult;
	Digit	other;
	RECT	rect;
	double	x0, y0, dx, dy;
	int		x, y;

	ZeroMemory(pDigit, sizeof(Digit));
	if ( value == 0 || value == 9 )
	{
		HubReadDigit((value == 0) ? 8 : 6, &other);
		rect = pDigit->rect = other.rect;
		x0 = (rect.left+rect.right)/2.0;
		y0 = (rect.top+rect.bottom)/2.0;
		dx = (rect.right-rect.left)/2.0;
		dy = (rect.bottom-rect.top)/2.0;
		for ( y=rect.top ; y<rect.bottom ; y++ )
		{
			for ( x=rect.left ; x<rect.right ; x++ )
			{
				if ( value == 9 )  pDigit->mask[y][x] = other.mask[rect.top+rect.bottom-1-y][rect.left+rect.right-1-x];
				else  pDigit->mask[y][x] = (pow((x+0.5-x0)/dx, 2)+pow((y+0.5-y0)/dy, 2) <= 1 && pow((x+0.5-x0)/(dx-5.5), 2)+pow((y+0.5-y0)/(dy-4), 2) > 1) ? 255 : 0;
			}
		}
		return;
	}
	ChestDoorRead(SIGNLEVEL+value-1, pixel);
	for ( y=PLATETOP ; y<PLATEBOTTOM ; y++ )
	{
		for ( x=PLATELEFT ; x<PLATERIGHT ; x++ )  pDigit->mask[y][x] = GetRed(pixel[y*DIMSIGN+x]);
	}
	FindRect(pDigit);
}

// below: so many pixels below their place on the blue sign

void CPixmap::HubDrawNumber(DWORD* pPixel, int nb, int below, DWORD color)
{
	static Digit	digit[5];
	char	text[12];
	double	zoomX, zoomY, left, x0, y0, sx, sy;
	int		i, count, x, y, k, part, width = 0;
	RECT	rect;

	sprintf(text, "%d", min(max(nb, 0), HUBNUMBERMOST));
	count = strlen(text);
	for ( i=0 ; i<count ; i++ )
	{
		HubReadDigit(text[i]-'0', &digit[i]);
		width += digit[i].rect.right-digit[i].rect.left;
	}
	width += (count-1)*DIGITGAP;
	zoomX = min((double)DIGITWIDTH/width, 1.0);
	zoomY = (zoomX+2)/3;			// they are only a bit lower: one can read them better
	left  = DIMSIGN/2-width*zoomX/2;
	if ( count == 1 )  left = digit[0].rect.left;
	for ( i=0 ; i<count ; i++ )
	{
		rect = digit[i].rect;
		y0   = (count == 1) ? rect.top : DIGITMIDDLE-(rect.bottom-rect.top)*zoomY/2;
		x0   = left;
		for ( y=(int)y0 ; y<=(int)(y0+(rect.bottom-rect.top)*zoomY) ; y++ )
		{
			for ( x=(int)x0 ; x<=(int)(x0+(rect.right-rect.left)*zoomX) ; x++ )
			{
				for ( k=0, part=0 ; k<FINE*FINE ; k++ )
				{
					sx = floor((x+(k%FINE+0.5)/FINE-x0)/zoomX);
					sy = floor((y+(k/FINE+0.5)/FINE-y0)/zoomY);
					if ( sx < 0 || sy < 0 || sx >= rect.right-rect.left || sy >= rect.bottom-rect.top )  continue;
					part += digit[i].mask[rect.top+(int)sy][rect.left+(int)sx];
				}
				if ( part == 0 || x < 0 || x >= DIMSIGN || y+below < 0 || y+below >= DIMSIGN || pPixel[(y+below)*DIMSIGN+x] == NOTHING )  continue;
				pPixel[(y+below)*DIMSIGN+x] = Mix(pPixel[(y+below)*DIMSIGN+x], color, part/(FINE*FINE));
			}
		}
		left += (rect.right-rect.left+DIGITGAP)*zoomX;
	}
}

// The blue sign with nothing on it: what is on both sides of the digit goes on there.

static void Erase(DWORD* pPixel)
{
	DWORD	*pRow, from, to;
	int		x, y, left, right;

	for ( y=PLATETOP ; y<PLATEBOTTOM ; y++ )
	{
		pRow = pPixel+y*DIMSIGN;
		for ( left=PLATELEFT ; left<PLATERIGHT && GetRed(pRow[left]) == 0 ; left++ );
		if ( left == PLATERIGHT )  continue;
		for ( right=PLATERIGHT-1 ; right>left && GetRed(pRow[right]) == 0 ; right-- );
		from = pRow[left-1];
		to   = pRow[right+1];
		for ( x=left ; x<=right ; x++ )  pRow[x] = Mix(from, to, (x-left+1)*255/(right-left+2));
	}
}

static const char* const table_lock[] =
{
	"....#####....",
	"...#sssss#...",
	"..#ss###ss#..",
	"..#s#...#s#..",
	"..#s#...#s#..",
	"#############",
	"#gggggggggdd#",
	"#gwwggggggdd#",
	"#gwgg###ggdd#",
	"#gggg###ggdd#",
	"#ggggg#gggdd#",
	"#ggggg#gggdd#",
	"#gggggggggdd#",
	"#dddddddddde#",
	"#############",
};
#define LOCKDX		13
#define LOCKDY		15
#define LOCKLEFT	34
#define LOCKTOP		24

static void DrawLock(DWORD* pPixel)
{
	int		x, y;
	char	c;

	for ( y=0 ; y<LOCKDY ; y++ )
	{
		for ( x=0 ; x<LOCKDX ; x++ )
		{
			c = table_lock[y][x];
			if ( c == '.' )  continue;
			pPixel[(LOCKTOP+y)*DIMSIGN+LOCKLEFT+x] = (c == '#') ? 0x201800 : (c == 's') ? 0xC8D0D8 : (c == 'w') ? 0xFFF8C0 : (c == 'g') ? 0xF8C828 : (c == 'd') ? 0xC08C10 : 0x906808;
		}
	}
}

// It needs other pictures of PaintFind for that, so all of it is ready before it goes there.

void CPixmap::HubSignMake(int icon, DWORD* pPixel)
{
	static DWORD	small_[DIMTAKE*DIMTAKE];
	HubSign		sign = g_sign[icon-ICON_HUBSIGN];
	POINT		dim;
	int			x, y, i, left, top;
	BOOL		bDone = (sign.state & HUB_DONE) != 0;

	ChestDoorRead(bDone ? SIGNDONE : (sign.number != 0) ? SIGNLEVEL : SIGNWORLD, pPixel);
	if ( sign.number != 0 && bDone )		// the same sign in blue
	{
		for ( i=0 ; i<DIMSIGN*DIMSIGN ; i++ )
		{
			if ( pPixel[i] != NOTHING )  pPixel[i] = (pPixel[i] & 0xFF)<<16 | (pPixel[i] & 0xFF00) | pPixel[i]>>16;
		}
		HubDrawNumber(pPixel, sign.number, DONEBELOW, 0xB82020);
	}
	else if ( sign.number != 0 )
	{
		Erase(pPixel);
		HubDrawNumber(pPixel, sign.number, 0, 0xFF0000);
	}
	else if ( PaintTake(sign.channel, sign.icon, POINT(PICTUREDIM, PICTUREDIM), HubHasSlime(sign.channel, sign.icon) ? 0 : sign.paint, HubHasSlime(sign.channel, sign.icon) ? sign.paint : 0, small_, &dim) )
	{
		left = PICTURELEFT+(PICTUREDIM-dim.x)/2;
		top  = PICTURETOP+(PICTUREDIM-dim.y)/2+(bDone ? DONEBELOW : 0);
		for ( y=0 ; y<dim.y ; y++ )
		{
			for ( x=0 ; x<dim.x ; x++ )
			{
				i = (top+y)*DIMSIGN+left+x;
				if ( pPixel[i] != NOTHING )  pPixel[i] = Mix(pPixel[i], small_[y*DIMTAKE+x] & 0xFFFFFF, small_[y*DIMTAKE+x]>>24);
			}
		}
	}
	if ( sign.state & HUB_SHUT )
	{
		for ( i=0 ; i<DIMSIGN*DIMSIGN ; i++ )
		{
			if ( pPixel[i] != NOTHING )  pPixel[i] = Mix(pPixel[i], 0x101018, 130);
		}
		DrawLock(pPixel);
	}
}
