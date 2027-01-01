// DecBlock.cpp
//

#include "chestdoor.h"
#include "def.h"
#include "decor.h"
#include "misc.h"
#include "obstacle.h"
#include "dectables.h"
#include "game.h"
#include "gravity.h"
#include "hubgame.h"
#include "lightning.h"
#include "coop.h"
#include "deccustom.h"
#include "teleport.h"
#include "watch.h"

BOOL CDecor::BlitzActif(POINT cel)
{
	if (m_phase == WM_PHASE_BUILD) return !(m_time & 1);

	POINT pos = { cel.x * DIMOBJX, cel.y * DIMOBJY };

	int num = m_time % 100;

	// not in the original: who has no life left sees it like the one that he looks at
	POINT blupi = CoopIsWatching() ? WatchGetPlace() : m_blupiPos;
	POINT way = LightningGetWay(m_decor[cel.x][cel.y].icon); // down, except in own levels
	BOOL bSound = (GetCellIcon(cel.x - way.x, cel.y - way.y) == m_decor[cel.x][cel.y].icon - 1); // original: 0x130 above it

	if (way.x != 0 && blupi.y >= pos.y - 80 && blupi.y <= pos.y + 80 &&
		(LightningIsNear(cel, blupi, &bSound) || (blupi.x >= pos.x - 500 && blupi.x <= pos.x + 500)))
	{
		if (m_time % 100 < 70 && bSound && StepSound()) PlaySound(SOUND_BLITZ, pos, 0);
		for (int i = 0; table_blitz[i] != -1; i++)
		{
			if (num == table_blitz[i]) return TRUE;
		}
	}
	if (way.x == 0 && blupi.x >= pos.x - 80 && blupi.x <= pos.x + 80 &&
		(LightningIsNear(cel, blupi, &bSound) || // not in the original
		(blupi.y >= pos.y - 500 && blupi.y <= pos.y + 500)))
	{
		if (m_time % 100 < 70 && bSound)
		{
			if (StepSound()) PlaySound(SOUND_BLITZ, pos, 0);
		}

		for (int i = 0; table_blitz[i] != -1; i++)
		{
			if (m_time % 100 == table_blitz[i]) return TRUE; // original: 0x403f6b
		}
	}

	return FALSE;
}

int CDecor::SoundEnviron(int sound, int obstacle)
{
	if (HasFirstRules()) return sound; // the same sounds for everything in the first game
	if ((obstacle >= 32 && obstacle <= 34) || (obstacle >= 41 && obstacle <= 47) || (obstacle >= 139 && obstacle <= 143))
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 79;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 78;
		}
	}
	if ((obstacle >= 1 && obstacle <= 28) || (obstacle >= 78 && obstacle <= 90) || (obstacle >= 250 && obstacle <= 260) || (obstacle >= 311 && obstacle <= 316) || (obstacle >= 324 && obstacle <= 329))
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 81;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 80;
		}
	}
	if ((obstacle >= 284 && obstacle <= 303) || obstacle == 338)
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 83;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 82;
		}
	}
	if (obstacle >= 341 && obstacle <= 363)
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 85;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 84;
		}
	}
	if (obstacle >= 215 && obstacle <= 234)
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 87;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 86;
		}
	}
	if (obstacle >= 246 && obstacle <= 249)
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 89;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 88;
		}
	}
	if (obstacle >= 107 && obstacle <= 109)
	{
		if (sound == SOUND_JUMPTOC)
		{
			return 91;
		}
		if (sound == SOUND_JUMPEND)
		{
			return 90;
		}
	}
	return sound;
}


int CDecor::IsWorld(POINT pos)
{
	if (HubIsOn()) // not in the original
	{
		int door = HubAt(pos);
		if (door != -1 || HubIsHere()) return door;
	}
	pos.x += 30;
	pos.y += 30;
	if (pos.x < 0 || pos.x >= DIMOBJX * g_celX || pos.y < 0 || pos.y >= DIMOBJY * g_celY)
	{
		return -1;
	}
	return GetSign(m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon); // original: this function is a part of IsWorld
}

