// Lightning.h
//

#ifndef LIGHTNING_H
#define LIGHTNING_H

// Not in the original: in the editor, one can choose how long the lightning is that comes out of its machine.
//
// In a level, there is a block with lightning in each cell where it goes to, so every version plays it, however long it is. The
// machine keeps the length that the player has chosen (PAINT_LENGTH, see paint.h): when a block in its way is gone, the lightning is as
// long as before. Without it, the lightning has the usual length.

#define ICON_LIGHTNINGMAKER	304
#define ICON_LIGHTNING		305

#define LIGHTNINGUSUAL	4			// cells
#define LIGHTNINGMOST	60			// PAINT_LENGTH has 6 bits

extern int		g_buildLightning;	// the next machine gets it. 0: the usual one

#endif
