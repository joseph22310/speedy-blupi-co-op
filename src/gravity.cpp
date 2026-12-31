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
#include "view.h"
#include "watch.h"

static BOOL		g_bUp = FALSE;		// he is upside down
static BOOL		g_bFrame = FALSE;	// and BlupiStep is at work, see gravity.h
static BOOL		g_bSwap;			// the keys for up and down are exchanged
static int		g_soundTime;		// when one could hear it

#define SOUNDWAIT		30				// steps: at the open end of a field, he can go up and down all the time

BOOL GravityIsUp()
{
	return g_bFrame;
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

BOOL GravityIsSample(const CoopSample* pSample)
{
	return (pSample->flags & COOPFLAG_UP) == COOPFLAG_UP;
}

BOOL GravityIsTurned()
{
	return g_bUp;
}

BOOL CDecor::GravityIsTurned(int player)		// -1: this one
{
	CoopSample	sample;
	POINT		pos;

	if ( player == -1 || player == CoopGetSelf() )  return g_bUp;
	return CoopGetBlupi(player, &pos, &sample) && GravityIsSample(&sample);
}

void GravityTurn(BOOL bUp)
{
	g_bUp = bUp;
}

void GravityReset()
{
	g_bUp = g_bFrame = FALSE;
	g_soundTime = -SOUNDWAIT;
}

void GravityState(StateMove move)
{
	move(&g_bUp, sizeof(g_bUp), 4, FALSE);
}

GravityStand::GravityStand()
{
	m_bUp    = g_bFrame;
	g_bFrame = FALSE;
}

GravityStand::~GravityStand()
{
	g_bFrame = m_bUp;
}

/////////////////////////////////////////////////////////////////////////////
// Where the field is

// How many pixels of this cell are free for the field, from below? DIMOBJY: all. What only stops Blupi for a while (324) always counts.

static int GetFree(const Cellule* pCell)
{
	int		icon = pCell->icon, i;

	if ( icon == -1 || (CellGetPaint(pCell) & PAINT_GHOST) )  return DIMOBJY;
	if ( WaterIs(icon) || icon == 68 || icon == CEL_LAVAFIRST )  return 0;
	icon = BlockGetRule(icon);
	if ( icon < 0 || icon >= MAXQUART )  return DIMOBJY;
	for ( i=15 ; i>=0 ; i-- )
	{
		if ( table_decor_quart[icon*16+i] != 0 )  return (3-i/4)*(DIMOBJY/4);
	}
	return DIMOBJY;
}

static BOOL IsMachine(const Cellule* pCell)
{
	return pCell->icon == ICON_GRAVITY && !(CellGetPaint(pCell) & PAINT_GHOST);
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

	if ( pCell->icon != ICON_GRAVITY )  return;
	length = min(max(length, 1), GRAVITYMOST);
	CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_LENGTH) | ((length == GRAVITYMOST) ? 0 : (DWORD)length<<LENGTHSHIFT));
}

BOOL CDecor::GravityIsAt(POINT pos)
{
	int		x = pos.x/DIMOBJX, y = pos.y/DIMOBJY, i;

	if ( pos.x < 0 || pos.y < 0 || x >= g_celX || y >= g_celY || pos.y%DIMOBJY < DIMOBJY-GetFree(&m_decor[x][y]) )  return FALSE;
	for ( i=1 ; i<=GRAVITYMOST && y+i<g_celY ; i++ )
	{
		if ( IsMachine(&m_decor[x][y+i]) )  return i <= GetLength(&m_decor[x][y+i]);
		if ( GetFree(&m_decor[x][y+i]) < DIMOBJY )  return FALSE;
	}
	return FALSE;
}

// The end of the field of this machine, as y in the level. pbWall: something is there.

int CDecor::GravityGetTop(POINT cel, BOOL* pbWall)
{
	int		i, free_, length = GetLength(&m_decor[cel.x][cel.y]);

	for ( i=1 ; i<=length && cel.y-i>=0 ; i++ )
	{
		free_ = GetFree(&m_decor[cel.x][cel.y-i]);
		if ( free_ == DIMOBJY )  continue;
		*pbWall = TRUE;
		return (cel.y-i+1)*DIMOBJY - free_;
	}
	*pbWall = (i <= length);		// the upper edge of the level is like a ceiling
	return (cel.y-i+1)*DIMOBJY;
}

// Somebody appears at this place, and nothing is below him. But he falls up, and there is a ceiling where he can stand.

