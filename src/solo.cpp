// Solo.cpp
//

#include <windows.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include "cannon.h"
#include "chestdoor.h"
#include "coop.h"
#include "custom.h"
#include "decor.h"
#include "game.h"
#include "gravity.h"
#include "hubgame.h"
#include "jauge.h"
#include "misc.h"
#include "npc.h"
#include "paint.h"
#include "ghost.h"
#include "record.h"
#include "replay.h"
#include "solo.h"
#include "step.h"

// Not in the original, see solo.h.

extern CDecor*	g_pDecor;
extern BOOL		g_bQuiet;	// decor.cpp

/////////////////////////////////////////////////////////////////////////////
// The state of a level, as numbers of 4 bytes

#define MAXUNIT			(16000 + MAXCELX * MAXCELY + MAXTRAJ / 2 + (MAXMOVEOBJECT - OLDOBJECT) * (sizeof(MoveObject) / 4 + 2))
#define MAXCOLUMN		0x400
#define BLOCK			64		// so many numbers have one flag, if nothing of them has changed

typedef DWORD State[MAXUNIT];

static int		g_nbUnit = 0;		// depends on g_nbPlace, and on how large the level is
static int		g_unitPlace = 0;	// this was it
static POINT	g_unitDim;
static int		g_nbUnitFirst;		// so many are in the first recordings
static int		g_nbUnitSecond;		// so many are in those up to version 1.41
static int		g_nbUnitThird;		// and up to version 1.5
static int		g_nbUnitFourth;		// and up to version 1.72
static int		g_nbUnitFifth;		// and before there were hubs of the player
static int		g_nbColumn;
static WORD		g_column[MAXUNIT];	// numbers that mean the same have the same one
static WORD		g_row[MAXUNIT];		// so many places before, there is a similar one, or 0
static BOOL		g_bCell[MAXUNIT];
static BOOL		g_bSkipCell = FALSE;	// StateSave doesn't look at the blocks

static DWORD*	g_pMove;			// for the next one

#define STATESIZE		(g_nbUnit * sizeof(DWORD))

static int GetUnits(int size)
{
	return (size + 3) / 4;
}

static void MoveSave(void* pData, int size, int row, BOOL bCell)
{
	int		nb = GetUnits(size);

	if (!bCell || !g_bSkipCell)
	{
		g_pMove[nb - 1] = 0;
		memcpy(g_pMove, pData, size);
	}
	g_pMove += nb;
}

static void MoveLoad(void* pData, int size, int row, BOOL bCell)
{
	memcpy(pData, g_pMove, size);
	g_pMove += GetUnits(size);
}

static void MoveCount(void* pData, int size, int row, BOOL bCell)
{
	int		i, nb = GetUnits(size), nbColumn = bCell ? 1 : row / 4;

	for (i = 0; i < nb && g_nbUnit < MAXUNIT; i++)
	{
		g_column[g_nbUnit] = (WORD)(g_nbColumn + i % nbColumn);
		g_row[g_nbUnit] = (WORD)((i >= row / 4 && nb > row / 4) ? row / 4 : 0);
		g_bCell[g_nbUnit++] = bCell;
	}
	g_nbColumn += nbColumn;
}

// Only their pictures. The colors of the blocks don't change in a game: they come from the level, see SoloDress.

static void MoveCells(StateMove move, Grid<Cellule>* pCells)
{
	static FileCell	cell[MAXCELX * MAXCELY];
	int		i;

	if (move == MoveSave && !g_bSkipCell) CellWrite(cell, pCells->cell, pCells->GetNb());
	move(cell, pCells->GetNb() * sizeof(FileCell), g_celY * sizeof(FileCell), TRUE);
	if (move != MoveLoad) return;
	for (i = 0; i < pCells->GetNb(); i++) pCells->cell[i].icon = cell[i].icon;
}

#define STATE(name)			move(&name, sizeof(name), 4, FALSE)
#define STATEROW(name, row)	move(name, sizeof(name), row, FALSE)

// All that a step of a level reads, and what the picture of it shows. Not in it: what is only for several players or for
// the editor, the keys (they are recorded for themselves), and what only counts for this computer.

