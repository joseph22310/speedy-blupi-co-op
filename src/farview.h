// farview.h
//
#ifndef FARVIEW_H
#define FARVIEW_H

#include <windows.h>
#include "surface.h"

// Not in the original: with its last zooms (less than ZOOM_BUILD), the editor shows so much of a level that a picture with one
// pixel for each pixel of the level would be much too large. There, a pixel of the picture stands for 2 x 2 or 4 x 4 of them
// (GetViewShrink). Everything still has its place in pixels of the level, only CPixmap knows how large the picture really is.
// It takes all icons from here: each one is made smaller once, and then kept.

// Returns this part of a picture, or NULL. offset: so many pixels of the level are free before it (less than size). With bKey,
// what has the transparent color is not there.

extern CSurface*	FarGet(CSurface* pSrc, const RECT& rect, POINT offset, int size, BOOL bKey);
extern void			FarFree();

// Like value/size, but always the next one below.

inline int FarDiv(int value, int size)
{
	return (value >= 0) ? value/size : -((size-1-value)/size);
}

#endif