BOOL CDecor::GravityIsPlace(POINT pos)
{
	int		x, y;
	BOOL	bWall;

	pos = POINT(pos.x+DIMBLUPIX/2, pos.y+UPPICTURE/2);
	if ( !GravityIsAt(pos) )  return FALSE;
	x = pos.x/DIMOBJX;
	for ( y=pos.y/DIMOBJY+1 ; y<g_celY-1 && !IsMachine(&m_decor[x][y]) ; y++ );
	GravityGetTop(POINT(x, y), &bWall);
	return bWall;
}

/////////////////////////////////////////////////////////////////////////////
// What it does to Blupi

BOOL CDecor::GravityCan()
{
	if ( FlyIsOn() || IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase || m_blupiNage || m_blupiSurf || m_blupiSuspend )  return FALSE;
	if ( IsDeadAction(m_blupiAction) || m_blupiAction == ACTION_GLU || m_blupiAction == ACTION_DROWN || m_blupiAction == ACTION_ELECTRO )  return FALSE;
	return m_blupiAction != ACTION_WIN && m_blupiAction != ACTION_BYE && !ShareIsWaiting() && !CoopIsWatching();
}

// Without any other key, up and down are where he looks: it is the same direction on the screen as always. With the others, they are
// what the player knows: up for a high jump, down to pull a crate.

static int SwapKeys(int keys)
{
	return (keys & ~(KEY_UP|KEY_DOWN)) | ((keys & KEY_UP) ? KEY_DOWN : 0) | ((keys & KEY_DOWN) ? KEY_UP : 0);
}

void CDecor::GravityBegin()
{
	BOOL	bUp = g_bUp;

	g_bFrame = g_bSwap = FALSE;
	if ( g_bStepBegin )
	{
		if ( !GravityCan() )      bUp = FALSE;
		else if ( m_blupiFocus )  bUp = GravityIsAt(POINT(m_blupiPos.x+DIMBLUPIX/2, m_blupiPos.y+UPPICTURE/2));	// otherwise he is busy
		if ( bUp != g_bUp && GravityCan() )
		{
			m_blupiTransport = -1;
			if ( m_time-g_soundTime >= SOUNDWAIT || m_time < g_soundTime )  PlaySound(bUp ? SOUND_INVERTSTART : SOUND_INVERTSTOP, m_blupiPos);
			g_soundTime = m_time;
		}
		g_bUp = bUp;
	}
	if ( !g_bUp )  return;

	g_bFrame = TRUE;
	m_blupiPos.y += UPSHIFT;
	m_blupiVitesse.y = -m_blupiVitesse.y;
	g_bSwap = !(m_keyPress & (KEY_JUMP|KEY_LEFT|KEY_RIGHT)) && CaisseInFront() == -1;
	if ( g_bSwap )
	{
		m_keyPress     = SwapKeys(m_keyPress);
		m_lastKeyPress = SwapKeys(m_lastKeyPress);
	}
}

void CDecor::GravityEnd()
{
	int		detectIcon = m_detectIcon;
	BOOL	bPlace;

	if ( !g_bFrame )  return;
	if ( g_bSwap )
	{
		m_keyPress     = SwapKeys(m_keyPress);
		m_lastKeyPress = SwapKeys(m_lastKeyPress);
	}
	g_bFrame = FALSE;
	m_blupiVitesse.y = -m_blupiVitesse.y;
	if ( !GravityCan() )		// he has had an accident, or is at the goal
	{
		g_bUp = FALSE;
		m_blupiVitesse.y = max(m_blupiVitesse.y, 0);	// what is left of his way up would hit his head: then he had a headache instead
		bPlace = (m_blupiAction == ACTION_WIN || (m_blupiPos.y >= 0 && m_blupiPos.y%DIMOBJY == BLUPIOFFY && !DecorDetect(BlupiRect(m_blupiPos))));
		m_detectIcon = detectIcon;
		if ( bPlace )  return;	// there, he is on his feet
	}
	m_blupiPos.y -= UPSHIFT;
}

// He falls against a ceiling: exactly below it. There is something between his feet and 29 pixels further.

void CDecor::GravityLand(POINT* pEnd)
{
	RECT	rect = BlupiRect(*pEnd);
	int		row;

	for ( row=DIMBLUPIY-30 ; row<DIMBLUPIY-1 ; row++ )
	{
		GravityBand(&rect, pEnd->y, row, row+1);
		if ( DecorDetect(rect) )  break;
	}
	pEnd->y += DIMBLUPIY-2-row;
}

