// fine.h
//
#ifndef FINE_H
#define FINE_H

#include <windows.h>

class CSurface;

// Not in the original: a Blupi that gets another size (one who talks, or with the cheats tinyblupi and giantblupi) is drawn with
// the pixels of the level. But the screen often has 2, 3 or 4 of its own for each of them. With a size like 130 %, some of his
// pixels would be twice as large as the others then, and a small one would lose many of them. So he is drawn once more, with
// the pixels of the screen. This picture is above that of the level, wherever nothing was drawn above him there.

#define NBFINE		16			// so many of them at once

typedef struct
{
	CSurface*	pSurface;		// it can be larger. The highest byte of a pixel tells how transparent it is, see NOPIXEL
	POINT		dim;			// this part of it is used
	RECT		rect;			// where it is in the window
}
FineLayer;

extern void		FineClear();						// a new picture of the level begins
extern void		FineBegin(CSurface* pPicture);		// all that is drawn until FineEnd belongs together
extern void		FineAdd(CSurface* pSrc, const RECT& rect, double x, double y, double zoom, RECT clip, int part, DWORD ink, BOOL bTint, BOOL bFlip);
extern void		FineEnd();
extern int		FineMake(CSurface* pPicture, RECT dest, POINT dim, FineLayer* pLayer);	// dest: where the picture is in the window
extern BOOL		FineIsThere();

#endif
