// Electric.h
//

#ifndef ELECTRIC_H
#define ELECTRIC_H

#include "decor.h"

// Not in the original, only for own levels: electric fields, and two more kinds of bombs.
//
// - An electric field is a block (ICON_FIELD) that kills Blupi like lava. The switch for the saws in the same row turns it off
//   (ICON_FIELDOFF), together with all fields that are connected with it, and on again.
// - Slime bombs and electric bombs are the usual ones, with the same types, on the ground, at a wall, below a ceiling, or on
//   a way. The kind is kept where other objects have their color: it is what ObjectGetPaint returns, a number without PAINT_ON.
//   So everything that knows how to copy, send or save a color does it with these too. For an older version, they are usual bombs.

enum
{
	BOMB_USUAL,
	BOMB_SLIME,			// covers him with slime, also in a vehicle
	BOMB_ELECTRIC		// kills him with a shock. A jeep, a tank or a skateboard only sets it off, like a usual one
};

#define BOMBKINDS		3			// for ObjectSetPaint: numbers below this one can be there

// The same for a fish and for a helicopter: with this number, it is the fish that bites Blupi in half and stays there (it has red
// eyes), or the submarine (see submarine.h).

#define OBJECT_OTHER	1

extern int		ObjectGetKind(const MoveObject* pObject);	// of a bomb, a fish or a helicopter. 0: the usual one
extern BOOL		FishBites(const MoveObject* pObject);
extern int		BombGetKind(const MoveObject* pObject);
extern void		BombSetKind(MoveObject* pObject, int kind);
extern int		BombGetSound(int kind, BOOL bVehicle);	// when it goes off
extern BOOL		FieldIs(int icon);					// of a block: on or off
extern int		ObjectGetChannel(const MoveObject* pObject);	// for its picture, with ObjectGetIcon
extern int		ObjectGetIcon(const MoveObject* pObject);

#endif
