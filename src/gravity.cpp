// Gravity.cpp
//

#include <windows.h>
#include <math.h>
#include <vector>
#include "buildview.h"
#include "cheats.h"
#include "chestdoor.h"
#include "coop.h"
#include "custom.h"
#include "decor.h"
#include "def.h"
#include "dectables.h"
#include "electric.h"
#include "game.h"
#include "gravity.h"
#include "mapfile.h"
#include "misc.h"
#include "obstacle.h"
#include "paint.h"
#include "pixmap.h"
#include "share.h"
#include "sound.h"
#include "step.h"
#include "submarine.h"
#include "view.h"
#include "watch.h"

static int		g_way = GRAVITY_NONE;	// where he falls to. NONE: no field
static int		g_pull = GRAVITY_NONE;	// where he is only pulled to
static BOOL		g_bFrame = FALSE;	// he is upside down and on foot, and BlupiStep is at work, see gravity.h
static int		g_local = GRAVITY_NONE;	// the whole level is turned
static BOOL		g_bHigh = FALSE;	// see GravityIsHigh
static BOOL		g_bSwap;			// the keys for up and down are exchanged
static int		g_keys, g_lastKeys;	// those that are really pressed, with g_local
static int		g_soundTime;		// when one could hear it

#define SOUNDWAIT		30				// steps: at the open end of a field, he can go up and down all the time
#define KEYWAY			(KEY_UP|KEY_DOWN|KEY_LEFT|KEY_RIGHT)

static BOOL IsSide(int way)
{
	return way == GRAVITY_RIGHT || way == GRAVITY_LEFT;
}

BOOL GravityIsUp()
{
	return g_bFrame;
}

int GravityLocal()
{
	return g_local;
}

BOOL GravityIsHigh()
{
	return g_bHigh;
}

int GravityWay(int way)
{
	return g_bFrame ? -way : way;
}

int GravityFoot()
{
	return g_bFrame ? UPFOOT : DIMBLUPIY;
}

int GravityShift()
{
	return g_bFrame ? UPSHIFT : 0;
}

BOOL GravityIsVehicle(int type)
{
	return type == TYPE_HELICO || type == TYPE_OVER || type == TYPE_JEEP || type == TYPE_TANK || type == TYPE_SKATE;
}

void GravityBand(RECT* pRect, int y, int top, int bottom)
{
	pRect->top    = y + (g_bFrame ? UPMIRROR-bottom : top);
	pRect->bottom = y + (g_bFrame ? UPMIRROR-top : bottom);
}

/////////////////////////////////////////////////////////////////////////////
// The turned level
//
// Its cells are those of the real one. So its size counts in whole cells, also in a level with the height of the picture.

#define WIDTH		(g_celX*DIMOBJX)
#define HEIGHT		(g_celY*DIMOBJY)

POINT GravityPixel(POINT pos)
{
	if ( g_local == GRAVITY_UP )     return POINT(pos.x, HEIGHT-1-pos.y);
	if ( g_local == GRAVITY_RIGHT )  return POINT(pos.y, pos.x);
	if ( g_local == GRAVITY_LEFT )   return POINT(WIDTH-1-pos.y, pos.x);
	return pos;
}

void GravityRect(RECT* pRect)
{
	RECT	rect = *pRect;

	if ( g_local == GRAVITY_UP )     SetRect(pRect, rect.left, HEIGHT-rect.bottom, rect.right, HEIGHT-rect.top);
	if ( g_local == GRAVITY_RIGHT )  SetRect(pRect, rect.top, rect.left, rect.bottom, rect.right);
	if ( g_local == GRAVITY_LEFT )   SetRect(pRect, WIDTH-rect.bottom, rect.left, WIDTH-rect.top, rect.right);
}

// The middle of his body is at (30, 34.5), and stays where it is.

static POINT PlaceToReal(int way, POINT pos)
{
	if ( way == GRAVITY_UP )     return POINT(pos.x, HEIGHT-UPPICTURE-pos.y);
	if ( way == GRAVITY_RIGHT )  return POINT(pos.y+4, pos.x-4);
	if ( way == GRAVITY_LEFT )   return POINT(WIDTH-DIMOBJX-pos.y, pos.x-4);
	return pos;
}

static POINT PlaceToLocal(int way, POINT pos)
{
	if ( way == GRAVITY_UP )     return POINT(pos.x, HEIGHT-UPPICTURE-pos.y);
	if ( way == GRAVITY_RIGHT )  return POINT(pos.y+4, pos.x-4);
	if ( way == GRAVITY_LEFT )   return POINT(pos.y+4, WIDTH-DIMOBJX-pos.x);
	return pos;
}

static POINT SpeedToReal(int way, POINT speed)
{
	if ( way == GRAVITY_UP )     return POINT(speed.x, -speed.y);
	if ( way == GRAVITY_RIGHT )  return POINT(speed.y, speed.x);
	if ( way == GRAVITY_LEFT )   return POINT(-speed.y, speed.x);
	return speed;
}

static POINT SpeedToLocal(int way, POINT speed)
{
	if ( way == GRAVITY_UP )     return POINT(speed.x, -speed.y);
	if ( way == GRAVITY_RIGHT )  return POINT(speed.y, speed.x);
	if ( way == GRAVITY_LEFT )   return POINT(speed.y, -speed.x);
	return speed;
}

POINT GravityPlace(POINT pos)
{
	return PlaceToReal(g_local, pos);
}

POINT GravityThing(POINT pos, int x, int y)
{
	if ( g_local == GRAVITY_NONE )  return pos;
	return GravityPixel(POINT(pos.x+x, pos.y+y)) - POINT(x, y);
}

