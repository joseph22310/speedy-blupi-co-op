// Submarine.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include "custom.h"
#include "deccustom.h"
#include "lightning.h"
#include "def.h"
#include "electric.h"
#include "game.h"
#include "misc.h"
#include "obstacle.h"
#include "paint.h"
#include "pixmap.h"
#include "record.h"
#include "sound.h"
#include "submarine.h"

// See submarine.h.

#define SUBMOST		10				// how fast it goes to the sides, and up and down
#define SUBMOSTY	8
#define SUBBUBBLE	50				// steps from one bubble to the next one

BOOL SubIs(const MoveObject* pObject)
{
	return pObject->type == TYPE_HELICO && ObjectGetKind(pObject) == OBJECT_OTHER;
}

BOOL SubIsIcon(int icon)
{
	return icon >= 61 && icon <= 75;
}

/////////////////////////////////////////////////////////////////////////////
// Where it can be

// Blupi is here: a helicopter would explode, see the end of BlupiStep.

BOOL CDecor::SubIsWater(POINT pos)
{
	if ( pos.x < 0 || pos.y < 0 || pos.x+DIMBLUPIX/2 >= g_celX*DIMOBJX || pos.y+DIMOBJY > g_celY*DIMOBJY )  return FALSE;
	return IsSurfWater(pos) || IsDeepWater(pos);
}

// In the water, and its middle too: it doesn't come out at the sides or below.

BOOL CDecor::SubIsPlace(POINT pos)
{
	return SubIsWater(pos) && !IsOutWater(pos);
}

BOOL CDecor::SubIsFree(POINT pos)
{
	int		detectIcon = m_detectIcon;
	BOOL	bFree = SubIsPlace(pos) && !DecorDetect(BlupiRect(pos));

	m_detectIcon = detectIcon;
	return bFree;
}

// It is an object now: Blupi has got out of it, or another player has. What isn't in the water is a helicopter.

void CDecor::SubAdapt(MoveObject* pObject)
{
	if ( pObject->type == TYPE_HELICO && SubIsWater(POINT(pObject->posCurrent.x, pObject->posCurrent.y+BLUPIFLOOR)) )  ObjectSetRaw(pObject, OBJECT_OTHER);
}

/////////////////////////////////////////////////////////////////////////////
// In and out

void CDecor::SubEnter(int num)
{
	POINT	pos = POINT(m_moveObject[num].posCurrent.x, m_moveObject[num].posCurrent.y+BLUPIFLOOR);
	BOOL	bNage = m_blupiNage, bSurf = m_blupiSurf;

	if ( IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase || m_blupiSuspend || !m_blupiFocus || m_blupiPosHelico.x != -1 )  return;
	m_blupiHelico = VEHICLE_SUB;		// it is wider than he is
	m_blupiNage = m_blupiSurf = FALSE;
	if ( !SubIsFree(pos) )  pos = m_blupiPos;
	if ( !SubIsFree(pos) )
	{
		m_blupiHelico = FALSE;
		m_blupiNage   = bNage;
		m_blupiSurf   = bSurf;
		return;
	}
	if ( !ShareIsEndless(num) )  ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
	StopBlupi();
	m_blupiPos     = pos;
	m_blupiAir     = FALSE;
	m_blupiVitesse = POINT(0, 0);
	m_scrollAdd    = POINT(0, 0);
	m_slimeRide    = 0;
	m_jauges[JAUGE_AIR].SetHide(TRUE);
	if ( m_blupiCloud || m_blupiHide )
	{
		m_blupiCloud = FALSE;
		m_blupiHide  = FALSE;
		m_jauges[JAUGE_POWER].SetHide(TRUE);
	}
	PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
}

// Does he touch it (-1: any submarine)? It is higher than a helicopter: who has got out and jumps is still in front of it when
// he is far enough away for the original.

