// DecMove.cpp
//

#include <limits.h>
#include <emmintrin.h>
#include "def.h"
#include "cheats.h"
#include "decor.h"
#include "chest.h"
#include "deccustom.h"
#include "build.h"
#include "cannon.h"
#include "misc.h"
#include "record.h"
#include "dectables.h"
#include "game.h"
#include "gravity.h"
#include "solo.h"
#include "step.h"
#include "submarine.h"

void CDecor::MoveObjectPollution()
{
	POINT pos = m_blupiPos;
	POINT offset = { 0, 0 };
	BOOL bPollution = FALSE;
	int speed = 20;

	if (GravityLocal() != GRAVITY_NONE) return; // not in the original: he drives at a wall or at a ceiling

	// Once per step, at its beginning. An action can also begin later in a step, so its phase 0 is for the end.
	if ((m_blupiJeep || m_blupiTank) && m_blupiPhase == 0)
	{
		if (!g_bStepEnd) return;
		pos.x -= m_blupiVitesse.x * g_stepFrom / STEPONE; // where the step has begun
	}
	else if (!g_bStepBegin) return;

	if (m_blupiAction == ACTION_TURN) return;

	if (m_blupiHelico)
	{
		if (m_blupiVitesse.y < -5)
		{
			if (m_time % 20 != 0 &&
				m_time % 20 != 2 &&
				m_time % 20 != 5 &&
				m_time % 20 != 8 &&
				m_time % 20 != 10 &&
				m_time % 20 != 11 &&
				m_time % 20 != 16 &&
				m_time % 20 != 18)
			{
				return;
			}
		}
		else if (m_blupiVitesse.x == 0)
		{
			if (m_time % 50 != 0 &&
				m_time % 50 != 12 &&
				m_time % 50 != 30)
			{
				return;
			}
		}
		else if (m_time % 20 != 0 &&
			m_time % 20 != 3 &&
			m_time % 20 != 5 &&
			m_time % 20 != 11 &&
			m_time % 20 != 15)
		{
			return;
		}
		offset.x = 22;
		bPollution = TRUE;
	}
	if (m_blupiOver)
	{
		if (m_keyPress & (KEY_JUMP | KEY_UP))
		{
			if (m_time % 20 != 0 &&
				m_time % 20 != 2 &&
				m_time % 20 != 5 &&
				m_time % 20 != 8 &&
				m_time % 20 != 11 &&
				m_time % 20 != 13 &&
				m_time % 20 != 14 &&
				m_time % 20 != 18)
			{
				return;
			}
			speed = 58;
			offset.x = Random(-10, 10);
			offset.y = 22;
		}
		else
		{
			if (m_time % 50 != 0 &&
				m_time % 50 != 12 &&
				m_time % 50 != 30)
			{
				return;
			}
			speed = 20;
			offset.x = 30;
		}
		bPollution = TRUE;
	}
	if (m_blupiJeep)
	{
		if (m_blupiVitesse.x == 0)
		{
			if (m_blupiPhase % 50 != 0 &&
				m_blupiPhase % 50 != 12 &&
				m_blupiPhase % 50 != 20 &&
				m_blupiPhase % 50 != 35)
			{
				return;
			}
		}
		else if (m_blupiPhase % 20 != 0 &&
			m_blupiPhase % 20 != 3 &&
			m_blupiPhase % 20 != 5 &&
			m_blupiPhase % 20 != 11 &&
			m_blupiPhase % 20 != 15)
		{
			return;
		}
		offset.x = 32;
		bPollution = TRUE;
	}
	if (m_blupiTank)
	{
		if (m_blupiVitesse.x == 0)
		{
			if (m_blupiPhase % 50 != 0 &&
				m_blupiPhase % 50 != 15 &&
				m_blupiPhase % 50 != 28)
			{
				return;
			}
		}
		else if (m_blupiPhase % 20 != 0 &&
			m_blupiPhase % 20 != 4 &&
			m_blupiPhase % 20 != 12)
		{
			return;
		}
		offset.x = 35;
		bPollution = TRUE;
	}

	if (!bPollution) return;

	if (m_blupiDir == DIR_RIGHT)
	{
		pos.x -= offset.x - 5;
		if (speed < 50) speed = -speed;
	}
	else
	{
		pos.x += offset.x;
	}
	pos.y += offset.y;
	ObjectStart(pos, TYPE_POLLUTION, speed, TRUE);
}

void CDecor::MoveObjectPlouf(POINT pos)
{
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_PLOUF) return;
	}
	pos.y -= 45;
	PlaySound(SOUND_PLOUF, pos);
	ObjectStart(pos, TYPE_PLOUF, 0, TRUE); // original: 0x413ec0, sent to the other players
}

void CDecor::MoveObjectTiplouf(POINT pos)
{
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_TIPLOUF) return;
	}
	if (m_blupiDir == DIR_RIGHT)
	{
		pos.x += 5;
	}
	else
	{
		pos.x -= 5;
	}
	pos.y -= 45;
	PlaySound(SOUND_TIPLOUF, pos);
	ObjectStart(pos, TYPE_TIPLOUF, 0, TRUE); // original: 0x413f10, sent to the other players
}

void CDecor::MoveObjectBlup(POINT pos)
{
	PlaySound(SOUND_BLUP, pos);
	pos.y -= 20;
	int num = 0;
	POINT tinyPoint = pos;
	while (tinyPoint.y > 0)
	{
		int icon = m_decor[(tinyPoint.x + 16) / DIMOBJX][tinyPoint.y / DIMOBJY].icon;
		if (!WaterIs(icon))
		{
			break;
		}
		num++;
		tinyPoint.y -= DIMOBJY;
	}
	num--;
	if (num <= 0)
	{
		return;
	}
	int num2 = MoveObjectFree();
	if (num2 == -1)
	{
		return;
	}
	m_moveObject[num2].type = TYPE_BLUP;
	m_moveObject[num2].phase = 0;
	m_moveObject[num2].posCurrent.x = pos.x;
	m_moveObject[num2].posCurrent.y = pos.y;
	m_moveObject[num2].posStart = m_moveObject[num2].posCurrent;
	m_moveObject[num2].posEnd.x = pos.x;
	m_moveObject[num2].posEnd.y = pos.y - num * DIMOBJY;
	m_moveObject[num2].timeStopStart = 0;
	m_moveObject[num2].stepAdvance = num * 10;
	m_moveObject[num2].step = g_bStepEnd ? STEP_ADVANCE : STEP_STOPSTART; // see ObjectStart
	m_moveObject[num2].time = 0;
	MoveObjectStepIcon(num2);
}


void CDecor::FlushBalleTraj()
{
	ZeroMemory(m_balleTraj, TRAJBYTEX * g_celY);
}

void CDecor::SetBalleTraj(POINT cel)
{
	if (!IsValidCel(cel)) return;
	int num = cel.y * TRAJBYTEX;
	num += cel.x / 8;
	int num2 = cel.x & 7;
	m_balleTraj[num] |= 1 << num2;
}

BOOL CDecor::IsBalleTraj(POINT pos)
{
	POINT cel;
	cel.x = (pos.x + DIMOBJX / 2) / DIMOBJX; // original: 0x414cf0, divided only once
	cel.y = (pos.y + DIMOBJY / 2) / DIMOBJY;
	if (!IsValidCel(cel)) return FALSE;
	int num = cel.y * TRAJBYTEX;
	num += cel.x / 8;
	int num2 = cel.x & 7;
	return (m_balleTraj[num] & 1 << num2) != 0;
}

void CDecor::FlushMoveTraj()
{
	memset(m_moveTraj, 0, TRAJBYTEX * g_celY);
}

void CDecor::SetMoveTraj(POINT cel)
{

	if (!IsValidCel(cel)) return;
	int num = cel.y * TRAJBYTEX;
	num += cel.x / 8;
	int num2 = cel.x & 7;
	m_moveTraj[num] |= 1 << num2;
}

BOOL CDecor::IsMoveTraj(POINT pos)
{
	POINT cel;
	cel.x = (pos.x + DIMOBJX / 2) / DIMOBJX; // original: 0x414dd0, divided only once
	cel.y = (pos.y + DIMOBJY / 2) / DIMOBJY;
	if (!IsValidCel(cel)) return FALSE;
	int num = cel.y * TRAJBYTEX;
	num += cel.x / 8;
	int num2 = cel.x & 7;
	return (m_moveTraj[num] & 1 << num2) != 0;
}

int CDecor::SearchDistRight(POINT pos, POINT dir, int type)
{
	POINT cel;
	int num = 0;
	if ((type == TYPE_POLLUTION && !HasFirstRules()) ||
		type == TYPE_TRESORTRACK ||
		type == TYPE_INVERTSTART ||
		type == TYPE_INVERTSTOP ||
		type == TYPE_INVERTSPIN ||
		type == TYPE_EXPLO8)
	{
		return 500;
	}
	cel.x = (pos.x + DIMOBJX / 2) / DIMOBJX;
	cel.y = (pos.y + DIMOBJY / 2) / DIMOBJY;
	while (IsValidCel(cel) && !IsBlocIcon(m_decor[cel.x][cel.y].icon))
	{
		if (type == TYPE_BALLE)
		{
			SetBalleTraj(cel);
		}
		num += DIMOBJX;
		cel += dir;
	}
	if ((type == TYPE_GLU || type == TYPE_ELECTRO) && num >= DIMOBJX)
	{
		num -= DIMOBJX;
	}
	if (type == TYPE_BALLE && num >= 10)
	{
		num -= 10;
	}
	return num;
}


void CDecor::StartSploutchGlu(POINT pos)
{
	POINT pos2;
	pos2.x = pos.x;
	pos2.y = pos.y;
	ObjectStart(pos2, TYPE_SPLOUTCH1, 0, TRUE); // original: 0x415160, all seven are sent to the other players
	pos2.x = pos.x + 15;
	pos2.y = pos.y + 20;
	ObjectStart(pos2, TYPE_SPLOUTCH2, 0, TRUE);
	pos2.x = pos.x - 20;
	pos2.y = pos.y + 18;
	ObjectStart(pos2, TYPE_SPLOUTCH2, 0, TRUE);
	pos2.x = pos.x + 23;
	pos2.y = pos.y - 18;
	ObjectStart(pos2, TYPE_SPLOUTCH2, 0, TRUE);
	pos2.x = pos.x - 15;
	pos2.y = pos.y - 18;
	ObjectStart(pos2, TYPE_SPLOUTCH2, 0, TRUE);
	pos2.x = pos.x + 32;
	pos2.y = pos.y + 10;
	ObjectStart(pos2, TYPE_SPLOUTCH3, 0, TRUE);
	pos2.x = pos.x - 28;
	pos2.y = pos.y + 15;
	ObjectStart(pos2, TYPE_SPLOUTCH3, 0, TRUE);
	StopVehicleSound();
	PlaySound(SOUND_GLU, pos);
}

