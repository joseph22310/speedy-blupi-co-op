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
#include "step.h"

// Not in the original: blocks that only own levels have (custom.h) and that change how Blupi goes through a level.

/////////////////////////////////////////////////////////////////////////////
// Ice
//
// Who walks on ice needs a moment until he is as fast as usual, and slides on for a while when no key is pressed, or when
// he turns around. He takes this speed with him when he jumps or falls. On any other ground, he walks like always.

#define ICEONE		16			// m_iceSpeed counts in these parts of a pixel, for a step
#define ICEFULL		(8 * ICEONE)	// as fast as he usually walks
#define ICEGO		10			// how much the speed changes in a step: with a key...
#define ICESTOP		4			// ...without one. From the full speed, he slides over two cells

static int IconAt(CDecor* pDecor, int x, int y)
{
	return pDecor->GetCellIcon(x / DIMOBJX, y / DIMOBJY);
}

static BOOL IsSolid(int icon)		// where he stands on it
{
	int		i;

	icon = BlockGetRule(icon);
	if (icon < 0 || icon >= MAXQUART) return FALSE;
	for (i = 0; i < 4; i++)
	{
		if (table_decor_quart[icon * 16 + i + (GravityIsUp() ? 12 : 0)] != 0) return TRUE;		// the upper side, or the lower one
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
	BOOL	bFoot;

	bFoot = m_blupiFocus && !IsBlupiVehicle() && !m_blupiBalloon && !m_blupiEcrase && !m_blupiNage && !m_blupiSurf && !m_blupiSuspend &&
		m_blupiTransport == -1 && m_blupiAction != ACTION_PUSH && m_blupiAction != ACTION_POP && m_blupiAction != ACTION_STOPPOP;
	if (!bFoot || FlyIsOn() || CheatIsOn(CHEAT_STEADY))
	{
		m_iceSpeed = 0;
		m_iceAir = FALSE;
		return walk;
	}
	if (m_blupiAir ? !m_iceAir : !IceIsUnder(pos))
	{
		m_iceSpeed = walk * ICEONE;		// this is what he comes onto the ice with
		m_iceAir = FALSE;
		return walk;
	}
	m_iceAir = TRUE;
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
		else
		{
			if (m_blupiAir) step *= 2;
			step = step * full / ICEFULL;
		}
		if (m_iceSpeed < key * full) m_iceSpeed = min(m_iceSpeed + step, key * full);
		else m_iceSpeed = max(m_iceSpeed - step, key * full);
		if (m_blupiAir && m_iceSpeed == 0) m_iceAir = FALSE;
	}
	return m_iceSpeed / ICEONE;
}

BOOL CDecor::IceIsSliding()
{
	return m_iceAir && abs(m_iceSpeed) >= ICEONE;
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
