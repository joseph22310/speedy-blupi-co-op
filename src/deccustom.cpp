// DecCustom.cpp
//

#include <windows.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "cannon.h"
#include "chestdoor.h"
#include "joint.h"
#include "paint.h"
#include "chest.h"
#include "coop.h"
#include "deccustom.h"
#include "decor.h"
#include "electric.h"
#include "event.h"
#include "gravity.h"
#include "dectables.h"
#include "game.h"
#include "hub.h"
#include "misc.h"
#include "npc.h"
#include "record.h"
#include "share.h"
#include "step.h"
#include "submarine.h"
#include "teleport.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: the rules of the items that only own levels have, see custom.h. Nothing in here does anything in
// a level without them.

extern CEvent*	g_pEvent;

#define SWARMMARK	30000		// see SwarmIs. No item of the editor waits that long (STEPMAX)

#define ISCOLOR(icon, first)	((icon) >= (first) && (icon) < (first) + NBCUSTOMCOLOR)

/////////////////////////////////////////////////////////////////////////////
// Which levels have them?

static void RemoveObject(MoveObject* pObject);

BOOL CustomIsBlock(int icon)
{
	return (icon >= ICON_CUSTOM && icon < MAXQUART) || ChestDoorIs(icon);
}

BOOL ShieldIsFirst(const MoveObject* pObject)
{
	return pObject->type == TYPE_SHIELD && pObject->icon >= ICON_SHIELDFIRST && pObject->icon < ICON_SHIELDFIRSTEND;
}

BOOL CustomIsObject(const MoveObject* pObject)
{
	if (ShieldIsFirst(pObject)) return TRUE;
	if (pObject->type >= TYPE_CUSTOM && pObject->type <= TYPE_CLE6) return TRUE;
	if (pObject->type == TYPE_CAISSE && pObject->icon == ICON_HEAVY) return TRUE;
	if (CustomIsNewestObject(pObject)) return TRUE;
	return SlimeGet(pObject) != 0;
}

// Only the versions after 1.64 know these.

BOOL CustomIsNewestBlock(int icon)
{
	return FieldIs(icon) || ChestDoorIs(icon) || CustomIsLatestBlock(icon);
}

// Only the versions after 1.72 know these.

BOOL CustomIsLatestBlock(int icon)
{
	return icon >= ICON_GRAVITY && icon < ICON_BLOCKEND;
}

// Only the versions after 1.73 know these: what was there before, but in other directions.

BOOL CustomIsTurnedBlock(int icon)
{
	return icon >= ICON_GRAVITYMORE && icon < ICON_BLOCKEND;
}

BOOL CustomIsTurnedObject(const MoveObject* pObject)
{
	return pObject->type == TYPE_CANNON || FireGet(pObject) != 0;
}

BOOL CustomIsNewestObject(const MoveObject* pObject)
{
	return pObject->type == TYPE_NPC || pObject->type == TYPE_HUBDOOR || ChestGetGroup(pObject) != 0 || ObjectGetKind(pObject) != 0 || BodyGet(pObject) != 0 || CustomIsTurnedObject(pObject);
}

// The versions up to 1.4 know none of them. Version 1.5 only doesn't know these, and what paint.h is about.

BOOL CustomIsNewBlock(int icon)
{
	return (icon >= ICON_ICE && icon < MAXQUART) || ChestDoorIs(icon);
}

BOOL CustomIsNewObject(const MoveObject* pObject)
{
	return (pObject->type >= TYPE_CLE4 && pObject->type <= TYPE_CLE6) || ShieldIsFirst(pObject) || ObjectGetRaw(pObject) != 0 || CustomIsNewestObject(pObject);
}

BOOL CDecor::CustomIsLevel()
{
	int		i;

	for (i = 0; i < g_celX * g_celY; i++)
	{
		if (CustomIsBlock(m_decor[i / g_celY][i % g_celY].icon)) return TRUE;
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0 && (CustomIsObject(&m_moveObject[i]) || ObjectGetDepth(&m_moveObject[i]) != 0)) return TRUE;
	}
	return PaintIsLevel();
}

// The same for a level as it is in a file, see decio.cpp.

#define NBFILECELL	(2 * LevelGetNbCell(pLevel))	// both kinds of blocks

BOOL CustomIsFile(const void* pLevel, int size)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel + sizeof(DescFile));
	int				i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsBlock(pCell[i].icon)) return TRUE;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (LevelGetObject((void*)pLevel, i)->type == 0) continue;
		if (CustomIsObject(LevelGetObject((void*)pLevel, i)) || ObjectGetDepth(LevelGetObject((void*)pLevel, i)) != 0) return TRUE;
	}
	return CustomIsNewFile(pLevel, size);
}

BOOL CustomIsNewFile(const void* pLevel, int size)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel + sizeof(DescFile));
	int				i;

	if (LevelGetPaint(pLevel, size) != 0) return TRUE;
	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsNewBlock(pCell[i].icon)) return TRUE;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (LevelGetObject((void*)pLevel, i)->type != 0 && CustomIsNewObject(LevelGetObject((void*)pLevel, i))) return TRUE;
	}
	return FALSE;
}

BOOL CustomIsNewestFile(const void* pLevel, int size)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel + sizeof(DescFile));
	TelePlace*		pList;
	int				i, nb;
	BOOL			bNewest;

	if (LevelGetNbObject(pLevel, size) > FULLOBJECT) return TRUE;
	nb = TeleCollectFile(pLevel, size, &pList);
	bNewest = TeleIsNewest(pList, nb);
	free(pList);
	if (bNewest) return TRUE;
	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsNewestBlock(pCell[i].icon)) return TRUE;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (LevelGetObject((void*)pLevel, i)->type != 0 && CustomIsNewestObject(LevelGetObject((void*)pLevel, i))) return TRUE;
	}
	return FALSE;
}

BOOL CustomIsLatestFile(const void* pLevel, int size)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel + sizeof(DescFile));
	int				i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsLatestBlock(pCell[i].icon)) return TRUE;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (LevelGetObject((void*)pLevel, i)->type == TYPE_HUBDOOR || CustomIsTurnedObject(LevelGetObject((void*)pLevel, i))) return TRUE;
	}
	return FALSE;
}

BOOL CustomIsTurnedFile(const void* pLevel, int size)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel + sizeof(DescFile));
	int				i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsTurnedBlock(pCell[i].icon)) return TRUE;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (CustomIsTurnedObject(LevelGetObject((void*)pLevel, i))) return TRUE;
	}
	return FALSE;
}

// Only the versions after 1.74 know these: a cannon that sees farther than usual, or not so far.

BOOL CustomIsFarObject(const MoveObject* pObject)
{
	return pObject->type == TYPE_CANNON && CannonGet(pObject, CANNON_FAR) != FARUSUAL;
}

static void RemoveTurned(MoveObject* pObject)
{
	if (pObject->type == TYPE_CANNON) pObject->type = 0;
	FireSet(pObject, 0);
}

// The same for version 1.73.

void CustomRemoveTurned(void* pLevel, int size)
{
	FileCell*	pCell = (FileCell*)((BYTE*)pLevel + sizeof(DescFile));
	int			i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsTurnedBlock(pCell[i].icon)) pCell[i].icon = -1;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++) RemoveTurned(LevelGetObject(pLevel, i));
}

void CustomRemoveLatest(void* pLevel, int size)
{
	FileCell*	pCell = (FileCell*)((BYTE*)pLevel + sizeof(DescFile));
	int			i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsLatestBlock(pCell[i].icon)) pCell[i].icon = -1;
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		if (LevelGetObject(pLevel, i)->type == TYPE_HUBDOOR) RemoveObject(LevelGetObject(pLevel, i));
		RemoveTurned(LevelGetObject(pLevel, i));
	}
}

// What an older version gets instead: nothing, or the door for 20 chests.

static short GetUsual(int icon)
{
	return ChestDoorIs(icon) ? DOORCHEST + NBDOORCHEST - 1 : -1;
}

static void RemoveObject(MoveObject* pObject)
{
	ObjectSetRaw(pObject, 0);
	ObjectSetDepth(pObject, 0);
	RemoveTurned(pObject);
	if (!CustomIsObject(pObject)) return;
	if (SlimeGet(pObject) != 0) SlimeSet(pObject, 0);
	else if (ChestGetGroup(pObject) != 0) ChestSetGroup(pObject, 0);
	else if (ShieldIsFirst(pObject)) pObject->icon -= ICON_SHIELDFIRST - 144; // the usual one
	else pObject->type = 0;
}

void CustomRemove(void* pLevel)
{
	FileCell*	pCell = (FileCell*)((BYTE*)pLevel + sizeof(DescFile));
	int			i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsBlock(pCell[i].icon)) pCell[i].icon = GetUsual(pCell[i].icon);
	}
	for (i = 0; i < OLDOBJECT; i++) RemoveObject(LevelGetObject(pLevel, i));
}