void CDecor::StateList(StateMove move)
{
	DWORD	chance = ChanceGet();
	int		i, jauge[3];

	MoveCells(move, &m_decor);
	MoveCells(move, &m_bigDecor);
	move(m_moveObject, g_nbPlace * sizeof(MoveObject), sizeof(MoveObject), FALSE);
	move(m_balleTraj, TRAJBYTEX * g_celY, 4, FALSE);
	move(m_moveTraj, TRAJBYTEX * g_celY, 4, FALSE);
	move(m_rankCaisse, g_nbPlace * sizeof(int), sizeof(int), FALSE);
	move(m_linkCaisse, g_nbPlace * sizeof(int), sizeof(int), FALSE);
	STATE(m_nbRankCaisse);
	STATE(m_nbLinkCaisse);
	STATE(m_lastKeyPress);
	STATE(m_posDecor);
	STATE(m_dimDecor);
	STATE(m_term);
	STATE(m_music);
	STATE(m_region);
	STATE(m_time);
	STATEROW(m_missionTitle, 4);
	STATE(m_blupiPos);
	STATE(m_blupiValidPos);
	STATE(m_blupiAction);
	STATE(m_blupiDir);
	STATE(m_blupiPhase);
	STATE(m_blupiVitesse);
	STATE(m_blupiIcon);
	STATE(m_blupiSec);
	STATE(m_blupiChannel);
	STATE(m_blupiVector);
	STATE(m_blupiTransport);
	STATE(m_blupiFocus);
	STATE(m_blupiAir);
	STATE(m_blupiHelico);
	STATE(m_blupiOver);
	STATE(m_blupiJeep);
	STATE(m_blupiTank);
	STATE(m_blupiSkate);
	STATE(m_blupiNage);
	STATE(m_blupiSurf);
	STATE(m_blupiVent);
	STATE(m_blupiSuspend);
	STATE(m_blupiJumpAie);
	STATE(m_blupiShield);
	STATE(m_blupiPower);
	STATE(m_blupiCloud);
	STATE(m_blupiHide);
	STATE(m_blupiInvert);
	STATE(m_blupiBalloon);
	STATE(m_blupiEcrase);
	STATE(m_blupiPosHelico);
	STATE(m_blupiPosMagic);
	STATE(m_blupiRestart);
	STATE(m_blupiFront);
	STATE(m_blupiBullet);
	STATE(m_blupiCle);
	STATE(m_blupiPerso);
	STATE(m_blupiDynamite);
	STATE(m_blupiNoBarre);
	STATE(m_blupiTimeShield);
	STATE(m_blupiTimeFire);
	STATE(m_blupiTimeNoAsc);
	STATE(m_blupiTimeMockery);
	STATE(m_blupiTimeOuf);
	STATE(m_blupiActionOuf);
	STATE(m_blupiFifoNb);
	STATEROW(m_blupiFifoPos, sizeof(POINT));
	STATEROW(m_blupiStartPos, sizeof(POINT));
	STATEROW(m_blupiStartDir, 4);
	STATE(m_startCoop);
	STATE(m_startTeams);
	STATE(m_bBattleLevel);
	STATEROW(m_notifText, 4);
	STATE(m_notifTime);
	for (i = 0; i < 2; i++)
	{
		jauge[0] = m_jauges[i].GetHide();
		jauge[1] = m_jauges[i].GetType();
		jauge[2] = m_jauges[i].GetLevel();
		STATE(jauge);
		m_jauges[i].SetHide(jauge[0] != FALSE);
		m_jauges[i].SetType(jauge[1]);
		m_jauges[i].SetLevel(jauge[2]);
	}
	STATE(m_blupiLevel);
	STATE(m_blupiEnergyUnused);
	STATE(m_bHelicoMarch);
	STATE(m_bHelicoStop);
	STATE(m_bJeepMarch);
	STATE(m_bJeepStop);
	STATE(m_bFoundCle);
	STATE(m_bPrivate);
	STATE(m_bCheatDoors);
	STATE(m_bSuperBlupi);
	STATE(m_bDrawSecret);
	STATE(m_mission);
	STATEROW(m_doors, 4);
	STATE(m_nbVies);
	STATE(m_nbTresor);
	STATE(m_totalTresor);
	STATE(m_goalPhase);
	STATE(m_detectIcon);
	STATE(m_scrollFollow);
	STATE(m_scrollPoint);
	STATE(m_scrollAdd);
	STATE(m_voyageIcon);
	STATE(m_voyageChannel);
	STATE(m_voyagePhase);
	STATE(m_voyageTotal);
	STATE(m_voyageStart);
	STATE(m_voyageEnd);
	STATE(m_decorAction);
	STATE(m_decorPhase);
	STATE(chance);
	STATE(g_levelStep);
	PictureState(move);
	BlupiState(move);
	LiftState(move);
	CheatState(move);
	WatchState(move);
	if (move == MoveCount) g_nbUnitFirst = g_nbUnit;
	CheatStateMore(move);
	if (move == MoveCount) g_nbUnitSecond = g_nbUnit;
	STATE(m_slimeGun);
	STATE(m_slimeRide);
	STATE(m_slimeOn);
	if (move == MoveCount) g_nbUnitThird = g_nbUnit;
	STATE(m_iceSpeed);
	STATE(m_iceAir);
	if (move == MoveCount) g_nbUnitFourth = g_nbUnit;
	GravityState(move);
	if (move == MoveCount) g_nbUnitFifth = g_nbUnit;
	HubState(move);
	ChanceSet(chance);
}

static void StateInit()
{
	if (g_unitPlace == g_nbPlace && g_unitDim.x == g_celX && g_unitDim.y == g_celY) return;
	g_unitPlace = g_nbPlace;
	g_unitDim = POINT(g_celX, g_celY);
	g_nbUnit = g_nbColumn = 0;
	g_pDecor->StateList(MoveCount);
}

static void StateSave(State state, BOOL bCells = TRUE)
{
	g_pMove = state;
	g_bSkipCell = !bCells;
	g_pDecor->StateList(MoveSave);
	g_bSkipCell = FALSE;
}

// The blocks of a large level are millions of bytes. Copying them for each picture would take too long: this is only done where
// a step begins and where it ends, and for each state that is recorded.

static BOOL IsWithCells(BOOL bEdge)
{
	return bEdge || !g_pDecor->IsBig();
}

static int GetNbCellUnit()
{
	return 2 * GetUnits(g_celX * g_celY * sizeof(FileCell)); // they come first
}

static void StateLoad(DWORD* state)
{
	g_pMove = state;
	g_pDecor->StateList(MoveLoad);
}

// For a moment, there is another level here: the one in the small picture of a saved game, see CEvent::ReadAll. Then the first one
// comes back from a file, and here is what such a file doesn't have, like the cheats.

static DWORD*	g_pHeld = NULL;
static int		g_nbHeld;

void CDecor::StateHold()
{
	StateInit();
	g_nbHeld = g_nbUnit;
	g_pHeld = (DWORD*)malloc(STATESIZE);
	if (g_pHeld != NULL) StateSave(g_pHeld);
}

void CDecor::StateRelease()
{
	StateInit();
	if (g_pHeld != NULL && g_nbHeld == g_nbUnit) StateLoad(g_pHeld);
	free(g_pHeld);
	g_pHeld = NULL;
}

// All of it, for a file (coopsave.h). pNb: so many numbers. Free it.

void* CDecor::StateTake(int* pNb)
{
	DWORD*	pData;

	StateInit();
	*pNb = g_nbUnit;
	pData = (DWORD*)malloc(STATESIZE);
	if (pData != NULL) StateSave(pData);
	return pData;
}

// Returns FALSE if it comes from a version that had something else in it. An older version can have less: that isn't there then,
// like gravity machines.

BOOL CDecor::StatePut(const void* pData, int nb)
{
	DWORD*	pState;

	StateInit();
	if (nb != g_nbUnit && nb != g_nbUnitFourth && nb != g_nbUnitFifth) return FALSE;
	pState = (DWORD*)calloc(STATESIZE, 1);
	if (pState == NULL) return FALSE;
	memcpy(pState, pData, nb * sizeof(DWORD));
	StateLoad(pState);
	free(pState);
	StateLimit();
	return TRUE;
}

// A file can come from somebody else. What isn't possible could lead out of a table.

#define LIMIT(value, from, to)	value = min(max(value, from), to)

static void LimitPos(POINT* pPos, int more)
{
	LIMIT(pPos->x, -more * DIMOBJX, (g_celX + more) * DIMOBJX);
	LIMIT(pPos->y, -more * DIMOBJY, (g_celY + more) * DIMOBJY);
}

// He can fall out of the level, but not to the side.

static void LimitBlupi(POINT* pPos)
{
	LIMIT(pPos->x, -DIMOBJX, g_celX * DIMOBJX);
	LIMIT(pPos->y, -5 * DIMOBJY, (g_celY + 20) * DIMOBJY);
}

