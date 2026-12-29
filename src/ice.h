// Ice.h
//

#ifndef ICE_H
#define ICE_H

#include <windows.h>

// Not in the original: the pictures of the blocks of ice. Blocks next to each other look like one piece, as with the slime of
// the game: only the outside has an edge. So a picture depends on what is around the block (its shape). They are made when
// they are needed, see CPixmap::PaintIcon.
// One sees a bit of what is behind it: the highest byte of each pixel tells how much, like in surface.h.

#define DIMICE			64

#define ICESHAPE_N		(1<<0)		// there is ice above it, and so on, clockwise
#define ICESHAPE_NE		(1<<1)
#define ICESHAPE_E		(1<<2)
#define ICESHAPE_SE		(1<<3)
#define ICESHAPE_S		(1<<4)
#define ICESHAPE_SW		(1<<5)
#define ICESHAPE_W		(1<<6)
#define ICESHAPE_NW		(1<<7)
#define ICESHAPE_ODDX	(1<<8)		// the pattern goes over 2 x 2 cells
#define ICESHAPE_ODDY	(1<<9)
#define NBICESHAPE		(1<<10)

extern void		IceMake(DWORD* pPixel, int kind, int shape);	// DIMICE * DIMICE. kind: from 0 to NBICE-1, see custom.h
extern int		IceSimplify(int kind, int shape);				// another shape that looks the same
extern void		IceAhead();										// makes all the pictures in the background
extern const DWORD*	IceGet(int kind, int shape);				// one of them, or NULL (then IceMake must do it)

#endif
