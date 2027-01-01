// DecJoin.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "chestdoor.h"
#include "deccustom.h"
#include "paint.h"
#include "misc.h"
#include "cheats.h"
#include "cannon.h"
#include "coop.h"
#include "custom.h"
#include "decor.h"
#include "electric.h"
#include "emote.h"
#include "gravity.h"
#include "resource.h"
#include "watch.h"
#include "share.h"
#include "step.h"
#include "submarine.h"

// Not in the original: a player comes into a level that is already running. See coop.h.

#define JOINVERSION		1			// of what JoinState writes
#define MAXSTATE		((IsBig() || g_nbPlace > OLDMOVEOBJECT) ? 2900000 : 780000)	// it has to fit into a message (LINK_MAXSURE)
#define SAMECELL		-2			// in a large level: this block is like at the beginning
#define JOINNEARX		LXIMAGE		// all players are near each other if they fit into this
#define JOINNEARY		LYIMAGE
#define JOINAWAY		320			// this far from his last safe place, a player perhaps isn't there any more
#define MAXPLACE		(2 * MAXCOOP)
#define JOINLEAVE		300			// steps: this long, the group is about to leave the level, if nothing goes wrong
#define JOINSHIELD		14			// how long nothing can happen to him (m_blupiTimeShield): about 3 seconds

/////////////////////////////////////////////////////////////////////////////
// CState

CState::CState(BYTE* pData, int size, BOOL bLoad)
{
	m_pData = pData;
	m_size  = size;
	m_pos   = 0;
	m_bLoad = bLoad;
	m_bOK   = (pData != NULL);
}

BOOL CState::IsLoad()
{
	return m_bLoad;
}

BOOL CState::IsOK()
{
	return m_bOK;
}

void CState::Fail()
{
	m_bOK = FALSE;
}

int CState::GetSize()
{
	return m_pos;
}

// In 1, 2 or 4 bytes, as many as the limits need. After a mistake, everything that is read is the lowest value.

void CState::Number(int* pValue, int min, int max)
{
	DWORD	range = (DWORD)max - (DWORD)min, value = 0;
	int		i, nb = (range < 0x100) ? 1 : (range < 0x10000) ? 2 : 4;

	if (m_pos + nb > m_size) m_bOK = FALSE;
	if (!m_bLoad)
	{
		if (!m_bOK) return;
		value = (DWORD)((*pValue < min) ? min : (*pValue > max) ? max : *pValue) - (DWORD)min;
		for (i = 0; i < nb; i++) m_pData[m_pos++] = (BYTE)(value >> i * 8);
		return;
	}
	for (i = 0; i < nb && m_bOK; i++) value |= (DWORD)m_pData[m_pos++] << i * 8;
	if (value > range) m_bOK = FALSE;
	*pValue = (int)((DWORD)min + (m_bOK ? value : 0));
}

// Always how many there are of the same value (less one), then the value.

void CState::List(int* pList, int nb, int min, int max)
{
	int		i, j, n, value;

	for (i = 0; i < nb; i += n)
	{
		n = 1;
		value = pList[i];
		while (!m_bLoad && n < 256 && i + n < nb && pList[i + n] == value) n++;
		n--;
		Number(&n, 0, 255);
		n++;
		Number(&value, min, max);
		if (i + n > nb) Fail();
		for (j = i; j < min(i + n, nb) && m_bLoad; j++) pList[j] = value;
	}
}

/////////////////////////////////////////////////////////////////////////////
// How the level is

// All objects at their places in m_moveObject, because the first one that is found there is the one that counts.
// The free places are empty: MoveObjectFree clears them anyway.

