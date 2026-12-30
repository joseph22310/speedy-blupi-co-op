// colors.h
//
#ifndef COLORS_H
#define COLORS_H

#include <windows.h>
#include "def.h"

class CSurface;

// Not in the original: the colors of Blupi for up to MAXCOLOR players. The game only has pictures
// for the first MAXTEAM ones (yellow, orange, blue and green). The others are red, purple, pink and
// white: they are made from the yellow pictures when these are loaded, see CPixmap::CacheColors.

extern int		GetBlupiChannel(int color);
extern COLORREF	GetBlupiColor(int color);

// The icons in CHCOLOR. There are MAXCOLOR of each kind, one for each color.

#define ICON_COLORHEAD		(MAXCOLOR*0)	// Blupi, as on the buttons
#define ICON_COLORMARK		(MAXCOLOR*1)	// small disc with a number, for above his head
#define ICON_COLORDISC		(MAXCOLOR*2)	// the same one, but bigger, as on the buttons
#define ICON_COLORPERSO		(MAXCOLOR*3)	// personal bomb
#define ICON_COLORMAX		(MAXCOLOR*4)

#define DIMARROW			32				// size of the icons in CHARROW

extern int		GetArrowIcon(int color, double dx, double dy);

// These are for CPixmap. They return FALSE or NULL if it is not possible to make the pictures.

// An enemy can have any color (0xRRGGBB). pixel: one of the yellow pictures, other: the same one of another sheet that was made here.

#define NBBODYSHADE			511

extern void			BodyMakeShades(DWORD color, DWORD* pShade);
extern DWORD		BodyChange(DWORD pixel, DWORD other, const DWORD* pShade);

extern BOOL			MakeColorSheets(CSurface** ppSheet, CSurface** ppColor);
extern CSurface*	MakeColorIcons(CSurface* pButton);
extern CSurface*	MakeColorArrows();
extern CSurface*	DrawOwnIcons(CSurface* pButton);

#endif