static void MakeUsual(MoveObject* pObject)
{
	if (pObject->type == TYPE_NPC || pObject->type == TYPE_HUBDOOR) pObject->type = 0;
	RemoveTurned(pObject);
	if (pObject->type == 0) return;
	if (ChestGetGroup(pObject) != 0) ChestSetGroup(pObject, 0);
	if (ObjectGetKind(pObject) != 0) ObjectSetRaw(pObject, 0);
	if (BodyGet(pObject) != 0) BodySet(pObject, 0);
}

// The same for a version up to 1.64.

void CustomRemoveNewest(void* pLevel, int size)
{
	FileCell*	pCell = (FileCell*)((BYTE*)pLevel + sizeof(DescFile));
	int			i;

	for (i = 0; i < NBFILECELL; i++)
	{
		if (CustomIsNewestBlock(pCell[i].icon)) pCell[i].icon = GetUsual(pCell[i].icon);
	}
	for (i = 0; i < LevelGetNbObject(pLevel, size); i++) MakeUsual(LevelGetObject(pLevel, i));
}

// In the editor, together with a host who has an older version. There is no menu for them then, but a piece can have some.

// bNew: his version is 1.5, so only the newer ones go. The other one is for a version up to 1.64.

void CDecor::CustomRemoveNewest()
{
	TelePlace*	pList;
	int			i, nb = TeleCollect(m_decor.cell, m_decor.GetNb(), &pList);

	if (TeleIsNewest(pList, nb))
	{
		for (i = 0; i < nb; i++) CellSetPaint(&m_decor.cell[pList[i].cell], 0);
	}
	free(pList);

	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (CustomIsNewestBlock(m_decor.cell[i].icon)) m_decor.cell[i].icon = GetUsual(m_decor.cell[i].icon);
		CellSetPaint(&m_decor.cell[i], CellGetPaint(&m_decor.cell[i]) & ~PAINT_LENGTH);
	}
	for (i = 0; i < g_nbPlace; i++) MakeUsual(&m_moveObject[i]);
}

void CDecor::CustomRemoveLatest()
{
	int		i;

	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (CustomIsLatestBlock(m_decor.cell[i].icon)) CellClear(&m_decor.cell[i], 1);
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == TYPE_HUBDOOR) RemoveObject(&m_moveObject[i]);
		RemoveTurned(&m_moveObject[i]);
	}
}

void CDecor::CustomRemoveTurned()
{
	int		i;

	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (CustomIsTurnedBlock(m_decor.cell[i].icon)) CellClear(&m_decor.cell[i], 1);
	}
	for (i = 0; i < g_nbPlace; i++) RemoveTurned(&m_moveObject[i]);
}

void CDecor::CustomRemoveFar()
{
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (CustomIsFarObject(&m_moveObject[i])) CannonSet(&m_moveObject[i], CANNON_FAR, FARUSUAL);
	}
}

void CDecor::CustomRemoveAll(BOOL bNew)
{
	int		i;

	CustomRemoveNewest();

	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (bNew ? CustomIsNewBlock(m_decor.cell[i].icon) : CustomIsBlock(m_decor.cell[i].icon)) m_decor.cell[i].icon = -1;
		CellSetPaint(&m_decor.cell[i], 0);
		CellSetPaint(&m_bigDecor.cell[i], 0);
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (!bNew) RemoveObject(&m_moveObject[i]);
		else if (m_moveObject[i].type >= TYPE_CLE4 && m_moveObject[i].type <= TYPE_CLE6) m_moveObject[i].type = 0;
		else ObjectSetRaw(&m_moveObject[i], 0);
		if (ShieldIsFirst(&m_moveObject[i])) m_moveObject[i].icon -= ICON_SHIELDFIRST - 144;
	}
}

/////////////////////////////////////////////////////////////////////////////
// A level begins

static int	g_slimeNow = 0;		// see SlimeUse

void CDecor::CustomInit()
{
	NpcReset();
	m_slimeGun = m_slimeRide = m_slimeOn = 0;
	m_iceSpeed = 0;
	m_iceAir = FALSE;
	GravityReset();
	m_teamAt = -1;
	g_slimeNow = 0;
}

void CDecor::CustomPrepare()
{
	MoveObject*	pObject;
	int			i;

	CustomInit();
	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_moveObject[i];
		if (pObject->type == TYPE_BOMBELEFT || pObject->type == TYPE_BOMBERIGHT) pObject->phase = Chance() % 23;
		if (pObject->type == TYPE_SAWMOVE) pObject->icon = ICON_SAWMOVE;
		if (pObject->type == TYPE_TIMED) pObject->icon = ICON_TIMED;
		if (pObject->type == TYPE_CANNON) CannonCheck(pObject);
		if (pObject->type == TYPE_CANNON || FireGet(pObject) != 0) pObject->phase = 0; // the steps to the next shot
	}
}

// These have a way, or another place where something goes to, but stay where they are.

BOOL CustomIsStill(const MoveObject* pObject)
{
	return pObject->type == TYPE_NESTBIRD || pObject->type == TYPE_NESTWASP || (pObject->type == TYPE_SAWMOVE && pObject->icon == ICON_SAWSTILL);
}

BOOL CustomIsText(int type)
{
	return type >= TYPE_SIGNTEXT && type <= TYPE_SIGNEND;
}

void CustomCheck(MoveObject* pObject)
{
	if (pObject->type == TYPE_NPC)
	{
		pObject->channel = CHBLUPI;
		pObject->icon    = 0;
		pObject->posEnd  = pObject->posStart;
		return;
	}
	if (pObject->type == TYPE_HUBDOOR)
	{
		HubCheck(pObject);
		return;
	}
	SlimeSet(pObject, SlimeGet(pObject));
	FireSet(pObject, FireGet(pObject));
	if (pObject->type == TYPE_CANNON) CannonCheck(pObject);
	if (pObject->type == TYPE_TIMED || NestIs(pObject->type)) pObject->timeStopEnd = min(max(pObject->timeStopEnd, 1), TIMEDMAX);
	if (pObject->type == TYPE_OISEAU || pObject->type == TYPE_GUEPE) pObject->timeStopStart = min(pObject->timeStopStart, SWARMMARK - 1); // see NestIsBird and SwarmIs
}

// Blupi doesn't touch them. So they must not hide what is behind them, see CDecor::MoveObjectDetect.

BOOL CustomIsBehind(int type)
{
	return (type >= TYPE_SAWMOVE && type <= TYPE_SIGNEND) || type == TYPE_NPC || type == TYPE_HUBDOOR || type == TYPE_CANNON;
}

// The keys that this level can have, for the cheat with all keys. The usual ones are always among them.

int CDecor::KeyGetAll()
{
	int		i, rank, keys = (1 << NBKEYUSUAL) - 1;

	for (i = 0; i < g_celX * g_celY; i++)
	{
		rank = DoorGetKey(m_decor[i / g_celY][i % g_celY].icon);
		if (rank != -1) keys |= 1 << rank;
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		rank = KeyGetRank(m_moveObject[i].type);
		if (rank != -1) keys |= 1 << rank;
	}
	return keys;
}

/////////////////////////////////////////////////////////////////////////////
// Colored water, and air bubbles

BOOL WaterIs(int icon)
{
	return WaterIsDeep(icon) || WaterIsSurf(icon);
}

#define AIRNEAR		40		// from Blupi to the middle of the bubbles

// How many cells with water are above this one? It counts too.

int CDecor::AirGetHeight(POINT cel)
{
	int		y;

	if (!IsValidCel(cel)) return 0;
	for (y = cel.y; y >= 0 && WaterIs(m_decor[cel.x][y].icon); y--);
	return cel.y - y;
}

BOOL CDecor::AirIsHere(POINT pos)
{
	POINT	cel;
	int		i, y = pos.y / DIMOBJY;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_AIR || abs(m_moveObject[i].posStart.x + DIMOBJX / 2 - pos.x) > AIRNEAR) continue;
		cel = ObjectGetCel(m_moveObject[i].posStart);
		if (y <= cel.y && y > cel.y - AirGetHeight(cel)) return TRUE;
	}
	return FALSE;
}

// The original takes 1 every 5 steps, in any water.

