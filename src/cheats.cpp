// Cheats.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "cheats.h"
#include "custom.h"
#include "coop.h"
#include "decor.h"
#include "gravity.h"
#include "dectables.h"
#include "jauge.h"
#include "misc.h"
#include "resource.h"
#include "settings.h"
#include "share.h"
#include "solo.h"
#include "step.h"
#include "watch.h"

// Not in the original, see cheats.h.

extern CDecor*	g_pDecor;

static BOOL		g_bOn[NBCHEAT - CHEAT_FREECAM];
static BOOL		g_bDemo = FALSE;
static int		g_given = 0;		// which ones the host has switched on for everybody, see table_given

// These can be on or off for everybody. The free camera isn't one of them: nobody else could walk any more.

static const int table_given[NBGIVEN] =
{
	3, 11, CHEAT_FLY, CHEAT_GHOST, CHEAT_AIRJUMP, CHEAT_MOONJUMP, CHEAT_LUNGS, CHEAT_TINY, CHEAT_GIANT, // 3: megablupi, 11: showsecret
	CHEAT_COPTER, // version 1.23 only knows the first nine, see ShareGiven
	CHEAT_FAST, CHEAT_WATER, CHEAT_STEADY, CHEAT_DISCO, CHEAT_HEADS // and version 1.3 those up to here
};

static BOOL IsGiven(int cheat)
{
	int		i;

	for (i = 0; i < NBGIVEN; i++)
	{
		if (table_given[i] == cheat) return (g_given >> i) & 1;
	}
	return FALSE;
}

BOOL CheatGet(int cheat)
{
	return cheat >= CHEAT_FREECAM && cheat < NBCHEAT && g_bOn[cheat - CHEAT_FREECAM];
}

// He can't have both ways to fly, nor both sizes.

void CheatSet(int cheat, BOOL bOn)
{
	static const int	other[NBCHEAT - CHEAT_FREECAM] = { 0, CHEAT_GHOST, CHEAT_FLY, 0, 0, 0, 0, 0, CHEAT_GIANT, CHEAT_TINY, 0, 0, 0, 0, 0, 0 };

	if (cheat < CHEAT_FREECAM || cheat >= NBCHEAT) return;
	g_bOn[cheat - CHEAT_FREECAM] = (bOn != FALSE);
	if (bOn && other[cheat - CHEAT_FREECAM] != 0) g_bOn[other[cheat - CHEAT_FREECAM] - CHEAT_FREECAM] = FALSE;
}

BOOL CheatIsOn(int cheat)
{
	return CheatGet(cheat) && !g_bDemo && !(CoopIsOn() && (CoopIsBattle() || !(CoopCanCheat() || IsGiven(cheat))));
}

void CheatsClear()
{
	ZeroMemory(g_bOn, sizeof(g_bOn));
}

void CheatsKeep(BOOL bBegin)
{
	static BOOL	keep[NBCHEAT - CHEAT_FREECAM];

	if (bBegin) memcpy(keep, g_bOn, sizeof(keep));
	CheatsClear();
	g_given = 0;
	if (!bBegin) memcpy(g_bOn, keep, sizeof(keep));
}

void CheatsDemo(BOOL bDemo)
{
	g_bDemo = (bDemo != FALSE);
}

// Is he free where a Blupi on his feet would be, whatever this one is doing at the moment? See JoinIsPlace.

BOOL CDecor::StandIsPlace(POINT pos, int safe)
{
	BOOL*	pState[] = { &m_blupiHelico, &m_blupiOver, &m_blupiJeep, &m_blupiTank, &m_blupiBalloon, &m_blupiEcrase, &m_blupiNage, &m_blupiSurf };
	BOOL	bOld[sizeof(pState) / sizeof(pState[0])], bPlace;
	int		i, detectIcon = m_detectIcon;

	for (i = 0; i < sizeof(pState) / sizeof(pState[0]); i++)
	{
		bOld[i] = *pState[i];
		*pState[i] = FALSE;
	}
	bPlace = JoinIsPlace(pos, safe);
	for (i = 0; i < sizeof(pState) / sizeof(pState[0]); i++) *pState[i] = bOld[i];
	m_detectIcon = detectIcon;
	return bPlace;
}

void CDecor::CheatStars()
{
	ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
	ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
}

/////////////////////////////////////////////////////////////////////////////
// Flying

#define FLYSPEED	16		// pixels per step
#define FLYFASTER	24		// with a lollipop
#define FLYBEGIN	2		// how much faster he gets with each step
#define FLYEND		3		// and slower, when the key is up

BOOL			g_bNoWalls = FALSE;		// at the moment, only the edges of the level stop Blupi: see DecorDetect

static BOOL		g_bFlying = FALSE;		// it is not the water where he swims
static BOOL		g_bGhost = FALSE;		// he goes through everything
static POINT	g_flyFree;				// the last place where he was not in a wall
static POINT	g_flyStart;				// where he was at the beginning of the step

BOOL CDecor::FlyIsOn()
{
	return g_bFlying && m_blupiNage;
}