int GetSign(int icon)
{
	if (icon >= Object::World_1 && icon <= Object::World_8)
	{
		return icon - Object::World_1 + 1;
	}
	if (icon >= Object::WorldDone_1 && icon <= Object::WorldDone_8)
	{
		return icon - Object::WorldDone_1 + 1;
	}
	if (icon == Object::World_9 || icon == Object::WorldDone_9)
	{
		return 9;
	}
	if (icon >= Object::World_10 && icon <= Object::World_14)
	{
		return icon - Object::World_10 + 10;
	}
	if (icon >= Object::WorldDone_10 && icon <= Object::WorldDone_14)
	{
		return icon - Object::WorldDone_10 + 10;
	}
	if (icon >= Object::Level_1 && icon <= Object::Level_8)
	{
		return icon - Object::Level_1 + 1;
	}
	if (icon == Object::WorldBack)
	{
		return 199;
	}
	return -1;
}

// Not in the original: late, for one that another player has used so many steps ago, and the timed switches.

void CDecor::ActiveSwitch(BOOL bState, POINT cel, int late)
{
	int timed = TimedFindCel(cel);
	POINT pos;
	pos.x = cel.x * DIMOBJX;
	pos.y = cel.y * DIMOBJY;
	BOOL bMine = g_bShareMine;
	ShareSwitch(cel.x, cel.y, bState); // not in the original
	g_bShareMine = FALSE;
	if (timed == -1) ModifDecor(pos, bState ? 384 : 385);
	else bState = FALSE;
	if (timed == -1 || TimedPress(timed, &late))
	{
		PlaySound(bState ? 77 : 76, pos);
		SwitchRow(bState, cel); // original: the loop is here
	}
	g_bShareMine = bMine;
}

int CDecor::GetTypeBarre(POINT pos)
{
	POINT pos2 = pos;
	pos.x += 30;
	pos.y += 22;
	if (pos.y % 64 > 44)
	{
		return 0;
	}
	if (pos.x < 0 || pos.x >= g_celX * DIMOBJX || pos.y < 0 || pos.y >= g_celY * DIMOBJY)
	{
		return 0;
	}
	int icon = m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	if (icon != 138 && icon != 202)
	{
		return 0;
	}
	if (pos.y >= (g_celY - 1) * DIMOBJY)
	{
		return 1;
	}
	icon = m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY + 1].icon;
	if (!IsPassIcon(icon)) // original: 0x414306
	{
		return 2;
	}
	RECT rect = BlupiRect(pos2);
	rect.top = pos2.y + 60 - 2;
	rect.bottom = pos2.y + 60 - 1;
	if (DecorDetect(rect, TRUE))
	{
		return 2;
	}
	return 1;
}

BOOL CDecor::IsLave(POINT pos)
{
	pos.x += DIMBLUPIX / 2;
	if (pos.x < 0 || pos.x >= g_celX * DIMOBJX || pos.y < 0 || pos.y >= g_celY * DIMOBJY) return FALSE;
	int icon = m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	return icon == 68 || icon == CEL_LAVAFIRST;
}

BOOL CDecor::IsPiege(POINT pos)
{
	if (GravityIsHigh()) return FALSE; // not in the original: he is above it
	pos.x += DIMBLUPIX / 2;
	pos.y += DIMBLUPIY;
	return pos.x % 64 >= 15 && pos.x % 64 <= 49 && pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 373;
}

BOOL CDecor::IsGoutte(POINT pos, BOOL bAlways)
{
	pos.x += DIMBLUPIX / 2;
	if (pos.x % 64 < 15 || pos.x % 64 > 49)
	{
		return FALSE;
	}
	if (pos.x < 0 || pos.x >= g_celX * DIMOBJX || pos.y < 0 || pos.y >= g_celY * DIMOBJY)
	{
		return FALSE;
	}
	int icon = m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	if (bAlways)
	{
		return icon == 404 || icon == 410;
	}
	return icon == 404;
}

BOOL CDecor::IsScie(POINT pos)
{
	pos.x += DIMBLUPIX / 2;
	return pos.x % 64 >= 4 && pos.x % 64 <= 60 && pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 378;
}