void CDecor::AirUse()
{
	static const int	high[3] = { 10, 30, 50 };
	POINT				pos = POINT(m_blupiPos.x + DIMBLUPIX / 2, m_blupiPos.y);
	int					i, icon, use = 1, before = m_blupiLevel;

	for (i = 0; i < 3; i++)
	{
		if (!IsValidCel(POINT(pos.x / DIMOBJX, (pos.y + high[i]) / DIMOBJY))) continue;
		icon = m_decor[pos.x / DIMOBJX][(pos.y + high[i]) / DIMOBJY].icon;
		if (!WaterIs(icon)) continue;
		switch (WaterGetColor(icon))
		{
		case WATER_HALF:	use = 2; break;
		case WATER_QUARTER:	use = 4; break;
		case WATER_DOUBLE:	use = (GetRuleTime() % 10 == 0) ? 1 : 0; break;
		case WATER_AIR:		use = -10; break;
		}
		if (AirIsHere(POINT(pos.x, pos.y + high[i]))) use -= 25;
		break;
	}
	m_blupiLevel = min(max(before - use, 0), 100);
	if (before > 25 && m_blupiLevel <= 25) m_jauges[JAUGE_AIR].SetType(1);
	if (before <= 25 && m_blupiLevel > 25) m_jauges[JAUGE_AIR].SetType(2);
}

#define AIRSPEED	4		// in a step
#define AIRGAP		23		// from one bubble to the next one

// They are in front of the water.

void CDecor::AirDraw(POINT posDecor)
{
	MoveObject*	pObject;
	POINT		cel, pos;
	double		time, up;
	int			i, j, way, nb;

	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_moveObject[i];
		if (pObject->type != TYPE_AIR || pObject->posStart.x < posDecor.x - DIMOBJX || pObject->posStart.x > posDecor.x + g_viewDim.x || pObject->posStart.y < posDecor.y - DIMOBJY) continue;
		cel = ObjectGetCel(pObject->posStart);
		way = AirGetHeight(cel) * DIMOBJY - 24;
		if (way <= 0) continue;
		nb = way / AIRGAP + 1;
		time = pObject->phase + (double)g_levelClock / STEPONE;
		for (j = 0; j < nb; j++)
		{
			up = fmod(time * AIRSPEED + j * AIRGAP, nb * AIRGAP);
			if (up > way) continue;
			pos.x = pObject->posStart.x + (int)(sin(up / 19 + j * 2 + cel.x) * 9) + j * 37 % 17 - 8 - posDecor.x;
			pos.y = pObject->posStart.y + DIMOBJY / 2 - 14 - (int)up - posDecor.y;
			if (pos.y < -DIMOBJY || pos.y > g_viewDim.y) continue;
			m_pPixmap->QuickIcon(CHOBJECT, table_blup[(j * 7 + (int)(up / 12)) % 20], pos);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// Slime with another color. It is told to a new object by who makes it (SlimeUse). For a shot and what comes from it, the
// color is in stepRecede, because it never comes back. What makes shots has it in timeStopEnd, together with the
// time that it stops at the end of its way.

#define SLIMESHOT	100
#define SLIMESTOP	1000

SlimeUse::SlimeUse(int slime)
{
	m_before = g_slimeNow;
	g_slimeNow = slime;
}

SlimeUse::~SlimeUse()
{
	g_slimeNow = m_before;
}

static BOOL IsShot(int type)
{
	return type == TYPE_BALLE || type == TYPE_GLU || type == TYPE_SPLOUTCH1 || type == TYPE_SPLOUTCH2 || type == TYPE_SPLOUTCH3;
}

static BOOL IsGun(int type)
{
	return type == TYPE_HELICO || type == TYPE_TANK || type == TYPE_BULLET;
}

BOOL BodyHas(int type)
{
	return type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK || type == TYPE_CANNON;
}

BOOL SlimeHas(int type)
{
	return IsShot(type) || IsGun(type) || BodyHas(type);
}

BOOL BodyCan()
{
	return !JointIsHere() || JointIsNewest();
}

// Both colors with 16 bits each, see PAINT_BOTH.

static DWORD Shorten(DWORD color)
{
	return ((color >> 16 & 0xFF) * 31 + 127) / 255 << 11 | ((color >> 8 & 0xFF) * 63 + 127) / 255 << 5 | ((color & 0xFF) * 31 + 127) / 255;
}

static DWORD Lengthen(DWORD part)
{
	return PAINT_ON | ((part >> 11 & 31) * 255 + 15) / 31 << 16 | ((part >> 5 & 63) * 255 + 31) / 63 << 8 | ((part & 31) * 255 + 15) / 31;
}

DWORD BodyRound(DWORD color)
{
	return Lengthen(Shorten(color));
}

static DWORD GetBoth(const MoveObject* pObject)
{
	return ObjectGetRaw(pObject) << 5 | (max(pObject->timeStopEnd, 0) / SLIMESTOP & 31);
}

static void SetBoth(MoveObject* pObject, DWORD body, int slime)
{
	DWORD	raw, both;
	int		more;

	slime = SlimeCheck(slime);
	more = (slime & PAINT_ON) ? 0 : slime;
	raw  = slime & PAINT_ON ? slime : 0;
	if ((body & PAINT_ON) && (slime & PAINT_ON))
	{
		both = Shorten(body) << 16 | Shorten(slime);
		raw  = PAINT_BOTH | both >> 5;
		more = both & 31;
	}
	else if (body & PAINT_ON) raw = PAINT_BODY | (body & 0xFFFFFF);
	ObjectSetRaw(pObject, raw);
	pObject->timeStopEnd = max(pObject->timeStopEnd, 0) % SLIMESTOP + more * SLIMESTOP;
}

DWORD BodyGet(const MoveObject* pObject)
{
	DWORD	raw;

	if (!BodyHas(pObject->type)) return 0;
	raw = ObjectGetRaw(pObject);
	if (raw & PAINT_BOTH) return Lengthen(GetBoth(pObject) >> 16);
	return (raw & PAINT_BODY) ? PAINT_ON | (raw & 0xFFFFFF) : 0;
}

void BodySet(MoveObject* pObject, DWORD paint)
{
	if (BodyHas(pObject->type)) SetBoth(pObject, paint, SlimeGet(pObject));
}

int SlimeGet(const MoveObject* pObject)
{
	DWORD	raw;
	int		slime = 0;

	if (!SlimeHas(pObject->type)) return 0;
	raw = ObjectGetRaw(pObject);
	if (raw & PAINT_BOTH) return Lengthen(GetBoth(pObject) & 0xFFFF);
	if (raw & PAINT_ON) return SlimeCheck(raw); // any color
	if (IsShot(pObject->type)) slime = pObject->stepRecede - SLIMESHOT;
	else if (IsGun(pObject->type) || BodyHas(pObject->type)) slime = pObject->timeStopEnd / SLIMESTOP;
	return (slime > 0 && slime < NBSLIME) ? slime : 0;
}

void SlimeSet(MoveObject* pObject, int slime)
{
	if (!SlimeHas(pObject->type) || ObjectGetKind(pObject) != 0) return; // a submarine has no slime
	if (BodyHas(pObject->type))
	{
		SetBoth(pObject, BodyGet(pObject), slime);
		return;
	}
	slime = SlimeCheck(slime);
	ObjectSetRaw(pObject, (slime & PAINT_ON) ? slime : 0);
	if (slime & PAINT_ON) slime = 0;
	if (IsShot(pObject->type)) pObject->stepRecede = (slime == 0) ? 1 : SLIMESHOT + slime;
	else if (IsGun(pObject->type)) pObject->timeStopEnd = pObject->timeStopEnd % SLIMESTOP + slime * SLIMESTOP;
}

void SlimeStart(MoveObject* pObject)
{
	if (g_slimeNow != 0) SlimeSet(pObject, g_slimeNow);
	if (pObject->type == TYPE_TENTACULE && (g_slimeNow & PAINT_ON)) ObjectSetRaw(pObject, g_slimeNow);
}

// The slime that the slime creature consists of. Its color is that of its picture.

int SlimeGetCreature(const MoveObject* pObject)
{
	DWORD	paint = (pObject->type == TYPE_CREATURE) ? ObjectGetPaint(pObject) : 0;

	return (paint & PAINT_ON) ? SlimeCheck(paint) : 0;
}

static BOOL ObjectHasColor(int type)
{
	return IsGun(type) || BodyHas(type);
}

int SlimeGetStop(const MoveObject* pObject)
{
	return ObjectHasColor(pObject->type) ? pObject->timeStopEnd % SLIMESTOP : pObject->timeStopEnd;
}

void SlimeSetStop(MoveObject* pObject, int stop)
{
	pObject->timeStopEnd = ObjectHasColor(pObject->type) ? min(stop, SLIMESTOP - 1) + pObject->timeStopEnd / SLIMESTOP * SLIMESTOP : stop;
}

// The color of the next shot: that of the vehicle, or of the last supply.

int CDecor::SlimeGetShot()
{
	return (m_slimeRide != 0) ? m_slimeRide : m_slimeGun;
}

// What covers Blupi after a hit? It is only in some of his pictures.

int CDecor::SlimeGetOn(int player, int channel, int icon)
{
	if (channel != CHELEMENT || icon < 168 || icon > 175) return 0;
	return (player == -1) ? m_slimeOn : ShareGetSlime(player);	// decshare.cpp
}

/////////////////////////////////////////////////////////////////////////////
// Team switches and team doors
//
// The doors of a color open when somebody stands at each switch of this color, or, if there are more switches than
// players, when all of them do. They stay open. Who is alone can open them with one switch. In a battle, only the
// players of the same team count.

int CDecor::TeamGetSwitch(POINT pos, POINT* pCel)
{
	POINT	cel = POINT((pos.x + DIMBLUPIX / 2) / DIMOBJX, (pos.y + DIMBLUPIY / 2) / DIMOBJY);

	if (pos.x < 0 || pos.y < 0 || !IsValidCel(cel) || !ISCOLOR(m_decor[cel.x][cel.y].icon, ICON_TEAMSWITCH)) return -1;
	*pCel = cel;
	return m_decor[cel.x][cel.y].icon - ICON_TEAMSWITCH;
}

// Where this player is, if he counts. player -1: the one of this computer.

BOOL CDecor::TeamGetPlayer(int player, POINT* pPos)
{
	CoopSample	sample;

	if (m_phase == WM_PHASE_BUILD) return FALSE;
	if (player == -1)
	{
		*pPos = m_blupiPos;
		return !CoopIsWatching() && !CoopIsReplay() && !IsDeadAction(m_blupiAction);
	}
	if (!CoopIsPlaying() || player == CoopGetSelf() || !CoopIsFighting(player)) return FALSE;
	if (m_bMulti && !CoopIsWatching() && !CoopIsReplay() && CoopGetTeam(player) != CoopGetTeam(CoopGetSelf())) return FALSE;
	if (!CoopGetBlupiPos(player, pPos, &sample)) *pPos = POINT(-1, -1);
	return TRUE;
}

// How many switches of this color are held, and how many it has to be?

int CDecor::TeamCount(int color, int* pNeed)
{
	POINT	pos, cel, held[MAXCOOP + 1];
	int		i, j, nb = 0, players = 0, all = 0;

	for (i = -1; i < MAXCOOP; i++)
	{
		if (!TeamGetPlayer(i, &pos)) continue;
		players++;
		if (TeamGetSwitch(pos, &cel) != color) continue;
		for (j = 0; j < nb && (held[j].x != cel.x || held[j].y != cel.y); j++);
		if (j == nb) held[nb++] = cel;
	}
	for (i = 0; i < g_celX * g_celY; i++)
	{
		if (m_decor[i / g_celY][i % g_celY].icon == ICON_TEAMSWITCH + color) all++;
	}
	*pNeed = max(min(all, players), 1);
	return nb;
}

BOOL CDecor::TeamIsHeld(POINT cel)
{
	POINT	pos, at;
	int		i;

	for (i = -1; i < MAXCOOP; i++)
	{
		if (TeamGetPlayer(i, &pos) && TeamGetSwitch(pos, &at) != -1 && at.x == cel.x && at.y == cel.y) return TRUE;
	}
	return FALSE;
}

// At the end of a step. The one who stands at a switch opens the doors and tells it to the others.

void CDecor::TeamStep()
{
	POINT	pos, cel;
	int		i, color, need, at = -1;

	color = TeamGetPlayer(-1, &pos) ? TeamGetSwitch(pos, &cel) : -1;
	if (color != -1) at = cel.x * g_celY + cel.y;
	if (at != m_teamAt && at != -1) PlaySound(SOUND_SWITCHON, POINT(cel.x * DIMOBJX, cel.y * DIMOBJY));
	m_teamAt = at;
	if (color == -1 || TeamCount(color, &need) < need) return;
	for (i = 0; i < g_celX * g_celY; i++)
	{
		if (m_decor[i / g_celY][i % g_celY].icon == ICON_TEAMDOOR + color) OpenDoor(POINT(i / g_celY, i % g_celY));
	}
}

/////////////////////////////////////////////////////////////////////////////
// Timed switches and moving saws
//
// A timed switch stops the saws in its row, like the usual one. After some seconds (timeStopEnd), they go on by
// themselves. As long as they stand still, its step is STEP_STOPEND, and time is what is left.

// Does Blupi stand at one? It can be between two cells. The original only asks where he is in the cell of the switch, see
// CDecor::IsSwitch.

int CDecor::TimedFind(POINT pos)
{
	POINT	place;
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_TIMED) continue;
		place = m_moveObject[i].posStart;
		if (pos.x >= place.x && pos.x <= place.x + 6 && pos.y >= place.y && pos.y < place.y + DIMOBJY) return i;
	}
	return -1;
}