BOOL CDecor::SubIsNear(int num)
{
	RECT	rect, sub, dest;
	int		i;

	rect = BlupiRect(m_blupiPos);
	rect.left  = m_blupiPos.x+14;
	rect.right = m_blupiPos.x+DIMBLUPIX-14;
	for ( i=(num == -1) ? 0 : num ; i<((num == -1) ? g_nbPlace : num+1) ; i++ )
	{
		if ( !SubIs(&m_moveObject[i]) )  continue;
		sub.left   = m_moveObject[i].posCurrent.x+16;
		sub.right  = m_moveObject[i].posCurrent.x+DIMBLUPIX-16;
		sub.top    = m_moveObject[i].posCurrent.y+14;
		sub.bottom = m_moveObject[i].posCurrent.y+DIMBLUPIY+2;
		if ( IntersectRect(&dest, &rect, &sub) )  return TRUE;
	}
	return FALSE;
}

// Down on the ground, or a jump at the surface. The key has to be pressed again: who dives to the ground stays in it.

void CDecor::SubLeave()
{
	int		key = m_keyPress & ~m_lastKeyPress;
	RECT	left = { m_blupiPos.x+20, m_blupiPos.y+DIMBLUPIY-2, m_blupiPos.x+22, m_blupiPos.y+DIMBLUPIY };
	RECT	right = { m_blupiPos.x+DIMBLUPIX-22, m_blupiPos.y+DIMBLUPIY-2, m_blupiPos.x+DIMBLUPIX-20, m_blupiPos.y+DIMBLUPIY };
	BOOL	bLeave = FALSE;

	if ( m_blupiHelico != VEHICLE_SUB || !m_blupiFocus || m_blupiAction == ACTION_TURN || !SubIsPlace(m_blupiPos) )  return;
	if ( key & KEY_DOWN )  bLeave = DecorDetect(left) && DecorDetect(right);
	if ( key & KEY_JUMP )  bLeave |= m_blupiPos.y%DIMOBJY == DIMOBJY-BLUPISURF && IsOutWater(POINT(m_blupiPos.x, m_blupiPos.y-DIMBLUPIY));
	if ( !bLeave )  return;
	ShareGetOut(POINT(m_blupiPos.x, m_blupiPos.y-BLUPIFLOOR), TYPE_HELICO);
	StopVehicleSound();
	m_blupiHelico    = FALSE;
	StopBlupi(TRUE);
	m_blupiVitesse   = POINT(0, 0);
	m_blupiPosHelico = m_blupiPos;
	if ( IsSurfWater(m_blupiPos) )
	{
		m_blupiSurf = TRUE;
	}
	else
	{
		m_blupiNage  = TRUE;
		m_blupiLevel = 100;
		m_jauges[JAUGE_AIR].SetLevel(m_blupiLevel);
		m_jauges[JAUGE_AIR].SetType(2);
		m_jauges[JAUGE_AIR].SetHide(FALSE);
	}
	PlaySound(SOUND_JEEPSTOP, m_blupiPos);
}

// It goes up in smoke. What happens to Blupi is up to the one who calls it.

void CDecor::SubExplode()
{
	StopVehicleSound();
	m_blupiHelico = FALSE;
	ObjectStart(POINT(m_blupiPos.x-34, m_blupiPos.y-34), TYPE_EXPLO2, 0, TRUE);
	m_decorAction = 1;
	m_decorPhase  = 0;
	PlaySound(SOUND_BOUM, m_blupiPos);
}

void CDecor::SubDie(int stat)
{
	BlupiDead(ACTION_CLEAR1, -1);
	RecordDied(stat);
}

// Deadly blocks. There is no water where they are, so it can only touch them from the side, or from above or below.