// Could he stand on his feet in the place that he has below the ceiling?

BOOL CDecor::GravityIsRoom()
{
	GravityStand	stand;
	int				detectIcon = m_detectIcon;
	BOOL			bRoom = !DecorDetect(BlupiRect(m_blupiPos));

	m_detectIcon = detectIcon;
	return bRoom;
}

/////////////////////////////////////////////////////////////////////////////
// What it looks like
//
// Arrows that go up all the time, faint light, and sparks. At its sides, there is a line, but not between two fields. At its end, it
// is brighter if there is a ceiling, otherwise it fades away.

#define ARROWSTEP		32				// from one to the next
#define ARROWSPEED		4				// pixels in each step
#define ARROWPART		120				// of 256, like the next ones
#define LIGHTPART		44
#define FADEOUT			48				// so far from its end

typedef struct
{
	int			top, bottom;			// in the level
	BOOL		bWall;
	DWORD		paint;
}
Field;

static double	g_fieldTime;
static RECT		g_fieldClip;
static CPixmap*	g_pFieldPixmap;

static void FieldFill(int left, int top, int right, int bottom, COLORREF color, int part)
{
	RECT	rect = { left, top, right, bottom };

	if ( part > 0 && IntersectRect(&rect, &rect, &g_fieldClip) )  g_pFieldPixmap->FillPart(rect, color, part);
}

static COLORREF MixWhite(COLORREF color, int part)
{
	return RGB(GetRValue(color)+(255-GetRValue(color))*part/256, GetGValue(color)+(255-GetGValue(color))*part/256, GetBValue(color)+(255-GetBValue(color))*part/256);
}

void CDecor::GravityFind(int x, int top, int bottom, void* pList)
{
	std::vector<Field>*	pFields = (std::vector<Field>*)pList;
	Field	field;
	int		y;

	pFields->clear();
	if ( x < 0 || x >= g_celX )  return;
	for ( y=min(bottom/DIMOBJY+GRAVITYMOST, g_celY-1) ; y>=0 && y*DIMOBJY>top ; y-- )
	{
		if ( !IsMachine(&m_decor[x][y]) )  continue;
		field.bottom = y*DIMOBJY;
		field.top    = GravityGetTop(POINT(x, y), &field.bWall);
		field.paint  = CellGetPaint(&m_decor[x][y]);
		if ( field.top < field.bottom && field.top < bottom )  pFields->push_back(field);
	}
}

static BOOL IsCovered(const std::vector<Field>& list, int y)
{
	size_t	i;

	for ( i=0 ; i<list.size() ; i++ )  if ( y >= list[i].top && y < list[i].bottom )  return TRUE;
	return FALSE;
}

static int GetFade(const Field* pField, int y)		// 256: nothing is missing
{
	return pField->bWall ? 256 : min(max((y-pField->top)*256/FADEOUT, 0), 256);
}

static void DrawSide(const Field* pField, const std::vector<Field>& next, int x, int way, int offset, COLORREF color)
{
	int		y, from;

	for ( y=pField->top ; y<pField->bottom ; y+=DIMOBJY/4 )
	{
		if ( IsCovered(next, y) )  continue;
		from = (way > 0) ? x : x-2;
		FieldFill(from, y-offset, from+2, y+DIMOBJY/4-offset, MixWhite(color, 110), 150*GetFade(pField, y+8)/256);
		from = (way > 0) ? x+2 : x-6;
		FieldFill(from, y-offset, from+4, y+DIMOBJY/4-offset, color, 70*GetFade(pField, y+8)/256);
	}
}

