// DecTerrain.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "cheats.h"
#include "chestdoor.h"
#include "coop.h"
#include "deccustom.h"
#include "decor.h"
#include "dectables.h"
#include "game.h"
#include "gravity.h"
#include "misc.h"
#include "obstacle.h"
#include "paint.h"
#include "step.h"
#include "submarine.h"

// Not in the original: blocks that only own levels have (custom.h) and that change how Blupi goes through a level.

/////////////////////////////////////////////////////////////////////////////
// Ice
//
// Who walks on ice needs a moment until he is as fast as usual, and slides on for a while when no key is pressed, or when
// he turns around. He takes this speed with him when he jumps or falls. On any other ground, he walks like always.

#define ICEFULL		(8 * ICEONE)	// as fast as he usually walks
#define ICEGO		10			// how much the speed changes in a step: with a key...
#define ICESTOP		4			// ...without one. From the full speed, he slides over two cells
#define ICERUB		20			// on the usual ground, after a spring has thrown him

static int IconAt(CDecor* pDecor, int x, int y)
{
	POINT	pos = GravityPixel(POINT(x, y));

	return pDecor->GetCellIcon(pos.x / DIMOBJX, pos.y / DIMOBJY);
}

static BOOL IsSolid(int icon)		// where he stands on it
{
	int		i, first = (GravityIsUp() || GravityLocal() == GRAVITY_UP) ? 12 : (GravityLocal() == GRAVITY_LEFT) ? 3 : 0;		// the upper side, or the lower one...
	int		step = (GravityLocal() == GRAVITY_RIGHT || GravityLocal() == GRAVITY_LEFT) ? 4 : 1;

	icon = BlockGetRule(icon);
	if (icon < 0 || icon >= MAXQUART) return FALSE;
	for (i = 0; i < 4; i++)
	{
		if (table_decor_quart[icon * 16 + first + i * step] != 0) return TRUE;
	}
	return FALSE;
}

static BOOL IsIce(int icon)
{
	return icon >= ICON_ICE && icon < ICON_ICE + NBICE;
}

int CDecor::GetCellIcon(int x, int y)
{
	return IsValidCel(POINT(x, y)) ? m_decor[x][y].icon : -1;
}

// What counts is the block below his middle, or if there is none, those below his feet.

BOOL CDecor::IceIsUnder(POINT pos)
{
	int		y = pos.y + GravityFoot(), icon;

	if (pos.x < 0 || y < 0) return FALSE;
	icon = IconAt(this, pos.x + DIMBLUPIX / 2, y);
	if (IsSolid(icon)) return IsIce(icon);
	return IsIce(IconAt(this, pos.x + 14, y)) || IsIce(IconAt(this, pos.x + DIMBLUPIX - 14, y));
}

// walk is how far he would go in this step without the ice. bHeld: he can hardly move, because the player holds the key for shooting
// and has nothing to shoot with. Then he only gets so fast as on the ground, and he can't turn around.

