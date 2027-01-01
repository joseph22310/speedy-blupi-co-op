// Cannon.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include "cannon.h"
#include "coop.h"
#include "custom.h"
#include "deccustom.h"
#include "decor.h"
#include "dectables.h"
#include "def.h"
#include "electric.h"
#include "misc.h"
#include "share.h"
#include "sound.h"

int			g_buildFire = 0;
int			g_buildCannonWay = CANNONUSUAL;
DWORD64		g_buildCannon = 0;
int			g_buildCannonFar = FARUSUAL;

/////////////////////////////////////////////////////////////////////////////
// Enemies with a gun

BOOL FireHas(int type)
{
	return type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK;
}

int FireGet(const MoveObject* pObject)
{
	return (FireHas(pObject->type) && pObject->icon >= FIREICON) ? min(max(pObject->icon-FIREICON, FIRELEAST), FIREMOST) : 0;
}

void FireSet(MoveObject* pObject, int steps)
{
	if ( !FireHas(pObject->type) )  return;
	if ( steps > 0 )                      pObject->icon = FIREICON + min(max(steps, FIRELEAST), FIREMOST);
	else if ( pObject->icon >= FIREICON )  pObject->icon = FireGetIcon(pObject);
}

// Does it look to the left at the beginning of this part of its way?

static BOOL IsLeft(const MoveObject* pObject)
{
	BOOL	bLeft = pObject->posStart.x > pObject->posEnd.x;

	return (pObject->step == STEP_STOPEND || pObject->step == STEP_ADVANCE) ? bLeft : !bLeft;
}

// The same as in CDecor::MoveObjectStepIcon

int FireGetIcon(const MoveObject* pObject)
{
	BOOL		bHelico = (pObject->type == TYPE_BLUPIHELICO), bLeft = IsLeft(pObject);
	int			time = max((int)pObject->time, 0), nb = bHelico ? 26 : 24;
	const int*	pTurn;

	if ( pObject->step == STEP_ADVANCE || pObject->step == STEP_RECEDE )
	{
		if ( bHelico )  return bLeft ? table_blupih_left[time%8] : table_blupih_right[time%8];
		return bLeft ? table_blupit_left[time%8] : table_blupit_right[time%8];
	}
	if ( bHelico )  pTurn = bLeft ? table_blupih_turn2r : table_blupih_turn2l;		// it turns to the other side
	else            pTurn = bLeft ? table_blupit_turn2r : table_blupit_turn2l;
	if ( time < nb )  return pTurn[time];
	if ( !bHelico )   return pTurn[nb-1];
	return bLeft ? table_blupih_right[time%8] : table_blupih_left[time%8];
}

#define FIRETURN	12		// steps: then a tank that turns already looks to the other side

// At the end of a step. In the editor, nobody shoots.

void CDecor::FireStep(int i)
{
	MoveObject*	pObject = &m_moveObject[i];
	POINT		pos = pObject->posCurrent;
	int			speed = 55, slime = SlimeGet(pObject);
	BOOL		bLeft;

	if ( m_phase == WM_PHASE_BUILD || pObject->phase < FireGet(pObject) )  return;
	pObject->phase = 0;
	if ( pObject->type == TYPE_BLUPIHELICO )  pos.y += 40;
	else
	{
		bLeft = IsLeft(pObject);
		if ( pObject->step != STEP_ADVANCE && pObject->step != STEP_RECEDE && pObject->time >= FIRETURN )  bLeft = !bLeft;
		pos.x += bLeft ? -30 : 30;
		pos.y += BLUPIOFFY;
		speed  = bLeft ? -5 : 5;
	}
	SlimeUse use(slime);
	if ( ObjectStart(pos, TYPE_BALLE, speed, TRUE) )  PlaySound(SOUND_FIREOK, pos);		// pObject can be another one now
}

/////////////////////////////////////////////////////////////////////////////
// The cannon
//
// Its numbers:
// - icon: ICON_CANNON + its direction. Picture 0 shoots to the right
// - stepAdvance: CANNON_RATE
// - stepRecede: CANNON_EVERY
// - timeStopStart: CANNON_FIRST
// - timeStopEnd: CANNON_TURN, CANNON_AIM and CANNON_FAR, where others have the time that they wait, see SlimeGetStop. The color of
//   its slime is there too. Version 1.74 sees in the same way whether it aims, but doesn't know CANNON_FAR
//
// When the level is played, phase counts the steps to the next shot, and time those to the next turn. After the first shot, step is
// STEP_STOPEND.

