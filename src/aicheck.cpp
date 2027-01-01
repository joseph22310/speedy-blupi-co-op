// AiCheck.cpp
//

#include <windows.h>
#include <algorithm>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aibuild.h"
#include "buildcheck.h"
#include "chestdoor.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "electric.h"
#include "gravity.h"
#include "lightning.h"
#include "event.h"
#include "hub.h"
#include "submarine.h"
#include "game.h"
#include "paint.h"
#include "resource.h"
#include "teleport.h"

extern CEvent*	g_pEvent;

// Not in the original: this looks for the usual mistakes in a level: things that hang in the air, objects inside of blocks, keys
// without a door, and places that Blupi can't reach, or can't leave any more.
//
// The player gets them as a list in the editor (buildcheck.h), the AI helper (aihelp.h) as text: Tell is for him, Hint for the
// AI helper. This one also gets to know what is only a matter of taste, such as bare places, or blocks that touch nothing else.
//
// The way of Blupi is only simulated roughly here: he stands in a cell, and gets to other ones with a jump, by falling, swimming, or
// on a lift, with a vehicle, with a crate as a step, or stung by a wasp, which lets him float. When it is not clear whether he can do
// something, he can. So what he can't reach here is a mistake nearly always.

#define MAXHINT		8				// of one kind
#define MAXTIME		15000			// ms
#define SWITCHROW	20				// how far a switch reaches, see CDecor::SwitchRow

enum // of what kind a hint is
{
	HINT_MISSING, HINT_FLOAT, HINT_BLOCK, HINT_WAY, HINT_KEY, HINT_REACH, HINT_STUCK, HINT_BARE, NBHINT
};

static const char* const	table_title[NBHINT] =
{
	"Needed", "Hangs in the air", "Inside of a block", "Ways of what moves", "Doors, keys and switches", "Blupi can't get there, it seems",
	"Blupi can't get out of there any more to reach a goal", "Looks bare, or is long and flat",
};

static std::vector<std::string>	g_hint[NBHINT];
static int		g_nbHint[NBHINT];
static std::vector<LevelProblem>*	g_pList = NULL;	// for the player, or NULL
static int		g_most = MAXTIME;
static std::vector<BYTE>	g_there;		// for each cell: THERE_...

#define THERE_CARRIER	1					// a crate or a lift: something can stand on it
#define THERE_SWITCH	2					// a timed switch

void AiHelper::Hint(int kind, const char* pText, ...)
{
	char	text[400];
	va_list	list;

	if (++g_nbHint[kind] > MAXHINT) return;
	va_start(list, pText);
	_vsnprintf(text, sizeof(text) - 1, pText, list);
	va_end(list);
	text[sizeof(text) - 1] = 0;
	g_hint[kind].push_back(text);
}

// What many levels of the original games have too isn't a problem: goals and bars in the air, bombs that rest, lifts through blocks...

static BOOL IsUsual(int text, int menu, int index)
{
	static const int	table[][3] =
	{
		{ TX_CHECKGROUND, 10, 0 }, { TX_CHECKGROUND, 9, 1 }, { TX_CHECKCEILING, 8, 4 }, { TX_CHECKNOTHING, 1, 9 }, { TX_CHECKSTILL, 6, 10 }, { TX_CHECKTHROUGH, 6, 10 },
		{ TX_CHECKTHROUGH, 6, 0 }, { TX_CHECKTHROUGH, 6, 1 }, { TX_CHECKTHROUGH, 6, 2 }, { TX_CHECKTHROUGH, 6, 3 }, { TX_CHECKTHROUGH, 6, 4 },
	};
	int		i;

	for (i = 0; i < sizeof(table) / sizeof(table[0]); i++)
	{
		if (table[i][0] == text && table[i][1] == menu && table[i][2] == index) return TRUE;
	}
	return FALSE;
}

void AiHelper::Tell(int text, int menu, int index, int channel, int icon, DWORD paint, RECT area, int value, int value2)
{
	LevelProblem	problem;

	if (g_pList == NULL || g_pList->size() >= MAXPROBLEM || IsUsual(text, menu, index)) return;
	problem.text    = text;
	problem.value   = value;
	problem.value2  = value2;
	problem.menu    = menu;
	problem.index   = index;
	problem.channel = channel;
	problem.icon    = icon;
	problem.paint   = paint;
	problem.area    = area;
	g_pList->push_back(problem);
}

void AiHelper::TellCell(int text, int x, int y, BOOL bBig, int value, int value2)
{
	BuildItem		item;
	const Cellule*	pCell = bBig ? &m_pDecor->m_bigDecor[x][y] : &m_pDecor->m_decor[x][y];
	int				dim = (bBig && pCell->icon != BIGMARINE) ? 2 : 1;

	if (!BuildFindBlock(bBig, pCell->icon, &item)) item.menu = item.index = 0;
	Tell(text, item.menu, item.index, (dim == 2) ? CHEXPLO : CHOBJECT, GetShownIcon(pCell->icon), CellGetPaint(pCell), RECT(x, y, x + dim, y + dim), value, value2);
}

// pCel: another place than its own

void AiHelper::TellObject(int text, int rank, const POINT* pCel, int value, int value2)
{
	BuildItem			item;
	const MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	POINT				cel = (pCel != NULL) ? *pCel : ObjectGetCel(pObject->posStart);

	if (!BuildFindObject(pObject, &item)) item.menu = item.index = 0;
	Tell(text, item.menu, item.index, ObjectGetChannel(pObject), ObjectGetIcon(pObject), ObjectGetPaint(pObject), RECT(cel.x, cel.y, cel.x + 1, cel.y + 1), value, value2);
}

// Where something can stand on, and the switches: they are asked for again and again.

void AiHelper::CheckBegin()
{
	POINT	cel;
	int		i, type;

	g_there.assign(g_celX * g_celY, 0);
	for (i = 0; i < g_nbPlace; i++)
	{
		type = m_pDecor->m_moveObject[i].type;
		if (type != TYPE_TIMED && type != TYPE_CAISSE && type != TYPE_ASCENSEUR) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[i].posStart);
		if (IsInside(cel)) g_there[cel.x * g_celY + cel.y] |= (type == TYPE_TIMED) ? THERE_SWITCH : THERE_CARRIER;
	}
}

static std::string GetName(BOOL bBig, int icon)
{
	BuildItem		item;
	const AiItem*	pItem = BuildFindBlock(bBig, icon, &item) ? AiItemOf(item.menu, item.index) : NULL;

	return (pItem != NULL) ? pItem->pName : "something";
}

static std::string GetName(const MoveObject* pObject)
{
	BuildItem		item;
	const AiItem*	pItem = BuildFindObject(pObject, &item) ? AiItemOf(item.menu, item.index) : NULL;

	return (pItem != NULL) ? pItem->pName : "something";
}

/////////////////////////////////////////////////////////////////////////////
// What stands on the ground, and what hangs?

struct Foot
{
	int		icon, left, right;		// pixels of the large pictures at the bottom
};

static const Foot	table_foot[] =
{
	{ 16, 59, 71 }, { 17, 48, 60 }, { 18, 43, 81 }, { 19, 42, 99 }, { 20, 47, 64 }, { 21, 28, 95 }, { 22, 34, 107 }, { 23, 2, 87 }, { 24, 4, 120 }, { 25, 4, 125 },
	{ 26, 9, 119 }, { 27, 2, 120 }, { 28, 34, 99 }, { 29, 15, 117 }, { 30, 44, 90 }, { 31, 11, 84 }, { 36, 6, 103 }, { 37, 35, 114 }, { 38, 7, 126 }, { 39, 29, 121 },
	{ 40, 0, 127 }, { 41, 47, 68 }, { 42, 76, 97 }, { 43, 35, 109 }, { 44, 12, 121 }, { 45, 47, 55 }, { 46, 32, 82 }, { 47, 18, 92 }, { 69, 43, 85 },
	{ 87, 39, 87 }, { 88, 25, 102 }, { 89, 33, 95 },
};