BOOL CDecor::FlyIsGhost()
{
	return g_bGhost && FlyIsOn();
}

// Is he drawn in front of everything? In a wall, or behind the goal, nobody would see him.

BOOL CDecor::BlupiIsFront()
{
	return m_blupiFront || FlyIsGhost() || (ShareIsWaiting() && (!m_blupiNage || FlyIsOn()));
}

// Where he would be if he could not fly any more. If he is in a wall, this is where he has gone into it.

POINT CDecor::FlyGetPlace()
{
	if (!g_bGhost || StandIsPlace(m_blupiPos, 0)) return m_blupiPos;
	return StandIsPlace(g_flyFree, 0) ? g_flyFree : m_blupiValidPos;
}

// Nothing goes through walls any more.

void CDecor::FlyComeOut()
{
	POINT	place = FlyGetPlace();

	if (place.x != m_blupiPos.x || place.y != m_blupiPos.y)
	{
		CheatStars();
		m_blupiPos = place;
		m_blupiVitesse = POINT(0, 0);
		CheatStars();
		PlaySound(SOUND_RESSORT, m_blupiPos);
	}
	g_bGhost = FALSE;
}

// From now on he falls.

void CDecor::FlyLand()
{
	if (FlyIsOn())
	{
		FlyComeOut();
		m_blupiNage = FALSE;
		m_blupiAir = TRUE;
		m_blupiVitesse = POINT(0, 0);
		if (m_blupiFocus)
		{
			m_blupiAction = ACTION_AIR;
			m_blupiPhase = 0;
		}
	}
	g_bFlying = g_bGhost = FALSE;
}

// At the beginning of BlupiStep.

void CDecor::FlyBegin()
{
	BOOL	bFly = CheatIsOn(CHEAT_FLY) || CheatIsOn(CHEAT_GHOST);

	if (g_bStepBegin)
	{
		if (g_bFlying && !m_blupiNage) // an accident, a wasp, a vehicle...
		{
			if (m_blupiFocus) FlyComeOut();
			else if (g_bGhost && !StandIsPlace(m_blupiPos, 0)) m_blupiRestart = TRUE; // he can't come back in a wall
			g_bFlying = g_bGhost = FALSE;
		}
		if (g_bFlying && !bFly && m_blupiFocus) FlyLand();
		if (!g_bFlying && bFly && m_blupiFocus && !IsBlupiVehicle() && !m_blupiBalloon && !m_blupiEcrase)
		{
			g_bFlying = TRUE;
			if (m_blupiNage || m_blupiSurf) m_blupiPos.y += BlupiOutWater(0); // in the water, he can be closer to the ground
			g_flyFree = m_blupiPos;
			m_blupiNage = TRUE;
			m_blupiSurf = FALSE;
			m_blupiAir = FALSE;
			m_blupiSuspend = FALSE;
			m_blupiJumpAie = FALSE;
			m_blupiTransport = -1;
			m_blupiVitesse = m_blupiVector = POINT(0, 0);
			m_scrollAdd = POINT(0, 0);
			m_jauges[JAUGE_AIR].SetHide(TRUE);
			StopSound(SOUND_PUSH);
			StopSound(SOUND_POP);
			StopBlupi();
		}
		if (g_bFlying && bFly && g_bGhost != CheatIsOn(CHEAT_GHOST))
		{
			if (g_bGhost) FlyComeOut();
			else g_bGhost = TRUE;
		}
		if (g_bGhost && StandIsPlace(m_blupiPos, 0)) g_flyFree = m_blupiPos;
		g_flyStart = m_blupiPos;
	}
	g_bNoWalls = FlyIsGhost();
}

static int FlySpeed(int speed, BOOL bLess, BOOL bMore, int most)
{
	if (bLess == bMore) return (speed > 0) ? max(speed - FLYEND, 0) : min(speed + FLYEND, 0);
	speed += bMore ? FLYBEGIN : -FLYBEGIN;
	return max(-most, min(most, speed));
}

// Takes the place of what the water does to his way.

void CDecor::FlyMove(POINT* pEnd)
{
	int		most = m_blupiPower ? FLYFASTER : FLYSPEED;

	if (g_bStepBegin)
	{
		m_blupiVitesse.x = FlySpeed(m_blupiVitesse.x, (m_keyPress & KEY_LEFT) != 0, (m_keyPress & KEY_RIGHT) != 0, most);
		m_blupiVitesse.y = FlySpeed(m_blupiVitesse.y, (m_keyPress & (KEY_UP | KEY_JUMP)) != 0, (m_keyPress & KEY_DOWN) != 0, most);
	}
	pEnd->x += StepPart(m_blupiVitesse.x);
	pEnd->y += StepPart(m_blupiVitesse.y);
}

// First to the side, then up or down: so he always goes along a wall.

void CDecor::FlyPath(RECT rect, POINT* pEnd)
{
	POINT	middle = { pEnd->x, m_blupiPos.y };

	TestPath(rect, m_blupiPos, &middle);
	OffsetRect(&rect, middle.x - m_blupiPos.x, 0);
	pEnd->x = middle.x;
	TestPath(rect, middle, pEnd);
}