// Not in the original: every enemy looks for the bombs of the players in each step. In a level with thousands of both, going
// through all objects for each of them would take much too long. So they are only looked for once (see MovePersoDetect).

static int g_nbPerso = -1;			// -1: not known
static int g_perso[MAXMOVEOBJECT];

// The same for every shot, which looks for what it can hit (see MoveBalleDetect). As those can be thousands, too, and as they
// move, the places of all objects are here once more, so close together that they can be compared very fast. What can't be hit
// is far away.

#define TARGETNONE	(INT_MIN / 2)

static BOOL g_bTarget = FALSE;		// is it known?
static int g_targetX[MAXMOVEOBJECT + 4], g_targetY[MAXMOVEOBJECT + 4];

static BOOL IsTarget(int type)
{
	return type == TYPE_BULLDOZER || type == TYPE_POISSON || type == TYPE_OISEAU || type == TYPE_GUEPE ||
		type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK || NestIs(type);
}

static void TargetSet(int i, const MoveObject* pObject)
{
	BOOL bTarget = IsTarget(pObject->type);

	g_targetX[i] = bTarget ? pObject->posCurrent.x : TARGETNONE;
	g_targetY[i] = bTarget ? pObject->posCurrent.y : TARGETNONE;
}

// The first one from i on with its place between both, or -1.

static int TargetFind(int i, POINT min, POINT max)
{
	__m128i	minX = _mm_set1_epi32(min.x), minY = _mm_set1_epi32(min.y), maxX = _mm_set1_epi32(max.x), maxY = _mm_set1_epi32(max.y), x, y;
	int		mask;

	for (; i < g_nbPlace; i++)
	{
		if ((i & 3) == 0)
		{
			for (; i < g_nbPlace; i += 4)
			{
				x = _mm_loadu_si128((const __m128i*)&g_targetX[i]);
				y = _mm_loadu_si128((const __m128i*)&g_targetY[i]);
				mask = _mm_movemask_epi8(_mm_and_si128(_mm_and_si128(_mm_cmpgt_epi32(x, minX), _mm_cmpgt_epi32(maxX, x)),
					_mm_and_si128(_mm_cmpgt_epi32(y, minY), _mm_cmpgt_epi32(maxY, y))));
				if (mask != 0) break;
			}
			if (i >= g_nbPlace) return -1;
		}
		if (g_targetX[i] > min.x && g_targetX[i] < max.x && g_targetY[i] > min.y && g_targetY[i] < max.y) return i;
	}
	return -1;
}

BOOL CDecor::ObjectStart(POINT pos, int type, int speed)
{
	return ObjectStart(pos, type, speed, FALSE);
}

BOOL CDecor::ObjectStart(POINT pos, int type, int speed, BOOL bMulti)
{
	int index = MoveObjectFree();
	if (index == -1)
	{
		return FALSE;
	}
	if (IsBombePerso(type)) g_nbPerso = -1; // not in the original
	m_moveObject[index].type = type;
	m_moveObject[index].phase = 0;
	m_moveObject[index].posCurrent = pos;
	m_moveObject[index].posStart = pos;
	m_moveObject[index].posEnd = pos;
	if (g_bTarget) TargetSet(index, &m_moveObject[index]); // not in the original, like the next ones
	SlimeStart(&m_moveObject[index]);
	if (type == TYPE_HELICO || type == TYPE_TANK) SlimeSet(&m_moveObject[index], m_slimeRide); // he gets out of it
	SubAdapt(&m_moveObject[index]);
	MoveObjectStepIcon(index);
	if (speed != 0)
	{
		POINT tinyPoint = pos;
		int num2 = speed;
		int dist = 0;
		if (num2 > 50)
		{
			num2 -= 50;
			POINT dir;
			dir.x = 0;
			dir.y = 1;
			dist = SearchDistRight(tinyPoint, dir, type);
			tinyPoint.y += dist;
		}
		else if (num2 < -50)
		{
			num2 += 50;
			POINT dir;
			dir.x = 0;
			dir.y = -1;
			dist = SearchDistRight(tinyPoint, dir, type);
			tinyPoint.y -= dist;
		}
		else if (num2 > 0)
		{
			POINT dir;
			dir.x = 1;
			dir.y = 0;
			dist = SearchDistRight(tinyPoint, dir, type);
			tinyPoint.x += dist;
		}
		else if (num2 < 0)
		{
			POINT dir;
			dir.x = -1;
			dir.y = 0;
			dist = SearchDistRight(tinyPoint, dir, type);
			tinyPoint.x -= dist;
		}
		if (dist == 0)
		{
			if (type == TYPE_BALLE)
			{
				m_moveObject[index].type = 0;
				return TRUE;
			}
		}
		else
		{
			m_moveObject[index].posEnd = tinyPoint;
			m_moveObject[index].timeStopStart = 0;
			m_moveObject[index].stepAdvance = abs(dist * num2 / DIMOBJX);
			// Before the end of a step, it waits: its first step is the next one, like in the original.
			m_moveObject[index].step = g_bStepEnd ? STEP_ADVANCE : STEP_STOPSTART;
			m_moveObject[index].time = 0;
		}
	}
	MoveObjectPriority(index);
	// original: PK_OBJECTSTART for the others in a battle, if bMulti. See CDecor::ShareScan.
	return TRUE;
}

// Not in the original: a shot to any side, see CDecor::CannonShoot. The player who looks at it knows what is in its way.

BOOL CDecor::ShotStart(POINT pos, POINT end, int dist)
{
	int index = MoveObjectFree();
	if (index == -1) return FALSE;
	MoveObject* pObject = &m_moveObject[index];
	pObject->type = TYPE_BALLE;
	pObject->posCurrent = pos;
	pObject->posStart = pos;
	pObject->posEnd = end;
	pObject->stepAdvance = max(dist * 5 / DIMOBJX, 1); // as fast as those of a tank
	pObject->step = g_bStepEnd ? STEP_ADVANCE : STEP_STOPSTART;
	if (g_bTarget) TargetSet(index, pObject);
	SlimeStart(pObject);
	MoveObjectStepIcon(index);
	MoveObjectPriority(index);
	return TRUE;
}

static BOOL g_bLoop = FALSE;		// not in the original: the objects are just being moved
static BOOL g_bLoopMine = TRUE;		// what this one destroys is up to this computer, see ShareIsMine

BOOL CDecor::ObjectDelete(POINT pos, int type, BOOL bMulti)
{
	int num = MoveObjectSearch(pos, type);
	if (num == -1)
	{
		return FALSE;
	}
	if (g_bLoop && NestIs(type)) NestBreak(num, g_bLoopMine); // not in the original
	m_moveObject[num].type = 0;
	// original: PK_OBJECTDELETE for the others in a battle, if bMulti
	return TRUE;
}

static int g_liftBegin = -1;	// the lift that Blupi was on when the step has begun
static int g_liftBack = 0;		// how far this lift puts him back up in this step while he falls from its edge

void LiftState(StateMove move)
{
	move(&g_liftBegin, sizeof(g_liftBegin), 4, FALSE);
	move(&g_liftBack, sizeof(g_liftBack), 4, FALSE);
}


void CDecor::MoveObjectStep()
{
	if (g_bStepBegin)
	{
		g_liftBegin = -1;
		g_liftBack = 0;
	}
	m_blupiVector = POINT( 0, 0 );
	m_blupiTransport = -1;
	g_bLoop = TRUE;
	g_nbPerso = -1;
	g_bTarget = FALSE;
	NestBegin();
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0)
		{
			if (m_moveObject[i].type == TYPE_BALLE || m_moveObject[i].type == TYPE_DYNAMITEf) g_bLoopMine = ShareIsMine(i); // not in the original
			MoveObjectStepLine(i);
			if (g_bStepEnd) MoveObjectStepIcon(i);
			if (g_bTarget) TargetSet(i, &m_moveObject[i]); // not in the original
			if (m_moveObject[i].type == TYPE_BULLDOZER ||
				m_moveObject[i].type == TYPE_BLUPITANK ||
				m_moveObject[i].type == TYPE_BLUPIHELICO)
			{
				int num = MovePersoDetect(m_moveObject[i].posCurrent);
				if (num != -1)
				{
					POINT posCurrent = m_moveObject[i].posCurrent;
					posCurrent.x -= 34;
					posCurrent.y -= 34;
					ObjectStart(posCurrent, TYPE_EXPLO1, 0, TRUE);
					PlaySound(SOUND_BOUM, m_moveObject[i].posCurrent);
					m_decorAction = 1;
					m_decorPhase = 0;
					posCurrent = m_moveObject[i].posCurrent;
					posCurrent.x += 2;
					posCurrent.y += BLUPIOFFY;
					ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
					ObjectStart(posCurrent, TYPE_CLEAR, 0, TRUE);
					ObjectDelete(m_moveObject[num].posCurrent, m_moveObject[num].type);
				}
				if (BlupiElectro(m_moveObject[i].posCurrent))
				{
					g_bShareMine = TRUE; // not in the original
					POINT posCurrent = m_moveObject[i].posCurrent;
					posCurrent.x += 2;
					posCurrent.y += BLUPIOFFY;
					ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
					ObjectStart(posCurrent, TYPE_ELECTRO, 55, TRUE);
					PlaySound(SOUND_ELECTRO, posCurrent);
					g_bShareMine = FALSE;
				}
			}
			// original: 0x4161c0 - glue ball hitting an enemy
			if (m_moveObject[i].type == TYPE_BALLE && !ShareIsForeign(i))
			{
				int num = MoveBalleDetect(m_moveObject[i].posCurrent);
				if (num != -1 && ShareIsMissed(num)) // not in the original
				{
					m_moveObject[i].type = 0;
				}
				else if (num != -1)
				{
					SlimeUse slime(SlimeGet(&m_moveObject[i])); // not in the original, like the next one
					g_bShareMine = ShareHit(i);
					if (HasFirstRules())
					{
						POINT posCurrent = m_moveObject[i].posCurrent;
						posCurrent.x -= 34;
						posCurrent.y -= 34;
						ObjectStart(posCurrent, TYPE_EXPLO3, 0, TRUE);
						PlaySound(SOUND_BOUM, m_moveObject[i].posCurrent);
						m_decorAction = 1;
						m_decorPhase = 0;
					}
					else
					{
						StartSploutchGlu(m_moveObject[i].posCurrent);
					}
					ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
					int type = m_moveObject[num].type;
					POINT pos = m_moveObject[num].posCurrent;
					if (g_bLoopMine || !NestIs(type)) ObjectDelete(pos, type); // not in the original: the host tells what comes out of a nest
					if (type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK)
					{
						pos.x += 2;
						pos.y += BLUPIOFFY;
						ObjectStart(pos, TYPE_GLU, 55, TRUE);
					}
					g_bShareMine = FALSE;
				}
			}
		}
	}
	g_bLoop = FALSE;
	g_nbPerso = -1;
	g_bTarget = FALSE;
	NestRelease();
	for (int i = 0; i < g_nbPlace && ShareIsOn(); i++) MoveObjectPriority(i); // see there
}