void CDecor::JoinObjects(CState* pState)
{
	MoveObject*	pObject;
	int			i, nb = 0, rank = -1, icon, size, paint;
	BOOL		bOriginal, bPaint;
	const void*	pLevel = CoopGetLevel(&size, &bOriginal);

	bPaint = LevelHasObjectPaint(pLevel, size);		// both know that from the level
	for (i = 0; i < g_nbPlace && !pState->IsLoad(); i++) nb += (m_moveObject[i].type != 0);
	if (pState->IsLoad()) ZeroMemory(m_moveObject, sizeof(m_moveObject));
	pState->Num(nb, 0, g_nbPlace);
	for (i = 0; i < nb && pState->IsOK(); i++)
	{
		for (rank++; !pState->IsLoad() && m_moveObject[rank].type == 0; rank++);
		pState->Num(rank, 0, g_nbPlace - 1);
		pObject = &m_moveObject[rank];
		if (pState->IsLoad() && pObject->type != 0) pState->Fail();
		pState->Num(pObject->type, 1, TYPE_BOMBEDUO4);
		pState->Num(pObject->stepAdvance, 0, SHRT_MAX);
		pState->Num(pObject->stepRecede, 0, SHRT_MAX);
		pState->Num(pObject->timeStopStart, 0, SHRT_MAX);
		pState->Num(pObject->timeStopEnd, 0, SHRT_MAX);
		// A smoke or the like can be a bit outside.
		pState->Num(pObject->posStart.x, -10 * DIMOBJX, (g_celX + 10) * DIMOBJX);
		pState->Num(pObject->posStart.y, -10 * DIMOBJY, (g_celY + 10) * DIMOBJY);
		pState->Num(pObject->posEnd.x, -10 * DIMOBJX, (g_celX + 10) * DIMOBJX);
		pState->Num(pObject->posEnd.y, -10 * DIMOBJY, (g_celY + 10) * DIMOBJY);
		pState->Num(pObject->posCurrent.x, -10 * DIMOBJX, (g_celX + 10) * DIMOBJX);
		pState->Num(pObject->posCurrent.y, -10 * DIMOBJY, (g_celY + 10) * DIMOBJY);
		pState->Num(pObject->step, 0, STEP_RECEDE);
		pState->Num(pObject->time, -1, SHRT_MAX); // -1: a door that has just been opened
		pState->Num(pObject->phase, 0, SHRT_MAX);
		pState->Num(pObject->channel, 0, CHMAX);
		// Older versions don't know the depth, but they can't play such a level.
		icon = (pObject->icon == -1) ? -1 : pObject->icon | (ObjectGetDepth(pObject) << ICONBITS);
		pState->Num(icon, -1, SHRT_MAX);
		if (pState->IsLoad() && pObject->type == TYPE_DOOR) pObject->icon = icon;		// a number up to MAXCHESTDOOR
		else if (pState->IsLoad())
		{
			pObject->icon  = (icon == -1) ? -1 : icon & ((1 << ICONBITS) - 1);
			ObjectSetDepth(pObject, (icon == -1) ? 0 : icon >> ICONBITS);
		}
		if (bPaint)
		{
			paint = ObjectGetRaw(pObject);
			pState->Num(paint, 0, BodyHas(pObject->type) ? PAINT_MOST : PAINT_ON | 0xFFFFFF);
			ObjectSetRaw(pObject, paint);
		}

		if (pState->IsLoad() && pObject->type == TYPE_CANNON) CannonCheck(pObject);

		// Behind its end, it would never stop.
		if (pObject->step == STEP_ADVANCE && pObject->stepAdvance > 0) pObject->time = min(pObject->time, pObject->stepAdvance);
		if (pObject->step == STEP_RECEDE && pObject->stepRecede > 0) pObject->time = min(pObject->time, pObject->stepRecede);
	}
}

// Everything that can be different from the level as it is loaded, at the end of a step.
//
// CDecor:
// - m_moveObject: JoinObjects. m_nbRankCaisse, m_rankCaisse come from it (UpdateCaisse)
// - m_decor: all blocks, also those that a door, a switch, a fan, a bridge or dynamite has changed
// - m_time: the clock for blocks that come and go, and for some pictures. Its part of the step is not done yet when
//   JoinStep is called, see PictureTime
// - m_nbTresor, m_totalTresor. With m_nbTresor as the host has it, ShareCount goes on from there, and opens the doors.
//   m_blupiCle: from the list of all keys (ShareCount)
// - m_balleTraj, m_moveTraj: where shots, enemies and lifts have been, for the last safe place of Blupi
// - m_bCheatDoors, m_blupiStartPos, m_blupiStartDir: a cheat can open doors in the middle of a level (AdaptDoors)
// decshare.cpp: ShareState has the list.
//
// Not in it:
// - what comes with the level and stays: m_bigDecor, m_dimDecor, m_music, m_region, m_missionTitle, m_mission, m_doors...
// - what belongs to Blupi and to the picture of this player: m_blupi..., m_scroll..., m_posDecor, m_voyage..., m_jauges,
//   m_decorAction (a shake), m_goalPhase, m_nbLinkCaisse, m_nbVies, and the statics of decblupi.cpp and decmove.cpp
// - what only counts within a step: m_blupiVector, m_blupiTransport, g_liftBegin...