// He has moved. Against a wall, he has no speed any more.

void CDecor::FlyEnd()
{
	g_bNoWalls = FALSE;
	if (!FlyIsOn() || !g_bStepEnd) return;
	if (m_blupiPos.x == g_flyStart.x) m_blupiVitesse.x = 0;
	if (m_blupiPos.y == g_flyStart.y) m_blupiVitesse.y = 0;
}

/////////////////////////////////////////////////////////////////////////////
// Jumping

#define MOONFALL	6		// he never falls faster than this

// His speed at the end of a step in the air.

int CDecor::FallSpeed(int speed)
{
	if (!CheatIsOn(CHEAT_MOONJUMP)) return (speed < 20) ? speed + (GravityIsHeavy() ? 4 : 2) : speed; // original: always 2
	return (speed < MOONFALL) ? speed + 1 : max(speed - 2, MOONFALL);
}

static BOOL		g_bAsked = FALSE;

// Does he jump again now? The key can be pressed in the middle of a step.

BOOL CDecor::AirJumpBegins()
{
	if (!m_blupiAir || !m_blupiFocus || IsBlupiMotorVehicle() || m_blupiBalloon || m_blupiEcrase || m_blupiNage || m_blupiSurf || m_blupiSuspend) g_bAsked = FALSE;
	else if ((m_keyPress & ~m_lastKeyPress & KEY_JUMP) && CheatIsOn(CHEAT_AIRJUMP)) g_bAsked = TRUE;
	if (!g_bAsked || !g_bStepBegin) return FALSE;
	g_bAsked = FALSE;
	return TRUE;
}

// The first recordings of one player only have the cheats up to here. What came later is at the end of the state, see solo.cpp.

#define NBCHEATFIRST	(CHEAT_COPTER + 1 - CHEAT_FREECAM)

void CheatStateMore(StateMove move)
{
	move(g_bOn + NBCHEATFIRST, sizeof(g_bOn) - NBCHEATFIRST * sizeof(g_bOn[0]), 4, FALSE);
}

