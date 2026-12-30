// AiCheck.cpp
//

#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aibuild.h"
#include "chestdoor.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "electric.h"
#include "game.h"
#include "paint.h"
#include "teleport.h"

// Not in the original: check_level of the AI helper (aihelp.h) looks for the usual mistakes: things that hang in the air, objects
// inside of blocks, keys without a door, and places that Blupi can't reach, or can't leave any more.
//
// The way of Blupi is only simulated roughly here: he stands in a cell, and gets to other ones with a jump, by falling, swimming, or
// on a lift. When it is not clear whether he can do something, he can. So what he can't reach here is a mistake nearly always, except
// if he needs a vehicle, a crate or dynamite for it.

#define MAXHINT		8				// of one kind
#define MAXTIME		15000			// ms
#define SWITCHROW	20				// how far a switch reaches, see CDecor::SwitchRow

enum // of what kind a hint is
{
	HINT_MISSING, HINT_FLOAT, HINT_BLOCK, HINT_WAY, HINT_KEY, HINT_REACH, HINT_STUCK, HINT_BARE, NBHINT
};

static const char* const	table_title[NBHINT] =
{
	"Needed", "Hangs in the air", "Inside of a block", "Ways of what moves", "Doors, keys and switches", "Blupi can't get there (except perhaps with a vehicle, a crate or dynamite)",
	"Blupi can't get out of there any more to reach a goal", "Looks bare, or is long and flat",
};

static std::vector<std::string>	g_hint[NBHINT];
static int		g_nbHint[NBHINT];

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
				if (!IsGround(x, y + 1)) Hint(HINT_FLOAT, "seaweed (%d, %d) needs ground at y = %d", x, y, y + 1);
				continue;
			}
			if (icon >= 66 && icon <= 68)
			{
				if (y > 0 && !IsGround(x, y - 1) && !IsGround(x + 1, y - 1)) Hint(HINT_FLOAT, "slime_curtain (%d, %d) needs a ceiling at y = %d", x, y, y - 1);
				continue;
			}
			for (i = 0; i < sizeof(table_foot) / sizeof(table_foot[0]) && table_foot[i].icon != icon; i++);
			if (i == sizeof(table_foot) / sizeof(table_foot[0])) continue;
			edge = min(10, (table_foot[i].right - table_foot[i].left) / 4);
			from = (x * DIMOBJX + table_foot[i].left + edge) / DIMOBJX;
			to   = (x * DIMOBJX + table_foot[i].right - edge) / DIMOBJX;
			for (nb = 0, i = from; i <= to; i++) nb += !IsGround(i, y + 2);
			if (nb > 0) Hint(HINT_FLOAT, "%s (%d, %d) needs solid ground at y = %d, from x = %d to %d", GetName(TRUE, icon).c_str(), x, y, y + 2, from, to);
			for (nb = 0, i = from; i <= to; i++) nb += IsSolid(i, y + 1) && IsSolid(i, y);
			if (nb > to - from) Hint(HINT_BLOCK, "%s (%d, %d) is hidden behind blocks", GetName(TRUE, icon).c_str(), x, y);
		}
	}
}

// The small ones. A row of columns must hold on to something at one end at least.