void CDecor::SubTouch()
{
	int		x, y;

	if ( !m_blupiFocus || m_blupiShield || m_bSuperBlupi )  return;
	for ( y=max(m_blupiPos.y-4, 0)/DIMOBJY ; y<=(m_blupiPos.y+DIMBLUPIY-8)/DIMOBJY && y<g_celY ; y++ )
	{
		for ( x=(m_blupiPos.x+12)/DIMOBJX ; x<=(m_blupiPos.x+DIMBLUPIX-12)/DIMOBJX && x<g_celX ; x++ )
		{
			switch ( m_decor[x][y].icon )
			{
				case 68:
				case CEL_LAVAFIRST:
					SubDie(STAT_DIEDLAVA);
					return;

				case 378:
					SubDie(STAT_DIEDSAW);
					return;

				case 404:
					SlimeDie();
					return;

				case ICON_FIELD:
					ElectricDie(FALSE);
					return;

				case 305: case ICON_LIGHTNINGMORE+1: case ICON_LIGHTNINGMORE+3: case ICON_LIGHTNINGMORE+5:
					if ( !BlitzActif(POINT(x, y)) )  break;
					ElectricDie(FALSE);
					return;

				case 317:
					if ( m_time/3%10 > 2 )  break;		// see IsEcraseur
					SubDie(STAT_DIEDBOMB);
					return;
			}
			if ( m_decor[x][y].icon >= 126 && m_decor[x][y].icon <= 137 )
			{
				SubDie(STAT_DIEDFAN);
				return;
			}
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// On its way

static int Slower(int speed)
{
	return (speed > 0) ? speed-1 : (speed < 0) ? speed+1 : 0;
}

// bSpeed: the speed to the sides can change now, see BlupiStep.

void CDecor::SubMove(POINT* pEnd, BOOL bSpeed)
{
	int		way = ((m_keyPress & KEY_RIGHT) != 0) - ((m_keyPress & KEY_LEFT) != 0);
	int		wayY = (m_keyPress & (KEY_UP|KEY_JUMP)) ? -1 : ((m_keyPress & KEY_DOWN) != 0);

	if ( !m_blupiFocus )  return;
	if ( g_bStepBegin )
	{
		if ( (way != 0 || wayY != 0) && m_bJeepStop )
		{
			StopSound(SOUND_JEEPLOW);
			PlaySound(SOUND_JEEPHIGH, m_blupiPos, TRUE);
		}
		if ( way == 0 && wayY == 0 && m_bJeepMarch )
		{
			StopSound(SOUND_JEEPHIGH);
			PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
		}
	}
	if ( m_blupiAction != ACTION_TURN && m_blupiAction != ACTION_MARCH )		// it always hovers, on the ground too
	{
		m_blupiAction = ACTION_MARCH;
		m_blupiPhase  = 0;
	}
	if ( bSpeed )
	{
		if ( way == 0 )  m_blupiVitesse.x = Slower(m_blupiVitesse.x);
		else             m_blupiVitesse.x = max(-SUBMOST, min(m_blupiVitesse.x+((m_blupiVitesse.x*way < 0) ? 2*way : way), SUBMOST));
	}
	if ( g_bStepBegin )
	{
		if ( wayY == 0 )  m_blupiVitesse.y = Slower(m_blupiVitesse.y);
		else              m_blupiVitesse.y = max(-SUBMOSTY, min(m_blupiVitesse.y+((m_blupiVitesse.y*wayY < 0) ? 2*wayY : wayY), SUBMOSTY));
		if ( m_time%SUBBUBBLE == 0 )  MoveObjectBlup(m_blupiPos);
	}
	pEnd->x += StepPart(m_blupiVitesse.x);
	pEnd->y += StepPart(m_blupiVitesse.y);
}

// The fire key: a ball of slime from its front, if Blupi has some. It is like in the tank.

#define SUBGUNX		35
#define SUBGUNY		14
#define SUBPUSH		6				// it gets so much slower

void CDecor::SubShoot()
{
	int		way = (m_blupiDir == DIR_LEFT) ? -1 : 1;

	if ( !(m_keyPress & KEY_FIRE) || !m_blupiFocus || m_blupiTimeFire != 0 || m_blupiAction == ACTION_TURN )  return;
	if ( m_blupiBullet == 0 )
	{
		if ( g_bStepBegin || !(m_lastKeyPress & KEY_FIRE) )  PlaySound(SOUND_FIREKO, m_blupiPos);
		return;
	}
	SlimeUse	slime(SlimeGetShot());
	if ( !ObjectStart(POINT(m_blupiPos.x+way*SUBGUNX, m_blupiPos.y+SUBGUNY), TYPE_BALLE, way*5, TRUE) )  return;
	PlaySound(SOUND_FIREOK, m_blupiPos);
	m_blupiVitesse.x -= way*SUBPUSH;
	m_blupiTimeFire = 10;
	m_blupiBullet --;
	RecordCount(STAT_SHOTS);
}

// This is as far as the walls let it go. It also stays in the water. wanted: where it would be without the walls.

void CDecor::SubLimit(POINT wanted, POINT* pEnd)
{
	POINT	pos = m_blupiPos, to = *pEnd;
	int		way;

	if ( !FlyIsOn() && SubIsPlace(pos) && !SubIsPlace(to) )
	{
		for ( way=(to.x > pos.x) ? 1 : -1 ; pos.x != to.x && SubIsPlace(POINT(pos.x+way, pos.y)) ; pos.x += way );
		for ( way=(to.y > pos.y) ? 1 : -1 ; pos.y != to.y && SubIsPlace(POINT(pos.x, pos.y+way)) ; pos.y += way );
		*pEnd = SubIsFree(pos) ? pos : m_blupiPos;
	}
	if ( pEnd->x == m_blupiPos.x && wanted.x != m_blupiPos.x )  m_blupiVitesse.x = 0;
	if ( pEnd->y == m_blupiPos.y && wanted.y != m_blupiPos.y )  m_blupiVitesse.y = 0;
}

/////////////////////////////////////////////////////////////////////////////
// Blupi in it: behind the glass, his usual picture

void CDecor::SubDraw(CPixmap* pPixmap, int dest, int channel, int icon, POINT pos)
{
	static const int	table_blupi[NBSUBANGLE] = { 0, 1, 1, 2, 3, 3, 4 };
	int		angle = (icon >= 71) ? icon-71+1 : (icon >= 66) ? NBSUBANGLE-1 : 0;
	int		screw = ICON_SUBMARINE+angle*NBSUBSCREW+m_time%NBSUBSCREW;

	if ( dest != -1 )			// he can be seen through
	{
		pPixmap->DrawIcon(dest, channel, table_blupi[angle], pos, 1, FALSE);
		pPixmap->DrawIcon(dest, CHOBJECT, screw, pos, 1, FALSE);
		return;
	}
	pPixmap->SlimeIcon(channel, table_blupi[angle], pos, 0);
	pPixmap->QuickIcon(CHOBJECT, screw, pos);
}

/////////////////////////////////////////////////////////////////////////////
// The pictures. The things of the game are drawings of small models in space, so this one is too: it consists of ellipsoids, with
// the light from the left and from above. x goes to the front of the submarine, y down, z to its right side.

#define TRANSPARENT_PIXEL	0x0000FF	// as in custom.cpp
#define CELL				DIMOBJX

#define RED(c)			((int)((c) >> 16) & 0xFF)
#define GREEN(c)		((int)((c) >>  8) & 0xFF)
#define BLUE(c)			((int)( c)        & 0xFF)
#define PIXEL(r,g,b)	(((DWORD)(r) << 16) | ((DWORD)(g) << 8) | (DWORD)(b))

static int Light(int part, double light)		// 1: as it is, 0: black, 2: white
{
	return max(0, min((int)((light <= 1) ? part*light : part+(255-part)*(light-1)), 255));
}

static DWORD Shade(DWORD color, double light)
{
	return PIXEL(Light(RED(color), light), Light(GREEN(color), light), Light(BLUE(color), light));
}

struct Part
{
	double	cx, cy, cz;				// where it is
	double	rx, ry, rz;				// how large
	DWORD	color;
	double	turn;					// around x, in degrees
};

#define SUBHULL		0				// in table_part: it has windows and a stripe
#define SUBSCREW	9				// the first blade of the screw

static const Part	table_part[] =
{
	{ 0.5,   0,    0,	25.5, 12.5, 19.5, 0xF07818, 0 },		// the hull
	{   1, -9.5,  0,	19,   4,  20,	0xD8DCE4, 0 },		// the ring below the dome
	{   0,  12,   10,	19,   2.6,  4,	0x707888, 0 },		// two runners
	{   0,  12,  -10,	19,   2.6,  4,	0x707888, 0 },
	{   0,   9,    0,	18,   5,  14,	0xC8C4BC, 0 },		// what is between them
	{ -20,   0,    0,	 5,  13,  1.8,	0xC85008, 0 },		// the fins
	{ -20,   0,    0,	 5,  1.8,  21,	0xC85008, 0 },
	{  24,   1,    0,	3.6, 3.6, 3.6,	0xFFF8B0, 0 },		// the lamp
	{ -25,   0,    0,	3.5, 2.4, 2.4,	0x909AA8, 0 },		// the axle
	{ -27.5, 0,    0,	1.3,  7.5, 2.4,	0xC0C8D4, 0 },		// the screw
	{ -27.5, 0,    0,	1.3,  7.5, 2.4,	0xC0C8D4, 120 },
	{ -27.5, 0,    0,	1.3,  7.5, 2.4,	0xC0C8D4, 240 },
};
#define NBPART		(sizeof(table_part)/sizeof(table_part[0]))

#define SUBMIDY		45				// where its middle is in the picture
#define SUBHIGH		17				// nothing is so far above it
#define SUBFINE		3				// so many points in x and in y for each pixel
#define DOMEX		18				// the dome: half of its width
#define DOMEY		29				// its height
#define DOMEMID		35				// where it stands on the ring

// The color of the hull at a place of it.

static DWORD HullColor(double x, double y, DWORD color)
{
	static const double	window[2] = { -11, 11 };
	double	far_;
	int		i;

	for ( i=0 ; i<2 ; i++ )
	{
		far_ = (x-window[i])*(x-window[i]) + (y-0.5)*(y-0.5);
		if ( far_ < 2.6*2.6 )  return 0x305890;
		if ( far_ < 4.3*4.3 )  return 0xD8DCE4;
	}
	return (y > 6) ? 0xF0ECE0 : color;
}

// What is seen at a place of the picture: its color, or FALSE. The angle: 0 to the right, 90 to the front, 180 to the left.

struct View
{
	double	co, si;						// of the angle
	double	turn[NBPART][2];			// of the parts, the same
};

static void ViewSet(View* pView, double angle, int frame)
{
	double	turn;
	int		i;

	pView->co = cos(angle*0.0174533);
	pView->si = sin(angle*0.0174533);
	for ( i=0 ; i<NBPART ; i++ )
	{
		turn = table_part[i].turn;
		if ( i >= SUBSCREW )  turn += frame*120.0/NBSUBSCREW;
		pView->turn[i][0] = cos(turn*0.0174533);
		pView->turn[i][1] = sin(turn*0.0174533);
	}
}

static BOOL ViewGet(const View* pView, double px, double py, DWORD* pColor)
{
	const Part*	pPart;
	double	o[3], d[3], n[3], r[3], ct, st, a, b, c, t, best = -1e9, light, len, ny, nz, x, y;
	DWORD	color;
	int		i, k;

	for ( i=0 ; i<NBPART ; i++ )
	{
		pPart = &table_part[i];
		ct = pView->turn[i][0];
		st = pView->turn[i][1];
		// The line of sight in the space of the part. It goes to the viewer.
		o[0] = px*pView->co-pPart->cx;
		ny   = py-pPart->cy;
		nz   = -px*pView->si-pPart->cz;
		o[1] = ny*ct+nz*st;
		o[2] = -ny*st+nz*ct;
		d[0] = pView->si;
		d[1] = pView->co*st;
		d[2] = pView->co*ct;
		r[0] = pPart->rx;
		r[1] = pPart->ry;
		r[2] = pPart->rz;
		for ( k=0, a=b=0, c=-1 ; k<3 ; k++ )
		{
			a += d[k]*d[k]/(r[k]*r[k]);
			b += o[k]*d[k]/(r[k]*r[k]);
			c += o[k]*o[k]/(r[k]*r[k]);
		}
		if ( b*b < a*c )  continue;
		t = (-b+sqrt(b*b-a*c))/a;
		if ( t <= best )  continue;
		best = t;
		for ( k=0, len=0 ; k<3 ; k++ )
		{
			n[k] = (o[k]+t*d[k])/(r[k]*r[k]);
			len += n[k]*n[k];
		}
		len = sqrt(len);
		x  = o[0]+t*d[0]+pPart->cx;
		y  = o[1]+t*d[1];
		ny = (n[1]*ct-n[2]*st)/len;					// back to the space of the picture
		nz = (n[1]*st+n[2]*ct)/len;
		a  = n[0]/len*pView->co-nz*pView->si;
		c  = n[0]/len*pView->si+nz*pView->co;
		light   = max(0.0, -0.40*a-0.62*ny+0.68*c);
		color   = (i == SUBHULL) ? HullColor(x, y, pPart->color) : pPart->color;
		*pColor = Shade(color, (light > 0.95) ? 1+(light-0.95)*9 : 0.34+0.70*light);
	}
	return best > -1e9;
}

static void SubDrawHull(DWORD cell[CELL][CELL], double angle, int frame)
{
	View	view;
	DWORD	color;
	int		x, y, i, nb, red, green, blue;

	ViewSet(&view, angle, frame);
	for ( y=SUBMIDY-SUBHIGH ; y<CELL ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			for ( i=nb=red=green=blue=0 ; i<SUBFINE*SUBFINE ; i++ )
			{
				if ( !ViewGet(&view, x+(i%SUBFINE+0.5)/SUBFINE-DIMBLUPIX/2, y+(i/SUBFINE+0.5)/SUBFINE-SUBMIDY, &color) )  continue;
				red   += RED(color);
				green += GREEN(color);
				blue  += BLUE(color);
				nb ++;
			}
			if ( nb*2 >= SUBFINE*SUBFINE )  cell[y][x] = PIXEL(red/nb, green/nb, blue/nb);
		}
	}
}

// The glass: only its edge and its reflections, because Blupi is seen through it. If nobody is in there, all of it.

static void SubDrawDome(DWORD cell[CELL][CELL], double angle, BOOL bEmpty)
{
	double	cx = DIMBLUPIX/2+cos(angle*0.0174533), dx, dy, far_, thick;
	int		x, y;

	for ( y=DOMEMID-DOMEY ; y<DOMEMID ; y++ )
	{
		for ( x=0 ; x<CELL ; x++ )
		{
			if ( cell[y][x] != TRANSPARENT_PIXEL )  continue;		// the hull is in front of it
			dx   = (x+0.5-cx)/DOMEX;
			dy   = (y+0.5-DOMEMID)/DOMEY;
			far_ = sqrt(dx*dx+dy*dy);
			if ( far_ > 1 )  continue;
			thick = 1.0/DOMEX;
			if ( far_ > 1-thick*1.2 )       cell[y][x] = (dx+dy < -0.6) ? 0xF4FCFF : 0x98C8E0;
			else if ( far_ > 0.74 && far_ < 0.86 && dx < -0.30 && dy < -0.36 )  cell[y][x] = 0xF4FCFF;		// the light from the left
			else if ( bEmpty )              cell[y][x] = Shade(0x78B8E0, 0.62+0.30*(-dy)-0.18*dx);
		}
	}
}

// All pictures: from the right side over the front to the left side, each one with some places of the screw, and the empty one.

void SubGetPicture(int rank, DWORD cell[DIMOBJY][DIMOBJX])
{
	double	angle = (rank < NBSUBANGLE*NBSUBSCREW) ? rank/NBSUBSCREW*180.0/(NBSUBANGLE-1) : 0;

	int		x, y;

	for ( y=0 ; y<CELL ; y++ )  for ( x=0 ; x<CELL ; x++ )  cell[y][x] = TRANSPARENT_PIXEL;
	SubDrawHull(cell, angle, rank%NBSUBSCREW);
	SubDrawDome(cell, angle, rank >= NBSUBANGLE*NBSUBSCREW);
}