POINT GravityTurnWay(POINT way)
{
	return SpeedToReal(g_bFrame ? GRAVITY_UP : g_local, way);
}

int GravityGetShot(int speed)
{
	return IsSide(g_local) ? speed+((speed < 0) ? -50 : 50) : speed;
}

// The rest of BlupiStep is done in the real level, and not turned. At a wall, his place isn't in the cell like usually.

BOOL GravityIsWall()
{
	return g_bHigh && IsSide(g_way);
}

static POINT GetFeet(POINT pos, int way)
{
	int		x = pos.x+DIMBLUPIX/2, y = pos.y+UPPICTURE/2;

	if ( x < 0 || y < 0 )  return pos;
	if ( IsSide(way) )  pos.x = x/DIMOBJX*DIMOBJX+y%DIMOBJY-DIMBLUPIX/2;	// how far he is along the wall
	pos.y = y/DIMOBJY*DIMOBJY+BLUPIOFFY;
	return pos;
}

POINT GravityCell(POINT pos)
{
	return (g_bHigh && !g_bFrame) ? GetFeet(pos, g_way) : pos;
}

// The same for somebody who isn't there yet, but is about to appear at this place

POINT CDecor::GravityCellThen(POINT pos)
{
	int		way = GravityFindWay(POINT(pos.x+DIMBLUPIX/2, pos.y+UPPICTURE/2), GRAVITY_NONE);

	return (way == GRAVITY_NONE || way == GRAVITY_DOWN || IsDeepWater(pos) || IsSurfWater(pos)) ? pos : GetFeet(pos, way);
}

POINT GravityFloor(POINT pos)
{
	if ( g_local != GRAVITY_NONE )  return GravityPixel(POINT(pos.x+DIMBLUPIX/2, pos.y+DIMBLUPIY));
	if ( g_bHigh && !g_bFrame )
	{
		if ( g_way == GRAVITY_UP )     return POINT(pos.x+DIMBLUPIX/2, pos.y+UPPICTURE-DIMBLUPIY-1);
		if ( g_way == GRAVITY_RIGHT )  return POINT(pos.x-4+DIMBLUPIY, pos.y+4+DIMBLUPIX/2);
		if ( g_way == GRAVITY_LEFT )   return POINT(pos.x+DIMOBJX-1-DIMBLUPIY, pos.y+4+DIMBLUPIX/2);
	}
	return POINT(pos.x+DIMBLUPIX/2, pos.y+GravityFoot());
}

void GravityBody(RECT* pRect, POINT pos)
{
	pRect->left   = pos.x+((g_way == GRAVITY_RIGHT) ? 11-4 : DIMOBJX-DIMBLUPIY+2);
	pRect->right  = pRect->left+DIMBLUPIY-2-11;
	pRect->top    = pos.y+4+16;
	pRect->bottom = pos.y+4+DIMBLUPIX-16;
}

void GravityFront(POINT* pPos, POINT* pStep)
{
	if ( !g_bHigh || g_bFrame )  return;
	pPos->y += UPPICTURE/2;
	if ( IsSide(g_way) )  *pStep = POINT(pStep->y, pStep->x);
}

// At a wall, the player presses the key for where Blupi goes to on the screen. To look up, or to jump higher, it is the one away from
// the wall. Nobody gets out of something with wheels here: it would fall down.

static int TurnKeys(int way, int keys, BOOL bDrive)
{
	int		to = keys & ~KEYWAY;

	if ( way == GRAVITY_UP )  to |= keys & KEYWAY;
	else
	{
		if ( keys & KEY_DOWN )   to |= KEY_RIGHT;
		if ( keys & KEY_UP )     to |= KEY_LEFT;
		if ( keys & KEY_LEFT )   to |= (way == GRAVITY_RIGHT) ? KEY_UP : KEY_DOWN;
		if ( keys & KEY_RIGHT )  to |= (way == GRAVITY_RIGHT) ? KEY_DOWN : KEY_UP;
	}
	return bDrive ? to & ~(KEY_UP|KEY_DOWN) : to;
}

/////////////////////////////////////////////////////////////////////////////
// For everybody else

int GravityGetWay()
{
	return (g_way == GRAVITY_DOWN) ? GRAVITY_NONE : g_way;
}

BOOL GravityIsHeavy()
{
	return g_way == GRAVITY_DOWN;
}

// A sample has four bits for the engine that he hears. It is never more than one of them, and never one of a helicopter if he is
// turned. So the other numbers can say how he is turned. 15 is the oldest one, upside down on foot.

static const BYTE	table_engine[16][2] =		// the way, and the engine
{
	{ GRAVITY_NONE, 0 }, { GRAVITY_NONE, 1 }, { GRAVITY_NONE, 2 }, { GRAVITY_NONE, 3 },
	{ GRAVITY_NONE, 4 }, { GRAVITY_RIGHT, 4 }, { GRAVITY_LEFT, 4 }, { GRAVITY_RIGHT, 0 },
	{ GRAVITY_NONE, 8 }, { GRAVITY_RIGHT, 8 }, { GRAVITY_LEFT, 8 }, { GRAVITY_LEFT, 0 },
	{ GRAVITY_NONE, 12 }, { GRAVITY_UP, 4 }, { GRAVITY_UP, 8 }, { GRAVITY_UP, 0 },
};

int GravityGetEngines(int way, int engines)
{
	int		i;

	if ( way == GRAVITY_NONE )  return engines;
	for ( i=0 ; i<16 ; i++ )  if ( table_engine[i][0] == way && table_engine[i][1] == engines )  return i;
	return GravityGetEngines(way, 0);
}