// Returns where something is that needs total steps from start to end, and has already made time steps.

static POINT MoveWay(POINT start, POINT end, int time, int total)
{
	start.x += StepWay(end.x - start.x, time, total);
	start.y += StepWay(end.y - start.y, time, total);
	return start;
}

void CDecor::MoveObjectStepLine(int i)
{
	MoveObject moveObject;
	POINT tinyPoint;
	BOOL flag = FALSE;
	BOOL bLeave = FALSE;
	RECT tinyRect = { 0, 0, 0, 0 };
	if ((m_moveObject[i].type == TYPE_ASCENSEUR ||
		m_moveObject[i].type == TYPE_ASCENSEURs ||
		m_moveObject[i].type == TYPE_ASCENSEURsi) &&
		!m_blupiSuspend &&
		!FlyIsOn() && !GravityIsTurned(-1)) // not in the original
	{
		RECT src;
		src.left = m_blupiPos.x + 20;
		src.right = m_blupiPos.x + DIMBLUPIX - 20;
		src.top = m_blupiPos.y + DIMBLUPIY - 2;
		src.bottom = m_blupiPos.y + DIMBLUPIY - 1;
		tinyRect.left = m_moveObject[i].posCurrent.x;
		tinyRect.right = m_moveObject[i].posCurrent.x + DIMOBJX;
		tinyRect.top = m_moveObject[i].posCurrent.y;
		tinyRect.bottom = m_moveObject[i].posCurrent.y + 16;
		RECT tinyRect2;
		flag = IntersectRect(&tinyRect2, &tinyRect, &src);
		tinyPoint = m_moveObject[i].posCurrent;
		if (g_bStepBegin)
		{
			if (flag) g_liftBegin = i;
		}
		else if (m_blupiVitesse.y < 0 && (m_blupiAir || m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiNage || m_blupiSurf))
		{
			// Blupi goes up: only the lift that he leaves in this step still takes him along.
			bLeave = TRUE;
			flag = (i == g_liftBegin && !m_blupiNage && !m_blupiSurf);
		}
		else if (m_blupiTimeNoAsc > 0 && m_blupiTimeNoAsc < 10)
		{
			// He falls from the edge: the lift that he was over when the step has begun still moves him.
			flag = (i == g_liftBegin);
		}
	}
	POINT posCurrent;
	if (m_blupiFocus && !m_blupiHide && m_moveObject[i].type == TYPE_BOMBEFOLLOW2 && g_bStepEnd && ShareIsFollower(i)) // one pixel per step
	{
		posCurrent = m_moveObject[i].posCurrent;
		if (posCurrent.x < m_blupiPos.x)
		{
			posCurrent.x++;
		}
		if (posCurrent.x > m_blupiPos.x)
		{
			posCurrent.x--;
		}
		if (posCurrent.y < m_blupiPos.y)
		{
			posCurrent.y++;
		}
		if (posCurrent.y > m_blupiPos.y)
		{
			posCurrent.y--;
		}
		tinyRect.left = posCurrent.x + 10;
		tinyRect.right = posCurrent.x + DIMBLUPIX - 10;
		tinyRect.top = posCurrent.y + 10;
		tinyRect.bottom = posCurrent.y + DIMBLUPIX - 10;
		if (TestPath(tinyRect, m_moveObject[i].posCurrent, &posCurrent))
		{
			m_moveObject[i].posCurrent = posCurrent;
			m_moveObject[i].posStart = posCurrent;
			m_moveObject[i].posEnd = posCurrent;
		}
		else
		{
			g_bShareMine = TRUE; // not in the original: the others only see it if they are told
			ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
			posCurrent.x -= DIMOBJX / 2 + 2;
			posCurrent.y -= DIMOBJY / 2 + 2;
			ObjectStart(posCurrent, TYPE_EXPLO2, 0, TRUE);
			PlaySound(SOUND_BOUM, posCurrent);
			g_bShareMine = FALSE;
			m_decorAction = 1;
			m_decorPhase = 0;
		}
	}
	if ((m_moveObject[i].posStart.x != m_moveObject[i].posEnd.x || m_moveObject[i].posStart.y != m_moveObject[i].posEnd.y) && !CustomIsStill(&m_moveObject[i])) // original: without CustomIsStill
	{
		// The next state begins with the next step.
		if (m_moveObject[i].step == STEP_STOPSTART && g_bStepEnd)
		{
			// original: the host of a battle tells it to the others (PK_ASCENSEURSTART). Now all have the same clock.
			if (m_moveObject[i].time < m_moveObject[i].timeStopStart)
			{
				m_moveObject[i].time ++;
			}
			else
			{
				m_moveObject[i].step = STEP_ADVANCE;
				m_moveObject[i].time = 0;
			}
		}
		else if (m_moveObject[i].step == STEP_ADVANCE)
		{
			if (m_moveObject[i].posCurrent.x != m_moveObject[i].posEnd.x || m_moveObject[i].posCurrent.y != m_moveObject[i].posEnd.y)
			{
				if (m_moveObject[i].stepAdvance != 0)
				{
					m_moveObject[i].posCurrent = MoveWay(m_moveObject[i].posStart, m_moveObject[i].posEnd, m_moveObject[i].time, m_moveObject[i].stepAdvance);
				}
				if (g_bStepEnd) m_moveObject[i].time ++;
			}
			else if (!g_bStepEnd)
			{
				// waits for the end of the step
			}
			else if (m_moveObject[i].type == TYPE_BLUP || m_moveObject[i].type == TYPE_BALLE)
			{
				m_moveObject[i].type = 0;
			}
			else if (m_moveObject[i].type == TYPE_GLU)
			{
				m_moveObject[i].posStart = m_moveObject[i].posCurrent;
				m_moveObject[i].posEnd = m_moveObject[i].posCurrent;
				m_moveObject[i].step = STEP_STOPEND;
				m_moveObject[i].time = 0;
			}
			else
			{
				m_moveObject[i].step = STEP_STOPEND;
				m_moveObject[i].time = 0;
			}
		}
		else if (m_moveObject[i].step == STEP_STOPEND && g_bStepEnd)
		{
			// original: the host of a battle tells it to the others (PK_ASCENSEUREND). Now all have the same clock.
			if (m_moveObject[i].time < SlimeGetStop(&m_moveObject[i])) // original: timeStopEnd
			{
				m_moveObject[i].time ++;
			}
			else
			{
				m_moveObject[i].step = STEP_RECEDE;
				m_moveObject[i].time = 0;
			}
		}
		else if (m_moveObject[i].step == STEP_RECEDE)
		{
			if (m_moveObject[i].posCurrent.x != m_moveObject[i].posStart.x || m_moveObject[i].posCurrent.y != m_moveObject[i].posStart.y)
			{
				if (m_moveObject[i].stepRecede != 0)
				{
					m_moveObject[i].posCurrent = MoveWay(m_moveObject[i].posEnd, m_moveObject[i].posStart, m_moveObject[i].time, m_moveObject[i].stepRecede);
				}
				if (g_bStepEnd) m_moveObject[i].time ++;
			}
			else if (g_bStepEnd)
			{
				m_moveObject[i].step = STEP_STOPSTART;
				m_moveObject[i].time = 0;
			}
		}
	}
	if (m_moveObject[i].type == TYPE_DOOR && m_moveObject[i].step == STEP_STOPEND)
	{
		m_moveObject[i].type = 0;
	}
	posCurrent = m_moveObject[i].posCurrent;
	if (m_moveObject[i].type == TYPE_ASCENSEUR ||
		m_moveObject[i].type == TYPE_ASCENSEURs ||
		m_moveObject[i].type == TYPE_ASCENSEURsi)
	{
		posCurrent.y -= DIMOBJY;
	}
	posCurrent.x = (posCurrent.x + DIMOBJX / 2) / DIMOBJX;
	posCurrent.y = (posCurrent.y + DIMOBJY / 2) / DIMOBJY;
	if (g_bStepEnd) SetMoveTraj(posCurrent);
	if (flag)
	{
		m_blupiVector.x = m_moveObject[i].posCurrent.x - tinyPoint.x;
		// Once per step he is put on the lift, for the other parts he goes with it. While he falls from its edge,
		// he comes back up a bit in every part. Otherwise he would go up and down between two steps.
		m_blupiVector.y = m_moveObject[i].posCurrent.y - tinyPoint.y; // original: always as in a whole step
		if (g_bStepBegin)
		{
			int back = tinyPoint.y - (m_blupiPos.y + DIMBLUPIY - BLUPIFLOOR);
			if (m_blupiTimeNoAsc > 0 && m_blupiTimeNoAsc < 10)
			{
				g_liftBack = back;
				back = StepPart(back);
			}
			m_blupiVector.y += back;
		}
		else if (i == g_liftBegin && m_blupiAir)
		{
			m_blupiVector.y += StepPart(g_liftBack);
		}
		if (m_moveObject[i].type == TYPE_ASCENSEURs && !CheatIsOn(CHEAT_STEADY)) // not in the original: CheatIsOn, like in the next one
		{
			m_blupiVector.x += StepPart(2);
		}
		if (m_moveObject[i].type == TYPE_ASCENSEURsi && !CheatIsOn(CHEAT_STEADY))
		{
			m_blupiVector.x -= StepPart(2);
		}
		// With 10, AscenseurVertigo has just set it: he only leaves the lift with the next step.
		if (!bLeave && (m_blupiTimeNoAsc == 0 || (m_blupiTimeNoAsc == 10 && !g_bStepBegin)))
		{
			m_blupiTransport = i;
		}
	}
}

// original: the picture nb is the first one again. With another waiting time (see BoxSetValue), it would turn again and again.
// Then it looks as on its way (pWay), or it stands still.

static int TurnIcon(const int* pTurn, int nb, const int* pWay, int nbWay, int time)
{
	if (time < nb) return pTurn[max(time, 0)];
	return (pWay == NULL) ? pTurn[nb - 1] : pWay[time % nbWay];
}