void CheatState(StateMove move)
{
	move(g_bOn, NBCHEATFIRST * sizeof(g_bOn[0]), 4, FALSE);
	move(&g_bFlying, sizeof(g_bFlying), 4, FALSE);
	move(&g_bGhost, sizeof(g_bGhost), 4, FALSE);
	move(&g_flyFree, sizeof(g_flyFree), 4, FALSE);
	move(&g_flyStart, sizeof(g_flyStart), 4, FALSE);
	move(&g_bAsked, sizeof(g_bAsked), 4, FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// Walking on the water

static int		g_waterFeet = -1;		// the feet of Blupi, or -1: the water is only water

WaterFloor::WaterFloor(BOOL bOn, int y)
{
	m_before = g_waterFeet;
	g_waterFeet = bOn ? max(y, 0) : -1;
}

WaterFloor::~WaterFloor()
{
	g_waterFeet = m_before;
}

// Only its surface can carry him, and only if he comes from above: who is in the water can jump out of it.

BOOL CDecor::WaterIsFloor(int icon, int x, int y)
{
	if (g_waterFeet == -1 || !WaterIs(icon) || y * DIMOBJY < g_waterFeet) return FALSE;
	return y == 0 || !WaterIs(m_decor[x][y - 1].icon);
}

/////////////////////////////////////////////////////////////////////////////
// How he looks

#define SIZETIME	40		// steps, until somebody who comes in has the level
#define DISCOTIME	8		// steps, until the next color

static int		g_size[MAXCOOP];		// of the others
static BOOL		g_bDisco[MAXCOOP];
static int		g_sizeTold;				// what they know about this one
static BOOL		g_bDiscoTold;
static int		g_sizeWait;

BOOL CheatIsDisco(int player)
{
	if (player == -1 || (CoopIsPlaying() && player == CoopGetSelf())) return CheatIsOn(CHEAT_DISCO);
	return CoopIsPlaying() && player >= 0 && player < MAXCOOP && g_bDisco[player];
}

// They don't all have the same one.

int CheatGetColor(int player)
{
	if (player == -1) player = CoopIsPlaying() ? CoopGetSelf() : 0;
	return (g_pDecor->GetTime() / DISCOTIME + player) % MAXCOLOR;
}

int CheatGetSize()
{
	return CheatIsOn(CHEAT_TINY) ? SIZE_TINY : CheatIsOn(CHEAT_GIANT) ? SIZE_GIANT : SIZE_NORMAL;
}

static int GetSize(int player)
{
	if (player == -1 || (CoopIsPlaying() && player == CoopGetSelf())) return CheatGetSize();
	return g_size[player];
}

static double GetZoom(int player)
{
	static const double	zoom[NBSIZE] = { 1, 0.5, 2 };

	return zoom[GetSize(player)];
}

void CDecor::SizeSet(int player, int size, BOOL bDisco)
{
	g_size[player] = size;
	g_bDisco[player] = bDisco;
}

void CheatsEnter()
{
	g_sizeTold = -1;
	g_sizeWait = SIZETIME;
}

// On a bar, it is his hands that must stay where they are, not his feet. The pictures are the same for all players.

static BOOL IsHanging(int channel, int icon)
{
	static signed char	bHang[335];		// as many as table_mirror has. 0: not known yet, 1: yes, -1: no
	int		i, j, action;

	if (channel != CHBLUPI || icon < 0 || icon >= sizeof(bHang)) return FALSE;
	if (bHang[icon] == 0)
	{
		bHang[icon] = -1;
		for (i = 0; table_blupi[i] != 0; i += table_blupi[i + 1] + 3)
		{
			action = table_blupi[i];
			if (action < ACTION_STOPSUSPEND || action > ACTION_JUMPSUSPEND) continue;
			for (j = 0; j < table_blupi[i + 1]; j++)
			{
				if (table_blupi[i + 3 + j] == icon || table_mirror[table_blupi[i + 3 + j]] == icon) bHang[icon] = 1;
			}
		}
	}
	return bHang[icon] == 1;
}

#define FOOTY		(DIMBLUPIY - 2)		// from his place to the ground
#define HANDY		4					// and to the bar

// How much higher than usual the top of his picture is, in the level.

int CDecor::SizeTop(int player, int channel, int icon)
{
	if (GravityIsTurned(player)) return 0; // his feet are there
	return (int)((GetZoom(player) - 1) * (IsHanging(channel, icon) ? HANDY : FOOTY));
}

// Everything that is drawn between these two belongs to this Blupi. pos is his place in the picture.

void CDecor::SizeBegin(int player, POINT pos, int channel, int icon)
{
	double	zoom = GetZoom(player);
	int		turn = GravityIsTurned(player);

	if (turn != GRAVITY_NONE)
	{
		if (zoom != 1) m_pPixmap->SetZoom(zoom, GravityGetFeet(turn, pos));
		GravityFlip(m_pPixmap, turn, pos);
		return;
	}
	if (zoom != 1) m_pPixmap->SetZoom(zoom, POINT(pos.x + DIMBLUPIX / 2, pos.y + (IsHanging(channel, icon) ? HANDY : FOOTY)));
}

void CDecor::SizeEnd()
{
	m_pPixmap->SetFlip(FLIP_NONE);
	m_pPixmap->SetZoom(1, POINT(0, 0));
}

/////////////////////////////////////////////////////////////////////////////
// On the heads of the others

// Only the one who stands there needs the cheat, and the one below doesn't notice it. It is like on a lift: he goes with
// this player as he is seen here, and m_blupiTransport is HEADFIRST + the number of this player. His place on the head is what
// the others hear (LIFT_HEAD). So on all screens he moves together with this player, however late the messages are.

#define HEADEDGE	4				// from the side of the picture to where the head begins. In truth it is smaller
#define HEADFOOT	20				// and to the feet of the one who stands there
#define HEADSIDE	(DIMBLUPIX - HEADEDGE - HEADFOOT)	// so far from the middle, he falls
#define HEADHIGH	16				// further from the head than this, something holds him back
#define HEADSLIP	4				// he can miss it by so much
#define HEADFAR		(2 * DIMOBJX)	// nobody goes so far in one part of a step
#define HEADLATE	(8 * DIMOBJX)	// what he said about his place, and where he is on this screen

static int		g_head = -1;			// on whose head he is
static BOOL		g_bHead[MAXCOOP];		// who has one that somebody can stand on
static POINT	g_headPos[MAXCOOP];		// where they are now: x of the picture, and y of the top
static POINT	g_headLast[MAXCOOP];	// and before this part of the step

// Where is his head?

BOOL CDecor::HeadGet(int player, POINT* pPos)
{
	CoopSample	sample;

	if (player == CoopGetSelf() || !CoopGetBlupi(player, pPos, &sample) || sample.bodyLeft == 0) return FALSE;
	pPos->y += FOOTY - (int)((FOOTY - sample.bodyTop) * GetZoom(player));
	return TRUE;
}

BOOL CDecor::HeadIsFree()
{
	return CoopIsTogether() && CheatIsOn(CHEAT_HEADS) && GravityGetWay() == GRAVITY_NONE && !IsDeadAction(m_blupiAction) && !IsBlupiVehicle() && !m_blupiBalloon && !m_blupiEcrase && !m_blupiNage && !m_blupiSurf && !m_blupiSuspend;
}

// Does this player stand on this one, or on somebody who does? What both see is a bit late, so it could happen. Then the one
// with the higher number lets go, otherwise they would lift each other up for ever.

static BOOL HeadIsLoop(int player, BOOL bNew)
{
	CoopSample	sample;
	int			i, most = CoopGetSelf();

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopGetLast(player, 0, &sample) || sample.lift != LIFT_HEAD || sample.crate != 0) return FALSE;
		most = max(most, player);
		player = sample.crateX;
		if (player == CoopGetSelf()) return bNew || most == CoopGetSelf();
	}
	return FALSE;
}

// At the beginning of BlupiStep: the others have moved.

