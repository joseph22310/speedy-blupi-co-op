// Cannon.h
//

#ifndef CANNON_H
#define CANNON_H

#include "decor.h"

// Not in the original, only for own levels: how often the enemies with a gun shoot, and cannons.
//
// Usually, a tank and a helicopter only shoot where they turn. The player can choose another way (FireSet): one shot after so many
// steps, all the time, also on their way and if they have none. It is kept in the place of their picture, which is known anyway: see
// FireGetIcon. An older version puts the picture there again, and they shoot as always.
//
// A cannon (TYPE_CANNON) stays where it is, and shoots to any of 24 sides. It can also turn. Its direction is its picture. The
// other numbers that each object has are for the rest, see CannonGet. Both only count steps in "phase" and "time". So everybody who
// plays this level sees the same shots, and nobody has to tell the others about them.
//
// Instead of turning by itself, it can aim at the nearest Blupi (CANNON_AIM). It has a red lamp then. Each computer finds him by
// itself, like all shots of the enemies. As the others are seen a bit late, they can also see such a shot a bit earlier or later.
// It only hits a Blupi on his own computer, so that doesn't matter.

#define FIREICON		2048			// MoveObject::icon: this + the steps from one shot to the next
#define FIRELEAST		4				// steps
#define FIREMOST		1200
#define FIREUSUAL		40				// for the editor

extern BOOL		FireHas(int type);
extern int		FireGet(const MoveObject* pObject);		// 0: as always
extern void		FireSet(MoveObject* pObject, int steps);
extern int		FireGetIcon(const MoveObject* pObject);	// its picture then

enum
{
	CANNON_WAY,			// 0 to 23: up, and then to the right
	CANNON_TURN,		// so far does it turn each time: -11 to 12
	CANNON_EVERY,		// steps from one turn to the next
	CANNON_RATE,		// from one shot to the next
	CANNON_FIRST,		// before the first one. With CANNON_AIM: after a Blupi has come near
	CANNON_FAR,			// half cells: how far it sees him. Only with CANNON_AIM, otherwise it is always FARUSUAL
	CANNON_AIM,			// TRUE: at the nearest Blupi. CANNON_TURN and CANNON_EVERY don't count then
	NBCANNONVALUE
};

#define CANNONANGLE		(360/NBCANNON)	// degrees
#define CANNONUSUAL		(NBCANNON/4)	// CANNON_WAY of the first one in the editor: to the right
#define CANNONCLICK		(NBCANNON/8)	// a click on one that is there

#define FARUSUAL		31				// 15.5 cells. It is the only one with a half, and really 1000 pixels: version 1.74 only knew this one
#define FARMOST			(2*39)

extern int		CannonGet(const MoveObject* pObject, int what);
extern void		CannonSet(MoveObject* pObject, int what, int value);
extern void		CannonSetAim(MoveObject* pObject, BOOL bAim);	// in the editor: it also gets g_buildCannonFar
extern int		CannonGetLeast(int what);
extern int		CannonGetMost(int what);
extern DWORD64	CannonGetKey(const MoveObject* pObject);	// all but CANNON_WAY. It is never 0
extern DWORD64	CannonGetNext();					// that of the next one in the editor
extern void		CannonSetKey(MoveObject* pObject, DWORD64 key);	// 0: the usual one
extern void		CannonCheck(MoveObject* pObject);
extern void		CannonMirror(MoveObject* pObject);
extern int		CannonGetIcon(int way, DWORD64 key);	// what it looks like

extern int		g_buildFire;			// for the next ones in the editor: 0: as always
extern int		g_buildCannonWay;
extern DWORD64	g_buildCannon;
extern int		g_buildCannonFar;		// for one that begins to aim

#endif