void CDecor::MoveObjectStepIcon(int i)
{
	POINT pos;
	if (m_moveObject[i].type >= TYPE_CUSTOM && m_moveObject[i].type <= TYPE_SIGNEND) CustomStepIcon(i); // not in the original, like the next ones
	int fire = FireGet(&m_moveObject[i]);
	if (fire != 0) FireStep(i);
	else if (m_moveObject[i].type == TYPE_CANNON) CannonStep(i);
	if (m_moveObject[i].type == TYPE_ASCENSEURs)
	{
		m_moveObject[i].icon = table_chenille[m_moveObject[i].phase / 1 % 6];
	}
	if (m_moveObject[i].type == TYPE_ASCENSEURsi)
	{
		m_moveObject[i].icon = table_chenillei[m_moveObject[i].phase / 1 % 6];
	}
	if (m_moveObject[i].type == TYPE_BOMBEDOWN)
	{
		m_moveObject[i].icon = 12 + m_moveObject[i].phase / 2 % 9;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BOMBEUP)
	{
		m_moveObject[i].icon = 48 + m_moveObject[i].phase / 2 % 9;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BOMBEMOVE)
	{
		m_moveObject[i].icon = 69 + m_moveObject[i].phase / 1 % 9;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BOMBEFOLLOW1)
	{
		m_moveObject[i].icon = table_follow1[m_moveObject[i].phase / 1 % 26];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BOMBEFOLLOW2)
	{
		m_moveObject[i].icon = table_follow2[m_moveObject[i].phase / 1 % 5];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (IsBombePerso(m_moveObject[i].type))
	{
		m_moveObject[i].icon = 257 + m_moveObject[i].phase / 1 % 6;
		m_moveObject[i].channel = GetPersoChannel(m_moveObject[i].type);
	}
	if (m_moveObject[i].type == TYPE_DYNAMITE)
	{
		m_moveObject[i].icon = 252;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_DYNAMITEf)
	{
		m_moveObject[i].icon = table_dynamitef[m_moveObject[i].phase / 1 % 100];
		m_moveObject[i].channel = CHELEMENT;
		// original: 0x416bc2..0x416c85, the explosions run at phases 60..79 (not 50..69)
		if (m_moveObject[i].phase == 60)
		{
			DynamiteStart(i, 0, 0);
		}
		if (m_moveObject[i].phase == 63)
		{
			DynamiteStart(i, -100, 8);
		}
		if (m_moveObject[i].phase == 65)
		{
			DynamiteStart(i, 80, 10);
		}
		if (m_moveObject[i].phase == 66)
		{
			DynamiteStart(i, -15, -100);
		}
		if (m_moveObject[i].phase == 69)
		{
			DynamiteStart(i, 20, 70);
		}
		if (m_moveObject[i].phase == 72)
		{
			DynamiteStart(i, 30, -50);
		}
		if (m_moveObject[i].phase == 74)
		{
			DynamiteStart(i, -40, 30);
		}
		if (m_moveObject[i].phase == 77)
		{
			DynamiteStart(i, -180, 10);
		}
		if (m_moveObject[i].phase == 79)
		{
			DynamiteStart(i, 200, -10);
		}
		if (m_moveObject[i].phase >= 80) // original: 0x416c85 (phase > 0x4f)
		{
			m_moveObject[i].type = 0;
		}
	}
	if (m_moveObject[i].type == TYPE_TRESOR)
	{
		int group = ChestGetGroup(&m_moveObject[i]); // not in the original
		if (m_moveObject[i].phase / 3 % 22 < 11)
		{
			m_moveObject[i].icon = m_moveObject[i].phase / 3 % 11;
		}
		else
		{
			m_moveObject[i].icon = 11 - m_moveObject[i].phase / 3 % 11;
		}
		ChestSetGroup(&m_moveObject[i], group);
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_EGG)
	{
		m_moveObject[i].icon = 21 + m_moveObject[i].phase / 4 % 8;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_GOAL)
	{
		m_moveObject[i].icon = 29 + m_moveObject[i].phase / 3 % 8;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CLE)
	{
		m_moveObject[i].icon = table_cle[m_moveObject[i].phase / 3 % 12];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CLE1)
	{
		m_moveObject[i].icon = table_cle1[m_moveObject[i].phase / 3 % 12];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CLE2)
	{
		m_moveObject[i].icon = table_cle2[m_moveObject[i].phase / 3 % 12];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CLE3)
	{
		m_moveObject[i].icon = table_cle3[m_moveObject[i].phase / 3 % 12];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type >= TYPE_CLE4 && m_moveObject[i].type <= TYPE_CLE6) // not in the original
	{
		m_moveObject[i].icon = ICON_KEYMORE + (m_moveObject[i].type - TYPE_CLE4) * 7 + table_cle1[(m_moveObject[i].phase / 3 + m_moveObject[i].type) % 12] - 209;
		m_moveObject[i].channel = CHOBJECT;
	}
	if (m_moveObject[i].type == TYPE_SKATE)
	{
		m_moveObject[i].icon = table_skate[m_moveObject[i].phase / 1 % 34];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_SHIELD)
	{
		BOOL bFirst = ShieldIsFirst(&m_moveObject[i]); // not in the original, see ICON_SHIELDFIRST
		m_moveObject[i].icon = (bFirst || HasFirstLook()) ? table_first_shield[m_moveObject[i].phase / 2 % 14] : table_shield[m_moveObject[i].phase / 2 % 16];
		if (bFirst) m_moveObject[i].icon += ICON_SHIELDFIRST - 144;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_POWER)
	{
		m_moveObject[i].icon = table_power[m_moveObject[i].phase / 2 % 8];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_INVERT)
	{
		m_moveObject[i].icon = table_invert[m_moveObject[i].phase / 2 % 20];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CHARGE)
	{
		m_moveObject[i].icon = table_charge[m_moveObject[i].phase / 2 % 6];
		m_moveObject[i].channel = CHOBJECT;
	}
	if (m_moveObject[i].type == TYPE_MAGICTRACK)
	{
		m_moveObject[i].icon = table_magictrack[m_moveObject[i].phase / 1 % 24];
		m_moveObject[i].channel = CHELEMENT;
		if (m_moveObject[i].phase >= 24)
		{
			m_moveObject[i].type = 0;
		}
	}
	if (m_moveObject[i].type == TYPE_SHIELDTRACK)
	{
		m_moveObject[i].icon = table_shieldtrack[m_moveObject[i].phase / 1 % 20];
		m_moveObject[i].channel = CHELEMENT;
		if (m_moveObject[i].phase >= 20)
		{
			m_moveObject[i].type = 0;
		}
	}
	if (m_moveObject[i].type == TYPE_TRESORTRACK)
	{
		m_moveObject[i].icon = table_tresortrack[m_moveObject[i].phase / 1 % 11];
		m_moveObject[i].channel = CHELEMENT;
		if (m_moveObject[i].phase >= 11)
		{
			m_moveObject[i].type = 0;
		}
	}
	if (m_moveObject[i].type == TYPE_HIDETRACK && m_moveObject[i].phase >= 20)
	{
		m_moveObject[i].type = 0;
	}
	if (m_moveObject[i].type == TYPE_EXPLO1)
	{
		if (m_moveObject[i].phase >= 36)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			// original: 0x416960, 12-entry table at 0x43dc80 indexed by phase / 3 % 12
			m_moveObject[i].icon = table_explo1[m_moveObject[i].phase / 3 % 12];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO2)
	{
		if (m_moveObject[i].phase >= 20)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo2[m_moveObject[i].phase % 20];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO3)
	{
		if (m_moveObject[i].phase >= 20)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo3[m_moveObject[i].phase / 1 % 20];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO4)
	{
		if (m_moveObject[i].phase >= 9)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo4[m_moveObject[i].phase / 1 % 9];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO5)
	{
		if (m_moveObject[i].phase >= 12)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo5[m_moveObject[i].phase / 1 % 12];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO6)
	{
		if (m_moveObject[i].phase >= 6)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo6[m_moveObject[i].phase / 1 % 6];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO7)
	{
		if (m_moveObject[i].phase >= 128)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo7[m_moveObject[i].phase / 1 % 128];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_EXPLO8)
	{
		if (m_moveObject[i].phase >= 5)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_explo8[m_moveObject[i].phase / 1 % 5];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_SPLOUTCH1)
	{
		if (m_moveObject[i].phase >= 10)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_sploutch1[m_moveObject[i].phase / 1 % 10];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_SPLOUTCH2)
	{
		if (m_moveObject[i].phase >= 13)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_sploutch2[m_moveObject[i].phase / 1 % 13];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_SPLOUTCH3)
	{
		if (m_moveObject[i].phase >= 18)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_sploutch3[m_moveObject[i].phase / 1 % 18];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_TENTACULE)
	{
		if (m_moveObject[i].phase >= 90)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_tentacule[m_moveObject[i].phase / 2 % 45];
			m_moveObject[i].channel = CHEXPLO;
		}
	}
	if (m_moveObject[i].type == TYPE_BRIDGE)
	{
		if (m_moveObject[i].phase == 0 && g_bStepEnd)
		{
			PlaySound(SOUND_BRIDGE1, m_moveObject[i].posStart);
		}
		if (m_moveObject[i].phase == 137)
		{
			PlaySound(SOUND_BRIDGE2, m_moveObject[i].posStart);
		}
		if (m_moveObject[i].phase >= 157)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_bridge[m_moveObject[i].phase / 1 % 157];
			m_moveObject[i].channel = CHOBJECT;
			pos.x = m_moveObject[i].posStart.x / DIMOBJX;
			pos.y = m_moveObject[i].posStart.y / DIMOBJY;
			// Not in the original: a damaged level can have one outside.
			if (m_moveObject[i].posStart.x >= 0 && pos.x < g_celX && m_moveObject[i].posStart.y >= 0 && pos.y < g_celY)
			{
				m_decor[pos.x][pos.y].icon = m_moveObject[i].icon;
			}
		}
	}
	if (m_moveObject[i].type == TYPE_POLLUTION)
	{
		if (m_moveObject[i].phase >= 16)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_pollution[m_moveObject[i].phase / 2 % 8];
			m_moveObject[i].channel = CHELEMENT;
		}
	}
	if (m_moveObject[i].type == TYPE_INVERTSTART)
	{
		if (m_moveObject[i].phase >= 16)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_invertstart[m_moveObject[i].phase / 2 % 8];
			m_moveObject[i].channel = CHELEMENT;
		}
	}
	if (m_moveObject[i].type == TYPE_INVERTSTOP)
	{
		if (m_moveObject[i].phase >= 16)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_invertstop[m_moveObject[i].phase / 2 % 8];
			m_moveObject[i].channel = CHELEMENT;
		}
	}
	if (m_moveObject[i].type == TYPE_INVERTSPIN) // original: 0x417506
	{
		if (m_moveObject[i].phase >= 50)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_invertpanel[m_moveObject[i].phase / 1 % 8];
			m_moveObject[i].channel = CHELEMENT;
		}
	}
	if (m_moveObject[i].type == TYPE_PLOUF)
	{
		if (m_moveObject[i].phase >= 14)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_plouf[m_moveObject[i].phase / 2 % 7];
			m_moveObject[i].channel = CHOBJECT;
		}
	}
	if (m_moveObject[i].type == TYPE_TIPLOUF)
	{
		if (m_moveObject[i].phase >= 6)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_tiplouf[m_moveObject[i].phase / 2 % 7];
			m_moveObject[i].channel = CHOBJECT;
		}
	}
	if (m_moveObject[i].type == TYPE_BLUP)
	{
		m_moveObject[i].icon = table_blup[m_moveObject[i].phase / 2 % 20];
		m_moveObject[i].channel = CHOBJECT;
	}
	if (m_moveObject[i].type == TYPE_BULLDOZER)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_bulldozer_turn2l, 22, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_bulldozer_turn2r, 22, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_bulldozer_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_bulldozer_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_bulldozer_turn2r, 22, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_bulldozer_turn2l, 22, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_bulldozer_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_bulldozer_left[m_moveObject[i].time % 8];
			}
		}
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_POISSON)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_poisson_turn2l, 48, table_poisson_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_poisson_turn2r, 48, table_poisson_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_poisson_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_poisson_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_poisson_turn2r, 48, table_poisson_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_poisson_turn2l, 48, table_poisson_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_poisson_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_poisson_left[m_moveObject[i].time % 8];
			}
		}
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_OISEAU)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_oiseau_turn2l, 10, table_oiseau_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_oiseau_turn2r, 10, table_oiseau_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_oiseau_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_oiseau_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_oiseau_turn2r, 10, table_oiseau_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_oiseau_turn2l, 10, table_oiseau_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_oiseau_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_oiseau_left[m_moveObject[i].time % 8];
			}
		}
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_GUEPE)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_guepe_turn2l, 5, table_guepe_left, 6, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_guepe_turn2r, 5, table_guepe_right, 6, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_guepe_left[m_moveObject[i].time % 6];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_guepe_right[m_moveObject[i].time % 6];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_guepe_turn2r, 5, table_guepe_right, 6, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_guepe_turn2l, 5, table_guepe_left, 6, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_guepe_right[m_moveObject[i].time % 6];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_guepe_left[m_moveObject[i].time % 6];
			}
		}
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CREATURE)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = table_creature_turn2[m_moveObject[i].time % 200];
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = table_creature_turn2[m_moveObject[i].time % 200];
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_creature_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_creature_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = table_creature_turn2[m_moveObject[i].time % 200];
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = table_creature_turn2[m_moveObject[i].time % 200];
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_creature_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_creature_left[m_moveObject[i].time % 8];
			}
		}
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BLUPIHELICO && fire == 0) // original: without fire, like in the next one
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_blupih_turn2l, 26, table_blupih_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_blupih_turn2r, 26, table_blupih_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_blupih_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_blupih_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_blupih_turn2r, 26, table_blupih_right, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_blupih_turn2l, 26, table_blupih_left, 8, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_blupih_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_blupih_left[m_moveObject[i].time % 8];
			}
		}
		// original: 0x417ee7, no shot in the editor; ObjectStart is called with bMulti = 1 and tested as BOOL
		if (m_phase != WM_PHASE_BUILD && (m_moveObject[i].step == STEP_STOPSTART || m_moveObject[i].step == STEP_STOPEND) && m_moveObject[i].time == 21)
		{
			pos.x = m_moveObject[i].posCurrent.x;
			pos.y = m_moveObject[i].posCurrent.y + 40;
			SlimeUse slime(SlimeGet(&m_moveObject[i])); // not in the original
			if (ObjectStart(pos, TYPE_BALLE, 55, TRUE))
			{
				PlaySound(SOUND_FIREOK, pos);
			}
		}
	}
	if (m_moveObject[i].type == TYPE_BLUPITANK && fire == 0)
	{
		if (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x)
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_blupit_turn2l, 24, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_blupit_turn2r, 24, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_blupit_left[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_blupit_right[m_moveObject[i].time % 8];
			}
		}
		else
		{
			if (m_moveObject[i].step == STEP_STOPSTART)
			{
				m_moveObject[i].icon = TurnIcon(table_blupit_turn2r, 24, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_STOPEND)
			{
				m_moveObject[i].icon = TurnIcon(table_blupit_turn2l, 24, NULL, 1, m_moveObject[i].time);
			}
			if (m_moveObject[i].step == STEP_ADVANCE)
			{
				m_moveObject[i].icon = table_blupit_right[m_moveObject[i].time % 8];
			}
			if (m_moveObject[i].step == STEP_RECEDE)
			{
				m_moveObject[i].icon = table_blupit_left[m_moveObject[i].time % 8];
			}
		}
		// original: 0x4180bf, no shot in the editor; ObjectStart is called with bMulti = 1 and tested as BOOL
		if (m_phase != WM_PHASE_BUILD && (m_moveObject[i].step == STEP_STOPSTART || m_moveObject[i].step == STEP_STOPEND) && m_moveObject[i].time == 3)
		{
			int speed;
			if ((m_moveObject[i].posStart.x < m_moveObject[i].posEnd.x && m_moveObject[i].step == STEP_STOPSTART) || (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x && m_moveObject[i].step == STEP_STOPEND))
			{
				pos.x = m_moveObject[i].posCurrent.x - 30;
				pos.y = m_moveObject[i].posCurrent.y + BLUPIOFFY;
				speed = -5;
			}
			else
			{
				pos.x = m_moveObject[i].posCurrent.x + 30;
				pos.y = m_moveObject[i].posCurrent.y + BLUPIOFFY;
				speed = 5;
			}
			SlimeUse slime(SlimeGet(&m_moveObject[i])); // not in the original
			if (ObjectStart(pos, TYPE_BALLE, speed, TRUE))
			{
				PlaySound(SOUND_FIREOK, pos);
			}
		}
		// original: 0x41815c, no shot in the editor; ObjectStart is called with bMulti = 1 and tested as BOOL
		if (m_phase != WM_PHASE_BUILD && (m_moveObject[i].step == STEP_STOPSTART || m_moveObject[i].step == STEP_STOPEND) && m_moveObject[i].time == 21)
		{
			int speed;
			if ((m_moveObject[i].posStart.x < m_moveObject[i].posEnd.x && m_moveObject[i].step == STEP_STOPSTART) || (m_moveObject[i].posStart.x > m_moveObject[i].posEnd.x && m_moveObject[i].step == STEP_STOPEND))
			{
				pos.x = m_moveObject[i].posCurrent.x + 30;
				pos.y = m_moveObject[i].posCurrent.y + BLUPIOFFY;
				speed = 5;
			}
			else
			{
				pos.x = m_moveObject[i].posCurrent.x - 30;
				pos.y = m_moveObject[i].posCurrent.y + BLUPIOFFY;
				speed = -5;
			}
			SlimeUse slime(SlimeGet(&m_moveObject[i])); // not in the original
			if (ObjectStart(pos, TYPE_BALLE, speed, TRUE))
			{
				PlaySound(SOUND_FIREOK, pos);
			}
		}
	}
	if (m_moveObject[i].type == TYPE_GLU)
	{
		m_moveObject[i].icon = table_glu[m_moveObject[i].phase / 1 % 25];
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_CLEAR)
	{
		if (m_moveObject[i].phase >= 70)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_clear[m_moveObject[i].phase / 1 % 70];
			m_moveObject[i].channel = CHELEMENT;
		}
	}
	if (m_moveObject[i].type == TYPE_ELECTRO)
	{
		if (m_moveObject[i].phase >= 90)
		{
			m_moveObject[i].type = 0;
		}
		else
		{
			m_moveObject[i].icon = table_electro[m_moveObject[i].phase / 1 % 90];
			if (m_moveObject[i].phase < 30)
			{
				m_moveObject[i].channel = CHBLUPI2;
			}
			else
			{
				m_moveObject[i].channel = CHELEMENT;
			}
		}
	}
	if (m_moveObject[i].type == TYPE_HELICO)
	{
		m_moveObject[i].icon = 68;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_OVER)
	{
		m_moveObject[i].icon = 208;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_JEEP)
	{
		m_moveObject[i].icon = 89;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_TANK)
	{
		m_moveObject[i].icon = 167;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BALLE)
	{
		m_moveObject[i].icon = 176;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_BULLET)
	{
		m_moveObject[i].icon = 177;
		m_moveObject[i].channel = CHELEMENT;
	}
	if (m_moveObject[i].type == TYPE_DRINK)
	{
		m_moveObject[i].icon = 178;
		m_moveObject[i].channel = CHELEMENT;
	}
	// An object that is made before the end of a step still has the phase 0 at its end.
	if (g_bStepEnd) m_moveObject[i].phase ++;
	if (m_moveObject[i].phase > 32700)
	{
		m_moveObject[i].phase = 0;
	}
}