BOOL CDecor::IsSwitch(POINT pos, POINT *outCelSwitch)
{
	// original: 0x414580
	int timed = TimedFind(pos); // not in the original
	if (timed != -1)
	{
		*outCelSwitch = ObjectGetCel(m_moveObject[timed].posStart);
		return TRUE;
	}
	if (pos.x % DIMOBJX > 6)
	{
		return FALSE;
	}
	pos.x += DIMBLUPIX / 2;
	if (pos.x < 0 || pos.x >= DIMOBJX * g_celX || pos.y < 0 || pos.y >= DIMOBJY * g_celY)
	{
		return FALSE;
	}
	outCelSwitch->x = pos.x / DIMOBJX;
	outCelSwitch->y = pos.y / DIMOBJY;
	return m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 384 || m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 385;
}

BOOL CDecor::IsEcraseur(POINT pos)
{
	if (m_time / 3 % 10 > 2)
	{
		return FALSE;
	}
	pos.x += 30;
	return pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 317;
}

BOOL CDecor::IsBlitz(POINT pos, BOOL bAlways)
{
	pos.x += 30;
	if (pos.x < 0 || pos.x >= g_celX * DIMOBJX || pos.y < 0 || pos.y >= g_celY * DIMOBJY)
	{
		return FALSE;
	}
	POINT tinyPoint;
	tinyPoint.x = pos.x / DIMOBJX;
	tinyPoint.y = pos.y / DIMOBJY;
	int icon = m_decor[tinyPoint.x][tinyPoint.y].icon;
	return LightningIs(icon) && LightningGetWay(icon).x == 0 && (bAlways || BlitzActif(tinyPoint)); // original: 305
}

BOOL CDecor::IsRessort(POINT pos)
{
	return SpringIsAt(pos, SPRING_UNDER); // original: only the cell below the middle of his feet
}

BOOL CDecor::IsTemp(POINT pos)
{
	pos = GravityFloor(pos); // original: x + 30, y + 60
	return pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 324;
}

BOOL CDecor::IsBridge(POINT pos, POINT *outCelBridge)
{
	POINT cell = GravityCell(pos);
	pos = GravityFloor(pos); // original: x + 30, y + 60
	if (pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 364)
	{
		outCelBridge->x = pos.x / DIMOBJX;
		outCelBridge->y = pos.y / DIMOBJY;
		return TRUE;
	}
	pos.x = cell.x + 30;
	pos.y = cell.y;
	if (pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon == 364)
	{
		outCelBridge->x = pos.x / DIMOBJX;
		outCelBridge->y = pos.y / DIMOBJY;
		return TRUE;
	}
	return FALSE;

}

int CDecor::IsDoor(POINT pos, POINT *outCelPorte)
{
	int num;
	if (m_blupiDir == 1)
	{
		num = -60;
	}
	else
	{
		num = 60;
	}
	pos.x += 30;
	POINT step = { num, 0 }; // not in the original, like the next one
	GravityFront(&pos, &step);
	for (int i = 0; i < 2; i++)
	{
		if (pos.x >= 0 && pos.x < DIMOBJX * g_celX && pos.y >= 0 && pos.y < DIMOBJY * g_celY && DoorGetKey(m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon) != -1) // original: 334 to 336
		{
			outCelPorte->x = pos.x / DIMOBJX;
			outCelPorte->y = pos.y / DIMOBJY;
			return m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
		}
		pos = pos + step; // original: pos.x += num
	}
	return -1;
}

// Not in the original: one without an exit does nothing.

BOOL CDecor::EnterHasExit(POINT cel)
{
	TelePlace*	list;
	int			i, nb = TeleCollect(m_decor.cell, m_decor.GetNb(), &list);

	for (i = 0; i < nb && list[i].cell != cel.x * g_celY + cel.y; i++);
	i = (i < nb) ? TeleGetGoal(list, nb, i) : -1;
	free(list);
	return i != -1;
}

int CDecor::IsTeleporte(POINT pos, BOOL bAlways)
{
	if (GravityIsHigh() || pos.x % DIMOBJX > 6) // not in the original: GravityIsHigh
	{
		return -1;
	}
	pos.x += 30;
	pos.y -= 60;
	if (pos.x < 0 || pos.x >= DIMOBJX * g_celX || pos.y < 0 || pos.y >= DIMOBJY * g_celY)
	{
		return -1;
	}
	if (!bAlways && TeleGetNeed(&m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY]) > m_nbTresor) // not in the original
	{
		return -1;
	}
	if (m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon >= 330 && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon <= 333)
	{
		return m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	}
	if (m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon >= ICON_ENTER && m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon < ICON_EXIT && EnterHasExit(POINT(pos.x / DIMOBJX, pos.y / DIMOBJY))) // not in the original
	{
		return m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	}
	return -1;
}