static void DrawField(const Field* pField, int column, int x, int offset)
{
	COLORREF	color = (pField->paint & PAINT_ON) ? RGB(pField->paint>>16 & 0xFF, pField->paint>>8 & 0xFF, pField->paint & 0xFF) : RGB(160, 80, 255);
	int			height = pField->bottom-pField->top, y, i, nb, to, size;
	DWORD		number;
	double		way;
	RECT		clip = { x, pField->top-offset, x+DIMOBJX, pField->bottom-offset };

	// The light. It is strongest just above the machine.
	y = pField->bottom;
	for ( i=0 ; i<4 && y>pField->top ; i++, y=to )
	{
		to = max(y-6, pField->top);
		FieldFill(x, to-offset, x+DIMOBJX, y-offset, MixWhite(color, 60), (LIGHTPART+(4-i)*22)*GetFade(pField, y)/256);
	}
	if ( pField->bWall )  FieldFill(x, pField->top-offset, x+DIMOBJX, y-offset, color, LIGHTPART);
	else
	{
		to = min(y, pField->top+FADEOUT);
		FieldFill(x, to-offset, x+DIMOBJX, y-offset, color, LIGHTPART);
		for ( ; to>pField->top ; to-=6 )  FieldFill(x, max(to-6, pField->top)-offset, x+DIMOBJX, to-offset, color, LIGHTPART*GetFade(pField, to-3)/256);
	}
	if ( pField->bWall )
	{
		FieldFill(x, pField->top-offset, x+DIMOBJX, pField->top+3-offset, MixWhite(color, 140), 170);
		FieldFill(x, pField->top+3-offset, x+DIMOBJX, pField->top+10-offset, color, 70);
	}

	// The arrows
	if ( !IntersectRect(&clip, &clip, &g_fieldClip) )  return;
	g_pFieldPixmap->SetClipping(clip);
	way = fmod(g_fieldTime*ARROWSPEED, ARROWSTEP);
	for ( y=pField->bottom ; y>pField->top-ARROWSTEP ; y-=ARROWSTEP )
	{
		to = y-(int)floor(way);
		if ( to-offset < g_fieldClip.top-DIMOBJY || to-offset > g_fieldClip.bottom+DIMOBJY )  continue;
		g_pFieldPixmap->SetPart(ARROWPART*GetFade(pField, to+8)/256);
		g_pFieldPixmap->PaintIcon(CHOBJECT, ICON_GRAVITYARROW, POINT(x, to-offset), pField->paint & ~PAINT_KEEP);
	}
	g_pFieldPixmap->SetPart(256);
	g_pFieldPixmap->SetClipping(g_fieldClip);

	// The sparks
	nb = height/DIMOBJY*3+2;
	for ( i=0 ; i<nb ; i++ )
	{
		number = (DWORD)(column*7919+i*104729+pField->bottom)*2654435761u;
		size = 2+(number>>28)%2;
		way  = fmod((number>>8)%65536*height/65536.0+g_fieldTime*(5+(number>>4)%5), height);
		y    = pField->bottom-(int)floor(way);
		to   = x+3+(number>>16)%(DIMOBJX-8);
		if ( y-size < pField->top )  continue;
		FieldFill(to, y-size-offset, to+size, y-offset, MixWhite(color, 190), 200*GetFade(pField, y)/256);
	}
}

void CDecor::GravityDraw(POINT posDecor)
{
	std::vector<Field>	before, now, after;
	COLORREF	color;
	int			x, first = posDecor.x/DIMOBJX-1, last = (posDecor.x+g_viewDim.x)/DIMOBJX+1, top = posDecor.y, bottom = posDecor.y+g_viewDim.y;
	size_t		i;

	if ( LayerHides(LAYER_BLOCKS) )  return;
	g_pFieldPixmap = m_pPixmap;
	g_fieldClip    = m_pPixmap->GetClipping();
	g_fieldTime    = (g_levelClock != 0) ? m_time+(double)g_levelClock/STEPONE : PictureTime();
	GravityFind(first-1, top, bottom, &before);
	GravityFind(first, top, bottom, &now);
	for ( x=first ; x<=last ; x++ )
	{
		GravityFind(x+1, top, bottom, &after);
		for ( i=0 ; i<now.size() ; i++ )
		{
			DrawField(&now[i], x, x*DIMOBJX-posDecor.x, posDecor.y);
			color = (now[i].paint & PAINT_ON) ? RGB(now[i].paint>>16 & 0xFF, now[i].paint>>8 & 0xFF, now[i].paint & 0xFF) : RGB(160, 80, 255);
			DrawSide(&now[i], before, x*DIMOBJX-posDecor.x, 1, posDecor.y, color);
			DrawSide(&now[i], after, (x+1)*DIMOBJX-posDecor.x, -1, posDecor.y, color);
		}
		before.swap(now);
		now.swap(after);
	}
}

// The machine. Its arrow is brightest when one of those in the field comes out of it.

int GravityGetPicture(int time)
{
	int		frame = time/3%4;

	return (frame == 0) ? ICON_GRAVITY : ICON_GRAVITYMOVE+frame-1;
}