int CDecor::IceGetWay(int walk, POINT pos, BOOL bHeld)
{
	int		key, full, step;
	BOOL	bFoot, bThrown;

	bFoot = m_blupiFocus && !IsBlupiVehicle() && !m_blupiBalloon && !m_blupiEcrase && !m_blupiNage && !m_blupiSurf && !m_blupiSuspend &&
		m_blupiTransport == -1 && m_blupiAction != ACTION_PUSH && m_blupiAction != ACTION_POP && m_blupiAction != ACTION_STOPPOP;
	if (!bFoot || FlyIsOn() || (CheatIsOn(CHEAT_STEADY) && m_iceAir != ICETHROWN))
	{
		m_iceSpeed = 0;
		m_iceAir = FALSE;
		return walk;
	}
	if (m_iceAir != ICETHROWN && (m_blupiAir ? !m_iceAir : !IceIsUnder(pos)))
	{
		m_iceSpeed = walk * ICEONE;		// this is what he comes onto the ice with
		m_iceAir = FALSE;
		return walk;
	}
	bThrown = m_iceAir == ICETHROWN;
	if (!bThrown) m_iceAir = TRUE;
	if (g_bStepBegin)
	{
		full = ICEFULL;
		if (m_blupiPower) full = full * 3 / 2;
		if (CheatIsOn(CHEAT_FAST)) full *= 2;
		key = ((m_keyPress & KEY_RIGHT) != 0) - ((m_keyPress & KEY_LEFT) != 0);
		if (walk == 0 && m_blupiAction != ACTION_TURN && m_blupiAction != ACTION_TURNAIR && m_blupiAction != ACTION_JUMP) key = 0; // he looks up or down
		step = (key == 0) ? ICESTOP : (m_iceSpeed * key < 0) ? ICEGO + ICESTOP : ICEGO;
		if (bHeld && !m_blupiAir)
		{
			full = abs(walk) * ICEONE;
			key = (walk > 0) - (walk < 0);
			if (key == 0 || m_iceSpeed * key > full) step = ICESTOP;	// he slides on until he is as slow as that
		}
		else if (bThrown)
		{
			if (m_iceSpeed * key > 0) step = ICESTOP;		// it takes him further than he could walk
			if (!m_blupiAir && !IceIsUnder(pos)) step = (m_iceSpeed * key < 0) ? 2 * ICERUB : ICERUB;
		}
		else
		{
			if (m_blupiAir) step *= 2;
			step = step * full / ICEFULL;
		}
		if (m_iceSpeed < key * full) m_iceSpeed = min(m_iceSpeed + step, key * full);
		else m_iceSpeed = max(m_iceSpeed - step, key * full);
		if (m_blupiAir && m_iceSpeed == 0) m_iceAir = FALSE;
		if (bThrown && abs(m_iceSpeed) <= ((key == 0) ? 0 : full)) m_iceAir = m_blupiAir || IceIsUnder(pos);	// like always
	}
	return m_iceSpeed / ICEONE;
}

BOOL CDecor::IceIsSliding()
{
	return m_iceAir && abs(m_iceSpeed) >= ICEONE;
}

/////////////////////////////////////////////////////////////////////////////
// Springs
//
// The one of the original (211) only throws up who comes onto it. In own levels, it also throws down who comes to it from below.
// Three more are for a ceiling and for walls. They only throw away from there.
//
// The side is where Blupi touches it, as he sees it: also if he walks on a ceiling or on a wall, see gravity.h.

#define THROWDOWN		14			// m_blupiVitesse.y, like the next ones
#define THROWHOP		-8			// who stands on the ground flies a bit
#define THROWJUMP		-13			// with the key for jumping
#define THROWAIR		-6			// he was already in the air
#define THROWSIDE		18			// pixels in a step. A vehicle gets as fast as it can drive
#define THROWSOUND		5			// steps: if he can't get away from it

BOOL CDecor::SpringThrows(int icon, POINT way)
{
	if (icon == 211) return way.y == -1 || (way.y == 1 && m_bPrivate);
	if (icon == ICON_SPRINGDOWN) return way.y == 1;
	if (icon == ICON_SPRINGSIDE) return way.x == 1;
	return icon == ICON_SPRINGSIDE + 1 && way.x == -1;
}

static BOOL IsEmpty(int icon)
{
	int		i;

	icon = BlockGetRule(icon);
	for (i = 0; i < 16 && icon >= 0 && icon < MAXQUART; i++) if (table_decor_quart[icon * 16 + i] != 0) return FALSE;
	return TRUE;
}