int CDecor::TimedFindCel(POINT cel)
{
	POINT	at;
	int		i;

	if (!IsValidCel(cel) || m_decor[cel.x][cel.y].icon == 384 || m_decor[cel.x][cel.y].icon == 385) return -1; // a usual one
	for (i = 0; i < g_nbPlace; i++)
	{
		at = ObjectGetCel(m_moveObject[i].posStart);
		if (m_moveObject[i].type == TYPE_TIMED && at.x == cel.x && at.y == cel.y) return i;
	}
	return -1;
}

// late: so many steps ago, another player has done it. Returns FALSE if this doesn't change anything any more.
// phase is how long it has not been used.

BOOL CDecor::TimedPress(int rank, int* pLate)
{
	MoveObject*	pObject = &m_moveObject[rank];
	int			time = min(max(pObject->timeStopEnd, 1), TIMEDMAX) * 20 - max(*pLate, 0);

	if (time <= 0) return FALSE;
	pObject->time = (pObject->step == STEP_STOPEND) ? max(pObject->time, time) : time;
	*pLate = min(*pLate, pObject->phase);
	pObject->step = STEP_STOPEND;
	pObject->icon = ICON_TIMED + 1;
	return TRUE;
}

void CDecor::TimedStep(int rank)
{
	MoveObject*	pObject = &m_moveObject[rank];

	if (pObject->step != STEP_STOPEND || --pObject->time > 0) return;
	pObject->step = STEP_STOPSTART;
	pObject->time = 0;
	pObject->phase = 0;
	pObject->icon = ICON_TIMED;
	PlaySound(SOUND_SWITCHON, pObject->posStart);
	SwitchRow(TRUE, ObjectGetCel(pObject->posStart), TRUE);
}

// Does another timed switch still stop the saw in this cell?

BOOL CDecor::TimedIsOff(int x, int y)
{
	POINT	cel;
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_TIMED || m_moveObject[i].step != STEP_STOPEND) continue;
		cel = ObjectGetCel(m_moveObject[i].posStart);
		if (cel.y == y && abs(cel.x - x) <= SWITCHFAR) return TRUE;
	}
	return FALSE;
}

// The saws in the row of a switch. In the original, this is a part of ActiveSwitch.

void CDecor::SwitchRow(BOOL bState, POINT cel, BOOL bTimed)
{
	int		i, x;

	for (x = max(cel.x - SWITCHFAR, 0); x <= cel.x + SWITCHFAR && x < g_celX; x++)
	{
		if (m_decor[x][cel.y].icon != (bState ? 379 : 378) || (bTimed && TimedIsOff(x, cel.y))) continue;
		ModifDecor(POINT(x * DIMOBJX, cel.y * DIMOBJY), bState ? 378 : 379);
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_SAWMOVE || ObjectGetCel(m_moveObject[i].posStart).y != cel.y) continue;
		x = ObjectGetCel(m_moveObject[i].posStart).x;
		if (abs(x - cel.x) > SWITCHFAR || (bTimed && TimedIsOff(x, cel.y))) continue;
		SawSwitch(i, bState);
	}
	FieldSwitch(bState, cel, bTimed);
}

// One step on its way. posCurrent follows from step and time.

static void SawNext(int* pStep, int* pTime, const MoveObject* pObject)
{
	int		most;

	switch (*pStep)
	{
	case STEP_STOPSTART:	most = pObject->timeStopStart; break;
	case STEP_ADVANCE:		most = pObject->stepAdvance; break;
	case STEP_STOPEND:		most = pObject->timeStopEnd; break;
	default:				most = pObject->stepRecede; break;
	}
	if ((*pTime)++ < most) return;
	*pTime = 0;
	*pStep = (*pStep == STEP_RECEDE) ? STEP_STOPSTART : *pStep + 1;
}

static void WaySetPlace(MoveObject* pObject)
{
	POINT	start = pObject->posStart, end = pObject->posEnd;
	int		time = max(pObject->time, 0);

	pObject->posCurrent = start;
	if (pObject->step == STEP_STOPEND) pObject->posCurrent = end;
	if (pObject->step == STEP_ADVANCE && pObject->stepAdvance > 0)
	{
		pObject->posCurrent.x = start.x + (end.x - start.x) * time / pObject->stepAdvance;
		pObject->posCurrent.y = start.y + (end.y - start.y) * time / pObject->stepAdvance;
	}
	if (pObject->step == STEP_RECEDE && pObject->stepRecede > 0)
	{
		pObject->posCurrent.x = end.x + (start.x - end.x) * time / pObject->stepRecede;
		pObject->posCurrent.y = end.y + (start.y - end.y) * time / pObject->stepRecede;
	}
}