int GravityGetSample(const CoopSample* pSample, int* pEngines)
{
	int		i = pSample->flags/COOPFLAG_ENGINE & 15;

	if ( pEngines != NULL )  *pEngines = table_engine[i][1];
	return table_engine[i][0];
}

int CDecor::GravityIsTurned(int player)		// -1: this one
{
	CoopSample	sample;
	POINT		pos;

	if ( player == -1 || player == CoopGetSelf() )  return GravityGetWay();
	return CoopGetBlupi(player, &pos, &sample) ? GravityGetSample(&sample) : GRAVITY_NONE;
}

void GravityFlip(CPixmap* pPixmap, int way, POINT pos)
{
	if ( way == GRAVITY_UP )          pPixmap->SetFlip(FLIP_UP, POINT(0, 2*pos.y+UPPICTURE));
	else if ( way == GRAVITY_RIGHT )  pPixmap->SetFlip(FLIP_RIGHT, POINT(pos.x-pos.y-4, pos.y-pos.x+4));
	else if ( way == GRAVITY_LEFT )   pPixmap->SetFlip(FLIP_LEFT, POINT(pos.x+pos.y+DIMOBJX, pos.y-pos.x+4));
	else                              pPixmap->SetFlip(FLIP_NONE);
}

// He stands there. This point of his picture stays where it is if he is larger or smaller than usual.

#define FEET		(DIMBLUPIY-2)

POINT GravityGetFeet(int way, POINT pos)
{
	if ( way == GRAVITY_UP )     return POINT(pos.x+DIMBLUPIX/2, pos.y+UPPICTURE-FEET);
	if ( way == GRAVITY_RIGHT )  return POINT(pos.x-4+FEET, pos.y+4+DIMBLUPIX/2);
	if ( way == GRAVITY_LEFT )   return POINT(pos.x+DIMOBJX-FEET, pos.y+4+DIMBLUPIX/2);
	return POINT(pos.x+DIMBLUPIX/2, pos.y+FEET);
}

void GravityTurn(int way)
{
	g_way = (way >= GRAVITY_NONE && way < NBGRAVITY) ? way : GRAVITY_NONE;
}

void GravityReset()
{
	g_way = g_pull = g_local = GRAVITY_NONE;
	g_bFrame = g_bHigh = FALSE;
	g_soundTime = -SOUNDWAIT;
}

void GravityState(StateMove move)
{
	int		ways = g_way | g_pull<<8;		// in older recordings, only the first one

	move(&ways, sizeof(ways), 4, FALSE);
	GravityTurn(ways&0xFF);
	g_pull = (ways>>8 > GRAVITY_NONE && ways>>8 < NBGRAVITY) ? ways>>8 : GRAVITY_NONE;
}

GravityStand::GravityStand()
{
	m_bUp    = g_bFrame;
	m_bHigh  = g_bHigh;
	g_bFrame = g_bHigh = FALSE;
}

GravityStand::~GravityStand()
{
	g_bFrame = m_bUp;
	g_bHigh  = m_bHigh;
}

/////////////////////////////////////////////////////////////////////////////
// Where the field is

static const POINT	table_way[NBGRAVITY] = { { 0, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };

static const int	table_machine[NBGRAVITY] = { -1, ICON_GRAVITY, ICON_GRAVITYMORE, ICON_GRAVITYMORE+2, ICON_GRAVITYMORE+1 };

BOOL GravityIsMachine(int icon)
{
	return icon >= ICON_GRAVITY && icon < ICON_GRAVITYMORE+NBGRAVITYMORE;
}

static int GetWay(int icon)
{
	int		way;

	for ( way=NBGRAVITY-1 ; way>0 && table_machine[way]!=icon ; way-- );
	return way;
}

int GravityGetMachine(int icon)
{
	return GetWay(icon);
}

// How many pixels of this cell are free for the field, from the side where it comes in? DIMOBJX: all. What only stops Blupi for a while
// (324) always counts. To the sides, a thin floor is no wall: the field goes on below it.

static int GetFree(const Cellule* pCell, int way)
{
	int		icon = pCell->icon, i, j, nb;
	short*	pQuart;

	if ( icon == -1 || (CellGetPaint(pCell) & PAINT_GHOST) )  return DIMOBJX;
	if ( icon == 68 || icon == CEL_LAVAFIRST )  return 0;
	icon = BlockGetRule(icon);
	if ( icon < 0 || icon >= MAXQUART )  return DIMOBJX;
	pQuart = &table_decor_quart[icon*16];
	for ( i=0 ; i<4 ; i++ )
	{
		nb = 0;
		for ( j=0 ; j<4 ; j++ )
		{
			if ( way == GRAVITY_UP )          nb += pQuart[(3-i)*4+j] != 0;
			else if ( way == GRAVITY_DOWN )   nb += pQuart[i*4+j] != 0;
			else if ( way == GRAVITY_RIGHT )  nb += pQuart[j*4+i] != 0;
			else                              nb += pQuart[j*4+3-i] != 0;
		}
		if ( nb >= (IsSide(way) ? 2 : 1) )  return i*(DIMOBJX/4);
	}
	return DIMOBJX;
}

static BOOL IsMachine(const Cellule* pCell, int way)
{
	return pCell->icon == table_machine[way] && !(CellGetPaint(pCell) & PAINT_GHOST);
}

static int GetLength(const Cellule* pCell)
{
	int		length = CellGetPaint(pCell) >> LENGTHSHIFT;

	return (length == 0) ? GRAVITYMOST : min(length, GRAVITYMOST);
}

// For the editor: how many cells does the field of this machine have at most?

int		g_buildGravity = 0;

int CDecor::GravityGetLength(POINT cel)
{
	return GetLength(&m_decor[cel.x][cel.y]);
}

void CDecor::GravitySetLength(POINT cel, int length)
{
	Cellule*	pCell = &m_decor[cel.x][cel.y];

	if ( !GravityIsMachine(pCell->icon) )  return;
	length = min(max(length, 1), GRAVITYMOST);
	CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_LENGTH) | ((length == GRAVITYMOST) ? 0 : (DWORD)length<<LENGTHSHIFT));
}

