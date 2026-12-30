// Chest.h
//

#ifndef CHEST_H
#define CHEST_H

#include "decor.h"

// Not in the original: connected chests. In an own level, a chest can have a number (from 1 to MAXCHESTGROUP). All chests with
// the same number count as one: whoever takes one of them has them all. So a level can have several ways, each with a chest,
// and one way is enough.
//
// The number is in MoveObject::icon, above the picture of the chest, which goes from 0 to 11. So everything that copies, sends
// or saves a chest does it with its number, too. An older version sets the picture anew in each step, and doesn't see it.

#define MAXCHESTGROUP	99
#define CHESTBITS		4

extern int		ChestGetGroup(const MoveObject* pObject);	// 0: it is a usual chest, or none
extern void		ChestSetGroup(MoveObject* pObject, int group);

#endif