void CDecor::HeadBegin()
{
	POINT	pos = { 0, 0 }, way;
	int		i;

	if (g_head != -1 && (!HeadIsFree() || m_blupiAir || m_blupiTransport != -1 || HeadIsLoop(g_head, FALSE))) g_head = -1;
	if (!CoopIsTogether() || !CheatIsOn(CHEAT_HEADS))
	{
		ZeroMemory(g_bHead, sizeof(g_bHead));
		return;
	}
	for (i = 0; i < MAXCOOP; i++)
	{
		g_headLast[i] = g_headPos[i];
		if (!HeadGet(i, &pos))
		{
			g_bHead[i] = FALSE;
			if (g_head == i) g_head = -1;
			continue;
		}
		way = pos - g_headPos[i];
		if (!g_bHead[i] || abs(way.x) > HEADFAR || abs(way.y) > HEADFAR) // he has just come there
		{
			g_headLast[i] = pos;
			if (g_head == i) g_head = -1;
		}
		if (g_head == i && (abs(m_blupiPos.x - g_headLast[i].x) > HEADSIDE || abs(m_blupiPos.y + FOOTY - g_headLast[i].y) > HEADHIGH)) g_head = -1;
		if (g_head == i)
		{
			m_blupiTransport = HEADFIRST + i;
			m_blupiVector.x += way.x;
			m_blupiVector.y += pos.y - FOOTY - m_blupiPos.y;
		}
		g_bHead[i] = TRUE;
		g_headPos[i] = pos;
	}
}

// He falls from one place to the other in this part of the step. Is there a head in between? The highest one counts.

int CDecor::HeadDetect(POINT from, POINT to)
{
	int		i, head = -1;

	if (!m_blupiFocus || m_blupiVitesse.y < 0 || !HeadIsFree()) return -1;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!g_bHead[i] || abs(to.x - g_headPos[i].x) > HEADSIDE) continue;
		if (from.y + FOOTY > g_headLast[i].y + HEADSLIP || to.y + FOOTY < g_headPos[i].y) continue;
		if ((head != -1 && g_headPos[head].y <= g_headPos[i].y) || HeadIsLoop(i, TRUE)) continue;
		head = i;
	}
	if (head == -1) return -1;
	g_head = head;
	return HEADFIRST + head;
}

// The top of what carries him, and how wide it is.

int CDecor::LiftGetY(int transport)
{
	return (transport >= HEADFIRST) ? g_headPos[transport - HEADFIRST].y : m_moveObject[transport].posCurrent.y;
}

void CDecor::LiftGetEdges(int transport, int* pLeft, int* pRight)
{
	if (transport >= HEADFIRST)
	{
		*pLeft = g_headPos[transport - HEADFIRST].x + HEADEDGE;
		*pRight = g_headPos[transport - HEADFIRST].x + DIMBLUPIX - HEADEDGE;
		return;
	}
	*pLeft = m_moveObject[transport].posCurrent.x;
	*pRight = m_moveObject[transport].posCurrent.x + DIMOBJX;
}

// For the others, at the end of a step.

void CDecor::HeadTell(CoopSample* pSample)
{
	CoopSample	sample;
	POINT		pos;

	if (g_head == -1 || m_blupiAir || pSample->lift != -1 || pSample->crate != 0 || !CoopGetBlupi(g_head, &pos, &sample)) return;
	pSample->lift = LIFT_HEAD;
	pSample->crateX = (short)g_head;
	pSample->liftX = (short)(m_blupiPos.x - pos.x);
	pSample->liftY = (short)(m_blupiPos.y - pos.y);
}

// And here for one of them: his place is on the head of another one. If this one has gone away on this screen, or can't be
// seen, it is the place that he has told.

BOOL CDecor::HeadFollow(const CoopSample* pSample, POINT* pPos)
{
	static int	depth = 0;
	CoopSample	sample;
	POINT		pos = m_blupiPos;
	BOOL		bFound = TRUE;

	if (pSample->lift != LIFT_HEAD || pSample->crate != 0 || depth == MAXCOOP) return FALSE;
	depth++;
	if (pSample->crateX == CoopGetSelf()) bFound = !CoopIsWatching();
	else bFound = CoopGetBlupi(pSample->crateX, &pos, &sample);
	depth--;
	pos.x += pSample->liftX;
	pos.y += pSample->liftY;
	if (!bFound || abs(pos.x - pSample->x) > HEADLATE || abs(pos.y - pSample->y) > HEADLATE) return FALSE;
	*pPos = pos;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The other players

#define BRINGTIME	200		// steps: this long, he can still come if he can't do it at once
#define BRINGDOWN	(8 * DIMOBJY)	// how far below a player who is in the air there can be a place for the others
#define BRINGNEAR	24		// they don't all stand at the same place

static int		g_bringTime = 0;
static int		g_bringPlayer;			// who has called him
static POINT	g_bringPos, g_bringValid;	// where this one was, and the last place where he was safe

BOOL CheatIsOut()
{
	int		i;

	if (!LivesAreCounted() || ShareIsLeaving()) return FALSE;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (CoopIsPlayer(i) && CoopGetPlayerLives(i) == 0 && !CoopIsFighting(i)) return TRUE;
	}
	return FALSE;
}