BOOL CDecor::SearchTeleporte(POINT pos, POINT *newpos)
{
	int num = IsTeleporte(pos, TRUE);
	if (num == -1)
	{
		return FALSE;
	}
	// Not in the original: these can be linked by their color, or go to an exit. The usual ones only look for the others that
	// aren't linked by their color, like before.
	TelePlace*	list;
	int			i, j, goal, nb = TeleCollect(m_decor.cell, m_decor.GetNb(), &list);
	BOOL		bFound = FALSE;

	for (i = 0; i < nb && list[i].cell != (pos.x + 30) / DIMOBJX * g_celY + (pos.y - 60) / DIMOBJY; i++);
	if (i < nb && (list[i].bLinked || num >= ICON_ENTER))
	{
		goal = TeleGetGoal(list, nb, i);
		if (goal != -1)
		{
			newpos->x = list[goal].cell / g_celY * 64;
			newpos->y = list[goal].cell % g_celY * 64 + 60;
			bFound = TRUE;
		}
	}
	else
	{
		for (j = 0; j < nb && !bFound; j++) // original: all cells, from the left to the right
		{
			if (num == list[j].icon && !list[j].bLinked)
			{
				newpos->x = list[j].cell / g_celY * 64;
				newpos->y = list[j].cell % g_celY * 64 + 60;
				if (newpos->x < pos.x - 40 || newpos->x > pos.x + 40 || newpos->y < pos.y - 40 || newpos->y > pos.y + 40)
				{
					bFound = TRUE;
				}
			}
		}
	}
	free(list);
	return bFound;
}

BOOL CDecor::IsSurfWater(POINT pos)
{
	if (pos.y % 64 < 64 - BLUPISURF)
	{
		return FALSE;
	}
	int icon = m_decor[(pos.x + 30) / DIMOBJX][pos.y / DIMOBJY].icon;
	int icon2 = m_decor[(pos.x + 30) / DIMOBJX][(pos.y + BLUPISURF) / DIMOBJY].icon;
	return !WaterIsSurf(icon) && WaterIsSurf(icon2); // original: 92, like 91 and 92 in the next ones
}

BOOL CDecor::IsDeepWater(POINT pos)
{
	POINT cel;
	cel.x = (pos.x + 30) / DIMOBJX;
	cel.y = pos.y / DIMOBJY;
	if (!IsValidCel(cel)) return FALSE;
	int icon = m_decor[cel.x][cel.y].icon;
	return WaterIs(icon);
}

BOOL CDecor::IsOutWater(POINT pos)
{
	int icon = m_decor[(pos.x + DIMBLUPIX / 2) / DIMOBJX][(pos.y + DIMBLUPIY / 2) / DIMOBJY].icon;
	return !WaterIs(icon) && IsPassIcon(icon);
}

BOOL CDecor::IsPassIcon(int icon)
{
	if (icon == 324 && m_time / 4 % 20 >= 18)
	{
		return TRUE;
	}
	icon = BlockGetRule(icon); // not in the original
	if (icon >= 0 && icon < MAXQUART)
	{
		for (int i = 0; i < 16; i++)
		{
			if (table_decor_quart[icon * 16 + i] != 0)
			{
				return FALSE;
			}
		}
	}
	return TRUE;
}

BOOL CDecor::IsBlocIcon(int icon)
{
	icon = BlockGetRule(icon); // not in the original
	if (icon < 0 || icon >= MAXQUART)
	{
		return FALSE;
	}
	if (icon == 324 && m_time / 4 % 20 < 18)
	{
		return TRUE; // original: 0x414c47
	}
	for (int i = 0; i < 16; i++)
	{
		if (table_decor_quart[icon * 16 + i] == 0)
		{
			return FALSE;
		}
	}
	return TRUE;
}