BOOL CDecor::SpringIsAt(POINT pos, int side)
{
	static const POINT	table_throw[] = { { 0, -1 }, { 0, 1 }, { 1, 0 }, { -1, 0 } };		// under him, above, on the left, on the right
	RECT	rect = BlupiRect(pos);
	POINT	way = GravityTurnWay(table_throw[side]), test[3];
	int		i, nb = 1, icon;

	if (side == SPRING_UNDER) test[0] = POINT(pos.x + DIMBLUPIX / 2, pos.y + GravityFoot());
	if (side == SPRING_LEFT) test[0] = POINT(rect.left - 3, (rect.top + rect.bottom) / 2);
	if (side == SPRING_RIGHT) test[0] = POINT(rect.right + 2, (rect.top + rect.bottom) / 2);
	if (side == SPRING_ABOVE)
	{
		nb = 3;			// if nothing is above the middle of his head, its sides count
		for (i = 0; i < nb; i++)
		{
			test[i] = POINT(pos.x + DIMBLUPIX / 2 + ((i == 0) ? 0 : (i == 1) ? -16 : 16), GravityIsUp() ? rect.bottom + 2 : rect.top - 3);
			if (m_blupiHelico && m_blupiHelico != VEHICLE_SUB) test[i].y = pos.y + 1;	// its rotor
		}
	}
	for (i = 0; i < nb; i++)
	{
		test[i] = GravityPixel(test[i]);
		if (test[i].x < 0 || test[i].y < 0) continue;
		test[i] = POINT(test[i].x / DIMOBJX, test[i].y / DIMOBJY);
		icon = GetCellIcon(test[i].x, test[i].y);
		if (icon == -1 || CellGetPaint(&m_decor[test[i].x][test[i].y]) & PAINT_GHOST) continue;
		if (SpringThrows(icon, way)) return TRUE;
		if (!IsEmpty(icon)) break;
	}
	return FALSE;
}

// At the beginning of a step. bHead: he comes from below and hits it. Otherwise, one that is beside him counts.