void CDecor::JoinState(CState* pState)
{
	static int	list[MAXCELX * MAXCELY];
	BOOL		bOriginal;
	int			size;
	const DescFile*	pLevel = (const DescFile*)CoopGetLevel(&size, &bOriginal);
	const FileCell*	pCell = (const FileCell*)(pLevel + 1);	// see SAMECELL
	int			i, version = JOINVERSION, time = PictureTime(), nbTraj = TRAJBYTEX * g_celY;

	pState->Num(version, 0, 255);
	if (version != JOINVERSION) pState->Fail();
	pState->Num(time, 0, 0x7FFF);
	m_time = pState->IsLoad() ? time : m_time;
	pState->Num(m_nbTresor, 0, g_nbPlace);
	pState->Num(m_totalTresor, 0, g_nbPlace);
	pState->Num(m_bCheatDoors, FALSE, TRUE);
	for (i = 0; i < MAXTEAM; i++)
	{
		pState->Num(m_blupiStartPos[i].x, -DIMOBJX, g_celX * DIMOBJX - 1);
		pState->Num(m_blupiStartPos[i].y, -DIMOBJY, g_celY * DIMOBJY - 1);
		pState->Num(m_blupiStartDir[i], 0, 0xFF);
	}

	if (IsBig() && (pLevel == NULL || LevelGetNbCell(pLevel) != m_decor.GetNb())) pState->Fail();
	if (!pState->IsOK()) return;
	for (i = 0; i < m_decor.GetNb(); i++) list[i] = (IsBig() && m_decor.cell[i].icon == pCell[i].icon) ? SAMECELL : m_decor.cell[i].icon;
	pState->List(list, m_decor.GetNb(), IsBig() ? SAMECELL : -1, ICON_CHESTDOOR + MAXCHESTDOOR);
	for (i = 0; i < m_decor.GetNb() && pState->IsLoad(); i++) m_decor.cell[i].icon = (list[i] == SAMECELL) ? pCell[i].icon : BlockIsKnown(list[i]) ? (short)list[i] : -1;

	for (i = 0; i < nbTraj; i++) list[i] = m_balleTraj[i];
	pState->List(list, nbTraj, 0, 0xFF);
	for (i = 0; i < nbTraj && pState->IsLoad(); i++) m_balleTraj[i] = (byte)list[i];
	for (i = 0; i < nbTraj; i++) list[i] = m_moveTraj[i];
	pState->List(list, nbTraj, 0, 0xFF);
	for (i = 0; i < nbTraj && pState->IsLoad(); i++) m_moveTraj[i] = (byte)list[i];

	JoinObjects(pState);
	ShareState(pState);
}

/////////////////////////////////////////////////////////////////////////////
// Where he appears

// The places of the others, the best one first. If all are near each other, it is the one nearest to the middle of them.
// Otherwise, he goes to any of them. It usually is the last safe place of a player (m_blupiValidPos): it is a few steps
// behind him. If he is far away from it, because a teleporter or a helicopter has taken him somewhere else, it is
// better to look at first if one can stand where he is. His safe place comes at the end of the list then. pValid: which
// ones are safe places.