BOOL CDecor::IsVentillo(POINT pos)
{
	int num = 0;
	BOOL flag = FALSE;
	POINT tinyPoint;
	pos.x += 30;
	pos.y += 30;
	if (pos.x < 0 || pos.x >= g_celX * DIMOBJX || pos.y < 0 || pos.y >= g_celY * DIMOBJY)
	{
		return FALSE;
	}
	int icon = m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon;
	if (icon < 126 || icon > 137)
	{
		return FALSE;
	}
	if (icon == 126)
	{
		if (pos.x % 64 <= 16)
		{
			flag = TRUE;
		}
		tinyPoint.x = -64;
		tinyPoint.y = 0;
		num = 110;
	}
	if (icon == 129)
	{
		if (pos.x % 64 >= 48)
		{
			flag = TRUE;
		}
		tinyPoint.x = 64;
		tinyPoint.y = 0;
		num = 114;
	}
	if (icon == 132)
	{
		if (pos.y % 64 <= 32)
		{
			flag = TRUE;;
		}
		tinyPoint.x = 0;
		tinyPoint.y = -64;
		num = 118;
	}
	if (icon == 135)
	{
		if (pos.y % 64 >= 48)
		{
			flag = TRUE;
		}
		tinyPoint.x = 0;
		tinyPoint.y = 64;
		num = 122;
	}
	if (!flag)
	{
		return FALSE;
	}
	ModifDecor(pos, -1);
	do
	{
		pos.x += tinyPoint.x;
		pos.y += tinyPoint.y;
		if (num != m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon)
		{
			break;
		}
		ModifDecor(pos, -1);
	} while (pos.x >= 0 && pos.x < g_celX * DIMOBJX && pos.y >= 0 && pos.y < g_celY * DIMOBJY);
	return TRUE;
}

void CDecor::ModifDecor(POINT pos, int icon, BOOL bMulti)
{
	m_decor[pos.x / DIMOBJX][pos.y / DIMOBJY].icon = icon;
	ShareBlock(pos.x / DIMOBJX, pos.y / DIMOBJY, icon); // original: PK_MODIFDECOR for the others in a battle, if bMulti
}