// It stops or goes on. With other players, see also CDecor::SawCorrect.

void CDecor::SawSwitch(int rank, BOOL bOn)
{
	if ((m_moveObject[rank].icon != ICON_SAWSTILL) != bOn) m_moveObject[rank].icon = bOn ? ICON_SAWMOVE : ICON_SAWSTILL;
}

// It goes so many steps on or back on its way.

void CDecor::SawShift(int rank, int steps)
{
	MoveObject*	pObject = &m_moveObject[rank];
	int			step = pObject->step, time = pObject->time, cycle;
	POINT		start = pObject->posStart, end = pObject->posEnd;

	if (step < STEP_STOPSTART || step > STEP_RECEDE || (start.x == end.x && start.y == end.y)) return;
	cycle = ObjectGetCycle(pObject);
	steps %= cycle;
	if (steps == 0) return;
	if (steps < 0) steps += cycle;
	for (; steps > 0; steps--) SawNext(&step, &time, pObject);
	pObject->step = step;
	pObject->time = time;
	WaySetPlace(pObject);
}

#define SAWRADIUS	26

BOOL CDecor::SawIsHere(POINT pos)
{
	RECT	rect = RECT(pos.x + 18, pos.y + 14, pos.x + DIMBLUPIX - 18, pos.y + DIMBLUPIY - 2);
	int		i, x, y;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_SAWMOVE || m_moveObject[i].icon == ICON_SAWSTILL) continue;
		x = m_moveObject[i].posCurrent.x + DIMOBJX / 2;
		y = m_moveObject[i].posCurrent.y + DIMOBJY / 2;
		x -= min(max(x, rect.left), rect.right);
		y -= min(max(y, rect.top), rect.bottom);
		if (GetFar(x, y) < SAWRADIUS * SAWRADIUS) return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// Bombs at a wall

#define WALLBOMBWIDTH	36		// more than the picture: the wall stops Blupi before his middle comes near

RECT WallBombGetRect(const MoveObject* pObject)
{
	int		x = pObject->posCurrent.x + ((pObject->type == TYPE_BOMBERIGHT) ? DIMOBJX - WALLBOMBWIDTH : 0);

	return RECT(x, pObject->posCurrent.y + 16, x + WALLBOMBWIDTH, pObject->posCurrent.y + 44);
}

/////////////////////////////////////////////////////////////////////////////
// Nests
//
// All that comes out of a nest is a usual bird or wasp, but it goes its way only once. The way is that of the nest, and
// also how long it takes. Such a bird is known by its timeStopStart. With several players, each one has a number that
// only depends on the nest and on how many have been before it (ShareNest), so that all know which one is meant when
// somebody has shot it. If the nest is destroyed, see NestBreak.

#define NESTMARK	SHRT_MAX
#define NESTFIRST	20		// steps until the first one comes

BOOL NestIs(int type)
{
	return type == TYPE_NESTBIRD || type == TYPE_NESTWASP;
}

BOOL NestIsBird(const MoveObject* pObject)
{
	return (pObject->type == TYPE_OISEAU || pObject->type == TYPE_GUEPE) && pObject->timeStopStart == NESTMARK;
}

static int NestGetStop(int type)
{
	return (type == TYPE_NESTBIRD) ? 8 : 4;		// see CDecor::PlaceDecor6
}

// Each of the four parts needs one more step to go on with the next one, see CDecor::MoveObjectStepLine.

int ObjectGetCycle(const MoveObject* pObject)
{
	int		wait = NestIs(pObject->type) ? NestGetStop(pObject->type) : max(pObject->timeStopStart, 0) + max(SlimeGetStop(pObject), 0);

	return wait + max(pObject->stepAdvance, 0) + max(pObject->stepRecede, 0) + 4;
}

// So many steps from one to the next. There are never more than NBNEST / 2 of the same nest.

static int NestGetPeriod(const MoveObject* pNest)
{
	int		life = ObjectGetCycle(pNest);

	return max(min(max(pNest->timeStopEnd, 1), TIMEDMAX) * 20, life / (NBNEST / 2) + 1);
}

void CDecor::NestStep(int rank)
{
	MoveObject*	pNest = &m_moveObject[rank];
	MoveObject*	pObject;
	int			i, period = NestGetPeriod(pNest), number = (pNest->phase - NESTFIRST) / period;

	if (pNest->phase < NESTFIRST || (pNest->phase - NESTFIRST) % period != 0) return;
	if (number > 0 && number % NBNEST == 0 && pNest->phase > SHRT_MAX / 2)
	{
		pNest->phase = NESTFIRST;	// the numbers begin again before the phase does
		number = 0;
	}
	if (m_phase == WM_PHASE_BUILD || (pNest->posStart.x == pNest->posEnd.x && pNest->posStart.y == pNest->posEnd.y)) return;

	i = ShareNest(ShareGetId(rank), number % NBNEST, (pNest->type == TYPE_NESTBIRD) ? TYPE_OISEAU : TYPE_GUEPE, CoopGetStep() + 1, FALSE);
	if (i == -1) return;
	pObject = &m_moveObject[i];
	pObject->type          = (pNest->type == TYPE_NESTBIRD) ? TYPE_OISEAU : TYPE_GUEPE;
	pObject->stepAdvance   = max(pNest->stepAdvance, 1);
	pObject->stepRecede    = max(pNest->stepRecede, 1);
	pObject->timeStopStart = NESTMARK;
	pObject->timeStopEnd   = NestGetStop(pNest->type);
	pObject->posStart      = pNest->posStart;
	pObject->posEnd        = pNest->posEnd;
	pObject->posCurrent    = pNest->posStart;
	pObject->step          = STEP_ADVANCE;
	pObject->channel       = CHELEMENT;
	pObject->icon          = (pNest->type == TYPE_NESTBIRD) ? 0x5A : 0xC3;
}

/////////////////////////////////////////////////////////////////////////////
// A nest has been destroyed: some more come out of it, and stay
//
// Each one flies from the nest to a place near it, and from then on back and forth between this place and another one.
// The places are random, and there is nothing in the way. Who has destroyed the nest chooses them (NestBreak). With
// several players, the others read them in the message that the nest is gone (see CDecor::ShareSwarm).

#define SWARMFAR	7			// cells: from the nest to the first place, and from there to the other one
#define SWARMDIM	(2 * SWARMFAR + 1)
#define SWARMCEL	(SWARMDIM * SWARMDIM)
#define SWARMTRY	400
#define MAXBROKEN	16			// nests in the same step

static NestBroken	g_broken[MAXBROKEN];	// in this step, or in this part of it
static int			g_nbBroken = 0;

static POINT SwarmGetPlace(int code)
{
	return POINT(code % SWARMDIM - SWARMFAR, code / SWARMDIM - SWARMFAR);
}

static int SwarmGetCode(POINT cel)
{
	return (cel.y + SWARMFAR) * SWARMDIM + cel.x + SWARMFAR;
}

static POINT SwarmGetPos(POINT cel)
{
	return POINT(min(max(cel.x, 0), g_celX - 1) * DIMOBJX, min(max(cel.y, 0), g_celY - 1) * DIMOBJY);
}

// Until it has come to its place, its timeStopStart tells where the other one is. The dynamite that has destroyed the nest
// goes on exploding for a while. That doesn't harm it as long as it is on this way.

#define SWARMSAFE	25			// steps

BOOL SwarmIs(const MoveObject* pObject)
{
	return (pObject->type == TYPE_OISEAU || pObject->type == TYPE_GUEPE) && pObject->timeStopStart >= SWARMMARK && pObject->timeStopStart < SWARMMARK + SWARMCEL;
}

static int SwarmGetSteps(const MoveObject* pObject)
{
	int		way = max(abs(pObject->posEnd.x - pObject->posStart.x), abs(pObject->posEnd.y - pObject->posStart.y));

	return max(way * ((pObject->type == TYPE_OISEAU) ? 8 : 6) / DIMOBJX, 1);	// see CDecor::PlaceDecor6
}

// It is at its place. From now on, it is a usual one.

static void SwarmArrive(MoveObject* pObject)
{
	POINT	cel = ObjectGetCel(pObject->posEnd) + SwarmGetPlace(pObject->timeStopStart - SWARMMARK);
	BOOL	bLeft = pObject->posStart.x > pObject->posEnd.x;

	pObject->posStart      = pObject->posEnd;
	pObject->posEnd        = SwarmGetPos(cel);
	pObject->posCurrent    = pObject->posStart;
	pObject->timeStopStart = pObject->timeStopEnd = NestGetStop((pObject->type == TYPE_OISEAU) ? TYPE_NESTBIRD : TYPE_NESTWASP);
	pObject->stepAdvance   = pObject->stepRecede = SwarmGetSteps(pObject);
	pObject->step          = (bLeft == (pObject->posStart.x > pObject->posEnd.x)) ? STEP_ADVANCE : STEP_STOPSTART; // else it turns around
	pObject->time          = 0;
}