// Is a field that goes this way at this place of the level? pMachine: the cell of its machine.

BOOL CDecor::GravityIsAt(POINT pos, int way, POINT* pMachine)
{
	POINT	cel = { pos.x/DIMOBJX, pos.y/DIMOBJY };
	int		i, in;

	if ( pos.x < 0 || pos.y < 0 || cel.x >= g_celX || cel.y >= g_celY )  return FALSE;
	in = IsSide(way) ? pos.x%DIMOBJX : pos.y%DIMOBJY;
	if ( way == GRAVITY_UP || way == GRAVITY_LEFT )  in = DIMOBJX-1-in;		// from the side where the machine is
	if ( in >= GetFree(&m_decor[cel.x][cel.y], way) )  return FALSE;
	for ( i=1 ; i<=GRAVITYMOST ; i++ )
	{
		cel = cel - table_way[way];
		if ( cel.x < 0 || cel.y < 0 || cel.x >= g_celX || cel.y >= g_celY )  return FALSE;
		if ( IsMachine(&m_decor[cel.x][cel.y], way) )
		{
			if ( pMachine != NULL )  *pMachine = cel;
			return i <= GetLength(&m_decor[cel.x][cel.y]);
		}
		if ( GetFree(&m_decor[cel.x][cel.y], way) < DIMOBJX )  return FALSE;
	}
	return FALSE;
}

// The field that counts here. Where two of them meet, he stays with the one where he is.

int CDecor::GravityFindWay(POINT pos, int before)
{
	int		way;

	if ( before != GRAVITY_NONE && GravityIsAt(pos, before) )  return before;
	for ( way=1 ; way<NBGRAVITY ; way++ )  if ( GravityIsAt(pos, way) )  return way;
	return GRAVITY_NONE;
}

// How many pixels long is the field of this machine? pbWall: something is at its end.

int CDecor::GravityGetEnd(POINT cel, int way, BOOL* pbWall)
{
	int		i, free_, length = GetLength(&m_decor[cel.x][cel.y]);

	*pbWall = TRUE;			// the upper edge of the level is like a ceiling, and its sides are like walls
	for ( i=1 ; i<=length ; i++ )
	{
		cel = cel + table_way[way];
		if ( cel.x < 0 || cel.y < 0 || cel.x >= g_celX )  return (i-1)*DIMOBJX;
		if ( cel.y >= g_celY )  break;
		free_ = GetFree(&m_decor[cel.x][cel.y], way);
		if ( free_ < DIMOBJX )  return (i-1)*DIMOBJX+free_;
	}
	*pbWall = FALSE;
	return (i-1)*DIMOBJX;
}

// Somebody appears at this place, and nothing is below him. But he falls to somewhere else, and can stand there.

BOOL CDecor::GravityIsPlace(POINT pos)
{
	POINT	cel;
	BOOL	bWall;
	int		way;

	pos = POINT(pos.x+DIMBLUPIX/2, pos.y+UPPICTURE/2);
	way = GravityFindWay(pos, GRAVITY_NONE);
	if ( way == GRAVITY_NONE || way == GRAVITY_DOWN || !GravityIsAt(pos, way, &cel) )  return FALSE;
	GravityGetEnd(cel, way, &bWall);
	return bWall;
}

/////////////////////////////////////////////////////////////////////////////
// What it does to Blupi

BOOL CDecor::GravityIsBusy()		// he has had an accident, or is at the goal
{
	int		action = m_blupiAction;

	return IsDeadAction(action) || action == ACTION_GLU || action == ACTION_DROWN || action == ACTION_ELECTRO || action == ACTION_WIN || action == ACTION_BYE;
}

BOOL CDecor::GravityCan()
{
	if ( FlyIsOn() || m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiEcrase || m_blupiNage || m_blupiSurf || m_blupiSuspend )  return FALSE;
	return !GravityIsBusy() && !ShareIsWaiting() && !CoopIsWatching();
}

// Without any other key, up and down are where he looks: it is the same direction on the screen as always. With the others, they are
// what the player knows: up for a high jump, down to pull a crate.

static int SwapKeys(int keys)
{
	return (keys & ~(KEY_UP|KEY_DOWN)) | ((keys & KEY_UP) ? KEY_DOWN : 0) | ((keys & KEY_DOWN) ? KEY_UP : 0);
}

// From here on, m_blupiPos is his place in the turned level, and back.

void CDecor::GravityEnter(int way)
{
	if ( way == GRAVITY_NONE || way == GRAVITY_DOWN )  return;
	if ( way == GRAVITY_UP && !m_blupiJeep && !m_blupiTank && !m_blupiSkate )
	{
		g_bFrame = TRUE;
		m_blupiPos.y += UPSHIFT;
		return;
	}
	g_local = way;
	m_blupiPos = PlaceToLocal(way, m_blupiPos);
}

void CDecor::GravityExit()
{
	if ( g_bFrame )  m_blupiPos.y -= UPSHIFT;
	m_blupiPos = PlaceToReal(g_local, m_blupiPos);
	g_bFrame = FALSE;
	g_local  = GRAVITY_NONE;
}

// His body needs another room than before. If there is a block in its way, he goes a bit away from it. FALSE: he would be stuck.