void CDecor::DynamiteStart(int i, int dx, int dy)
{
	POINT posStart = m_moveObject[i].posStart;
	posStart.x -= 34;
	posStart.y -= 34;
	posStart.x += dx;
	posStart.y -= dy;
	ObjectStart(posStart, TYPE_EXPLO1, 0, TRUE); // original: 0x4183f7 pushes bMulti = 1
	if (dx == 0 && dy == 0)
	{
		PlaySound(SOUND_BOUM, posStart);
		if (ShareIsNear(posStart)) // not in the original
		{
			m_decorAction = 1;
			m_decorPhase = 0;
		}
	}
	RECT src;
	src.left = posStart.x;
	src.right = posStart.x + DIMOBJX * 2;
	src.top = posStart.y;
	src.bottom = posStart.y + DIMOBJY * 2;
	POINT tinyPoint;
	tinyPoint.y = posStart.y / DIMOBJY;
	for (int j = 0; j < 2; j++)
	{
		tinyPoint.x = posStart.x / DIMOBJX;
		for (int k = 0; k < 2; k++)
		{
			if (tinyPoint.x >= 0 && tinyPoint.x < g_celX && tinyPoint.y >= 0 && tinyPoint.y < g_celY)
			{
				int icon = m_decor[tinyPoint.x][tinyPoint.y].icon;
				if (icon == 378 || icon == 379 || icon == 404 || icon == 410)
				{
					POINT pos;
					pos.x = tinyPoint.x * DIMOBJX;
					pos.y = tinyPoint.y * DIMOBJY;
					ModifDecor(pos, -1);
				}
			}
			tinyPoint.x++;
		}
		tinyPoint.y++;
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_BOMBEDOWN ||
			m_moveObject[i].type == TYPE_BOMBEUP ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW1 ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW2 ||
			m_moveObject[i].type == TYPE_BULLDOZER ||
			m_moveObject[i].type == TYPE_EGG ||
			m_moveObject[i].type == TYPE_CAISSE ||
			m_moveObject[i].type == TYPE_HELICO ||
			m_moveObject[i].type == TYPE_BOMBEMOVE ||
			m_moveObject[i].type == TYPE_POISSON ||
			m_moveObject[i].type == TYPE_TOMATES ||
			m_moveObject[i].type == TYPE_JEEP ||
			m_moveObject[i].type == TYPE_OISEAU ||
			m_moveObject[i].type == TYPE_SKATE ||
			m_moveObject[i].type == TYPE_SHIELD ||
			m_moveObject[i].type == TYPE_POWER ||
			m_moveObject[i].type == TYPE_TANK ||
			m_moveObject[i].type == TYPE_DRINK ||
			m_moveObject[i].type == TYPE_BLUPIHELICO ||
			m_moveObject[i].type == TYPE_BLUPITANK ||
			m_moveObject[i].type == TYPE_GLU ||
			m_moveObject[i].type == TYPE_INVERT ||
			m_moveObject[i].type == TYPE_GUEPE ||
			m_moveObject[i].type == TYPE_OVER ||
			(m_moveObject[i].type == TYPE_BRIDGE && !ShareIsOn()) || // with others, it would not have fallen equally far for all
			m_moveObject[i].type == TYPE_CREATURE ||
			m_moveObject[i].type == TYPE_BOMBELEFT || // not in the original, like the next ones
			m_moveObject[i].type == TYPE_BOMBERIGHT ||
			m_moveObject[i].type == TYPE_SAWMOVE ||
			NestIs(m_moveObject[i].type) ||
			m_moveObject[i].type == TYPE_CANNON ||
			IsBombePerso(m_moveObject[i].type))
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x;
			src2.right = m_moveObject[i].posCurrent.x + 60;
			src2.top = m_moveObject[i].posCurrent.y;
			src2.bottom = m_moveObject[i].posCurrent.y + 60; // original: 0x41861d (+0x3c)
			RECT tinyRect = { 0, 0, 0, 0 };
			if (SwarmIs(&m_moveObject[i]) || (!g_bLoopMine && ShareIsFromNest(i))) continue; // the player with the dynamite tells which birds are gone
			if (IntersectRect(&tinyRect, &src2, &src) && !ShareIsEndless(i))
			{
				if (m_moveObject[i].type == TYPE_CAISSE)
				{
					SearchLinkCaisse(i, TRUE);
					for (int L = 0; L < m_nbLinkCaisse; L++)
					{
						int channel = m_moveObject[m_linkCaisse[L]].channel;
						int icon2 = m_moveObject[m_linkCaisse[L]].icon;
						POINT posCurrent = m_moveObject[m_linkCaisse[L]].posCurrent;
						m_moveObject[m_linkCaisse[L]].type = 0;
					}
					ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
					UpdateCaisse();
				}
				else
				{
					ObjectDelete(m_moveObject[i].posCurrent, m_moveObject[i].type);
				}
			}
		}
	}
	// original: 0x4186bd..0x4186d3 tests m_blupiFocus, m_blupiShield and m_bSuperBlupi only (not m_blupiHide)
	if (m_blupiFocus && !m_blupiShield && !m_bSuperBlupi && m_blupiPos.x > posStart.x - 30 && m_blupiPos.x < posStart.x + 30 + DIMOBJX && m_blupiPos.y > posStart.y - 30 && m_blupiPos.y < posStart.y + 30 + DIMOBJY)
	{
		BlupiDead(ACTION_CLEAR1, -1);
		RecordDied(STAT_DIEDBOMB);
		m_blupiAir = TRUE;
	}

}