static BOOL IsWayFree(const BOOL bFree[SWARMDIM][SWARMDIM], POINT a, POINT b)
{
	int		i, x, y, nb = 4 * max(max(abs(b.x - a.x), abs(b.y - a.y)), 1);

	for (i = 0; i <= nb; i++)
	{
		x = a.x * DIMOBJX + (b.x - a.x) * DIMOBJX * i / nb;
		y = a.y * DIMOBJY + (b.y - a.y) * DIMOBJY * i / nb;
		if (!bFree[(x + 12) / DIMOBJX][(y + 12) / DIMOBJY] || !bFree[(x + 51) / DIMOBJX][(y + 12) / DIMOBJY]) return FALSE;
		if (!bFree[(x + 12) / DIMOBJX][(y + 51) / DIMOBJY] || !bFree[(x + 51) / DIMOBJX][(y + 51) / DIMOBJY]) return FALSE;
	}
	return TRUE;
}

// All that it depends on is in the state of the level, so that it goes the same way in a recording.

static int SwarmRandom(DWORD* pChance, int nb)
{
	*pChance = *pChance * 214013 + 2531011;
	return ((*pChance >> 16) & 0x7fff) % nb;
}

void CDecor::SwarmChoose(POINT pos, NestSwarm* pSwarm)
{
	static const POINT	middle = { SWARMFAR, SWARMFAR };
	BOOL	bFree[SWARMDIM][SWARMDIM];
	POINT	nest = ObjectGetCel(pos), cel, a, b, used[2 * NBSWARM];
	POINT	list[SWARMCEL];			// the free ones, at first those that can be reached from the nest
	DWORD	chance = ((m_time * 31 + m_blupiPos.x) * 31 + m_blupiPos.y) * 31 + Chance();
	int		i, j, k, x, y, icon, way, nbFirst = 0, nbFree = 0;
	BOOL	bOK;

	for (x = 0; x < SWARMDIM; x++)
	{
		for (y = 0; y < SWARMDIM; y++)
		{
			cel = POINT(nest.x + x - SWARMFAR, nest.y + y - SWARMFAR);
			bFree[x][y] = FALSE;
			if (cel.x < 0 || cel.y < 0 || cel.x >= g_celX || cel.y >= g_celY) continue;
			if ((m_dimDecor.x == 0 && cel.x >= LXIMAGE / DIMOBJX) || (m_dimDecor.y == 0 && cel.y >= LYIMAGE / DIMOBJY)) continue;
			icon = m_decor[cel.x][cel.y].icon;
			bFree[x][y] = IsPassIcon(icon) && !WaterIs(icon) && icon != 68 && icon != CEL_LAVAFIRST && icon != 324; // not in water or lava, 324: comes and goes
		}
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_CAISSE) continue;
		x = m_moveObject[i].posCurrent.x - (nest.x - SWARMFAR) * DIMOBJX;
		y = m_moveObject[i].posCurrent.y - (nest.y - SWARMFAR) * DIMOBJY;
		for (k = 0; k < 4; k++)
		{
			a = POINT(x + ((k & 1) ? DIMOBJX - 1 : 0), y + ((k & 2) ? DIMOBJY - 1 : 0));
			if (a.x >= 0 && a.y >= 0 && a.x < SWARMDIM * DIMOBJX && a.y < SWARMDIM * DIMOBJY) bFree[a.x / DIMOBJX][a.y / DIMOBJY] = FALSE;
		}
	}
	for (i = 0; i < SWARMCEL; i++)
	{
		a = POINT(i % SWARMDIM, i / SWARMDIM);
		if (!bFree[a.x][a.y]) continue;
		b = list[nbFirst];
		list[nbFree++] = a;
		if ((a.x == middle.x && a.y == middle.y) || !IsWayFree(bFree, middle, a)) continue;	// it must leave the nest, see SwarmIs
		if (nbFree - 1 > nbFirst) list[nbFree - 1] = b;
		list[nbFirst++] = a;
	}
	for (i = 0; i < NBSWARM; i++)
	{
		bOK = FALSE;
		for (k = 0; k < SWARMTRY && !bOK && nbFirst > 0; k++)	// a long way at first, and then what there is
		{
			a = list[SwarmRandom(&chance, nbFirst)];
			b = list[SwarmRandom(&chance, nbFree)];
			way = max(abs(a.x - b.x), abs(a.y - b.y));
			if (way > SWARMFAR || way < 4 - 4 * k / SWARMTRY || way == 0) continue;
			if (k % 3 != 0 && abs(a.x - b.x) < abs(a.y - b.y)) continue;	// more often to the side than up
			for (j = 0; j < 2 * i && (used[j].x != a.x || used[j].y != a.y) && (used[j].x != b.x || used[j].y != b.y); j++);
			bOK = (j == 2 * i || k > SWARMTRY * 3 / 4) && IsWayFree(bFree, a, b);
		}
		if (!bOK)	// no place at all
		{
			a = b = middle;
			a.x += (nest.x + 2 < g_celX) ? 2 : -2;
		}
		used[2 * i] = a;
		used[2 * i + 1] = b;
		pSwarm->way[i] = SwarmGetCode(a - middle) * SWARMCEL + SwarmGetCode(b - a);
	}
}

// Before the objects move.

void CDecor::NestBegin()
{
	g_nbBroken = 0;
}

// This one is about to disappear. bMine: this computer decides what comes out of it.

void CDecor::NestBreak(int rank, BOOL bMine)
{
	MoveObject*	pNest = &m_moveObject[rank];
	NestBroken*	pBroken = &g_broken[g_nbBroken];
	int			last = (pNest->phase < NESTFIRST) ? -1 : (pNest->phase - NESTFIRST) / NestGetPeriod(pNest);

	if (!bMine || g_nbBroken == MAXBROKEN || !CoopKnowsSwarm()) return;
	pBroken->id   = ShareGetId(rank);
	pBroken->type = pNest->type;
	pBroken->pos  = pNest->posStart;
	pBroken->swarm.number = (last + NBNEST / 2 - NBSWARM + 1) % NBNEST; // no one that is still there has these numbers
	SwarmChoose(pBroken->pos, &pBroken->swarm);
	g_nbBroken++;
}

// After the objects have moved.

void CDecor::NestRelease()
{
	int		i;

	for (i = 0; i < g_nbBroken; i++)
	{
		if (ShareIsOn() && !ShareSwarmIsFirst(g_broken[i].id, CoopGetStep() + 1, CoopGetSelf(), g_broken[i].swarm.number)) continue;
		SwarmPut(g_broken[i].id, g_broken[i].type, g_broken[i].pos, &g_broken[i].swarm, g_bStepEnd ? 0 : -1);
	}
}

const NestSwarm* NestGetSwarm(int id)
{
	int		i;

	for (i = 0; i < g_nbBroken; i++)
	{
		if (g_broken[i].id == id) return &g_broken[i].swarm;
	}
	return NULL;
}

// late: so many steps ago. -1: their first step is the next one, but this one is not over yet.

void CDecor::SwarmPut(int id, int type, POINT pos, const NestSwarm* pSwarm, int late)
{
	MoveObject*	pObject;
	int			i, j, rank, step, time;
	int			bird = (type == TYPE_NESTBIRD) ? TYPE_OISEAU : TYPE_GUEPE;

	for (i = 0; i < NBSWARM; i++)
	{
		if (pSwarm->way[i] < 0 || pSwarm->way[i] >= SWARMCEL * SWARMCEL) continue;
		rank = ShareNest(id, (pSwarm->number + i) % NBNEST, bird, 0, TRUE);
		if (rank == -1) continue;
		pObject = &m_moveObject[rank];
		pObject->type          = bird;
		pObject->posStart      = pos;
		pObject->posEnd        = SwarmGetPos(ObjectGetCel(pos) + SwarmGetPlace(pSwarm->way[i] / SWARMCEL));
		pObject->posCurrent    = pos;
		pObject->stepAdvance   = max(SwarmGetSteps(pObject) * 2 / 3, SWARMSAFE);
		pObject->stepRecede    = 1;
		pObject->timeStopStart = SWARMMARK + pSwarm->way[i] % SWARMCEL;
		pObject->timeStopEnd   = 0;
		pObject->step          = STEP_ADVANCE;
		pObject->time          = 0;
		pObject->phase         = 0;
		pObject->channel       = CHELEMENT;
		pObject->icon          = (type == TYPE_NESTBIRD) ? 0x5A : 0xC3;
		if (late < 0) pObject->time = -1;
		for (j = 0; j < late; j++)
		{
			step = pObject->step;
			time = pObject->time;
			SawNext(&step, &time, pObject);
			pObject->step = step;
			pObject->time = time;
			if (step == STEP_STOPEND && SwarmIs(pObject)) SwarmArrive(pObject);
		}
		WaySetPlace(pObject);
	}
}