#define FITMOST		12			// pixels

BOOL CDecor::GravityFit(int way)
{
	POINT	pos = m_blupiPos, start;
	int		detectIcon = m_detectIcon, i, x, y;
	BOOL	bFit = FALSE;

	GravityEnter(way);
	start = m_blupiPos;
	for ( i=0 ; i<=FITMOST && !bFit ; i++ )
	{
		for ( y=-i ; y<=i && !bFit ; y++ )
		{
			for ( x=-i ; x<=i && !bFit ; x+=(abs(y) == i || i == 0) ? 1 : 2*i )
			{
				m_blupiPos = POINT(start.x+x, start.y+y);
				bFit = !DecorDetect(BlupiRect(m_blupiPos));
			}
		}
	}
	GravityExit();
	if ( !bFit )  m_blupiPos = pos;
	m_detectIcon = detectIcon;
	return bFit;
}

// He takes his speed with him. If he walks, it counts in steps of two pixels in the air (m_blupiVitesse.y), and in parts of a pixel to
// the sides (m_iceSpeed, see CDecor::IceGetWay).

#define SPEEDMOST	20
#define SPEEDSKATE	15		// so fast does the skateboard drive

static int Limit(int speed, int most=SPEEDMOST)
{
	return max(-most, min(speed, most));
}

void CDecor::GravityKeepSpeed(int from, int to)
{
	POINT	speed = { 0, 0 };		// pixels in a step, in the real level

	if ( IsSide(from) == IsSide(to) || m_blupiJeep || m_blupiTank )  return;	// they always count in pixels
	if ( m_blupiSkate )
	{
		if ( IsSide(to) )  m_blupiVitesse = POINT(Limit(m_blupiVitesse.x/2), Limit(m_blupiVitesse.y*2, SPEEDSKATE));
		else               m_blupiVitesse = POINT(Limit(m_blupiVitesse.x*2, SPEEDSKATE), Limit(m_blupiVitesse.y/2));
		return;
	}
	if ( IsSide(from) )
	{
		if ( m_blupiAir )  speed.x = m_blupiVitesse.x*2;
		speed.y = m_iceSpeed/ICEONE;
		m_blupiVitesse = POINT(0, Limit(speed.y/2));
		m_iceSpeed     = Limit(speed.x)*ICEONE;
	}
	else
	{
		if ( m_blupiAir )  speed.y = m_blupiVitesse.y*2;
		speed.x = m_iceSpeed/ICEONE;
		m_blupiVitesse = POINT(Limit(speed.x/2), 0);
		m_iceSpeed     = Limit(speed.y)*ICEONE;
	}
	m_iceAir = abs(m_iceSpeed) >= 2*ICEONE;
}

void CDecor::GravityBegin()
{
	BOOL	bCan = GravityCan(), bDrive = m_blupiJeep || m_blupiTank || m_blupiSkate;
	int		way = g_way;

	g_bFrame = g_bSwap = g_bHigh = FALSE;
	g_local  = GRAVITY_NONE;
	if ( g_bStepBegin )
	{
		if ( !bCan )              way = GRAVITY_NONE;
		else if ( m_blupiFocus )  way = GravityFindWay(POINT(m_blupiPos.x+DIMBLUPIX/2, m_blupiPos.y+UPPICTURE/2), g_way);	// otherwise he is busy
		if ( way != g_way && (IsSide(way) || IsSide(g_way) || bDrive) && !GravityFit(way) && bCan )  way = g_way;
		if ( way != g_way )
		{
			if ( bCan )
			{
				m_blupiTransport = -1;
				if ( IsSide(way) && (m_blupiAction == ACTION_PUSH || m_blupiAction == ACTION_POP || m_blupiAction == ACTION_STOPPOP) )  StopBlupi();
				GravitySound(way != GRAVITY_NONE);
			}
			GravityKeepSpeed(g_way, way);
			g_way = way;
		}
	}
	if ( g_way == GRAVITY_NONE || g_way == GRAVITY_DOWN )  return;

	GravityEnter(g_way);
	g_bHigh = TRUE;
	m_blupiVitesse = SpeedToLocal(g_way, m_blupiVitesse);
	if ( g_local != GRAVITY_NONE )
	{
		g_keys         = m_keyPress;
		g_lastKeys     = m_lastKeyPress;
		m_keyPress     = TurnKeys(g_local, g_keys, bDrive);
		m_lastKeyPress = TurnKeys(g_local, g_lastKeys, bDrive);
		return;
	}
	g_bSwap = !(m_keyPress & (KEY_JUMP|KEY_LEFT|KEY_RIGHT)) && CaisseInFront() == -1;
	if ( g_bSwap )
	{
		m_keyPress     = SwapKeys(m_keyPress);
		m_lastKeyPress = SwapKeys(m_lastKeyPress);
	}
}

void CDecor::GravitySound(BOOL bStart)
{
	if ( m_time-g_soundTime >= SOUNDWAIT || m_time < g_soundTime )  PlaySound(bStart ? SOUND_INVERTSTART : SOUND_INVERTSTOP, m_blupiPos);
	g_soundTime = m_time;
}

// He has moved. What comes next asks what is around him, and that is in the real level. The two other places are turned too.

void CDecor::GravityLeave(POINT* pEnd, POINT* pBefore)
{
	int		way = g_local;

	if ( way == GRAVITY_NONE )  return;
	*pEnd    = PlaceToReal(way, *pEnd);
	*pBefore = PlaceToReal(way, *pBefore);
	GravityExit();
	m_blupiVitesse = SpeedToReal(way, m_blupiVitesse);
	m_keyPress     = g_keys;
	m_lastKeyPress = g_lastKeys;
}