int CDecor::AscenseurDetect(RECT rect, POINT oldpos, POINT newpos)
{
	if (m_blupiTimeNoAsc != 0 || GravityLocal() != GRAVITY_NONE) // original: without GravityLocal
	{
		return -1;
	}
	int dy = abs(newpos.y - oldpos.y);
	int dirY = newpos.y < oldpos.y ? -1 : 1;

	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_ASCENSEUR ||
			m_moveObject[i].type == TYPE_ASCENSEURs ||
			m_moveObject[i].type == TYPE_ASCENSEURsi)
		{
			RECT src;
			src.left = m_moveObject[i].posCurrent.x;
			src.right = m_moveObject[i].posCurrent.x + DIMOBJX;
			src.top = m_moveObject[i].posCurrent.y;
			src.bottom = m_moveObject[i].posCurrent.y + 16;
			if (dy < (DIMBLUPIY / 2))
			{
				RECT dest = { 0, 0, 0, 0 };
				if (IntersectRect(&dest, &src, &rect))
				{
					return i;
				}
			}
			else
			{
				RECT src2 = rect;
				src2.top -= dy / (DIMBLUPIY / 2) * (DIMBLUPIY / 2) * dirY;
				src2.bottom -= dy / (DIMBLUPIY / 2) * (DIMBLUPIY / 2) * dirY;
				for (int j = 0; j <= dy / (DIMBLUPIY / 2); j++)
				{
					RECT dest = { 0, 0, 0, 0 };
					if (IntersectRect(&dest, &src, &src2))
					{
						return i;
					}
					src2.top += dirY * (DIMBLUPIY / 2);
					src2.bottom += dirY * (DIMBLUPIY / 2); // original: 0x418730, top and bottom both step by +/-30
				}
			}

		}
	}
	return -1;
}

void CDecor::AscenseurVertigo(int i, BOOL* pbVertigoLeft, BOOL* pbVertigoRight)
{
	*pbVertigoLeft = FALSE;
	
	*pbVertigoRight = FALSE;
	int left, right; // not in the original: it can be the head of another player
	LiftGetEdges(i, &left, &right);
	if (m_blupiPos.x + 20 + 4 < left)
	{
		*pbVertigoLeft = TRUE;
	}
	if (m_blupiPos.x + DIMBLUPIX - 20 - 4 > right)
	{
		*pbVertigoRight = TRUE;
	}
	if (AscenseurShift(i))
	{
		if (*pbVertigoLeft)
		{
			*pbVertigoLeft = FALSE;
			*pbVertigoRight = TRUE;
			m_blupiTimeNoAsc = 10;
			return;
		}
		if (*pbVertigoRight)
		{
			*pbVertigoRight = FALSE;
			*pbVertigoLeft = TRUE;
			m_blupiTimeNoAsc = 10;
		}
	}
}

BOOL CDecor::AscenseurShift(int i)
{
	if (i >= HEADFIRST || CheatIsOn(CHEAT_STEADY)) return FALSE; // not in the original
	return i != -1 && m_moveObject[i].icon >= 311 && m_moveObject[i].icon <= 316;
}

void CDecor::AscenseurSynchro(int i)
{
	for (i = 0; i < g_nbPlace; i++)
	{
		m_moveObject[i].posCurrent = m_moveObject[i].posStart;
		m_moveObject[i].step = STEP_STOPSTART;
		m_moveObject[i].time = 0;
		m_moveObject[i].phase = 0;
	}
}

void CDecor::UpdateCaisse()
{
	m_nbRankCaisse = 0;
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_CAISSE)
		{
			m_rankCaisse[m_nbRankCaisse++] = i;
		}
	}
}

BOOL CDecor::TestPushCaisse(int i, POINT pos, BOOL bPop)
{
	POINT move;
	int j;

	move.x = pos.x - m_moveObject[i].posCurrent.x;
	move.y = 0;
	SearchLinkCaisse(i, bPop);
	int y = m_moveObject[i].posCurrent.y;
	for (j = 0; j < m_nbLinkCaisse; j++)
	{
		i = m_linkCaisse[j];
		if (!TestPushOneCaisse(i, move, y))
		{
			return FALSE;
		}
	}
	if (!ShareCanPush(move.x)) return FALSE; // not in the original
	SharePush(move.x);
	for (j = 0; j < m_nbLinkCaisse; j++)
	{
		i = m_linkCaisse[j];
		int num = i;
		m_moveObject[num].posCurrent.x = m_moveObject[num].posCurrent.x + move.x;
		m_moveObject[num].posStart.x = m_moveObject[num].posStart.x + move.x;
		int num2 = i;
		m_moveObject[num].posEnd.x = m_moveObject[num].posEnd.x + move.x;
	}
	return TRUE;
}

BOOL CDecor::TestPushOneCaisse(int i, POINT move, int b)
{
	int num;
	RECT rect;
	num = m_moveObject[i].posCurrent.x + move.x;
	rect.left = num;
	rect.right = num + DIMOBJX;
	rect.top = m_moveObject[i].posCurrent.y;
	rect.bottom = m_moveObject[i].posCurrent.y + DIMOBJY;
	if (DecorDetect(rect, FALSE))
	{
		return FALSE;
	}
	if (m_moveObject[i].posCurrent.y != b)
	{
		return TRUE;
	}
	rect.left = num;
	rect.right = num + 20;
	rect.top = m_moveObject[i].posCurrent.y + DIMOBJY;
	rect.bottom = m_moveObject[i].posCurrent.y + DIMOBJY + 2;
	if (!DecorDetect(rect))
	{
		return FALSE;
	}
	rect.left = num + DIMOBJX - 20;
	rect.right = num + DIMOBJX;
	rect.top = m_moveObject[i].posCurrent.y + DIMOBJY;
	rect.bottom = m_moveObject[i].posCurrent.y + DIMOBJY + 2;
	return DecorDetect(rect);
}

void CDecor::SearchLinkCaisse(int rank, BOOL bPop)
{
	m_nbLinkCaisse = 0;
	AddLinkCaisse(rank);
	POINT posCurrent = m_moveObject[rank].posCurrent;

	BOOL flag;
	do
	{
		flag = FALSE;
		for (int i = 0; i < m_nbLinkCaisse; i++)
		{
			int num = m_linkCaisse[i];
			if (m_moveObject[num].posCurrent.y <=
				posCurrent.y && (!bPop || (m_moveObject
					[num].posCurrent.x >= posCurrent.x - DIMOBJX / 2 &&
					m_moveObject[num].posCurrent.x <=
					posCurrent.x + DIMOBJX / 2)))
			{
				RECT src;
				src.left = m_moveObject[num].posCurrent.x - 1;
				src.top = m_moveObject[num].posCurrent.y - 1;
				src.right = src.left + DIMOBJX + 1;
				src.bottom = src.top + DIMOBJY + 1;
				for (int j = 0; j < m_nbRankCaisse; j++)
				{
					int num2 = m_rankCaisse[j];
					if (num2 != num && m_moveObject[num2].posCurrent.y <= posCurrent.y && (!bPop || (m_moveObject[num2].posCurrent.x >= posCurrent.x - 32 && m_moveObject[num2].posCurrent.x <= posCurrent.x + 32)))
					{
						RECT src2;
						src2.left = m_moveObject[num2].posCurrent.x - 1;
						src2.top = m_moveObject[num2].posCurrent.y - 1;
						src2.right = src2.left + DIMOBJX + 1;
						src2.bottom = src2.top + DIMOBJY + 1;
						RECT tinyRect = { 0,0,0,0 };
						if (IntersectRect(&tinyRect, &src2, &src) && AddLinkCaisse(num2))
						{
							flag = TRUE;
						}
					}
				}
			}
		}
	} while (flag);
}

BOOL CDecor::AddLinkCaisse(int rank)
{
	for (int i = 0; i < m_nbLinkCaisse; i++)
	{
		if (m_linkCaisse[i] == rank)
		{
			return FALSE;
		}
	}
	m_linkCaisse[m_nbLinkCaisse] = rank;
	m_nbLinkCaisse++;
	return TRUE;
}