BOOL CDecor::IsRightBorder(int x, int y, int dx, int dy)
{
	int num = (m_dimDecor.x != 0) ? g_celX : 10; // original: 100, like in the next line
	int num2 = (m_dimDecor.y != 0) ? g_celY : 8;
	if (x < 0 || x >= num || y < 0 || y >= num2)
	{
		return TRUE;
	}
	int icon = m_decor[x + dx][y + dy].icon;
	if (icon < 386 || icon > 397)
	{
		switch (icon)
		{
		case 400: // original: 0x41a1a0 (no case 245)
			break;
		case 250:
		case 251:
		case 252:
		case 253:
		case 254:
		case 255:
		case 256:
		case 257:
		case 258:
		case 259:
		case 260:
			icon = m_decor[x][y].icon;
			if (icon >= 250)
			{
				return icon <= 260;
			}
			return FALSE;
		default:
			icon = m_decor[x][y].icon;
			if (WaterGetColor(icon) != -1 && WaterIsSurf(icon)) return (dy != -1); // not in the original, like the next one
			if (icon >= ICON_TEAMDOOR && icon < ICON_TEAMSWITCH) return (dy != 0);
			if (icon >= ICON_KEYDOOR && icon < ICON_KEYDOOR + NBKEYMORE) return (dy != 0);
			if (icon >= ICON_ONEWAY && icon < ICON_ONEWAY + NBONEWAY) return (icon < ICON_ONEWAY + ONEWAY_UP) ? (dy != 0) : (dx != 0);
			if (icon == ICON_ICE + NBICE - 1) return (dx != 0);
			if (icon == ICON_FIELD || icon == ICON_FIELDOFF) return FALSE;
			if (ChestDoorIs(icon)) return (dy != 0);
			switch (icon)
			{
			case -1:
				return FALSE;
			case 32:
			case 33:
			case 34:
				return FALSE;
			case 68:
			case CEL_LAVAFIRST:
			case 92:
				return (dy != -1);
			case 317:
				return (dy != 1);
			case 19:
			case 21:
			case 25:
			case 26:
			case 28:
				return (dy != 1);
			case 27:
				return (dx == 0);
			case 45:
			case 46:
			case 47:
				return (dy != 1);
			default:
				switch (icon)
				{
				case 15:
				case 16:
				case 75:
				case 89:
				case 90:
				case 155:
					return (dx != -1 && dy != 1);
				case 17:
				case 18:
				case 74:
				case 87:
				case 88:
				case 154:
					return (dx != 1 && dy != 1);
				case 76:
				case 77:
				case 199:
				case 200:
					return (dx == 0);
				case 110:
				case 111:
				case 112:
				case 113:
				case 114:
				case 115:
				case 116:
				case 117:
				case 118:
				case 119:
				case 120:
				case 121:
				case 122:
				case 123:
				case 124:
				case 125:
					return FALSE;
				default:
					switch (icon)
					{
					case 126:
						return (dx == 1);
					case 129:
						return (dx == -1);
					case 132:
						return (dy == 1);
					case 135:
						return (dy == -1);
					case 139:
					case 140:
					case 141:
					case 142:
					case 143:
						return FALSE;
					default:
						switch (icon)
						{
						case 138:
							return (dy == -1);
						case 202:
							return FALSE;
						case 107:
						case 108:
						case 109:
						case 157:
							return (dx != 0);
						default:
							switch (icon)
							{
							case 309:
							case 310:
							case 410:
							case 411:
							case 412:
							case 413:
							case 414:
							case 415:
							case 416:
							case 417:
							case 418:
							case 419:
							case 420:
								break;
							default:
								switch (icon)
								{
								case 182:
								case 183:
									return (dy != 0);
								case 334:
								case 335:
								case 336:
									return (dy != 0);
								default:
									if (icon >= 250 && icon <= 260)
									{
										return FALSE;
									}
									if (icon >= 264 && icon <= 282)
									{
										return FALSE;
									}
									switch (icon)
									{
									case 378:
										return FALSE;
									case 404:
									case 410:
										return FALSE;
									case 421:
									case 422:
									case 423:
									case 424:
									case 425:
									case 426:
									case 427:
									case 428:
									case 429:
									case 430:
									case 431:
									case 432:
									case 433:
									case 434:
									case 435:
									case 436:
									case 437:
									case 438:
									case 439:
									case 440:
										return (dy != 0);
									default:
										return TRUE;
									}
								}
							}
							break;
						case 158:
						case 159:
						case 160:
						case 161:
						case 162:
						case 163:
						case 164:
						case 165:
						case 166:
						case 167:
						case 168:
						case 169:
						case 170:
						case 171:
						case 172:
						case 173:
						case 174:
						case 175:
						case 176:
						case 177:
						case 178:
						case 179:
						case 180:
						case 181:
							break;
						}
						return (dy == 1);
					}
				}
			}
		}
	}
	icon = m_decor[x][y].icon;
	if ((icon < 386 || icon > 397) && icon != 400)
	{
		return FALSE; // original: 0x41a1a0
	}
	return TRUE;
}


BOOL CDecor::IsFromage(POINT cel)
{
	if (!IsValidCel(cel)) return FALSE;

	int icon = m_decor[cel.x][cel.y].icon;
	return (icon >= 246 && icon <= 249) || icon == 339;
}

BOOL CDecor::IsGrotte(POINT cel)
{
	if (!IsValidCel(cel)) return FALSE;

	int icon = m_decor[cel.x][cel.y].icon;
	return icon == 284 || icon == 301 || icon == 337;
}