int CDecor::JoinPlaces(POINT* pList, BOOL* pValid)
{
	CoopSample	from, to;
	POINT		pos[MAXCOOP], valid[MAXCOOP], middle, place, pos2;
	RECT		rect = { INT_MAX, INT_MAX, INT_MIN, INT_MIN };
	double		part, dist[MAXCOOP], d;
	int			i, j, nb = 0;
	BOOL		bNear;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsFighting(i)) continue;
		if (i == CoopGetSelf())
		{
			pos[nb] = m_blupiPos;
			valid[nb] = m_blupiValidPos;
		}
		else
		{
			if (!CoopGetPlace(i, &from, &to, &part) || !(to.flags & COOPFLAG_SAFE)) continue;
			pos[nb] = POINT(to.x, to.y);
			valid[nb] = POINT(to.validX, to.validY);
		}
		rect.left = min(rect.left, pos[nb].x);
		rect.right = max(rect.right, pos[nb].x);
		rect.top = min(rect.top, pos[nb].y);
		rect.bottom = max(rect.bottom, pos[nb].y);
		nb++;
	}
	if (nb == 0) return 0;

	bNear = (rect.right - rect.left <= JOINNEARX && rect.bottom - rect.top <= JOINNEARY);
	middle = POINT((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
	for (i = 0; i < nb; i++)
	{
		dist[i] = bNear ? abs(pos[i].x - middle.x) + abs(pos[i].y - middle.y) : Chance();
	}
	for (i = 1; i < nb; i++)
	{
		place = pos[i];
		pos2 = valid[i];
		d = dist[i];
		for (j = i; j > 0 && dist[j - 1] > d; j--)
		{
			pos[j] = pos[j - 1];
			valid[j] = valid[j - 1];
			dist[j] = dist[j - 1];
		}
		pos[j] = place;
		valid[j] = pos2;
		dist[j] = d;
	}
	for (i = 0, j = nb; i < nb; i++)
	{
		pValid[i] = (abs(pos[i].x - valid[i].x) <= JOINAWAY && abs(pos[i].y - valid[i].y) <= JOINAWAY);
		pList[i] = pValid[i] ? valid[i] : pos[i];
		if (pValid[i]) continue;
		pValid[j] = TRUE;
		pList[j++] = valid[i];
	}
	return j;
}

// The same rules as for the key that brings a player to another one (CoopWarp). safe 1: also those for m_blupiValidPos
// (the end of BlupiStep), and there must be something to stand on, or water. A crate that was there can be gone.
// 2: also not where something has moved. This isn't always dangerous, the stars of a player who appears count too.

BOOL CDecor::JoinIsPlace(POINT pos, int safe)
{
	RECT	rect = BlupiRect(pos);
	POINT	cel;

	if (pos.x < 0 || pos.y < 0 || pos.x > g_celX * DIMOBJX - DIMBLUPIX || pos.y > g_celY * DIMOBJY - DIMBLUPIY || DecorDetect(rect)) return FALSE;
	if (m_mission == 10 && !m_bPrivate && ((m_nbTresor == 0 && pos.x > 212) || (m_nbTresor == 1 && pos.x > 788))) return FALSE; // see DrawInfo
	if (safe == 0) return TRUE;

	if (IsLave(pos) || IsPiege(pos) || IsGoutte(pos, TRUE) || IsScie(pos) || IsBlitz(pos, TRUE) || LightningIsAcross(pos, TRUE) || IsTemp(pos)) return FALSE;
	if (IsSwitch(pos, &cel) || IsBridge(pos, &cel) || IsTeleporte(pos, TRUE) != -1 || IsField(pos, TRUE)) return FALSE;
	if (safe == 2 && (IsBalleTraj(pos) || IsMoveTraj(pos))) return FALSE;
	if (IsDeepWater(pos) || IsSurfWater(pos)) return TRUE;
	rect.top = pos.y + DIMBLUPIY - 2;
	rect.bottom = pos.y + DIMBLUPIY + 4;
	return DecorDetect(rect) || GravityIsPlace(pos);
}

// He is there. The others see it too: the first step tells them about the stars.

void CDecor::JoinAppear()
{
	if (CoopIsWatching()) return;
	g_bShareMine = TRUE;
	ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
	ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
	PlaySound(SOUND_RESSORT, m_blupiPos);
	g_bShareMine = FALSE;
}

// The cheat "reviveall": this player had no life left and has only looked at the others. Now he has all his lives
// again, and comes back to them.

void CDecor::JoinAgain()
{
	POINT	place[MAXPLACE], pos;
	BOOL	bValid[MAXPLACE];
	int		nb;

	if (!CoopIsWatching() || CoopIsIdle(CoopGetSelf()) || !LivesAreCounted() || ShareIsLeaving()) return;
	WatchHide(); // perhaps the last step was the one where he has lost his life
	nb = JoinPlaces(place, bValid);
	pos = JoinChoose(place, bValid, nb, m_blupiStartPos[GetStart()]);
	CoopComeBack();
	if (CoopIsWatching()) return;

	WatchReset();
	m_term = 0;
	m_nbVies = CoopGetLives();
	m_blupiPos = m_blupiValidPos = pos;
	m_blupiPosHelico = pos;
	m_blupiRestart = FALSE;
	m_scrollPoint = pos;
	m_scrollAdd = POINT(0, 0);
	m_posDecor = GetPosDecor(pos);
	StopBlupi(TRUE);
	m_blupiShield = TRUE;
	m_blupiTimeShield = JOINSHIELD;
	m_blupiPosMagic = pos;
	JoinAppear();
}

/////////////////////////////////////////////////////////////////////////////
// Being idle

// The player does something else for a while: his Blupi disappears, and he looks at the others like somebody who has no
// life left (watch.h). He keeps all that he had. When he comes back, he goes to the one whom he was looking at if the
// host has allowed the key that brings a player to another one, otherwise to where he was before.

#define IDLETIME		200				// steps: this long, he can still go if he can't do it at once
#define IDLEDOWN		(8 * DIMOBJY)	// how far below the place where he was in the air he can stand now
#define NBIDLESTATE		11
#define NBIDLEVEHICLE	5				// the first ones

typedef struct
{
	POINT	pos, valid;
	int		dir;
	BOOL	state[NBIDLESTATE];		// IdleStates
	int		time;					// of what is around him
	int		perso, dynamite, bullet;
}
Idle;

static Idle	g_idle;
static int	g_idleTime = 0;			// not 0: he wants to go
static BOOL	g_bIdleBack = FALSE;	// he wants to come back

void CDecor::IdleStates(BOOL** pList)
{
	BOOL*	pState[NBIDLESTATE] = { &m_blupiHelico, &m_blupiOver, &m_blupiJeep, &m_blupiTank, &m_blupiSkate,
									&m_blupiShield, &m_blupiPower, &m_blupiCloud, &m_blupiHide, &m_blupiInvert, &m_blupiSuspend };

	memcpy(pList, pState, sizeof(pState));
}

// The key or the button: he wants to go, or to come back. It is done at the beginning of the next step.

void CDecor::IdleAsk()
{
	if (!CoopIsTogether() || CoopGetState() != COOP_PLAY) return;
	if (CoopIsIdle(CoopGetSelf()))
	{
		g_bIdleBack = TRUE;
		return;
	}
	if (CoopIsWatching()) return;
	if (!CoopGetOption(COOPOPTION_IDLE)) CoopTell(TX_IDLEOLDHOST);
	else g_idleTime = (g_idleTime == 0) ? IDLETIME : 0;
}

// The host has version 1.23, and nobody else is in the level any more who plays. If they were about to leave it, this is
// over too.

void CDecor::IdleWake()
{
	if (!CoopIsTogether() || !CoopIsIdle(CoopGetSelf())) return;
	ShareStay();
	g_bIdleBack = TRUE;
	CoopTell(TX_IDLEWAKE);
}

// Before each step. After an accident, or with something in his hands, he goes a bit later.

void CDecor::IdleStep()
{
	if (!CoopIsTogether() || !g_bStepBegin) return;
	if (CoopIsIdle(CoopGetSelf()))
	{
		g_idleTime = 0;
		if (!g_bIdleBack || ShareIsLeaving()) return; // then he comes back in the next level
		g_bIdleBack = FALSE;
		IdleEnd();
		return;
	}
	g_bIdleBack = FALSE;
	if (g_idleTime == 0) return;
	g_idleTime--;
	if (CoopIsWatching() || ShareIsLeaving()) g_idleTime = 0;
	if (g_idleTime == 0 || (!m_blupiFocus && !ShareIsWaiting())) return;
	g_idleTime = 0;
	IdleBegin(TRUE);
}

// bNow: he goes at this moment. Otherwise a level begins, and he was already idle in the one before.

void CDecor::IdleBegin(BOOL bNow)
{
	BOOL*	pState[NBIDLESTATE];
	int		i;

	g_bShareMine = TRUE;
	if (bNow)
	{
		EmoteStop(TRUE);
		EmoteClose();
		GoalLeave();
		StopSound(SOUND_PUSH);
		StopSound(SOUND_POP);
		ShareRelease(FALSE);
		if ((m_voyageIcon == GetIconPerso() && m_voyageChannel == CHBUTTON) || ((m_voyageIcon == 21 || m_voyageIcon == 252) && m_voyageChannel == CHELEMENT))
		{
			m_voyagePhase = m_voyageTotal; // what he has just found is already his
			VoyageStep();
		}
	}
	IdleStates(pState);
	for (i = 0; i < NBIDLESTATE; i++) g_idle.state[i] = *pState[i];
	g_idle.pos      = FlyGetPlace();
	g_idle.valid    = m_blupiValidPos;
	g_idle.dir      = m_blupiDir;
	g_idle.time     = m_blupiTimeShield;
	g_idle.perso    = m_blupiPerso;
	g_idle.dynamite = m_blupiDynamite;
	g_idle.bullet   = m_blupiBullet;
	if (bNow)
	{
		CheatStars();
		PlaySound(SOUND_RESSORT, m_blupiPos);
	}
	g_bShareMine = FALSE;
	WatchHide();
	if (bNow) CoopSetIdle(TRUE);
}

// Can he be there again? If he was in the air, he is on the ground below it now. bAir: he can stay in the air.

BOOL CDecor::IdleIsPlace(POINT* pPos, BOOL bAir)
{
	POINT	pos = *pPos, cell;
	int		i;

	if (!JoinIsPlace(pos, 0)) return FALSE;
	for (i = 0; !bAir && !GoalIsPlace(pos, TRUE) && !IsDeepWater(pos) && !IsSurfWater(pos) && !GravityIsPlace(pos); i++)
	{
		pos.y++;
		if (i == IDLEDOWN || !GoalIsPlace(pos, FALSE)) return FALSE;
	}
	cell = GravityCellThen(pos);
	if (IsLave(cell) || IsPiege(pos) || IsGoutte(cell, TRUE) || IsScie(cell) || IsBlitz(cell, TRUE) || LightningIsAcross(pos, TRUE) || IsTemp(pos) || IsField(cell, TRUE)) return FALSE;
	*pPos = pos;
	return TRUE;
}

// Where he was, or the last place where he was safe before. He is in his vehicle again then.

BOOL CDecor::IdleFindOld(POINT* pPos)
{
	BOOL*	pState[NBIDLESTATE];
	BOOL	bAir;
	int		i;

	IdleStates(pState);
	for (i = 0; i < NBIDLEVEHICLE; i++) *pState[i] = g_idle.state[i];
	bAir = m_blupiHelico || m_blupiOver || CheatIsOn(CHEAT_FLY) || CheatIsOn(CHEAT_GHOST);
	*pPos = g_idle.pos;
	if (IdleIsPlace(pPos, bAir || (g_idle.state[NBIDLESTATE - 1] && GetTypeBarre(g_idle.pos) == 1))) return TRUE;
	*pPos = g_idle.valid;
	if (IdleIsPlace(pPos, bAir)) return TRUE;
	for (i = 0; i < NBIDLEVEHICLE; i++) *pState[i] = FALSE;
	return FALSE;
}

// To this player, like with the key. pGoal: the goal where he waits, or -1. pValid: his last safe place.

BOOL CDecor::IdleFindPlayer(int player, POINT* pPos, POINT* pValid, int* pGoal)
{
	CoopSample	from, to;
	double		part;

	if (!CoopGetPlace(player, &from, &to, &part, TRUE) || !(to.flags & COOPFLAG_SAFE)) return FALSE;
	*pValid = POINT(to.validX, to.validY);
	*pGoal = GoalGet(player);
	if (*pGoal != -1)
	{
		*pPos = m_moveObject[*pGoal].posCurrent;
		return TRUE;
	}
	return BringFindPlayer(player, &to, pPos, pValid);
}

void CDecor::IdleEnd()
{
	POINT	place[MAXPLACE], pos, valid;
	BOOL	bValid[MAXPLACE], bPower = FALSE, bOld = FALSE;
	BOOL*	pState[NBIDLESTATE];
	int		i, nb, goal = -1;

	if (!CoopGetOption(COOPOPTION_WARP) || !IdleFindPlayer(WatchGetPlayer(), &pos, &valid, &goal))
	{
		goal = -1;
		bOld = IdleFindOld(&pos);
		if (!bOld)
		{
			nb = JoinPlaces(place, bValid);
			pos = JoinChoose(place, bValid, nb, m_blupiStartPos[GetStart()]);
		}
		valid = (bOld && JoinIsPlace(g_idle.valid, 0)) ? g_idle.valid : pos;
	}
	CoopSetIdle(FALSE);
	if (CoopIsWatching()) return;

	WatchReset();
	m_blupiPos = pos;
	m_blupiValidPos = valid;
	m_blupiPosHelico = pos;
	m_blupiPosMagic = pos;
	m_blupiDir = g_idle.dir;
	m_blupiRestart = FALSE;
	m_scrollPoint = pos;
	m_scrollAdd = POINT(0, 0);
	m_posDecor = GetPosDecor(pos);
	StopBlupi(TRUE);

	m_blupiPerso = g_idle.perso;
	m_blupiDynamite = g_idle.dynamite;
	m_blupiBullet = g_idle.bullet;
	IdleStates(pState);
	for (i = NBIDLEVEHICLE; i < NBIDLESTATE - 1; i++)
	{
		*pState[i] = g_idle.state[i] && g_idle.time > 0;
		bPower |= *pState[i];
	}
	m_blupiShield |= !bPower; // he can't know what is waiting for him there
	m_blupiTimeShield = bPower ? g_idle.time : JOINSHIELD;
	m_jauges[JAUGE_POWER].SetLevel(m_blupiTimeShield);
	m_jauges[JAUGE_POWER].SetHide(!bPower);
	m_blupiSuspend = bOld && g_idle.state[NBIDLESTATE - 1] && GetTypeBarre(pos) == 1;

	JoinAppear();
	g_bShareMine = TRUE;
	if (m_blupiHelico == VEHICLE_SUB && !SubIsPlace(pos)) m_blupiHelico = FALSE; // it stays where the water is
	if (m_blupiHelico == VEHICLE_SUB) PlaySound(SOUND_JEEPLOW, pos, TRUE);
	else if (m_blupiHelico || m_blupiOver)
	{
		if (!GoalIsPlace(pos, TRUE)) m_blupiAction = ACTION_MARCH; // he hovers
		PlaySound(SOUND_HELICOLOW, pos, TRUE);
	}
	if (m_blupiJeep || m_blupiTank) PlaySound(SOUND_JEEPLOW, pos, TRUE);
	if (goal != -1) GoalWait(goal, TRUE);
	g_bShareMine = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// The host

// At the end of a step, after CoopStep: does somebody wait for the state of the level? When the group is about to leave
// the level, he gets the next one with all the others (CoopStart).

void CDecor::JoinStep()
{
	static int	leave = 0;
	BYTE*		pState;
	int			player, size;

	leave = ShareIsLeaving() ? leave + 1 : 0;
	if (leave > 0 && leave < JOINLEAVE) return;
	while ((player = CoopGetEntering()) != -1)
	{
		pState = JoinSave(player, &size);
		if (pState == NULL) return;
		CoopSendState(player, pState, size);
		free(pState);
		if (CoopGetEntering() == player) return;
	}
}

BYTE* CDecor::JoinSave(int player, int* pSize)
{
	int		max = MAXSTATE;
	BYTE*	pData = (BYTE*)malloc(max);
	CState	state(pData, max, FALSE);
	POINT	place[MAXPLACE];
	BOOL	bValid[MAXPLACE];
	int		i, nb = JoinPlaces(place, bValid);

	state.Num(nb, 0, MAXPLACE);
	for (i = 0; i < nb; i++)
	{
		state.Num(bValid[i], FALSE, TRUE);
		state.Num(place[i].x, 0, g_celX * DIMOBJX - 1);
		state.Num(place[i].y, 0, g_celY * DIMOBJY - 1);
	}
	JoinState(&state);
	*pSize = state.GetSize();
	if (state.IsOK()) return pData;
	free(pData);
	return NULL;
}

// At first the places near the others, then their last safe places far away from them, then the safe places also if
// something is wrong with them now. If there is nothing better, he begins at pos, where the level begins.

POINT CDecor::JoinChoose(const POINT* pPlace, const BOOL* pValid, int nb, POINT pos)
{
	int		i, pass, first;

	for (i = 0, first = nb; i < nb; i++) first -= !pValid[i];
	for (pass = 0; pass < 5; pass++)
	{
		for (i = (pass == 2 || pass == 3) ? first : 0; i < ((pass < 2) ? first : nb); i++)
		{
			if (pass == 4 && !pValid[i]) continue;
			if (JoinIsPlace(pPlace[i], (pass == 4) ? 0 : 2 - pass % 2)) return pPlace[i];
		}
	}
	return pos;
}

/////////////////////////////////////////////////////////////////////////////
// Where he comes back after an accident

// In the original, he comes back at his last safe place (m_blupiValidPos). A saw that is switched off is one too. If
// another player or a switch with a timer switches it on while he is there, he would come back into the saw again and
// again, until he has no life left. So he comes back next to the saws then.

#define BACKFAR		30			// this far away. There can be up to 20 saws on each side of a switch
#define BACKUP		3			// one cell up counts like so many to the side: better not on something high above him. In the water: down
#define BACKSIZE	(2 * BACKFAR + 1)

// Is he in a saw that runs, or between two of them? It is the same with electric fields (electric.h), and where a fish that
// bites comes by.

BOOL CDecor::BackIsBad(POINT pos)
{
	if (FishIsWay(pos)) return TRUE;
	pos = GravityCellThen(pos);
	if (IsField(pos, FALSE)) return TRUE;
	return IsScie(pos) || (IsScie(POINT(pos.x - 8, pos.y)) && IsScie(POINT(pos.x + 8, pos.y)));
}

// Can he stand there? bSafe: and nothing else is waiting for him, see BattleGetRisk. bWater: he can also swim there.

BOOL CDecor::BackIsPlace(POINT pos, BOOL bSafe, BOOL bWater)
{
	int		icon = m_decor[(pos.x + DIMBLUPIX / 2) / DIMOBJX][pos.y / DIMOBJY].icon;

	if (icon == 378 || icon == 379 || icon == 317 || IsField(pos, TRUE)) return FALSE; // a saw, also one that is off at the moment, or a crusher
	icon = GravityFindWay(POINT(pos.x + DIMBLUPIX / 2, pos.y + DIMBLUPIY / 2), GRAVITY_NONE);
	if (bSafe && icon != GRAVITY_NONE && icon != GRAVITY_DOWN) return FALSE; // he would fall up or to the side, and nobody knows to where
	return StandIsPlace(pos, 1) && (!bSafe || BattleGetRisk(pos, bWater ? RISK_SWIM : -1) >= 0);
}

// The nearest place, without going through a wall.

BOOL CDecor::BackFind(POINT from, BOOL bSafe, POINT* pPos)
{
	static POINT	list[BACKSIZE * BACKSIZE];
	static BYTE		way[BACKSIZE][BACKSIZE];
	POINT	begin = { (from.x + DIMBLUPIX / 2) / DIMOBJX, from.y / DIMOBJY }, cel;
	int		side = (m_blupiDir == DIR_LEFT) ? 1 : -1; // where he has come from is better than the other side
	POINT	step[4] = { { side, 0 }, { -side, 0 }, { 0, 1 }, { 0, -1 } };
	int		i, k, dist, to, nb = 1;
	BYTE*	pWay;
	BOOL	bWater = (from.y >= 0 && from.y < (g_celY - 1) * DIMOBJY && (IsDeepWater(from) || IsSurfWater(from))); // he was swimming

	if (!IsValidCel(begin)) return FALSE;
	memset(way, 0xFF, sizeof(way));
	way[BACKFAR][BACKFAR] = 0;
	list[0] = begin;
	for (dist = 0; dist <= BACKFAR; dist++)
	{
		for (i = 0; i < nb; i++)
		{
			if (way[list[i].x - begin.x + BACKFAR][list[i].y - begin.y + BACKFAR] != dist) continue;
			*pPos = POINT(list[i].x * DIMOBJX + 2, list[i].y * DIMOBJY + BLUPIOFFY);
			if (BackIsPlace(*pPos, bSafe, bWater)) return TRUE;
			for (k = 0; k < 4; k++)
			{
				cel = POINT(list[i].x + step[k].x, list[i].y + step[k].y);
				to = dist + ((bWater ? step[k].y > 0 : step[k].y < 0) ? BACKUP : 1);
				if (to > BACKFAR || !IsValidCel(cel)) continue;
				pWay = &way[cel.x - begin.x + BACKFAR][cel.y - begin.y + BACKFAR];
				if (*pWay <= to || !StandIsPlace(POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + BLUPIOFFY), 0)) continue;
				if (*pWay == 0xFF) list[nb++] = cel;
				*pWay = (BYTE)to;
			}
		}
	}
	return FALSE;
}

// On his feet, he is taller than when he swims. If it was right under a ceiling, he would come back with his head in it: he
// is not in the water there, and can't move. In the second game, BlupiAdjust brings him out again, but the first game
// doesn't have that, and he was stuck for ever. So he comes back a little lower, in the water if possible. The way is so
// short that he always stays on the same side of a wall.

#define BACKMOVE	20

BOOL CDecor::BackOutOfWall(POINT* pPos)
{
	POINT	pos = *pPos;
	int		detectIcon = m_detectIcon;
	int		i, k;
	BOOL	bFree = FlyIsGhost() || IsDeepWater(pos) || IsSurfWater(pos) || !DecorDetect(BlupiRect(pos), FALSE);

	for (k = 0; k < 2 && !bFree; k++) // at first, only the places where he swims at once
	{
		for (i = 1; i <= BACKMOVE * 2 && !bFree; i++)
		{
			pos.y = pPos->y + ((i % 2) ? (i + 1) / 2 : -i / 2);
			bFree = !DecorDetect(BlupiRect(pos)) && (k == 1 || IsDeepWater(pos) || IsSurfWater(pos));
		}
	}
	if (bFree) *pPos = pos;
	m_detectIcon = detectIcon;
	return bFree;
}

// bValid: he goes to his last safe place. Otherwise, he comes back where the accident was.

void CDecor::BackPlace(BOOL bValid)
{
	POINT	place[MAXPLACE], pos;
	BOOL	bSafe[MAXPLACE];
	int		i;

	if (bValid || BackIsBad(m_blupiPos)) m_blupiPos = m_blupiValidPos;
	if (!BackIsBad(m_blupiPos))
	{
		pos = m_blupiValidPos;
		if (HasFirstRules() && !BackOutOfWall(&m_blupiPos) && BackOutOfWall(&pos) && !BackIsBad(pos)) m_blupiPos = pos;
		return;
	}

	if (!BackFind(m_blupiPos, TRUE, &pos) && !BackFind(m_blupiPos, FALSE, &pos))
	{
		pos = m_blupiStartPos[GetStart()];
		for (i = (CoopIsTogether() && !m_bMulti) ? JoinPlaces(place, bSafe) - 1 : -1; i >= 0; i--)
		{
			if (JoinIsPlace(place[i], 1)) pos = place[i]; // to another player
		}
	}
	m_blupiPos = m_blupiValidPos = pos;
	m_blupiFifoNb = 0; // the places before the accident can be on the saws too
}

/////////////////////////////////////////////////////////////////////////////
// The player who comes in

// The level is loaded, but no step was made. Returns FALSE if something is wrong with the state: the level can't be
// used any more then. bKeep: Blupi is already where he should be, see CDecor::CoopSaveTake.

BOOL CDecor::JoinLoad(const BYTE* pData, int size, BOOL bKeep)
{
	CState	state((BYTE*)pData, size, TRUE);
	POINT	place[MAXPLACE], pos;
	BOOL	bValid[MAXPLACE], bOwn;
	int		i, start, nb = 0;

	state.Num(nb, 0, MAXPLACE);
	for (i = 0; i < nb; i++)
	{
		state.Num(bValid[i], FALSE, TRUE);
		state.Num(place[i].x, 0, g_celX * DIMOBJX - 1);
		state.Num(place[i].y, 0, g_celY * DIMOBJY - 1);
	}
	JoinState(&state);
	if (!state.IsOK() || state.GetSize() != size) return FALSE;

	UpdateCaisse();
	PictureReset();
	m_pSound->StopSound(SOUND_DOOR); // the doors that were open from the beginning, see AdaptDoors
	for (i = 0; i < NBKEY; i++)
	{
		if (!CoopIsBattle() && ShareGetNb(KeyGetType(i)) > 0) m_blupiCle |= 1 << i;
	}
	if (bKeep) return TRUE;

	start = GetStart(&bOwn);
	if (bOwn && JoinIsPlace(m_blupiStartPos[start], 1)) pos = m_blupiStartPos[start]; // the level needs somebody there
	else pos = JoinChoose(place, bValid, nb, m_blupiPos);
	m_blupiPos = m_blupiValidPos = pos;
	m_blupiPosHelico = pos; // a teleporter there does not take him away at once
	m_scrollPoint = pos;
	m_posDecor = GetPosDecor(pos);

	if (CoopIsBattle()) // he only looks at the others
	{
		m_blupiFocus = FALSE;
		m_blupiAction = ACTION_HIDE;
		m_blupiPhase = 0;
		m_blupiIcon = -1;
		return TRUE;
	}
	m_blupiShield = TRUE; // he can't know what is waiting for him there
	m_blupiTimeShield = JOINSHIELD;
	m_blupiPosMagic = pos;
	return TRUE;
}