void CDecor::StateLimit()
{
	MoveObject*	pObject;
	int			i;

	for (i = 0; i < g_celX * g_celY; i++)
	{
		if (!BlockIsKnown(m_decor[i / g_celY][i % g_celY].icon)) m_decor[i / g_celY][i % g_celY].icon = -1;
		LIMIT(m_bigDecor[i / g_celY][i % g_celY].icon, -1, MAXQUART - 1);
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		LIMIT(m_rankCaisse[i], 0, g_nbPlace - 1);
		LIMIT(m_linkCaisse[i], 0, g_nbPlace - 1);
		pObject = &m_moveObject[i];
		if (pObject->type == 0) continue; // in the files of the levels, the rest can be anything then
		LIMIT(pObject->type, 0, SCHAR_MAX * 2 + 1);
		LIMIT(pObject->channel, 0, CHMAX);
		LimitPos(&pObject->posStart, 10);
		LimitPos(&pObject->posEnd, 10);
		LimitPos(&pObject->posCurrent, 10);
		LIMIT(pObject->step, 0, STEP_RECEDE);
		LIMIT(pObject->time, -1, SHRT_MAX);
		LIMIT(pObject->phase, -1, SHRT_MAX);
		if (pObject->type == TYPE_CANNON) CannonCheck(pObject);
	}
	LIMIT(m_nbRankCaisse, 0, g_nbPlace);
	LIMIT(m_nbLinkCaisse, 0, g_nbPlace);
	LimitPos(&m_posDecor, 10);
	m_dimDecor.x = (m_dimDecor.x == 0) ? 0 : g_celX;
	m_dimDecor.y = (m_dimDecor.y == 0) ? 0 : g_celY;
	LIMIT(m_music, 0, 50);
	LIMIT(m_region, 0, REGION_FIRST + NBREGION_FIRST - 1);
	LIMIT(m_time, 0, 0x7fff);
	m_missionTitle[sizeof(m_missionTitle) - 1] = 0;
	LimitBlupi(&m_blupiPos);
	LimitBlupi(&m_blupiValidPos);
	LimitBlupi(&m_blupiPosHelico);
	LimitBlupi(&m_blupiPosMagic);
	LIMIT(m_blupiVector.x, -1000, 1000);
	LIMIT(m_blupiVector.y, -1000, 1000);
	LIMIT(m_blupiPhase, 0, 0xffffff);
	LIMIT(m_blupiVitesse.x, -DIMOBJX, DIMOBJX);
	LIMIT(m_blupiVitesse.y, -DIMOBJY, DIMOBJY);
	LIMIT(m_blupiTransport, -1, g_nbPlace - 1);
	LIMIT(m_blupiFifoNb, 0, sizeof(m_blupiFifoPos) / sizeof(m_blupiFifoPos[0]));
	for (i = 0; i < m_blupiFifoNb; i++) LimitBlupi(&m_blupiFifoPos[i]);
	for (i = 0; i < NBTEAM; i++) LimitPos(&m_blupiStartPos[i], 1);
	for (i = 0; i < MAXNOTIF; i++) m_notifText[i][sizeof(m_notifText[i]) - 1] = 0;
	LIMIT(m_mission, 0, 1000);
	LIMIT(m_nbVies, -1, 100);
	LIMIT(m_blupiBullet, 0, 1000);
	LIMIT(m_blupiPerso, 0, 1000);
	m_slimeGun = SlimeCheck(m_slimeGun);
	m_slimeRide = SlimeCheck(m_slimeRide);
	m_slimeOn = SlimeCheck(m_slimeOn);
	LIMIT(m_iceSpeed, -DIMOBJX * 16, DIMOBJX * 16);
	LimitPos(&m_scrollPoint, 10);
	LimitPos(&m_scrollAdd, 10);
	LimitPos(&m_voyageStart, 200); // it begins or ends at a counter, so it can be far away: it is only drawn
	LimitPos(&m_voyageEnd, 200);
	if (m_voyageIcon != -1) LIMIT(m_voyageTotal, 1, 100000);
	LIMIT(m_voyagePhase, 0, 100000);
	LIMIT(m_decorAction, 0, 100);
	LIMIT(m_decorPhase, 0, 100000);
}

/////////////////////////////////////////////////////////////////////////////
// What is in the file. In replay.cpp, each context has its own chances

enum { ITEM_STOP, ITEM_PART, ITEM_NEXT, ITEM_PICTURE, ITEM_KEYS, ITEM_SPEED, ITEM_STATE, ITEM_CHECK, ITEM_FROM, ITEM_LEVEL, ITEM_TALK, ITEM_DRESS, ITEM_MAX };

enum { WAY_SAME, WAY_ROW, WAY_LEFT, WAY_NEW };	// a number is like in the last state, like the one a row before, or the last one

#define PARTLONG		0xff

#define CONTEXTITEM		0				// + 4 * the last one, and if a step or its picture is complete
#define CONTEXTPART		0x100			// + the length of the part before
#define CONTEXTFIRST	0x200			// + that of the last part of the step before
#define CONTEXTKEYS		0x300			// + the ones before
#define CONTEXTNUMBER	0x400			// + the byte of a number
#define CONTEXTBLOCK	0x410			// + if it has changed the last time
#define CONTEXTWAY		0x420			// + 4 * how often it has changed, and how the one before was
#define CONTEXTWAYFIRST	0x440
#define CONTEXTCELLLOW	0x800			// + the cell before
#define CONTEXTCELLHIGH	0x900			// + the lower byte
#define CONTEXTCOLUMN	0x1000			// + 4 * the column, and the byte

typedef struct					// both sides know this
{
	int		last;				// item
	BOOL	bEnd;				// the last step is complete
	BOOL	bWait;				// its picture is not
	int		from;				// here the next part begins
	int		length;				// of the last part that is as long as from one picture to the next one
	int		rest;				// of the last part of a step
	BYTE	keys;
	State	base;				// the last state that was packed
	BYTE	change[MAXUNIT];	// a bit for each of the last states, if it had changed there
	BYTE	block[MAXUNIT / BLOCK + 1];
	int		nbUnit;				// those that are in it. The others stay 0
	BOOL	bFirst;
}
Coder;

static Coder	g_out, g_in;
static NpcTold	g_talkOut;		// what it has told about a conversation: see PutTalk

static void CoderInit(Coder* pCoder)
{
	ZeroMemory(pCoder, sizeof(Coder));
	pCoder->bEnd = TRUE;
	pCoder->bFirst = TRUE;
}

static int ItemContext(Coder* pCoder)
{
	return CONTEXTITEM + 4 * pCoder->last + (pCoder->bWait ? 2 : 0) + (pCoder->bEnd ? 1 : 0);
}

static void ItemDone(Coder* pCoder, int item)
{
	pCoder->last = item;
	if (item == ITEM_NEXT) pCoder->bWait = TRUE;
	if (item == ITEM_PICTURE) pCoder->bWait = FALSE;
}

static int PartContext(Coder* pCoder)
{
	return (pCoder->from == 0) ? CONTEXTFIRST + min(pCoder->rest / PARTUNIT, 0xff) : CONTEXTPART + min(pCoder->length / PARTUNIT, 0xff);
}