#define UPICON		(NBCANNON*3/4)		// the picture of the one that shoots up

int CannonGet(const MoveObject* pObject, int what)
{
	switch ( what )
	{
		case CANNON_WAY:	return (pObject->icon-ICON_CANNON+NBCANNON-UPICON)%NBCANNON;
		case CANNON_TURN:	return (SlimeGetStop(pObject)+NBCANNON/2-1)%NBCANNON-(NBCANNON/2-1);
		case CANNON_EVERY:	return pObject->stepRecede;
		case CANNON_RATE:	return pObject->stepAdvance;
		case CANNON_FIRST:	return pObject->timeStopStart;
		case CANNON_FAR:	return (SlimeGetStop(pObject) < 2*NBCANNON) ? FARUSUAL : min((SlimeGetStop(pObject)/NBCANNON-1)*2, FARMOST);
		case CANNON_AIM:	return SlimeGetStop(pObject) >= NBCANNON;
	}
	return 0;
}

int CannonGetLeast(int what)
{
	if ( what == CANNON_TURN )  return -(NBCANNON/2-1);
	if ( what == CANNON_FAR )   return 2;
	return (what == CANNON_WAY || what == CANNON_FIRST || what == CANNON_AIM) ? 0 : FIRELEAST;
}

int CannonGetMost(int what)
{
	if ( what == CANNON_TURN )  return NBCANNON/2;
	if ( what == CANNON_FAR )   return FARMOST;
	return (what == CANNON_WAY) ? NBCANNON-1 : (what == CANNON_AIM) ? TRUE : FIREMOST;
}

void CannonSet(MoveObject* pObject, int what, int value)
{
	int		stop = SlimeGetStop(pObject);

	value = min(max(value, CannonGetLeast(what)), CannonGetMost(what));
	switch ( what )
	{
		case CANNON_WAY:	pObject->icon = ICON_CANNON+(value+UPICON)%NBCANNON; break;
		case CANNON_TURN:	SlimeSetStop(pObject, (value+NBCANNON)%NBCANNON+stop/NBCANNON*NBCANNON); break;
		case CANNON_EVERY:	pObject->stepRecede = value; break;
		case CANNON_RATE:	pObject->stepAdvance = value; break;
		case CANNON_FIRST:	pObject->timeStopStart = value; break;
		case CANNON_FAR:	if ( stop >= NBCANNON )  SlimeSetStop(pObject, stop%NBCANNON+((value == FARUSUAL) ? 1 : (value+1)/2+1)*NBCANNON); break;
		case CANNON_AIM:	if ( value != (stop >= NBCANNON) )  SlimeSetStop(pObject, stop%NBCANNON+value*NBCANNON); break;
	}
}

void CannonSetAim(MoveObject* pObject, BOOL bAim)
{
	BOOL	bOld = CannonGet(pObject, CANNON_AIM);

	if ( bOld && !bAim )  g_buildCannonFar = CannonGet(pObject, CANNON_FAR);	// if he wants it back
	CannonSet(pObject, CANNON_AIM, bAim);
	if ( !bOld && bAim )  CannonSet(pObject, CANNON_FAR, g_buildCannonFar);
}

static const int	table_bits[NBCANNONVALUE] = { 0, 5, 11, 11, 11, 7, 1 };		// of each number in the key

DWORD64 CannonGetKey(const MoveObject* pObject)
{
	DWORD64	key = 0;
	int		what;

	for ( what=CANNON_TURN ; what<NBCANNONVALUE ; what++ )  key = key<<table_bits[what] | (CannonGet(pObject, what)-CannonGetLeast(what));
	return key+1;
}

void CannonSetKey(MoveObject* pObject, DWORD64 key)
{
	static const int	usual[NBCANNONVALUE] = { 0, 0, FIREUSUAL, FIREUSUAL, FIREUSUAL/2, FARUSUAL, FALSE };
	BOOL	bUsual = (key == 0);
	int		what;

	key --;
	for ( what=NBCANNONVALUE-1 ; what>=CANNON_TURN ; what-- )		// CANNON_AIM before CANNON_FAR
	{
		CannonSet(pObject, what, bUsual ? usual[what] : (int)(key & ((1<<table_bits[what])-1))+CannonGetLeast(what));
		key >>= table_bits[what];
	}
}