void CDecor::GravityEnd()
{
	int		detectIcon = m_detectIcon;
	BOOL	bPlace;
	POINT	pos;

	g_bHigh = FALSE;
	if ( !g_bFrame )
	{
		if ( g_way == GRAVITY_NONE || GravityCan() )  return;
		if ( g_way != GRAVITY_DOWN )
		{
			m_blupiVitesse = POINT(0, max(m_blupiVitesse.y, 0));
			m_iceSpeed     = 0;
			pos = POINT((m_blupiPos.x+DIMBLUPIX/2)/DIMOBJX*DIMOBJX+2, (m_blupiPos.y+UPPICTURE/2)/DIMOBJY*DIMOBJY+BLUPIOFFY);
			if ( m_blupiAction == ACTION_WIN && !DecorDetect(BlupiRect(pos)) )  m_blupiPos = pos;		// he dances in this cell
			else  GravityFit(GRAVITY_NONE);
			m_detectIcon = detectIcon;
		}
		g_way = GRAVITY_NONE;
		return;
	}
	if ( g_bSwap )
	{
		m_keyPress     = SwapKeys(m_keyPress);
		m_lastKeyPress = SwapKeys(m_lastKeyPress);
	}
	g_bFrame = FALSE;
	m_blupiVitesse.y = -m_blupiVitesse.y;
	if ( !GravityCan() )		// he has had an accident, or is at the goal
	{
		g_way = GRAVITY_NONE;
		m_blupiVitesse.y = max(m_blupiVitesse.y, 0);	// what is left of his way up would hit his head: then he had a headache instead
		bPlace = (m_blupiAction == ACTION_WIN || (m_blupiPos.y >= 0 && m_blupiPos.y%DIMOBJY == BLUPIOFFY && !DecorDetect(BlupiRect(m_blupiPos))));
		m_detectIcon = detectIcon;
		if ( bPlace )  return;	// there, he is on his feet
	}
	m_blupiPos.y -= UPSHIFT;
}

// He falls against a ceiling or a wall: exactly to it. There is something between his feet and 29 pixels further.

void CDecor::GravityLand(POINT* pEnd)
{
	RECT	rect = BlupiRect(*pEnd);
	int		row;

	for ( row=DIMBLUPIY-30 ; row<DIMBLUPIY-1 ; row++ )
	{
		GravityBand(&rect, pEnd->y, row, row+1);
		if ( DecorDetect(rect) )  break;
	}
	pEnd->y += GravityWay(row-(DIMBLUPIY-2));
}

// Could he stand on his feet in the place that he has below the ceiling, or at the wall?

BOOL CDecor::GravityIsRoom()
{
	GravityStand	stand;
	int				detectIcon = m_detectIcon;
	BOOL			bRoom = !DecorDetect(BlupiRect(m_blupiPos));

	m_detectIcon = detectIcon;
	return bRoom;
}

// What he sees when he looks away from where he stands, or to it.

POINT CDecor::GravityGetLook()
{
	return IsSide(g_way) ? SpeedToReal(g_way, m_scrollAdd) : m_scrollAdd;
}

// The wind of a fan, if the level is turned.

int CDecor::GravityGetFan(POINT pos)
{
	static const int	table_fan[4][3] = { { 110, 118, 122 }, { 114, 122, 118 }, { 118, 110, 110 }, { 122, 114, 114 } };	// the icon, at a wall on the right, on the left
	int		icon, i;

	pos  = GravityPixel(pos);
	icon = GetCellIcon(pos.x/DIMOBJX, pos.y/DIMOBJY);
	for ( i=0 ; i<4 && IsSide(g_local) ; i++ )  if ( icon == table_fan[i][0] )  return table_fan[i][(g_local == GRAVITY_RIGHT) ? 1 : 2];
	return icon;
}

/////////////////////////////////////////////////////////////////////////////
// What flies or swims
//
// It is pulled, like by wind. It is always possible to go against it, if only slowly.

#define PULLFLY		6			// pixels in a step
#define PULLSLOW	5
#define PULLSWIM	4

// pSpeed: for a whole step.

POINT CDecor::GravityPull(POINT pos, POINT* pSpeed)
{
	POINT	way, touch;
	RECT	rect;
	int		before = g_pull, speed, detectIcon = m_detectIcon;
	BOOL	bFree;

	if ( g_bStepBegin )
	{
		g_pull = GRAVITY_NONE;
		if ( (m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiNage || m_blupiSurf) && !FlyIsOn() && !GravityIsBusy() &&
			 m_blupiTransport == -1 && !ShareIsWaiting() && !CoopIsWatching() )
		{
			g_pull = GravityFindWay(POINT(m_blupiPos.x+DIMBLUPIX/2, m_blupiPos.y+UPPICTURE/2), before);
		}
		if ( g_pull != GRAVITY_NONE && g_pull != before )  GravitySound(TRUE);
	}
	*pSpeed = POINT(0, 0);
	if ( g_pull == GRAVITY_NONE || (g_pull == GRAVITY_UP && m_blupiSurf) )  return POINT(0, 0);		// see GravityLifts
	speed = (m_blupiNage || m_blupiSurf) ? PULLSWIM : (m_blupiBalloon || m_blupiHelico == VEHICLE_SUB) ? PULLSLOW : PULLFLY;
	way   = table_way[g_pull];
	touch = m_blupiPos + way;
	rect  = BlupiRect(m_blupiPos);
	bFree = TestPath(rect, m_blupiPos, &touch);
	if ( g_pull == GRAVITY_UP && m_blupiHelico && m_blupiHelico != VEHICLE_SUB && bFree )	// a ceiling is only dangerous for who flies to it himself
	{
		SetRect(&rect, rect.left, pos.y+4-speed-1, rect.right, pos.y+20);
		bFree = !DecorDetect(rect);
	}
	m_detectIcon = detectIcon;
	if ( !bFree )  return POINT(0, 0);		// he is already there
	*pSpeed = POINT(way.x*speed, way.y*speed);
	return POINT(StepPart(pSpeed->x), StepPart(pSpeed->y));
}