// The cheat of this player: tells all the others where he is.

void CDecor::BringAll()
{
	g_bShareMine = TRUE;
	ShareBring(m_blupiPos, m_blupiValidPos);
	CheatStars();
	g_bShareMine = FALSE;
}

void CDecor::BringAsk(int player, POINT pos, POINT valid)
{
	if (CoopIsWatching() || (ShareIsWaiting() && GoalGet(player) != -1)) return;
	g_bringTime = BRINGTIME;
	g_bringPlayer = player;
	g_bringPos = pos;
	g_bringValid = valid;
}

// Is there a place for him near pos, on the ground below it? This is where player is.

BOOL CDecor::BringFind(int player, POINT pos, POINT* pPlace)
{
	POINT	place, end;
	RECT	rect;
	int		i, side, dist, rank = 0;
	WaterFloor	water(CheatIsOn(CHEAT_WATER) && !IsDeepWater(pos) && !IsSurfWater(pos), pos.y + FOOTY); // who can walk on it stays on it

	if (!StandIsPlace(pos, 0)) return FALSE;
	for (i = 0; i < BRINGDOWN && !StandIsPlace(pos, 1); i++)
	{
		pos.y++;
		if (!StandIsPlace(pos, 0)) return FALSE; // on what is down there, nobody can stand
	}
	if (i == BRINGDOWN) return FALSE;

	// To one side of him or the other, if there is no wall.
	for (i = 0; i < CoopGetSelf(); i++) rank += (i != player && CoopIsFighting(i));
	*pPlace = pos;
	side = (rank % 2) ? 1 : -1;
	dist = (rank / 2 + 1) * BRINGNEAR;
	for (i = 0; i < 2; i++, side = -side)
	{
		place = end = POINT(pos.x + side * dist, pos.y);
		rect = RECT(pos.x + 12, pos.y + 11, pos.x + DIMBLUPIX - 12, pos.y + DIMBLUPIY - BLUPIFLOOR);
		if (!StandIsPlace(place, 1) || !TestPath(rect, pos, &end)) continue;
		*pPlace = place;
		return TRUE;
	}
	return TRUE;
}

// The place for one who goes to this player: beside him, or exactly where he is if there is no room, for example between
// two walls. His last safe place can be far away: where something moves around, there is none. So it only counts if
// nobody can be where he is, or after an accident. pValid: where he comes back after an accident of his own.

BOOL CDecor::BringFindPlayer(int player, const CoopSample* pSample, POINT* pPlace, POINT* pValid)
{
	POINT	pos = { pSample->x, pSample->y }, valid = { pSample->validX, pSample->validY };
	BOOL	bValid = !DecorDetect(BlupiRect(valid)), bPlace = FALSE; // this level can have something there, he would be stuck

	if (pSample->bodyLeft != 0)
	{
		bPlace = BringFind(player, pos, pPlace);
		if (!bPlace)
		{
			*pPlace = pos;
			bPlace = IdleIsPlace(pPlace, FALSE); // at a switch, on a bridge
		}
	}
	if (!bPlace) *pPlace = valid;
	*pValid = (bValid && !StandIsPlace(*pPlace, 2)) ? valid : *pPlace;
	return bPlace || bValid;
}

// Before BlupiStep. After an accident, or with something in his hands, he comes a bit later.

void CDecor::BringStep()
{
	POINT	place;
	int		num;

	if (g_bringTime == 0 || !g_bStepBegin) return;
	g_bringTime--;
	if (ShareIsLeaving() || CoopIsWatching()) g_bringTime = 0;
	if (g_bringTime == 0 || (!m_blupiFocus && !ShareIsWaiting())) return;

	g_bringTime = 0;
	num = GoalGet(g_bringPlayer);
	if (num != -1) place = m_moveObject[num].posCurrent;
	else if (!BringFind(g_bringPlayer, g_bringPos, &place) && !BringFind(g_bringPlayer, g_bringValid, &place))
	{
		CoopTell(TX_COOPNOPLACE);
		return;
	}
	GoalLeave();
	StopVehicleSound();
	StopSound(SOUND_PUSH);
	StopSound(SOUND_POP);
	CheatStars();
	if (m_blupiBalloon || m_blupiEcrase) m_jauges[JAUGE_POWER].SetHide(TRUE);
	m_jauges[JAUGE_AIR].SetHide(TRUE);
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
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	g_bFlying = g_bGhost = FALSE;
	m_blupiTransport = -1;
	m_blupiFifoNb = 0;
	m_blupiVitesse = m_blupiVector = POINT(0, 0);
	m_scrollAdd = POINT(0, 0);
	m_blupiPos = place;
	if (num == -1) m_blupiValidPos = place;
	m_blupiPosHelico = place; // a teleporter there does not take him away at once
	StopBlupi(TRUE);
	if (num != -1) GoalWait(num);
	CheatStars();
	PlaySound(SOUND_RESSORT, m_blupiPos);
	CoopTell(TX_BROUGHT, CoopGetName(g_bringPlayer));
}