void AiHelper::CheckBlocks()
{
	static const int	pole[] = { 76, 77, 199, 198, 200, 201, 235, 236, 375, 376, 377, 399, 400, 182, 183 };
	static const int	hang[] = { 304, 317, 404, 410, 138, 202 };
	RECT	all = m_pDecor->BuildGetAll();
	int		x, y, icon, from, to;

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			icon = m_pDecor->m_decor[x][y].icon;
			if (icon == -1) continue;
			if (((icon >= 158 && icon <= 184 && icon != 182 && icon != 183) || icon == 398) && !IsGround(x, y + 1)) Hint(HINT_FLOAT, "%s (%d, %d) needs ground below", GetName(FALSE, icon).c_str(), x, y);
			if ((icon == 68 || icon == ICON_LAVAFIRST) && !IsGround(x, y + 1)) Hint(HINT_FLOAT, "%s (%d, %d) needs solid ground directly below: it is only one row high", GetName(FALSE, icon).c_str(), x, y);
			if (ISIN(icon, hang) && y > 0 && !IsGround(x, y - 1) && !((icon == 138 || icon == 202) && (GetIcon(x - 1, y) == icon || GetIcon(x + 1, y) == icon || IsSolid(x - 1, y) || IsSolid(x + 1, y))))
			{
				Hint(HINT_FLOAT, "%s (%d, %d) needs a ceiling above", GetName(FALSE, icon).c_str(), x, y);
			}
			if (icon >= 401 && icon <= 403 && !IsSolid(x - 1, y) && !IsSolid(x + 1, y) && !IsSolid(x, y - 1)) Hint(HINT_FLOAT, "spider_web (%d, %d) needs a corner", x, y);
			if (!ISIN(icon, pole) || ISIN(GetIcon(x, y - 1), pole)) continue;
			for (from = to = y; ISIN(GetIcon(x, to + 1), pole); to++);
			if (!IsGround(x, to + 1) && !IsSolid(x, from - 1)) Hint(HINT_FLOAT, "%s (%d, %d) to (%d, %d) holds on to nothing", GetName(FALSE, icon).c_str(), x, from, x, to);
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
			if (seen[y * all.right + x] || icon == -1 || WaterIs(icon) || (icon >= 110 && icon <= 125) || icon == 305) continue;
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
					if (icon == -1 || WaterIs(icon) || (icon >= 110 && icon <= 125) || icon == 305) continue;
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

void AiHelper::CheckTeleporters()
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
		if (TeleGetGoal(pList, nb, i) == -1 && !(pList[i].icon >= ICON_EXIT && pList[i].icon < ICON_EXIT + NBCUSTOMCOLOR)) Hint(HINT_KEY, "%s (%d, %d) leads nowhere: it needs another one with the same look or the same color", name.c_str(), x, y);
		else if (j == nb && !(pList[i].icon >= ICON_ENTER && pList[i].icon < ICON_ENTER + NBCUSTOMCOLOR)) Hint(HINT_KEY, "no teleporter leads to %s (%d, %d). If there are more than two with the same look, give each pair a color of its own", name.c_str(), x, y);
	}
	free(pList);
}

BOOL AiHelper::HasSwitch(int x, int y)
{
	POINT	cel;
	int		i;

	for (i = max(x - SWITCHROW, 0); i <= x + SWITCHROW && i < g_celX; i++) if (GetIcon(i, y) == 384 || GetIcon(i, y) == 385) return TRUE;
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_pDecor->m_moveObject[i].type != TYPE_TIMED) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[i].posStart);
		if (cel.y == y && abs(cel.x - x) <= SWITCHROW) return TRUE;
	}
	return FALSE;
}

