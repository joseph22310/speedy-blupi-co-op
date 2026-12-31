// Submarine.h
//

#ifndef SUBMARINE_H
#define SUBMARINE_H

#include "decor.h"

// Not in the original, only for own levels: a vehicle for the water.
//
// In the level, it is a helicopter (TYPE_HELICO) with the number OBJECT_OTHER in the place of its color, see ObjectGetKind.
// Blupi who is in it has VEHICLE_SUB in m_blupiHelico, and the pictures of a Blupi with a helicopter. A real helicopter
// explodes as soon as it touches the water, and a submarine never leaves it: so one with a helicopter in the water is always in
// a submarine. That is how the other players, a recording and a version that doesn't know it can tell: for the last one, he
// flies through the water.

#define VEHICLE_SUB		2			// CDecor::m_blupiHelico, TRUE: a helicopter

#define NBSUBANGLE		7			// from the right side over the front to the left side
#define NBSUBSCREW		3			// pictures of the screw for each one
#define NBSUBPICTURE	(NBSUBANGLE*NBSUBSCREW+1)	// the last one: nobody is in it. See ICON_SUBMARINE

extern BOOL		SubIs(const MoveObject* pObject);
extern BOOL		SubIsIcon(int icon);				// a picture of Blupi with a helicopter
extern void		SubGetPicture(int rank, DWORD cell[DIMOBJY][DIMOBJX]);	// for custom.cpp

#endif