static void PartDone(Coder* pCoder, int to)
{
	if (to == STEPONE) pCoder->rest = STEPONE - pCoder->from;
	else if (pCoder->from != 0) pCoder->length = to - pCoder->from;
	pCoder->from = to % STEPONE;
	pCoder->bEnd = (to == STEPONE);
}

static int WayContext(Coder* pCoder, int unit, int way)
{
	if (pCoder->bFirst) return CONTEXTWAYFIRST + (g_bCell[unit] ? 4 : 0) + way;
	return CONTEXTWAY + 4 * (pCoder->change[unit] & 7) + way;
}

static int ByteContext(Coder* pCoder, int unit, int byte, DWORD value, DWORD before)
{
	if (!g_bCell[unit]) return CONTEXTCOLUMN + 4 * g_column[unit] + byte;
	if (byte & 1) return CONTEXTCELLHIGH + ((value >> (8 * (byte - 1))) & 0xff);
	return CONTEXTCELLLOW + ((byte == 0) ? (before >> 16) & 0xff : value & 0xff);
}

static void UnitDone(Coder* pCoder, int unit, DWORD value)
{
	pCoder->change[unit] = (BYTE)(pCoder->change[unit] << 1 | (value != pCoder->base[unit]));
}

/////////////////////////////////////////////////////////////////////////////
// Recording

static BOOL		g_bNew = FALSE;		// a level begins with the next step
static BOOL		g_bRun = FALSE;		// it runs, and is counted
static BOOL		g_bPack = FALSE;	// it is recorded
static BOOL		g_bArea;			// only doors
static int		g_gamer;
static BOOL		g_bSaved;
static char		g_name[COOP_NAME + 1] = "";
static State	g_known;			// how the level was when it was seen the last time
static State	g_now;
static int		g_speed;
static int		g_keys;
static int		g_step;
static int		g_check;			// the step of the last ITEM_STATE

// For the statistics.
static int		g_nbChest, g_nbKey;
static BOOL		g_bVehicle;
static POINT	g_pos;

static void PutItem(int item)
{
	PackByte(ItemContext(&g_out), (BYTE)item);
	ItemDone(&g_out, item);
}

static void PutNumber(int number, int nb)
{
	int		i;

	for (i = 0; i < nb; i++) PackByte(CONTEXTNUMBER + i, (BYTE)(number >> (8 * i)));
}

// g_now is the state from now on.

static void PutState(int item)
{
	DWORD	value, number;
	int		i, j, way = WAY_SAME, end;
	BOOL	bChange;

	PutItem(item);
	if (g_out.bFirst && (g_nbPlace > OLDOBJECT || g_pDecor->IsBig())) // an older version doesn't take it then
	{
		PutNumber(0, 2);
		if (g_pDecor->IsBig())
		{
			PutNumber(0, 2);
			PutNumber(g_celX, 2);
			PutNumber(g_celY, 2);
		}
		PutNumber(g_nbPlace, 2);
		PutNumber(g_nbUnit, 4);
	}
	else if (g_out.bFirst) PutNumber(g_nbUnit, 2);
	for (i = 0; i < g_nbUnit; i = end)
	{
		end = min(i + BLOCK, g_nbUnit);
		if (!g_out.bFirst)
		{
			bChange = (memcmp(&g_now[i], &g_out.base[i], (end - i) * sizeof(DWORD)) != 0);
			PackByte(CONTEXTBLOCK + g_out.block[i / BLOCK], (BYTE)bChange);
			g_out.block[i / BLOCK] = (BYTE)bChange;
			if (!bChange) continue;
		}
		for (; i < end; i++)
		{
			value = g_now[i];
			j = way;
			way = WAY_NEW;
			if (value == g_out.base[i]) way = WAY_SAME;
			else if (g_row[i] != 0 && value == g_now[i - g_row[i]]) way = WAY_ROW;
			else if (i > 0 && value == g_now[i - 1]) way = WAY_LEFT;
			PackByte(WayContext(&g_out, i, j), (BYTE)way);
			if (way == WAY_NEW)
			{
				number = (g_out.bFirst || g_bCell[i]) ? value : value - g_out.base[i];
				for (j = 0; j < 4; j++) PackByte(ByteContext(&g_out, i, j, number, (i > 0) ? g_now[i - 1] : 0), (BYTE)(number >> (8 * j)));
			}
			UnitDone(&g_out, i, value);
		}
	}
	memcpy(g_out.base, g_now, STATESIZE);
	g_out.bFirst = FALSE;
	g_check = g_step;
}

// Has something changed the level, but not its steps? bCheck: tells the state anyway.

static void Compare(BOOL bEdge, BOOL bCheck = FALSE)
{
	BOOL	bCells = IsWithCells(bEdge) || bCheck;
	int		first = bCells ? 0 : GetNbCellUnit();

	StateSave(g_now, bCells);
	if (memcmp(g_now + first, g_known + first, (g_nbUnit - first) * sizeof(DWORD)) == 0)
	{
		if (bCheck) PutState(ITEM_CHECK);
		return;
	}
	if (!bCells) StateSave(g_now);
	PutState(ITEM_STATE);
}

void SoloNew(int gamer, const char* pName, BOOL bSaved)
{
	SoloLeave(FALSE);
	g_bNew = TRUE;
	g_gamer = gamer;
	g_bSaved = bSaved;
	strncpy(g_name, pName, sizeof(g_name) - 1);
}

void SoloLeave(BOOL bGame)
{
	int		term = (g_pDecor != NULL) ? g_pDecor->IsTerminated() : 0;
	BOOL	bWon = (!g_bArea && term != 0 && term != -1 && term < HUBTERM);

	if (g_bRun)
	{
		if (bWon) RecordCount(STAT_LEVELSWON);
		if (g_bPack) PutItem(ITEM_STOP);
		RecordEnd();
		GhostLeave(bWon);
	}
	g_bNew = g_bRun = g_bPack = FALSE;
	if (bGame) RecordCloseSolo();
}

BOOL SoloIsRecording()
{
	return g_bPack;
}

void CDecor::SoloBegin()
{
	StateInit();
	g_bNew = FALSE;
	g_bRun = TRUE;
	g_bArea = (!m_bPrivate && (m_mission == COOP_HUB || m_mission % 10 == 0)) || HubIsHere();
	g_nbChest = m_nbTresor;
	g_nbKey = m_blupiCle;
	g_bVehicle = IsBlupiVehicle();
	g_pos = m_blupiPos;
	g_step = 0;
	g_speed = 0;
	g_keys = 0;
	g_bPack = RecordBeginSolo(GetGame(), GetSoloMission(), g_bArea, m_bPrivate ? m_missionTitle : "", g_name, GetIconColor());
	if (!g_bArea) RecordCount(STAT_LEVELS);
	if (!g_bArea) GhostBegin(g_gamer, g_name, g_bSaved);
	RecordChests(m_nbTresor, m_totalTresor);
	if (!g_bPack) return;
	CoderInit(&g_out);
	ZeroMemory(&g_talkOut, sizeof(g_talkOut));
	g_talkOut.bKnown = TRUE;
	if (m_bPrivate) PutLevel(g_gamer, GetSoloMission());
	if (m_bPrivate && g_bSaved) PutDress();
	StateSave(g_now);
	PutState(ITEM_STATE);
	memcpy(g_known, g_now, STATESIZE);
}