void AiHelper::CheckObjects()
{
	RECT	all = m_pDecor->BuildGetAll();
	int		key[6] = { 0 }, door[6] = { 0 }, plate[4] = { 0 }, gate[4] = { 0 };
	int		i, j, x, y, nb, icon, nbChest = 0, most = 0, rank;
	std::vector<POINT>	field;
	std::vector<BYTE>	seen(g_celX * g_celY, FALSE);
	POINT	cel, end, at;
	std::string	name;
	MoveObject*	pObject;
	BOOL	bGoal = FALSE, bLift, bSwitch;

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
		if (rank >= 0 && rank < 6) key[rank]++;
		bLift = (pObject->type == TYPE_ASCENSEUR || pObject->type == TYPE_ASCENSEURs || pObject->type == TYPE_ASCENSEURsi);

		nb = max(abs(end.x - cel.x), abs(end.y - cel.y));
		for (j = 0; j <= nb; j++)
		{
			at = (nb == 0) ? cel : POINT(cel.x + (int)floor((double)(end.x - cel.x) * j / nb + 0.5), cel.y + (int)floor((double)(end.y - cel.y) * j / nb + 0.5));
			if (IsSolid(at.x, at.y) && !(bLift && (j == 0 || j == nb)))		// at its ends, a lift can be a part of the ground
			{
				if (nb == 0) Hint(HINT_BLOCK, "%s (%d, %d)", name.c_str(), cel.x, cel.y);
				else Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d) goes through a block at (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if (pObject->type == TYPE_POISSON && !WaterIs(GetIcon(at.x, at.y)))
			{
				Hint(HINT_WAY, "fish from (%d, %d) to (%d, %d) isn't in water at (%d, %d)", cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if ((pObject->type == TYPE_BULLDOZER || pObject->type == TYPE_BLUPITANK || pObject->type == TYPE_CREATURE) && !IsGround(at.x, at.y + 1))
			{
				Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d) has no ground below (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y);
				break;
			}
			if (bLift && j > 0 && j < nb && cel.x == end.x && IsSolid(at.x, at.y - 1) && end.y < cel.y)
			{
				Hint(HINT_WAY, "%s from (%d, %d) to (%d, %d): there is no room for Blupi on it below (%d, %d)", name.c_str(), cel.x, cel.y, end.x, end.y, at.x, at.y - 1);
				break;
			}
		}
		if (nb == 0 && IsMovingType(pObject->type) && pObject->type != TYPE_ASCENSEURs && pObject->type != TYPE_ASCENSEURsi) Hint(HINT_WAY, "%s (%d, %d) doesn't move: it has no way", name.c_str(), cel.x, cel.y);

		if (nb > 0 || IsSolid(cel.x, cel.y)) continue;
		switch (pObject->type)
		{
		case TYPE_BOMBEUP:
		case TYPE_NESTWASP:
			if (cel.y > 0 && !IsGround(cel.x, cel.y - 1)) Hint(HINT_FLOAT, "%s (%d, %d) needs a ceiling above", name.c_str(), cel.x, cel.y);
			break;
		case TYPE_BOMBELEFT:
		case TYPE_BOMBERIGHT:
			if (!IsSolid(cel.x - 1, cel.y) && !IsSolid(cel.x + 1, cel.y)) Hint(HINT_FLOAT, "%s (%d, %d) needs a wall beside it", name.c_str(), cel.x, cel.y);
			break;
		case TYPE_BOMBEDOWN:
		case TYPE_CAISSE:
		case TYPE_SIGN:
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
			if (IsGround(cel.x, cel.y + 1)) break;
			for (j = 0; j < g_nbPlace; j++)		// on a crate, or on a lift
			{
				at = ObjectGetCel(m_pDecor->m_moveObject[j].posStart);
				if ((m_pDecor->m_moveObject[j].type == TYPE_CAISSE || m_pDecor->m_moveObject[j].type == TYPE_ASCENSEUR) && at.x == cel.x && at.y == cel.y + 1) break;
			}
			if (j == g_nbPlace) Hint(HINT_FLOAT, "%s (%d, %d) needs ground below", name.c_str(), cel.x, cel.y);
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
				door[rank]++;
				if ((!IsSolid(x, y - 1) || !IsSolid(x, y + 1)) && DoorGetKey(GetIcon(x, y - 1)) == -1 && DoorGetKey(GetIcon(x, y + 1)) == -1) Hint(HINT_KEY, "the door (%d, %d) doesn't fill its passage: there must be a block above and below", x, y);
			}
			most = max(most, ChestDoorGet(icon));
			if (icon >= ICON_TEAMSWITCH && icon < ICON_TEAMSWITCH + 4) plate[icon - ICON_TEAMSWITCH]++;
			if (icon >= ICON_TEAMDOOR && icon < ICON_TEAMDOOR + 4) gate[icon - ICON_TEAMDOOR]++;
			if (((icon >= 330 && icon <= 333) || (icon >= ICON_ENTER && icon < ICON_EXIT + 4)) && (IsSolid(x, y + 1) || !IsGround(x, y + 2))) Hint(HINT_KEY, "%s (%d, %d): (%d, %d) must be empty, with ground at y = %d, so that Blupi can stand below it", GetName(FALSE, icon).c_str(), x, y, x, y + 1, y + 2);
			if (icon == ICON_FIELD && !seen[x * all.bottom + y])
			{
				m_pDecor->FieldGetArea(POINT(x, y), &field, &seen);
				for (bSwitch = FALSE, i = 0; i < (int)field.size() && !bSwitch; i++) bSwitch = HasSwitch(field[i].x, field[i].y);
				if (!bSwitch) Hint(HINT_KEY, "no switch in a row of the electric field (%d, %d): it is always on, like lava", x, y);
			}
			if (icon != 378 && icon != 379) continue;
			if (!HasSwitch(x, y)) Hint(HINT_KEY, "no switch in the row of the saw (%d, %d): Blupi must be able to jump over it", x, y);
		}
	}
	for (i = 0; i < 6; i++)
	{
		static const char* const	color[6] = { "red", "green", "blue", "purple", "pink", "white" };

		if (door[i] > 0 && key[i] == 0) Hint(HINT_KEY, "there is a %s door, but no %s key", color[i], color[i]);
		if (key[i] > 0 && door[i] == 0) Hint(HINT_KEY, "there is a %s key, but no %s door", color[i], color[i]);
		if (door[i] > key[i] && key[i] > 0) Hint(HINT_KEY, "%d %s doors, but only %d keys: a key only opens one door", door[i], color[i], key[i]);
	}
	for (i = 0; i < 4; i++)
	{
		static const char* const	color[4] = { "red", "green", "blue", "yellow" };

		if (gate[i] > 0 && plate[i] == 0) Hint(HINT_KEY, "team_door %s has no team_switch", color[i]);
		if (gate[i] == 0 && plate[i] > 0) Hint(HINT_KEY, "team_switch %s has no team_door", color[i]);
	}
	CheckTeleporters();
	if (most > nbChest) Hint(HINT_KEY, "a chest_door needs %d chests, but there are only %d", most, nbChest);
	if (!bGoal) Hint(HINT_MISSING, "a goal");
	if (nbChest == 0) Hint(HINT_MISSING, "chests: there is none. That is possible, if the way itself is what the level is about");
	cel = ObjectGetCel(m_pDecor->m_blupiStartPos[0]);
	if (IsSolid(cel.x, cel.y)) Hint(HINT_MISSING, "a free place for the start: (%d, %d) is inside of a block", cel.x, cel.y);
	else
	{
		for (y = cel.y + 1; y < all.bottom && !IsSolid(cel.x, y); y++);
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
	std::vector<int>	land;	// where he stops if he falls from here: a cell, -1: nowhere, -2: not known yet
	std::vector<int>	node;	// all where he can stop
	std::vector<std::pair<int, int>>	edge;
	std::vector<LiftWay>	lift;
	std::vector<int>	liftOf;		// for each cell: the lift, or -1
	std::vector<std::pair<int, int>>	tele;	// where he stands below a teleporter, and where he comes out
	std::vector<BYTE>	isGoal;	// for each cell. A level can have several goals
	std::vector<int>	goal;	// their cells
	int		extra;				// more with a skateboard or a jeep
	BOOL	bFly;
};

static WayData	g_way;

#define CEL(x, y)	((y) * g_way.dx + (x))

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

// He touches this cell on his way from a node.

static void TouchCell(int from, int cell)
{
	g_way.cell[cell] |= CELL_TOUCHED;
	if (g_way.isGoal[cell] && from >= 0) AddNode(from, cell);
	if (g_way.cell[cell] & (CELL_LIFT | CELL_BAR)) AddNode(from, cell);
}

// Where does he stop?

int AiHelper::Fall(int from, int x, int y)
{
	int		begin = y, land = -1, cell;

	for (; y < g_way.dy && IsFree(x, y); y++)
	{
		cell = CEL(x, y);
		if (y > begin && g_way.land[cell] != -2)
		{
			land = g_way.land[cell];
			break;
		}
		TouchCell(from, cell);
		if (g_way.cell[cell] & CELL_DEAD) break;
		if ((g_way.cell[cell] & (CELL_WATER | CELL_BAR | CELL_LIFT)) || g_way.isGoal[cell] || (y + 1 < g_way.dy && IsSolid(x, y + 1)))
		{
			land = cell;
			break;
		}
	}
	for (y = min(y, g_way.dy - 1); y >= begin; y--) g_way.land[CEL(x, y)] = land;
	return land;
}

// Everything that he can do from here

void AiHelper::Walk(int cell)
{
	static const int	table_far[7] = { 4, 3, 3, 3, 2, 2, 2 };		// cells to the side, if he gets so much higher (measured in the game)
	int		x = cell % g_way.dx, y = cell / g_way.dx, side, h, i, deep, high = 4, flags = g_way.cell[cell], icon = GetIcon(x, y + 1), most;
	size_t	k;

	if (flags & CELL_DEAD) return;
	if (icon == 211) high = 6;			// a spring
	if (icon == 364 || icon == 324) AddNode(cell, Fall(cell, x, y + 2));	// it breaks, or vanishes for a moment
	if (flags & CELL_BAR)
	{
		high = 0;
		if (IsFree(x, y + 1)) AddNode(cell, Fall(cell, x, y + 1));
	}
	if (flags & CELL_LIFT)
	{
		const LiftWay*	pLift = &g_way.lift[g_way.liftOf[cell]];

		for (k = 0; k < pLift->cell.size(); k++) AddNode(cell, pLift->cell[k]);
		if (IsFree(x, y + 1)) AddNode(cell, Fall(cell, x, y + 1));
	}
	if (flags & CELL_WATER)
	{
		for (i = 0; i < 4; i++)
		{
			int		cx = x + (i == 0) - (i == 1), cy = y + (i == 2) - (i == 3);

			if (!IsFree(cx, cy)) continue;
			if (g_way.cell[CEL(cx, cy)] & CELL_WATER) AddNode(cell, CEL(cx, cy));
			else AddNode(cell, Fall(cell, cx, cy));
		}
		if (y > 0 && IsFree(x, y - 1) && (g_way.cell[CEL(x, y - 1)] & CELL_WATER)) return;		// not at the surface
		high = 1;			// onto a bank in the same row as the surface, not a higher one
	}
	for (h = 0; h <= high; h++)
	{
		if (h > 0 && !IsFree(x, y - h)) break;
		TouchCell(cell, CEL(x, y - h));
		most = (flags & CELL_BAR) ? 2 : table_far[h] + g_way.extra;
		for (side = -1; side <= 1; side += 2)
		{
			for (i = 1; i <= most && IsFree(x + side * i, y - h); i++) AddNode(cell, Fall(cell, x + side * i, y - h));
			if (h > 0 || i <= most || (flags & CELL_BAR)) continue;
			for (deep = 0; IsFree(x + side * (i - 1), y + deep) && deep < 16; )		// while he falls, he gets a little farther
			{
				if (++deep % 4 != 0 || !IsFree(x + side * i, y + deep) || !IsFree(x + side * (i - 1), y + deep)) continue;
				AddNode(cell, Fall(cell, x + side * i, y + deep));
				i++;
			}
		}
	}
	for (k = 0; k < g_way.tele.size(); k++)
	{
		if (g_way.tele[k].first == cell) AddNode(cell, g_way.tele[k].second);
	}
}

// With a helicopter, he gets everywhere in the air.

void AiHelper::Fly(int cell)
{
	static std::vector<int>	todo;
	int		x, y, i, cx, cy;

	todo.assign(1, cell);
	std::vector<BYTE>	seen(g_way.cell.size(), 0);
	seen[cell] = TRUE;
	while (!todo.empty())
	{
		x = todo.back() % g_way.dx;
		y = todo.back() / g_way.dx;
		todo.pop_back();
		AddNode(cell, Fall(cell, x, y));
		for (i = 0; i < 4; i++)
		{
			cx = x + (i == 0) - (i == 1);
			cy = y + (i == 2) - (i == 3);
			if (!IsFree(cx, cy) || seen[CEL(cx, cy)] || (g_way.cell[CEL(cx, cy)] & (CELL_DEAD | CELL_WATER))) continue;
			seen[CEL(cx, cy)] = TRUE;
			todo.push_back(CEL(cx, cy));
		}
	}
}

void AiHelper::PrepareWay()
{
	RECT	all = m_pDecor->BuildGetAll();
	POINT	cel, end, at;
	TelePlace*	pList;
	int		x, y, i, j, k, icon, flags, nb;

	g_way = WayData();
	g_way.dx = all.right;
	g_way.dy = all.bottom;
	nb = g_way.dx * g_way.dy;
	g_way.cell.assign(nb, 0);
	g_way.land.assign(nb, -2);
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
		if ((pObject->type == TYPE_GOAL || pObject->type == TYPE_CLE) && !g_way.isGoal[CEL(cel.x, cel.y)])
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
		TYPE_BULLET, TYPE_CHARGE, TYPE_DYNAMITE, TYPE_HELICO, TYPE_OVER, TYPE_JEEP, TYPE_TANK, TYPE_SKATE, TYPE_SIGN, TYPE_TIMED };
	DWORD	begin = GetTickCount();
	POINT	cel = ObjectGetCel(m_pDecor->m_blupiStartPos[0]);
	RECT	all = m_pDecor->BuildGetAll(), box;
	std::vector<int>	first, next, list;
	size_t	done = 0, i, j, k;
	int		x, y, n, old, type;
	BOOL	bChange, bPicture;

	PrepareWay();
	if (!IsFree(cel.x, cel.y)) return;
	AddNode(-1, Fall(-1, cel.x, cel.y));
	do
	{
		for (; done < g_way.node.size(); done++)
		{
			Walk(g_way.node[done]);
			if ((done & 255) != 0 || GetTickCount() - begin < MAXTIME) continue;
			Hint(HINT_REACH, "this level is too large to check all of its ways");
			return;
		}
		bChange = FALSE;
		for (n = 0; n < g_nbPlace; n++)		// vehicles
		{
			type = m_pDecor->m_moveObject[n].type;
			if (type != TYPE_HELICO && type != TYPE_SKATE && type != TYPE_JEEP) continue;
			cel = ObjectGetCel(m_pDecor->m_moveObject[n].posStart);
			if (!IsFree(cel.x, cel.y) || !(g_way.cell[CEL(cel.x, cel.y)] & CELL_TOUCHED)) continue;
			if (type == TYPE_HELICO && !g_way.bFly)
			{
				g_way.bFly = bChange = TRUE;
				Fly(CEL(cel.x, cel.y));
			}
			if (type != TYPE_HELICO && g_way.extra == 0)
			{
				g_way.extra = 3;
				bChange = TRUE;
				done = 0;				// again, from the beginning
			}
		}
	}
	while (bChange);

	for (n = 0; n < g_nbPlace; n++)
	{
		type = m_pDecor->m_moveObject[n].type;
		if (!ISIN(type, table_need) || ObjectIsMoving(&m_pDecor->m_moveObject[n])) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[n].posStart);
		if (!IsFree(cel.x, cel.y) || (g_way.cell[CEL(cel.x, cel.y)] & CELL_TOUCHED)) continue;		// CheckObjects has told it if it is in a block
		Hint(HINT_REACH, "%s (%d, %d)", GetName(&m_pDecor->m_moveObject[n]).c_str(), cel.x, cel.y);
	}

	// From where can he still reach a goal? Backwards from there
	for (i = 0; i < g_way.goal.size(); i++)
	{
		if (!(g_way.cell[g_way.goal[i]] & CELL_TOUCHED)) continue;
		list.push_back(g_way.goal[i]);
		g_way.cell[g_way.goal[i]] |= CELL_OUT;
	}
	if (!list.empty())
	{
		first.assign(g_way.cell.size(), -1);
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
				if (g_way.cell[old] & CELL_OUT) continue;
				g_way.cell[old] |= CELL_OUT;
				list.push_back(old);
			}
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
			if (box.left == box.right && box.top == box.bottom) Hint(HINT_STUCK, "(%d, %d)", (int)box.left, (int)box.top);
			else Hint(HINT_STUCK, "(%d, %d) to (%d, %d)", (int)box.left, (int)box.top, (int)box.right, (int)box.bottom);
		}
	}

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