// Can something stand here on what is in this cell?

BOOL AiHelper::IsGround(int x, int y)
{
	return y >= m_pDecor->BuildGetAll().bottom || IsSolid(x, y);
}

static const POINT	table_pull[NBGRAVITY] = { { 0, 0 }, { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };	// see GravityGetMachine

static BOOL IsIn(int value, const int* pList, int nb)
{
	int		i;

	for (i = 0; i < nb && pList[i] != value; i++);
	return i < nb;
}

#define ISIN(value, list)	IsIn(value, list, sizeof(list) / sizeof(list[0]))

void AiHelper::CheckBig()
{
	RECT	all = m_pDecor->BuildGetAll();
	int		x, y, i, icon, edge, from, to, nb;

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			icon = m_pDecor->m_bigDecor[x][y].icon;
			if (icon == -1) continue;
			if (icon == BIGMARINE)
			{
				if (!IsGround(x, y + 1)) { Hint(HINT_FLOAT, "seaweed (%d, %d) needs ground at y = %d", x, y, y + 1); TellCell(TX_CHECKGROUND, x, y, TRUE); }
				continue;
			}
			if (icon >= 66 && icon <= 68)
			{
				if (y > 0 && !IsGround(x, y - 1) && !IsGround(x + 1, y - 1)) { Hint(HINT_FLOAT, "slime_curtain (%d, %d) needs a ceiling at y = %d", x, y, y - 1); TellCell(TX_CHECKCEILING, x, y, TRUE); }
				continue;
			}
			for (i = 0; i < sizeof(table_foot) / sizeof(table_foot[0]) && table_foot[i].icon != icon; i++);
			if (i == sizeof(table_foot) / sizeof(table_foot[0])) continue;
			edge = min(10, (table_foot[i].right - table_foot[i].left) / 4);
			from = (x * DIMOBJX + table_foot[i].left + edge) / DIMOBJX;
			to   = (x * DIMOBJX + table_foot[i].right - edge) / DIMOBJX;
			for (nb = 0, i = from; i <= to; i++) nb += !IsGround(i, y + 2);
			if (nb > 0) { Hint(HINT_FLOAT, "%s (%d, %d) needs solid ground at y = %d, from x = %d to %d", GetName(TRUE, icon).c_str(), x, y, y + 2, from, to); TellCell(TX_CHECKGROUND, x, y, TRUE); }
			for (nb = 0, i = from; i <= to; i++) nb += IsSolid(i, y + 1) && IsSolid(i, y);
			if (nb > to - from) { Hint(HINT_BLOCK, "%s (%d, %d) is hidden behind blocks", GetName(TRUE, icon).c_str(), x, y); TellCell(TX_CHECKBEHIND, x, y, TRUE); }
		}
	}
}

// Springs and machines for lightning that point to another side than those of the original: what is behind them?

static POINT GetHold(int icon)
{
	if (icon == ICON_SPRINGDOWN) return POINT(0, -1);
	if (icon == ICON_SPRINGSIDE || icon == ICON_SPRINGSIDE + 1) return POINT((icon == ICON_SPRINGSIDE) ? -1 : 1, 0);
	if (!LightningIsMaker(icon) || icon == ICON_LIGHTNINGMAKER) return POINT(0, 0);
	return POINT(-LightningGetWay(icon).x, -LightningGetWay(icon).y);
}

// The small ones. A row of columns must hold on to something at one end at least.

void AiHelper::CheckBlocks()
{
	static const int	pole[] = { 76, 77, 199, 198, 200, 201, 235, 236, 375, 376, 377, 399, 400, 182, 183 };
	static const int	hang[] = { 304, 317, 404, 410, 138, 202 };
	RECT	all = m_pDecor->BuildGetAll();
	POINT	hold;
	int		x, y, icon, from, to;

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			icon = m_pDecor->m_decor[x][y].icon;
			if (icon == -1) continue;
			if (((icon >= 158 && icon <= 184 && icon != 182 && icon != 183) || icon == 398) && !IsGround(x, y + 1)) { Hint(HINT_FLOAT, "%s (%d, %d) needs ground below", GetName(FALSE, icon).c_str(), x, y); TellCell(TX_CHECKGROUND, x, y); }
			if ((icon == 68 || icon == ICON_LAVAFIRST) && !IsGround(x, y + 1)) { Hint(HINT_FLOAT, "%s (%d, %d) needs solid ground directly below: it is only one row high", GetName(FALSE, icon).c_str(), x, y); TellCell(TX_CHECKGROUND, x, y); }
			if (ISIN(icon, hang) && y > 0 && !IsGround(x, y - 1) && !((icon == 138 || icon == 202) && (GetIcon(x - 1, y) == icon || GetIcon(x + 1, y) == icon || IsSolid(x - 1, y) || IsSolid(x + 1, y))))
			{
				Hint(HINT_FLOAT, "%s (%d, %d) needs a ceiling above", GetName(FALSE, icon).c_str(), x, y);
				TellCell(TX_CHECKCEILING, x, y);
			}
			hold = GetHold(icon);
			if (hold.x != 0 && !IsSolid(x + hold.x, y))
			{
				Hint(HINT_FLOAT, "%s (%d, %d) needs a wall at its %s", GetName(FALSE, icon).c_str(), x, y, (hold.x < 0) ? "left" : "right");
				TellCell(TX_CHECKWALL, x, y);
			}
			if (hold.y != 0 && y + hold.y >= 0 && !IsGround(x, y + hold.y))
			{
				Hint(HINT_FLOAT, (hold.y < 0) ? "%s (%d, %d) needs a ceiling above" : "%s (%d, %d) needs ground below", GetName(FALSE, icon).c_str(), x, y);
				TellCell((hold.y < 0) ? TX_CHECKCEILING : TX_CHECKGROUND, x, y);
			}
			if (icon >= 401 && icon <= 403 && !IsSolid(x - 1, y) && !IsSolid(x + 1, y) && !IsSolid(x, y - 1)) { Hint(HINT_FLOAT, "spider_web (%d, %d) needs a corner", x, y); TellCell(TX_CHECKCORNER, x, y); }
			if (!ISIN(icon, pole) || ISIN(GetIcon(x, y - 1), pole)) continue;
			for (from = to = y; ISIN(GetIcon(x, to + 1), pole); to++);
			if (!IsGround(x, to + 1) && !IsSolid(x, from - 1)) { Hint(HINT_FLOAT, "%s (%d, %d) to (%d, %d) holds on to nothing", GetName(FALSE, icon).c_str(), x, from, x, to); TellCell(TX_CHECKNOTHING, x, from); }
		}
	}
}

// Blocks that hang together, but don't touch the edge of the level or a column.