// A level of the editor is there as a file, too: the player can get it back from the recording, see CEvent::TakeLevel.

void CDecor::PutLevel(int gamer, int mission)
{
	BYTE*	pLevel;
	BYTE*	pPacked;
	BOOL	bOriginal;
	int		size;

	pLevel = CoopReadLevel(gamer, mission, &size, &bOriginal);
	if (pLevel == NULL) return;
	pPacked = LevelPack(pLevel, size, &size);
	free(pLevel);
	if (pPacked == NULL) return;
	PutItem(ITEM_LEVEL);
	PutNumber(size, 3);
	PackBlock(pPacked, size);
	free(pPacked);
}

// After a saved game, that file can be another one, or there is none any more. So what isn't in the state comes from the memory:
// this is also a level, but only SoloDress reads it.

void CDecor::PutDress()
{
	int		size;
	BYTE*	pLevel = MakeLevel(&size);
	BYTE*	pPacked;

	if (pLevel == NULL) return;
	pPacked = LevelPack(pLevel, size, &size);
	free(pLevel);
	if (pPacked == NULL) return;
	PutItem(ITEM_DRESS);
	PutNumber(size, 3);
	PackBlock(pPacked, size);
	free(pPacked);
}

static int GetNumber(int nb);

static BYTE* GetLevel(int* pSize)
{
	*pSize = GetNumber(3);
	return UnpackBlock(*pSize);
}

BYTE* SoloReadLevel(const BYTE* pData, int size, int* pSize)
{
	BYTE*	pPacked = NULL;
	BYTE*	pLevel;

	CoderInit(&g_in);
	if (UnpackOpen(pData, size) && UnpackByte(ItemContext(&g_in)) == ITEM_LEVEL) pPacked = GetLevel(pSize);
	UnpackShut();
	if (pPacked == NULL) return NULL;
	pLevel = LevelUnpack(pPacked, *pSize, pSize);
	free(pPacked);
	return pLevel;
}

// What he reads and answers doesn't belong to the rules, see npc.h: but whoever looks at the recording wants to see it, too.

static void PutTalk()
{
	NpcTold	now;

	NpcGetTold(&now);
	if (memcmp(&now, &g_talkOut, sizeof(now)) == 0) return;
	g_talkOut = now;
	PutItem(ITEM_TALK);
	PutNumber(now.bOn ? now.box + 2 : 0, 1); // 1: NPC_END
	PutNumber(now.answer | (now.said + 1) << 4, 1);
	PutNumber(now.place.x, 2);
	PutNumber(now.place.y, 2);
}

// The number of a level of the editor is like that in a game with others.

int CDecor::GetSoloMission()
{
	return m_mission + (m_bPrivate ? COOP_CUSTOM : 0);
}

int CDecor::GetKeys()
{
	return m_keyPress;
}

void SoloBefore()
{
	int		length;

	if (g_bNew && g_bStepBegin) g_pDecor->SoloBegin();
	if (!g_bPack) return;
	Compare(g_bStepBegin, g_bStepBegin && g_step >= g_check + SOLOCHECK);
	if (g_levelSpeed != g_speed)
	{
		g_speed = g_levelSpeed;
		PutItem(ITEM_SPEED);
		PutNumber(g_speed, 1);
	}
	if (g_pDecor->GetKeys() != g_keys)
	{
		g_keys = g_pDecor->GetKeys();
		PutItem(ITEM_KEYS);
		PackByte(CONTEXTKEYS + g_out.keys, (BYTE)g_keys);
		g_out.keys = (BYTE)g_keys;
	}
	PutTalk();
	if (g_stepFrom != g_out.from)
	{
		PutItem(ITEM_FROM);
		PutNumber(g_stepFrom, 2);
		g_out.from = g_stepFrom;
	}
	PutItem(ITEM_PART);
	length = g_stepTo - g_stepFrom;
	if (g_bStepEnd) length = 0;
	else if (length % PARTUNIT != 0 || length / PARTUNIT >= PARTLONG) length = PARTLONG;
	else length /= PARTUNIT;
	PackByte(PartContext(&g_out), (BYTE)length);
	if (length == PARTLONG) PutNumber(g_stepTo, 2);
	PartDone(&g_out, g_stepTo);
}

void SoloAfter()
{
	if (g_bPack)
	{
		StateSave(g_known, IsWithCells(g_bStepEnd));
		g_keys = g_pDecor->GetKeys();
	}
	if (g_bRun) GhostStep();
	if (!g_bRun || !g_bStepEnd) return;
	g_step++;
	g_pDecor->SoloCount();
	if (!RecordStepSolo()) g_bPack = FALSE;
}

// The pictures change something too, but usually only once for each step: see PictureEnd. If the game stands still, there
// can be many of them. Then the state is told when it goes on.

BOOL SoloPicture(BOOL bNext)
{
	if (!g_bPack || g_pDecor->GetPause() || (!bNext && !g_out.bWait)) return FALSE;
	Compare(FALSE);
	PutItem(bNext ? ITEM_NEXT : ITEM_PICTURE);
	return TRUE;
}

void SoloPictureDone()
{
	StateSave(g_known, IsWithCells(FALSE));
}

void CDecor::SoloCount()
{
	int		dx = abs(m_blupiPos.x - g_pos.x), dy = abs(m_blupiPos.y - g_pos.y), i;

	if (m_nbTresor > g_nbChest) RecordCount(STAT_CHESTS, m_nbTresor - g_nbChest);
	g_nbChest = m_nbTresor;
	RecordChests(m_nbTresor, m_totalTresor);
	for (i = 0; i < NBKEY; i++)
	{
		if ((m_blupiCle & ~g_nbKey) >> i & 1) RecordCount(STAT_KEYS);
	}
	g_nbKey = m_blupiCle;
	if (IsBlupiVehicle() && !g_bVehicle) RecordCount(STAT_VEHICLES);
	g_bVehicle = IsBlupiVehicle();
	if (dx < DIMOBJX && dy < DIMOBJY) RecordCount(STAT_WAY, max(dx, dy)); // not through a teleporter
	g_pos = m_blupiPos;
}

/////////////////////////////////////////////////////////////////////////////
// Playing

#pragma pack(push, 1)

