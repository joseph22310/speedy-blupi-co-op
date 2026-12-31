// ChestDoor.cpp
//

#include <windows.h>
#include <stdio.h>
#include "def.h"
#include "chestdoor.h"
#include "custom.h"
#include "decor.h"
#include "pixmap.h"
#include "surface.h"

// Not in the original, see chestdoor.h.

BOOL ChestDoorIs(int icon)
{
	return icon > ICON_CHESTDOOR + NBDOORCHEST && icon <= ICON_CHESTDOOR + MAXCHESTDOOR;
}

int ChestDoorGet(int icon)
{
	if (icon >= DOORCHEST && icon < DOORCHEST + NBDOORCHEST) return icon - DOORCHEST + 1;
	return ChestDoorIs(icon) ? icon - ICON_CHESTDOOR : 0;
}

int ChestDoorIcon(int nb)
{
	nb = min(max(nb, 1), MAXCHESTDOOR);
	return (nb <= NBDOORCHEST) ? DOORCHEST + nb - 1 : ICON_CHESTDOOR + nb;
}

int BlockGetRule(int icon)
{
	return ChestDoorIs(icon) ? DOORCHEST + NBDOORCHEST - 1 : icon;
}

BOOL BlockIsKnown(int icon)
{
	return (icon >= -1 && icon < MAXQUART) || ChestDoorIs(icon);
}

/////////////////////////////////////////////////////////////////////////////
// The picture

#define NOTHING		0x0000FF		// the transparent color
#define PLATELEFT	20				// the sign on the doors of the original
#define PLATERIGHT	43
#define PLATETOP	20
#define PLATEBOTTOM	44
#define PLATEPLAIN	41				// a row with nothing on it
#define DIGITTOP	25
#define DIGITBOTTOM	39
#define DIGITEDGE	3				// between the edge of the sign and the digits
#define DARK		180				// the sign is brighter

typedef struct
{
	DWORD	pixel[DIMDOOR * DIMDOOR];
	int		left, right;			// where the digit is
}
Digit;

static BOOL IsDark(DWORD pixel)
{
	return pixel != NOTHING && (int)((pixel >> 16 & 0xFF) + (pixel >> 8 & 0xFF) + (pixel & 0xFF)) < 3 * DARK;
}

// Like it is in its cell.

BOOL CPixmap::ChestDoorRead(int icon, DWORD* pPixel)
{
	RECT	rect;
	POINT	offset;
	int		channel = CHOBJECT, x, y;
	const DWORD*	pSrc;

	for (x = 0; x < DIMDOOR * DIMDOOR; x++) pPixel[x] = NOTHING;
	if (!FindIcon(&channel, icon, &rect, &offset)) return FALSE;
	for (y = max(offset.y, 0); y < min(offset.y + rect.bottom - rect.top, DIMDOOR); y++)
	{
		if (rect.top + y - offset.y >= m_pSurface[channel]->GetDy()) break;
		pSrc = m_pSurface[channel]->ReadRow(rect.top + y - offset.y) + rect.left - offset.x;
		for (x = max(offset.x, 0); x < min(offset.x + rect.right - rect.left, DIMDOOR); x++)
		{
			if (rect.left + x - offset.x < m_pSurface[channel]->GetDx()) pPixel[y * DIMDOOR + x] = pSrc[x] & 0xFFFFFF;
		}
	}
	return TRUE;
}

// The doors 12 to 20 have all digits on the right side, except for 1: that one is on the left.

void CPixmap::ChestDoorMake(DWORD* pPixel, int nb)
{
	ChestDoorRead(DOORCHEST + NBDOORCHEST - 1, pPixel);
	ChestSignMake(pPixel, nb, 0);
}

// Only the sign, so many pixels below its place on a door

void CPixmap::ChestSignMake(DWORD* pPixel, int nb, int below)
{
	static Digit	digit[10];
	char	text[12];
	DWORD	pixel;
	int		i, x, y, from, to, value, left, right, width = 0;

	sprintf(text, "%d", nb);
	for (i = 0; text[i] != 0; i++)
	{
		value = text[i] - '0';
		ChestDoorRead((value == 0) ? DOORCHEST + 19 : (value == 1) ? DOORCHEST + 12 : DOORCHEST + 9 + value, digit[value].pixel);
		from = (value == 1) ? PLATELEFT + 1 : (value == 0) ? PLATELEFT + 11 : PLATELEFT + 10;
		to   = (value == 1) ? PLATELEFT + 10 : PLATERIGHT;
		digit[value].left  = to;
		digit[value].right = from;
		for (y = DIGITTOP; y < DIGITBOTTOM; y++)
		{
			for (x = from; x < to; x++)
			{
				if (!IsDark(digit[value].pixel[y * DIMDOOR + x])) continue;
				digit[value].left  = min(digit[value].left, x);
				digit[value].right = max(digit[value].right, x + 1);
			}
		}
		width += max(digit[value].right - digit[value].left, 0) + 1;
	}
	width --;

	// The sign is as wide as it must be.
	left  = min((PLATELEFT + PLATERIGHT + 1 - width) / 2 - DIGITEDGE - 1, PLATELEFT);
	left  = max(left, 0);
	right = PLATELEFT + PLATERIGHT - left;
	for (y = PLATETOP; y <= PLATEBOTTOM; y++)
	{
		for (i = left; i <= right; i++)
		{
			x = (i == left) ? PLATELEFT : (i == right) ? PLATERIGHT : PLATELEFT + 1 + (i - left - 1) % (PLATERIGHT - PLATELEFT - 1);
			pixel = digit[text[0] - '0'].pixel[((y == PLATETOP || y == PLATEBOTTOM) ? y : PLATEPLAIN) * DIMDOOR + x];
			pPixel[(y + below) * DIMDOOR + i] = pixel;
		}
	}

	left = (PLATELEFT + PLATERIGHT + 1 - width) / 2;
	for (i = 0; text[i] != 0; i++)
	{
		value = text[i] - '0';
		for (y = DIGITTOP; y < DIGITBOTTOM; y++)
		{
			for (x = digit[value].left; x < digit[value].right; x++)
			{
				pixel = digit[value].pixel[y * DIMDOOR + x];
				if (IsDark(pixel)) pPixel[(y + below) * DIMDOOR + left + x - digit[value].left] = pixel;
			}
		}
		left += max(digit[value].right - digit[value].left, 0) + 1;
	}
}