// He swims at the surface, and the field goes on above it.

int GravityGetPull()
{
	return g_pull;
}

BOOL CDecor::GravityLifts()
{
	return g_pull == GRAVITY_UP && m_blupiSurf && GravityIsAt(POINT(m_blupiPos.x+DIMBLUPIX/2, m_blupiPos.y-DIMOBJY/2), GRAVITY_UP);
}

/////////////////////////////////////////////////////////////////////////////
// What it looks like
//
// Arrows that go away from the machine all the time, faint light, and sparks. At its sides, there is a line, but not between two
// fields. At its end, it is brighter if there is a wall, otherwise it fades away.
//
// Everything counts from the machine: along is how far it is from it, and across goes to the right or down.

#define ARROWSTEP		32				// from one to the next
#define ARROWSPEED		4				// pixels in each step
#define ARROWPART		120				// of 256, like the next ones
#define LIGHTPART		44
#define FADEOUT			48				// so far from its end

typedef struct
{
	int			way;
	int			line;					// its column or row
	int			base, size;				// where it begins, in pixels of the level, and how long it is
	BOOL		bWall;
	DWORD		paint;
}
Field;

static double	g_fieldTime;
static RECT		g_fieldClip;
static POINT	g_fieldOffset;			// of the picture in the level
static CPixmap*	g_pFieldPixmap;

static RECT GetRect(const Field* pField, int along0, int along1, int across0, int across1)
{
	RECT	rect;
	int		line = pField->line*DIMOBJX;

	if ( pField->way == GRAVITY_UP )          SetRect(&rect, line+across0, pField->base-along1, line+across1, pField->base-along0);
	else if ( pField->way == GRAVITY_DOWN )   SetRect(&rect, line+across0, pField->base+along0, line+across1, pField->base+along1);
	else if ( pField->way == GRAVITY_RIGHT )  SetRect(&rect, pField->base+along0, line+across0, pField->base+along1, line+across1);
	else                                      SetRect(&rect, pField->base-along1, line+across0, pField->base-along0, line+across1);
	OffsetRect(&rect, -g_fieldOffset.x, -g_fieldOffset.y);
	return rect;
}

static void FieldFill(const Field* pField, int along0, int along1, int across0, int across1, COLORREF color, int part)
{
	RECT	rect = GetRect(pField, along0, along1, across0, across1);

	if ( part > 0 && IntersectRect(&rect, &rect, &g_fieldClip) )  g_pFieldPixmap->FillPart(rect, color, part);
}

static COLORREF MixWhite(COLORREF color, int part)
{
	return RGB(GetRValue(color)+(255-GetRValue(color))*part/256, GetGValue(color)+(255-GetGValue(color))*part/256, GetBValue(color)+(255-GetBValue(color))*part/256);
}

static COLORREF GetColor(const Field* pField)
{
	return (pField->paint & PAINT_ON) ? RGB(pField->paint>>16 & 0xFF, pField->paint>>8 & 0xFF, pField->paint & 0xFF) : RGB(160, 80, 255);
}

// All fields that can be in this part of the level, line after line.

void CDecor::GravityFind(const RECT& part, int way, void* pList)
{
	std::vector<Field>*	pFields = (std::vector<Field>*)pList;
	Field	field;
	POINT	cel;
	BOOL	bSide = IsSide(way);
	int		x, y, first, last, from, to;

	first = max((bSide ? part.top : part.left)/DIMOBJX-2, 0);
	last  = min((bSide ? part.bottom : part.right)/DIMOBJX+2, (bSide ? g_celY : g_celX)-1);
	from  = (bSide ? part.left : part.top)/DIMOBJX;
	to    = (bSide ? part.right : part.bottom)/DIMOBJX+1;
	if ( way == GRAVITY_UP || way == GRAVITY_LEFT )  to += GRAVITYMOST;
	else                                             from -= GRAVITYMOST+1;
	from = max(from, 0);
	to   = min(to, (bSide ? g_celX : g_celY)-1);
	for ( x=first ; x<=last ; x++ )
	{
		for ( y=from ; y<=to ; y++ )
		{
			cel = bSide ? POINT(y, x) : POINT(x, y);
			if ( !IsMachine(&m_decor[cel.x][cel.y], way) )  continue;
			field.way   = way;
			field.line  = x;
			field.base  = (y+(way == GRAVITY_RIGHT || way == GRAVITY_DOWN))*DIMOBJX;
			field.size  = GravityGetEnd(cel, way, &field.bWall);
			field.paint = CellGetPaint(&m_decor[cel.x][cel.y]);
			if ( field.size > 0 )  pFields->push_back(field);
		}
	}
}

// Is the next line in a field that goes the same way, there where this one is so far from its machine?

static BOOL IsCovered(const std::vector<Field>& list, const Field* pField, int line, int along)
{
	size_t	i;
	int		at;

	for ( i=0 ; i<list.size() ; i++ )
	{
		if ( list[i].line != line )  continue;
		at = along + ((pField->way == GRAVITY_UP || pField->way == GRAVITY_LEFT) ? list[i].base-pField->base : pField->base-list[i].base);
		if ( at >= 0 && at < list[i].size )  return TRUE;
	}
	return FALSE;
}

