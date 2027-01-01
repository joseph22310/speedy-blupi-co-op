// DecBlupi.cpp
//

#include "chestdoor.h"
#include "misc.h"
#include "decor.h"
#include "electric.h"
#include "gravity.h"
#include "hubgame.h"
#include "deccustom.h"
#include "cheats.h"
#include "game.h"
#include "settings.h"
#include "text.h" // debug
//#include "resource.h"
#include "obstacle.h"
#include "record.h"
#include "dectables.h"
#include "solo.h"
#include "step.h"
#include "submarine.h"
#include "colors.h"

// get Blupi's current graphics channel
// (changes for certain actions such as burned or glued)
int CDecor::GetBlupiChannelActual()
{
	if (m_bMulti && m_blupiChannel == CHBLUPI && m_team > 0) {
		return GetBlupiChannel(m_team); // original: m_team + CHBLUPI1 - 1
	}
	else if (m_blupiChannel == CHBLUPI && CheatIsDisco(-1)) return GetBlupiChannel(CheatGetColor(-1)); // not in the original
	else return GetChannelColor(m_blupiChannel); // original: m_blupiChannel
}

// get the graphics channel corresponding to Blupi's team
// (for Personal bomb, etc)
int CDecor::GetBlupiChannelStandard()
{
	if (m_bMulti && m_team > 0) {
		return GetBlupiChannel(m_team);
	}
	else return CHBLUPI;
}

// Not in the original: the color of Blupi with only one player, see WM_BUTTON22 in CEvent. It takes the
// place of the usual one, and the other way round: the bombs of all players can be in the same level.
// This is only for drawing. The channels in the level and in the saved games are the usual ones.
int CDecor::GetChannelColor(int channel)
{
	int color = GetIconColor();

	if (color == 0) return channel;
	if (channel == CHBLUPI) return GetBlupiChannel(color);
	if (channel == GetBlupiChannel(color)) return CHBLUPI;
	return channel;
}

// get various flags relating to Blupi's current state
void CDecor::GetBlupiInfo(BOOL* bHelico, BOOL* bJeep, BOOL* bSkate, BOOL* bNage)
{
	*bHelico = m_blupiHelico;
	*bJeep = m_blupiJeep | m_blupiTank;
	*bSkate = m_blupiSkate;
	*bNage = m_blupiNage | m_blupiSurf;
}

// set blupi's current graphics icon according to his state
// from ghidra
void CDecor::BlupiSearchIcon()

{
	int phase;
	int action = m_blupiAction;
	int icon = 2;

	if (m_blupiVent && !m_blupiHelico && !m_blupiOver)
	{
		if (action == ACTION_STOP) action = ACTION_VERTIGO;
		if (action == ACTION_MARCH) action = ACTION_PUSH;
	}

	if (m_blupiHelico)
	{
		if (action == ACTION_STOP) action = ACTION_STOPHELICO;
		if (action == ACTION_MARCH) action = ACTION_MARCHHELICO;
		if (action == ACTION_TURN) action = ACTION_TURNHELICO;
		if (action == ACTION_ADVANCE) action = ACTION_STOPHELICO;
		if (action == ACTION_RECEDE) action = ACTION_STOPHELICO;
	}

	if (m_blupiOver)
	{
		if (action == ACTION_STOP) action = ACTION_STOPOVER;
		if (action == ACTION_MARCH) action = ACTION_MARCHOVER;
		if (action == ACTION_TURN) action = ACTION_TURNOVER;	
		if (action == ACTION_ADVANCE) action = ACTION_STOPOVER;
		if (action == ACTION_RECEDE) action = ACTION_STOPOVER;
	}

	if (m_blupiJeep)
	{
		if (action == ACTION_STOP) action = ACTION_STOPJEEP;
		if (action == ACTION_MARCH) action = ACTION_MARCHJEEP;
		if (action == ACTION_ADVANCE) action = ACTION_MARCHJEEP;
		if (action == ACTION_TURN) action = ACTION_TURNJEEP;
	}

	if (m_blupiTank)
	{
		if (action == ACTION_STOP) action = ACTION_STOPTANK;
		if (action == ACTION_MARCH) action = ACTION_MARCHTANK;
		if (action == ACTION_ADVANCE) action = ACTION_MARCHTANK;
		if (action == ACTION_TURN) action = ACTION_TURNTANK;
	}

	if (m_blupiSkate)
	{
		if (action == ACTION_STOP) action = ACTION_STOPSKATE;
		if (action == ACTION_MARCH) action = ACTION_MARCHSKATE;
		if (action == ACTION_ADVANCE) action = ACTION_MARCHSKATE;
		if (action == ACTION_TURN) action = ACTION_TURNSKATE;
		if (action == ACTION_TURNAIR && !HasFirstRules()) action = ACTION_TURNSKATE;
		if (action == ACTION_JUMP) action = ACTION_JUMPSKATE;
		if (action == ACTION_AIR) action = ACTION_AIRSKATE;
	}

	if (m_blupiNage)
	{
		if (action == ACTION_STOP) action = ACTION_STOPNAGE;
		if (action == ACTION_MARCH) action = ACTION_MARCHNAGE;
		if (action == ACTION_TURN) action = ACTION_TURNNAGE;
		if (m_blupiVitesse.x == 0)
		{
			if (action == ACTION_STOPNAGE) action = ACTION_STOPSURF;
			if (action == ACTION_MARCHNAGE) action = ACTION_MARCHSURF;
		}
	}

	if (m_blupiSurf)
	{
		if (action == ACTION_STOP) action = ACTION_STOPSURF;
		if (action == ACTION_MARCH) action = ACTION_MARCHSURF;
		if (action == ACTION_TURN) action = ACTION_TURNSURF;
	}

	if (m_blupiSuspend)
	{
		if (action == ACTION_STOP) action = ACTION_STOPSUSPEND;
		if (action == ACTION_MARCH) action = ACTION_MARCHSUSPEND;
		if (action == ACTION_TURN) action = ACTION_TURNSUSPEND;
		if (action == ACTION_JUMP) action = ACTION_JUMPSUSPEND;
	}

	if (m_blupiBalloon) action = ACTION_BALLOON;

	if (m_blupiEcrase)
	{
		if (action == ACTION_STOP) action = ACTION_STOPECRASE;
		if (action == ACTION_MARCH) action = ACTION_MARCHECRASE;
		if (action == ACTION_TURN) action = ACTION_MARCHECRASE;
	}

	if (action == ACTION_STOP && g_bStepEnd)
	{
		phase = m_blupiPhase % 330;
		if (phase == 125 ||
			phase == 129 ||
			phase == 135 ||
			phase == 139 ||
			phase == 215 ||
			phase == 219 ||
			phase == 225 ||
			phase == 229 ||
			phase == 235 ||
			phase == 239 ||
			phase == 245 ||
			phase == 249 ||
			phase == 255 ||
			phase == 259 ||
			phase == 265 ||
			phase == 269)
		{
			PlaySound(SOUND_PATIENT, m_blupiPos, FALSE);
		}
	}
	if (action == ACTION_STOPSUSPEND && g_bStepEnd && (((phase = m_blupiPhase % 328, phase == 0x76 || (phase == 0xe6)) || (phase == 0x116))))
	{
		PlaySound(SOUND_SINGE, m_blupiPos, FALSE);
	}
	if ((action == ACTION_STOPSURF || action == ACTION_MARCHSURF) && m_blupiPhase % 12 == 0 && m_blupiSurf && g_bStepEnd)
	{
		MoveObjectTiplouf(m_blupiPos);
	}
	int blupiPhase = m_blupiPhase;
	// not in the original: the next picture only comes at the end of the step. A movement can end there, and then its next
	// picture must never be seen: after turning, it was the first one again, where he still looks to the other side
	if (!g_bStepEnd && blupiPhase > 0) blupiPhase--;
	if (action == ACTION_MARCH && CheatIsOn(CHEAT_FAST)) blupiPhase *= 2; // not in the original: his feet too
	for (int i = 0; table_blupi[i] != 0; i += table_blupi[i + 1] + 3)
	{
		if (action == table_blupi[i])
		{
			phase = table_blupi[i + 2];
			if (phase == 0 || blupiPhase <= phase)
			{
				phase = blupiPhase % table_blupi[i + 1];
			}
			icon = table_blupi[i + 3 + phase];
			break;
		}
	}
	// original: 0x40a2da
	if (action == ACTION_CLEAR1 ||
		action == ACTION_CLEAR2 ||
		action == ACTION_CLEAR3 ||
		action == ACTION_GLU ||
		(action == ACTION_ELECTRO && icon < 0x10a))
	{
		m_blupiChannel = CHELEMENT;
	}
	else
	{
		m_blupiChannel = CHBLUPI;
	}
	// original: 0x40a311
	if ((m_blupiDir == DIR_LEFT && !m_blupiInvert) || (m_blupiDir == DIR_RIGHT && m_blupiInvert))
	{
		if (m_blupiChannel == CHBLUPI)
		{
			if (action == ACTION_STOPSUSPEND)
			{
				if (icon == 0x90) icon = 0x9e;
				if (icon == 0x8f) icon = 0x91;
				if (icon == 0x97) icon = 0x92;
			}
			if (icon > -1 && icon < 0x14f)
			{
				icon = table_mirror[icon];
			}
		}
		if (true && m_blupiChannel == CHELEMENT && icon > 0xa7 && icon < 0xac)
		{
			icon = (icon + 4);
		}
	}
	m_blupiIcon = icon;
	if (g_bStepEnd) m_blupiPhase++;
}

// Not in the original: Blupi just has lost his balloon, the bomb that did it leaves him alone until he is
// away from it. The levels of the first game only have this, not the same for the vehicles.
BOOL g_bBalloonEnd = FALSE;

// Not in the original either: what BlupiStep keeps from one part of a step to the next one.
static BOOL		bWasAir, bLanded;	// who lands during a step stays on the ground until its end
static POINT	posGlu;				// it leaves when the helicopter is out of its way
static int		timeShield;
static POINT	scrollStart, scrollBlupi, scrollAdd;

BOOL CDecor::BlupiIsGround()
{
	if (m_blupiTransport == -1)
	{
		RECT rect = BlupiRect(m_blupiPos);
		GravityBand(&rect, m_blupiPos.y, DIMBLUPIY - 2, DIMBLUPIY - 1); // not in the original: GravityBand, like in all the other places
		return DecorDetect(rect, TRUE);
	}
	else {
		return FALSE;
	}
}

// Not in the original: does the level look like one of the first game?
BOOL CDecor::HasFirstLook()
{
	return m_region >= REGION_FIRST;
}

// Not in the original: the levels of the first game keep its rules, wherever the second one has changed
// them. For the levels made by the user, it is the background that tells the game. What only the second
// game has (its blocks, objects and cheats) works everywhere.
BOOL CDecor::HasFirstRules()
{
	if (m_bPrivate) return HasFirstLook();
	return GetWorldGame(m_mission) == GAME_FIRST;
}

// Not in the original: Blupi comes out of the water, and is taller on his feet than when he swims. The
// original moves him by dy without a look at the ground, and he could get stuck in it for ever. If there
// is no room for him, this returns the nearest move with enough room. The limits are so small that he
// always stays on the same side of a wall.

int CDecor::BlupiOutWater(int dy)
{
	BOOL	bNage = m_blupiNage, bSurf = m_blupiSurf;
	int		detectIcon = m_detectIcon;
	int		i, result = dy;

	m_blupiNage = m_blupiSurf = FALSE;
	for (i = 0; i <= 50 * 2; i++)
	{
		POINT pos = m_blupiPos;
		int move = dy + (i % 2 ? -(i + 1) / 2 : i / 2);

		if (move < -20 || move > 30) continue;
		pos.y += move;
		if (!DecorDetect(BlupiRect(pos)))
		{
			result = move;
			break;
		}
	}
	m_blupiNage = bNage;
	m_blupiSurf = bSurf;
	m_detectIcon = detectIcon;
	return result;
}