/////////////////////////////////////////////////////////////////////////////
// After all objects have moved, at the end of a step

void CDecor::CustomStep()
{
	int		i, nb = g_nbPlace;

	for (i = 0; i < nb; i++)
	{
		if (m_moveObject[i].type == TYPE_TIMED) TimedStep(i);
		if (NestIsBird(&m_moveObject[i]) && m_moveObject[i].step == STEP_STOPSTART)
		{
			ShareForget(i);
			m_moveObject[i].type = 0;	// it is in its nest again
		}
		if (SwarmIs(&m_moveObject[i]) && m_moveObject[i].step == STEP_STOPEND) SwarmArrive(&m_moveObject[i]);
	}
	for (i = 0; i < nb; i++)
	{
		if (NestIs(m_moveObject[i].type)) NestStep(i);
	}
}

void CDecor::CustomStepIcon(int i)
{
	MoveObject*	pObject = &m_moveObject[i];

	switch (pObject->type)
	{
	case TYPE_BOMBELEFT:	pObject->icon = ICON_WALLBOMB + pObject->phase / 2 % 9; break;
	case TYPE_BOMBERIGHT:	pObject->icon = ICON_WALLBOMB + 9 + pObject->phase / 2 % 9; break;
	case TYPE_SAWMOVE:		if (pObject->icon != ICON_SAWSTILL) pObject->icon = ICON_SAWMOVE + pObject->phase % 6; break;
	case TYPE_TIMED:		pObject->icon = ICON_TIMED + (pObject->step == STEP_STOPEND); break;
	case TYPE_AIR:			pObject->icon = ICON_AIR; break;
	case TYPE_NESTBIRD:		pObject->icon = ICON_NESTBIRD; break;
	case TYPE_NESTWASP:		pObject->icon = ICON_NESTWASP; break;
	default:				pObject->icon = ICON_SIGN; break;
	}
	pObject->channel = CHOBJECT;
}

/////////////////////////////////////////////////////////////////////////////
// Signs
//
// The text is in some more objects at the same place, one after the other: SIGNPART letters in each of them, with 8 bits
// each. So a text goes with its sign wherever the editor or the network takes it.

#define SIGNBITS	14		// in each of four numbers

static BOOL IsAt(const MoveObject* pObject, POINT place)
{
	return pObject->posStart.x == place.x && pObject->posStart.y == place.y;
}

// place: posStart of the sign

void CDecor::SignGetText(POINT place, char* pText)
{
	MoveObject*	pObject;
	LONGLONG	bits;
	int			i, j, part;

	ZeroMemory(pText, SIGNTEXT + 1);
	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_moveObject[i];
		if (!CustomIsText(pObject->type) || !IsAt(pObject, place)) continue;
		part = pObject->type - TYPE_SIGNTEXT;
		bits = (pObject->stepAdvance - 1) & ((1 << SIGNBITS) - 1);
		bits |= (LONGLONG)((pObject->stepRecede - 1) & ((1 << SIGNBITS) - 1)) << SIGNBITS;
		bits |= (LONGLONG)(pObject->timeStopStart & ((1 << SIGNBITS) - 1)) << (2 * SIGNBITS);
		bits |= (LONGLONG)(pObject->timeStopEnd & ((1 << SIGNBITS) - 1)) << (3 * SIGNBITS);
		for (j = 0; j < SIGNPART; j++) pText[part * SIGNPART + j] = (char)((bits >> (8 * j)) & 0xff);
	}
	for (i = 0; i < SIGNTEXT && pText[i] != 0; i++)
	{
		if ((BYTE)pText[i] < ' ') pText[i] = ' ';
	}
	ZeroMemory(pText + i, SIGNTEXT + 1 - i);
}

// In the editor. Returns FALSE if there is no more room for it.

BOOL CDecor::SignSetText(POINT place, const char* pText)
{
	MoveObject*	pObject;
	LONGLONG	bits;
	int			i, j, part, nb = min((int)strlen(pText), SIGNTEXT);

	for (i = 0; i < g_nbPlace; i++)
	{
		if (CustomIsText(m_moveObject[i].type) && IsAt(&m_moveObject[i], place)) m_moveObject[i].type = 0;
	}
	for (part = 0; part * SIGNPART < nb; part++)
	{
		i = MoveObjectFree();
		if (i == -1) return FALSE;
		for (j = 0, bits = 0; j < SIGNPART && part * SIGNPART + j < nb; j++) bits |= (LONGLONG)(BYTE)pText[part * SIGNPART + j] << (8 * j);
		pObject = &m_moveObject[i];
		pObject->type          = TYPE_SIGNTEXT + part;
		pObject->stepAdvance   = (short)(bits & ((1 << SIGNBITS) - 1)) + 1;
		pObject->stepRecede    = (short)((bits >> SIGNBITS) & ((1 << SIGNBITS) - 1)) + 1;
		pObject->timeStopStart = (short)((bits >> (2 * SIGNBITS)) & ((1 << SIGNBITS) - 1));
		pObject->timeStopEnd   = (short)((bits >> (3 * SIGNBITS)) & ((1 << SIGNBITS) - 1));
		pObject->posStart = pObject->posEnd = pObject->posCurrent = place;
		pObject->step    = STEP_STOPSTART;
		pObject->channel = CHOBJECT;
		pObject->icon    = ICON_SIGN;
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The pictures

// A door that opens and a bridge that falls were blocks before.

DWORD CDecor::GetPaintOf(const MoveObject* pObject)
{
	DWORD	paint = ObjectGetPaint(pObject);
	POINT	cel = ObjectGetCel(pObject->posStart);

	if (paint != 0 || (pObject->type != TYPE_DOOR && pObject->type != TYPE_BRIDGE) || !IsValidCel(cel)) return paint;
	return CellGetPaint(&m_decor[cel.x][cel.y]) & ~PAINT_KEEP;
}

void CDecor::CustomDraw(int i, int channel, POINT pos)
{
	MoveObject*	pObject = &m_moveObject[i];

	if (CustomIsText(pObject->type)) return;
	if (pObject->type == TYPE_SAWMOVE && pObject->icon == ICON_SAWSTILL)
	{
		m_pPixmap->PaintIcon(CHOBJECT, ICON_SAWMOVE, pos, ObjectGetPaint(pObject));
		return;
	}
	if (!SlimeHas(pObject->type) || ObjectGetKind(pObject) != 0)
	{
		if (ObjectGetKind(pObject) != 0) channel = CHOBJECT;
		m_pPixmap->PaintIcon(channel, ObjectGetIcon(pObject), pos, GetPaintOf(pObject));
		return;
	}
	if (BodyHas(pObject->type) || pObject->type == TYPE_HELICO || pObject->type == TYPE_TANK) // they are not made of slime
	{
		m_pPixmap->PaintIcon(BodyHas(pObject->type) ? ObjectGetChannel(pObject) : channel, ObjectGetIcon(pObject), pos, BodyGet(pObject));
		if (m_phase == WM_PHASE_BUILD && SlimeGet(pObject) != 0) m_pPixmap->SlimeIcon(CHELEMENT, 176, POINT(pos.x, pos.y - 22), SlimeGet(pObject));
		return;
	}
	m_pPixmap->SlimeIcon(channel, pObject->icon, pos, SlimeGet(pObject));
}

// Blupi stands in front of these, as he does at a switch. So is an empty submarine: with several players it is still there for
// the next one, and must not hide the one who has just got in.

BOOL CustomIsBack(int type)
{
	return type == TYPE_TIMED || type == TYPE_SIGN || type == TYPE_NPC || type == TYPE_HUBDOOR || type == TYPE_CANNON || NestIs(type);
}

void CDecor::CustomDrawBack(POINT posDecor)
{
	POINT	pos;
	int		i;

	for (i = 0; i < g_nbPlace; i++)
	{
		if ((!CustomIsBack(m_moveObject[i].type) && !SubIs(&m_moveObject[i])) || BuildDragHides(i)) continue;
		pos = m_moveObject[i].posCurrent - posDecor;
		if (m_moveObject[i].type == TYPE_NPC) // he can be much larger
		{
			if (pos.x >= -NPCSIZEMAX * DIMOBJX / 100 && pos.y >= -DIMOBJY && pos.x <= g_viewDim.x + NPCSIZEMAX * DIMOBJX / 100 && pos.y <= g_viewDim.y + NPCSIZEMAX * DIMOBJY / 100) NpcDraw(i, pos);
			continue;
		}
		if (pos.x < -DIMOBJX || pos.y < -DIMOBJY || pos.x > g_viewDim.x || pos.y > g_viewDim.y) continue;
		CustomDraw(i, m_moveObject[i].channel, pos);
	}
}

// A text of one line, in the middle above this place in the picture of the level.

static void DrawSmall(CPixmap* pPixmap, POINT pos, char* pText)
{
	pos = ViewToHud(pos);
	pos.x -= GetTextWidth(pText, FONTLITTLE) / 2;
	pos.y -= DIMLITTLEY;
	DrawText(pPixmap, pos, pText, FONTLITTLE);
}

// In the editor: where the doors lead to

void CDecor::HubDrawInfo()
{
	POINT	view = GetPosView(), pos, cel;
	int		i, j, lg, room;
	char	text[HUBTEXT];
	HubDoor	door;

	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_HUBDOOR) continue;
		pos = POINT(m_moveObject[i].posStart.x + DIMOBJX / 2 - view.x, m_moveObject[i].posStart.y - view.y);
		if (pos.x < -DIMOBJX || pos.x > g_viewDim.x + DIMOBJX || pos.y < -DIMOBJY || pos.y > g_viewDim.y) continue;
		HubGetDoor(&m_moveObject[i], &door);
		if (door.bBack) continue;
		g_pEvent->HubGetName(door.level, text);
		for (j = 0, room = 5 * DIMOBJX; j < g_nbPlace; j++) // up to the next door
		{
			if (j == i || m_moveObject[j].type != TYPE_HUBDOOR || abs(m_moveObject[j].posStart.y - m_moveObject[i].posStart.y) > DIMOBJY / 4) continue;
			room = min(room, abs(m_moveObject[j].posStart.x - m_moveObject[i].posStart.x));
		}
		room = ViewToHud(POINT(room, 0)).x - ViewToHud(POINT(0, 0)).x - 4;
		if (door.level == 0 && GetTextWidth(text, FONTLITTLE) > room && room < 48) strcpy(text, "?");
		for (lg = strlen(text); lg > 3 && GetTextWidth(text, FONTLITTLE) > room; ) strcpy(text + (--lg) - 2, "..");
		DrawSmall(m_pPixmap, pos, text);
	}
	for (cel.x = max(view.x / DIMOBJX, 0); cel.x <= (view.x + g_viewDim.x) / DIMOBJX; cel.x++) // when the gates open
	{
		for (cel.y = max(view.y / DIMOBJY, 0); cel.y <= (view.y + g_viewDim.y) / DIMOBJY; cel.y++)
		{
			if (!HubGetGateText(cel, text)) continue;
			DrawSmall(m_pPixmap, POINT(cel.x * DIMOBJX + DIMOBJX / 2 - view.x, cel.y * DIMOBJY + DIMOBJY / 2 + 6 - view.y), text);
		}
	}
}