void AiHelper::CheckIslands()
{
	static const POINT	table_next[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	RECT	all = m_pDecor->BuildGetAll(), box;
	std::vector<BYTE>	seen(all.right * all.bottom, 0);
	std::vector<POINT>	list;
	POINT	cel, next;
	size_t	i;
	int		x, y, j, icon, nbSmall;
	BOOL	bEdge;

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			icon = m_pDecor->m_decor[x][y].icon;
			if (seen[y * all.right + x] || icon == -1 || WaterIs(icon) || (icon >= 110 && icon <= 125) || LightningIs(icon)) continue;
			list.assign(1, POINT(x, y));
			seen[y * all.right + x] = TRUE;
			SetRect(&box, x, y, x, y);
			bEdge   = FALSE;
			nbSmall = 0;
			for (i = 0; i < list.size(); i++)
			{
				cel = list[i];
				icon = m_pDecor->m_decor[cel.x][cel.y].icon;
				if (cel.x == 0 || cel.y == 0 || cel.x == all.right - 1 || cel.y == all.bottom - 1) bEdge = TRUE;
				nbSmall += (icon == 324 || icon == 364 || icon == 214 || (icon >= 330 && icon <= 333) || (icon >= ICON_ENTER && icon < ICON_EXIT + NBCUSTOMCOLOR));
				box.left   = min(box.left, cel.x);
				box.top    = min(box.top, cel.y);
				box.right  = max(box.right, cel.x);
				box.bottom = max(box.bottom, cel.y);
				for (j = 0; j < 4; j++)
				{
					next = cel + table_next[j];
					if (!PtInRect(&all, next) || seen[next.y * all.right + next.x]) continue;
					icon = m_pDecor->m_decor[next.x][next.y].icon;
					if (icon == -1 || WaterIs(icon) || (icon >= 110 && icon <= 125) || LightningIs(icon)) continue;
					seen[next.y * all.right + next.x] = TRUE;
					list.push_back(next);
				}
			}
			if (bEdge || nbSmall == (int)list.size()) continue;		// thin platforms and teleporters can be in the air
			Hint(HINT_FLOAT, "the blocks from (%d, %d) to (%d, %d) touch nothing else: connect them to a wall, or put columns below or ropes above", (int)box.left, (int)box.top, (int)box.right, (int)box.bottom);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// Objects

void AiHelper::CheckTeleporters(int nbChest)
{
	TelePlace*	pList;
	int			nb = TeleCollect(m_pDecor->m_decor.cell, m_pDecor->m_decor.GetNb(), &pList), i, j, x, y;
	std::string	name;

	for (i = 0; i < nb; i++)
	{
		x = pList[i].cell / g_celY;
		y = pList[i].cell % g_celY;
		name = GetName(FALSE, pList[i].icon);
		for (j = 0; j < nb && TeleGetGoal(pList, nb, j) != i; j++);
		if (TeleGetGoal(pList, nb, i) == -1 && !(pList[i].icon >= ICON_EXIT && pList[i].icon < ICON_EXIT + NBCUSTOMCOLOR))
		{
			Hint(HINT_KEY, "%s (%d, %d) leads nowhere: it needs another one with the same look or the same color", name.c_str(), x, y);
			TellCell(TX_CHECKNOWHERE, x, y);
		}
		else if (pList[i].need > nbChest)
		{
			Hint(HINT_KEY, "%s (%d, %d) needs %d chests, but there are only %d", name.c_str(), x, y, pList[i].need, nbChest);
			TellCell(TX_CHECKCHESTS, x, y, FALSE, pList[i].need, nbChest);
		}
		else if (j == nb && !(pList[i].icon >= ICON_ENTER && pList[i].icon < ICON_ENTER + NBCUSTOMCOLOR))
		{
			Hint(HINT_KEY, "no teleporter leads to %s (%d, %d). If there are more than two with the same look, give each pair a color of its own", name.c_str(), x, y);
			TellCell(TX_CHECKNOWAY, x, y);
		}
	}
	free(pList);
}

BOOL AiHelper::HasSwitch(int x, int y)
{
	int		i;

	if (y < 0 || y >= g_celY) return FALSE;
	for (i = max(x - SWITCHROW, 0); i <= x + SWITCHROW && i < g_celX; i++)
	{
		if (GetIcon(i, y) == 384 || GetIcon(i, y) == 385 || (g_there[i * g_celY + y] & THERE_SWITCH)) return TRUE;
	}
	return FALSE;
}

void AiHelper::CheckObjects()
{
	RECT	all = m_pDecor->BuildGetAll(), start;
	int		key[6] = { 0 }, door[6] = { 0 }, plate[4] = { 0 }, gate[4] = { 0 };
	int		firstKey[6];						// the first one of each color
	POINT	firstDoor[6], firstPlate[4], firstGate[4], mostDoor, front;
	int		i, j, x, y, nb, icon, nbChest = 0, most = 0, rank;
	std::vector<POINT>	field;
	std::vector<BYTE>	seen(g_celX * g_celY, FALSE);
	POINT	cel, end, at;
	std::string	name;
	MoveObject*	pObject;
	BOOL	bGoal = m_pDecor->HubIs(), bLift, bSwitch;		// a hub doesn't need one
	HubDoor	hub;
	int		text;

	nbChest = m_pDecor->ChestCount();
	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_pDecor->m_moveObject[i];
		if (pObject->type == 0 || CustomIsText(pObject->type)) continue;
		cel  = ObjectGetCel(pObject->posStart);
		end  = ObjectGetCel(pObject->posEnd);
		name = GetName(pObject);
		bGoal   |= (pObject->type == TYPE_GOAL || pObject->type == TYPE_CLE);
		rank = KeyGetRank(pObject->type);
		if (rank >= 0 && rank < 6 && key[rank]++ == 0) firstKey[rank] = i;
		if (pObject->type == TYPE_HUBDOOR)
		{
			HubGetDoor(pObject, &hub);
			text = hub.bBack ? 0 : g_pEvent->HubGetProblem(hub.level);
			if (text != 0) TellObject(text, i, NULL, hub.level);
			if (text == TX_CHECKHUBNONE) Hint(HINT_KEY, "%s (%d, %d) leads nowhere: it needs a level", name.c_str(), cel.x, cel.y);
			else if (text != 0) Hint(HINT_KEY, "%s (%d, %d) can't lead to level %d", name.c_str(), cel.x, cel.y, hub.level);
		}
		bLift = (pObject->type == TYPE_ASCENSEUR || pObject->type == TYPE_ASCENSEURs || pObject->type == TYPE_ASCENSEURsi);

		nb = max(abs(end.x - cel.x), abs(end.y - cel.y));
		for (j = 0; j <= nb; j++)
		{
			at = (nb == 0) ? cel : POINT(cel.x + (int)floor((double)(end.x - cel.x) * j / nb + 0.5), cel.y + (int)floor((double)(end.y - cel.y) * j / nb + 0.5));
			if (IsSolid(at.x, at.y) && !(bLift && (j == 0 || j == nb)))		// at its ends, a lift can be a part of the ground
			{
				if (nb == 0) TellObject(TX_CHECKINSIDE, i);
				else         TellObject(TX_CHECKTHROUGH, i, &at);
				if (nb == 0) Hint(HINT_BLOCK, "%s (%d, %d)", name.c_str(), cel.x, cel.y);
				else Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d) goes through a block at (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if (pObject->type == TYPE_POISSON && !WaterIs(GetIcon(at.x, at.y)))
			{
				TellObject(TX_CHECKWATER, i, &at);
				Hint(HINT_WAY, "fish from (%d, %d) to (%d, %d) isn't in water at (%d, %d)", cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if ((pObject->type == TYPE_BULLDOZER || pObject->type == TYPE_BLUPITANK || pObject->type == TYPE_CREATURE) && !IsGround(at.x, at.y + 1))
			{
				TellObject(TX_CHECKNOGROUND, i, &at);
				Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d) has no ground below (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if (bLift && j > 0 && j < nb && cel.x == end.x && IsSolid(at.x, at.y - 1) && end.y < cel.y)
			{
				TellObject(TX_CHECKROOM, i, &at);
				Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d): there is no room for Blupi on it below (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y - 1);
				break;
			}
		}
		if (nb == 0 && IsMovingType(pObject->type) && pObject->type != TYPE_ASCENSEURs && pObject->type != TYPE_ASCENSEURsi) { Hint(HINT_WAY, "%s (%d, %d) doesn't move: it has no way", name.c_str(), cel.x, cel.y); TellObject(TX_CHECKSTILL, i); }

		if (nb > 0 || IsSolid(cel.x, cel.y)) continue;
		switch (pObject->type)
		{
		case TYPE_BOMBEUP:
		case TYPE_NESTWASP:
			if (cel.y > 0 && !IsGround(cel.x, cel.y - 1)) { Hint(HINT_FLOAT, "%s (%d, %d) needs a ceiling above", name.c_str(), cel.x, cel.y); TellObject(TX_CHECKCEILING, i); }
			break;
		case TYPE_BOMBELEFT:
		case TYPE_BOMBERIGHT:
			if (!IsSolid(cel.x - 1, cel.y) && !IsSolid(cel.x + 1, cel.y)) { Hint(HINT_FLOAT, "%s (%d, %d) needs a wall beside it", name.c_str(), cel.x, cel.y); TellObject(TX_CHECKWALL, i); }
			break;
		case TYPE_BOMBEDOWN:
		case TYPE_CAISSE:
		case TYPE_SIGN:
		case TYPE_NPC:
		case TYPE_HUBDOOR:
		case TYPE_TIMED:
		case TYPE_AIR:
		case TYPE_CHARGE:
		case TYPE_GOAL:
		case TYPE_CLE:
		case TYPE_HELICO:
		case TYPE_OVER:
		case TYPE_JEEP:
		case TYPE_TANK:
		case TYPE_SKATE:
			if (SubIs(pObject)) // it can be anywhere in the water
			{
				if (!WaterIs(GetIcon(cel.x, cel.y))) { Hint(HINT_FLOAT, "%s (%d, %d) must be in water", name.c_str(), cel.x, cel.y); TellObject(TX_CHECKSUB, i); }
				break;
			}
			if (IsGround(cel.x, cel.y + 1)) break;
			if (IsInside(POINT(cel.x, cel.y + 1)) && (g_there[cel.x * g_celY + cel.y + 1] & THERE_CARRIER)) break;
			TellObject(TX_CHECKGROUND, i);
			Hint(HINT_FLOAT, "%s (%d, %d) needs ground below", name.c_str(), cel.x, cel.y);
			break;
		}
	}

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			icon = m_pDecor->m_decor[x][y].icon;
			if (icon == -1) continue;
			rank = DoorGetKey(icon);
			if (rank >= 0 && rank < 6)
			{
				if (door[rank]++ == 0) firstDoor[rank] = POINT(x, y);
				if ((!IsSolid(x, y - 1) || !IsSolid(x, y + 1)) && DoorGetKey(GetIcon(x, y - 1)) == -1 && DoorGetKey(GetIcon(x, y + 1)) == -1) { Hint(HINT_KEY, "the door (%d, %d) doesn't fill its passage: there must be a block above and below", x, y); TellCell(TX_CHECKPASSAGE, x, y); }
			}
			if (ChestDoorGet(icon) > most)
			{
				most     = ChestDoorGet(icon);
				mostDoor = POINT(x, y);
			}
			if (icon >= ICON_TEAMSWITCH && icon < ICON_TEAMSWITCH + 4 && plate[icon - ICON_TEAMSWITCH]++ == 0) firstPlate[icon - ICON_TEAMSWITCH] = POINT(x, y);
			if (icon >= ICON_TEAMDOOR && icon < ICON_TEAMDOOR + 4 && gate[icon - ICON_TEAMDOOR]++ == 0) firstGate[icon - ICON_TEAMDOOR] = POINT(x, y);
			if (((icon >= 330 && icon <= 333) || (icon >= ICON_ENTER && icon < ICON_EXIT + 4)) && (IsSolid(x, y + 1) || !IsGround(x, y + 2))) { Hint(HINT_KEY, "%s (%d, %d): (%d, %d) must be empty, with ground at y = %d, so that Blupi can stand below it", GetName(FALSE, icon).c_str(), x, y, x, y + 1, y + 2); if (IsSolid(x, y + 1) || (icon >= ICON_ENTER && icon < ICON_ENTER + NBCUSTOMCOLOR)) TellCell(TX_CHECKBELOW, x, y); }
			if (icon == ICON_FIELD && !seen[x * all.bottom + y])
			{
				m_pDecor->FieldGetArea(POINT(x, y), &field, &seen);
				for (bSwitch = FALSE, i = 0; i < (int)field.size() && !bSwitch; i++) bSwitch = HasSwitch(field[i].x, field[i].y);
				if (!bSwitch) { Hint(HINT_KEY, "no switch in a row of the electric field (%d, %d): it is always on, like lava", x, y); TellCell(TX_CHECKSWITCH, x, y); }
			}
			if (GravityIsMachine(icon))
			{
				front = POINT(x, y) + table_pull[GravityGetMachine(icon)];
				if (IsSolid(front.x, front.y) && GetIcon(front.x, front.y) != icon) { Hint(HINT_KEY, "a block is directly in front of the gravity_machine (%d, %d): it has no field", x, y); TellCell(TX_CHECKGRAVITY, x, y); }
			}
			if (icon != 378 && icon != 379) continue;
			if (!HasSwitch(x, y)) { Hint(HINT_KEY, "no switch in the row of the saw (%d, %d): Blupi must be able to jump over it", x, y); if (icon == 379) TellCell(TX_CHECKSWITCH, x, y); }
		}
	}
	for (i = 0; i < 6; i++)
	{
		static const char* const	color[6] = { "red", "green", "blue", "purple", "pink", "white" };

		if (door[i] > 0 && key[i] == 0) TellCell(TX_CHECKNOKEY, firstDoor[i].x, firstDoor[i].y);
		if (key[i] > 0 && door[i] == 0) TellObject(TX_CHECKNODOOR, firstKey[i]);
		if (door[i] > key[i] && key[i] > 0) TellCell(TX_CHECKFEWKEYS, firstDoor[i].x, firstDoor[i].y, FALSE, door[i], key[i]);
		if (door[i] > 0 && key[i] == 0) Hint(HINT_KEY, "there is a %s door, but no %s key", color[i], color[i]);
		if (key[i] > 0 && door[i] == 0) Hint(HINT_KEY, "there is a %s key, but no %s door", color[i], color[i]);
		if (door[i] > key[i] && key[i] > 0) Hint(HINT_KEY, "%d %s doors, but only %d keys: a key only opens one door", door[i], color[i], key[i]);
	}
	for (i = 0; i < 4; i++)
	{
		static const char* const	color[4] = { "red", "green", "blue", "yellow" };

		if (gate[i] > 0 && plate[i] == 0) TellCell(TX_CHECKNOPLATE, firstGate[i].x, firstGate[i].y);
		if (gate[i] == 0 && plate[i] > 0) TellCell(TX_CHECKNOGATE, firstPlate[i].x, firstPlate[i].y);
		if (gate[i] > 0 && plate[i] == 0) Hint(HINT_KEY, "team_door %s has no team_switch", color[i]);
		if (gate[i] == 0 && plate[i] > 0) Hint(HINT_KEY, "team_switch %s has no team_door", color[i]);
	}
	CheckTeleporters(nbChest);
	if (most > nbChest) TellCell(TX_CHECKCHESTS, mostDoor.x, mostDoor.y, FALSE, most, nbChest);
	if (!bGoal) Tell(TX_CHECKGOAL, 10, 0, CHELEMENT, 29, 0, RECT(0, 0, 0, 0));
	if (most > nbChest) Hint(HINT_KEY, "a chest_door needs %d chests, but there are only %d", most, nbChest);
	if (!bGoal) Hint(HINT_MISSING, "a goal");
	if (nbChest == 0) Hint(HINT_MISSING, "chests: there is none. That is possible, if the way itself is what the level is about");
	cel = ObjectGetCel(m_pDecor->m_blupiStartPos[0]);
	SetRect(&start, cel.x, cel.y, cel.x + 1, cel.y + 1);
	if (IsSolid(cel.x, cel.y)) Tell(TX_CHECKINSIDE, 10, 1, CHBLUPI, 0, 0, start);
	if (IsSolid(cel.x, cel.y)) Hint(HINT_MISSING, "a free place for the start: (%d, %d) is inside of a block", cel.x, cel.y);
	else
	{
		for (y = cel.y + 1; y < all.bottom && !IsSolid(cel.x, y); y++);
		if (y >= all.bottom) Tell(TX_CHECKGROUND, 10, 1, CHBLUPI, 0, 0, start);
		if (y >= all.bottom) Hint(HINT_MISSING, "ground below the start (%d, %d)", cel.x, cel.y);
	}
	for (x = 0, nb = 0; x < all.right; x++) nb += !IsSolid(x, all.bottom - 1) && !IsSolid(x, all.bottom - 2);
	if (nb > 0) Hint(HINT_MISSING, "a closed bottom: in %d columns, Blupi can fall out of the level and dies. That is only right if the player can see it, like a bottomless hole", nb);
}

/////////////////////////////////////////////////////////////////////////////
// The way of Blupi

enum
{
	CELL_FREE    = 0x01,		// he can be there
	CELL_WATER   = 0x02,
	CELL_BAR     = 0x04,
	CELL_LIFT    = 0x08,		// he stands on a lift there
	CELL_TOUCHED = 0x10,		// he comes through it
	CELL_NODE    = 0x20,		// and can stop there
	CELL_DEAD    = 0x40,		// he dies there
	CELL_OUT     = 0x80			// from there, the goal can be reached
};

struct LiftWay
{
	std::vector<int>	cell;	// where he stands on it
};

struct WayData
{
	int		dx, dy;
	std::vector<BYTE>	cell;
	std::vector<BYTE>	air;	// what happens if he falls from here is known
	std::vector<BYTE>	field;	// of a gravity machine: he gets everywhere in it
	std::vector<int>	node;	// all where he can stop
	std::vector<std::pair<int, int>>	edge;	// from where to where: cells where he stands, or AIR(cell)
	std::vector<LiftWay>	lift;
	std::vector<int>	liftOf;		// for each cell: the lift, or -1
	std::vector<std::pair<int, int>>	tele;	// where he stands below a teleporter, and where he comes out
	std::vector<BYTE>	isGoal;	// for each cell. A level can have several goals
	std::vector<int>	goal;	// their cells
	std::vector<int>	flown[2];	// for each cell: from which one he has flown (or hovered) here, or -1
	int		extra;				// more with a skateboard or a jeep
	int		step;				// higher with crates
	BOOL	bPower;				// with a lollipop
	BOOL	bShield;
	std::vector<BYTE>	found;	// for each object: he has it
};

struct JumpFar
{
	int		high;
	int		side[8];			// cells to the side, if he gets so much higher
};

#define THROWNX		6				// so far does a spring at a wall throw him, and so high if he jumps
#define THROWNY		3

#define MAXJUMPX	10				// more is never possible, also with a skateboard
#define MAXJUMPY	9

static const JumpFar	table_jump[5] =		// what he can do with the up key (measured in the game)
{
	{ 4, { 4, 3, 3, 3, 2 } }, { 5, { 5, 5, 4, 4, 4, 3 } },						// from the ground: usual, and with a lollipop
	{ 5, { 5, 5, 4, 4, 3, 3 } }, { 7, { 6, 6, 5, 5, 5, 4, 4, 3 } },				// from a spring
	{ 1, { 2, 1 } },																// from a bar
};

static WayData	g_way;

#define CEL(x, y)	((y) * g_way.dx + (x))
#define AIR(cell)	((cell) + g_way.dx * g_way.dy)		// he is there, but in the air

BOOL AiHelper::IsFree(int x, int y)
{
	return x >= 0 && y >= 0 && x < g_way.dx && y < g_way.dy && (g_way.cell[CEL(x, y)] & CELL_FREE);
}

static void AddNode(int from, int to)
{
	if (to < 0) return;
	if (from >= 0 && from != to) g_way.edge.push_back(std::make_pair(from, to));
	if (g_way.cell[to] & CELL_NODE) return;
	g_way.cell[to] |= CELL_NODE | CELL_TOUCHED;
	g_way.node.push_back(to);
}

// Does he stop there when he falls?

BOOL AiHelper::IsStop(int x, int y)
{
	return (g_way.cell[CEL(x, y)] & (CELL_WATER | CELL_BAR | CELL_LIFT)) || g_way.isGoal[CEL(x, y)] || (y + 1 < g_way.dy && IsSolid(x, y + 1));
}

// He falls. On his way down, he can get to what is directly beside him. Wind takes him along.

void AiHelper::Fall(int from, int x, int y)
{
	static std::vector<int>	todo;
	int		cell, i, j, icon, way;
	BOOL	bField;

	if (!IsFree(x, y)) return;
	cell = CEL(x, y);
	if (from != AIR(cell)) g_way.edge.push_back(std::make_pair(from, AIR(cell)));
	if (g_way.air[cell]) return;
	g_way.air[cell] = TRUE;
	todo.assign(1, cell);
	while (!todo.empty())
	{
		cell = todo.back();
		todo.pop_back();
		x = cell % g_way.dx;
		y = cell / g_way.dx;
		g_way.cell[cell] |= CELL_TOUCHED;
		if (g_way.cell[cell] & CELL_DEAD) continue;
		icon = GetIcon(x, y);
		if (IsStop(x, y)) AddNode(AIR(cell), cell);
		bField = g_way.field[cell];
		way = (GetIcon(x - 1, y) == ICON_SPRINGSIDE) - (GetIcon(x + 1, y) == ICON_SPRINGSIDE + 1);
		for (i = 0; way != 0 && i <= THROWNY && IsFree(x, y - i); i++)
		{
			for (j = (i == 0); j <= THROWNX && IsFree(x + way * j, y - i); j++)
			{
				g_way.edge.push_back(std::make_pair(AIR(cell), AIR(CEL(x + way * j, y - i))));
				if (g_way.air[CEL(x + way * j, y - i)]) continue;
				g_way.air[CEL(x + way * j, y - i)] = TRUE;
				todo.push_back(CEL(x + way * j, y - i));
			}
		}
		for (i = 0; i < 4; i++)
		{
			int		cx = x + (i == 0) - (i == 1), cy = y + (i == 2) - (i == 3);

			if (!IsFree(cx, cy)) continue;
			if (i < 2 && IsStop(cx, cy) && !(g_way.cell[CEL(cx, cy)] & CELL_DEAD)) AddNode(AIR(cell), CEL(cx, cy));
			if (i == 0 && !(icon >= 114 && icon <= 121) && !bField) continue;		// to the right
			if (i == 1 && !(icon >= 110 && icon <= 113) && !(icon >= 118 && icon <= 121) && !bField) continue;
			if (i == 2 && IsStop(x, y) && !bField) continue;
			if (i == 3 && !(icon >= 118 && icon <= 121) && !bField) continue;
			g_way.edge.push_back(std::make_pair(AIR(cell), AIR(CEL(cx, cy))));
			if (g_way.air[CEL(cx, cy)]) continue;
			g_way.air[CEL(cx, cy)] = TRUE;
			todo.push_back(CEL(cx, cy));
		}
	}
}

// Everything that he can do from here

void AiHelper::Walk(int cell)
{
	int		x = cell % g_way.dx, y = cell / g_way.dx, side, h, i, n, deep, high, flags = g_way.cell[cell], icon = GetIcon(x, y + 1), most, nb = 1;
	int		todo[(MAXJUMPX * 2 + 1) * MAXJUMPY];
	BYTE	seen[(MAXJUMPX * 2 + 1) * MAXJUMPY];
	const JumpFar*	pJump = &table_jump[(flags & CELL_BAR) ? 4 : (icon == 211) * 2 + g_way.bPower];
	size_t	k;

	if (flags & CELL_DEAD) return;
	high = pJump->high + ((flags & CELL_BAR) ? 0 : g_way.step);
	if (icon == 364 || icon == 324) Fall(cell, x, y + 2);	// it breaks, or vanishes for a moment
	if (flags & CELL_BAR) Fall(cell, x, y + 1);
	if (flags & CELL_LIFT)
	{
		const LiftWay*	pLift = &g_way.lift[g_way.liftOf[cell]];

		for (k = 0; k < pLift->cell.size(); k++) AddNode(cell, pLift->cell[k]);
		Fall(cell, x, y + 1);
	}
	if (flags & CELL_WATER)
	{
		for (i = 0; i < 4; i++)
		{
			int		cx = x + (i == 0) - (i == 1), cy = y + (i == 2) - (i == 3);

			if (!IsFree(cx, cy)) continue;
			if (g_way.cell[CEL(cx, cy)] & CELL_WATER) AddNode(cell, CEL(cx, cy));
			else Fall(cell, cx, cy);
		}
		if (y > 0 && IsFree(x, y - 1) && (g_way.cell[CEL(x, y - 1)] & CELL_WATER)) return;		// not at the surface
		high = 1 + g_way.bPower;	// onto a bank in the same row as the surface, not a higher one
	}

	// All that is in the reach of his jump, also around a corner
	memset(seen, FALSE, sizeof(seen));
	todo[0] = MAXJUMPX;
	seen[MAXJUMPX] = TRUE;
	while (nb > 0)
	{
		n = todo[--nb];
		h = n / (MAXJUMPX * 2 + 1);
		i = n % (MAXJUMPX * 2 + 1) - MAXJUMPX;
		Fall(cell, x + i, y - h);
		for (k = 0; k < 4; k++)
		{
			int		cx = i + (k == 0) - (k == 1), ch = h + (k == 2) - (k == 3);

			if (ch < 0 || ch > high || abs(cx) > min(pJump->side[max(ch - g_way.step, 0)] + ((flags & CELL_BAR) ? 0 : g_way.extra), MAXJUMPX) || !IsFree(x + cx, y - ch)) continue;
			n = ch * (MAXJUMPX * 2 + 1) + cx + MAXJUMPX;
			if (seen[n]) continue;
			seen[n] = TRUE;
			todo[nb++] = n;
		}
	}
	for (side = -1; side <= 1 && !(flags & CELL_BAR); side += 2)		// while he falls, he gets a little farther
	{
		most = min(pJump->side[0] + g_way.extra, MAXJUMPX);
		for (i = 1; i <= most && IsFree(x + side * i, y); i++);
		if (i <= most) continue;
		for (deep = 0; IsFree(x + side * (i - 1), y + deep) && deep < 16; )
		{
			if (++deep % 4 != 0 || !IsFree(x + side * i, y + deep) || !IsFree(x + side * (i - 1), y + deep)) continue;
			Fall(cell, x + side * i, y + deep);
			i++;
		}
	}
	for (k = 0; k < g_way.tele.size(); k++)
	{
		if (g_way.tele[k].first == cell) Fall(cell, g_way.tele[k].second % g_way.dx, g_way.tele[k].second / g_way.dx);
	}
}

// With a helicopter, he gets everywhere in the air. A hovercraft (bHover) only gets higher near the ground, also above lava.

void AiHelper::Fly(int cell, BOOL bHover)
{
	static std::vector<int>	todo;
	std::vector<int>*	pFlown = &g_way.flown[bHover];
	int		x, y, i, cx, cy, from = AIR(cell);

	if ((*pFlown)[cell] != -1)
	{
		g_way.edge.push_back(std::make_pair(from, AIR((*pFlown)[cell])));
		return;
	}
	todo.assign(1, cell);
	(*pFlown)[cell] = cell;
	while (!todo.empty())
	{
		x = todo.back() % g_way.dx;
		y = todo.back() / g_way.dx;
		todo.pop_back();
		Fall(from, x, y);
		for (i = 0; i < 4; i++)
		{
			cx = x + (i == 0) - (i == 1);
			cy = y + (i == 2) - (i == 3);
			if (!IsFree(cx, cy) || (*pFlown)[CEL(cx, cy)] != -1 || (g_way.cell[CEL(cx, cy)] & (CELL_DEAD | CELL_WATER))) continue;
			if (i == 3 && bHover && IsFree(x, y + 1) && !(g_way.cell[CEL(x, y + 1)] & CELL_DEAD) && IsFree(x, y + 2) && !(g_way.cell[CEL(x, y + 2)] & CELL_DEAD)) continue;
			(*pFlown)[CEL(cx, cy)] = cell;
			todo.push_back(CEL(cx, cy));
		}
	}
}

// What he finds on his way lets him get farther. TRUE: all has to be looked at again.

BOOL AiHelper::WayFind(int rank)
{
	const MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	POINT	cel = ObjectGetCel(pObject->posStart), end = ObjectGetCel(pObject->posEnd), at;
	int		type = pObject->type, i, x, nb;
	BOOL	bCrate = (type == TYPE_CAISSE);

	if (type != TYPE_HELICO && type != TYPE_OVER && type != TYPE_SKATE && type != TYPE_JEEP && type != TYPE_POWER && type != TYPE_SHIELD && type != TYPE_GUEPE && !bCrate) return FALSE;
	nb = max(abs(end.x - cel.x), abs(end.y - cel.y));
	for (i = 0; i <= nb; i++)
	{
		at = (nb == 0) ? cel : POINT(cel.x + (int)floor((double)(end.x - cel.x) * i / nb + 0.5), cel.y + (int)floor((double)(end.y - cel.y) * i / nb + 0.5));
		for (x = at.x - bCrate; x <= at.x + bCrate; x++)
		{
			if (IsFree(x, at.y) && (g_way.cell[CEL(x, at.y)] & CELL_TOUCHED)) break;
		}
		if (x <= at.x + bCrate) break;
	}
	if (i > nb) return FALSE;
	g_way.found[rank] = TRUE;
	if (SubIs(pObject)) return FALSE; // he can swim there too
	switch (type)
	{
	case TYPE_HELICO:
	case TYPE_GUEPE:		// he swells up, and floats
		Fly(CEL(at.x, at.y), FALSE);
		return FALSE;
	case TYPE_OVER:
		Fly(CEL(at.x, at.y), TRUE);
		return FALSE;
	case TYPE_SKATE:
	case TYPE_JEEP:
		if (g_way.extra > 0) return FALSE;
		g_way.extra = 3;
		return TRUE;
	case TYPE_POWER:
		if (g_way.bPower) return FALSE;
		g_way.bPower = TRUE;
		return TRUE;
	case TYPE_CAISSE:
		if (g_way.step > 0) return FALSE;
		g_way.step = 1;
		return TRUE;
	case TYPE_SHIELD:
		if (g_way.bShield) return FALSE;
		g_way.bShield = TRUE;
		for (i = 0; i < (int)g_way.cell.size(); i++) g_way.cell[i] &= ~CELL_DEAD;		// he gets through lava
		std::fill(g_way.air.begin(), g_way.air.end(), (BYTE)FALSE);
		return TRUE;
	}
	return FALSE;
}

void AiHelper::PrepareWay()
{
	RECT	all = m_pDecor->BuildGetAll();
	POINT	cel, end, at;
	TelePlace*	pList;
	int		x, y, i, j, k, icon, flags, nb;
	BOOL	bWall;

	g_way = WayData();
	g_way.dx = all.right;
	g_way.dy = all.bottom;
	nb = g_way.dx * g_way.dy;
	g_way.cell.assign(nb, 0);
	g_way.air.assign(nb, FALSE);
	g_way.field.assign(nb, FALSE);
	g_way.flown[0].assign(nb, -1);
	g_way.flown[1].assign(nb, -1);
	g_way.liftOf.assign(nb, -1);
	g_way.isGoal.assign(nb, FALSE);
	for (y = 0; y < g_way.dy; y++)
	{
		for (x = 0; x < g_way.dx; x++)
		{
			icon  = m_pDecor->m_decor[x][y].icon;
			flags = IsSolid(x, y) ? 0 : CELL_FREE;
			if (DoorGetKey(icon) != -1 || ChestDoorGet(icon) != 0 || (icon >= ICON_ONEWAY && icon < ICON_ONEWAY + NBONEWAY) || (icon >= ICON_TEAMDOOR && icon < ICON_TEAMDOOR + 4)) flags = CELL_FREE;
			if (icon == 126 || icon == 129 || icon == 132 || icon == 135) flags = CELL_FREE;		// a fan breaks
			if ((icon >= 330 && icon <= 333) || (icon >= ICON_ENTER && icon < ICON_EXIT + 4)) flags = 0;
			if (icon != -1 && (CellGetPaint(&m_pDecor->m_decor[x][y]) & PAINT_GHOST)) flags = CELL_FREE;
			else if (icon != -1)
			{
				if (WaterIs(icon)) flags |= CELL_WATER;
				if (icon == 68 || icon == CEL_LAVAFIRST) flags |= CELL_DEAD;
				if (icon == 138 || icon == 202) flags |= CELL_BAR;
			}
			g_way.cell[CEL(x, y)] = (BYTE)flags;
			if (!GravityIsMachine(icon) || (CellGetPaint(&m_pDecor->m_decor[x][y]) & PAINT_GHOST) || GravityGetMachine(icon) == GRAVITY_DOWN) continue;
			nb  = (m_pDecor->GravityGetEnd(POINT(x, y), GravityGetMachine(icon), &bWall) + DIMOBJX - 1) / DIMOBJX;
			at  = POINT(x, y);
			for (i = 0; i < nb; i++)
			{
				at = at + table_pull[GravityGetMachine(icon)];
				if (PtInRect(&all, at)) g_way.field[CEL(at.x, at.y)] = TRUE;
			}
		}
	}
	nb = TeleCollect(m_pDecor->m_decor.cell, m_pDecor->m_decor.GetNb(), &pList);
	for (i = 0; i < nb; i++)
	{
		j = TeleGetGoal(pList, nb, i);
		if (j == -1 || pList[i].cell % g_celY + 1 >= g_way.dy || pList[j].cell % g_celY + 1 >= g_way.dy) continue;
		g_way.tele.push_back(std::make_pair(CEL(pList[i].cell / g_celY, pList[i].cell % g_celY + 1), CEL(pList[j].cell / g_celY, pList[j].cell % g_celY + 1)));
	}
	free(pList);
	for (i = 0; i < g_nbPlace; i++)
	{
		const MoveObject*	pObject = &m_pDecor->m_moveObject[i];
		LiftWay	lift;

		cel = ObjectGetCel(pObject->posStart);
		end = ObjectGetCel(pObject->posEnd);
		if (pObject->type == 0 || !PtInRect(&all, cel) || !PtInRect(&all, end)) continue;
		if ((pObject->type == TYPE_GOAL || pObject->type == TYPE_CLE || (m_pDecor->HubIs() && pObject->type == TYPE_HUBDOOR)) && !g_way.isGoal[CEL(cel.x, cel.y)])
		{
			g_way.isGoal[CEL(cel.x, cel.y)] = TRUE;
			g_way.goal.push_back(CEL(cel.x, cel.y));
		}
		if (pObject->type != TYPE_ASCENSEUR && pObject->type != TYPE_ASCENSEURs && pObject->type != TYPE_ASCENSEURsi) continue;
		nb = max(abs(end.x - cel.x), abs(end.y - cel.y));
		for (j = 0; j <= nb; j++)
		{
			at = (nb == 0) ? cel : POINT(cel.x + (int)floor((double)(end.x - cel.x) * j / nb + 0.5), cel.y + (int)floor((double)(end.y - cel.y) * j / nb + 0.5));
			if (!IsFree(at.x, at.y - 1)) continue;
			k = CEL(at.x, at.y - 1);
			if (g_way.cell[k] & CELL_LIFT) continue;
			g_way.cell[k] |= CELL_LIFT;
			g_way.liftOf[k] = g_way.lift.size();
			lift.cell.push_back(k);
		}
		g_way.lift.push_back(lift);
	}
}

void AiHelper::CheckWay()
{
	static const int	table_need[] = { TYPE_TRESOR, TYPE_GOAL, TYPE_CLE, TYPE_CLE1, TYPE_CLE2, TYPE_CLE3, TYPE_CLE4, TYPE_CLE5, TYPE_CLE6, TYPE_EGG, TYPE_POWER, TYPE_SHIELD, TYPE_DRINK,
		TYPE_BULLET, TYPE_CHARGE, TYPE_DYNAMITE, TYPE_HELICO, TYPE_OVER, TYPE_JEEP, TYPE_TANK, TYPE_SKATE, TYPE_SIGN, TYPE_NPC, TYPE_HUBDOOR, TYPE_TIMED };
	DWORD	begin = GetTickCount();
	POINT	cel = ObjectGetCel(m_pDecor->m_blupiStartPos[0]);
	RECT	all = m_pDecor->BuildGetAll(), box;
	std::vector<int>	first, next, list;
	std::vector<BYTE>	out;
	size_t	done = 0, i, j, k;
	int		x, y, n, old, type;
	BOOL	bChange, bPicture;

	PrepareWay();
	if (!IsFree(cel.x, cel.y)) return;
	Fall(AIR(CEL(cel.x, cel.y)), cel.x, cel.y);
	g_way.found.assign(g_nbPlace, FALSE);
	do
	{
		for (; done < g_way.node.size(); done++)
		{
			Walk(g_way.node[done]);
			if ((done & 255) != 0 || GetTickCount() - begin < (DWORD)g_most) continue;
			Tell(TX_CHECKLARGE, 0, 0, -1, 0, 0, RECT(0, 0, 0, 0));
			Hint(HINT_REACH, "this level is too large to check all of its ways");
			return;
		}
		bChange = FALSE;
		for (n = 0; n < g_nbPlace; n++)
		{
			if (g_way.found[n] || !WayFind(n)) continue;
			bChange = TRUE;
			done = 0;				// again, from the beginning
		}
		if (done < g_way.node.size()) bChange = TRUE;
	}
	while (bChange);

	for (n = 0; n < g_nbPlace; n++)
	{
		type = m_pDecor->m_moveObject[n].type;
		if (!ISIN(type, table_need) || ObjectIsMoving(&m_pDecor->m_moveObject[n])) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[n].posStart);
		if (!IsFree(cel.x, cel.y) || (g_way.cell[CEL(cel.x, cel.y)] & CELL_TOUCHED)) continue;		// CheckObjects has told it if it is in a block
		TellObject(TX_CHECKREACH, n);
		Hint(HINT_REACH, "%s (%d, %d)", GetName(&m_pDecor->m_moveObject[n]).c_str(), cel.x, cel.y);
	}

	// From where can he still reach a goal? Backwards from there
	for (i = 0; i < g_way.goal.size(); i++)
	{
		if (!(g_way.cell[g_way.goal[i]] & CELL_TOUCHED)) continue;
		list.push_back(g_way.goal[i]);
	}
	if (!list.empty())
	{
		out.assign(g_way.cell.size() * 2, FALSE);
		for (i = 0; i < list.size(); i++) out[list[i]] = TRUE;
		first.assign(g_way.cell.size() * 2, -1);
		next.assign(g_way.edge.size(), -1);
		for (i = 0; i < g_way.edge.size(); i++)
		{
			next[i] = first[g_way.edge[i].second];
			first[g_way.edge[i].second] = i;
		}
		for (i = 0; i < list.size(); i++)
		{
			for (n = first[list[i]]; n != -1; n = next[n])
			{
				old = g_way.edge[n].first;
				if (out[old]) continue;
				out[old] = TRUE;
				list.push_back(old);
			}
		}
		for (i = 0; i < g_way.cell.size(); i++)
		{
			if (out[i]) g_way.cell[i] |= CELL_OUT;
		}
		for (i = 0; i < g_way.node.size(); i++)		// those that are near each other are one place
		{
			if (g_way.cell[g_way.node[i]] & (CELL_OUT | CELL_DEAD)) continue;
			list.assign(1, g_way.node[i]);
			g_way.cell[g_way.node[i]] |= CELL_OUT;
			SetRect(&box, all.right, all.bottom, 0, 0);
			for (j = 0; j < list.size(); j++)
			{
				x = list[j] % g_way.dx;
				y = list[j] / g_way.dx;
				box.left   = min(box.left, x);
				box.top    = min(box.top, y);
				box.right  = max(box.right, x);
				box.bottom = max(box.bottom, y);
				for (k = 0; k < 49; k++)
				{
					int		cx = x + (int)(k % 7) - 3, cy = y + (int)(k / 7) - 3;

					if (cx < 0 || cy < 0 || cx >= g_way.dx || cy >= g_way.dy || (g_way.cell[CEL(cx, cy)] & (CELL_NODE | CELL_OUT | CELL_DEAD)) != CELL_NODE) continue;
					g_way.cell[CEL(cx, cy)] |= CELL_OUT;
					list.push_back(CEL(cx, cy));
				}
			}
			Tell(TX_CHECKSTUCK, 0, 0, CHBLUPI, 0, 0, RECT(box.left, box.top, box.right + 1, box.bottom + 1));
			if (box.left == box.right && box.top == box.bottom) Hint(HINT_STUCK, "(%d, %d)", (int)box.left, (int)box.top);
			else Hint(HINT_STUCK, "(%d, %d) to (%d, %d)", (int)box.left, (int)box.top, (int)box.right, (int)box.bottom);
		}
	}

	if (g_pList != NULL) return;

	// Is there something to see and to do where he goes?
	for (y = 0; y < all.bottom; y += 10)
	{
		for (x = 0; x < all.right; x += 15)
		{
			SetRect(&box, x, y, min(x + 15, all.right), min(y + 10, all.bottom));
			for (n = 0, old = box.left; old < box.right; old++)
			{
				for (type = box.top; type < box.bottom; type++) n += (g_way.cell[CEL(old, type)] & CELL_NODE) != 0;
			}
			if (n < 8) continue;
			for (n = 0; n < g_nbPlace && (m_pDecor->m_moveObject[n].type == 0 || !PtInRect(&box, ObjectGetCel(m_pDecor->m_moveObject[n].posStart))); n++);
			for (bPicture = FALSE, old = max(box.left - 1, 0); old < box.right; old++)
			{
				for (type = max(box.top - 1, 0); type < box.bottom; type++) bPicture |= m_pDecor->m_bigDecor[old][type].icon != -1;
			}
			if (n == g_nbPlace && !bPicture) Hint(HINT_BARE, "nothing to see and to do in the screen from (%d, %d) to (%d, %d)", (int)box.left, (int)box.top, (int)box.right - 1, (int)box.bottom - 1);
		}
	}
	for (y = 0; y < all.bottom; y++)
	{
		for (x = 0; x < all.right; x = n + 1)
		{
			for (n = x; n < all.right && (g_way.cell[CEL(n, y)] & (CELL_NODE | CELL_WATER)) == CELL_NODE && IsSolid(n, y + 1); n++);
			if (n - x > 22) Hint(HINT_BARE, "%d cells of flat ground at y = %d, from x = %d to %d", n - x, y + 1, x, n - 1);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////

// For the player. What matters most comes first.

static int GetOrder(int text)
{
	switch (text)
	{
	case TX_CHECKGOAL:
		return 0;
	case TX_CHECKLARGE:
		return 1;
	case TX_CHECKREACH:
		return 3;
	case TX_CHECKSTUCK:
		return 4;
	case TX_CHECKGROUND:
	case TX_CHECKCEILING:
	case TX_CHECKWALL:
	case TX_CHECKCORNER:
	case TX_CHECKNOTHING:
	case TX_CHECKBEHIND:
		return 5;
	}
	return 2;
}

static bool IsBefore(const LevelProblem& a, const LevelProblem& b)
{
	return GetOrder(a.text) < GetOrder(b.text);
}

void AiHelper::CheckFor(CDecor* pDecor, std::vector<LevelProblem>* pList, int time)
{
	pList->clear();
	m_pDecor = pDecor;
	g_pList  = pList;
	g_most   = time;
	for (int i = 0; i < NBHINT; i++) g_nbHint[i] = MAXHINT;		// not for the AI helper
	CheckBegin();
	CheckObjects();
	CheckWay();
	CheckBig();
	CheckBlocks();
	std::stable_sort(pList->begin(), pList->end(), IsBefore);
	g_way   = WayData();
	g_most  = MAXTIME;
	g_pList = NULL;
}

void LevelCheck(CDecor* pDecor, std::vector<LevelProblem>* pList, int time)
{
	AiHelper::CheckFor(pDecor, pList, time);
}

void AiHelper::Check(AiAnswer* pAnswer)
{
	int		i;
	size_t	j;
	BOOL	bAny = FALSE;

	for (i = 0; i < NBHINT; i++)
	{
		g_hint[i].clear();
		g_nbHint[i] = 0;
	}
	CheckBegin();
	CheckObjects();
	CheckBig();
	CheckBlocks();
	CheckIslands();
	CheckWay();
	pAnswer->text = "What this simple check has found. It isn't always right: look at the places, and decide yourself.\n";
	for (i = 0; i < NBHINT; i++)
	{
		if (g_nbHint[i] == 0) continue;
		bAny = TRUE;
		pAnswer->text += std::string(table_title[i]) + ":\n";
		for (j = 0; j < g_hint[i].size(); j++) pAnswer->text += "- " + g_hint[i][j] + "\n";
		if (g_nbHint[i] > MAXHINT) pAnswer->text += AiFormat("- and %d more\n", g_nbHint[i] - MAXHINT);
	}
	if (!bAny) pAnswer->text = "The check has found no mistakes: nothing hangs in the air, everything can be reached, and there is no place where Blupi gets stuck.";
	g_way = WayData();
}