typedef struct
{
	BYTE	item;
	BYTE	value;		// the keys, or the speed
	WORD	number;		// where a part ends. With a state: its number, see g_pChangeAt. The same with a conversation: g_pTalk
}
Event;

typedef struct
{
	int		unit;
	DWORD	value;
}
Change;

#pragma pack(pop)

typedef struct
{
	int		next, step, from, speed, keys;
	NpcTold	talk;
	DWORD	state[1];				// g_nbUnit, then the same for g_playBase
}
Point;

#define MAXPOINT		400			// in memory, to go back to them
#define POINTROOM		160000000	// but not more than this
#define MAXEVENT		0x2000000

static BYTE*	g_pData = NULL;
static BOOL		g_bOpen = FALSE;
static Event*	g_pEvent = NULL;
static int		g_nbEvent, g_maxEvent;
static Change*	g_pChange = NULL;
static int		g_nbChange, g_maxChange;
static int*		g_pChangeAt = NULL;	// where the changes of a state begin
static int		g_nbState, g_maxState;
static NpcTold*	g_pTalk = NULL;
static int		g_nbTalk, g_maxTalk;
static NpcTold	g_playTalk;
static Point*	g_pPoint[MAXPOINT];
static int		g_nbPoint = 0;
static int		g_maxPoint;
static int		g_pointWay;			// steps from one to the next one

static int		g_next;				// event
static int		g_playStep;
static int		g_playFrom;
static int		g_playSpeed;		// it was recorded with this one
static State	g_playBase;
static State	g_start, g_whole;
static int		g_wholeKeys;
static BOOL		g_bParts = FALSE;	// the step is shown in parts
static struct { int to; int keys; }	g_stepKeys[64];
static int		g_nbStepKeys;

static BYTE*	g_pDress = NULL;	// the level as a file, packed: see SoloDress
static int		g_dressSize;
static BOOL		g_bDressGame;		// it is from the memory, see PutDress

static int		g_showSpeed = SPEEDONE;
static BOOL		g_bShowStop = FALSE;

static BOOL Grow(void** ppData, int nb, int* pMax, int size)
{
	void*	pData;

	if (nb < *pMax) return TRUE;
	pData = realloc(*ppData, (*pMax * 2 + 1000) * size);
	if (pData == NULL) return FALSE;
	*ppData = pData;
	*pMax = *pMax * 2 + 1000;
	return TRUE;
}

static BOOL AddEvent(int item, int value, int number)
{
	Event	event = { (BYTE)item, (BYTE)value, (WORD)number };

	if (g_nbEvent >= MAXEVENT || !Grow((void**)&g_pEvent, g_nbEvent, &g_maxEvent, sizeof(Event))) return FALSE;
	g_pEvent[g_nbEvent++] = event;
	return TRUE;
}

static int GetNumber(int nb)
{
	int		i, number = 0;

	for (i = 0; i < nb; i++) number |= UnpackByte(CONTEXTNUMBER + i) << (8 * i);
	return number;
}

static BOOL GetState(int item)
{
	static State	now;
	DWORD	value, number;
	POINT	dim;
	int		i, j, way = WAY_SAME, end, nbPlace;
	BOOL	bChange;

	if (g_in.bFirst)
	{
		g_in.nbUnit = GetNumber(2);
		if (g_in.nbUnit == 0)
		{
			nbPlace = GetNumber(2);
			if (nbPlace == 0)
			{
				dim.x = GetNumber(2);
				dim.y = GetNumber(2);
				if (!LevelIsDim(dim)) return FALSE;
				g_pDecor->SetCells(dim);
				nbPlace = GetNumber(2);
				if (nbPlace < OLDOBJECT) return FALSE;
			}
			else if (nbPlace <= OLDOBJECT) return FALSE;
			if (nbPlace > MAXMOVEOBJECT) return FALSE;
			g_pDecor->SetPlaces(nbPlace);
			StateInit();
			g_in.nbUnit = GetNumber(4);
		}
		if (g_in.nbUnit != g_nbUnit && g_in.nbUnit != g_nbUnitFirst && g_in.nbUnit != g_nbUnitSecond && g_in.nbUnit != g_nbUnitThird && g_in.nbUnit != g_nbUnitFourth && g_in.nbUnit != g_nbUnitFifth) return FALSE;
	}
	if (!Grow((void**)&g_pChangeAt, g_nbState, &g_maxState, sizeof(int)) || g_nbState == 0xffffff) return FALSE;
	g_pChangeAt[g_nbState] = g_nbChange;
	if (!AddEvent(item, g_nbState >> 16, g_nbState & 0xffff)) return FALSE;
	g_nbState++;
	memcpy(now, g_in.base, STATESIZE);
	for (i = 0; i < g_in.nbUnit; i = end)
	{
		end = min(i + BLOCK, g_in.nbUnit);
		if (!g_in.bFirst)
		{
			bChange = UnpackByte(CONTEXTBLOCK + g_in.block[i / BLOCK]);
			if (bChange > TRUE) return FALSE;
			g_in.block[i / BLOCK] = (BYTE)bChange;
			if (!bChange) continue;
		}
		for (; i < end; i++)
		{
			way = UnpackByte(WayContext(&g_in, i, way));
			value = g_in.base[i];
			if (way == WAY_ROW && g_row[i] != 0) value = now[i - g_row[i]];
			else if (way == WAY_LEFT && i > 0) value = now[i - 1];
			else if (way == WAY_NEW)
			{
				number = 0;
				for (j = 0; j < 4; j++) number |= UnpackByte(ByteContext(&g_in, i, j, number, (i > 0) ? now[i - 1] : 0)) << (8 * j);
				value = (g_in.bFirst || g_bCell[i]) ? number : g_in.base[i] + number;
			}
			else if (way != WAY_SAME) return FALSE;
			UnitDone(&g_in, i, value);
			now[i] = value;
			if (value == g_in.base[i]) continue;
			if (!Grow((void**)&g_pChange, g_nbChange, &g_maxChange, sizeof(Change))) return FALSE;
			g_pChange[g_nbChange].unit = i;
			g_pChange[g_nbChange++].value = value;
		}
	}
	memcpy(g_in.base, now, STATESIZE);
	g_in.bFirst = FALSE;
	return TRUE;
}

static BOOL GetTalk()
{
	NpcTold	talk;
	int		box, answer;

	ZeroMemory(&talk, sizeof(talk));
	box    = GetNumber(1);
	answer = GetNumber(1);
	talk.bKnown  = TRUE;
	talk.place.x = GetNumber(2);
	talk.place.y = GetNumber(2);
	if (box != 0)
	{
		talk.bOn    = TRUE;
		talk.box    = box - 2;
		talk.answer = answer & 0xf;
		talk.said   = (answer >> 4) - 1;
	}
	if (talk.box >= MAXNPCBOX || talk.answer >= MAXNPCANSWER || talk.said >= MAXNPCANSWER || g_nbTalk > 0xffffff) return FALSE;
	if (!Grow((void**)&g_pTalk, g_nbTalk, &g_maxTalk, sizeof(NpcTold))) return FALSE;
	g_pTalk[g_nbTalk] = talk;
	if (!AddEvent(ITEM_TALK, g_nbTalk >> 16, g_nbTalk & 0xffff)) return FALSE;
	g_nbTalk++;
	return TRUE;
}

