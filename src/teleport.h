// Teleport.h
//

#ifndef TELEPORT_H
#define TELEPORT_H

#include <windows.h>
#include "decor.h"

// Not in the original: which teleporters belong together?
//
// - Without a color of their own, everything is as usual. Blupi gets from one of the four kinds to the first other one of the
//   same kind, and from an entrance to the first exit of the same kind (custom.h).
// - With the same color (paint.h), they belong together, no matter of which kind they are. So there can be any number of pairs.
//   If there are more than two, the one of the same kind comes first. Levels from older versions, where a color was only
//   something to look at, stay the same that way.
// - If no other one has this color, the color doesn't count.
//
// One can also need chests: it does nothing until so many have been found, and shows this number until then. The number is kept
// where the lightning has its length (PAINT_LENGTH). Two that lead to each other always have the same one: see
// CDecor::TeleAdapt. An entrance has its own one, and an exit has none. In an older version they work at once.

#define TELEMOST	63			// the most chests: there are LENGTHSHIFT bits below it

struct TelePlace
{
	int		cell;		// x*g_celY+y
	int		icon;
	DWORD	paint;		// PAINT_ON with a color, or 0
	int		need;		// so many chests
	BOOL	bLinked;	// by its color
};

extern BOOL		TeleIs(int icon);
extern BOOL		TeleIsOneWay(int icon);			// an entrance or an exit
extern int		TeleGetGoal(const TelePlace* pList, int nb, int rank);	// where Blupi gets to from there, or -1
extern BOOL		TeleHasNeed(int icon);			// can this one need chests?
extern int		TeleGetNeed(const Cellule* pCell);
extern void		TeleSetNeed(Cellule* pCell, int need);
extern BOOL		TeleIsNewest(const TelePlace* pList, int nb);			// does version 1.64 lead somewhere else?

// All of a level, in the order in which the game looks for them. The list must be freed with free. What nobody touches (paint.h)
// isn't one.

extern int		TeleCollect(const Cellule* pCell, int nb, TelePlace** ppList);
extern int		TeleCollectFile(const void* pLevel, int size, TelePlace** ppList);

#endif