int CDecor::CaisseInFront()
{
	POINT tinyPoint;
	if (GravityIsWall()) return -1; // not in the original
	if (m_blupiDir == DIR_LEFT)
	{
		tinyPoint.x = m_blupiPos.x + 16 - DIMOBJX / 2;
		tinyPoint.y = m_blupiPos.y;
	}
	else
	{
		tinyPoint.x = m_blupiPos.x + DIMBLUPIX - 16 + DIMOBJX / 2;
		tinyPoint.y = m_blupiPos.y;
	}
	for (int i = 0; i < m_nbRankCaisse; i++)
	{
		int num = m_rankCaisse[i];
		if (ShareIsGhost(num)) continue; // not in the original
		if (tinyPoint.x > m_moveObject[num].posCurrent.x &&
			tinyPoint.x < m_moveObject[num].posCurrent.x + DIMOBJX &&
			tinyPoint.y > m_moveObject[num].posCurrent.y &&
			tinyPoint.y < m_moveObject[num].posCurrent.y + DIMOBJY)
		{
			return num;
		}
	}
	return -1;
}

int CDecor::CaisseGetMove(int max)
{
	int help = ShareGetHelp(&max); // not in the original: the others who push or pull it too
	max -= (m_nbLinkCaisse - 1) / 2 / (help + 1);
	if (max < 1)
	{
		max = 1;
	}
	if (m_blupiPower)
	{
		max *= 2;
	}
	max = ShareGetFast(max, help);
	if (m_blupiPhase < 20)
	{
		max = max * m_blupiPhase / 20;
		if (max == 0)
		{
			max++;
		}
	}
	return max;
}

int CDecor::MockeryDetect(POINT pos)
{
	if (m_blupiTimeMockery > 0)
	{
		return 0;
	}
	if (m_blupiAir && GravityIsHigh()) return 0; // not in the original: nothing below him is a danger
	if (m_blupiAir)
	{
		POINT tinyPoint;
		tinyPoint.x = pos.x + 30;
		tinyPoint.y = pos.y + 30 + DIMOBJY;
		// original: 0x418ed0 tests two cells below Blupi (y + 94 and y + 158)
		for (int j = 0; j < 2; j++)
		{
			if (tinyPoint.x >= 0 && tinyPoint.x < DIMOBJX*g_celX && tinyPoint.y >= 0 && tinyPoint.y < DIMOBJY*g_celY)
			{
				int icon = m_decor[tinyPoint.x / DIMOBJX][tinyPoint.y / DIMOBJY].icon;
				if (icon == 68 || icon == CEL_LAVAFIRST || icon == ICON_FIELD || icon == 317)
				{
					return ACTION_MOCKERYi;
				}
			}
			tinyPoint.y += DIMOBJY;
		}
	}
	RECT src;
	src.left = pos.x;
	src.right = pos.x + DIMBLUPIX;
	src.top = pos.y + 11;
	src.bottom = pos.y + DIMBLUPIY;
	if (m_blupiAir)
	{
		src.bottom += 90;
	}
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_BOMBEDOWN ||
			m_moveObject[i].type == TYPE_BOMBEMOVE ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW1 ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW2 ||
			m_moveObject[i].type == TYPE_BULLDOZER ||
			m_moveObject[i].type == TYPE_OISEAU ||
			m_moveObject[i].type == TYPE_GUEPE ||
			m_moveObject[i].type == TYPE_CREATURE ||
			m_moveObject[i].type == TYPE_BALLE ||
			m_moveObject[i].type == TYPE_BLUPIHELICO ||
			m_moveObject[i].type == TYPE_BLUPITANK)
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x;
			src2.right = m_moveObject[i].posCurrent.x + DIMBLUPIX;
			src2.top = m_moveObject[i].posCurrent.y + 36;
			src2.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY;
			RECT tinyRect = { 0,0,0,0 };
			if (IntersectRect(&tinyRect, &src2, &src))
			{
				if (m_moveObject[i].type == TYPE_CREATURE)
				{
					return ACTION_MOCKERYp;
				}
				if (m_blupiDir == DIR_RIGHT)
				{
					if (pos.x >= src2.left)
					{
						return ACTION_MOCKERYi;
					}
					if (m_moveObject[i].type == TYPE_BOMBEDOWN)
					{
						return 0;
					}
					return ACTION_MOCKERY;
				}
				else
				{
					if (pos.x < src2.left)
					{
						return ACTION_MOCKERYi;
					}
					if (m_moveObject[i].type == TYPE_BOMBEDOWN)
					{
						return 0;
					}
					return ACTION_MOCKERY;
				}
			}
		}
	}
	return 0;
}

BOOL CDecor::BlupiElectro(POINT pos)
{
	if (m_phase == WM_PHASE_BUILD) return FALSE;
	if (!m_blupiCloud) return FALSE;

	RECT src;
	src.left = pos.x + 16;
	src.right = pos.x + DIMBLUPIX - 16;
	src.top = pos.y + 11;
	src.bottom = pos.y + DIMBLUPIY - 2;
	RECT src2;
	src2.left = m_blupiPos.x - 16 - 40;
	src2.right = m_blupiPos.x + DIMBLUPIX + 16 + 40;
	src2.top = m_blupiPos.y + 11 - 40;
	src2.bottom = m_blupiPos.y + DIMBLUPIY - 2 + 40;
	RECT tinyRect = { 0,0,0,0 };
	return IntersectRect(&tinyRect, &src, &src2);
}

void CDecor::MoveObjectFollow(POINT pos)
{
	if (m_blupiHide || !g_bStepEnd) return;

	RECT src = BlupiRect(pos);
	src.left = pos.x + 16;
	src.right = pos.x + DIMBLUPIX - 16;
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_BOMBEFOLLOW1)
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x - 100;
			src2.right = m_moveObject[i].posCurrent.x + DIMBLUPIX + 100;
			src2.top = m_moveObject[i].posCurrent.y - 100;
			src2.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY + 100;
			RECT tinyRect = { 0, 0, 0, 0 };
			if (IntersectRect(&tinyRect, &src2, &src) && ShareWake(i))
			{
				m_moveObject[i].type = TYPE_BOMBEFOLLOW2;
				PlaySound(SOUND_FOLLOW, m_moveObject[i].posCurrent);
			}
		}
	}
}

int CDecor::MoveObjectDetect(POINT pos, BOOL* pbNear)
{
	RECT src = BlupiRect(pos);
	src.left = pos.x + 16;
	src.right = pos.x + DIMBLUPIX - 16;
	if (GravityLocal() != GRAVITY_NONE) return *pbNear = FALSE, -1; // not in the original, like the next one. It is asked later
	if (GravityIsWall()) GravityBody(&src, pos);
	RECT src2;
	src2.left = src.left - 20;
	src2.right = src.right + 20;
	src2.top = src.top - 40;
	src2.bottom = src.bottom + 30;

	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0 &&
			m_moveObject[i].type != TYPE_MAGICTRACK &&
			m_moveObject[i].type != TYPE_SHIELDTRACK &&
			m_moveObject[i].type != TYPE_TRESORTRACK &&
			m_moveObject[i].type != TYPE_HIDETRACK &&
			m_moveObject[i].type != TYPE_GLU &&
			m_moveObject[i].type != TYPE_CLEAR &&
			m_moveObject[i].type != TYPE_ELECTRO &&
			!CustomIsBehind(m_moveObject[i].type) && // not in the original
			((m_blupiAction != ACTION_PUSH && m_blupiAction != ACTION_POP) ||
			m_moveObject[i].type != TYPE_CAISSE)) // original: 0x41934c..0x419360 (type 12, inside the && chain)
		{
			if (ShareIsGhost(i) || (m_moveObject[i].type == TYPE_BALLE && ShareIsForeign(i) && !m_bMulti)) continue; // not in the original
			if (ShareIsEndless(i) && (IsBlupiVehicle() || ShareIsJustOut(i))) continue; // it is still there after he has taken it
			if (GravityIsHigh() && !GravityIsUp() && m_moveObject[i].type == TYPE_CAISSE) continue;
			if (GravityIsHigh() && (GravityIsVehicle(m_moveObject[i].type) || (m_moveObject[i].type == TYPE_BOMBEDOWN && m_blupiAction == ACTION_DOWN))) continue; // it is on the ground, and he is above it
			// original: 0x419366..0x4193bb, skip these types while they sit at m_blupiPosHelico
			if ((m_moveObject[i].type == TYPE_HELICO ||
				m_moveObject[i].type == TYPE_OVER ||
				m_moveObject[i].type == TYPE_JEEP ||
				m_moveObject[i].type == TYPE_SKATE ||
				m_moveObject[i].type == TYPE_TANK ||
				(m_moveObject[i].type == TYPE_BOMBEUP && !HasFirstRules()) ||
				m_moveObject[i].type == TYPE_BOMBEFOLLOW1 ||
				m_moveObject[i].type == TYPE_BOMBEFOLLOW2 ||
				(m_moveObject[i].type == TYPE_BOMBEMOVE && !HasFirstRules())) &&
				m_moveObject[i].posCurrent.x == m_blupiPosHelico.x &&
				m_moveObject[i].posCurrent.y <= m_blupiPosHelico.y &&
				m_moveObject[i].posCurrent.y >= m_blupiPosHelico.y - 2)
			{
				continue;
			}
			RECT src3;
			src3.left = m_moveObject[i].posCurrent.x + 16;
			src3.right = m_moveObject[i].posCurrent.x + DIMBLUPIX - 16;
			src3.top = m_moveObject[i].posCurrent.y + 36;
			src3.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY;
			if (m_moveObject[i].type == TYPE_BOMBEUP)
			{
				if (m_blupiAction == ACTION_DOWN && !GravityIsHigh()) // not in the original: GravityIsHigh. See below
				{
					continue;
				}
				src3.top = m_moveObject[i].posCurrent.y;
				src3.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY - 36; // original: 0x4193f2 (+0x18)
			}
			if (m_moveObject[i].type == TYPE_CAISSE)
			{
				src3.left = m_moveObject[i].posCurrent.x - 16;
				src3.right = m_moveObject[i].posCurrent.x + DIMOBJX + 16;
				src3.top = m_moveObject[i].posCurrent.y;
				src3.bottom = m_moveObject[i].posCurrent.y + DIMOBJY;
				if (m_blupiDir == DIR_LEFT)
				{
					src3.left += 20;
				}
				else
				{
					src3.right -= 20;
				}
			}
			if (m_moveObject[i].type == TYPE_POISSON ||
				m_moveObject[i].type == TYPE_OISEAU ||
				m_moveObject[i].type == TYPE_GUEPE ||
				m_moveObject[i].type == TYPE_CREATURE)
			{
				src3.top = m_moveObject[i].posCurrent.y + 16;
				src3.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY - 16;
			}
			if (SubIs(&m_moveObject[i])) src3.top = m_moveObject[i].posCurrent.y + 16; // not in the original: also for who swims at the surface
			if (m_moveObject[i].type == TYPE_BALLE)
			{
				src3.left = m_moveObject[i].posCurrent.x + 24;
				src3.right = m_moveObject[i].posCurrent.x + 40; // original: 0x419462 (+0x28)
				src3.top = m_moveObject[i].posCurrent.y + 10;
				src3.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY - 32;
			}
			if (m_moveObject[i].type == TYPE_BOMBELEFT || m_moveObject[i].type == TYPE_BOMBERIGHT) src3 = WallBombGetRect(&m_moveObject[i]); // not in the original
			RECT rect = { 0, 0, 0, 0 };
			if (IntersectRect(&rect, &src3, &src))
			{
				*pbNear = TRUE;
				return i;
			}
			if (m_moveObject[i].type == TYPE_BOMBEDOWN && IntersectRect(&rect, &src3, &src2))
			{
				*pbNear = FALSE;
				return i;
			}
		}
	}
	*pbNear = FALSE;
	return -1;
}