BOOL CDecor::SpringThrow(POINT pos, BOOL bHead)
{
	static int	soundTime = 0;
	RECT	rect;
	int		way, detectIcon = m_detectIcon;
	BOOL	bFly = (m_blupiHelico && m_blupiHelico != VEHICLE_SUB) || m_blupiOver, bHop;

	if (!m_bPrivate || FlyIsOn() || m_blupiHelico == VEHICLE_SUB || m_blupiBalloon || m_blupiEcrase || m_blupiNage || m_blupiSurf || m_blupiSuspend) return FALSE;
	if (bHead)
	{
		if (!SpringIsAt(pos, SPRING_ABOVE)) return FALSE;
		m_blupiVitesse.y = bFly ? THROWDOWN * 2 / 3 : m_blupiPower ? THROWDOWN + 5 : THROWDOWN;
	}
	else
	{
		way = SpringIsAt(pos, SPRING_LEFT) ? 1 : SpringIsAt(pos, SPRING_RIGHT) ? -1 : 0;
		if (way == 0 || !m_blupiFocus || m_blupiTransport != -1) return FALSE;		// on a lift, only when he has jumped
		if (IsBlupiVehicle())
		{
			if (m_blupiVitesse.x * way > 0) return FALSE;
			m_blupiVitesse.x = way * (m_blupiJeep ? 20 : m_blupiHelico ? 16 : m_blupiSkate ? 15 : 12);
		}
		else
		{
			if (m_iceAir && m_iceSpeed * way > 0) return FALSE;		// he is already on his way
			m_iceSpeed = way * (m_blupiPower ? THROWSIDE * 3 / 2 : THROWSIDE) * ICEONE;
			m_iceAir = ICETHROWN;
			rect = BlupiRect(pos);
			GravityBand(&rect, pos.y, -8, 20);
			bHop = m_blupiAir || !DecorDetect(rect);	// not directly below a ceiling
			m_detectIcon = detectIcon;
			if (bHop)
			{
				way = (m_keyPress & KEY_JUMP) ? THROWJUMP : m_blupiAir ? THROWAIR : THROWHOP;
				m_blupiVitesse.y = m_blupiAir ? min(m_blupiVitesse.y, way) : way;
				m_blupiAir = TRUE;
				m_blupiAction = ACTION_AIR;
				m_blupiPhase = 0;
			}
			else StopBlupi();
			m_blupiDir = (m_iceSpeed < 0) ? DIR_LEFT : DIR_RIGHT;
		}
	}
	if (abs(m_time - soundTime) >= THROWSOUND) PlaySound(SOUND_RESSORT, pos);
	soundTime = m_time;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// One-way doors
//
// Each one is only a wall for Blupi if he is completely behind it. So who has begun to go through it can also go back.
// For everything else (crates, shots), it is a wall.

#define BARLEFT		(DIMOBJX / 4)			// the part of the cell that is a wall, see table_decor_quart
#define BARRIGHT	(DIMOBJX * 3 / 4)
#define BARBOTTOM	(DIMOBJY / 2)

#define ISONEWAY(icon)	((icon) >= ICON_ONEWAY && (icon) < ICON_ONEWAY + NBONEWAY)

// Is this body next to the cell, or behind the end of a row of these doors?

static BOOL IsBeside(CDecor* pDecor, int icon, int x, int y, int side, BOOL bRow)
{
	if (side == 0) return FALSE;
	return pDecor->GetCellIcon(bRow ? x + side : x, bRow ? y : y + side) != icon;
}

// Who swims is a bit higher as long as he doesn't move, see BlupiRect. Below a door, he must not get into it in this way: so
// this part doesn't count. All other bodies have another height.

static void SwimBody(RECT* pBody)
{
	if (pBody->bottom - pBody->top == DIMBLUPIY - 10 - 5) pBody->top += 10;
}

BOOL CDecor::OneWayIsOpen(int icon, int x, int y)
{
	RECT	body;
	int		left = x * DIMOBJX, top = y * DIMOBJY, way = icon - ICON_ONEWAY;

	if (!ISONEWAY(icon)) return FALSE;
	body = BlupiRect(m_blupiPos);
	GravityRect(&body);
	SwimBody(&body);
	if (way == ONEWAY_RIGHT || way == ONEWAY_LEFT)
	{
		if (IsBeside(this, icon, x, y, (body.bottom <= top) ? -1 : (body.top >= top + DIMOBJY) ? 1 : 0, FALSE)) return FALSE;
		return (way == ONEWAY_RIGHT) ? body.left < left + BARRIGHT : body.right > left + BARLEFT;
	}
	if (IsBeside(this, icon, x, y, (body.right <= left) ? -1 : (body.left >= left + DIMOBJX) ? 1 : 0, TRUE)) return FALSE;
	return (way == ONEWAY_UP) ? body.bottom > top : body.top < top + BARBOTTOM;
}

// It is drawn open as long as somebody is in it who can go through. Who stands on its other side also touches it, but for
// him it is closed.

int CDecor::OneWayGetPicture(int icon, int x, int y)
{
	RECT		bar, body, part;
	POINT		pos;
	CoopSample	sample;
	int			i, way = icon - ICON_ONEWAY, left = x * DIMOBJX, top = y * DIMOBJY;
	BOOL		bOpen;

	bar = RECT(x * DIMOBJX, y * DIMOBJY, (x + 1) * DIMOBJX, (y + 1) * DIMOBJY);
	if (way == ONEWAY_RIGHT || way == ONEWAY_LEFT) bar.left += BARLEFT, bar.right -= BARLEFT;
	else bar.bottom -= BARBOTTOM;
	for (i = -1; i < MAXCOOP; i++)
	{
		if (!TeamGetPlayer(i, &pos)) continue;
		if (i == -1) body = BlupiRect(pos);
		else if (CoopGetBlupiPos(i, &pos, &sample) && sample.bodyBottom != 0) body = RECT(pos.x + sample.bodyLeft, pos.y + sample.bodyTop, pos.x + DIMBLUPIX - sample.bodyLeft, pos.y + sample.bodyBottom);
		else body = RECT(pos.x + 12, pos.y + 11, pos.x + DIMBLUPIX - 12, pos.y + DIMBLUPIY - 2);
		SwimBody(&body);
		if (!IntersectRect(&part, &body, &bar)) continue;
		bOpen = (way == ONEWAY_RIGHT) ? body.left < left + BARRIGHT : (way == ONEWAY_LEFT) ? body.right > left + BARLEFT :
				(way == ONEWAY_UP) ? body.bottom > top : body.top < top + BARBOTTOM;	// see OneWayIsOpen
		if (bOpen) return ICON_ONEWAYOPEN + way;
	}
	return icon;
}