static BOOL Unpack(int last)
{
	int		item, number, step = 0;

	while (TRUE)
	{
		item = UnpackByte(ItemContext(&g_in));
		if (UnpackIsOver() || (g_nbEvent == 0 && item != ITEM_STATE && item != ITEM_LEVEL && item != ITEM_DRESS)) return FALSE;
		ItemDone(&g_in, min(item, ITEM_MAX - 1));
		switch (item)
		{
		case ITEM_STOP:
			return step == last;

		case ITEM_PART:
			number = UnpackByte(PartContext(&g_in));
			number = (number == 0) ? STEPONE : (number == PARTLONG) ? GetNumber(2) : g_in.from + number * PARTUNIT;
			if (number <= g_in.from || number > STEPONE) return FALSE;
			PartDone(&g_in, number);
			if (number == STEPONE) step++;
			if (step > last || !AddEvent(item, 0, number)) return FALSE;
			break;

		case ITEM_NEXT:
		case ITEM_PICTURE:
			if (!AddEvent(item, 0, 0)) return FALSE;
			break;

		case ITEM_KEYS:
			g_in.keys = UnpackByte(CONTEXTKEYS + g_in.keys);
			if (!AddEvent(item, g_in.keys, 0)) return FALSE;
			break;

		case ITEM_SPEED:
			number = GetNumber(1);
			if (number < SPEEDONE || !AddEvent(item, number, 0)) return FALSE;
			break;

		case ITEM_FROM:
			g_in.from = GetNumber(2);
			if (g_in.from >= STEPONE || !AddEvent(item, 0, g_in.from)) return FALSE;
			break;

		case ITEM_TALK:
			if (!GetTalk()) return FALSE;
			break;

		case ITEM_STATE:
		case ITEM_CHECK:
			if (!GetState(item)) return FALSE;
			break;

		case ITEM_LEVEL: // see SoloReadLevel
		case ITEM_DRESS:
			if (g_nbEvent != 0) return FALSE;
			free(g_pDress);
			g_pDress = GetLevel(&g_dressSize);
			if (g_pDress == NULL) return FALSE;
			g_bDressGame = (item == ITEM_DRESS);
			break;

		default:
			return FALSE;
		}
	}
}

BOOL SoloOpen(BYTE* pData, int size, int last)
{
	BOOL	bOK;

	SoloShut();
	g_pDecor->SetCells(POINT(OLDCELX, OLDCELY));
	g_pDecor->SetPlaces(OLDOBJECT);
	StateInit();
	g_pData = pData;
	g_nbEvent = g_nbChange = g_nbState = g_nbTalk = 0;
	CoderInit(&g_in);
	bOK = UnpackOpen(pData, size) && Unpack(last);
	UnpackShut();
	if (!bOK)
	{
		SoloShut();
		return FALSE;
	}
	g_maxPoint = min(MAXPOINT, POINTROOM / (int)(sizeof(Point) + 2 * STATESIZE));
	g_pointWay = max(SOLOCHECK, last / g_maxPoint + 1);
	g_bOpen = TRUE;
	g_showSpeed = SPEEDONE;
	g_bShowStop = FALSE;
	g_pDecor->SoloDress();
	g_pDecor->SoloRewind();
	return TRUE;
}

void SoloShut()
{
	for (; g_nbPoint > 0; g_nbPoint--) free(g_pPoint[g_nbPoint - 1]);
	if (g_pData != NULL) free(g_pData);
	if (g_pEvent != NULL) free(g_pEvent);
	if (g_pChange != NULL) free(g_pChange);
	if (g_pChangeAt != NULL) free(g_pChangeAt);
	if (g_pTalk != NULL) free(g_pTalk);
	free(g_pDress);
	g_pDress = NULL;
	g_pData = NULL;
	g_pEvent = NULL;
	g_pChange = NULL;
	g_pChangeAt = NULL;
	g_pTalk = NULL;
	g_maxEvent = g_maxChange = g_maxState = g_maxTalk = 0;
	g_bOpen = FALSE;
}

BOOL SoloIsOpen()
{
	return g_bOpen;
}

int SoloGetStep()
{
	return g_playStep;
}

void SoloSpeed(int speed, BOOL bStop)
{
	g_showSpeed = speed;
	g_bShowStop = bStop;
}

int SoloGetSpeed()
{
	return g_showSpeed;
}

BOOL SoloIsStopped()
{
	return g_bOpen && g_bShowStop;
}

// The keys that were pressed at this moment of the last step.

int SoloGetKeys(int to)
{
	int		i;

	for (i = 0; i < g_nbStepKeys - 1 && g_stepKeys[i].to < to; i++);
	return (g_nbStepKeys > 0) ? g_stepKeys[i].keys : 0;
}

// What isn't in the state, because no step changes it: the colors of the blocks, those that nobody touches, the own music, and
// what the Blupis say. The levels of the game have nothing of it. Without this, the level that was here before would still have it.

void CDecor::SoloDress()
{
	POINT	dim = POINT(g_celX, g_celY);
	int		nbPlace = g_nbPlace, size, paint;
	BYTE*	pLevel = (g_pDress != NULL) ? LevelUnpack(g_pDress, g_dressSize, &size) : NULL;
	BOOL	bMulti = m_bMulti;

	m_bMulti = FALSE;
	if (pLevel != NULL && CoopCheckLevel(pLevel, size) && ReadLevel(pLevel, size) && g_celX == dim.x && g_celY == dim.y)
	{
		paint = LevelGetPaint(pLevel, size);
		if (paint != 0 && g_bDressGame) PaintRead(pLevel + paint, size - paint, m_decor.cell, m_bigDecor.cell, m_decor.GetNb(), TRUE); // also where there is no block at this moment
		GhostHide();
	}
	else InitDecor();
	free(pLevel);
	free(g_pDress);
	g_pDress = NULL;
	m_bMulti = bMulti;
	if (g_celX != dim.x || g_celY != dim.y)
	{
		SetCells(dim);
		CellClear(m_decor.cell, m_decor.GetNb());
		CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
	}
	SetPlaces(nbPlace);
	StateInit();
}