// The numbers of the next one that is placed

DWORD64 CannonGetNext()
{
	MoveObject	object;

	ZeroMemory(&object, sizeof(object));
	object.type = TYPE_CANNON;
	CannonSetKey(&object, g_buildCannon);
	return CannonGetKey(&object);
}

int CannonGetIcon(int way, DWORD64 key)
{
	MoveObject	object;

	ZeroMemory(&object, sizeof(object));
	object.type = TYPE_CANNON;
	object.icon = ICON_CANNON;
	CannonSetKey(&object, key);
	CannonSet(&object, CANNON_WAY, way);
	return ObjectGetIcon(&object);
}

// After a level has been read: nothing in it can be wrong.

void CannonCheck(MoveObject* pObject)
{
	int		what;

	pObject->channel = CHOBJECT;
	pObject->posEnd  = pObject->posStart;
	pObject->icon    = ICON_CANNON+max(pObject->icon-ICON_CANNON, 0)%NBCANNON;
	for ( what=0 ; what<NBCANNONVALUE ; what++ )  CannonSet(pObject, what, CannonGet(pObject, what));
}

// Left and right change places. One that turns to the right turns to the left then.

void CannonMirror(MoveObject* pObject)
{
	CannonSet(pObject, CANNON_WAY, (NBCANNON-CannonGet(pObject, CANNON_WAY))%NBCANNON);
	if ( CannonGet(pObject, CANNON_TURN) != NBCANNON/2 )  CannonSet(pObject, CANNON_TURN, -CannonGet(pObject, CANNON_TURN));
}

/////////////////////////////////////////////////////////////////////////////

#define COSONE		1024
#define MUZZLE		28			// from its middle: here the shot begins
#define SHOTX		32			// the middle of a shot in its picture
#define SHOTY		19
#define SHOTSTEP	4			// pixels
#define SHOTEND		8			// it ends so far before the wall, or the shot would be in it

static const short	table_cos[NBCANNON] =
{
	1024, 989, 887, 724, 512, 265, 0, -265, -512, -724, -887, -989, -1024, -989, -887, -724, -512, -265, 0, 265, 512, 724, 887, 989,
};

#define AIMSTEP		2			// so fast does it turn to him

// The place at the other end of a way. (dx, dy) has the length COSONE.

static POINT Along(POINT pos, POINT way, int dist)
{
	return POINT(pos.x+way.x*dist/COSONE, pos.y+way.y*dist/COSONE);
}

static POINT GetWay(int picture)
{
	picture = (picture%NBCANNON+NBCANNON)%NBCANNON;
	return POINT(table_cos[picture%NBCANNON], table_cos[(picture+UPICON)%NBCANNON]);
}

static DWORD GetFar(POINT a, POINT b, int most)
{
	return (abs(a.x-b.x) > most || abs(a.y-b.y) > most) ? most*most+1 : (a.x-b.x)*(a.x-b.x)+(a.y-b.y)*(a.y-b.y);
}

// The nearest Blupi: his middle. Nobody looks for those who are invisible, or who have just had an accident. most: pixels. Whoever
// is farther away is none of its business.

BOOL CDecor::CannonFind(POINT middle, int most, POINT* pTo)
{
	static const POINT	half = { DIMBLUPIX/2, DIMBLUPIY/2 };
	CoopSample	sample;
	POINT		pos;
	DWORD		best = most*most+1, far_;
	int			i;

	if ( m_blupiFocus && !m_blupiHide && ShareHasBody() )
	{
		*pTo = m_blupiPos+half;
		best = min(GetFar(*pTo, middle, most), best);
	}
	for ( i=0 ; i<MAXCOOP && CoopIsRunning() ; i++ )
	{
		if ( i == CoopGetSelf() || !CoopGetBlupi(i, &pos, &sample) || sample.bodyLeft == 0 || sample.sec == SEC_HIDE )  continue;
		pos  = pos+half;
		far_ = GetFar(pos, middle, most);
		if ( far_ >= best )  continue;
		best = far_;
		*pTo = pos;
	}
	return best <= (DWORD)(most*most);
}

