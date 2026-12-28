// Recolor.h
//

#ifndef RECOLOR_H
#define RECOLOR_H

#include <windows.h>

// Not in the original: what the pictures look like when the player has chosen another color for a block or an object (see
// paint.h). Some have several colors that belong together: then only one part of the picture changes, or they can't have
// another color at all.

struct PaintRule
{
	short	channel, from, to;	// these icons
	short	sample;				// this one shows how bright they usually are
	BYTE	part;				// which pixels, see PART_ALL...
	BYTE	most;				// see PaintGetTop
};

extern const PaintRule*	PaintGetRule(int channel, int rank);		// or NULL
extern BOOL		PaintIsPart(const PaintRule* pRule, DWORD pixel);
extern int		PaintGetLevel(const PaintRule* pRule, DWORD pixel);	// how bright it is
extern DWORD	PaintChange(DWORD pixel, const PaintRule* pRule, int top, DWORD color);	// top: this level gets exactly the color

#endif