int CDecor::MoveAscenseurDetect(POINT pos, int height)
{
	if (m_blupiTimeNoAsc != 0)
	{
		return -1;
	}
	RECT src;
	src.left = pos.x + 12;
	src.right = pos.x + DIMBLUPIX - 12;
	src.top = pos.y + DIMBLUPIY - 2;
	src.bottom = pos.y + DIMBLUPIY + height - 1;
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_ASCENSEUR || m_moveObject[i].type == TYPE_ASCENSEURs || m_moveObject[i].type == TYPE_ASCENSEURsi)
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x;
			src2.right = m_moveObject[i].posCurrent.x + DIMOBJX;
			src2.top = m_moveObject[i].posCurrent.y;
			src2.bottom = m_moveObject[i].posCurrent.y + 16;
			RECT tinyRect = { 0, 0, 0, 0 };
			if (IntersectRect(&tinyRect, &src2, &src))
			{
				return i;
			}
		}
	}
	return -1;
}

int CDecor::MoveChargeDetect(POINT pos)
{
	if (GravityLocal() != GRAVITY_NONE) return -1; // not in the original
	RECT src;
	src.left = pos.x + 16;
	src.right = pos.x + DIMBLUPIX - 16;
	src.top = pos.y + 11;
	src.bottom = pos.y + DIMBLUPIY - 2;
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_CHARGE)
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x - 10;
			src2.right = m_moveObject[i].posCurrent.x + DIMBLUPIX + 10;
			src2.top = m_moveObject[i].posCurrent.y + 36;
			src2.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY;
			RECT tinyRect = { 0, 0, 0, 0 };
			if (IntersectRect(&tinyRect, &src2, &src))
			{
				return i;
			}
		}
	}
	return -1;
}

int CDecor::MovePersoDetect(POINT pos)
{
	RECT src;
	if (m_phase == WM_PHASE_BUILD) return -1;
	src.left = pos.x + 16;
	src.right = pos.x + DIMBLUPIX - 16;
	src.top = pos.y + 11;
	src.bottom = pos.y + DIMBLUPIY - 2;
	if (g_nbPerso == -1) // not in the original
	{
		g_nbPerso = 0;
		for (int i = 0; i < g_nbPlace; i++)
		{
			if (IsBombePerso(m_moveObject[i].type)) g_perso[g_nbPerso++] = i;
		}
	}
	for (int k = 0; k < g_nbPerso; k++) // original: all objects
	{
		int i = g_perso[k];
		if (IsBombePerso(m_moveObject[i].type)) // it can be gone by now
		{
			RECT src2;
			src2.left = m_moveObject[i].posCurrent.x + 16;
			src2.right = m_moveObject[i].posCurrent.x + DIMBLUPIX - 16;
			src2.top = m_moveObject[i].posCurrent.y + 36;
			src2.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY;
			RECT tinyRect = { 0, 0, 0, 0 };
			if (IntersectRect(&tinyRect, &src2, &src))
			{
				return i;
			}
		}
	}
	return -1;
}

int CDecor::MoveBalleDetect(POINT pos)
{
	RECT rcSrc1, rcSrc2;
	tagRECT rcDst;
	int i;
	if (m_phase == WM_PHASE_BUILD)
		return -1;
	rcSrc2.right = pos.x + DIMBLUPIX - 16;
	rcSrc2.left = pos.x + 20;
	rcSrc2.top = pos.y + 10;
	rcSrc2.bottom = pos.y + 28;
	if (g_bLoop && !g_bTarget) // not in the original
	{
		for (i = 0; i < g_nbPlace; i++) TargetSet(i, &m_moveObject[i]);
		g_bTarget = TRUE;
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (g_bTarget) // only those that are near enough for what comes now
		{
			i = TargetFind(i, POINT(rcSrc2.left - DIMBLUPIX + 16, rcSrc2.top - DIMBLUPIY + 10), POINT(rcSrc2.right - 16, rcSrc2.bottom - 16));
			if (i == -1) return -1;
		}
		if (m_moveObject[i].type == TYPE_BULLDOZER ||
			m_moveObject[i].type == TYPE_POISSON ||
			m_moveObject[i].type == TYPE_OISEAU ||
			m_moveObject[i].type == TYPE_GUEPE ||
			m_moveObject[i].type == TYPE_BLUPIHELICO ||
			m_moveObject[i].type == TYPE_BLUPITANK ||
			NestIs(m_moveObject[i].type)) // not in the original
		{
			rcSrc1.right = m_moveObject[i].posCurrent.x + DIMBLUPIX - 16;
			rcSrc1.left = m_moveObject[i].posCurrent.x + 16;
			rcSrc1.bottom = m_moveObject[i].posCurrent.y + DIMBLUPIY - 10;
			rcSrc1.top = m_moveObject[i].posCurrent.y + 16;
			rcDst = RECT( 0, 0, 0, 0 );
			if (IntersectRect(&rcDst, &rcSrc1, &rcSrc2))
				return i;
		}
	}
	return -1;
}

int CDecor::MoveObjectDelete(POINT cel)
{
	int result = -1;
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0)
		{
			// original: the cell of the left upper corner. That is the same if it is not between two cells
			POINT start = ObjectGetCel(m_moveObject[i].posStart), end = ObjectGetCel(m_moveObject[i].posEnd);
			if (cel.x == start.x && cel.y == start.y)
			{
				result = m_moveObject[i].type;
				m_moveObject[i].type = 0;
			}
			else if (cel.x == end.x && cel.y == end.y)
			{
				result = m_moveObject[i].type;
				m_moveObject[i].type = 0;
			}
		}
	}
	return result;
}

int CDecor::MoveObjectFree()
{
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == 0)
		{
			ShareFree(i); // not in the original
			ZeroMemory(&m_moveObject[i], sizeof(MoveObject));
			return i;
		}
	}
	if (m_phase == WM_PHASE_BUILD) // not in the original
	{
		int rank = g_nbPlace;
		if (MorePlaces()) return rank;
		g_build.bFull = TRUE; // the editor says it
	}
	return -1;
}

int CDecor::SortGetType(int type)
{
	if (type == TYPE_BOMBEDOWN ||
		type == TYPE_BOMBEUP ||
		type == TYPE_BOMBELEFT || // not in the original, like the next one
		type == TYPE_BOMBERIGHT ||
		type == TYPE_BOMBEFOLLOW1 ||
		type == TYPE_BOMBEFOLLOW2)
	{
		return 1;
	}
	if (type == TYPE_CAISSE)
	{
		return 2;
	}
	return 3;
}

void CDecor::MoveObjectSort()
{
	MoveObject dst;
	int i;
	int num = 0;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0)
		{
			MoveObjectCopy(&m_moveObject[num++], &m_moveObject[i]);
		}
	}
	for (i = num; i < g_nbPlace; i++)
	{
		m_moveObject[i].type = 0;
	}
	if (num <= 1)
	{
		return;
	}
	if (num > OLDOBJECT) // not in the original: the same order, but much faster
	{
		static MoveObject sorted[MAXMOVEOBJECT];
		int to = 0;
		for (int type = 1; type <= 3; type++)
		{
			for (i = 0; i < num; i++)
			{
				if (SortGetType(m_moveObject[i].type) == type) sorted[to++] = m_moveObject[i];
			}
		}
		memcpy(m_moveObject, sorted, num * sizeof(MoveObject));
		return;
	}
	BOOL flag;
	do
	{
		flag = FALSE;
		for (i = 0; i < num - 1; i++)
		{
			if (SortGetType(m_moveObject[i].type) > SortGetType(m_moveObject[i + 1].type))
			{
				MoveObjectCopy(&dst, &m_moveObject[i]);
				MoveObjectCopy(&m_moveObject[i], &m_moveObject[i + 1]);
				MoveObjectCopy(&m_moveObject[i + 1], &dst);
				flag = TRUE;
			}
		}
	} while (flag);
	// original: 0x4199f2 returns here (no UpdateCaisse call, m_nbLinkCaisse not reset)
}

void CDecor::MoveObjectPriority(int rank)
{
	MoveObject tempMob;
	int i;
	// Not in the original: an enemy shoots while the objects are moved. The one that changes its place would move twice in this
	// step, and only for those who have as many bullets as this player. With others, it is done after it.
	if (g_bLoop && ShareIsOn()) return;
	if (rank != 0 && m_moveObject[rank].type == TYPE_BALLE) // original: 0x419a00, bullets go before the first other object
	{
		for (i = 0; i < g_nbPlace; i++)
		{
			if (m_moveObject[i].type != TYPE_BALLE) break;
		}
		if (i == g_nbPlace) return;
		if (i <= rank)
		{
			MoveObjectCopy(&tempMob, &m_moveObject[rank]);
			MoveObjectCopy(&m_moveObject[rank], &m_moveObject[i]);
			MoveObjectCopy(&m_moveObject[i], &tempMob);
			ShareSwap(rank, i); // not in the original
			if (m_moveObject[rank].type == TYPE_CAISSE || m_moveObject[i].type == TYPE_CAISSE)
			{
				UpdateCaisse();
			}
		}
	}
}

int CDecor::MoveObjectSearch(POINT pos, int type)
{
	for (int i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0 && (type == -1 ||
			m_moveObject[i].type == type))
		{
			if (m_moveObject[i].type == TYPE_BALLE &&
				m_moveObject[i].posStart.x != m_moveObject[i].posEnd.x)
			{
				if (m_moveObject[i].posCurrent.x >= pos.x - 100 &&
					m_moveObject[i].posCurrent.x <= pos.x + 100 &&
					m_moveObject[i].posCurrent.y == pos.y)
				{
					return i;
				}
			}
			else if (m_moveObject[i].type == TYPE_BALLE &&
				m_moveObject[i].posStart.y != m_moveObject[i].posEnd.y)
			{
				if (m_moveObject[i].posCurrent.y >= pos.y - 100 &&
					m_moveObject[i].posCurrent.y <= pos.y + 100 &&
					m_moveObject[i].posCurrent.x == pos.x)
				{
					return i;
				}
			}
			else if (m_moveObject[i].posCurrent.x == pos.x &&
				m_moveObject[i].posCurrent.y == pos.y)
			{
				return i;
			}
		}
	}
	return -1;
}