/////////////////////////////////////////////////////////////////////////////
// For everybody

// The host can choose that all players get what he gives to his own Blupi. There are two kinds of cheats:
//
// - Those that are on or off (table_given). He tells the others which ones are on. Only what is different from the last
//   time is changed for them, so he can say it again to somebody who comes in later. Who may cheat himself can also
//   switch such a cheat off again, but only for himself.
// - Those that give him something now (CheatIsGift). Each of the others gets it as soon as his Blupi can take it: not
//   in the middle of an accident, or while he waits at the goal.
//
// The rest is for everybody anyway (the treasures, the enemies, the keys, the doors), or only for his own screen.

#define GIFTTIME	200		// steps: this long, it waits for Blupi
#define MAXGIFT		8		// that can wait
#define GIFTLINE	40		// letters, if there are several names in it

static int		g_givenTold;		// what the others know about g_given, or -1
static int		g_nbGift = 0;
static int		g_gift[MAXGIFT];	// the oldest one is the first
static int		g_giftTime[MAXGIFT];

BOOL CheatCanBeForAll()
{
	return CoopIsTogether() && CoopIsHost();
}

BOOL CheatIsForAll()
{
	return CheatCanBeForAll() && GetSetting(SET_COOPCHEATALL) == 1;
}

BOOL CheatIsGift(int cheat)
{
	return (cheat >= 4 && cheat <= 8) || cheat == 10 || (cheat >= 12 && cheat <= 18) || cheat == 22 || cheat == 23;
}

int CheatGetName(int cheat)
{
	if (cheat > CHEAT_COPTER) return TX_CHEAT_36 + cheat - CHEAT_FAST;
	if (cheat == CHEAT_COPTER) return TX_CHEAT_35;
	return (cheat < CHEAT_FREECAM) ? TX_CHEAT_0 + cheat : TX_CHEAT_25 + cheat - CHEAT_FREECAM;
}

BOOL CDecor::SwitchGet(int cheat)
{
	return (cheat == 3) ? m_bSuperBlupi : (cheat == 11) ? m_bDrawSecret : CheatGet(cheat);
}

void CDecor::SwitchSet(int cheat, BOOL bOn)
{
	if (cheat == 3) SetSuperBlupi(bOn);
	else if (cheat == 11) SetDrawSecret(bOn);
	else CheatSet(cheat, bOn);
}

// The host reads the same as the others, but without his name.

static void GetGiftText(int text, int textHost, const char* pCheats, char* pText)
{
	char	res[100];

	LoadString(CoopIsHost() ? textHost : text, res, 100);
	if (CoopIsHost()) sprintf(pText, res, pCheats);
	else sprintf(pText, res, CoopGetName(0), pCheats);
}

// Tells what is new: first what is over, then what is on now.

void CDecor::GivenTell(int before)
{
	char	name[100], list[100], text[200];
	int		i, bOn, change;

	for (bOn = 0; bOn < 2; bOn++)
	{
		change = bOn ? g_given & ~before : before & ~g_given;
		list[0] = 0;
		for (i = 0; i < NBGIVEN; i++)
		{
			if (((change >> i) & 1) == 0) continue;
			LoadString(CheatGetName(table_given[i]), name, 100);
			if (list[0] != 0 && strlen(list) + strlen(name) > GIFTLINE)
			{
				GetGiftText(bOn ? TX_GIFT : TX_GIFTOVER, bOn ? TX_GIFTHOST : TX_GIFTHOSTOVER, list, text);
				NotifPush(text);
				list[0] = 0;
			}
			if (list[0] != 0) strcat(list, ", ");
			strcat(list, name);
		}
		if (list[0] == 0) continue;
		GetGiftText(bOn ? TX_GIFT : TX_GIFTOVER, bOn ? TX_GIFTHOST : TX_GIFTHOSTOVER, list, text);
		NotifPush(text);
	}
}

// The host has told it.

void CDecor::GivenSet(int given)
{
	int		i, bOn, before = g_given, same = 0;

	for (bOn = 0; bOn < 2; bOn++) // one can take the place of another one, see CheatSet
	{
		for (i = 0; i < NBGIVEN; i++)
		{
			if (((given >> i) & 1) != bOn || ((before >> i) & 1) == bOn) continue;
			if ((SwitchGet(table_given[i]) != FALSE) == bOn) same |= 1 << i; // he has done it himself
			SwitchSet(table_given[i], bOn);
		}
	}
	g_given = given;
	GivenTell((before & ~same) | (given & same));
}

// Host, at the end of each step.

void CDecor::GivenStep()
{
	int		i, before = g_given;

	if (!ShareIsOn() || !CheatCanBeForAll()) return;
	g_given = 0;
	for (i = 0; i < NBGIVEN && CheatIsForAll(); i++)
	{
		if (SwitchGet(table_given[i])) g_given |= 1 << i;
	}
	if (g_given != before) GivenTell(before);
	if (g_given == g_givenTold) return;
	g_givenTold = g_given;
	ShareGiven(g_given);
}

// This player may not cheat himself (any more): he only has what the host has given him.

