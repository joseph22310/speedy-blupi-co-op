// Gravity.h
//

#ifndef GRAVITY_H
#define GRAVITY_H

#include "coop.h"
#include "solo.h"

// Not in the original, only for own levels: the gravity machine.
//
// It is a block (ICON_GRAVITY). Its field goes up from it until something is in the way: a block, water or lava. The player can also
// choose how many cells it has (PAINT_LENGTH, see paint.h, 0: as many as possible). The field isn't in the level: whether a place is
// in it only depends on the blocks. So a door that opens lets it through, and nobody has to tell the others about it.
//
// In the field, Blupi falls up, and walks below the ceiling. With a vehicle he is too heavy for it, and who hangs on a bar or swims
// stays there. Crates, enemies and all other things don't feel it.
//
// For everybody else, m_blupiPos is where his picture would be if he stood on his feet: the body is always at the same place in it.
// COOPFLAG_UP tells the others that he is upside down. Only while BlupiStep makes its step (between GravityBegin and GravityEnd), it
// is another place: where he stands below a ceiling, it is the same as if he stood on the ground of this cell (y%64 is BLUPIOFFY). So
// everything that asks what is in his cell works without a change. But what is usually from pos.y+top to pos.y+bottom is mirrored
// then, see GravityBand. His speed counts from his head to his feet, as always: if he falls, it is more than 0.

#define GRAVITYMOST		60				// cells. PAINT_LENGTH has 6 bits. This is also "as many as possible"

#define UPMIRROR		(DIMBLUPIY-8)	// what is at pos.y+y is at pos.y+UPMIRROR-y
#define UPSHIFT			17				// from one place to the other: his body is 11..58, or -6..41
#define UPFOOT			(UPMIRROR-DIMBLUPIY)	// what he stands on: usually pos.y+DIMBLUPIY
#define UPPICTURE		(11+58)			// for everybody else: two times the middle of his body

#define COOPFLAG_UP		(15*COOPFLAG_ENGINE)	// nobody can hear all four engines, and he hears none

extern BOOL		GravityIsUp();				// only in BlupiStep: is he upside down?
extern int		GravityWay(int way);		// so far to his feet
extern int		GravityFoot();				// from pos.y to what he stands on
extern int		GravityShift();				// so far is m_blupiPos from where it is for everybody else
extern BOOL		GravityIsVehicle(int type);
extern void		GravityBand(RECT* pRect, int y, int top, int bottom);
extern BOOL		GravityIsTurned();			// the same outside of it, also CDecor::GravityIsTurned for all players
extern void		GravityTurn(BOOL bUp);		// for the states of a recording
extern BOOL		GravityIsSample(const CoopSample* pSample);
extern void		GravityReset();
extern void		GravityState(StateMove move);
extern int		GravityGetPicture(int time);
extern int		g_buildGravity;				// how many cells the next one has. 0: as many as possible

// Only in BlupiStep, for what asks about a place where he comes back later: there, he stands on his feet at first.

class GravityStand
{
public:
	GravityStand();
	~GravityStand();

private:
	BOOL	m_bUp;
};

#endif