// get Blupi's hitbox according to his state
RECT CDecor::BlupiRect(POINT pos)
{
	RECT result;
	if (GravityIsUp()) // not in the original, like the next one
	{
		result.left = pos.x + 12;
		result.right = pos.x + DIMBLUPIX - 12;
		GravityBand(&result, pos.y, 11, DIMBLUPIY - 2);
	}
	else if (m_blupiHelico == VEHICLE_SUB)
	{
		result.left = pos.x + 6;
		result.right = pos.x + DIMBLUPIX - 6;
		result.top = pos.y + 12;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if (HasFirstRules() && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase)
	{
		// the first game has only this one, see also the end of the move in BlupiStep
		result.left = pos.x + 12;
		result.right = pos.x + DIMBLUPIX - 12;
		result.top = pos.y + 11;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if ((m_blupiNage || m_blupiSurf) && !FlyIsOn())
	{
		result.left = pos.x + 12;
		result.right = pos.x + DIMBLUPIX - 12;
		if (m_blupiAction == ACTION_STOP)
		{
			result.top = pos.y + 5;
			result.bottom = pos.y + DIMBLUPIY - 10;
		}
		else
		{
			result.top = pos.y + 15;
			result.bottom = pos.y + DIMBLUPIY - 10;
		}
	}
	else if (m_blupiJeep)
	{
		result.left = pos.x + 2;
		result.right = pos.x + DIMBLUPIX - 2;
		result.top = pos.y + 10;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if (m_blupiTank)
	{
		result.left = pos.x + 2;
		result.right = pos.x + DIMBLUPIX - 2;
		result.top = pos.y + 10;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if (m_blupiOver)
	{
		result.left = pos.x + 2;
		result.right = pos.x + DIMBLUPIX - 2;
		result.top = pos.y + 2;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if (m_blupiBalloon)
	{
		result.left = pos.x + 10;
		result.right = pos.x + DIMBLUPIX - 10;
		result.top = pos.y + 5;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else if (m_blupiEcrase)
	{
		result.left = pos.x + 5;
		result.right = pos.x + DIMBLUPIX - 5;
		result.top = pos.y + 39;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	else
	{
		result.left = pos.x + 12;
		result.right = pos.x + DIMBLUPIX - 12;
		result.top = pos.y + 11;
		result.bottom = pos.y + DIMBLUPIY - 2;
	}
	return result;
}

// prevent blupi from getting stuck in blocks
void CDecor::BlupiAdjust()
{
	int i;
	RECT tinyRect = BlupiRect(m_blupiPos);

	if (!DecorDetect(tinyRect))
	{
		return;
	}
	for (i = 0; i < 50; i++)
	{
		RECT rect = tinyRect;
		if (GravityIsUp()) rect.top = rect.bottom - 2; // his head
		else rect.bottom = rect.top + 2;
		rect.left = m_blupiPos.x + 12;
		rect.right = m_blupiPos.x + 60 - 12;
		if (!DecorDetect(rect))
		{
			break;
		}
		tinyRect.top += GravityWay(2);
		tinyRect.bottom += GravityWay(2);
		m_blupiPos.y = m_blupiPos.y + GravityWay(2);
	}
	for (i = 0; i < 50; i++)
	{
		RECT rect = tinyRect;
		rect.right = rect.left + 2;
		GravityBand(&rect, m_blupiPos.y, 11, 60 - 2);
		if (!DecorDetect(rect))
		{
			break;
		}
		tinyRect.left += 2;
		tinyRect.right += 2;
		m_blupiPos.x = m_blupiPos.x + 2;
	}
	for (i = 0; i < 50; i++)
	{
		RECT rect = tinyRect;
		rect.left = rect.right - 2;
		GravityBand(&rect, m_blupiPos.y, 11, 60 - 2);
		if (!DecorDetect(rect))
		{
			break;
		}
		tinyRect.left -= 2;
		tinyRect.right -= 2;
		m_blupiPos.x = m_blupiPos.x - 2;
	}
	for (i = 0; i < 50; i++)
	{
		RECT rect = tinyRect;
		rect.right = rect.left + 2;
		if (!DecorDetect(rect))
		{
			break;
		}
		tinyRect.left += 2;
		tinyRect.right += 2;
		m_blupiPos.x = m_blupiPos.x + 2;
	}
	for (i = 0; i < 50; i++)
	{
		RECT rect = tinyRect;
		rect.left = rect.right - 2;
		if (!DecorDetect(rect))
		{
			return;
		}
		tinyRect.left -= 2;
		tinyRect.right -= 2;
		m_blupiPos.x = m_blupiPos.x - 2;
	}
}

BOOL CDecor::BlupiBloque(POINT pos, int dir)
{
	RECT rect = BlupiRect(pos);
	rect.top = rect.bottom - 20;
	rect.bottom -= 2;
	if (dir > 0)
	{
		rect.left = rect.right - 2;
	}
	if (dir < 0)
	{
		rect.right = rect.left + 2;
	}
	return DecorDetect(rect);
}

// Not in the original: returns the way of a lift for the whole step.
static POINT LiftWay(const MoveObject& lift)
{
	POINT way = { 0, 0 };

	if (lift.step == STEP_ADVANCE && lift.time < lift.stepAdvance)
	{
		way = lift.posEnd - lift.posStart;
		way = way * (lift.time + 1) / lift.stepAdvance - way * lift.time / lift.stepAdvance;
	}
	if (lift.step == STEP_RECEDE && lift.time < lift.stepRecede)
	{
		way = lift.posStart - lift.posEnd;
		way = way * (lift.time + 1) / lift.stepRecede - way * lift.time / lift.stepRecede;
	}
	return way;
}

// Not in the original: Blupi has jumped from a lift at the beginning of this step. It doesn't carry him
// anymore, but he goes its way until the end of the step, as if the step was made in one part.
static POINT g_jumpLift = { 0, 0 };

#define STATE(name)	move(&name, sizeof(name), 4, FALSE)

void BlupiState(StateMove move)
{
	STATE(g_bBalloonEnd);
	STATE(bWasAir);
	STATE(bLanded);
	STATE(posGlu);
	STATE(timeShield);
	STATE(scrollStart);
	STATE(scrollBlupi);
	STATE(scrollAdd);
	STATE(g_jumpLift);
}

// Not in the original: how much faster than SCROLL_SPEED the camera is, if Blupi is further away from it than
// margin (see 0x413116). from is his distance at the beginning of the step and to is the one now, both from where
// the camera was at the beginning. Returns the way since then, STEPONE for each pixel.

static LONGLONG ScrollFaster(int from, int to, int margin)
{
	LONGLONG dist = (LONGLONG)from * g_stepTo + (LONGLONG)(to - from) * STEPONE;

	if (dist < 0) dist = -dist;
	dist = (dist - (LONGLONG)margin * g_stepTo) / 4;
	if (dist <= 0) return 0;
	return g_bStepEnd ? dist / STEPONE * STEPONE : dist;
}

// handle Blupi's movement and current state.
void CDecor::BlupiStep()
{
	FlyBegin(); // not in the original, like all the others of cheats.h
	HeadBegin();
	DeadFloat();
	GravityBegin();
	WaterFloor water(CheatIsOn(CHEAT_WATER) && !GravityIsHigh() && !m_blupiNage && !m_blupiSurf, m_blupiPos.y + DIMBLUPIY - BLUPIFLOOR);
	BOOL bNear;
	int icon;
	POINT tinyPoint;
	POINT tinyPoint2 = m_blupiPos; // = m_blupiPos ?
	if (g_bStepBegin && !HasFirstRules() && !FlyIsGhost()) BlupiAdjust();
	//m_blupiLastPos = m_blupiPos;
	POINT end = m_blupiPos;
	int lastBlupiAction = m_blupiAction;
	BOOL bLastBlupiAir = m_blupiAir;
	BOOL bAirStart = FALSE;
	BOOL bIsOpen = FALSE; 
	BOOL bIsOpen2 = FALSE; 
	int num;
	end.x += m_blupiVector.x;
	end.y += m_blupiVector.y;
	if (g_bStepBegin)
	{
		g_jumpLift = POINT(0, 0);
	}
	else if (m_blupiAir && m_blupiTransport == -1)
	{
		end.x += StepPart(g_jumpLift.x);
		end.y += StepPart(g_jumpLift.y);
	}
	RECT rect;
	if (m_blupiVector.x != 0 || m_blupiVector.y != 0)
	{
		rect = BlupiRect(m_blupiPos);
		GravityBand(&rect, m_blupiPos.y, 11, DIMBLUPIY - 2);
		TestPath(rect, m_blupiPos, &end);
	}
	m_blupiVent = FALSE;
	if (g_bStepBegin) bLanded = FALSE;
	else if (bWasAir && !m_blupiAir) bLanded = TRUE;
	bWasAir = m_blupiAir;
	if (m_blupiTransport == -1 && !m_blupiJeep && !m_blupiTank && !m_blupiSkate
		&& m_blupiFocus && !FlyIsOn() && !CheatIsOn(CHEAT_STEADY))
	{
		num = GravityGetFan(POINT(end.x + DIMBLUPIX / 2, end.y + DIMBLUPIY / 2)); // original: m_decor
		if (num == 110)
		{
			end.x -= StepPart(9);
		}
		if (num == 114)
		{
			end.x += StepPart(9);
		}
		if (num == 118 && (!bLanded || GravityIsUp()))
		{
			end.y -= StepPart(20);
		}
		if (num == 122 && (!bLanded || !GravityIsUp()))
		{
			end.y += StepPart(20);
		}
		if (num >= 110 && num <= 125)
		{
			m_blupiVent = TRUE;
			rect.left = m_blupiPos.x + 12;
			rect.right = m_blupiPos.x + DIMBLUPIX - 12;
			GravityBand(&rect, m_blupiPos.y, 11, DIMBLUPIY - 2);
			TestPath(rect, m_blupiPos, &end);
		}
	}
	if (m_blupiTransport == -1)
	{
		rect = BlupiRect(end);
		GravityBand(&rect, end.y, DIMBLUPIY - 2, DIMBLUPIY - 1);
		bAirStart = !DecorDetect(rect);
	}
	else
	{
		bAirStart = FALSE;
	}
	rect = BlupiRect(end);
	GravityBand(&rect, end.y, 10, 20);
	BOOL bHeadDetect = DecorDetect(rect); // original: 0x40aaca
	int detectIcon = m_detectIcon;
	// not in the original: g_bStepBegin, because the way of a fall or a jump begins with a whole step
	if (g_bStepBegin &&
		!m_blupiAir &&
		!IsBlupiMotorVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus &&
		bAirStart)
	{
		if (m_blupiFocus)
		{
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
		}
		m_blupiVitesse.y = 1;
		m_blupiAir = TRUE;
		bLastBlupiAir = TRUE;
	}
	if (g_bStepBegin &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		!m_blupiAir &&
		m_blupiHelico != VEHICLE_SUB && // not in the original
		IsRessort(end))
	{
		if (IsBlupiVehicle() &&
			!m_blupiShield &&
			!m_bSuperBlupi)
		{
			m_blupiHelico = FALSE;
			m_blupiOver = FALSE;
			m_blupiJeep = FALSE;
			m_blupiTank = FALSE;
			m_blupiSkate = FALSE;
			tinyPoint.x = end.x - 34;
			tinyPoint.y = end.y - 34;
			ObjectStart(GravityThing(tinyPoint, 64, 64), TYPE_EXPLO2, 0, TRUE); // original: 0x40ac07
			m_decorAction = 1;
			m_decorPhase = 0;
			StopVehicleSound();
			PlaySound(SOUND_BOUM, m_blupiPos);
		}
		if (m_blupiFocus && !IsDeadAction(m_blupiAction))
		{
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
		}
		if (m_keyPress & KEY_JUMP && m_blupiFocus)
		{
			if (m_keyPress & KEY_UP)
			{
				m_blupiVitesse.y = (m_blupiPower ? -29 : -25);
			}
			else if (m_keyPress & KEY_DOWN)
			{
				m_blupiVitesse.y = (m_blupiPower ? -19 : -16);
			}
			else
			{
				m_blupiVitesse.y = (m_blupiPower ? -25 : -19);
			}
		}
		else
		{
			m_blupiVitesse.y = (m_blupiPower ? -16 : -10);
		}
		m_blupiAir = TRUE;
		bLastBlupiAir = TRUE;
		PlaySound(SOUND_RESSORT, end);
	}
	if (g_bStepBegin && SpringThrow(end, FALSE) && m_blupiAir) bLastBlupiAir = TRUE; // not in the original, like the next one
	BOOL bAirJump = AirJumpBegins();
	if ((m_keyPress & KEY_JUMP || bAirJump) &&
		!IsBlupiMotorVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend
		&& m_blupiFocus)
	{
		if (m_blupiAction != ACTION_JUMP &&
			m_blupiAction != ACTION_TURN &&
			!m_blupiAir)
		{
			m_blupiAction = ACTION_JUMP;
			m_blupiPhase = 0;
		}
		if ((m_blupiAction == ACTION_JUMP && m_blupiPhase == 3 && g_bStepBegin) || bAirJump)
		{
			if (m_blupiTransport != -1 && m_blupiTransport < HEADFIRST) g_jumpLift = LiftWay(m_moveObject[m_blupiTransport]);
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
			if (m_blupiSkate)
			{
				PlaySound(SOUND_JUMP1, end);
				m_blupiVitesse.y = (m_blupiPower ? -17 : -13); // original: 0x40afef
			}
			else
			{	
				if (m_keyPress & KEY_UP)
				{
					PlaySound(SOUND_JUMP2, end);
					m_blupiVitesse.y = (m_blupiPower ? -26 : -22);
				}
				else if (m_keyPress & KEY_DOWN)
				{
					PlaySound(SOUND_JUMP0, end);
					m_blupiVitesse.y = (m_blupiPower ? -16 : -12);
				}
				else
				{
					PlaySound(SOUND_JUMP1, end);
					m_blupiVitesse.y = (m_blupiPower ? -22 : -16);
				}
			}
			m_blupiAir = TRUE;
			bLastBlupiAir = TRUE;
		}
	}
	if (m_blupiAir)
	{
		if (g_bStepBegin && bHeadDetect && m_blupiVitesse.y < 0 && !SpringThrow(end, TRUE)) // not in the original: SpringThrow
		{
			if (m_blupiVitesse.y < (HasFirstRules() ? -13 : -14) && !IsDeadAction(m_blupiAction) && !m_blupiSkate)
			{
				m_blupiJumpAie = TRUE;
				PlaySound(SOUND_JUMPAIE, end);
			}
			else
			{
				PlaySound(SoundEnviron(SOUND_JUMPTOC, detectIcon), end);
			}
			m_blupiVitesse.y = 1;
		}
		end.y += GravityWay(StepPart(m_blupiVitesse.y * 2));
		if (g_bStepEnd)
		{
			m_blupiVitesse.y = FallSpeed(m_blupiVitesse.y);
		}
		rect = BlupiRect(end);
		GravityBand(&rect, end.y, DIMBLUPIY - 30, DIMBLUPIY - 1);
		if (m_blupiVitesse.y >= 0 && DecorDetect(rect))
		{
			if (GravityIsHigh()) GravityLand(&end);
			else end.y = end.y / 32 * 32 + BLUPIOFFY;
			if (!IsRessort(end))
			{
				PlaySound(SoundEnviron(SOUND_JUMPEND, m_detectIcon), end);
			}
			if (m_blupiFocus)
			{
				if (m_blupiVitesse.y > 20)
				{
					m_blupiAction = ACTION_STOPJUMP; // ??
				}
				else
				{
					m_blupiAction = ACTION_STOPJUMP;
				}
				m_blupiPhase = 0;
			}
			m_blupiAir = FALSE;
			if (m_blupiJumpAie)
			{
				m_blupiJumpAie = FALSE;
				m_blupiAction = ACTION_JUMPAIE;
				m_blupiPhase = 0;
			}
		}
		rect.left = end.x + 20;
		rect.right = end.x + DIMBLUPIX - 20;
		rect.top = end.y + DIMBLUPIY - 35; // original: 0x40b251 (end.y + 25)
		rect.bottom = end.y + DIMBLUPIY - 1;
		icon = GravityIsHigh() ? -1 : AscenseurDetect(rect, m_blupiPos, end);
		if (icon == -1 && !GravityIsHigh()) icon = HeadDetect(m_blupiPos, end); // not in the original
		if (m_blupiVitesse.y >= 0 && icon != -1)
		{
			m_blupiTransport = icon;
			bAirStart = FALSE;
			PlaySound(SOUND_JUMPEND, end, FALSE);
			end.y = LiftGetY(icon) - DIMOBJY + BLUPIOFFY; // original: m_moveObject[icon].posCurrent.y
			if (m_blupiFocus)
			{
				if (m_blupiVitesse.y > 20)
				{
					m_blupiAction = ACTION_STOPJUMP; // ???
				}
				else
				{
					m_blupiAction = ACTION_STOPJUMP;
				}
				m_blupiPhase = 0;
			}
			m_blupiAir = FALSE;
			if (m_blupiJumpAie)
			{
				m_blupiJumpAie = FALSE;
				m_blupiAction = ACTION_JUMPAIE;
				m_blupiPhase = 0;
			}
		}
		if (!m_blupiAir && !g_bStepEnd)
		{
			m_blupiVitesse.y = FallSpeed(m_blupiVitesse.y); // the end of the step doesn't do it anymore
		}
	} // if (m_blupiAir)

	switch (m_blupiAction)
	{
	case ACTION_JUMPAIE:
		if (m_blupiPhase == 30) StopBlupi(TRUE);
		break;
	case ACTION_CHARGE:
		if (m_blupiPhase == 64)
		{
			StopBlupi(TRUE);
			m_blupiCloud = TRUE;
			m_blupiTimeShield = 100;
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			PlaySound(SOUND_STARTCLOUD, end); // original: 0x40b392 (push 0x37)
		}
		break;
	case ACTION_HELICOGLU:
		if (m_blupiPhase == 8)
		{
			SlimeUse slime(SlimeGetShot()); // not in the original
			if (g_bStepBegin)
			{
				posGlu.x = m_blupiPos.x;
				posGlu.y = m_blupiPos.y + 40;
				if (m_blupiVitesse.y > 0)
				{
					posGlu.y += m_blupiVitesse.y * 4;
				}
				m_blupiVitesse.y -= 10;
			}
			if (g_bStepEnd && ObjectStart(posGlu, TYPE_BALLE, 55, TRUE)) // original: 0x40b3f9
			{
				PlaySound(SOUND_FIREOK, m_blupiPos);
				m_blupiTimeFire = 10;
				m_blupiBullet--;
				RecordCount(STAT_SHOTS);
			}
		}
		if (m_blupiPhase == 14) StopBlupi(TRUE);
		break;
	case ACTION_OUF1a:
	case ACTION_OUF1b:
		if (m_blupiPhase == 29) StopBlupi(TRUE);
		break;
	case ACTION_OUF2:
		if (m_blupiPhase == 32) StopBlupi(TRUE);
		break;
	case ACTION_OUF3:
		if (m_blupiPhase == 34) StopBlupi(TRUE);
		break;
	case ACTION_OUF4:
		if (m_blupiPhase == 40)
		{
			StopBlupi(TRUE);
			icon = MoveObjectDetect(end, &bNear);
			if (icon != -1 && !bNear && end.y - BLUPIFLOOR == m_moveObject[icon].posCurrent.y)
			{
				if (m_blupiDir == DIR_RIGHT && end.x < m_moveObject[icon].posCurrent.x)
				{
					tinyPoint.x = end.x - 16;
					tinyPoint.y = end.y;
					int num2 = MoveObjectDetect(tinyPoint, &bNear);
					if (num2 == -1)
					{
						m_blupiAction = ACTION_RECEDE;
						m_blupiPhase = 0;
					}
				}
				if (m_blupiDir == DIR_LEFT && end.x > m_moveObject[icon].posCurrent.x)
				{
					tinyPoint.x = end.x + 16;
					tinyPoint.y = end.y;
					int num2 = MoveObjectDetect(tinyPoint, &bNear);
					if (num2 == -1)
					{
						m_blupiAction = ACTION_RECEDE;
						m_blupiPhase = 0;
					}
				}
			}
		}
		break;
	case ACTION_OUF5:
		if (m_blupiPhase == 4 && g_bStepBegin) PlaySound(SOUND_OUF2, m_blupiPos);
		if (m_blupiPhase == 44) StopBlupi(TRUE);
		break;
	case ACTION_MOCKERY:
		if (m_blupiPhase == 1 && g_bStepBegin)
		{
			PlaySound(SOUND_MOCKERY, m_blupiPos);
			m_blupiTimeMockery = 200;
		}
		if (m_blupiPhase == 92) StopBlupi(TRUE);
		break;
	case ACTION_MOCKERYi:
		if (m_blupiPhase == 6 && g_bStepBegin)
		{
			PlaySound(SOUND_MOCKERY, m_blupiPos);
			m_blupiTimeMockery = 200;
		}
		if (m_blupiPhase == 104) StopBlupi(TRUE);
		break;
	case ACTION_MOCKERYp:
		if (m_blupiPhase == 4 && g_bStepBegin) PlaySound(SOUND_OUF2, m_blupiPos);
		if (m_blupiPhase == 60) StopBlupi(TRUE);
		break;
	case ACTION_NON:
		if (m_blupiPhase == 18) StopBlupi(TRUE);
		break;
	case ACTION_STOPMARCH:
		if (m_blupiPhase == 3) StopBlupi();
		break;
	case ACTION_STOPJUMP:
		if (m_blupiPhase == 5) StopBlupi();
		break;
	case ACTION_STOPJUMPh:
		if (m_blupiPhase == 2 && g_bStepEnd)
		{
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
			m_blupiVitesse.y = -12;
			m_blupiAir = TRUE;
			bLastBlupiAir = TRUE;
		}
		break;
	case ACTION_SUCETTE:
		if (m_blupiPhase == 36) // original: 0x40b786
		{
			//ObjectStart(m_sucettePos, m_sucetteType, 0); // respawn item (winphone behavior)
			StopBlupi(TRUE);
			m_blupiPower = TRUE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = GravityPlace(m_blupiPos); // not in the original: GravityPlace
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			PlaySound(SOUND_STARTPOWER, end);
		}
		break;
	case ACTION_DRINK:
		if (m_blupiPhase == 36)
		{
			//ObjectStart(m_sucettePos, m_sucetteType, 0); // respawn item (winphone behavior)
			StopBlupi(TRUE);
			m_blupiHide = TRUE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = GravityPlace(m_blupiPos);
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			PlaySound(SOUND_STARTHIDE, end);
		}
	}

	if (m_keyPress & KEY_UP &&
		!(m_lastKeyPress & KEY_UP) &&
		IsBlupiStanding() &&
		m_blupiFocus)
	{
		m_blupiAction = ACTION_UP;
		m_blupiPhase = 0;
	}

	if (!(m_keyPress & KEY_UP) && // original: 0x40b922
		m_lastKeyPress & KEY_UP &&
		!m_blupiAir &&
		!IsBlupiVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		StopBlupi();
	}

	if (m_keyPress & KEY_DOWN &&
		!(m_lastKeyPress & KEY_DOWN) &&
		IsBlupiStanding() &&
		m_blupiAction != ACTION_DOWN &&
		m_blupiAction != ACTION_STOPPOP &&
		m_blupiFocus)
	{
		m_blupiAction = ACTION_DOWN;
		m_blupiPhase = 0;
	}

	if (m_keyPress & KEY_DOWN && 
		!(m_keyPress & (KEY_JUMP | KEY_LEFT | KEY_RIGHT)) &&
		IsBlupiStanding() &&
		m_blupiAction != ACTION_DOWN &&
		m_blupiAction != ACTION_STOPPOP &&
		m_blupiFocus)
	{
		m_blupiAction = ACTION_DOWN;
		m_blupiPhase = 0;
	}
	if (!(m_keyPress & KEY_DOWN) && // original: 0x40bb23
		m_lastKeyPress & KEY_DOWN &&
		!m_blupiAir &&
		!IsBlupiVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		StopBlupi();
	}
	if (m_blupiAction == ACTION_UP && m_blupiPhase == 4 && g_bStepBegin)
	{
		m_scrollAdd.y = GravityWay(-150);
		PlaySound(SOUND_LOOKUP, end);
	}
	if (m_blupiAction == ACTION_DOWN && m_blupiPhase == 4 && g_bStepBegin)
	{
		m_scrollAdd.y = GravityWay(150);
		PlaySound(SOUND_DOWN, end);
	}
	if (!IsBlupiVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend
		&& m_blupiFocus)
	{
		if (m_keyPress & KEY_DOWN &&
			!(m_keyPress & (KEY_JUMP | KEY_LEFT | KEY_RIGHT)) &&
			m_blupiAction != ACTION_STOPPOP &&
			m_blupiDir == DIR_LEFT &&
			(num = CaisseInFront()) != -1)
		{
			end.x = m_moveObject[num].posCurrent.x + 64 - 5;
			m_blupiAction = ACTION_STOPPOP;
			m_blupiPhase = 0;
			m_scrollAdd.y = 0;
			if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_POP, end);
		}
		if (m_keyPress & (KEY_DOWN | KEY_RIGHT) && 
			(m_keyPress & KEY_DOWN) && (m_keyPress & KEY_RIGHT) && // original: 0x40bcff
			!(m_keyPress & (KEY_JUMP | KEY_LEFT)) &&
			m_blupiAction != ACTION_POP &&
			m_blupiDir == DIR_LEFT &&
			CaisseInFront() != -1)
		{
			m_blupiAction = ACTION_POP;
			m_blupiPhase = 0;
			m_scrollAdd.y = 0;
			if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_POP, end);
		}
		if (m_keyPress & KEY_DOWN &&
			!(m_keyPress & (KEY_JUMP | KEY_LEFT | KEY_RIGHT)) &&
			m_blupiAction != ACTION_STOPPOP &&
			m_blupiDir == DIR_RIGHT &&
			(num = CaisseInFront()) != -1)
		{
			end.x = m_moveObject[num].posCurrent.x - DIMBLUPIX + 5;
			m_blupiAction = ACTION_STOPPOP;
			m_blupiPhase = 0;
			m_scrollAdd.y = 0;
			if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_POP, end);
		}
		if (m_keyPress & (KEY_DOWN | KEY_LEFT) && 
			(m_keyPress & KEY_DOWN) && (m_keyPress & KEY_LEFT) && // original: 0x40bdd4
			!(m_keyPress & (KEY_JUMP | KEY_RIGHT)) &&
			m_blupiAction != ACTION_POP &&
			m_blupiDir == DIR_RIGHT &&
			CaisseInFront() != -1)
		{
			m_blupiAction = ACTION_POP;
			m_blupiPhase = 0;
			m_scrollAdd.y = 0;
			if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_POP, end);
		}
		if (m_blupiAction == ACTION_POP && m_blupiActionOuf != ACTION_OUF3)
		{
			m_blupiActionOuf = ACTION_OUF3;
			m_blupiTimeOuf = 0;
		}
	}
	if (m_blupiAction != ACTION_STOPPOP &&
		m_blupiAction != ACTION_POP &&
		m_blupiFocus)
	{
		if (m_keyPress & KEY_LEFT && !(m_lastKeyPress & KEY_LEFT) && !m_blupiAir && m_keyPress & (KEY_UP | KEY_DOWN))
		{
			m_blupiAction = 1;
			m_blupiPhase = 0;
		}
		if (!(m_keyPress & KEY_LEFT) && m_lastKeyPress & KEY_LEFT && m_keyPress & (KEY_UP | KEY_DOWN))
		{
			m_blupiAction = 1;
			m_blupiPhase = 0;
		}
		if (m_keyPress & KEY_RIGHT && !(m_lastKeyPress & KEY_RIGHT) && !m_blupiAir && m_keyPress & (KEY_UP | KEY_DOWN))
		{
			m_blupiAction = 1;
			m_blupiPhase = 0;
		}
		if (!(m_keyPress & KEY_RIGHT) && m_lastKeyPress & KEY_RIGHT && m_keyPress & (KEY_UP | KEY_DOWN))
		{
			m_blupiAction = 1;
			m_blupiPhase = 0;
		}
	}
	int num3;
	int num4;
	int walk = 0; // not in the original: how far he walks in this step, see IceGetWay
	if (m_keyPress & KEY_LEFT && !(m_keyPress & KEY_RIGHT) && m_blupiFocus) // original: 0x40bf20
	{
		if (m_blupiDir == DIR_RIGHT &&
			m_blupiAction != ACTION_TURN &&
			m_blupiAction != ACTION_TURNAIR &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			((!m_blupiJeep && !m_blupiTank && !m_blupiSkate) || abs(m_blupiVitesse.x) <= (g_bStepBegin ? 8 : 7)))
		{
			if (m_blupiAir)
			{
				PlaySound(SOUND_TURN, end);
				m_blupiAction = ACTION_TURNAIR;
				m_blupiPhase = 0;
				m_blupiDir = DIR_LEFT;
			}
			else
			{
				if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_TURN, end);
				m_blupiAction = ACTION_TURN;
				m_blupiPhase = 0;
			}
		}
		if (m_blupiDir == DIR_LEFT &&
			m_blupiAction != ACTION_MARCH &&
			m_blupiAction != ACTION_PUSH &&
			m_blupiAction != ACTION_JUMP &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			!m_blupiAir)
		{
			m_blupiAction = ACTION_MARCH;
			m_blupiPhase = 0;
		}
		if (m_blupiDir == DIR_LEFT &&
			m_blupiAction != ACTION_TURN &&
			m_blupiAction != ACTION_JUMP &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend)
		{
			if (m_blupiAction == ACTION_PUSH)
			{
				end.x -= StepPart(CaisseGetMove(5));
			}
			else
			{
				num3 = m_blupiPhase;
				if (num3 > 3 || m_blupiAir)
				{
					num3 = 3;
				}
				num4 = table_vitesse_march[num3];
				if (m_blupiPower)
				{
					num4 *= 3;
					num4 /= 2;
				}
				if (CheatIsOn(CHEAT_FAST)) num4 *= 2; // not in the original
				walk = -num4; // original: end.x -= num4
			}
		}
		if (m_blupiDir == DIR_RIGHT && m_blupiAction == ACTION_POP)
		{
			end.x -= StepPart(CaisseGetMove(3));
		}
	} // if (m_keyPress & KEY_LEFT && m_blupiFocus)

	if (m_keyPress & KEY_RIGHT && !(m_keyPress & KEY_LEFT) && m_blupiFocus) // original: 0x40c14c
	{
		if (m_blupiDir == DIR_LEFT &&
			m_blupiAction != ACTION_TURN &&
			m_blupiAction != ACTION_TURNAIR &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			((!m_blupiJeep && !m_blupiTank && !m_blupiSkate) || abs(m_blupiVitesse.x) <= (g_bStepBegin ? 8 : 7)))
		{
			if (m_blupiAir)
			{
				PlaySound(SOUND_TURN, end);
				m_blupiAction = ACTION_TURNAIR;
				m_blupiPhase = 0;
				m_blupiDir = DIR_RIGHT;
			}
			else
			{
				if (g_bStepBegin || lastBlupiAction != ACTION_OUF3) PlaySound(SOUND_TURN, end);
				m_blupiAction = ACTION_TURN;
				m_blupiPhase = 0;
			}
		}
		if (m_blupiDir == DIR_RIGHT &&
			m_blupiAction != ACTION_MARCH &&
			m_blupiAction != ACTION_PUSH &&
			m_blupiAction != ACTION_JUMP &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			!m_blupiAir)
		{
			m_blupiAction = ACTION_MARCH;
			m_blupiPhase = 0;
		}
		if (m_blupiDir == DIR_RIGHT &&
			m_blupiAction != ACTION_TURN &&
			m_blupiAction != ACTION_JUMP &&
			m_blupiAction != ACTION_UP &&
			m_blupiAction != ACTION_DOWN &&
			m_blupiAction != ACTION_POP &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend)
		{
			if (m_blupiAction == ACTION_PUSH)
			{
				end.x += StepPart(CaisseGetMove(5));
			}
			else
			{
				num3 = m_blupiPhase;
				if (num3 > 3 || m_blupiAir)
				{
					num3 = 3;
				}
				num4 = table_vitesse_march[num3];
				if (m_blupiPower)
				{
					num4 *= 3;
					num4 /= 2;
				}
				if (CheatIsOn(CHEAT_FAST)) num4 *= 2; // not in the original
				walk = num4; // original: end.x += num4
			}
		}
		if (m_blupiDir == DIR_LEFT && m_blupiAction == ACTION_POP)
		{
			end.x += StepPart(CaisseGetMove(3));
		}
	} // if (m_keyPress & KEY_RIGHT && m_blupiFocus)
	end.x += StepPart(IceGetWay(walk, end, lastBlupiAction == ACTION_OUF3));

	if (m_blupiHelico)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 10)
		{
			m_blupiAction = ACTION_MARCH;
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiOver)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 7)
		{
			m_blupiAction = ACTION_MARCH;
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiJeep)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 7)
		{
			StopBlupi();
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiTank)
	{
		if (m_blupiAction == ACTION_TURN && m_blupiPhase == 12 && (g_bStepEnd || m_keyPress & KEY_FIRE)) // it can fire at once
		{
			StopBlupi();
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiSkate)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 7) // original: 0x40c433
		{
			StopBlupi();
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiNage || m_blupiSurf)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 10)
		{
			m_blupiAction = ACTION_MARCH;
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else if (m_blupiSuspend)
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 10)
		{
			StopBlupi();
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
	}
	else
	{
		if (g_bStepEnd && m_blupiAction == ACTION_TURN && m_blupiPhase == 6)
		{
			StopBlupi();
			if (m_blupiDir == DIR_LEFT) m_blupiDir = DIR_RIGHT;
			else m_blupiDir = DIR_LEFT;
		}
		if (g_bStepEnd && m_blupiAction == ACTION_TURNAIR && m_blupiPhase == 6)
		{
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
		}
	}

	if (g_bStepEnd && !m_blupiSuspend && m_blupiAction == ACTION_JUMP && m_blupiPhase == 3)
	{
		StopBlupi();
	}

	if ((!(m_keyPress & ~KEY_FIRE) || (m_keyPress & KEY_LEFT && m_keyPress & KEY_RIGHT)) && // original: 0x40c560
		!IsBlupiVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		m_blupiFocus)
	{
		if (m_blupiAction == ACTION_PUSH || m_blupiAction == ACTION_UP)
		{
			StopBlupi();
		}
		if (m_blupiAction == ACTION_MARCH)
		{
			if (m_blupiSuspend || m_blupiPhase < 10)
			{
				StopBlupi();
			}
			else
			{
				m_blupiAction = ACTION_STOPMARCH;
				m_blupiPhase = 0;
			}
		}
		if (m_blupiAction == ACTION_DOWN)
		{
			StopBlupi();
			PlaySound(SOUND_UP, end); // original: 0x40c671
		}
		m_scrollAdd.y = 0;
		if (lastBlupiAction == ACTION_PUSH)
		{
			StopSound(SOUND_PUSH);
		}
		if (lastBlupiAction == ACTION_POP || lastBlupiAction == ACTION_STOPPOP)
		{
			StopSound(SOUND_POP);
		}
	}
	if (!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiJeep &&
		!m_blupiTank &&
		!m_blupiSkate &&
		!m_blupiNage &&
		!m_blupiSurf &&
		(m_blupiPhase > 0 || g_bStepBegin) && // an edge found in this step counts from the next one
		m_blupiFocus)
	{
		if (m_blupiAction == ACTION_RECEDE && m_blupiDir == DIR_LEFT)
		{
			end.x += StepPart(4);
		}
		if (m_blupiAction == ACTION_RECEDE && m_blupiDir == DIR_RIGHT)
		{
			end.x -= StepPart(4);
		}
		if (m_blupiAction == ACTION_ADVANCE && m_blupiDir == DIR_LEFT)
		{
			end.x -= StepPart(4);
		}
		if (m_blupiAction == ACTION_ADVANCE && m_blupiDir == DIR_RIGHT)
		{
			end.x += StepPart(4);
		}
	}

	if (!(m_keyPress & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN | KEY_JUMP)))
	{
		if ((m_blupiJeep || m_blupiTank || m_blupiSkate) && m_blupiFocus && (m_blupiPhase > 0 || g_bStepBegin))
		{
			if (m_blupiAction == ACTION_ADVANCE && m_blupiDir == DIR_LEFT)
			{
				end.x -= StepPart(5);
			}
			if (m_blupiAction == ACTION_ADVANCE && m_blupiDir == DIR_RIGHT)
			{
				end.x += StepPart(5);
			}
		}
		if ((m_blupiNage || m_blupiSurf) &&
			m_blupiFocus &&
			m_blupiAction == ACTION_MARCH)
		{
			StopBlupi();
		}
	}
	// The speed changes once per step; but to the sides, a key begins at once when there is no speed.
	BOOL bSpeed = g_bStepBegin || (m_blupiVitesse.x == 0 && m_keyPress & ~m_lastKeyPress & (KEY_LEFT | KEY_RIGHT));
	if ((m_blupiJeep || m_blupiTank || m_blupiSkate || m_blupiEcrase) && m_time & 1 && !bAirStart && IceIsUnder(end)) bSpeed = FALSE; // the wheels slip
	// What flies sees at the beginning of a step if it is on the ground, but goes away from an edge until the end.
	BOOL bGround = m_blupiAction == ACTION_RECEDE || m_blupiAction == ACTION_ADVANCE ?
		g_bStepEnd && (g_bStepBegin || m_blupiPhase > 0) :
		g_bStepBegin || m_blupiAction != lastBlupiAction;
	if (m_blupiHelico == VEHICLE_SUB) // not in the original
	{
		SubLeave();
		if (m_blupiHelico)
		{
			SubMove(&end, bSpeed);
			SubShoot();
		}
	}
	else if (m_blupiHelico && (m_blupiFocus || m_blupiAction == ACTION_HELICOGLU))
	{
		if (m_keyPress & KEY_FIRE &&
			m_blupiTimeFire == 0 &&
			m_blupiAction != ACTION_TURN &&
			m_blupiAction != ACTION_HELICOGLU &&
			bAirStart)
		{
			if (m_blupiBullet == 0)
			{
				if (g_bStepBegin || !(m_lastKeyPress & KEY_FIRE) || lastBlupiAction == ACTION_TURN) PlaySound(SOUND_FIREKO, m_blupiPos);
			}
			else
			{
				m_blupiAction = ACTION_HELICOGLU;
				m_blupiPhase = 0;
				m_blupiFocus = FALSE;
			}
		}
		// original: 0x40c8ae
		if (g_bStepBegin)
		{
			if (bAirStart)
			{
				if (m_bHelicoStop)
				{
					StopSound(SOUND_HELICOLOW);
					PlaySound(SOUND_HELICOHIGH, m_blupiPos, TRUE);
				}
			}
			else
			{
				if (m_bHelicoMarch)
				{
					StopSound(SOUND_HELICOHIGH);
					PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
				}
			}
		}
		if (bGround && m_blupiAction != ACTION_TURN && m_blupiAction != ACTION_HELICOGLU)
		{
			if (bAirStart)
			{
				m_blupiAction = ACTION_MARCH;
			}
			else
			{
				StopBlupi();
			}
		}
		if (g_bStepBegin && !bAirStart && m_blupiAction != ACTION_HELICOGLU && (m_blupiAction != ACTION_TURN || m_blupiPhase == 10))
		{
			m_blupiVitesse.y = 0;
		}
		
		if (g_bStepBegin)
		{
			if (m_keyPress & (KEY_UP | KEY_JUMP))
			{
				if (m_blupiVitesse.y > -10) m_blupiVitesse.y -= 1; // original: 0x40c981
			}
			else if (m_keyPress & KEY_DOWN)
			{
				if (m_blupiVitesse.y < 12) m_blupiVitesse.y += 1; // original: 0x40c959
			}
			else
			{
				if (m_blupiVitesse.y > 1) m_blupiVitesse.y -= 1;
				if (m_blupiVitesse.y < 1) m_blupiVitesse.y += 1;
			}
		}

		if (bSpeed)
		{
			if (m_keyPress & KEY_LEFT && !(m_keyPress & KEY_RIGHT)) // original: 0x40c9a0
			{
				if (m_blupiVitesse.x > -16)
				{
					m_blupiVitesse.x -= 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (!HasFirstRules() && BlupiBloque(tinyPoint, -1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else if (m_keyPress & KEY_RIGHT && !(m_keyPress & KEY_LEFT)) // original: 0x40c9d7
			{
				if (m_blupiVitesse.x < 16)
				{
					m_blupiVitesse.x += 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (!HasFirstRules() && BlupiBloque(tinyPoint, 1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0) m_blupiVitesse.x = 0;
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0) m_blupiVitesse.x = 0;
				}
			}
		}
		end.x += StepPart(m_blupiVitesse.x);
		end.y += StepPart(m_blupiVitesse.y);

		MoveObjectPollution();

		if (g_bStepEnd && m_keyPress & KEY_DOWN && !bAirStart && m_blupiTransport == -1)
		{
			
			rect.left = m_blupiPos.x + 20;
			rect.right = m_blupiPos.x + 22;
			rect.top = m_blupiPos.y + 60 - 2;
			rect.bottom = m_blupiPos.y + 60;
			bIsOpen = !DecorDetect(rect);
			rect.left = m_blupiPos.x + 60 - 22;
			rect.right = m_blupiPos.x + 60 - 20;
			rect.top = m_blupiPos.y + 60 - 2;
			rect.bottom = m_blupiPos.y + 60;
			bIsOpen2 = !DecorDetect(rect);
			if (!bIsOpen && !bIsOpen2)
			{
				tinyPoint.x = m_blupiPos.x;
				tinyPoint.y = m_blupiPos.y - BLUPIFLOOR;
				ShareGetOut(tinyPoint, TYPE_HELICO); // original: 0x40cb3b
				m_blupiHelico = FALSE;
				StopBlupi(TRUE);
				m_blupiPosHelico = m_blupiPos;
				StopSound(SOUND_HELICOHIGH);
				StopSound(SOUND_HELICOLOW);
				PlaySound(SOUND_HELICOSTOP, m_blupiPos);
			}
		}
	}
	if (m_blupiOver && (m_blupiFocus || m_blupiAction == ACTION_HELICOGLU))
	{
		// original: 0x40cbbf
		if (m_keyPress & (KEY_JUMP | KEY_UP))
		{
			if (m_bHelicoStop)
			{
				StopSound(SOUND_HELICOLOW);
				PlaySound(SOUND_HELICOHIGH, m_blupiPos, TRUE);
			}
		}
		else
		{
			if (m_bHelicoMarch)
			{
				StopSound(SOUND_HELICOHIGH);
				PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
			}
		}
		if (bGround && m_blupiAction != ACTION_TURN)
		{
			if (bAirStart)
			{
				m_blupiAction = ACTION_MARCH;
			}
			else
			{
				if (m_blupiAction != 1)
				{
					BOOL bSound = g_bStepBegin || lastBlupiAction == ACTION_TURN || lastBlupiAction == m_blupiAction;
					StopBlupi();
					if (bSound) PlaySound(SOUND_OVERSTOP, m_blupiPos); // original: 0x40cc64
				}
			}
		}
		if (g_bStepBegin && !bAirStart && (m_blupiAction != ACTION_TURN || m_blupiPhase == 7))
		{
			m_blupiVitesse.y = 0;
		}
		rect = BlupiRect(end);
		rect.top = end.y + 60 - 2;
		rect.bottom = end.y + 60 + OVERHEIGHT - 1;
		BOOL bOverOpen = !DecorDetect(rect); // original: 0x40ccc3 (own temporary, bIsOpen is not written here)
		num = MoveAscenseurDetect(m_blupiPos, OVERHEIGHT);
		if (num != -1)
		{
			bOverOpen = FALSE;
		}
		if (g_bStepBegin)
		{
			if (m_keyPress & (KEY_JUMP | KEY_UP) && !bOverOpen)
			{
				if (m_blupiVitesse.y == 0 && num != -1)
				{
					m_blupiVitesse.y = -5;
				}
				else if (m_blupiVitesse.y > -5)
				{
					m_blupiVitesse.y -= 1;
				}
			}
			else if (m_keyPress & KEY_DOWN)
			{
				if (m_blupiVitesse.y < 12)
				{
					m_blupiVitesse.y += 5;
				}
			}
			else if (GravityGetPull() == GRAVITY_UP) // not in the original
			{
				if (m_blupiVitesse.y > 0) m_blupiVitesse.y -= 1;
			}
			else if (m_blupiVitesse.y < 12 && GetRuleTime() % 2 == 0)
			{
				m_blupiVitesse.y += 1;
			}
		}
		if (bSpeed)
		{
			if (m_keyPress & KEY_LEFT && !(m_keyPress & KEY_RIGHT) && bAirStart) // original: 0x40cd74
			{
				if (m_blupiVitesse.x > -12)
				{
					m_blupiVitesse.x -= 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, -1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else if (m_keyPress & KEY_RIGHT && !(m_keyPress & KEY_LEFT) && bAirStart)
			{
				if (m_blupiVitesse.x < 12)
				{
					m_blupiVitesse.x += 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, 1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 1;
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 1;
				}
			}
		}
		end.x += StepPart(m_blupiVitesse.x);
		end.y += StepPart(m_blupiVitesse.y);

		MoveObjectPollution();

		if (g_bStepEnd && m_keyPress & KEY_DOWN && !bAirStart && m_blupiTransport == -1) // original: 0x40ce45
		{
			
			rect.left = m_blupiPos.x + 20;
			rect.right = m_blupiPos.x + 22;
			rect.top = m_blupiPos.y + 60 - 2;
			rect.bottom = m_blupiPos.y + 60;
			bIsOpen = !DecorDetect(rect);
			rect.left = m_blupiPos.x + 60 - 22;
			rect.right = m_blupiPos.x + 60 - 20;
			rect.top = m_blupiPos.y + 60 - 2;
			rect.bottom = m_blupiPos.y + 60;
			bIsOpen2 = !DecorDetect(rect);
			if (!bIsOpen && !bIsOpen2)
			{
				tinyPoint.x = m_blupiPos.x;
				tinyPoint.y = m_blupiPos.y - BLUPIFLOOR;
				ShareGetOut(tinyPoint, TYPE_OVER); // original: 0x40cf15
				m_blupiOver = FALSE;
				StopBlupi(TRUE);
				m_blupiPosHelico = m_blupiPos;
				StopSound(SOUND_HELICOHIGH);
				StopSound(SOUND_HELICOLOW);
				PlaySound(SOUND_HELICOSTOP, m_blupiPos);
			}
		}
	}
	if (m_blupiBalloon && m_blupiFocus)
	{
		if (g_bStepBegin)
		{
			if (m_keyPress & (KEY_JUMP | KEY_UP))
			{
				if (m_blupiVitesse.y > -5 && GetRuleTime() % 6 == 0)
				{
					m_blupiVitesse.y -= 1;
				}
			}
			else if (m_keyPress & KEY_DOWN)
			{
				if (m_blupiVitesse.y < 0 && GetRuleTime() % 6 == 0)
				{
					m_blupiVitesse.y += 1;
				}
			}
			else if (m_blupiVitesse.y > -3 && GetRuleTime() % 6 == 0)
			{
				m_blupiVitesse.y -= 1;
			}
		}
		if (bSpeed)
		{
			if (m_keyPress & KEY_LEFT && !(m_keyPress & KEY_RIGHT)) // original: 0x40d00a
			{
				if (m_blupiVitesse.x > -10)
				{
					m_blupiVitesse.x -= 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, -1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else if (m_keyPress & KEY_RIGHT && !(m_keyPress & KEY_LEFT))
			{
				if (m_blupiVitesse.x < 10)
				{
					m_blupiVitesse.x += 1;
				}
				tinyPoint.x = end.x + m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, 1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		end.x += StepPart(m_blupiVitesse.x);
		end.y += StepPart(m_blupiVitesse.y);
	}
	if (m_blupiEcrase && m_blupiFocus)
	{
		// A spring throws him up in this step (see m_blupiAir), but the speed ends with it.
		BOOL bSpring = m_blupiVitesse.y < -2 && (!g_bStepBegin || (!bAirStart && !g_bStepEnd));
		if (bSpring)
		{
			if (g_bStepEnd) m_blupiVitesse.y = 0;
		}
		else if (g_bStepBegin)
		{
			if (bAirStart)
			{
				if (m_blupiVitesse.y < 2)
				{
					m_blupiVitesse.y += 1;
				}
			}
			else
			{
				m_blupiVitesse.y = 0;
			}
		}
		if (bAirStart)
		{
			num3 = 7;
		}
		else
		{
			num3 = 4;
		}
		if (m_keyPress & KEY_LEFT) num3 = -num3;
		if (bSpeed)
		{
			if ((m_keyPress & KEY_LEFT) && !(m_keyPress & KEY_RIGHT)) // original: 0x40d11c (left+right together = no key)
			{
				if (m_blupiVitesse.x > num3)
				{
					m_blupiVitesse.x -= 1;
				}
				tinyPoint.x = end.x + (int)m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, -1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else if ((m_keyPress & KEY_RIGHT) && !(m_keyPress & KEY_LEFT)) // original: 0x40d16e
			{
				if (m_blupiVitesse.x < num3)
				{
					m_blupiVitesse.x += 1;
				}
				tinyPoint.x = end.x + (int)m_blupiVitesse.x;
				tinyPoint.y = end.y + m_blupiVitesse.y;
				if (BlupiBloque(tinyPoint, 1))
				{
					m_blupiVitesse.x = 0;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		if (m_blupiVitesse.x == 0 && !bAirStart && (m_blupiAction != ACTION_TURN || g_bStepEnd))
		{
			StopBlupi();
		}
		end.x += StepPart(m_blupiVitesse.x);
		if (!bSpring) end.y += StepPart(m_blupiVitesse.y);
	}
	if (m_blupiJeep && m_blupiFocus)
	{
		if (m_blupiAction == 2 && (g_bStepBegin ? m_blupiVitesse.x == 0 : lastBlupiAction == ACTION_STOP))
		{
			StopBlupi();
		}
		// original: 0x40d253 (switch between the two engine sounds)
		if (m_blupiAction != ACTION_STOP && m_bJeepStop)
		{
			StopSound(SOUND_JEEPLOW);
			PlaySound(SOUND_JEEPHIGH, m_blupiPos, TRUE);
		}
		if (m_blupiAction == ACTION_STOP && m_bJeepMarch)
		{
			StopSound(SOUND_JEEPHIGH);
			PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
		}
		if (g_bStepBegin)
		{
			if (bAirStart)
			{
				if (m_blupiVitesse.y < 50)
				{
					m_blupiVitesse.y += GravityIsHeavy() ? 9 : 5; // original: always 5
				}
			}
			else
			{
				if (m_blupiVitesse.y != 0)
				{
					PlaySound(SOUND_JUMPEND, m_blupiPos);
				}
				m_blupiVitesse.y = 0;
			}
		}
		if (m_blupiTransport == -1)
		{
			end.y += StepPart(m_blupiVitesse.y);
			rect.left = end.x + 20;
			rect.right = end.x + 60 - 20;
			rect.top = end.y + 60 - 35;
			rect.bottom = end.y + 60 - 1;
			num = AscenseurDetect(rect, m_blupiPos, end);
			if (m_blupiVitesse.y >= 0 && num != -1)
			{
				m_blupiTransport = num;
				bAirStart = FALSE;
				PlaySound(SOUND_JUMPEND, end);
				end.y = m_moveObject[num].posCurrent.y - 64 + BLUPIOFFY;
			}
		}
		// original: 0x40d3a5 (no edge detection for the jeep; left+right together = no key)
		if (bSpeed)
		{
			if ((m_keyPress & KEY_LEFT) && !(m_keyPress & KEY_RIGHT))
			{
				if (m_blupiVitesse.x > -20)
				{
					m_blupiVitesse.x -= 1;
				}
			}
			else if ((m_keyPress & KEY_RIGHT) && !(m_keyPress & KEY_LEFT))
			{
				if (m_blupiVitesse.x < 20)
				{
					m_blupiVitesse.x += 1;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		if (m_blupiAction == 3 && m_blupiPhase != 7)
		{
			m_blupiVitesse.x = 0;
		}
		end.x += StepPart(m_blupiVitesse.x);
		MoveObjectPollution();
		if (g_bStepEnd && m_keyPress & (KEY_UP | KEY_DOWN) && !bAirStart && m_blupiTransport == -1) // original: 0x40d446
		{
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y - BLUPIFLOOR;
			ShareGetOut(tinyPoint, TYPE_JEEP);
			m_blupiJeep = FALSE;
			StopBlupi();
			m_blupiPosHelico = m_blupiPos;
			StopSound(SOUND_JEEPHIGH);
			StopSound(SOUND_JEEPLOW);
			PlaySound(SOUND_JEEPSTOP, m_blupiPos);
		}
	}
	if (m_blupiTank && m_blupiFocus)
	{
		if (m_blupiAction == ACTION_MARCH && lastBlupiAction == 53 && !g_bStepBegin) // the shot is seen until the end of the step
		{
			m_blupiAction = 53;
			m_blupiPhase = 0;
		}
		if (m_blupiAction == 53 && m_blupiPhase == 6)
		{
			StopBlupi();
		}
		if (m_keyPress & KEY_FIRE && m_blupiTimeFire == 0 && m_blupiAction != ACTION_TURN)
		{
			if (m_blupiBullet == 0)
			{
				if (g_bStepBegin || !(m_lastKeyPress & KEY_FIRE)) PlaySound(SOUND_FIREKO, m_blupiPos);
			}
			else
			{
				if (m_blupiDir == DIR_LEFT)
				{
					tinyPoint.x = m_blupiPos.x - 35;
					tinyPoint.y = m_blupiPos.y;
					num4 = -5;
					m_blupiVitesse.x += 12;
				}
				else
				{
					tinyPoint.x = m_blupiPos.x + 35;
					tinyPoint.y = m_blupiPos.y;
					num4 = 5;
					m_blupiVitesse.x -= 12;
				}
				SlimeUse slime(SlimeGetShot()); // not in the original
				if (ObjectStart(GravityThing(tinyPoint, 32, 19), TYPE_BALLE, GravityGetShot(num4), TRUE)) // original: 0x40d5d7
				{
					m_blupiAction = 53;
					m_blupiPhase = 0;
					PlaySound(SOUND_FIREOK, m_blupiPos);
					m_blupiTimeFire = 10;
					m_blupiBullet--;
					RecordCount(STAT_SHOTS);
				}
				else if (!g_bStepBegin) // no bullet, but only one push per step
				{
					m_blupiVitesse.x += num4 < 0 ? -12 : 12;
				}
			}
		}
		if (m_blupiAction == 2 && (g_bStepBegin ? m_blupiVitesse.x == 0 : lastBlupiAction == ACTION_STOP))
		{
			StopBlupi();
		}
		// original: 0x40d63c (switch between the two engine sounds)
		if (m_blupiAction != ACTION_STOP && m_bJeepStop)
		{
			StopSound(SOUND_JEEPLOW);
			PlaySound(SOUND_JEEPHIGH, m_blupiPos, TRUE);
		}
		if (m_blupiAction == ACTION_STOP && m_bJeepMarch)
		{
			StopSound(SOUND_JEEPHIGH);
			PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
		}
		if (g_bStepBegin)
		{
			if (bAirStart)
			{
				if (m_blupiVitesse.y < 50)
				{
					m_blupiVitesse.y += GravityIsHeavy() ? 9 : 5; // original: always 5
				}
			}
			else
			{
				if (m_blupiVitesse.y != 0)
				{
					PlaySound(SOUND_JUMPEND, m_blupiPos);
				}
				m_blupiVitesse.y = 0;
			}
		}
		if (m_blupiTransport == -1)
		{
			end.y += StepPart(m_blupiVitesse.y);
			rect.left = end.x + 20;
			rect.right = end.x + 60 - 20;
			rect.top = end.y + 60 - 35;
			rect.bottom = end.y + 60 - 1;
			num = AscenseurDetect(rect, m_blupiPos, end);
			if (m_blupiVitesse.y >= 0 && num != -1)
			{
				m_blupiTransport = num;
				bAirStart = FALSE;
				PlaySound(SOUND_JUMPEND, end);
				end.y = m_moveObject[num].posCurrent.y - 64 + BLUPIOFFY;
			}
		}
		// original: 0x40d792 (left+right together = no key)
		if (bSpeed)
		{
			if ((m_keyPress & KEY_LEFT) && !(m_keyPress & KEY_RIGHT))
			{
				if (m_blupiVitesse.x > -12)
				{
					m_blupiVitesse.x -= 1;
				}
			}
			else if ((m_keyPress & KEY_RIGHT) && !(m_keyPress & KEY_LEFT))
			{
				if (m_blupiVitesse.x < 12)
				{
					m_blupiVitesse.x += 1;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 3;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 3;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		if (m_blupiAction == 3 && m_blupiPhase != 12)
		{
			m_blupiVitesse.x = 0;
		}
		end.x += StepPart(m_blupiVitesse.x);
		MoveObjectPollution();
		if (g_bStepEnd && m_keyPress & (KEY_UP | KEY_DOWN) && !bAirStart && m_blupiTransport == -1) // original: 0x40d833
		{
			
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y;
			ShareGetOut(tinyPoint, TYPE_TANK); // original: 0x40d86e
			m_blupiTank = FALSE;
			StopBlupi();
			m_blupiPosHelico = m_blupiPos;
			StopSound(SOUND_JEEPHIGH);
			StopSound(SOUND_JEEPLOW);
			PlaySound(SOUND_JEEPSTOP, m_blupiPos);
		}
	}
	if (m_blupiSkate && m_blupiFocus)
	{
		if ((m_keyPress & ~KEY_FIRE) == 0 && m_blupiAction == ACTION_MARCH) // original: 0x40d8ea
		{
			m_blupiAction = ACTION_STOP;
			m_blupiPhase = 130;
		}
		// original: 0x40d913 (left+right together = no key)
		if (bSpeed)
		{
			if ((m_keyPress & KEY_LEFT) && !(m_keyPress & KEY_RIGHT))
			{
				if (m_blupiVitesse.x > -15)
				{
					m_blupiVitesse.x -= 1;
				}
			}
			else if ((m_keyPress & KEY_RIGHT) && !(m_keyPress & KEY_LEFT))
			{
				if (m_blupiVitesse.x < 15)
				{
					m_blupiVitesse.x += 1;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 1;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 1;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		if (m_blupiAction == 3 && m_blupiPhase != 7)
		{
			m_blupiVitesse.x = 0;
		}
		end.x += StepPart(m_blupiVitesse.x);
		if (m_keyPress & (KEY_UP | KEY_DOWN) && !bAirStart && (!m_blupiAir || HasFirstRules()) && m_blupiTransport == -1 && m_blupiVitesse.x < 8) // original: 0x40d9a9
		{
			
			m_blupiSkate = FALSE;
			m_blupiAction = 43;
			m_blupiPhase = 0;
			m_blupiFocus = FALSE;
			m_blupiPosHelico = m_blupiPos;
		}
	}
	else if (m_blupiAction == 43 && m_blupiPhase == 0) // just got off: slides until the end of the step
	{
		end.x += StepPart(m_blupiVitesse.x);
	}
	if (m_blupiAction == 42)
	{
		if (g_bStepEnd && m_blupiPhase == 8)
		{
			num = MoveObjectDetect(m_blupiPos, &bNear);
			if (num != -1 && (!ShareIsOn() || m_moveObject[num].type == TYPE_SKATE)) // an endless one is not found any more
			{
				ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			}
		}
		if (g_bStepEnd && m_blupiPhase == 20)
		{
			StopBlupi(TRUE);
		}
	}
	if (m_blupiAction == 43)
	{
		if (g_bStepEnd && m_blupiPhase == 12)
		{
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y - BLUPIFLOOR + 1;
			ShareGetOut(tinyPoint, TYPE_SKATE); // original: 0x40daac
		}
		if (g_bStepEnd && m_blupiPhase == 20)
		{
			StopBlupi(TRUE);
		}
	}
	if (FlyIsOn() && m_blupiFocus)
	{
		FlyMove(&end);
	}
	else if (m_blupiNage && m_blupiFocus)
	{
		if (m_blupiTransport == -1)
		{
			if (g_bStepBegin)
			{
				if (m_keyPress & (KEY_JUMP | KEY_UP))
				{
					if (m_blupiVitesse.y > -5)
					{
						m_blupiVitesse.y -= 1;
					}
				}
				else if (m_keyPress & KEY_DOWN)
				{
					if (m_blupiVitesse.y < 5)
					{
						m_blupiVitesse.y += 1;
					}
				}
				else
				{
					if (m_blupiAction == 1)
					{
						num3 = -1;
					}
					else
					{
						num3 = 0;
					}
					if (m_blupiVitesse.y > num3)
					{
						m_blupiVitesse.y -= 1;
					}
					if (m_blupiVitesse.y < num3)
					{
						m_blupiVitesse.y += 1;
					}
				}
			}
			end.y += StepPart((int)m_blupiVitesse.y);
		}
		if (g_bStepBegin)
		{
			if (m_keyPress & KEY_LEFT)
			{
				if (m_blupiVitesse.x > -8)
				{
					m_blupiVitesse.x -= 1;
				}
			}
			else if (m_keyPress & KEY_RIGHT)
			{
				if (m_blupiVitesse.x < 8)
				{
					m_blupiVitesse.x += 1;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		num = table_vitesse_nage[m_blupiPhase % 14 / 2];
		end.x += StepPart((int)(m_blupiVitesse.x * num / 7));
		if (g_bStepEnd && (GetRuleTime() % 70 == 0 || GetRuleTime() % 70 == 28))
		{
			MoveObjectBlup(end);
		}
		if (GetRuleTime() % 5 == 0)
		{
			if (CheatIsOn(CHEAT_LUNGS))
			{
				m_blupiLevel = 100;
				m_jauges[JAUGE_AIR].SetType(2);
			}
			else if (g_bStepBegin && !m_blupiShield && !m_bSuperBlupi && !GoalIsAir()) // original: 0x40dc50 (without GoalIsAir)
			{
				AirUse(); // original: m_blupiLevel--
			}
			if (m_blupiLevel == 25)
			{
				m_jauges[JAUGE_AIR].SetType(1);
			}
			m_jauges[JAUGE_AIR].SetLevel(m_blupiLevel);
			if (g_bStepEnd && m_blupiLevel == 0)
			{
				m_blupiAction = ACTION_DROWN;
				RecordDied(STAT_DIEDWATER);
				m_blupiPhase = 0;
				m_blupiFocus = FALSE;
				m_blupiHelico = FALSE;
				m_blupiOver = FALSE;
				m_blupiJeep = FALSE;
				m_blupiTank = FALSE;
				m_blupiSkate = FALSE;
				m_blupiNage = FALSE;
				m_blupiSurf = FALSE;
				m_blupiSuspend = FALSE;
				m_blupiJumpAie = FALSE;
				m_blupiShield = FALSE;
				m_blupiPower = FALSE;
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_blupiInvert = FALSE;
				m_blupiBalloon = FALSE;
				m_blupiEcrase = FALSE;
				m_blupiAir = FALSE;
				m_blupiRestart = TRUE;
				m_blupiActionOuf = 0;
				m_jauges[JAUGE_AIR].SetHide(TRUE);
				m_jauges[JAUGE_POWER].SetHide(TRUE);
				PlaySound(SOUND_DROWN, end);
			}
		}
	}
	if (m_blupiSurf && m_blupiFocus)
	{
		if (m_blupiTransport == -1)
		{
			if (g_bStepBegin)
			{
				if (m_keyPress & (KEY_JUMP | KEY_UP))
				{
					if (m_blupiVitesse.y > -5)
					{
						m_blupiVitesse.y -= 1;
					}
				}
				else if (m_keyPress & KEY_DOWN)
				{
					if (m_blupiVitesse.y < 5)
					{
						m_blupiVitesse.y += 1;
					}
				}
				else
				{
					if (m_blupiVitesse.y > -2)
					{
						m_blupiVitesse.y -= 1;
					}
					if (m_blupiVitesse.y < -2)
					{
						m_blupiVitesse.y += 1;
					}
				}
			}
			end.y += StepPart((int)m_blupiVitesse.y);
			end.y += BLUPISURF;
			if (end.y % 64 > 30)
			{
				end.y += 64 - end.y % 64;
			}
			end.y -= BLUPISURF;
		}
		if (g_bStepBegin)
		{
			if (m_keyPress & KEY_LEFT)
			{
				if (m_blupiVitesse.x > -8)
				{
					m_blupiVitesse.x -= 1;
				}
			}
			else if (m_keyPress & KEY_RIGHT)
			{
				if (m_blupiVitesse.x < 8)
				{
					m_blupiVitesse.x += 1;
				}
			}
			else
			{
				if (m_blupiVitesse.x > 0)
				{
					m_blupiVitesse.x -= 2;
					if (m_blupiVitesse.x < 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
				if (m_blupiVitesse.x < 0)
				{
					m_blupiVitesse.x += 2;
					if (m_blupiVitesse.x > 0)
					{
						m_blupiVitesse.x = 0;
					}
				}
			}
		}
		num = table_vitesse_surf[m_blupiPhase % 12 / 2];
		end.x += StepPart((int)(m_blupiVitesse.x * num / 10));
	}
	POINT tinyPoint4;
	if (m_blupiSuspend && m_blupiFocus)
	{
		BOOL bMarch = m_blupiAction == 2 || (m_blupiAction == 4 && m_blupiPhase == 0); // also if he has just begun to jump
		if (m_keyPress & KEY_LEFT && bMarch)
		{
			end.x -= StepPart(5);
		}
		if (m_keyPress & KEY_RIGHT && bMarch)
		{
			end.x += StepPart(5);
		}
		num = GetTypeBarre(end);
		if (g_bStepEnd && num == 2)
		{
			tinyPoint4.x = end.x;
			tinyPoint4.y = end.y / 64 * 64 + BLUPIOFFY;
			rect = BlupiRect(tinyPoint4);
			if (!DecorDetect(rect, TRUE))
			{
				m_blupiSuspend = FALSE;
				StopBlupi();
				end = tinyPoint4;
				m_blupiPos = end;
			}
		}
		if ((m_keyPress & KEY_DOWN && m_blupiPhase > 5) || (g_bStepEnd && num == 0))
		{
			m_blupiSuspend = FALSE;
			m_blupiAir = TRUE;
			m_blupiAction = 5;
			end.y = end.y;
			m_blupiVitesse.y = 0;
			m_blupiNoBarre = 5;
			m_blupiActionOuf = 65;
			m_blupiTimeOuf = 0;
		}
		if ((m_keyPress & KEY_JUMP || m_keyPress & KEY_UP) && m_blupiAction != ACTION_JUMP && m_blupiAction != ACTION_TURN)
		{
			m_blupiAction = 4;
			m_blupiPhase = 0;
		}
		if (g_bStepEnd && !(m_keyPress & (KEY_JUMP | KEY_UP)) && m_blupiAction == 4) // original: 0x40e01f
		{
			StopBlupi();
		}
		if (g_bStepEnd && m_blupiAction == 4 && m_blupiPhase == 10)
		{
			m_blupiSuspend = FALSE;
			m_blupiAir = TRUE;
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
			end.y -= 2;
			m_blupiVitesse.y = -11;
			m_blupiNoBarre = 5;
			PlaySound(SOUND_SUSPENDJUMP, end);
		}
	}
	else if (g_bStepEnd && m_blupiAir && m_blupiNoBarre == 5)
	{
		m_blupiVitesse.y = 0; // the bar was left in this step, the fall begins with the next one
	}
	BOOL bFireSound = g_bStepBegin || lastBlupiAction != ACTION_OUF3; // once per step
	if (m_keyPress & KEY_FIRE &&
		!m_blupiHelico &&
		!m_blupiOver &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiTank &&
		!m_blupiJeep &&
		!m_blupiSkate &&
		!bAirStart &&
		m_blupiTransport == -1 &&
		m_blupiFocus)
	{
		if (m_blupiDynamite > 0)
		{
			
			rect.left = end.x + 18;
			rect.right = end.x + 20;
			rect.top = end.y + 60 - 2;
			rect.bottom = end.y + 60;
			bIsOpen = GravityIsHigh() || !DecorDetect(rect); // not in the original: nothing stays below a ceiling
			rect.left = end.x + 60 - 20;
			rect.right = end.x + 60 - 18;
			rect.top = end.y + 60 - 2;
			rect.bottom = end.y + 60;
			bIsOpen2 = !DecorDetect(rect);
			if (!bIsOpen && !bIsOpen2 && ObjectStart(end, TYPE_DYNAMITEf, 0, TRUE)) // original: 0x40e1b7
			{
				m_blupiAction = ACTION_OUF2;
				m_blupiPhase = 0;
				m_blupiFocus = FALSE;
				PlaySound(SOUND_PERSOPOSE, end);
				m_blupiDynamite--;
				RecordCount(STAT_BOMBS);
			}
			if (m_blupiFocus) // original: 0x40e32f
			{
				m_blupiAction = ACTION_OUF3;
				m_blupiPhase = 0;
				if (bFireSound) PlaySound(SOUND_ERROR, end);
			}
		}
		else if (m_blupiPerso > 0)
		{
			num = MoveObjectDetect(end, &bNear);
			if (num == -1 || !IsBombePersoOf(m_moveObject[num].type, m_team)) // original: 0x40e224
			{
				rect.left = end.x + 18;
				rect.right = end.x + 20;
				rect.top = end.y + DIMBLUPIY - 2;
				rect.bottom = end.y + DIMBLUPIY;
				bIsOpen = GravityIsHigh() || !DecorDetect(rect);
				rect.left = end.x + DIMBLUPIX - 20;
				rect.right = end.x + DIMBLUPIX - 18;
				rect.top = end.y + DIMBLUPIY - 2;
				rect.bottom = end.y + DIMBLUPIY;
				bIsOpen2 = !DecorDetect(rect);
				num = MoveChargeDetect(end);
				if (num == -1 && !bIsOpen && !bIsOpen2 && ObjectStart(end, TYPE_BOMBEPERSO1 + m_team, 0, TRUE)) // original: 0x40e2f6
				{
					m_blupiAction = ACTION_OUF2;
					m_blupiPhase = 0;
					m_blupiFocus = FALSE;
					PlaySound(SOUND_PERSOPOSE, end);
					m_blupiPerso--;
					RecordCount(STAT_BOMBS);
				}
			}
			if (m_blupiFocus)
			{
				m_blupiAction = ACTION_OUF3;
				m_blupiPhase = 0;
				if (bFireSound) PlaySound(SOUND_ERROR, end);
			}
		}
		else // original: 0x40e356
		{
			m_blupiAction = ACTION_OUF3;
			m_blupiPhase = 0;
			if (bFireSound) PlaySound(SOUND_FIREKO, m_blupiPos);
		}
	}
	rect = BlupiRect(m_blupiPos);
	if (HasFirstRules() && (m_blupiNage || m_blupiSurf) && !FlyIsOn())
	{
		rect.top = m_blupiPos.y + 15;
		rect.bottom = m_blupiPos.y + DIMBLUPIY - 10;
	}
	POINT pull; // not in the original, like the next two
	tinyPoint4 = GravityPull(end, &pull);
	end = end + tinyPoint4;
	if (!(g_bStepBegin && g_bStepEnd) && m_blupiTransport == -1 && !FlyIsOn() && (m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiEcrase || m_blupiJeep || m_blupiTank || m_blupiSkate || m_blupiNage || m_blupiSurf))
	{
		// In a whole step, he only goes along a floor or a ceiling that he is pressed against if his way
		// is longer in x than in y. The ways of a small part don't tell this.
		tinyPoint4 = m_blupiVitesse;
		if (m_blupiNage) tinyPoint4.x = tinyPoint4.x * table_vitesse_nage[m_blupiPhase % 14 / 2] / 7;
		if (m_blupiSkate) tinyPoint4.y = m_blupiAir ? tinyPoint4.y * 2 : 0;
		tinyPoint4 = tinyPoint4 + pull;
		POINT contact = m_blupiPos;
		if (tinyPoint4.y > 0) contact.y++;
		if (tinyPoint4.y < 0 && !m_blupiSurf) contact.y--;
		if (!TestPath(rect, m_blupiPos, &contact))
		{
			end.y = m_blupiPos.y;
			if (m_blupiSurf || (!m_blupiVent && abs(tinyPoint4.x) <= abs(tinyPoint4.y))) end.x = m_blupiPos.x;
		}
	}
	tinyPoint4 = end;
	if (FlyIsOn()) FlyPath(rect, &end);
	else TestPath(rect, m_blupiPos, &end);
	if (bLastBlupiAir && m_blupiPos.x == end.x && m_blupiPos.x != tinyPoint4.x)
	{
		end.y = tinyPoint4.y;
		TestPath(rect, m_blupiPos, &end);
	}
	if (m_blupiVent && m_blupiPos.y == end.y && m_blupiPos.y != tinyPoint4.y)
	{
		end.x = tinyPoint4.x;
		TestPath(rect, m_blupiPos, &end);
	}
	if (m_blupiTransport != -1 && m_blupiPos.x == end.x && m_blupiPos.x != tinyPoint4.x)
	{
		end.y = tinyPoint4.y;
		TestPath(rect, m_blupiPos, &end);
	}
	if (m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiEcrase || m_blupiJeep || m_blupiTank || m_blupiSkate || m_blupiNage)
	{
		if (m_blupiPos.x == end.x && m_blupiPos.x != tinyPoint4.x)
		{
			end.y = tinyPoint4.y;
			TestPath(rect, m_blupiPos, &end);
		}
		else if (m_blupiPos.y == end.y && m_blupiPos.y != tinyPoint4.y)
		{
			end.x = tinyPoint4.x;
			TestPath(rect, m_blupiPos, &end);
		}
	}
	if (m_blupiHelico == VEHICLE_SUB) SubLimit(tinyPoint4, &end); // not in the original
	if (m_iceAir && m_blupiAir && end.x == m_blupiPos.x && tinyPoint4.x != m_blupiPos.x) // not in the original: if it was the ceiling, he slides on below it
	{
		OffsetRect(&rect, 0, end.y - m_blupiPos.y);
		tinyPoint4.y = end.y;
		POINT side = end;
		end.x = tinyPoint4.x;
		TestPath(rect, side, &end);
	}
	POINT blupiPos = m_blupiPos;
	if (end.x == m_blupiPos.x && tinyPoint4.x != m_blupiPos.x) m_iceSpeed = 0; // not in the original: there is a wall
	m_blupiPos = end;
	FlyEnd();
	if (g_bStepEnd &&
		!IceIsSliding() && // he slides over the edge
		(m_blupiAction == ACTION_STOP ||
		m_blupiAction == ACTION_STOPMARCH ||
		m_blupiAction == ACTION_UP ||
		m_blupiAction == ACTION_DOWN) &&
		!m_blupiAir &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiJeep &&
		!m_blupiTank &&
		!m_blupiSkate &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		if (m_blupiTransport != -1)
		{
			AscenseurVertigo(m_blupiTransport, &bIsOpen, &bIsOpen2);
		}
		else
		{
			GravityBand(&rect, end.y, DIMBLUPIY - 2, DIMBLUPIY);
			rect.left = end.x + 24;
			rect.right = end.x + 26;
			bIsOpen = !DecorDetect(rect);
			rect.left = end.x + DIMBLUPIX - 26;
			rect.right = end.x + DIMBLUPIX - 24;
			bIsOpen2 = !DecorDetect(rect);
		}
		if (m_blupiDir == DIR_LEFT && bIsOpen && !bIsOpen2)
		{
			if (m_blupiHelico || m_blupiOver || AscenseurShift(m_blupiTransport))
			{
				m_blupiAction = ACTION_RECEDE;
				m_blupiPhase = 0;
			}
			else
			{
				PlaySound(SOUND_VERTIGO, end);
				m_blupiAction = ACTION_VERTIGO;
				m_blupiPhase = 0;
			}
		}
		if (m_blupiDir == DIR_RIGHT && !bIsOpen && bIsOpen2)
		{
			if (m_blupiHelico || m_blupiOver || AscenseurShift(m_blupiTransport))
			{
				m_blupiAction = ACTION_RECEDE;
				m_blupiPhase = 0;
			}
			else
			{
				PlaySound(SOUND_VERTIGO, end);
				m_blupiAction = ACTION_VERTIGO;
				m_blupiPhase = 0;
			}
		}
		if (m_blupiAction != ACTION_VERTIGO &&
			((m_blupiAction != ACTION_ADVANCE && m_blupiAction != ACTION_RECEDE) || HasFirstRules()) &&
			(bIsOpen || bIsOpen2))
		{
			if (!m_blupiHelico && !m_blupiOver)
			{
				PlaySound(SOUND_VERTIGO, end);
			}
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
	}
	if (g_bStepEnd &&
		m_blupiAction == ACTION_STOP &&
		m_blupiJeep &&
		!m_blupiHelico &&
		!m_blupiOver &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		if (m_blupiTransport != -1)
		{
			AscenseurVertigo(m_blupiTransport, &bIsOpen, &bIsOpen2);
		}
		else
		{
			rect.left = end.x + (HasFirstRules() ? 20 : 2);
			rect.right = end.x + (HasFirstRules() ? 22 : 18);
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen = !DecorDetect(rect);
			rect.left = end.x + DIMBLUPIX - (HasFirstRules() ? 22 : 18);
			rect.right = end.x + DIMBLUPIX - (HasFirstRules() ? 20 : 2);
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen2 = !DecorDetect(rect);
		}
		if (bIsOpen && !bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
		if (!bIsOpen && bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
	}
	if (g_bStepEnd &&
		m_blupiAction == ACTION_STOP &&
		m_blupiTank &&
		!m_blupiHelico &&
		!m_blupiOver &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		if (m_blupiTransport != -1)
		{
			AscenseurVertigo(m_blupiTransport, &bIsOpen, &bIsOpen2);
		}
		else
		{
			rect.left = end.x + (HasFirstRules() ? 20 : 2);
			rect.right = end.x + (HasFirstRules() ? 22 : 18);
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen = !DecorDetect(rect);
			rect.left = end.x + DIMBLUPIX - (HasFirstRules() ? 22 : 18);
			rect.right = end.x + DIMBLUPIX - (HasFirstRules() ? 20 : 2);
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen2 = !DecorDetect(rect);
		}
		if (bIsOpen && !bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
		if (!bIsOpen && bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
	}
	if (g_bStepEnd &&
		m_blupiAction == ACTION_STOP &&
		m_blupiSkate &&
		!m_blupiHelico &&
		!m_blupiOver &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiSuspend &&
		m_blupiFocus)
	{
		if (m_blupiTransport != -1)
		{
			AscenseurVertigo(m_blupiTransport, &bIsOpen, &bIsOpen2);
		}
		else
		{
			rect.left = end.x + 12;
			rect.right = end.x + 19;
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen = !DecorDetect(rect);
			rect.left = end.x + DIMBLUPIX - 19;
			rect.right = end.x + DIMBLUPIX - 12;
			rect.top = end.y + DIMBLUPIY - 2;
			rect.bottom = end.y + DIMBLUPIY;
			bIsOpen2 = !DecorDetect(rect);
		}
		if (bIsOpen && !bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
		if (!bIsOpen && bIsOpen2)
		{
			m_blupiAction = ACTION_ADVANCE;
			m_blupiPhase = 0;
		}
	}
	if (g_bStepEnd && m_blupiFocus)
	{
		if (m_blupiAction == ACTION_VERTIGO && m_blupiPhase == 16)
		{
			m_blupiAction = ACTION_RECEDE;
			m_blupiPhase = 0;
		}
		if (m_blupiAction == ACTION_RECEDE && m_blupiPhase == 3)
		{
			StopBlupi();
			m_blupiActionOuf = 0;
		}
		num3 = 5;
		if (m_blupiJeep)
		{
			num3 = 10;
		}
		if (m_blupiTank)
		{
			num3 = 10;
		}
		if (m_blupiSkate)
		{
			num3 = 10;
		}
		if (m_blupiAction == ACTION_ADVANCE && m_blupiPhase == num3)
		{
			StopBlupi();
		}
	}
	if (g_bStepBegin) timeShield = m_blupiTimeShield;
	BOOL bTimeShield = g_bStepEnd && m_blupiTimeShield == timeShield; // not for what has begun during this step
	BlupiSearchIcon();
	GravityLeave(&end, &blupiPos); // not in the original
	if (bTimeShield && m_blupiShield)
	{
		if (m_blupiTimeShield == 10)
		{
			PlaySound(SOUND_STOPSHIELD, m_blupiPos);
		}
		if (m_blupiTimeShield == 0)
		{
			m_blupiShield = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		else if (GetRuleTime() % 5 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiPower)
	{
		if (m_blupiTimeShield == 20)
		{
			PlaySound(SOUND_STOPPOWER, m_blupiPos);
		}
		if (m_blupiTimeShield == 0)
		{
			m_blupiPower = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		else if (GetRuleTime() % 3 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiCloud)
	{
		if (m_blupiTimeShield == 25)
		{
			PlaySound(SOUND_STOPCLOUD, m_blupiPos);
		}
		if (m_blupiTimeShield == 0)
		{
			m_blupiCloud = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		else if (GetRuleTime() % 4 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiHide)
	{
		if (m_blupiTimeShield == 20)
		{
			PlaySound(SOUND_STOPHIDE, m_blupiPos);
		}
		if (m_blupiTimeShield == 0)
		{
			m_blupiHide = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		else if (GetRuleTime() % 4 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiInvert)
	{
		if (m_blupiTimeShield == 0)
		{
			m_blupiInvert = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y + 100;
			ObjectStart(tinyPoint, TYPE_INVERTSTOP, -60);
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y - 100;
			ObjectStart(tinyPoint, TYPE_INVERTSTOP, 60);
			tinyPoint.x = m_blupiPos.x - 100;
			tinyPoint.y = m_blupiPos.y;
			ObjectStart(tinyPoint, TYPE_INVERTSTOP, 10);
			tinyPoint.x = m_blupiPos.x + 100;
			tinyPoint.y = m_blupiPos.y;
			ObjectStart(tinyPoint, TYPE_INVERTSTOP, -10);
			PlaySound(SOUND_INVERTSTOP, end);
		}
		else if (GetRuleTime() % 3 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiBalloon)
	{
		if (m_blupiTimeShield == 0)
		{
			m_blupiBalloon = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO6, 0, TRUE); // original: 0x40efc6
			PlaySound(SOUND_RESSORT, m_blupiPos);
		}
		else if (GetRuleTime() % 2 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (bTimeShield && m_blupiEcrase)
	{
		if (m_blupiTimeShield == 0)
		{
			m_blupiEcrase = FALSE;
			m_blupiAir = TRUE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 10);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -10);
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO5, 0, TRUE); // original: 0x40f0c9
			PlaySound(SOUND_RESSORT, m_blupiPos);
			if (HasFirstRules()) BlupiAdjust();
		}
		else if (GetRuleTime() % 2 == 0)
		{
			m_blupiTimeShield--;
			m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
		}
	}
	if (g_bStepEnd && m_blupiPower && abs(m_blupiPos.x - m_blupiPosMagic.x) + abs(m_blupiPos.y - m_blupiPosMagic.y) >= 40)
	{
		num = MoveObjectFree();
		if (num != -1)
		{
			m_moveObject[num].type = TYPE_MAGICTRACK;
			m_moveObject[num].phase = 0;
			m_moveObject[num].posCurrent = m_blupiPos;
			m_moveObject[num].posStart = m_moveObject[num].posCurrent;
			m_moveObject[num].posEnd = m_moveObject[num].posCurrent;
			m_moveObject[num].step = STEP_STOPSTART;
			m_moveObject[num].time = 0;
			MoveObjectStepIcon(num);
			m_blupiPosMagic = m_blupiPos;
		}
	}
	if (g_bStepEnd && m_blupiShield && abs(m_blupiPos.x - m_blupiPosMagic.x) + abs(m_blupiPos.y - m_blupiPosMagic.y) >= 40)
	{
		num = MoveObjectFree();
		if (num != -1)
		{
			m_moveObject[num].type = (HasFirstRules() || (m_blupiShield & SHIELD_FIRST)) ? TYPE_MAGICTRACK : TYPE_SHIELDTRACK;
			m_moveObject[num].phase = 0;
			m_moveObject[num].posCurrent = m_blupiPos;
			m_moveObject[num].posStart = m_moveObject[num].posCurrent;
			m_moveObject[num].posEnd = m_moveObject[num].posCurrent;
			m_moveObject[num].step = STEP_STOPSTART;
			m_moveObject[num].time = 0;
			MoveObjectStepIcon(num);
			m_blupiPosMagic = m_blupiPos;
		}
	}
	/* // winphone
	if (m_blupiHide && abs(m_blupiPos.x - m_blupiPosMagic.x) + abs(m_blupiPos.y - m_blupiPosMagic.y) >= 10)
	{
		num = MoveObjectFree();
		if (num != -1)
		{
			m_moveObject[num].type = TYPE_HIDETRACK;
			m_moveObject[num].icon = m_blupiIcon;
			m_moveObject[num].channel = CHBLUPI;
			m_moveObject[num].phase = 0;
			m_moveObject[num].posCurrent = m_blupiPos;
			m_moveObject[num].posStart = m_moveObject[num].posCurrent;
			m_moveObject[num].posEnd = m_moveObject[num].posCurrent;
			m_moveObject[num].step = STEP_STOPSTART;
			m_moveObject[num].time = 0;
			MoveObjectStepIcon(num);
			m_blupiPosMagic = m_blupiPos;
		}
	}
	*/
	if (g_bStepEnd && m_blupiTimeNoAsc > 0)
	{
		m_blupiTimeNoAsc--;
	}
	if (m_blupiHelico && m_blupiHelico != VEHICLE_SUB && m_blupiPos.y > 2 && m_blupiFocus && !m_blupiShield && !m_bSuperBlupi) // original: 0x40f387
	{
		rect = BlupiRect(end);
		rect.top = end.y + 4;
		rect.bottom = end.y + 20;
		if (DecorDetect(rect) && CheatIsOn(CHEAT_COPTER)) // not in the original: he only stops there
		{
			m_blupiVitesse.y = max(m_blupiVitesse.y, 0);
		}
		else if (DecorDetect(rect) && !SpringThrow(m_blupiPos, TRUE)) // not in the original: SpringThrow
		{
			StopBlupi();
			m_blupiHelico = FALSE;
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO2, 0, TRUE); // original: 0x40f44a
			m_decorAction = 1;
			m_decorPhase = 0;
			StopVehicleSound();
			PlaySound(SOUND_BOUM, m_blupiPos);
		}
	}
	if (!m_blupiHelico && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !m_blupiJeep && !m_blupiTank && !m_blupiSkate && !FlyIsOn() && m_blupiFocus)
	{
		// From the air, he only comes into the water where a step ends: how deep depends on how fast he falls. And
		// not if he just begins to jump out of it.
		BOOL bWater = !m_blupiAir || (g_bStepEnd && (m_blupiVitesse.y >= 0 || StepPart(m_blupiVitesse.y * 2) != 0));
		if (!m_blupiNage && !m_blupiSurf && bWater && IsSurfWater(m_blupiPos))
		{
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			m_blupiAir = FALSE;
			m_blupiNage = FALSE;
			m_blupiSurf = TRUE;
			StopBlupi();
			m_blupiVitesse.x = 0;
			m_blupiVitesse.y = 0;
			MoveObjectPlouf(m_blupiPos);
			if (m_blupiTransport != -1)
			{
				m_blupiPos.y = m_blupiPos.y - 10;
				m_blupiTransport = -1;
			}
			if (m_blupiCloud)
			{
				m_blupiCloud = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if (!m_blupiNage && (m_blupiSurf || bWater) && !IsSurfWater(m_blupiPos) && IsDeepWater(m_blupiPos))
		{
			if (!m_blupiSurf)
			{
				StopBlupi();
				m_blupiVitesse.x = 0;
				m_blupiVitesse.y = 0;
				MoveObjectPlouf(m_blupiPos);
			}
			m_blupiAir = FALSE;
			m_blupiSurf = FALSE;
			m_blupiNage = TRUE;
			m_blupiLevel = 100;
			m_jauges[JAUGE_AIR].SetLevel(m_blupiLevel);
			m_jauges[JAUGE_AIR].SetType(2);
			m_jauges[JAUGE_AIR].SetHide(FALSE);
		}
		if (m_blupiNage && IsSurfWater(m_blupiPos))
		{
			m_blupiAir = FALSE;
			m_blupiNage = FALSE;
			m_blupiSurf = TRUE;
			PlaySound(SOUND_SURF, m_blupiPos); // original: 0x40f6a8
			m_jauges[JAUGE_AIR].SetHide(TRUE);
		}
		tinyPoint4.x = m_blupiPos.x;
		tinyPoint4.y = m_blupiPos.y - DIMBLUPIY; // original: 0x40f6d1
		if ((m_blupiSurf || m_blupiNage) && (m_blupiPos.y % DIMOBJY == DIMOBJY - BLUPISURF || m_blupiPos.y % DIMOBJY == DIMOBJY / 2) && IsOutWater(tinyPoint4) && (m_keyPress & KEY_JUMP || GravityLifts()) && g_bStepEnd) // not in the original: GravityLifts
		{
			m_blupiPos.y += BlupiOutWater(0); // not in the original
			m_blupiNage = FALSE;
			m_blupiSurf = FALSE;
			m_blupiAir = TRUE;
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
			m_blupiVitesse.x = 0;
			if (m_blupiPower)
			{
				m_blupiVitesse.y = -16;
			}
			else
			{
				m_blupiVitesse.y = -12;
			}
			MoveObjectTiplouf(m_blupiPos);
			PlaySound(SOUND_JUMP0, m_blupiPos);
			m_jauges[JAUGE_AIR].SetHide(TRUE);
		}
		if ((m_blupiSurf || m_blupiNage) && IsOutWater(m_blupiPos))
		{
			// not in the original: how far he goes down or up, see BlupiOutWater
			int down = m_blupiVitesse.y > 0 ? BlupiOutWater(30) : 0;
			int up = BlupiOutWater(-10);

			if (m_blupiVitesse.y < 0)
			{
				if (m_blupiTransport == -1)
				{
					m_blupiPos = blupiPos;
				}
				else
				{
					m_blupiTransport = -1;
					m_blupiNage = FALSE;
					m_blupiSurf = FALSE;
					m_blupiAir = TRUE;
					m_blupiAction = ACTION_AIR;
					m_blupiPhase = 0;
					m_blupiPos.y = m_blupiPos.y + up; // original: always - 10
					m_blupiVitesse.x = 0;
					m_blupiVitesse.y = -10;
					PlaySound(SOUND_JUMP0, m_blupiPos);
					m_jauges[JAUGE_AIR].SetHide(TRUE);
				}
			}
			else if (down > 0) // original: m_blupiVitesse.y > 0. With ground below, he goes out sideways.
			{
				m_blupiNage = FALSE;
				m_blupiSurf = FALSE;
				m_blupiAir = FALSE;
				m_blupiAction = ACTION_AIR;
				m_blupiPhase = 0;
				m_blupiPos.y = m_blupiPos.y + down; // original: always + 30
				m_blupiVitesse.x = 0;
				m_blupiVitesse.y = 0;
				PlaySound(SOUND_JUMP0, m_blupiPos);
				m_jauges[JAUGE_AIR].SetHide(TRUE);
			}
			else
			{
				m_blupiNage = FALSE;
				m_blupiSurf = FALSE;
				m_blupiAir = FALSE;
				StopBlupi();
				m_blupiPos.y = m_blupiPos.y + up; // original: always - 10
				m_blupiVitesse.x = 0;
				m_blupiVitesse.y = 0;
				PlaySound(SOUND_JUMP0, m_blupiPos);
				m_jauges[JAUGE_AIR].SetHide(TRUE);
			}
		}
		if ((m_blupiSurf || m_blupiNage) && m_blupiActionOuf != ACTION_OUF1a)
		{
			m_blupiActionOuf = ACTION_OUF1a;
			m_blupiTimeOuf = 0;
		}
	}
	if ((m_blupiHelico || m_blupiOver || m_blupiJeep || m_blupiTank || m_blupiSkate) && m_blupiFocus &&
		(m_blupiHelico == VEHICLE_SUB ? !SubIsWater(m_blupiPos) : (IsSurfWater(m_blupiPos) || IsDeepWater(m_blupiPos)))) // not in the original: VEHICLE_SUB
	{
		
		StopBlupi();
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		tinyPoint.x = m_blupiPos.x - 34;
		tinyPoint.y = m_blupiPos.y - 34;
		ObjectStart(tinyPoint, TYPE_EXPLO2, 0, TRUE); // original: 0x40f9d5
		m_decorAction = 1;
		m_decorPhase = 0;
		StopVehicleSound();
		PlaySound(SOUND_BOUM, m_blupiPos);
	}
	if (m_blupiFocus && !m_blupiSuspend && !m_blupiHelico && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !m_blupiJeep && !m_blupiTank && !m_blupiSkate && !m_blupiNage && !m_blupiSurf && m_blupiNoBarre == 0 && !GravityIsHigh() && GetTypeBarre(m_blupiPos) == 1)
	{
		tinyPoint4.x = m_blupiPos.x;
		tinyPoint4.y = (m_blupiPos.y + 22) / DIMOBJY * DIMOBJY + BLUPISUSPEND;
		rect = BlupiRect(tinyPoint4);
		if (!DecorDetect(rect, TRUE))
		{
			m_blupiPos = tinyPoint4;
			m_blupiSuspend = TRUE;
			m_blupiAir = FALSE;
			StopBlupi();
			m_blupiActionOuf = 0;
			PlaySound(SOUND_SUSPENDTOC, m_blupiPos);
		}
	}
	if (m_blupiNoBarre > 0 && g_bStepEnd)
	{
		m_blupiNoBarre--;
	}
	if (IsVentillo(m_blupiPos))
	{
		if (m_blupiFocus && !m_blupiShield && !m_bSuperBlupi) // original: 0x40fba2
		{
			BlupiDead(ACTION_CLEAR1, ACTION_CLEAR2);
			RecordDied(STAT_DIEDFAN);
		}
		tinyPoint.x = m_blupiPos.x - 34;
		tinyPoint.y = m_blupiPos.y - 34;
		ObjectStart(tinyPoint, TYPE_EXPLO4, 0, TRUE); // original: 0x40fbe7
		m_decorAction = 2;
		m_decorPhase = 0;
		StopVehicleSound();
		PlaySound(SOUND_BOUM, m_blupiPos);
	}
	if (m_blupiAction != ACTION_BYE && m_blupiFocus) // original: 0x40fc38
	{
		num = ShareGetDoor(IsWorld(m_blupiPos)); // original: IsWorld
		if (num != -1)
		{
			StopVehicleSound();
			PlaySound(SOUND_BYE, m_blupiPos);
			m_blupiAction = ACTION_BYE;
			m_blupiPhase = 0;
			m_blupiFocus = FALSE;
			m_blupiFront = TRUE;
		}
	}
	POINT tinyPoint5;
	if (m_blupiAction != ACTION_CLEAR1 &&
		m_blupiAction != ACTION_CLEAR2 &&
		m_blupiAction != ACTION_CLEAR3 &&
		m_blupiAction != ACTION_CLEAR4 &&
		m_blupiAction != ACTION_CLEAR5 &&
		m_blupiAction != ACTION_CLEAR6 &&
		m_blupiAction != ACTION_CLEAR7 &&
		m_blupiAction != ACTION_CLEAR8)
	{
		if (m_blupiHelico == VEHICLE_SUB) SubTouch(); // not in the original
		if (IsLave(GravityCell(m_blupiPos)) && !m_blupiShield && !m_bSuperBlupi)
		{
			if (HasFirstRules())
			{
				BlupiDead(ACTION_CLEAR1, -1);
				m_blupiAir = FALSE;
			}
			else
			{
				BlupiDead(ACTION_CLEAR3, -1);
			}
			RecordDied(STAT_DIEDLAVA);
			m_blupiRestart = TRUE;
			m_blupiPos.y = m_blupiPos.y / DIMOBJY * DIMOBJY + BLUPIOFFY;
			PlaySound(SOUND_FALL, m_blupiPos);
		}
		if (IsField(GravityCell(m_blupiPos), FALSE) && !m_blupiShield && !m_bSuperBlupi && (m_blupiFocus || m_blupiAction == ACTION_AIR || m_blupiAction == ACTION_JUMPAIE)) ElectricDie(FALSE); // not in the original
		if (IsPiege(m_blupiPos) && !m_blupiOver && !m_blupiJeep && !m_blupiTank && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus)
		{
			BlupiDead(ACTION_GLU, -1);
			RecordDied(STAT_DIEDSLIME);
			m_slimeOn = 0; // not in the original
			m_blupiRestart = TRUE;
			m_blupiAir = TRUE;
			ObjectStart(m_blupiPos, TYPE_TENTACULE, 0, TRUE);
			PlaySound(SOUND_GLU, m_blupiPos);
		}
		if (IsGoutte(GravityCell(m_blupiPos), FALSE) && !m_blupiOver && !m_blupiJeep && !m_blupiTank && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus)
		{
			BlupiDead(ACTION_GLU, -1);
			RecordDied(STAT_DIEDSLIME);
			m_slimeOn = 0; // not in the original
			m_blupiRestart = TRUE;
			m_blupiAir = TRUE;
			PlaySound(SOUND_GLU, m_blupiPos);
		}
		if ((IsScie(GravityCell(m_blupiPos)) || SawIsHere(m_blupiPos)) && !m_blupiOver && !m_blupiJeep && !m_blupiTank && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus)
		{
			BlupiDead(ACTION_CLEAR4, -1);
			RecordDied(STAT_DIEDSAW);
			m_blupiFront = TRUE;
			m_blupiRestart = TRUE;
			m_blupiAir = TRUE;
		}
		// original: 0x40fef4
		// Only where a step ends, like in the original: Blupi can run over a switch or through a teleporter.
		if (g_bStepEnd && IsSwitch(GravityCell(m_blupiPos), &tinyPoint) && m_blupiHelico != VEHICLE_SUB && !m_blupiOver && !m_blupiBalloon && !m_blupiJeep && !m_blupiTank && !m_blupiSkate && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus && m_blupiPosHelico.x == -1)
		{
			
			ActiveSwitch(m_decor[tinyPoint.x][tinyPoint.y].icon == 385, tinyPoint);
			m_blupiAction = ACTION_SWITCH;
			m_blupiPhase = 0;
			m_blupiFocus = FALSE;
			m_blupiVitesse.x = 0;
			m_blupiVitesse.y = 0;
			m_blupiPosHelico = m_blupiPos;
		}
		if ((IsBlitz(GravityCell(m_blupiPos), FALSE) || LightningIsAcross(m_blupiPos, FALSE)) && !m_blupiShield && !m_bSuperBlupi) // original: only the first one
		{
			BlupiDead(ACTION_CLEAR1, -1);
			RecordDied(STAT_DIEDELECTRO);
			m_blupiRestart = TRUE;
			m_blupiAir = TRUE;
			m_blupiPos.y = m_blupiPos.y / DIMOBJY * DIMOBJY + BLUPIOFFY;
			PlaySound(SOUND_FALL, m_blupiPos);
		}
		if (IsEcraseur(GravityCell(m_blupiPos)) && !m_blupiEcrase && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus)
		{
			StopBlupi();
			m_blupiVitesse.x = 0;
			m_blupiVitesse.y = 0;
			m_blupiEcrase = TRUE;
			m_blupiBalloon = FALSE;
			m_blupiAir = FALSE;
			m_blupiHelico = FALSE;
			m_blupiOver = FALSE;
			m_blupiJeep = FALSE;
			m_blupiTank = FALSE;
			m_blupiSkate = FALSE;
			m_blupiNage = FALSE;
			m_blupiSurf = FALSE;
			m_blupiSuspend = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiShield = FALSE;
			m_blupiPower = FALSE;
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = m_blupiPos;
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			if (!m_blupiJeep && !m_blupiTank)
			{
				StopVehicleSound();
			}
			PlaySound(SOUND_ECRASE, m_blupiPos);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 10);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -10);
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO5, 0, TRUE);
			m_decorAction = 2;
			m_decorPhase = 0;
		}
		if (g_bStepEnd && IsTeleporte(m_blupiPos) != -1 && !m_blupiHelico && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !m_blupiJeep && !m_blupiTank && !m_blupiSkate && !m_blupiAir && m_blupiFocus && m_blupiPosHelico.x == -1)
		{
			m_blupiAction = ACTION_TELEPORTE;
			m_blupiPhase = 0;
			m_blupiVitesse.x = 0;
			m_blupiVitesse.y = 0;
			m_blupiFocus = FALSE;
			m_blupiPos.x = m_blupiPos.x / DIMOBJX * DIMOBJX;
			PlaySound(SOUND_TELEPORTE, m_blupiPos);
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = m_blupiPos.y - 5;
			ObjectStart(tinyPoint, TYPE_EXPLO7, 0, TRUE);
		}
		if (IsBridge(m_blupiPos, &tinyPoint2) && m_blupiFocus)
		{
			tinyPoint2.x *= DIMOBJX;
			tinyPoint2.y *= DIMOBJY;
			ObjectStart(tinyPoint2, TYPE_BRIDGE, 0, TRUE);
		}
		int num2 = IsDoor(m_blupiPos, &tinyPoint2);
		if (num2 != -1 && (m_blupiCle & (1 << DoorGetKey(num2))) != 0) // original: num2 - 334, like in the next ones
		{
			num2 = DoorGetKey(num2);
			OpenDoor(tinyPoint2);
			m_blupiCle &= ~(1 << num2);
			tinyPoint = (num2 < NBKEYUSUAL) ? POINT(520, 418) : KeyGetPlace(num2);
			tinyPoint5.x = tinyPoint2.x * 64 - m_posDecor.x;
			tinyPoint5.y = tinyPoint2.y * 64 - m_posDecor.y;
			num2 = KeyGetIcon(num2, &num3) - 1; // original: 214 + (num2 - 334) * 7
			VoyageInit(tinyPoint, tinyPoint5, num2, num3);
		}
	}
	if (!m_blupiHelico && (!m_blupiSuspend || HasFirstRules()) && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !m_blupiSkate && !m_blupiJeep && !m_blupiTank && !m_blupiJeep && m_blupiFocus)
	{
		num = g_bStepEnd ? MockeryDetect(m_blupiPos) : 0;
		if (num != 0)
		{
			m_blupiActionOuf = num;
			m_blupiTimeOuf = 0;
		}
	}
	MoveObjectFollow(m_blupiPos);
	num = MoveObjectDetect(m_blupiPos, &bNear); // original: 0x4104b2
	if (g_bStepEnd && num != -1 && !bNear && m_moveObject[num].type == TYPE_BOMBEDOWN && !m_blupiHelico && !m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !m_blupiJeep && !m_blupiTank && !m_blupiSkate && !m_blupiNage && !m_blupiSurf && !m_blupiSuspend && !m_blupiShield && !m_bSuperBlupi && m_blupiFocus)
	{
		m_blupiActionOuf = 48;
		m_blupiTimeOuf = 0;
	}
	if (num != -1 && bNear)
	{
		if (SubIs(&m_moveObject[num])) SubEnter(num); // not in the original
		else if (m_moveObject[num].type == TYPE_HELICO &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiPosHelico.x == -1)
		{
			m_slimeRide = SlimeGet(&m_moveObject[num]); // not in the original
			if (!ShareIsEndless(num)) ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			m_blupiAir = FALSE;
			m_blupiHelico = TRUE;
			m_blupiVitesse.x = 0;
			PlaySound(SOUND_HELICOSTART, m_blupiPos, FALSE); // original: 0x410663
			PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
			if (m_blupiCloud || m_blupiHide)
			{
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if (m_moveObject[num].type == TYPE_OVER &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiPosHelico.x == -1)
		{
			if (!ShareIsEndless(num)) ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			m_blupiAir = FALSE;
			m_blupiOver = TRUE;
			m_blupiVitesse.x = 0;
			PlaySound(SOUND_HELICOSTART, m_blupiPos, FALSE); // original: 0x4107aa
			PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
			if (m_blupiCloud || m_blupiHide)
			{
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if (m_moveObject[num].type == TYPE_JEEP &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiPosHelico.x == -1)
		{
			if (!ShareIsEndless(num)) ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			StopBlupi();
			m_blupiAir = FALSE;
			m_blupiJeep = TRUE;
			m_blupiVitesse.x = 0;
			PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE); // original: 0x4108ee
			if (m_blupiCloud || m_blupiHide)
			{
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if ( m_moveObject[num].type == TYPE_TANK &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiPosHelico.x == -1)
		{
			
			m_slimeRide = SlimeGet(&m_moveObject[num]); // not in the original
			if (!ShareIsEndless(num)) ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			StopBlupi();
			m_blupiAir = FALSE;
			m_blupiTank = TRUE;
			m_blupiVitesse.x = 0;
			PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE); // original: 0x410a1a
			if (m_blupiCloud || m_blupiHide)
			{
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if (m_moveObject[num].type == TYPE_BULLET && m_blupiFocus && m_blupiBullet < 10)
		{
			m_slimeGun = SlimeGet(&m_moveObject[num]); // not in the original
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			tinyPoint5.x = HasFirstRules() ? 450 : 428;
			tinyPoint5.y = 430;
			VoyageInit(tinyPoint, tinyPoint5, 177, 10);
			m_blupiBullet += 10;
			if (m_blupiBullet > 10)
			{
				m_blupiBullet = 10;
			}
		}
		if ( m_moveObject[num].type == TYPE_SKATE &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiPosHelico.x == -1)
		{
			m_scrollAdd.x = 0;
			m_scrollAdd.y = 0;
			m_blupiAction = ACTION_TAKESKATE;
			m_blupiPhase = 0;
			m_blupiPos.y = m_moveObject[num].posCurrent.y / DIMOBJY * DIMOBJY + BLUPIOFFY;
			m_blupiFocus = FALSE;
			m_blupiAir = FALSE;
			m_blupiSkate = TRUE;
			m_blupiVitesse.x = 0;
			if (m_blupiCloud || m_blupiHide)
			{
				m_blupiCloud = FALSE;
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if ((m_moveObject[num].type == TYPE_BOMBEUP ||
			m_moveObject[num].type == TYPE_BOMBELEFT || // not in the original, like the next one
			m_moveObject[num].type == TYPE_BOMBERIGHT ||
			m_moveObject[num].type == TYPE_BOMBEMOVE ||
			m_moveObject[num].type == TYPE_BOMBEFOLLOW1 ||
			m_moveObject[num].type == TYPE_BOMBEFOLLOW2) &&
			m_blupiBalloon &&
			m_blupiPosHelico.x == -1)
		{
			m_blupiBalloon = FALSE;
			m_blupiAir = TRUE;
			m_blupiTimeShield = 0;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
			m_decorAction = 0;
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO6, 0, TRUE);
			PlaySound(SOUND_RESSORT, m_blupiPos);
			m_blupiPos.y = m_blupiPos.y + 4;
			m_blupiVitesse.y = 0;
			m_blupiPosHelico = m_blupiPos;
			g_bBalloonEnd = TRUE;
		}
		else if (FishBites(&m_moveObject[num])) // not in the original: like a saw, and it stays there
		{
			if (!m_blupiShield &&
				!m_bSuperBlupi &&
				!m_blupiJeep &&
				!m_blupiTank &&
				!m_blupiSkate &&
				(m_blupiFocus || m_blupiAction == ACTION_AIR || m_blupiAction == ACTION_JUMPAIE) &&
				(m_blupiPosHelico.x == -1 || (HasFirstRules() && !g_bBalloonEnd)))
			{
				BlupiDead(ACTION_CLEAR4, -1);
				RecordDied(STAT_DIEDFISH);
				m_blupiFront = TRUE;
				m_blupiRestart = TRUE;
				m_blupiAir = TRUE;
			}
		}
		else if ((m_moveObject[num].type == TYPE_BOMBEDOWN ||
			m_moveObject[num].type == TYPE_BOMBEUP ||
			m_moveObject[num].type == TYPE_BOMBELEFT || // not in the original, like the next one
			m_moveObject[num].type == TYPE_BOMBERIGHT ||
			m_moveObject[num].type == TYPE_BOMBEFOLLOW1 ||
			m_moveObject[num].type == TYPE_BOMBEFOLLOW2 ||
			m_moveObject[num].type == TYPE_BOMBEMOVE ||
			m_moveObject[num].type == TYPE_BULLDOZER ||
			m_moveObject[num].type == TYPE_POISSON ||
			m_moveObject[num].type == TYPE_OISEAU) &&
			!m_blupiShield &&
			!m_bSuperBlupi &&
			(m_blupiPosHelico.x == -1 || (HasFirstRules() && !g_bBalloonEnd)))
		{
			// Not in the original: a slime bomb and an electric bomb don't explode. They have their own sound, which SlimeDie and
			// ElectricDie play. But if he is in a vehicle, the electric one explodes like a usual one.
			int		sound = BombGetSound(BombGetKind(&m_moveObject[num]), m_blupiHelico || m_blupiOver || m_blupiJeep || m_blupiTank || m_blupiSkate);
			BOOL	bHeard = FALSE;

			if (BombGetKind(&m_moveObject[num]) == BOMB_SLIME) // not in the original
			{
				if (m_blupiFocus || m_blupiAction == ACTION_AIR || m_blupiAction == ACTION_JUMPAIE)
				{
					SlimeDie();
					bHeard = TRUE;
				}
			}
			else if (!m_blupiJeep &&
				!m_blupiTank &&
				!m_blupiSkate &&
				(m_blupiFocus || m_blupiAction == ACTION_AIR || m_blupiAction == ACTION_JUMPAIE) &&
				BombGetKind(&m_moveObject[num]) == BOMB_ELECTRIC) // not in the original
			{
				ElectricDie(TRUE);
				bHeard = (sound != SOUND_BOUM);
			}
			else if (!m_blupiJeep &&
				!m_blupiTank &&
				!m_blupiSkate &&
				(m_blupiFocus || m_blupiAction == ACTION_AIR || m_blupiAction == ACTION_JUMPAIE))
			{
				if ((m_blupiHelico && m_blupiHelico != VEHICLE_SUB) || m_blupiOver || m_blupiBalloon || m_blupiEcrase)
				{
					m_blupiAir = TRUE;
				}
				BlupiDead(ACTION_CLEAR1, ACTION_CLEAR2);
				RecordDied((m_moveObject[num].type == TYPE_BULLDOZER) ? STAT_DIEDBULLDOZER : (m_moveObject[num].type == TYPE_POISSON) ? STAT_DIEDFISH :
					(m_moveObject[num].type == TYPE_OISEAU) ? STAT_DIEDBIRD : STAT_DIEDBOMB);
			}
			if (m_moveObject[num].type == TYPE_POISSON || m_moveObject[num].type == TYPE_OISEAU)
			{
				tinyPoint = m_moveObject[num].posCurrent;
				ObjectDelete(tinyPoint, m_moveObject[num].type);
				tinyPoint.x -= 34;
				tinyPoint.y -= 34;
				ObjectStart(tinyPoint, TYPE_EXPLO3, 0, TRUE);
				m_decorAction = 2;
				m_decorPhase = 0;
			}
			else if (sound != SOUND_BOUM) // not in the original: these only disappear
			{
				ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			}
			else
			{
				tinyPoint = m_moveObject[num].posCurrent;
				ObjectDelete(tinyPoint, m_moveObject[num].type);
				tinyPoint.x -= 34;
				tinyPoint.y -= 34;
				ObjectStart(tinyPoint, TYPE_EXPLO1, 0, TRUE);
				m_decorAction = 1;
				m_decorPhase = 0;
			}
			if (!m_blupiJeep && !m_blupiTank)
			{
				StopVehicleSound();
			}
			if (!bHeard) PlaySound(sound, m_moveObject[num].posCurrent); // original: always SOUND_BOUM
		}
		if (m_moveObject[num].type == TYPE_GUEPE && m_blupiHelico == VEHICLE_SUB && m_blupiFocus && !m_blupiShield && !m_bSuperBlupi) SubDie(STAT_DIEDBIRD); // not in the original
		if (m_moveObject[num].type == TYPE_GUEPE &&
			m_blupiFocus &&
			!m_blupiBalloon &&
			!m_blupiShield &&
			!m_bSuperBlupi)
		{
			StopBlupi();
			m_blupiVitesse.x = 0;
			m_blupiVitesse.y = 0;
			m_blupiBalloon = TRUE;
			m_blupiEcrase = FALSE;
			m_blupiAir = FALSE;
			m_blupiHelico = FALSE;
			m_blupiOver = FALSE;
			m_blupiJeep = FALSE;
			m_blupiTank = FALSE;
			m_blupiSkate = FALSE;
			m_blupiNage = FALSE;
			m_blupiSurf = FALSE;
			m_blupiSuspend = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiShield = FALSE;
			m_blupiPower = FALSE;
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = m_blupiPos;
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			if (!m_blupiJeep && !m_blupiTank)
			{
				StopVehicleSound();
			}
			PlaySound(SOUND_JUMPAIE, m_moveObject[num].posCurrent);
			tinyPoint.x = m_blupiPos.x - 34;
			tinyPoint.y = m_blupiPos.y - 34;
			ObjectStart(tinyPoint, TYPE_EXPLO5, 0, TRUE);
			m_decorAction = 5;
			m_decorPhase = 0;
		}
		if (m_moveObject[num].type == TYPE_CREATURE &&
			m_moveObject[num].step != STEP_ADVANCE &&
			m_moveObject[num].step != STEP_RECEDE &&
			m_blupiFocus &&
			!m_blupiBalloon &&
			!m_blupiShield &&
			!m_bSuperBlupi)
		{
			
			tinyPoint.x = m_blupiPos.x;
			tinyPoint.y = (m_blupiPos.y + DIMOBJY - 10) / DIMOBJY * DIMOBJY + 4;
			m_slimeOn = SlimeGetCreature(&m_moveObject[num]); // not in the original, like the next one
			SlimeUse slime(m_slimeOn);
			ObjectStart(tinyPoint, TYPE_TENTACULE, 0, TRUE);
			m_blupiAction = ACTION_GLU;
			RecordDied((m_moveObject[num].type == TYPE_CREATURE) ? STAT_DIEDCREATURE : STAT_DIEDSHOT);
			m_blupiPhase = 0;
			m_blupiSuspend = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiFocus = FALSE;
			m_blupiRestart = TRUE;
			if (bAirStart)
			{
				m_blupiAir = TRUE;
			}
			if (IsBlupiVehicle() ||
				m_blupiBalloon ||
				m_blupiEcrase)
			{
				m_blupiHelico = FALSE;
				m_blupiOver = FALSE;
				m_blupiBalloon = FALSE;
				m_blupiEcrase = FALSE;
				m_blupiJeep = FALSE;
				m_blupiTank = FALSE;
				m_blupiSkate = FALSE;
				tinyPoint = m_moveObject[num].posCurrent;
				tinyPoint.x -= 34;
				tinyPoint.y -= 34;
				ObjectStart(tinyPoint, TYPE_EXPLO3, 0, TRUE);
				StopVehicleSound();
				PlaySound(SOUND_BOUM, m_moveObject[num].posCurrent);
				m_decorAction = 1;
				m_decorPhase = 0;
			}
			else
			{
				PlaySound(SOUND_GLU, m_moveObject[num].posCurrent);
			}
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		if (m_moveObject[num].type == TYPE_BALLE &&
			!m_blupiShield &&
			!m_bSuperBlupi &&
			!ShareIsWaiting() && // not in the original
			m_blupiAction != ACTION_WIN &&
			m_blupiAction != ACTION_BYE &&
			!IsDeadAction(m_blupiAction) &&
			m_blupiAction != ACTION_GLU &&
			m_blupiAction != ACTION_ELECTRO &&
			m_blupiAction != ACTION_HIDE)
		{
			
			tinyPoint = m_moveObject[num].posCurrent;
			m_slimeOn = SlimeGet(&m_moveObject[num]); // not in the original, like the next ones
			SlimeUse slime(m_slimeOn);
			ShareHit(num); // the shot of another player in a battle
			ObjectDelete(tinyPoint, m_moveObject[num].type);
			m_blupiAction = ACTION_GLU;
			RecordDied((m_moveObject[num].type == TYPE_CREATURE) ? STAT_DIEDCREATURE : STAT_DIEDSHOT);
			m_blupiPhase = 0;
			m_blupiSuspend = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiFocus = FALSE;
			m_blupiRestart = TRUE;
			if (bAirStart)
			{
				m_blupiAir = TRUE;
			}
			BOOL bVehicle = IsBlupiVehicle();
			if (m_blupiHelico == VEHICLE_SUB) SubExplode(); // not in the original
			if (bVehicle ||
				m_blupiBalloon ||
				m_blupiEcrase)
			{
				m_blupiHelico = FALSE;
				m_blupiOver = FALSE;
				m_blupiBalloon = FALSE;
				m_blupiEcrase = FALSE;
				m_blupiJeep = FALSE;
				m_blupiTank = FALSE;
				m_blupiSkate = FALSE;
			}
			if (!HasFirstRules())
			{
				StartSploutchGlu(m_moveObject[num].posCurrent);
			}
			else if (bVehicle)
			{
				tinyPoint = m_moveObject[num].posCurrent;
				tinyPoint.x -= 34;
				tinyPoint.y -= 34;
				ObjectStart(tinyPoint, TYPE_EXPLO3, 0, TRUE);
				StopVehicleSound();
				PlaySound(SOUND_BOUM, m_moveObject[num].posCurrent);
				m_decorAction = 1;
				m_decorPhase = 0;
			}
			else
			{
				PlaySound(SOUND_GLU, m_moveObject[num].posCurrent);
			}
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_jauges[JAUGE_POWER].SetHide(TRUE);
		}
		if (m_moveObject[num].type == TYPE_TRESOR)
		{
			ChestTakeOthers(num); // not in the original
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			POINT end;
			end.x = 572;
			end.y = 436;
			if (m_mission == 10) { // BUG: VoyageInit is skipped in custom levels with id 10. To fix, add `&& !m_bPrivate`
				m_nbTresor++;
				OpenDoorsTresor();
				PlaySound(SOUND_TRESOR, m_moveObject[num].posCurrent, FALSE);
			}
			else {
				VoyageInit(tinyPoint, end, 6, CHELEMENT);
			}
			if (!HasFirstRules())
			{
				ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -60);
				ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 60);
				ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 10);
				ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -10);
			}
		}
		if (m_moveObject[num].type == TYPE_CLE1 &&
			(m_voyageIcon != 215 || m_voyageChannel != CHELEMENT) &&
			!(m_blupiCle & CLE_RED))
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			POINT end2;
			end2.x = 520;
			end2.y = 418;
			VoyageInit(tinyPoint, end2, 215, CHELEMENT);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 10);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -10);
		}
		if (m_moveObject[num].type == TYPE_CLE2 &&
			(m_voyageIcon != 222 || m_voyageChannel != CHELEMENT) &&
			!(m_blupiCle & CLE_GREEN))
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			POINT end3;
			end3.x = 530;
			end3.y = 418;
			VoyageInit(tinyPoint, end3, 222, CHELEMENT);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 10);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -10);
		}
		if (m_moveObject[num].type == TYPE_CLE3 &&
			(m_voyageIcon != 229 || m_voyageChannel != CHELEMENT) &&
			!(m_blupiCle & CLE_BLUE))
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			POINT end4;
			end4.x = 540;
			end4.y = 418;
			VoyageInit(tinyPoint, end4, 229, CHELEMENT);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 60);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, 10);
			ObjectStart(m_moveObject[num].posCurrent, TYPE_TRESORTRACK, -10);
		}
		num3 = KeyGetRank(m_moveObject[num].type); // not in the original: the other keys
		if (num3 >= NBKEYUSUAL && !(m_blupiCle & (1 << num3)))
		{
			int channel;
			num4 = KeyGetIcon(num3, &channel);
			if (m_voyageIcon != num4 || m_voyageChannel != channel)
			{
				tinyPoint = m_moveObject[num].posCurrent;
				ObjectDelete(tinyPoint, m_moveObject[num].type);
				VoyageInit(tinyPoint - m_posDecor, KeyGetPlace(num3), num4, channel);
				ObjectStart(tinyPoint, TYPE_TRESORTRACK, -60);
				ObjectStart(tinyPoint, TYPE_TRESORTRACK, 60);
				ObjectStart(tinyPoint, TYPE_TRESORTRACK, 10);
				ObjectStart(tinyPoint, TYPE_TRESORTRACK, -10);
			}
		}
		if (m_moveObject[num].type == TYPE_EGG && LivesComing() < MAXLIVES && m_blupiFocus) // original: m_nbVies
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			VoyageInit(tinyPoint, VoyageGetPosVie(m_nbVies + 1), 21, CHELEMENT);
			RecordCount(STAT_LIVES);
		}
		if (m_moveObject[num].type == TYPE_SHIELD && !m_blupiShield && !m_blupiPower && m_blupiFocus)
		{
			PlaySound(SOUND_STARTSHIELD, m_moveObject[num].posCurrent);
			m_blupiShield = ShieldIsFirst(&m_moveObject[num]) ? SHIELD_FIRST : TRUE; // original: TRUE, after the next line
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type); // original: 0x411a7d
			m_blupiPower = FALSE;
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = m_blupiPos;
			m_jauges[JAUGE_POWER].SetHide(FALSE);
		}
		if ( m_moveObject[num].type == TYPE_POWER &&
			!m_blupiShield &&
			!m_blupiPower &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			m_blupiFocus)
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_blupiAction = ACTION_SUCETTE;
			m_blupiPhase = 0;
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_blupiFocus = FALSE;
			PlaySound(SOUND_SUCETTE, end);
		}
		if (m_moveObject[num].type == TYPE_INVERT && m_blupiFocus)
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_blupiInvert = TRUE;
			m_blupiTimeShield = 100;
			m_blupiPosMagic = m_blupiPos;
			m_jauges[JAUGE_POWER].SetHide(FALSE);
			PlaySound(SOUND_INVERTSTART, end);
			ObjectStart(m_blupiPos, TYPE_INVERTSPIN, -56); // original: 0x411c2f
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 60);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, 10);
			ObjectStart(m_blupiPos, TYPE_INVERTSTART, -10);
			// original: 0x411c9c
			int keyPressOld = m_keyPress;
			if (keyPressOld & KEY_LEFT)
			{
				m_keyPress = (keyPressOld & ~KEY_LEFT) | KEY_RIGHT;
			}
			if (keyPressOld & KEY_RIGHT)
			{
				m_keyPress = (m_keyPress & ~KEY_RIGHT) | KEY_LEFT;
			}
		}
		if ( m_moveObject[num].type == TYPE_DRINK &&
			!m_blupiShield &&
			!m_blupiPower &&
			!m_blupiCloud &&
			!m_blupiHide &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			m_blupiFocus)
		{
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			m_blupiAction = ACTION_DRINK;
			m_blupiPhase = 0;
			m_blupiShield = FALSE;
			m_blupiPower = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiFocus = FALSE;
			PlaySound(SOUND_DRINK, end);
		}
		if (m_moveObject[num].type == TYPE_CHARGE &&
			!m_blupiShield &&
			!m_blupiPower &&
			!m_blupiCloud &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			m_blupiFocus)
		{
			m_blupiAction = ACTION_CHARGE;
			m_blupiPhase = 0;
			m_blupiShield = FALSE;
			m_blupiPower = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiFocus = FALSE;
			m_blupiCloud = TRUE;
			m_blupiTimeShield = 100;
			PlaySound(SOUND_CHARGE, end);
			if (m_blupiHide)
			{
				m_blupiHide = FALSE;
				m_jauges[JAUGE_POWER].SetHide(TRUE);
			}
		}
		if (IsBombePerso(m_moveObject[num].type) &&
			m_blupiFocus)
		{
			if (IsBombePersoOf(m_moveObject[num].type, m_team)) // original: 0x411eda
			{
				if (m_blupiPerso < 5 && m_blupiAction == ACTION_DOWN)
				{
					
					ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
					tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
					tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
					tinyPoint5.x = HasFirstRules() ? 520 : 465;
					tinyPoint5.y = 438;
					VoyageInit(tinyPoint, tinyPoint5, GetIconPerso(), CHBUTTON);
				}
			}
			else if (!m_blupiShield && !m_bSuperBlupi)
			{
				ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
				BlupiDead(ACTION_CLEAR1, ACTION_CLEAR2);
				RecordDied(STAT_DIEDBOMB);
				tinyPoint = m_moveObject[num].posCurrent;
				tinyPoint.x -= 34;
				tinyPoint.y -= 34;
				ObjectStart(tinyPoint, TYPE_EXPLO3, 0, TRUE);
				PlaySound(SOUND_BOUM, m_moveObject[num].posCurrent);
				m_decorAction = 1;
				m_decorPhase = 0;
			}
		}
		if (m_moveObject[num].type == TYPE_DYNAMITE &&
			m_blupiFocus &&
			m_blupiDynamite == 0 &&
			(m_voyageIcon != 252 || m_voyageChannel != CHELEMENT) &&
			m_blupiAction == ACTION_DOWN) // original: 0x41206d
		{
			
			ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
			tinyPoint.x = m_moveObject[num].posCurrent.x - m_posDecor.x;
			tinyPoint.y = m_moveObject[num].posCurrent.y - m_posDecor.y;
			tinyPoint5.x = 505;
			tinyPoint5.y = 414;
			VoyageInit(tinyPoint, tinyPoint5, 252, CHELEMENT);
		}
		if (m_moveObject[num].type == 12 &&
			!IsBlupiVehicle() &&
			!m_blupiBalloon &&
			!m_blupiEcrase &&
			!m_blupiNage &&
			!m_blupiSurf &&
			!m_blupiSuspend &&
			m_blupiFocus &&
			m_blupiAction == ACTION_MARCH)
		{
			end = m_moveObject[num].posCurrent;
			if (m_blupiDir == DIR_LEFT && m_blupiPos.x > end.x)
			{
				end.x = m_blupiPos.x - 59;
				PlaySound(SOUND_PUSH, end);
				m_blupiActionOuf = ACTION_OUF1b;
				m_blupiTimeOuf = 0;
				m_blupiAction = ACTION_PUSH;
				m_blupiPhase = 0;
			}
			if (m_blupiDir == DIR_RIGHT && m_blupiPos.x < end.x)
			{
				end.x = m_blupiPos.x + 55;
				PlaySound(SOUND_PUSH, end);
				m_blupiActionOuf = ACTION_OUF1b;
				m_blupiTimeOuf = 0;
				m_blupiAction = ACTION_PUSH;
				m_blupiPhase = 0;
			}
			if (!TestPushCaisse(num, end, FALSE))
			{
				m_blupiPos.x = ShareFollow(num, blupiPos.x); // original: blupiPos.x
			}
		}
		if ((m_moveObject[num].type == TYPE_GOAL || m_moveObject[num].type == TYPE_CLE) && m_blupiFocus)
		{
			if (m_goalPhase == 0 && m_nbTresor >= m_totalTresor && ShareIsGoalForAll()) // not in the original
			{
				GoalWait(num);
			}
			else if (m_goalPhase == 0)
			{
				if (m_nbTresor >= m_totalTresor)
				{
					if (m_moveObject[num].type == TYPE_CLE)
					{
						m_bFoundCle = TRUE;
					}
					StopVehicleSound();
					PlaySound(SOUND_ENDOK, m_moveObject[num].posCurrent);
					m_blupiAction = ACTION_WIN;
					m_blupiPhase = 0;
					m_blupiFocus = FALSE;
					m_blupiFront = TRUE;
					m_blupiPos.y = m_moveObject[num].posCurrent.y;
				}
				else
				{
					PlaySound(SOUND_ENDKO, m_moveObject[num].posCurrent);
				}
				m_goalPhase = 50;
			}
			else if (g_bStepEnd)
			{
				m_goalPhase--;
			}
		}
		else if (g_bStepEnd)
		{
			m_goalPhase = 0;
		}
	}
	else if (g_bStepEnd)
	{
		m_goalPhase = 0;
	}
	// original: 0x41239f
	NetPlayerCollide(POINT(m_blupiPos.x, m_blupiPos.y - GravityShift()), &num); // original: m_blupiPos
	if (num != -1 &&
		g_netBlupi[num].sec == SEC_CLOUD &&
		!m_blupiNage &&
		!m_blupiSurf &&
		!m_blupiShield &&
		!m_blupiCloud &&
		!m_blupiHide &&
		!m_bSuperBlupi &&
		m_blupiFocus)
	{
		ShareStopCloud(num); // original: NetStopCloud, which has told it to the wrong ones if a team is not the number of the player
		m_blupiAction = ACTION_ELECTRO;
		RecordDied(STAT_DIEDELECTRO);
		m_blupiPhase = 0;
		m_blupiSuspend = FALSE;
		m_blupiJumpAie = FALSE;
		m_blupiFocus = FALSE;
		m_blupiRestart = FALSE;
		if (bAirStart)
		{
			m_blupiAir = TRUE;
		}
		if (IsBlupiVehicle() ||
			m_blupiBalloon ||
			m_blupiEcrase)
		{
			if (m_blupiHelico)
			{
				tinyPoint.x = m_blupiPos.x;
				tinyPoint.y = m_blupiPos.y - BLUPIFLOOR;
				ObjectStart(tinyPoint, TYPE_HELICO, 0, TRUE);
			}
			if (m_blupiOver)
			{
				tinyPoint.x = m_blupiPos.x;
				tinyPoint.y = m_blupiPos.y - BLUPIFLOOR;
				ObjectStart(tinyPoint, TYPE_OVER, 0, TRUE);
			}
			if (m_blupiTransport == -1)
			{
				if (m_blupiJeep)
				{
					tinyPoint.x = m_blupiPos.x;
					tinyPoint.y = m_blupiPos.y;
					ObjectStart(tinyPoint, TYPE_JEEP, 0, TRUE);
				}
				if (m_blupiTank)
				{
					tinyPoint.x = m_blupiPos.x;
					tinyPoint.y = m_blupiPos.y;
					ObjectStart(tinyPoint, TYPE_TANK, 0, TRUE);
				}
				if (m_blupiSkate)
				{
					tinyPoint.x = m_blupiPos.x;
					tinyPoint.y = m_blupiPos.y - BLUPIFLOOR + 1;
					ObjectStart(tinyPoint, TYPE_SKATE, 0, TRUE);
				}
			}
			m_blupiHelico = FALSE;
			m_blupiOver = FALSE;
			m_blupiBalloon = FALSE;
			m_blupiEcrase = FALSE;
			m_blupiJeep = FALSE;
			m_blupiTank = FALSE;
			m_blupiSkate = FALSE;
			StopVehicleSound();
		}
		PlaySound(SOUND_ELECTRO, m_blupiPos);
	}
	if (m_blupiAction == ACTION_PUSH && m_blupiFocus)
	{
		num = CaisseInFront();
		if (num != -1)
		{
			end = m_moveObject[num].posCurrent;
			if (m_blupiDir == DIR_LEFT)
			{
				end.x = m_blupiPos.x - 59;
			}
			else
			{
				end.x = m_blupiPos.x + 55;
			}
			if (!TestPushCaisse(num, end, FALSE))
			{
				m_blupiPos.x = ShareFollow(num, blupiPos.x); // original: blupiPos.x
			}
		}
		else
		{
			StopBlupi();
		}
	}
	if (m_blupiAction == ACTION_POP && m_blupiFocus)
	{
		num = CaisseInFront();
		if (num != -1)
		{
			end = m_moveObject[num].posCurrent;
			if (m_blupiDir == DIR_LEFT)
			{
				end.x = m_blupiPos.x - 59;
			}
			else
			{
				end.x = m_blupiPos.x + 55;
			}
			if (!TestPushCaisse(num, end, TRUE) && !ShareHoldOn(num, blupiPos.x)) // original: only TestPushCaisse
			{
				StopBlupi();
			}
		}
		else
		{
			StopBlupi();
		}
	}
	if (!IsBlupiVehicle() &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiNage &&
		!m_blupiSurf &&
		m_blupiFocus)
	{
		if (m_blupiActionOuf == ACTION_OUF1a && m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf > 50)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
				PlaySound(SOUND_OUF1, m_blupiPos);
			}
			m_blupiActionOuf = 0;
		}
		if (m_blupiActionOuf == ACTION_OUF1b && m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf > 50)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
			}
			m_blupiActionOuf = 0;
		}
		if (g_bStepEnd && m_blupiAction == ACTION_OUF1b && m_blupiPhase == ACTION_JUMP)
		{
			PlaySound(SOUND_OUF1, m_blupiPos);
		}
		if (m_blupiActionOuf == ACTION_OUF5 && m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf > 10 && m_blupiTimeOuf < 50)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
			}
			m_blupiActionOuf = 0;
		}
		if (m_blupiActionOuf == ACTION_OUF3 && m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf > 60)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
				PlaySound(SOUND_OUF3, m_blupiPos);
			}
			m_blupiActionOuf = 0;
		}
		if (m_blupiActionOuf == ACTION_OUF4 && m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf < 10)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
				PlaySound(SOUND_OUF4, m_blupiPos);
			}
			m_blupiActionOuf = 0;
		}
		if ((m_blupiActionOuf == ACTION_MOCKERY ||
			m_blupiActionOuf == ACTION_MOCKERYi ||
			m_blupiActionOuf == ACTION_MOCKERYp)
			&& m_blupiAction == ACTION_STOP)
		{
			if (m_blupiTimeOuf < 20)
			{
				m_blupiAction = m_blupiActionOuf;
				m_blupiPhase = 0;
			}
			m_blupiActionOuf = 0;
		}
	}
	if (m_blupiAction == ACTION_MARCH &&
		m_blupiActionOuf != ACTION_MOCKERY &&
		m_blupiActionOuf != ACTION_MOCKERYi &&
		m_blupiActionOuf != ACTION_MOCKERYp &&
		!m_blupiSurf &&
		!m_blupiNage)
	{
		m_blupiActionOuf = 0;
	}
	if (m_blupiActionOuf != 0 && g_bStepEnd)
	{
		m_blupiTimeOuf++;
	}
	if (m_blupiTimeMockery > 0 && g_bStepEnd)
	{
		m_blupiTimeMockery--;
	}
	// original: 0x40a840 never sets actions 86/87 (take/put dynamite), so there is nothing to end here
	if ((m_blupiPos.x - 30 > m_blupiPosHelico.x || m_blupiPos.x + 30 < m_blupiPosHelico.x || m_blupiPos.y - 30 > m_blupiPosHelico.y || m_blupiPos.y + 30 < m_blupiPosHelico.y) &&
		(m_blupiPosHelico.x == -1 || !SubIsNear(-1))) // not in the original
	{
		m_blupiPosHelico.x = -1;
		g_bBalloonEnd = FALSE;
	}
	if (m_blupiTimeFire > 0 && g_bStepEnd)
	{
		m_blupiTimeFire--;
	}
	if (g_bStepEnd && m_blupiAction == ACTION_TELEPORTE && m_blupiPhase == 128)
	{
		POINT blupiPos2;
		if (SearchTeleporte(m_blupiPos, &blupiPos2))
		{
			m_blupiPos = blupiPos2;
			ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
			ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		}
		m_blupiFocus = TRUE;
		m_blupiPosHelico = m_blupiPos;
	}
	if (g_bStepEnd && m_blupiAction == ACTION_SWITCH && m_blupiPhase == 10)
	{
		StopBlupi(TRUE);
	}
	//// winphone ?
	//if (m_keyPress & KEY_FIRE && m_blupiAction == ACTION_STOP)
	//{
	//	m_blupiAction = ACTION_NON;
	//	m_blupiPhase = 0;
	//	PlaySound(SOUND_ERROR, m_blupiPos);
	//}
	if (g_bStepEnd &&
		((m_blupiAction == ACTION_CLEAR1 && m_blupiPhase == 70) ||
		(m_blupiAction == ACTION_CLEAR2 && m_blupiPhase == 100) ||
		(m_blupiAction == ACTION_CLEAR3 && m_blupiPhase == 70) ||
		(m_blupiAction == ACTION_CLEAR4 && m_blupiPhase == 110) ||
		(m_blupiAction == ACTION_CLEAR5 && m_blupiPhase == 90) ||
		(m_blupiAction == ACTION_CLEAR6 && m_blupiPhase == 90) ||
		(m_blupiAction == ACTION_CLEAR7 && m_blupiPhase == 90) ||
		(m_blupiAction == ACTION_CLEAR8 && m_blupiPhase == 90) ||
		(m_blupiAction == ACTION_DROWN && m_blupiPhase == 90) ||
		(m_blupiAction == ACTION_GLU && m_blupiPhase == (HasFirstRules() ? 90 : 100)) ||
		(m_blupiAction == ACTION_ELECTRO && m_blupiPhase == 90)))
	{
		BOOL bSaw = m_blupiAction == ACTION_CLEAR4;
		RecordLost();
		if (LivesLeft()) // original: m_nbVies > 0
		{
			m_blupiAction = ACTION_HIDE;
			m_blupiIcon = -1;
			m_blupiPhase = 0;
			BackPlace(m_blupiRestart || m_bMulti); // original: if so, m_blupiPos = m_blupiValidPos
			POINT posDecor = GetPosDecor(m_blupiPos);
			tinyPoint.x = m_blupiPos.x - posDecor.x;
			tinyPoint.y = m_blupiPos.y - posDecor.y;
			VoyageInit(VoyageGetPosVie(m_nbVies), tinyPoint, 48, GetBlupiChannelStandard());
			ShareDie(m_nbVies); // original: PK_DIE
		}
		else
		{
			m_nbVies = -1;
			m_term = -1; // original: PK_LOST for the others in a battle, see CoopOut
			if (!CoopIsTogether()) DoorsLost(); // not in the original: the others go on
			else CoopDied(); // the last one
		}
		if (!HasFirstRules() || bSaw) m_blupiFront = FALSE;
	}
	if (m_bMulti && m_blupiAction != ACTION_WIN && m_term == 0)
	{
		if (CoopGetNbFighter() < 2) // original: counts m_players[].bIsPresent
		{
			char str[100];
			StopVehicleSound();
			PlaySound(SOUND_ENDOK, m_moveObject[MAXNETPLAYER].posCurrent, FALSE); // original: 0x412c64 (sic)
			m_blupiAction = ACTION_WIN;
			m_blupiPhase = 0;
			m_blupiFocus = FALSE;
			m_blupiFront = TRUE;
			m_blupiAir = FALSE;
			m_blupiHelico = FALSE;
			m_blupiOver = FALSE;
			m_blupiJeep = FALSE;
			m_blupiTank = FALSE;
			m_blupiSkate = FALSE;
			m_blupiNage = FALSE;
			m_blupiSurf = FALSE;
			m_blupiVent = FALSE;
			m_blupiSuspend = FALSE;
			m_blupiShield = FALSE;
			m_blupiPower = FALSE;
			m_blupiCloud = FALSE;
			m_blupiHide = FALSE;
			m_blupiInvert = FALSE;
			m_blupiBalloon = FALSE;
			m_blupiEcrase = FALSE;
			LoadString(287, str, 100);
			NotifPush(str);
		}
	}
	if (m_dimDecor.y == 0)
	{
		num3 = LYIMAGE;
	}
	else
	{
		num3 = DIMOBJY * g_celY;
	}
	if (g_bStepEnd && m_blupiPos.y >= num3 + 1 && m_blupiPos.y <= num3 + 40)
	{
		PlaySound(SOUND_FALL, m_blupiPos);
	}
	if (g_bStepEnd && m_blupiPos.y > num3 + 1000 && CoopIsTogether())
	{
		CoopFall(); // not in the original
	}
	else if (g_bStepEnd && m_blupiPos.y > num3 + 1000)
	{
		m_term = -1; // original: 0x412d98 (PK_LOST)
		RecordDied(STAT_DIEDFALL);
		RecordLost();
		DoorsLost();
	}
	if (g_bStepEnd && m_blupiAction == ACTION_WIN && m_blupiPhase == 70)
	{
		if (m_bPrivate)
		{
			m_term = 1;
		}
		else if (m_mission == 1)
		{
			m_term = GetLastWorld(); // original: 199
		}
		else if (m_mission == GetLastWorld())
		{
			m_term = -2;
		}
		else if (m_bFoundCle)
		{
			OpenGoldsWin();
			m_term = 1;
		}
		else
		{
			OpenDoorsWin();
			m_term = m_mission / 10 * 10;
		}
	}
	if (g_bStepEnd && m_blupiAction == ACTION_BYE && m_blupiPhase == 50)
	{
		num = ShareGetDoor(IsWorld(m_blupiPos)); // original: IsWorld
		if (num != -1)
		{
			if (HubIsOn() && (HubIsHere() || num == HUBBACK)) // not in the original
			{
				m_term = HUBTERM + num;
			}
			else if (m_mission == 1)
			{
				m_term = num * 10;
			}
			else if (num == 199)
			{
				m_term = 1;
			}
			else
			{
				m_term = m_mission / 10 * 10 + num;
			}
		}
	}
	if (lastBlupiAction == ACTION_MOCKERY && m_blupiAction != ACTION_MOCKERY)
	{
		StopSound(SOUND_MOCKERY);
	}
	if (lastBlupiAction == ACTION_MOCKERYi && m_blupiAction != ACTION_MOCKERYi)
	{
		StopSound(SOUND_MOCKERY);
	}
	if (lastBlupiAction == ACTION_MOCKERYp && m_blupiAction != ACTION_MOCKERYp)
	{
		StopSound(SOUND_OUF2);
	}
	if (HasFirstRules())
	{
		if (g_bStepEnd && m_blupiFocus && !m_blupiAir && (!m_blupiHelico || m_blupiHelico == VEHICLE_SUB) && !m_blupiShield && !bIsOpen && !bIsOpen2 && m_blupiTransport == -1 &&
			!m_blupiOver && !m_blupiBalloon && !m_blupiEcrase && !IsScie(GravityCell(m_blupiPos)) && !IsGoutte(GravityCell(m_blupiPos), TRUE) &&
			!IsPiege(m_blupiPos) && !IsBlitz(GravityCell(m_blupiPos), TRUE) && !LightningIsAcross(m_blupiPos, TRUE) && !IsTemp(m_blupiPos) && !IsBridge(m_blupiPos, &tinyPoint) && !IsField(GravityCell(m_blupiPos), TRUE) && // what the first game doesn't have
			(!FlyIsOn() || StandIsPlace(m_blupiPos, 1)) && (!GravityIsHigh() || GravityIsRoom()))
		{
			if (m_blupiFifoNb > 0)
			{
				m_blupiValidPos = m_blupiFifoPos[0];
			}
			BlupiAddFifo(m_blupiPos);
		}
	}
	else if (g_bStepEnd &&
		m_blupiFocus &&
		!m_blupiAir &&
		(!m_blupiHelico || BlupiIsGround() || m_blupiHelico == VEHICLE_SUB) && // not in the original: VEHICLE_SUB. He swims there then
		(!m_blupiOver || BlupiIsGround()) &&
		!m_blupiBalloon &&
		!m_blupiEcrase &&
		!m_blupiShield &&
		!bIsOpen &&
		!bIsOpen2 &&
		m_blupiTransport == -1 &&
		!IsLave(GravityCell(m_blupiPos)) &&
		!IsPiege(m_blupiPos) &&
		!IsGoutte(GravityCell(m_blupiPos), TRUE) &&
		!IsScie(GravityCell(m_blupiPos)) &&
		!IsSwitch(GravityCell(m_blupiPos), &tinyPoint) && // original: 0x41302a
		!IsBridge(m_blupiPos, &tinyPoint) &&
		IsTeleporte(m_blupiPos, TRUE) == -1 && // not in the original: TRUE
		!IsBlitz(GravityCell(m_blupiPos), TRUE) &&
		!LightningIsAcross(m_blupiPos, TRUE) && // not in the original
		!IsTemp(m_blupiPos) &&
		!IsBalleTraj(m_blupiPos) &&
		!IsMoveTraj(m_blupiPos) &&
		!IsField(GravityCell(m_blupiPos), TRUE) && // not in the original, like the next ones
		(!FlyIsOn() || StandIsPlace(m_blupiPos, 1)) &&
		(!GravityIsHigh() || GravityIsRoom()))
	{
		if (m_blupiFifoNb > 0)
		{
			m_blupiValidPos = m_blupiFifoPos[0];
		}
		BlupiAddFifo(m_blupiPos);
	}
	// original: 0x413116
	// Not in the original: the camera goes from where it was at the beginning of the step. If Blupi begins or
	// ends to look up or down in the middle of a step, it follows with the next one.
	if (g_bStepBegin)
	{
		scrollStart = m_scrollPoint;
		scrollBlupi = POINT(blupiPos.x, blupiPos.y - GravityShift()); // not in the original: GravityShift
		scrollAdd = GravityGetLook(); // original: m_scrollAdd
	}
	end.x = m_blupiPos.x + scrollAdd.x;
	end.y = m_blupiPos.y - GravityShift() + scrollAdd.y;
	LONGLONG way = (LONGLONG)SCROLL_SPEED * g_stepTo;
	way += ScrollFaster(scrollBlupi.x + scrollAdd.x - scrollStart.x, end.x - scrollStart.x, SCROLL_MARGX * 2);
	way += ScrollFaster(scrollBlupi.y + scrollAdd.y - scrollStart.y, end.y - scrollStart.y, SCROLL_MARGY * 2);
	num4 = (int)(way / STEPONE);
	m_scrollPoint.x = scrollStart.x + max(-num4, min(num4, end.x - scrollStart.x));
	m_scrollPoint.y = scrollStart.y + max(-num4, min(num4, end.y - scrollStart.y));
	if ((m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST) &&
		m_blupiAction != ACTION_CLEAR2 &&
		m_blupiAction != ACTION_CLEAR3)
	{
		m_posDecor = GetPosDecor(m_scrollPoint);
	}
	if (GetRuleTime() % 4 == 0 && g_bStepEnd)
	{
		AdaptMotorVehicleSound(m_blupiPos);
	}
	if (g_bStepEnd) VoyageStep();

	m_lastKeyPress = m_keyPress;
	GravityEnd(); // not in the original

#ifdef _DEBUG // time and action display, debug builds only
	sprintf(m_notifText[0], "time %d", m_time);
	sprintf(m_notifText[1], "act %d", m_blupiAction);
	m_notifTime = 200;
#endif
}



void CDecor::BlupiDead(int action1, int action2)
{
	BOOL bSub = (m_blupiHelico == VEHICLE_SUB); // not in the original: it explodes, whatever it was

	if (bSub)
	{
		SubExplode();
		if (action1 == ACTION_CLEAR4) action1 = ACTION_CLEAR1;
		action2 = -1;
	}
	if (action2 == -1 || HasFirstRules())
	{
		m_blupiAction = action1;
	}
	else
	{
		m_blupiAction = ((Chance() % 2 == 0) ? action1 : action2);
	}
	// original: 0x4132c0 (m_blupiVent is not reset here)
	m_blupiPhase = 0;
	m_blupiFocus = FALSE;
	m_blupiHelico = FALSE;
	m_blupiOver = FALSE;
	m_blupiJeep = FALSE;
	m_blupiTank = FALSE;
	m_blupiSkate = FALSE;
	m_blupiNage = FALSE;
	m_blupiSurf = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiShield = FALSE;
	m_blupiPower = FALSE;
	m_blupiCloud = FALSE;
	m_blupiHide = FALSE;
	m_blupiInvert = FALSE;
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	m_blupiRestart = bSub; // original: FALSE
	m_blupiActionOuf = 0;
	m_jauges[JAUGE_AIR].SetHide(TRUE);
	m_jauges[JAUGE_POWER].SetHide(TRUE);
	StopSound(SOUND_HELICOHIGH);
	StopSound(SOUND_HELICOLOW);
	StopSound(SOUND_JEEPHIGH);
	StopSound(SOUND_JEEPLOW);

	POINT pos;
	POINT pos2;
	if (m_blupiAction == ACTION_CLEAR2)
	{
		pos.x = m_blupiPos.x - m_posDecor.x;
		pos.y = m_blupiPos.y - m_posDecor.y;
		pos2.x = m_blupiPos.x - m_posDecor.x;
		pos2.y = m_blupiPos.y - m_posDecor.y - 300;
		VoyageInit(pos, pos2, 230, CHELEMENT);
		PlaySound(SOUND_ANGEL, m_blupiPos);
	}
	if (m_blupiAction == ACTION_CLEAR3)
	{
		pos.x = m_blupiPos.x - m_posDecor.x;
		pos.y = m_blupiPos.y - m_posDecor.y;
		pos2.x = m_blupiPos.x - m_posDecor.x;
		pos2.y = m_blupiPos.y - m_posDecor.y - 2000;
		VoyageInit(pos, pos2, 40, CHELEMENT);
		PlaySound(SOUND_ANGEL, m_blupiPos);
	}
	if (m_blupiAction == ACTION_CLEAR4)
	{
		ObjectStart(m_blupiPos, TYPE_INVERTSTART, -70);
		ObjectStart(m_blupiPos, TYPE_INVERTSTART, 20);
		ObjectStart(m_blupiPos, TYPE_INVERTSTART, -20);
		PlaySound(SOUND_SCIE, m_blupiPos);
	}
}

POINT CDecor::GetPosDecor(POINT pos)
{
	POINT result;

	if (this->m_dimDecor.x)
	{
		result.x = pos.x - LXIMAGE / 2;
		if (result.x < 0) result.x = 0;
		if (result.x > g_celX * DIMOBJX - LXIMAGE) result.x = g_celX * DIMOBJX - LXIMAGE;
	}
	else result.x = 0;

	if (this->m_dimDecor.y)
	{
		result.y = pos.y - LYIMAGE / 2;
		if (result.y < 0) result.y = 0;
		if (result.y > g_celY * DIMOBJY - LYIMAGE) result.y = g_celY * DIMOBJY - LYIMAGE;
	}
	else result.y = 0;

	return result;
}

void CDecor::BlupiAddFifo(POINT pos)
{
	if (m_blupiFifoNb < 10)
	{
		if (m_blupiFifoNb > 0 && pos.x == m_blupiFifoPos[m_blupiFifoNb - 1].x && pos.y == m_blupiFifoPos[m_blupiFifoNb - 1].y)
		{
			return;
		}
		m_blupiFifoPos[m_blupiFifoNb] = pos;
		m_blupiFifoNb++;
		return;
	}
	else
	{
		if (pos.x == m_blupiFifoPos[9].x && pos.y == m_blupiFifoPos[9].y)
		{
			return;
		}
		for (int i = 0; i < 9; i++)
		{
			m_blupiFifoPos[i] = m_blupiFifoPos[i + 1];
		}
		m_blupiFifoPos[9] = pos;
		return;
	}
}

BOOL CDecor::DecorDetect(RECT rect, BOOL bCaisse)
{
	m_detectIcon = -1;
	GravityRect(&rect); // not in the original
	if (rect.left < 0 || rect.top < 0)
	{
		return TRUE;
	}
	int num;
	if (m_dimDecor.x == 0)
	{
		num = 640;
	}
	else
	{
		num = g_celX * DIMOBJX; // original: 6400, like below
	}
	if (rect.right > num)
	{
		return TRUE;
	}
	if (m_blupiHelico ||
		m_blupiOver ||
		m_blupiBalloon ||
		m_blupiEcrase ||
		m_blupiNage ||
		m_blupiSurf)
	{
		if (m_dimDecor.y == 0)
		{
			num = 480;
		}
		else
		{
			num = g_celY * DIMOBJY;
		}
		if (rect.bottom > num)
		{
			return TRUE;
		}
	}
	if (g_bNoWalls) return FALSE; // not in the original
	int num2 = rect.left / 16;
	int num3 = (rect.right + 16 - 1) / 16;
	int num4 = rect.top / 16;
	int num5 = (rect.bottom + 16 - 1) / 16;
	RECT src;
	for (int i = num4; i <= num5; i++)
	{
		for (int j = num2; j <= num3; j++)
		{
			int num6 = j / 4;
			int num7 = i / 4;
			if (num6 >= 0 && num6 < g_celX && num7 >= 0 && num7 < g_celY)
			{
				int icon = BlockGetRule(m_decor[num6][num7].icon); // original: without BlockGetRule
				if (icon >= 0 && icon < MAXQUART && (!m_blupiHelico || icon != 214) && (!m_blupiOver || icon != 214) && (icon != 324 || m_time / 4 % 20 < 18))
				{
					num6 = j % 4;
					num7 = i % 4;
					if ((table_decor_quart[icon * 16 + num7 * 4 + num6] != 0 && !OneWayIsOpen(icon, j / 4, i / 4)) || WaterIsFloor(icon, j / 4, i / 4)) // not in the original: OneWayIsOpen, WaterIsFloor
					{
						src.left = j * 16;
						src.right = src.left + 16;
						src.top = i * 16;
						src.bottom = src.top + 16;
						RECT tinyRect;
						if (IntersectRect(&tinyRect, &src, &rect))
						{
							m_detectIcon = icon;
							return TRUE;
						}
					}

				}
			}
		}
	}
	if (!bCaisse)
	{
		return FALSE;
	}
	for (int k = 0; k < m_nbRankCaisse; k++)
	{
		int num8 = m_rankCaisse[k];
		if (ShareIsGhost(num8)) continue; // not in the original
		src.left = m_moveObject[num8].posCurrent.x;
		src.right = m_moveObject[num8].posCurrent.x + 64;
		src.top = m_moveObject[num8].posCurrent.y;
		src.bottom = m_moveObject[num8].posCurrent.y + 64;
		RECT tinyRect;
		if (IntersectRect(&tinyRect, &src, &rect))
		{
			m_detectIcon = m_moveObject[num8].icon;
			return TRUE;
		}
	}
	return FALSE;
}


BOOL CDecor::TestPath(RECT rect, POINT start, POINT *end)
{
	int num = abs(end->x - start.x);
	int num2 = abs(end->y - start.y);

	POINT tinyPoint = start;
	if (num > num2)
	{
		RECT rect2;
		if (end->x > start.x)
		{
			for (int i = 0; i <= num; i++)
			{
				int j = i * (end->y - start.y) / num;
				rect2.left = rect.left + i;
				rect2.right = rect.right + i;
				rect2.top = rect.top + j;
				rect2.bottom = rect.bottom + j;
				if (DecorDetect(rect2))
				{
					*end = tinyPoint;
					return FALSE;
				}
				tinyPoint.x = start.x + i;
				tinyPoint.y = start.y + j;
			}
		}
		if (end->x < start.x)
		{
			for (int i = 0; i >= -num; i--)
			{
				int j = i * (start.y - end->y) / num;
				rect2.left = rect.left + i;
				rect2.right = rect.right + i;
				rect2.top = rect.top + j;
				rect2.bottom = rect.bottom + j;
				if (DecorDetect(rect2))
				{
					*end = tinyPoint;
					return FALSE;
				}
				tinyPoint.x = start.x + i;
				tinyPoint.y = start.y + j;
			}
		}
	}
	else
	{
		RECT rect2;
		if (end->y > start.y)
		{
			for (int j = 0; j <= num2; j++)
			{
				int i = j * (end->x - start.x) / num2;
				rect2.left = rect.left + i;
				rect2.right = rect.right + i;
				rect2.top = rect.top + j;
				rect2.bottom = rect.bottom + j;
				if (DecorDetect(rect2))
				{
					*end = tinyPoint;
					return FALSE;
				}
				tinyPoint.x = start.x + i;
				tinyPoint.y = start.y + j;
			}
		}
		if (end->y < start.y)
		{
			for (int j = 0; j >= -num2; j--)
			{
				int i = j * (start.x - end->x) / num2;
				rect2.left = rect.left + i;
				rect2.right = rect.right + i;
				rect2.top = rect.top + j;
				rect2.bottom = rect.bottom + j;
				if (DecorDetect(rect2))
				{
					*end = tinyPoint;
					return FALSE;
				}
				tinyPoint.x = start.x + i;
				tinyPoint.y = start.y + j;
			}
		}
	}
	return TRUE;
}
