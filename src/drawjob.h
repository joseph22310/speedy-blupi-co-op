// drawjob.h
//
#ifndef DRAWJOB_H
#define DRAWJOB_H

#include <windows.h>

// Not in the original: several cores of the processor draw the picture of the level. At first, everything that is drawn there
// is only written down (DrawAdd). As soon as somebody needs the pixels (see CSurface::Ready), DrawFlush draws all of it: each
// core takes some rows of the picture, and does what is in them in the same order. So all pixels are the same as with one core.

#define DRAW_COPY		0		// all pixels
#define DRAW_KEY		1		// without those that have the transparent color
#define DRAW_PART		2		// partly transparent, see CSurface::BltPart
#define DRAW_FILL		3		// one color, see CSurface::FillPart

typedef struct
{
	int				kind;
	int				y, dx, dy;		// so many pixels, from this row on
	DWORD*			pDst;			// the first one
	const DWORD*	pSrc;
	int				lineDst;		// so many pixels from a row to the next one
	int				lineSrc;
	int				part;
	DWORD			key;			// the transparent color
	DWORD			ink;			// see CSurface::BltPart, or the color for DRAW_FILL
	BOOL			bClear, bTint;
}
DrawJob;

extern DWORD	g_drawBatch;	// goes on with each DrawFlush. A picture with this number is in the list

extern BOOL		DrawAdd(const DrawJob* pJob);
extern void		DrawFlush();
extern void		DrawRows(const DrawJob* pJob, int from, int to);					// in surface.cpp

// Calls pWork for each number from 0 to nb-1. Several cores do that at the same time.

extern void		DrawParallel(void (*pWork)(void* pData, int i), void* pData, int nb);
extern int		DrawGetCores();

#endif
