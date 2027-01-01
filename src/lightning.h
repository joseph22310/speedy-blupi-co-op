// Lightning.h
//

#ifndef LIGHTNING_H
#define LIGHTNING_H

// Not in the original: in the editor, one can choose how long the lightning is that comes out of its machine, and there are three
// more machines: to the right, to the left and up (ICON_LIGHTNINGMORE in custom.h).
//
// In a level, there is a block with lightning in each cell where it goes to, so every version plays it, however long it is. Each
// machine has lightning of its own, the block after its number. The machine keeps the length that the player has chosen
// (PAINT_LENGTH, see paint.h): when a block in its way is gone, the lightning is as long as before. Without it, the lightning has
// the usual length.

#define ICON_LIGHTNINGMAKER	304
#define ICON_LIGHTNING		305

#define LIGHTNINGUSUAL	4			// cells
#define LIGHTNINGMOST	60			// PAINT_LENGTH has 6 bits
#define NBLIGHTNINGWAY	4			// down, to the right, to the left, up

extern int		g_buildLightning;	// the next machine gets it. 0: the usual one

extern BOOL		LightningIs(int icon);			// the lightning itself
extern BOOL		LightningIsMaker(int icon);
extern POINT	LightningGetWay(int icon);		// for both
extern int		LightningGetPicture(int icon, int rank);	// rank: of table_decor_blitz

#endif