static POINT GetMiddle(const MoveObject* pObject)
{
	return POINT(pObject->posCurrent.x+DIMOBJX/2, pObject->posCurrent.y+DIMOBJY/2);
}

// way: see GetWay. The shot flies until something is in its way.

void CDecor::CannonShoot(int i, POINT way)
{
	POINT	middle = GetMiddle(&m_moveObject[i]), pos, cel;
	int		dist;

	for ( dist=MUZZLE ; ; dist+=SHOTSTEP )
	{
		pos = Along(middle, way, dist);
		cel = POINT(pos.x/DIMOBJX, pos.y/DIMOBJY);
		if ( pos.x < 0 || pos.y < 0 || !IsValidCel(cel) || IsBlocIcon(m_decor[cel.x][cel.y].icon) )  break;
		SetBalleTraj(cel);
	}
	dist -= SHOTEND;
	if ( dist < MUZZLE+SHOTEND )  return;		// this close to a wall, it can't shoot
	SlimeUse use(SlimeGet(&m_moveObject[i]));
	pos = Along(middle, way, MUZZLE);
	cel = Along(middle, way, dist);
	pos = POINT(pos.x-SHOTX, pos.y-SHOTY);
	if ( ShotStart(pos, POINT(cel.x-SHOTX, cel.y-SHOTY), dist-MUZZLE) )  PlaySound(SOUND_FIREOK, pos);
}

// It turns to him, and only shoots when it has reached him. Then the shot goes exactly to where he is. If nobody is there, it waits,
// and begins like at first when somebody comes.

void CDecor::CannonAim(int i)
{
	MoveObject*	pObject = &m_moveObject[i];
	POINT		middle = GetMiddle(pObject), to, way;
	int			now = (pObject->icon-ICON_CANNON+NBCANNON)%NBCANNON, j, turn, sum, best = 0, want = 0, limit, most = CannonGet(pObject, CANNON_FAR);
	double		length;

	if ( !CannonFind(middle, (most == FARUSUAL) ? 1000 : most*DIMOBJX/2, &to) )
	{
		pObject->phase = 0;
		pObject->step  = STEP_STOPSTART;
		return;
	}
	to = to-middle;
	if ( to.x == 0 && to.y == 0 )  to = GetWay(now);		// he is in front of it
	for ( j=0 ; j<NBCANNON ; j++ )
	{
		way = GetWay(j);
		sum = way.x*to.x+way.y*to.y;
		if ( j > 0 && sum <= best )  continue;
		best = sum;
		want = j;
	}
	turn = (want-now+NBCANNON+NBCANNON/2)%NBCANNON-NBCANNON/2;
	pObject->icon = ICON_CANNON+(now+min(max(turn, -AIMSTEP), AIMSTEP)+NBCANNON)%NBCANNON;
	limit = CannonGet(pObject, (pObject->step == STEP_STOPEND) ? CANNON_RATE : CANNON_FIRST);
	if ( pObject->phase < limit )  return;
	pObject->phase = limit;
	if ( abs(turn) > AIMSTEP )  return;
	pObject->phase = 0;
	pObject->step  = STEP_STOPEND;
	length = sqrt((double)(to.x*to.x+to.y*to.y));
	CannonShoot(i, POINT((int)(to.x*COSONE/length), (int)(to.y*COSONE/length)));
}

void CDecor::CannonStep(int i)
{
	MoveObject*	pObject = &m_moveObject[i];

	pObject->channel = CHOBJECT;
	if ( m_phase == WM_PHASE_BUILD )  return;
	if ( CannonGet(pObject, CANNON_AIM) )
	{
		CannonAim(i);
		return;
	}
	if ( CannonGet(pObject, CANNON_TURN) != 0 && ++pObject->time >= CannonGet(pObject, CANNON_EVERY) )
	{
		pObject->time = 0;
		CannonSet(pObject, CANNON_WAY, (CannonGet(pObject, CANNON_WAY)+CannonGet(pObject, CANNON_TURN)+NBCANNON)%NBCANNON);
	}
	if ( pObject->phase < CannonGet(pObject, (pObject->step == STEP_STOPEND) ? CANNON_RATE : CANNON_FIRST) )  return;
	pObject->phase = 0;
	pObject->step  = STEP_STOPEND;
	CannonShoot(i, GetWay(pObject->icon-ICON_CANNON));
}