void CDecor::GivenKeep()
{
	int		i;

	CheatsClear();
	for (i = 0; i < NBGIVEN; i++) SwitchSet(table_given[i], IsGiven(table_given[i]));
}

void CDecor::GiftTell(int cheat)
{
	char	res[100], name[100], text[200];

	LoadString(CheatGetName(cheat), res, 100);
	sprintf(name, res, m_nbVies);
	GetGiftText(TX_GIFT, TX_GIFTHOST, name, text);
	NotifPush(text);
}

// The host has used this cheat.

void CDecor::GiftAll(int cheat)
{
	if (!CheatIsForAll() || !CheatIsGift(cheat)) return;
	ShareGift(cheat);
	GiftTell(cheat);
}

void CDecor::GiftAsk(int cheat)
{
	int		i;

	if (CoopIsWatching() || ShareIsLeaving()) return;
	if (cheat == 4 || cheat == 5) // the lives: he doesn't have to do anything for it
	{
		if (!LivesAreCounted() || (cheat == 5 && m_nbVies <= 1)) return;
		SetNbVies((cheat == 4) ? 10 : m_nbVies - 1);
		GiftTell(cheat);
		return;
	}
	if (g_nbGift == MAXGIFT)
	{
		g_nbGift--;
		for (i = 0; i < g_nbGift; i++)
		{
			g_gift[i] = g_gift[i + 1];
			g_giftTime[i] = g_giftTime[i + 1];
		}
	}
	g_gift[g_nbGift] = cheat;
	g_giftTime[g_nbGift++] = GIFTTIME;
}

// Before BlupiStep. One of them after the other: he can only eat a lollipop when he has drunk the potion.

void CDecor::GiftStep()
{
	int		i, nb = 0, cheat = -1;
	BOOL	bMine = g_bShareMine;

	if (g_nbGift == 0 || !g_bStepBegin) return;
	if (CoopIsWatching() || ShareIsLeaving()) g_nbGift = 0;
	for (i = 0; i < g_nbGift; i++)
	{
		if (cheat == -1 && m_blupiFocus)
		{
			cheat = g_gift[i];
			continue;
		}
		if (--g_giftTime[i] <= 0) continue;
		g_gift[nb] = g_gift[i];
		g_giftTime[nb++] = g_giftTime[i];
	}
	g_nbGift = nb;
	if (cheat == -1) return;

	g_bShareMine = FALSE; // everybody hears his own one, and that of the host
	CheatAction(cheat);
	g_bShareMine = bMine;
	GiftTell(cheat);
}

/////////////////////////////////////////////////////////////////////////////

// A level begins.

void CDecor::CheatInit()
{
	CheatSet(CHEAT_FREECAM, FALSE);
	g_bNoWalls = g_bFlying = g_bGhost = FALSE;
	g_bringTime = 0;
	g_head = -1;
	ZeroMemory(g_bHead, sizeof(g_bHead));
	ZeroMemory(g_size, sizeof(g_size));
	ZeroMemory(g_bDisco, sizeof(g_bDisco));
	g_sizeTold = SIZE_NORMAL;
	g_bDiscoTold = FALSE;
	g_sizeWait = 0;
	g_givenTold = -1;
	g_nbGift = 0;
}

// At the end of each step.

void CDecor::CheatStep()
{
	if (g_sizeWait > 0 && --g_sizeWait == 0) g_givenTold = -1; // now he can hear it
	GivenStep();
	if (!ShareIsOn() || CoopIsBattle() || g_sizeWait > 0 || (g_sizeTold == CheatGetSize() && g_bDiscoTold == CheatIsOn(CHEAT_DISCO))) return;
	g_sizeTold = CheatGetSize();
	g_bDiscoTold = CheatIsOn(CHEAT_DISCO);
	ShareSize(g_sizeTold, g_bDiscoTold);
}

// For the buttons: 1 if it is on, 0 if not, and -1 if it can't be used now.

int CDecor::GetNewCheatState(int cheat)
{
	int		i;

	if (CoopIsOn() && CoopIsBattle()) return -1;
	if (cheat == CHEAT_REVIVE) return CheatIsOut() ? 0 : -1;
	if (cheat != CHEAT_BRING) return CheatGet(cheat);

	for (i = 0; i < MAXCOOP && CoopIsTogether() && !ShareIsLeaving(); i++)
	{
		if (i != CoopGetSelf() && CoopIsFighting(i)) return 0;
	}
	return -1;
}

// Returns TRUE if it is on now, or has done something.

BOOL CDecor::UseNewCheat(int cheat, BOOL bLevel)
{
	if (GetNewCheatState(cheat) == -1) return FALSE;
	switch (cheat)
	{
	case CHEAT_REVIVE:
		CoopRevive();
		return TRUE;
	case CHEAT_BRING:
		BringAll();
		return TRUE;
	case CHEAT_FREECAM:
		if (!bLevel) return FALSE;
		if (!CheatGet(cheat)) WatchTakeView();
		break;
	}
	CheatSet(cheat, !CheatGet(cheat));
	return CheatGet(cheat);
}