static int GetFade(const Field* pField, int along)		// 256: nothing is missing
{
	return pField->bWall ? 256 : min(max((pField->size-along)*256/FADEOUT, 0), 256);
}

static void DrawSide(const Field* pField, const std::vector<Field>& list, BOOL bLast)
{
	COLORREF	color = GetColor(pField);
	int			along, fade;

	for ( along=0 ; along<pField->size ; along+=DIMOBJX/4 )
	{
		if ( IsCovered(list, pField, pField->line+(bLast ? 1 : -1), along) )  continue;
		fade = GetFade(pField, along+8);
		FieldFill(pField, along, along+DIMOBJX/4, bLast ? DIMOBJX-2 : 0, bLast ? DIMOBJX : 2, MixWhite(color, 110), 150*fade/256);
		FieldFill(pField, along, along+DIMOBJX/4, bLast ? DIMOBJX-6 : 2, bLast ? DIMOBJX-2 : 6, color, 70*fade/256);
	}
}

static void DrawField(const Field* pField)
{
	static const int	arrow[NBGRAVITY] = { 0, ICON_GRAVITYARROW, ICON_GRAVITYPOINT, ICON_GRAVITYPOINT+2, ICON_GRAVITYPOINT+1 };
	COLORREF	color = GetColor(pField);
	int			i, nb, along, to, size, across;
	DWORD		number;
	double		way;
	RECT		clip = GetRect(pField, 0, pField->size, 0, DIMOBJX), rect;

	// The light. It is strongest just at the machine.
	along = 0;
	for ( i=0 ; i<4 && along<pField->size ; i++, along=to )
	{
		to = min(along+6, pField->size);
		FieldFill(pField, along, to, 0, DIMOBJX, MixWhite(color, 60), (LIGHTPART+(4-i)*22)*GetFade(pField, along)/256);
	}
	if ( pField->bWall )
	{
		FieldFill(pField, along, pField->size, 0, DIMOBJX, color, LIGHTPART);
		FieldFill(pField, pField->size-3, pField->size, 0, DIMOBJX, MixWhite(color, 140), 170);
		FieldFill(pField, pField->size-10, pField->size-3, 0, DIMOBJX, color, 70);
	}
	else
	{
		to = max(along, pField->size-FADEOUT);
		FieldFill(pField, along, to, 0, DIMOBJX, color, LIGHTPART);
		for ( ; to<pField->size ; to+=6 )  FieldFill(pField, to, min(to+6, pField->size), 0, DIMOBJX, color, LIGHTPART*GetFade(pField, to+3)/256);
	}

	// The arrows
	if ( !IntersectRect(&clip, &clip, &g_fieldClip) )  return;
	g_pFieldPixmap->SetClipping(clip);
	way = fmod(g_fieldTime*ARROWSPEED, ARROWSTEP);
	for ( along=(int)floor(way) ; along<pField->size+ARROWSTEP*2 ; along+=ARROWSTEP )
	{
		rect = GetRect(pField, along-DIMOBJX, along, 0, DIMOBJX);
		if ( rect.left > g_fieldClip.right || rect.right < g_fieldClip.left || rect.top > g_fieldClip.bottom || rect.bottom < g_fieldClip.top )  continue;
		g_pFieldPixmap->SetPart(ARROWPART*GetFade(pField, along-8)/256);
		g_pFieldPixmap->PaintIcon(CHOBJECT, arrow[pField->way], POINT(rect.left, rect.top), pField->paint & ~PAINT_KEEP);
	}
	g_pFieldPixmap->SetPart(256);
	g_pFieldPixmap->SetClipping(g_fieldClip);

	// The sparks
	nb = pField->size/DIMOBJX*3+2;
	for ( i=0 ; i<nb ; i++ )
	{
		number = (DWORD)(pField->line*7919+i*104729+pField->base)*2654435761u;
		size   = 2+(number>>28)%2;
		way    = fmod((number>>8)%65536*pField->size/65536.0+g_fieldTime*(5+(number>>4)%5), pField->size);
		along  = (int)floor(way);
		across = 3+(number>>16)%(DIMOBJX-8);
		if ( along+size > pField->size )  continue;
		FieldFill(pField, along, along+size, across, across+size, MixWhite(color, 190), 200*GetFade(pField, along)/256);
	}
}

void CDecor::GravityDraw(POINT posDecor)
{
	std::vector<Field>	list;
	RECT		part = { posDecor.x, posDecor.y, posDecor.x+g_viewDim.x, posDecor.y+g_viewDim.y };
	int			way;
	size_t		i;

	if ( LayerHides(LAYER_BLOCKS) )  return;
	g_pFieldPixmap = m_pPixmap;
	g_fieldClip    = m_pPixmap->GetClipping();
	g_fieldOffset  = posDecor;
	g_fieldTime    = (g_levelClock != 0) ? m_time+(double)g_levelClock/STEPONE : PictureTime();
	for ( way=1 ; way<NBGRAVITY ; way++ )
	{
		list.clear();
		GravityFind(part, way, &list);
		for ( i=0 ; i<list.size() ; i++ )
		{
			DrawField(&list[i]);
			DrawSide(&list[i], list, FALSE);
			DrawSide(&list[i], list, TRUE);
		}
	}
}

// The machine. Its arrow is brightest when one of those in the field comes out of it.

int GravityGetPicture(int icon, int time)
{
	int		frame = time/3%4;

	if ( frame == 0 )  return icon;
	return (icon == ICON_GRAVITY) ? ICON_GRAVITYMOVE+frame-1 : ICON_GRAVITYTURN+(icon-ICON_GRAVITYMORE)*3+frame-1;
}