void CDecor::SoloRewind()
{
	ZeroMemory(g_playBase, sizeof(g_playBase));
	g_next = g_playStep = g_playFrom = 0;
	g_playSpeed = SPEEDONE;
	g_bParts = FALSE;
	m_keyPress = KEY_NONE;
	ZeroMemory(&g_playTalk, sizeof(g_playTalk));
	NpcTell(0, &g_playTalk);
	SoloState(&g_pEvent[g_next++]);
}

// The level is like it was then. If the rules are still the same, a check changes nothing.

void CDecor::SoloState(const void* pState)
{
	const Event*	pEvent = (const Event*)pState;
	int		state = (pEvent->value << 16) | pEvent->number;
	int		i, end = (state + 1 < g_nbState) ? g_pChangeAt[state + 1] : g_nbChange;

	for (i = g_pChangeAt[state]; i < end; i++) g_playBase[g_pChange[i].unit] = g_pChange[i].value;
	if (pEvent->item == ITEM_CHECK)
	{
		StateSave(g_now);
		if (memcmp(g_now, g_playBase, g_nbUnit * sizeof(DWORD)) == 0) return;
		SoloDifferent(g_now, g_playBase);
	}
	StateLoad(g_playBase);
	StateLimit();
}

// For the tests.

int		g_nbDifferent = 0;
int		g_differentUnit = -1;

void CDecor::SoloDifferent(const DWORD* pNow, const DWORD* pThen)
{
	int		i;

	g_nbDifferent++;
	for (i = 0; i < g_nbUnit && pNow[i] == pThen[i]; i++);
	g_differentUnit = i;
}

// What was between two parts.

void CDecor::SoloPrepare()
{
	const Event*	pEvent;

	for (; g_next < g_nbEvent && g_pEvent[g_next].item != ITEM_PART; g_next++)
	{
		pEvent = &g_pEvent[g_next];
		switch (pEvent->item)
		{
		case ITEM_NEXT:
			PictureBegin();
			break;
		case ITEM_PICTURE:
			StepSet(0, STEPONE);
			PictureEnd();
			break;
		case ITEM_KEYS:
			m_keyPress = pEvent->value;
			break;
		case ITEM_SPEED:
			g_playSpeed = pEvent->value;
			break;
		case ITEM_FROM:
			g_playFrom = pEvent->number;
			break;
		case ITEM_TALK:
			g_playTalk = g_pTalk[(pEvent->value << 16) | pEvent->number];
			NpcTell(0, &g_playTalk);
			break;
		case ITEM_STATE:
		case ITEM_CHECK:
			SoloState(pEvent);
			break;
		}
	}
}

// All parts of one step, after SoloPrepare.

void CDecor::SoloRun()
{
	int		speed = g_levelSpeed, from = g_stepFrom, to = g_stepTo;

	g_nbStepKeys = 0;
	do
	{
		SoloPrepare();
		if (g_next >= g_nbEvent) break;
		g_levelSpeed = g_playSpeed;
		StepSet(g_playFrom, g_pEvent[g_next].number);
		if (g_bStepBegin) g_levelStep = (g_levelStep + 1) & 0x7fff;
		if (g_nbStepKeys < sizeof(g_stepKeys) / sizeof(g_stepKeys[0]))
		{
			g_stepKeys[g_nbStepKeys].to = g_stepTo;
			g_stepKeys[g_nbStepKeys++].keys = m_keyPress;
		}
		MoveStep();
		g_playFrom = g_stepTo % STEPONE;
		g_next++;
	}
	while (!g_bStepEnd);
	g_levelSpeed = speed;
	StepSet(from, to);
	g_playStep++;
}

// From time to time, all is kept. So to go back it isn't necessary to begin with the first step again.

void CDecor::SoloKeep()
{
	Point*	pPoint;

	if (g_playStep != (g_nbPoint + 1) * g_pointWay || g_nbPoint >= g_maxPoint || g_playFrom != 0) return;
	pPoint = (Point*)malloc(sizeof(Point) + 2 * STATESIZE);
	if (pPoint == NULL) return;
	pPoint->next = g_next;
	pPoint->step = g_playStep;
	pPoint->from = g_playFrom;
	pPoint->speed = g_playSpeed;
	pPoint->keys = m_keyPress;
	pPoint->talk = g_playTalk;
	memcpy(pPoint->state + g_nbUnit, g_playBase, STATESIZE);
	StateSave(pPoint->state);
	g_pPoint[g_nbPoint++] = pPoint;
}

// The step that is shown is over, also if some of its parts were never shown.

void CDecor::SoloWhole()
{
	if (!g_bParts) return;
	StateLoad(g_whole);
	m_keyPress = g_wholeKeys;
	g_bParts = FALSE;
}

// Goes to this step. The sounds are off then.

void CDecor::SoloSeek(int step)
{
	const Point*	pPoint;
	int		i;

	SoloWhole();
	for (i = g_nbPoint - 1; i >= 0 && g_pPoint[i]->step > step; i--);
	pPoint = (i >= 0) ? g_pPoint[i] : NULL;
	if (step < g_playStep || (pPoint != NULL && pPoint->step > g_playStep))
	{
		if (pPoint == NULL) SoloRewind();
		else
		{
			g_next = pPoint->next;
			g_playStep = pPoint->step;
			g_playFrom = pPoint->from;
			g_playSpeed = pPoint->speed;
			memcpy(g_playBase, pPoint->state + g_nbUnit, STATESIZE);
			StateLoad((DWORD*)pPoint->state);
			m_keyPress = pPoint->keys;
			g_playTalk = pPoint->talk;
			NpcTell(0, &g_playTalk);
		}
	}
	while (g_playStep < step)
	{
		SoloKeep();
		SoloRun();
	}
}

// A sound that lasts, like that of a helicopter: it begins again if this level has it now.

void CDecor::SoloSounds(BOOL bOn)
{
	m_pSound->StopAllSounds();
	if (bOn) ChangePhase(m_phase);
}

// The part of a step that is shown now. The recorded one can have other parts: it is made first, as in MoveStepDemo.

void CDecor::MoveStepSolo()
{
	int		speed;

	if (g_bStepBegin)
	{
		SoloWhole();
		SoloKeep();
		SoloPrepare();
		g_bParts = !g_bStepEnd;
		if (g_bParts) StateSave(g_start);
		SoloRun();
		if (!g_bParts) return;
		StateSave(g_whole);
		g_wholeKeys = m_keyPress;
		StateLoad(g_start);
		g_levelStep = (g_levelStep + 1) & 0x7fff;
	}
	if (!g_bParts) return;
	if (g_bStepEnd)
	{
		SoloWhole();
		return;
	}
	m_keyPress = SoloGetKeys(g_stepTo);
	speed = g_levelSpeed;
	g_levelSpeed = g_playSpeed;
	g_bQuiet = TRUE;
	MoveStep();
	g_bQuiet = FALSE;
	g_levelSpeed = speed;
}