void CDecor::AdaptMidBorder(POINT cel)
{
	if (!IsValidCel(cel)) return;

	int old = m_decor[cel.x][cel.y].icon; // not in the original
	int num = 15;
	if (!IsRightBorder(cel.x, cel.y + 1, 0, -1 ))
	{
		num &= ~1;
	}
	if (!IsRightBorder(cel.x, cel.y - 1, 0, 1 )) // original: 0x41a715
	{
		num &= ~2;
	}
	if (!IsRightBorder(cel.x + 1, cel.y, -1, 0 ))
	{
		num &= ~4;
	}
	if (!IsRightBorder(cel.x - 1, cel.y, 1, 0 ))
	{
		num &= ~8;
	}
	int num2 = m_decor[cel.x][cel.y].icon;
	if (num2 == 156)
	{
		num2 = 35;
	}
	if (num2 == 252 || num2 == 253)
	{
		num2 = 251;
	}
	if (num2 == 255)
	{
		num2 = 254;
	}
	if (num2 == 362)
	{
		num2 = 347;
	}
	if (num2 == 363)
	{
		num2 = 348;
	}
	if (num2 >= 341 && num2 <= 346)
	{
		num2 = 341;
	}
	for (int i = 0; i < 144; i++)
	{
		if (num2 == table_adapt_decor[i])
		{
			num2 = table_adapt_decor[i / 16 * 16 + num];
			if (num2 == 35 && Chance() % 2 == 0)
			{
				num2 = 156;
			}
			if (num2 == 251)
			{
				num2 = Random(251, 253);
			}
			if (num2 == 254 && Chance() % 2 == 0)
			{
				num2 = 255;
			}
			if (num2 == 347 && Chance() % 2 == 0)
			{
				num2 = 362;
			}
			if (num2 == 348 && Chance() % 2 == 0)
			{
				num2 = 363;
			}
			if (num2 == 341)
			{
				num2 = Random(341, 346);
			}
			m_decor[cel.x][cel.y].icon = num2;
			return;
		}
	}
	num2 = m_decor[cel.x][cel.y].icon;
	if (num2 == -1 || (num2 >= 264 && num2 <= 282))
	{
		num = 15;
		if (!IsFromage(POINT(cel.x, cel.y + 1)))
		{
			num &= ~1;
		}
		if (!IsFromage(POINT(cel.x, cel.y - 1)))
		{
			num &= ~2;
		}
		if (!IsFromage(POINT(cel.x + 1, cel.y)))
		{
			num &= ~4;
		}
		if (!IsFromage(POINT(cel.x - 1, cel.y)))
		{
			num &= ~8;
		}
		num2 = table_adapt_fromage[num];
		if (num2 == 268 && Chance() % 2 == 0)
		{
			num2 = 279;
		}
		if (num2 == 269 && Chance() % 2 == 0)
		{
			num2 = 280;
		}
		if (num2 == 264 && Chance() % 2 == 0)
		{
			num2 = 281;
		}
		if (num2 == 265 && Chance() % 2 == 0)
		{
			num2 = 282;
		}
		m_decor[cel.x][cel.y].icon = num2;
	}
	num2 = m_decor[cel.x][cel.y].icon;
	if (num2 == -1 || (num2 >= 285 && num2 <= 303 && num2 != 301))
	{
		num = 15;
		if (!IsGrotte(POINT(cel.x, cel.y + 1)))
		{
			num &= ~1;
		}
		if (!IsGrotte(POINT(cel.x, cel.y - 1)))
		{
			num &= ~2;
		}
		if (!IsGrotte(POINT(cel.x + 1, cel.y)))
		{
			num &= ~4;
		}
		if (!IsGrotte(POINT(cel.x - 1, cel.y)))
		{
			num &= ~8;
		}
		num2 = table_adapt_fromage[num + 16];
		if (num2 == 289 && Chance() % 2 == 0)
		{
			num2 = 300;
		}
		if (num2 == 285 && Chance() % 2 == 0)
		{
			num2 = 302;
		}
		if (num2 == 286 && Chance() % 2 == 0)
		{
			num2 = 303;
		}
		m_decor[cel.x][cel.y].icon = num2;
	}
	EdgeAppears(cel, old); // not in the original
}

void CDecor::AdaptBorder(POINT cel)
{
	AdaptMidBorder(cel);
	AdaptMidBorder(POINT(cel.x + 1, cel.y));
	AdaptMidBorder(POINT(cel.x - 1, cel.y));
	AdaptMidBorder(POINT(cel.x, cel.y + 1));
	AdaptMidBorder(POINT(cel.x, cel.y - 1));
	if (BlockIsWall(cel)) // original: icon != -1 && !IsPassIcon(icon)
	{
		BlockDelete(cel); // original: MoveObjectDelete
	}
	LightningAdapt(cel); // original: 304 gets up to 4 cells of lightning, and below an empty cell, up to 4 ones go away
}