// How long, how many. In the editor, how it is set.

void CDecor::CustomDrawInfo()
{
	MoveObject*	pObject;
	POINT		view = GetPosView(), cel, pos;
	int			i, nb, need;
	char		text[20];

	if (m_phase == WM_PHASE_BUILD) ChestDrawLines();
	if (m_phase == WM_PHASE_BUILD && GetViewShrink() != 1) return; // the numbers would hide the level
	if (m_phase == WM_PHASE_BUILD) HubDrawInfo();
	NpcDrawInfo();
	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_moveObject[i];
		if (pObject->type != TYPE_TIMED && !NestIs(pObject->type) && (m_phase != WM_PHASE_BUILD || ChestGetGroup(pObject) == 0)) continue;
		pos = POINT(pObject->posStart.x + DIMOBJX / 2 - view.x, pObject->posStart.y - view.y);
		if (pos.x < 0 || pos.x > g_viewDim.x || pos.y < -DIMOBJY || pos.y > g_viewDim.y) continue;
		if (pObject->type == TYPE_TRESOR) sprintf(text, "%d", ChestGetGroup(pObject));
		else if (m_phase == WM_PHASE_BUILD) sprintf(text, "%d s", pObject->timeStopEnd);
		else if (pObject->type == TYPE_TIMED && pObject->step == STEP_STOPEND) sprintf(text, "%d", (pObject->time + 19) / 20);
		else continue;
		DrawSmall(m_pPixmap, pos, text);
	}
	if (m_phase == WM_PHASE_BUILD) return;

	for (cel.x = max(view.x / DIMOBJX, 0); cel.x <= (view.x + g_viewDim.x) / DIMOBJX && cel.x < g_celX; cel.x++)
	{
		for (cel.y = max(view.y / DIMOBJY, 0); cel.y <= (view.y + g_viewDim.y) / DIMOBJY && cel.y < g_celY; cel.y++)
		{
			if (!ISCOLOR(m_decor[cel.x][cel.y].icon, ICON_TEAMSWITCH) || !TeamIsHeld(cel)) continue;
			nb = TeamCount(m_decor[cel.x][cel.y].icon - ICON_TEAMSWITCH, &need);
			if (need < 2) continue;
			sprintf(text, "%d/%d", min(nb, need), need);
			DrawSmall(m_pPixmap, POINT(cel.x * DIMOBJX + DIMOBJX / 2 - view.x, cel.y * DIMOBJY - view.y), text);
		}
	}
	SignDraw();
}

#define SIGNNEAR	56		// from the middle of Blupi to that of the sign
#define SIGNFADE	150		// ms
#define SIGNWIDTH	168		// of a line
#define SIGNX		7		// from the edge to the text
#define SIGNY		4
#define SIGNTIP		7

// The text of a sign, in a bubble.

void CDecor::SignDrawText(POINT place, int part)
{
	char		text[SIGNTEXT + 1], line[SIGNTEXT + 1][100];
	const char*	pText = text;
	POINT		view = GetPosView(), dimHud = GetHudDim(), dim = { 0, 0 }, tip, pos;
	RECT		rect;
	int			i, nb = 0;

	SignGetText(place, text);
	while (*pText == ' ') pText++;
	while (*pText != 0 && nb < SIGNTEXT)
	{
		pText = GetTextLine(pText, line[nb], SIGNWIDTH, FONTLITTLE);
		i = GetTextWidth(line[nb++], FONTLITTLE);
		dim.x = max(dim.x, i);
	}
	if (nb == 0 || part <= 0) return;
	if (!IsHud()) dimHud = POINT(LXIMAGE, LYIMAGE);
	dim.x += 2 * SIGNX;
	dim.y = nb * DIMLITTLEY + 2 * SIGNY;

	tip = ViewToHud(POINT(place.x + DIMOBJX / 2 - view.x, place.y + 4 - view.y));
	pos.y = tip.y - SIGNTIP - dim.y;
	if (pos.y < 2)
	{
		tip = ViewToHud(POINT(place.x + DIMOBJX / 2 - view.x, place.y + DIMOBJY - view.y));
		pos.y = tip.y + SIGNTIP;
	}
	tip.x = max(6, min(tip.x, dimHud.x - 7));
	pos.x = max(2, min(tip.x - dim.x / 2, dimHud.x - dim.x - 2));
	rect = RECT(pos.x, pos.y, pos.x + dim.x, pos.y + dim.y);
	m_pPixmap->DrawBubble(rect, tip, RGB(176, 128, 56), part);
	m_pPixmap->SetInk(part, RGB(24, 20, 16));
	for (i = 0; i < nb; i++)
	{
		DrawText(m_pPixmap, POINT((rect.left + rect.right - GetTextWidth(line[i], FONTLITTLE) + 1) / 2, rect.top + SIGNY + i * DIMLITTLEY), line[i], FONTLITTLE);
	}
	m_pPixmap->SetInk(256);
}

// The nearest one is read by whoever stands at it.

void CDecor::SignDraw()
{
	static POINT	shown = { -1, -1 };
	static double	part = 0;
	static DWORD	last = 0;
	DWORD			now = (DWORD)(LONGLONG)GameClock();
	POINT			pos = (CoopIsWatching() || CoopIsReplay()) ? WatchGetPlace() : m_blupiPos, place = { -1, -1 };
	double			move = min((int)(now - last), SIGNFADE) / (double)SIGNFADE;
	LONGLONG		dist, best = SIGNNEAR * SIGNNEAR + 1;
	int				i;

	last = now;
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != TYPE_SIGN) continue;
		dist = GetFar(m_moveObject[i].posStart.x + DIMOBJX / 2 - pos.x - DIMBLUPIX / 2, m_moveObject[i].posStart.y + DIMOBJY / 2 - pos.y - DIMBLUPIY / 2);
		if (dist >= best) continue;
		best = dist;
		place = m_moveObject[i].posStart;
	}
	if (place.x == shown.x && place.y == shown.y) part = min(part + move, 1.0);
	else
	{
		part -= move;
		if (part <= 0) shown = place, part = 0;
	}
	if (shown.x != -1) SignDrawText(shown, (int)(part * 256));
}
