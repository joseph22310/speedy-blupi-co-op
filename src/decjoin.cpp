// DecJoin.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "coop.h"
#include "decor.h"
#include "watch.h"
#include "share.h"
#include "step.h"

// Not in the original: a player comes into a level that is already running. See coop.h.

#define JOINVERSION		1			// of what JoinState writes
#define MAXSTATE		180000		// it has to fit into a message (LINK_MAXSURE)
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
	int			i, nb = 0, rank = -1;

	for (i = 0; i < MAXMOVEOBJECT && !pState->IsLoad(); i++) nb += (m_moveObject[i].type != 0);
	if (pState->IsLoad()) ZeroMemory(m_moveObject, sizeof(m_moveObject));
	pState->Num(nb, 0, MAXMOVEOBJECT);
	for (i = 0; i < nb && pState->IsOK(); i++)
	{
		for (rank++; !pState->IsLoad() && m_moveObject[rank].type == 0; rank++);
		pState->Num(rank, 0, MAXMOVEOBJECT - 1);
		pObject = &m_moveObject[rank];
		if (pState->IsLoad() && pObject->type != 0) pState->Fail();
		pState->Num(pObject->type, 1, TYPE_BOMBEDUO4);
		pState->Num(pObject->stepAdvance, 0, SHRT_MAX);
		pState->Num(pObject->stepRecede, 0, SHRT_MAX);
		pState->Num(pObject->timeStopStart, 0, SHRT_MAX);
		pState->Num(pObject->timeStopEnd, 0, SHRT_MAX);
		// A smoke or the like can be a bit outside.
		pState->Num(pObject->posStart.x, -10 * DIMOBJX, (MAXCELX + 10) * DIMOBJX);
		pState->Num(pObject->posStart.y, -10 * DIMOBJY, (MAXCELY + 10) * DIMOBJY);
		pState->Num(pObject->posEnd.x, -10 * DIMOBJX, (MAXCELX + 10) * DIMOBJX);
		pState->Num(pObject->posEnd.y, -10 * DIMOBJY, (MAXCELY + 10) * DIMOBJY);
		pState->Num(pObject->posCurrent.x, -10 * DIMOBJX, (MAXCELX + 10) * DIMOBJX);
		pState->Num(pObject->posCurrent.y, -10 * DIMOBJY, (MAXCELY + 10) * DIMOBJY);
		pState->Num(pObject->step, 0, STEP_RECEDE);
		pState->Num(pObject->time, -1, SHRT_MAX); // -1: a door that has just been opened
		pState->Num(pObject->phase, 0, SHRT_MAX);
		pState->Num(pObject->channel, 0, CHMAX);
		pState->Num(pObject->icon, -1, SHRT_MAX);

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
	static int	list[max(MAXCELX * MAXCELY, sizeof(m_balleTraj))];
	int			i, version = JOINVERSION, time = PictureTime();

	pState->Num(version, 0, 255);
	if (version != JOINVERSION) pState->Fail();
	pState->Num(time, 0, 0x7FFF);
	m_time = pState->IsLoad() ? time : m_time;
	pState->Num(m_nbTresor, 0, MAXMOVEOBJECT);
	pState->Num(m_totalTresor, 0, MAXMOVEOBJECT);
	pState->Num(m_bCheatDoors, FALSE, TRUE);
	for (i = 0; i < MAXTEAM; i++)
	{
		pState->Num(m_blupiStartPos[i].x, -DIMOBJX, MAXCELX * DIMOBJX - 1);
		pState->Num(m_blupiStartPos[i].y, -DIMOBJY, MAXCELY * DIMOBJY - 1);
		pState->Num(m_blupiStartDir[i], 0, 0xFF);
	}

	for (i = 0; i < MAXCELX * MAXCELY; i++) list[i] = m_decor[i / MAXCELY][i % MAXCELY].icon;
	pState->List(list, MAXCELX * MAXCELY, -1, MAXQUART - 1);
	for (i = 0; i < MAXCELX * MAXCELY && pState->IsLoad(); i++) m_decor[i / MAXCELY][i % MAXCELY].icon = (short)list[i];

	for (i = 0; i < sizeof(m_balleTraj); i++) list[i] = m_balleTraj[i];
	pState->List(list, sizeof(m_balleTraj), 0, 0xFF);
	for (i = 0; i < sizeof(m_balleTraj) && pState->IsLoad(); i++) m_balleTraj[i] = (byte)list[i];
	for (i = 0; i < sizeof(m_moveTraj); i++) list[i] = m_moveTraj[i];
	pState->List(list, sizeof(m_moveTraj), 0, 0xFF);
	for (i = 0; i < sizeof(m_moveTraj) && pState->IsLoad(); i++) m_moveTraj[i] = (byte)list[i];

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
		dist[i] = bNear ? abs(pos[i].x - middle.x) + abs(pos[i].y - middle.y) : rand();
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

	if (pos.x < 0 || pos.y < 0 || pos.x > MAXCELX * DIMOBJX - DIMBLUPIX || pos.y > MAXCELY * DIMOBJY - DIMBLUPIY || DecorDetect(rect)) return FALSE;
	if (m_mission == 10 && !m_bPrivate && ((m_nbTresor == 0 && pos.x > 212) || (m_nbTresor == 1 && pos.x > 788))) return FALSE; // see DrawInfo
	if (safe == 0) return TRUE;

	if (IsLave(pos) || IsPiege(pos) || IsGoutte(pos, TRUE) || IsScie(pos) || IsBlitz(pos, TRUE) || IsTemp(pos)) return FALSE;
	if (IsSwitch(pos, &cel) || IsBridge(pos, &cel) || IsTeleporte(pos) != -1) return FALSE;
	if (safe == 2 && (IsBalleTraj(pos) || IsMoveTraj(pos))) return FALSE;
	if (IsDeepWater(pos) || IsSurfWater(pos)) return TRUE;
	rect.top = pos.y + DIMBLUPIY - 2;
	rect.bottom = pos.y + DIMBLUPIY + 4;
	return DecorDetect(rect);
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

	if (!CoopIsWatching() || !LivesAreCounted() || ShareIsLeaving()) return;
	WatchHide(); // perhaps the last step was the one where he has lost his life
	nb = JoinPlaces(place, bValid);
	pos = JoinChoose(place, bValid, nb, m_blupiStartPos[0]);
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
	BYTE*	pData = (BYTE*)malloc(MAXSTATE);
	CState	state(pData, MAXSTATE, FALSE);
	POINT	place[MAXPLACE];
	BOOL	bValid[MAXPLACE];
	int		i, nb = JoinPlaces(place, bValid);

	state.Num(nb, 0, MAXPLACE);
	for (i = 0; i < nb; i++)
	{
		state.Num(bValid[i], FALSE, TRUE);
		state.Num(place[i].x, 0, MAXCELX * DIMOBJX - 1);
		state.Num(place[i].y, 0, MAXCELY * DIMOBJY - 1);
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
// The player who comes in

// The level is loaded, but no step was made. Returns FALSE if something is wrong with the state: the level can't be
// used any more then.

BOOL CDecor::JoinLoad(const BYTE* pData, int size)
{
	CState	state((BYTE*)pData, size, TRUE);
	POINT	place[MAXPLACE], pos;
	BOOL	bValid[MAXPLACE];
	int		i, nb = 0;

	state.Num(nb, 0, MAXPLACE);
	for (i = 0; i < nb; i++)
	{
		state.Num(bValid[i], FALSE, TRUE);
		state.Num(place[i].x, 0, MAXCELX * DIMOBJX - 1);
		state.Num(place[i].y, 0, MAXCELY * DIMOBJY - 1);
	}
	JoinState(&state);
	if (!state.IsOK() || state.GetSize() != size) return FALSE;

	UpdateCaisse();
	PictureReset();
	m_pSound->StopSound(SOUND_DOOR); // the doors that were open from the beginning, see AdaptDoors
	for (i = 0; i < 3; i++)
	{
		if (!CoopIsBattle() && ShareGetNb(TYPE_CLE1 + i) > 0) m_blupiCle |= 1 << i;
	}

	pos = JoinChoose(place, bValid, nb, m_blupiPos);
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
