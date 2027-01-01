// Gravity.h
//

#ifndef GRAVITY_H
#define GRAVITY_H

#include "coop.h"
#include "solo.h"

class CPixmap;

// Not in the original, only for own levels: the gravity machine.
//
// It is a block (ICON_GRAVITY..., one for each direction). Its field goes away from it until something is in the way: a block or lava.
// Water doesn't stop it. The player can also choose how many cells it has (PAINT_LENGTH, see paint.h, 0: as many as possible). The
// field isn't in the level: whether a place is in it only depends on the blocks. So a door that opens lets it through, and nobody has
// to tell the others about it.
//
// In the field, Blupi falls where it goes to, and walks on the ceiling or on a wall. A jeep, a tank and a skateboard do the same. If
// it goes down, he is heavier. What flies or swims is only pulled, like by wind: see GravityPull. Who hangs on a bar stays there.
// Crates, enemies and all other things don't feel it.
//
// For everybody else, m_blupiPos is where his picture would be if he stood on his feet: the middle of his body is always at the same
// place in it. GravityGetEngines tells the others how he is turned. Only while BlupiStep makes its step, it is another place. There
// are two ways to do it:
//
// 1. On foot below a ceiling (GravityIsUp), from GravityBegin to GravityEnd. Where he stands, it is the same as if he stood on the
// ground of this cell (y%64 is BLUPIOFFY). So everything that asks what is in his cell works without a change. But what is usually
// from pos.y+top to pos.y+bottom is mirrored then, see GravityBand. His speed counts from his head to his feet, as always: if he
// falls, it is more than 0.
//
// 2. On a wall, and with what has wheels (GravityLocal), from GravityBegin to GravityLeave: only while he moves. There, the whole
// level is turned, so that down is always where he falls to. What asks the level or the objects has to know it: see GravityPixel and
// the next ones. To the right means down in the picture, at both walls.

#define GRAVITY_NONE	0
#define GRAVITY_UP		1
#define GRAVITY_RIGHT	2
#define GRAVITY_DOWN	3
#define GRAVITY_LEFT	4
#define NBGRAVITY		5

#define GRAVITYMOST		60				// cells. PAINT_LENGTH has 6 bits. This is also "as many as possible"

#define UPMIRROR		(DIMBLUPIY-8)	// what is at pos.y+y is at pos.y+UPMIRROR-y
#define UPSHIFT			17				// from one place to the other: his body is 11..58, or -6..41
#define UPFOOT			(UPMIRROR-DIMBLUPIY)	// what he stands on: usually pos.y+DIMBLUPIY
#define UPPICTURE		(11+58)			// for everybody else: two times the middle of his body

extern BOOL		GravityIsUp();				// only in BlupiStep: is he upside down, on foot?
extern int		GravityGetPull();			// where it pulls who flies or swims
extern int		GravityLocal();				// only in the part of BlupiStep that moves him: where is down? GRAVITY_NONE: as always
extern BOOL		GravityIsHigh();			// the whole time of BlupiStep: he isn't on his feet, in one of these ways
extern int		GravityWay(int way);		// so far to his feet
extern int		GravityFoot();				// from pos.y to what he stands on
extern int		GravityShift();				// so far is m_blupiPos from where it is for everybody else
extern BOOL		GravityIsVehicle(int type);
extern void		GravityBand(RECT* pRect, int y, int top, int bottom);

// From the turned level to the real one. Without GravityLocal, they change nothing.

extern POINT	GravityPixel(POINT pos);	// any place
extern void		GravityRect(RECT* pRect);
extern POINT	GravityPlace(POINT pos);	// of Blupi
extern POINT	GravityThing(POINT pos, int x, int y);	// of another thing that has its middle there in its picture
extern int		GravityGetShot(int speed);	// of a ball to the left or right, see CDecor::ObjectStart
extern POINT	GravityTurnWay(POINT way);	// a direction, or a speed. It also knows GravityIsUp

// For the rest of BlupiStep: it asks what is at his place. pos: m_blupiPos.

extern POINT	GravityCell(POINT pos);		// as if he stood on the ground of the cell where his middle is
extern POINT	GravityFloor(POINT pos);	// the pixel that he stands on
extern void		GravityBody(RECT* pRect, POINT pos);	// at a wall
extern void		GravityFront(POINT* pPos, POINT* pStep);	// from his head to a cell in front of him

extern int		GravityGetWay();			// outside of it: is he upside down, or at a wall? GRAVITY_DOWN is none
extern BOOL		GravityIsHeavy();
extern void		GravityTurn(int way);		// for the states of a recording
extern int		GravityGetEngines(int way, int engines);	// for the flags of a sample: both in four bits
extern int		GravityGetSample(const CoopSample* pSample, int* pEngines = NULL);	// returns the way
extern void		GravityFlip(CPixmap* pPixmap, int way, POINT pos);	// how everything of him is drawn from now on. pos: his place
extern POINT	GravityGetFeet(int way, POINT pos);
extern BOOL		GravityIsWall();			// one of the sides
extern void		GravityReset();
extern void		GravityState(StateMove move);
extern BOOL		GravityIsMachine(int icon);
extern int		GravityGetMachine(int icon);	// where it pulls
extern int		GravityGetPicture(int icon, int time);
extern int		g_buildGravity;				// how many cells the next one has. 0: as many as possible

// Only in BlupiStep, for what asks about a place where he comes back later: there, he stands on his feet at first.

class GravityStand
{
public:
	GravityStand();
	~GravityStand();

private:
	BOOL	m_bUp, m_bHigh;
};

#endif
