// AiBuild.cpp
//

#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aibuild.h"
#include "buildview.h"
#include "emote.h"
#include "npc.h"
#include "misc.h"
#include "chest.h"
#include "chestdoor.h"
#include "custom.h"
#include "deccustom.h"
#include "dectables.h"
#include "def.h"
#include "electric.h"
#include "event.h"
#include "game.h"
#include "joint.h"
#include "gravity.h"
#include "hub.h"
#include "lightning.h"
#include "paint.h"
#include "teleport.h"

// Not in the original: the tools of the AI helper (aihelp.h) that change the level. They use what the editor itself uses, so
// that everything is as if the player had placed it. All that comes from the AI is checked here. What can't be done is
// left out, and the AI gets to know why.

#define MAXOPERATION	2000
#define MAXPROBLEM		40				// so many different ones are told
#define MAXWORK			25000			// ms: then it stops
#define MAXWIND			20

CEvent*		AiHelper::m_pEvent = NULL;
CDecor*		AiHelper::m_pDecor = NULL;
BOOL		AiHelper::m_bShow = FALSE;

struct AiProblem
{
	int			operation;
	int			nb;
	std::string	text;
};

static std::vector<AiProblem>	g_problem;
static int		g_nbMore;			// the others
static int		g_operation;
static DWORD	g_begin;
static BOOL		g_bLate;
static int		g_nbBlock, g_nbObject, g_nbErase, g_nbEmpty;
static RECT		g_touch;			// what has changed

static int		g_aiStep = -1;		// decundo.cpp: the last change was one of the AI
static int		g_aiNb = 0;			// so many of them, one after the other

std::string AiFormat(const char* pText, ...)
{
	char	text[1000];
	va_list	list;

	va_start(list, pText);
	_vsnprintf(text, sizeof(text) - 1, pText, list);
	va_end(list);
	text[sizeof(text) - 1] = 0;
	return text;
}

// The same problem of one operation is only told once: with the first place, and how often.

static void AddProblem(const std::string& text, const char* pKind)
{
	static std::vector<std::string>	kind;
	AiProblem	problem = { g_operation, 1, text };
	size_t		i;

	if (g_problem.empty()) kind.clear();
	for (i = 0; i < g_problem.size(); i++)
	{
		if (g_problem[i].operation == g_operation && kind[i] == pKind)
		{
			g_problem[i].nb++;
			return;
		}
	}
	if (g_problem.size() >= MAXPROBLEM)
	{
		g_nbMore++;
		return;
	}
	g_problem.push_back(problem);
	kind.push_back(pKind);
}

void AiHelper::Problem(const char* pText, ...)
{
	char	text[600];
	va_list	list;

	va_start(list, pText);
	_vsnprintf(text, sizeof(text) - 1, pText, list);
	va_end(list);
	text[sizeof(text) - 1] = 0;
	AddProblem(text, pText);
}

static BOOL IsLate()
{
	if (!g_bLate && GetTickCount() - g_begin > MAXWORK) g_bLate = TRUE;
	return g_bLate || g_build.bFull;
}

static void Touch(int x, int y)
{
	RECT	cell = { x, y, x + 1, y + 1 };

	UnionRect(&g_touch, &g_touch, &cell);
}

// A text of the AI, as a part of an answer

static std::string Quote(const std::string& text)
{
	return "\"" + JsonUtf8(JsonAnsi(text).substr(0, 40).c_str()) + "\"";
}

/////////////////////////////////////////////////////////////////////////////
// The level

BOOL AiHelper::IsInside(POINT cel)
{
	RECT	all = m_bShow ? RECT(0, 0, SHOWX, SHOWY) : m_pDecor->BuildGetAll();

	return PtInRect(&all, cel);
}

int AiHelper::GetIcon(int x, int y)
{
	return IsInside(POINT(x, y)) ? m_pDecor->m_decor[x][y].icon : -1;
}

// Something that stops Blupi, also if it is only a part of the cell

BOOL AiHelper::IsWall(int icon)
{
	return icon != -1 && !m_pDecor->IsPassIcon(icon);
}

BOOL AiHelper::IsSolid(int x, int y)
{
	return IsWall(GetIcon(x, y)) && !(CellGetPaint(&m_pDecor->m_decor[x][y]) & PAINT_GHOST);
}

// The object that begins its way in this cell

int AiHelper::FindIn(POINT cel)
{
	POINT	at;
	int		i;

	for (i = g_nbPlace - 1; i >= 0; i--)
	{
		if (m_pDecor->m_moveObject[i].type == 0 || CustomIsText(m_pDecor->m_moveObject[i].type)) continue;
		at = ObjectGetCel(m_pDecor->m_moveObject[i].posStart);
		if (at.x == cel.x && at.y == cel.y) return i;
	}
	return -1;
}

/////////////////////////////////////////////////////////////////////////////
// Items

// In some levels, not all of them are possible.

BOOL AiHelper::IsThere(const AiItem* pItem)
{
	int		menu = pItem->menu, index = pItem->index;

	if (menu == MENUCUSTOM && index >= CUSTOM_SPRING) return m_pEvent->BuildHasTurned();
	if (menu == MENUCUSTOM && index >= CUSTOM_GRAVITY) return m_pEvent->BuildHasLatest();
	if (menu == MENUCUSTOM && index >= CUSTOM_CHEST) return m_pEvent->BuildHasNewest();
	if (menu == MENUCUSTOM) return m_pEvent->BuildHasCustom();
	if (menu == 7 && index == ITEM_SHIELDFIRST) return m_pEvent->HasFirstShield();
	if (menu == 5 && index == 12) return m_pEvent->HasFirstItems();
	return TRUE;
}

// How an item looks is kept in a number of the editor: *pBase + 0, 1... *pNb of them. Returns NULL if there is only one look.

int* AiHelper::GetLook(const AiItem* pItem, int lift, int* pNb, int* pBase)
{
	const BlockKind*	pKind;
	int		menu = pItem->menu, index = pItem->index, slot, *pTable;

	*pBase = 0;
	*pNb   = 1;
	if (menu == 6 && index <= 3)
	{
		*pNb = GetLiftTable(lift)[0];
		return &m_pDecor->m_lastDecorIndexes[50];
	}
	if (menu == 6 && index == 4)
	{
		*pNb = 2;
		return (int*)&g_buildBelt;
	}
	if (menu == 6 && index >= 11)
	{
		*pNb   = 3;
		*pBase = CHBLUPI1;
		return &g_buildChannel;
	}
	if (menu == 7 && index == 7)
	{
		*pNb = NBTEAM;
		return &m_pDecor->m_lastDecorIndexes[60];
	}
	if (menu == 8 && index == 0)
	{
		*pNb   = NBKEYUSUAL;
		*pBase = TYPE_CLE1;
		return &g_buildKey;
	}
	if (menu == 8 && index >= 8)
	{
		*pNb = ((index == 8) ? table_36a08 : SecretCrates())[0];
		return &m_pDecor->m_lastDecorIndexes[73];
	}
	if (menu == MENUCUSTOM)
	{
		*pNb = NBKEYMORE;
		if (index == CUSTOM_KEY) return &g_buildKeyMore;
		if (index == CUSTOM_CHEST)
		{
			*pNb = MAXCHESTGROUP;
			return &g_buildChest;
		}
		pKind = KindGet(index);
		*pNb = (pKind != NULL) ? pKind->nb : 1;
		return (pKind != NULL) ? pKind->pLast : NULL;
	}
	slot = BuildGetSlot(menu, index, &pTable);
	if (slot == -1) return NULL;
	*pNb = (slot == SLOTCHESTDOOR) ? MAXCHESTDOOR : pTable[0];
	return &m_pDecor->m_lastDecorIndexes[slot];
}

// These look best if they are mixed.

static BOOL IsMixed(const AiItem* pItem)
{
	return (pItem->menu == 2 && (pItem->index == 0 || pItem->index == 4)) || (pItem->menu == 4 && (pItem->index == 7 || pItem->index == 10));
}

// What a lift can be made of: CDecor::m_iconLift

int AiHelper::GetLift(const AiItem* pItem)
{
	return (pItem->menu >= 2 && pItem->menu <= 4) ? (pItem->menu - 2) * 20 + pItem->index : -1;
}

/////////////////////////////////////////////////////////////////////////////
// Reading what the AI wants

static const char* const	table_key[] =	// what an operation can have. See GetKeys
{
	"op", "x", "y", "to_x", "to_y",
	"item", "at", "look", "color", "slime_color", "length", "chests", "walk_through", "end_x", "end_y", "move_x", "move_y", "wait_start", "go", "wait_end", "back", "text", "talk", "door", "seconds",
	"angle", "aim", "turn", "turn_every", "shoot_every", "first_shot",
	"direction", "player", "made_of", "wind", "offset_x", "offset_y",
	"rows", "legend", "what", "at_x", "at_y", "mirror", "with_empty", "only",
};

static void CheckKeys(const Json& json)
{
	size_t	i, j;

	for (i = 0; i < json.name.size(); i++)
	{
		for (j = 0; j < sizeof(table_key) / sizeof(table_key[0]) && json.name[i] != table_key[j]; j++);
		if (j == sizeof(table_key) / sizeof(table_key[0])) AddProblem("unknown: " + Quote(json.name[i]), json.name[i].c_str());
	}
}

static BOOL GetWhole(const Json& json, int* pValue)
{
	if (!json.IsNumber() || fabs(json.number) > 1000000 || floor(json.number) != json.number) return FALSE;
	*pValue = (int)json.number;
	return TRUE;
}

static BOOL GetTruth(const Json& json)
{
	return (json.kind == JSON_BOOL || json.IsNumber()) && json.number != 0;
}

BOOL AiHelper::ReadCell(const Json& json, const char* pX, const char* pY, POINT* pCel)
{
	RECT	all = m_pDecor->BuildGetAll();
	int		x, y;

	if (!GetWhole(json.Get(pX), &x) || !GetWhole(json.Get(pY), &y))
	{
		AddProblem(AiFormat("%s and %s must be whole numbers", pX, pY), pX);
		return FALSE;
	}
	*pCel = POINT(x, y);
	if (PtInRect(&all, *pCel)) return TRUE;
	AddProblem(AiFormat("(%d, %d) is outside of the level: x goes from 0 to %d, y from 0 to %d. set_level can make it larger", x, y, all.right - 1, all.bottom - 1), "outside");
	return FALSE;
}

// x, y up to to_x, to_y: both belong to it.

BOOL AiHelper::ReadArea(const Json& json, RECT* pArea)
{
	POINT	from, to;

	if (!ReadCell(json, "x", "y", &from)) return FALSE;
	to = from;
	if (json.Has("to_x") || json.Has("to_y"))
	{
		Json	end = json;

		if (!json.Has("to_x")) to.x = from.x;
		else if (!GetWhole(json.Get("to_x"), (int*)&to.x)) to.x = -1;
		if (!json.Has("to_y")) to.y = from.y;
		else if (!GetWhole(json.Get("to_y"), (int*)&to.y)) to.y = -1;
		if (!IsInside(to))
		{
			Problem("to_x, to_y (%d, %d) is outside of the level", to.x, to.y);
			return FALSE;
		}
	}
	SetRect(pArea, min(from.x, to.x), min(from.y, to.y), max(from.x, to.x) + 1, max(from.y, to.y) + 1);
	return TRUE;
}

// The area for a look at the level: it may go over the edge, and without its other corner it has a usual size.

BOOL AiHelper::ReadView(const Json& json, RECT* pArea)
{
	RECT	all = m_pDecor->BuildGetAll(), view;
	int		x, y, x2, y2;

	if (!GetWhole(json.Get("x"), &x) || !GetWhole(json.Get("y"), &y)) return FALSE;
	if (x < -MAXCELX || x > MAXCELX || y < -MAXCELY || y > MAXCELY) return FALSE;
	x2 = x + VIEWX - 1;
	y2 = y + VIEWY - 1;
	if (json.Has("to_x") && !GetWhole(json.Get("to_x"), &x2)) return FALSE;
	if (json.Has("to_y") && !GetWhole(json.Get("to_y"), &y2)) return FALSE;
	x2 = min(max(x2, -1), MAXCELX);
	y2 = min(max(y2, -1), MAXCELY);
	SetRect(&view, min(x, x2), min(y, y2), max(x, x2) + 1, max(y, y2) + 1);
	return IntersectRect(pArea, &view, &all);
}

static BOOL GetColor(const Json& json, DWORD* pPaint)
{
	char*	pEnd;
	DWORD	value;

	*pPaint = 0;
	if (!json.IsText()) return FALSE;
	if (json.text == "usual" || json.text == "none") return TRUE;
	if (json.text.size() != 7 || json.text[0] != '#') return FALSE;
	value = strtoul(json.text.c_str() + 1, &pEnd, 16);
	if (*pEnd != 0 || !isxdigit((BYTE)json.text[1])) return FALSE;
	*pPaint = PAINT_ON | value;
	return TRUE;
}

// What shoots, see cannon.h: "angle": 90, "aim": false, "turn": 45, "turn_every": 2, "shoot_every": 1.5, "first_shot": 1,
// "aim_cells": 15.5

void AiHelper::ReadCannon(const Json& json, AiPut* pPut)
{
	static const struct { const char* pName; int what; double unit; }	table_cannon[] =
	{
		{ "angle", CANNON_WAY, 1.0 / CANNONANGLE }, { "turn", CANNON_TURN, 1.0 / CANNONANGLE },
		{ "turn_every", CANNON_EVERY, 20 }, { "shoot_every", CANNON_RATE, 20 }, { "first_shot", CANNON_FIRST, 20 },
		{ "aim_cells", CANNON_FAR, 2 },
	};
	int		i, value, what;

	for (i = 0; i < NBCANNONVALUE; i++) pPut->cannon[i] = NOTGIVEN;
	pPut->fire    = NOTGIVEN;
	pPut->bCannon = FALSE;
	for (i = 0; i < sizeof(table_cannon) / sizeof(table_cannon[0]); i++)
	{
		const Json&	one = json.Get(table_cannon[i].pName);

		what = table_cannon[i].what;
		if (!json.Has(table_cannon[i].pName)) continue;
		if (!one.IsNumber() || fabs(one.number) > 1000)
		{
			Problem("%s: a number of %s", table_cannon[i].pName, (what == CANNON_FAR) ? "cells" : (table_cannon[i].unit < 1) ? "degrees" : "seconds");
			continue;
		}
		value = (int)floor(one.number * table_cannon[i].unit + 0.5);
		if (what == CANNON_WAY) value = (value % NBCANNON + NBCANNON) % NBCANNON;
		if (what == CANNON_RATE) pPut->fire = (value <= 0) ? 0 : min(max(value, FIRELEAST), FIREMOST);
		if (value < CannonGetLeast(what) || value > CannonGetMost(what))
		{
			if (what != CANNON_RATE || value != 0) Problem("%s: from %g to %g", table_cannon[i].pName, CannonGetLeast(what) / table_cannon[i].unit, CannonGetMost(what) / table_cannon[i].unit);
			value = min(max(value, CannonGetLeast(what)), CannonGetMost(what));
		}
		pPut->cannon[what] = value;
		pPut->bCannon = TRUE;
	}
	if (json.Has("aim"))
	{
		pPut->cannon[CANNON_AIM] = GetTruth(json.Get("aim"));
		pPut->bCannon = TRUE;
	}
	if (pPut->cannon[CANNON_FAR] != NOTGIVEN && !FarCan())
	{
		Problem("aim_cells isn't possible here");
		pPut->cannon[CANNON_FAR] = NOTGIVEN;
	}
	if (!pPut->bCannon || m_pEvent->BuildHasTurned()) return;
	Problem("angle, aim, aim_cells, turn, turn_every, shoot_every and first_shot aren't possible here");
	pPut->bCannon = FALSE;
}

void AiHelper::ChangeCannon(MoveObject* pObject, const AiPut* pPut)
{
	int		i;

	if (pObject->type == TYPE_CANNON)
	{
		for (i = NBCANNONVALUE - 1; i >= 0; i--) // CANNON_AIM before CANNON_FAR
		{
			if (pPut->cannon[i] != NOTGIVEN) CannonSet(pObject, i, pPut->cannon[i]);
		}
		if (pPut->cannon[CANNON_FAR] != NOTGIVEN && !CannonGet(pObject, CANNON_AIM)) Problem("aim_cells is only for a glue_cannon with \"aim\": true");
		return;
	}
	if (pPut->fire != NOTGIVEN && FireHas(pObject->type)) FireSet(pObject, pPut->fire);
	else if (pPut->fire != NOTGIVEN) Problem("shoot_every is only for glue_cannon, enemy_tank and enemy_helicopter");
	for (i = 0; i < NBCANNONVALUE && (i == CANNON_RATE || pPut->cannon[i] == NOTGIVEN); i++);
	if (i < NBCANNONVALUE) Problem("angle, aim, aim_cells, turn, turn_every and first_shot are only for glue_cannon");
}

// What an item and a change have in common

BOOL AiHelper::ReadCommon(const Json& json, AiPut* pPut)
{
	static const char* const	table_time[4] = { "wait_start", "go", "wait_end", "back" };
	const char*	pX = json.Has("move_x") || json.Has("move_y") ? "move_x" : "end_x";
	const char*	pY = json.Has("move_x") || json.Has("move_y") ? "move_y" : "end_y";
	int		i, x = 0, y = 0;

	pPut->bPaint = json.Has("color");
	if (pPut->bPaint && !GetColor(json.Get("color"), &pPut->paint))
	{
		Problem("a color is written like \"#40a0ff\", or \"usual\"");
		pPut->bPaint = FALSE;
	}
	if (pPut->bPaint && !m_pEvent->BuildHasPaint())
	{
		Problem("nothing can have another color in this level");
		pPut->bPaint = FALSE;
	}
	pPut->bSlime = json.Has("slime_color");
	if (pPut->bSlime && !GetColor(json.Get("slime_color"), &pPut->slime))
	{
		Problem("slime_color must be like \"#ff8000\", or \"usual\"");
		pPut->bSlime = FALSE;
	}
	pPut->length = 0;
	if (json.Has("length") && (!GetWhole(json.Get("length"), &pPut->length) || pPut->length < 1 || pPut->length > LIGHTNINGMOST))
	{
		Problem("length: from 1 to %d cells", LIGHTNINGMOST);
		pPut->length = 0;
	}
	pPut->need = -1;
	if (json.Has("chests") && (!GetWhole(json.Get("chests"), &pPut->need) || pPut->need < 0 || pPut->need > TELEMOST))
	{
		Problem("chests: from 0 to %d", TELEMOST);
		pPut->need = -1;
	}
	if ((pPut->bSlime || pPut->length != 0 || pPut->need > 0) && !m_pEvent->BuildHasNewest())
	{
		Problem("slime_color, length and chests aren't possible here");
		pPut->need = -1;
		pPut->bSlime = FALSE;
		pPut->length = 0;
	}
	ReadCannon(json, pPut);
	pPut->ghost = json.Has("walk_through") ? GetTruth(json.Get("walk_through")) : -1;
	if (pPut->ghost == TRUE && !m_pEvent->BuildHasPaint())
	{
		Problem("walk_through isn't possible in this level");
		pPut->ghost = -1;
	}

	pPut->bNear = (pX[0] == 'm');
	pPut->bEnd  = FALSE;
	if (json.Has(pX) || json.Has(pY))
	{
		if ((json.Has(pX) && !GetWhole(json.Get(pX), &x)) || (json.Has(pY) && !GetWhole(json.Get(pY), &y)) || (!pPut->bNear && (!json.Has(pX) || !json.Has(pY))))
		{
			Problem("%s and %s must be whole numbers", pX, pY);
			return FALSE;
		}
		pPut->end  = POINT(x, y);
		pPut->bEnd = TRUE;
	}

	for (i = 0; i < 4; i++)
	{
		pPut->time[i] = json.Get(table_time[i]).IsNumber() ? json.Get(table_time[i]).number : -1;
		if (!json.Has(table_time[i]) || (pPut->time[i] >= 0 && pPut->time[i] <= STEPMAX / 20)) continue;
		Problem("%s: seconds from 0 to %d", table_time[i], STEPMAX / 20);
		pPut->time[i] = -1;
	}
	if (pPut->time[1] >= 0 && !json.Has("back"))     pPut->time[3] = pPut->time[1];
	if (pPut->time[0] >= 0 && !json.Has("wait_end")) pPut->time[2] = pPut->time[0];

	pPut->seconds = json.Get("seconds").IsNumber() ? json.Get("seconds").number : -1;
	if (json.Has("seconds") && (pPut->seconds < 1 || pPut->seconds > TIMEDMAX))
	{
		Problem("seconds: from 1 to %d", TIMEDMAX);
		pPut->seconds = -1;
	}
	pPut->bText = json.Get("text").IsText();
	pPut->text  = JsonAnsi(json.Get("text").text);
	if (pPut->text.size() > SIGNTEXT)
	{
		Problem("the text of a sign has at most %d letters. The rest was left out", SIGNTEXT);
		pPut->text.resize(SIGNTEXT);
	}
	for (i = 0; i < (int)pPut->text.size(); i++)
	{
		if ((BYTE)pPut->text[i] < ' ') pPut->text[i] = ' ';
	}

	pPut->npc = json.Has("talk") ? ReadTalk(json.Get("talk")) : 0;
	ReadDoor(json, pPut);

	pPut->shift = POINT(0, 0);
	if (json.Has("offset_x") && GetWhole(json.Get("offset_x"), &x)) pPut->shift.x = x;
	if (json.Has("offset_y") && GetWhole(json.Get("offset_y"), &y)) pPut->shift.y = y;
	if (abs(pPut->shift.x) < DIMOBJX / 2 && abs(pPut->shift.y) < DIMOBJY / 2) return TRUE;
	Problem("offset_x and offset_y are pixels from -%d to %d", DIMOBJX / 2 - 1, DIMOBJX / 2 - 1);
	pPut->shift = POINT(0, 0);
	return TRUE;
}

BOOL AiHelper::ReadPut(const Json& json, AiPut* pPut)
{
	const Json&		look = json.Get("look");
	const AiItem*	pMade;
	int		i, nb, base, value;

	pPut->pItem = AiItemFind(json.Get("item").text.c_str());
	if (pPut->pItem == NULL)
	{
		AddProblem("there is no item " + Quote(json.Get("item").text) + ". list_items has all names", "item");
		return FALSE;
	}
	if (!IsThere(pPut->pItem))
	{
		Problem("%s isn't possible in this level", pPut->pItem->pName);
		return FALSE;
	}
	if (!ReadCommon(json, pPut)) return FALSE;

	pPut->lift = 20;		// rock
	if (json.Has("made_of"))
	{
		pMade = AiItemFind(json.Get("made_of").text.c_str());
		if (pMade != NULL && GetLift(pMade) != -1) pPut->lift = GetLift(pMade);
		else Problem("made_of: the name of a usual block, like rock, wood, tech_block, palace");
	}

	pPut->look.clear();
	GetLook(pPut->pItem, pPut->lift, &nb, &base);
	for (i = 0; i < nb && (look.text == "random" || (!json.Has("look") && IsMixed(pPut->pItem))); i++) pPut->look.push_back(i);
	for (i = 0; i < (look.IsList() ? (int)look.item.size() : (look.kind != JSON_NONE && look.text != "random")); i++)
	{
		if (GetWhole(look.IsList() ? look.item[i] : look, &value) && value >= 1 && value <= nb) pPut->look.push_back(value - 1);
		else Problem("look of %s: a number from 1 to %d, a list of them, or \"random\"", pPut->pItem->pName, nb);
	}
	if (pPut->look.empty()) pPut->look.push_back(0);

	pPut->player = 1;
	if (json.Has("player") && (!GetWhole(json.Get("player"), &pPut->player) || pPut->player < 1 || pPut->player > NBTEAM))
	{
		Problem("player: from 1 to %d", NBTEAM);
		return FALSE;
	}
	pPut->dir = (json.Get("direction").text == "left") ? DIR_LEFT : DIR_RIGHT;
	pPut->wind = 0;
	if (json.Has("wind") && (!GetWhole(json.Get("wind"), &pPut->wind) || pPut->wind < 0 || pPut->wind > MAXWIND))
	{
		Problem("wind: from 0 to %d cells", MAXWIND);
		pPut->wind = 0;
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Objects

// Seconds become steps of the game.

static int GetSteps(double seconds, int least, int most)
{
	return min(max((int)(seconds * 20 + 0.5), least), most);
}

void AiHelper::SetTimes(int rank, const AiPut* pPut)
{
	MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	BOOL		bNest = NestIs(pObject->type), bTime = FALSE;
	int			i;

	if (pPut->seconds > 0)
	{
		if (bNest || pObject->type == TYPE_TIMED) pObject->timeStopEnd = GetSteps(pPut->seconds / 20, 1, TIMEDMAX);
		else Problem("seconds is only for a timed_switch and for nests");
	}
	for (i = 0; i < 4; i++) bTime |= (pPut->time[i] >= 0);
	if (!bTime) return;
	if (!ObjectIsMoving(pObject))
	{
		Problem("times are only for what moves");
		return;
	}
	if (pPut->time[1] >= 0) pObject->stepAdvance = GetSteps(pPut->time[1], 1, bNest ? NESTSTEPMAX : STEPMAX);
	if (pPut->time[3] >= 0) pObject->stepRecede  = GetSteps(pPut->time[3], 1, bNest ? NESTSTEPMAX : STEPMAX);
	if (bNest) return;		// it has no stops, see NestGetPeriod
	if (pPut->time[0] >= 0) pObject->timeStopStart = GetSteps(pPut->time[0], 0, STEPMAX);
	if (pPut->time[2] >= 0) SlimeSetStop(pObject, GetSteps(pPut->time[2], 0, STEPMAX));
}

// It gets a way to this cell. It keeps its speed. What stood still becomes as fast as a usual lift.

void AiHelper::SetEnd(int rank, POINT end)
{
	MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	int			way = ObjectGetWay(pObject);
	POINT		cel = ObjectGetCel(pObject->posStart), rest;

	if (!ObjectCanMove(pObject->type))
	{
		Problem("it can't move by itself");
		return;
	}
	if (!IsInside(end))
	{
		Problem("the end of its way (%d, %d) is outside of the level", end.x, end.y);
		return;
	}
	if (!ObjectIsMoving(pObject))
	{
		pObject->stepAdvance = pObject->stepRecede = pObject->timeStopStart = 10;
		SlimeSetStop(pObject, 10);
	}
	rest = pObject->posStart - POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
	pObject->posEnd = POINT(end.x * DIMOBJX, end.y * DIMOBJY) + rest;
	if (NestIs(pObject->type) && ObjectGetWay(pObject) == 0) pObject->posEnd.x += DIMOBJX;
	ObjectChangeWay(pObject, way);
}

void AiHelper::Shift(int rank, POINT shift)
{
	MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	POINT		pos = pObject->posStart + shift, end = pObject->posEnd + shift, most = POINT((g_celX - 1) * DIMOBJX, (g_celY - 1) * DIMOBJY);

	if (min(pos.x, end.x) < 0 || min(pos.y, end.y) < 0 || max(pos.x, end.x) > most.x || max(pos.y, end.y) > most.y) return;
	m_pDecor->ObjectMoveTo(rank, pos);
}

// What a talking Blupi says: a list of texts, or an object with "texts" and what else there is

void AiHelper::TakeText(const Json& json, char* pText, int max)
{
	std::string	text = JsonAnsi(json.text);
	size_t		i;

	if ((int)text.size() > max)
	{
		Problem("talk: \"%s...\" has more than %d letters. The rest was left out", text.substr(0, 20).c_str(), max);
		text.resize(max);
	}
	for (i = 0; i < text.size(); i++)
	{
		if ((BYTE)text[i] < ' ' || text[i] == 0x7F) text[i] = ' ';
	}
	strcpy(pText, text.c_str());
}

int AiHelper::TakeEmote(const Json& json)
{
	char	name[100];
	int		i;

	if (json.kind == JSON_NONE || json.kind == JSON_NULL) return 0;
	for (i = 0; i < EmoteGetNb() && json.IsText(); i++)
	{
		LoadString(EmoteGetName(i), name, sizeof(name));
		if (_stricmp(name, json.text.c_str()) == 0) return i + 1;
	}
	if (!json.IsText() || !json.text.empty()) Problem("talk: there is no emote %s, see list_items", JsonWrite(json).substr(0, 40).c_str());
	return 0;
}

// nb: how many texts there are

int AiHelper::TakeNext(const Json& json, int usual, int nb)
{
	int		next;

	if (json.kind == JSON_NONE) return usual;
	if (json.kind == JSON_NULL) return NPC_END;
	if (GetWhole(json, &next) && next >= 0 && next <= nb) return (next == 0) ? NPC_END : next - 1;
	Problem("talk: next is the number of a text, from 1 to %d, or 0 for the end", nb);
	return NPC_END;
}

DWORD64 AiHelper::ReadTalk(const Json& json)
{
	Npc*		pNpc;
	const Json&	list = json.IsObject() ? json.Get("texts") : json;
	DWORD64		key;
	int			i, k, nb = list.item.size();
	NpcBox*		pBox;

	if (!list.IsList() || nb == 0)
	{
		Problem("talk: a list of texts, or an object with \"texts\"");
		return 0;
	}
	if (nb > MAXNPCBOX)
	{
		Problem("talk: at most %d texts. The others were left out", MAXNPCBOX);
		nb = MAXNPCBOX;
	}
	pNpc = (Npc*)calloc(1, sizeof(Npc));
	if (pNpc == NULL) return 0;
	NpcNew(pNpc);
	if (json.IsObject())
	{
		TakeText(json.Get("name"), pNpc->name, NPCNAME);
		if (json.Has("size") && (!GetWhole(json.Get("size"), &pNpc->size) || pNpc->size < NPCSIZEMIN || pNpc->size > NPCSIZEMAX))
		{
			Problem("talk: size is from %d to %d percent", NPCSIZEMIN, NPCSIZEMAX);
			pNpc->size = 100;
		}
		if (json.Has("come")) pNpc->come = TakeEmote(json.Get("come"));
		if (json.Has("go"))   pNpc->go = TakeEmote(json.Get("go"));
	}
	pNpc->nbBox = nb;
	for (i = 0; i < nb; i++)
	{
		const Json&	one = list.item[i];
		pBox = &pNpc->box[i];
		NpcClear(pBox);
		pBox->next = (i < nb - 1) ? i + 1 : NPC_END;
		if (!one.IsObject())
		{
			TakeText(one, pBox->text, NPCTEXT);
			continue;
		}
		TakeText(one.Get("text"), pBox->text, NPCTEXT);
		pBox->emote = TakeEmote(one.Get("emote"));
		pBox->next  = TakeNext(one.Get("next"), pBox->next, nb);
		const Json&	answer = one.Get("answers");
		if (answer.item.size() > MAXNPCANSWER) Problem("talk: at most %d answers for one text. The others were left out", MAXNPCANSWER);
		for (k = 0; k < (int)answer.item.size() && k < MAXNPCANSWER; k++)
		{
			TakeText(answer.item[k].IsObject() ? answer.item[k].Get("text") : answer.item[k], pBox->answer[k].text, NPCANSWER);
			pBox->answer[k].next = TakeNext(answer.item[k].Get("next"), NPC_END, nb);
			pBox->nbAnswer = k + 1;
		}
		if (pBox->nbAnswer != 0) pBox->next = NPC_END;
	}
	key = NpcKeep(pNpc);
	free(pNpc);
	return key;
}

// "door": {"number": 3, "level": 12, "open": false, "picture": "ice", "look": 2}

void AiHelper::ReadDoor(const Json& json, AiPut* pPut)
{
	const Json&		door = json.Get("door");
	const AiItem*	pItem;
	int				look, nb, base, *pLook;
	DWORD			paint;

	pPut->bDoor = FALSE;
	pPut->door = pPut->level = pPut->free = pPut->channel = -1;
	pPut->icon = 0;
	if (!json.Has("door")) return;
	if (!door.IsObject() || !m_pEvent->BuildHasLatest())
	{
		Problem(door.IsObject() ? "door isn't possible here" : "door: an object like {\"number\": 1, \"level\": 5}");
		return;
	}
	pPut->bDoor = TRUE;
	if (door.Has("number") && (!GetWhole(door.Get("number"), &pPut->door) || pPut->door < 1 || pPut->door > HUBNUMBERMOST))
	{
		Problem("door: number is from 1 to %d", HUBNUMBERMOST);
		pPut->door = -1;
	}
	if (door.Has("level") && (!GetWhole(door.Get("level"), &pPut->level) || pPut->level < 0 || pPut->level > NBCUSTOM))
	{
		Problem("door: level is the number of a level of the player, or 0 for none yet");
		pPut->level = -1;
	}
	if (pPut->level > 0 && m_pEvent->HubGetProblem(pPut->level) != 0) Problem("door: there is no other level with the number %d. get_level has all of them", pPut->level);
	if (door.Has("open")) pPut->free = GetTruth(door.Get("open"));
	if (!door.Has("picture")) return;

	pItem = AiItemFind(door.Get("picture").text.c_str());
	if (pItem == NULL || !IsThere(pItem) || !HubCanPick(pItem->menu, pItem->index))
	{
		Problem("door: the picture is the name of an item from list_items");
		return;
	}
	pLook = GetLook(pItem, 20, &nb, &base);
	if (door.Has("look") && (!GetWhole(door.Get("look"), &look) || look < 1 || look > nb)) Problem("door: look of %s is a number from 1 to %d", pItem->pName, nb);
	else if (pLook != NULL) *pLook = base + (door.Has("look") ? look - 1 : 0);
	m_pEvent->HubGetPicture(pItem->menu, pItem->index, &pPut->channel, &pPut->icon, &paint);
	if (pPut->channel != -1 && HubHasPicture(pPut->channel, pPut->icon)) return;
	Problem("%s can't be on a door", pItem->pName);
	pPut->channel = -1;
}

void AiHelper::ChangeDoor(MoveObject* pObject, const AiPut* pPut)
{
	HubDoor	door;

	HubGetDoor(pObject, &door);
	if (door.bBack)
	{
		Problem("hub_way_back has no number, no level and no picture");
		return;
	}
	if (pPut->door != -1)  door.number = pPut->door;
	if (pPut->level != -1) door.level = pPut->level;
	if (pPut->free != -1)  door.bFree = pPut->free;
	if (pPut->channel != -1)
	{
		door.channel = pPut->channel;
		door.icon    = pPut->icon;
	}
	HubSetDoor(pObject, &door);
	if (pPut->channel != -1) ObjectSetPaint(pObject, (pPut->bPaint && HubHasPaint(door.channel, door.icon)) ? pPut->paint : 0);
}

// Everything about an object that isn't in the menus

void AiHelper::ChangeObject(int rank, const AiPut* pPut, POINT cel)
{
	MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	POINT		end = pPut->bNear ? cel + pPut->end : pPut->end;

	if (pPut->bEnd && (end.x != cel.x || end.y != cel.y || NestIs(pObject->type))) SetEnd(rank, end);
	SetTimes(rank, pPut);
	if (pPut->bText && pObject->type != TYPE_SIGN) Problem("text is only for a sign");
	else if (pPut->bText && !m_pDecor->SignSetText(pObject->posStart, pPut->text.c_str())) Problem("no more objects are possible");
	if (pPut->npc != 0 && pObject->type != TYPE_NPC) Problem("talk is only for a talking_blupi");
	else if (pPut->npc != 0) NpcSetKey(pObject, pPut->npc);
	if (pPut->bDoor && pObject->type != TYPE_HUBDOOR) Problem("door is only for hub_door and world_door");
	else if (pPut->bDoor) ChangeDoor(pObject, pPut);
	if (pPut->bCannon) ChangeCannon(pObject, pPut);
	if (pPut->shift.x != 0 || pPut->shift.y != 0) Shift(rank, pPut->shift);
}

/////////////////////////////////////////////////////////////////////////////
// Putting something

void AiHelper::Place(int menu, int index, POINT cel)
{
	switch (menu)
	{
	case 1:  m_pDecor->PlaceDecor1(cel, index, MK_LBUTTON, FALSE); break;
	case 2:  m_pDecor->PlaceDecor2(cel, index, MK_LBUTTON, FALSE); break;
	case 3:  m_pDecor->PlaceDecor3(cel, index, MK_LBUTTON, FALSE); break;
	case 4:  m_pDecor->PlaceDecor4(cel, index, MK_LBUTTON, FALSE); break;
	case 5:  m_pDecor->PlaceDecor5(cel, index, MK_LBUTTON, FALSE); break;
	case 6:  m_pDecor->PlaceDecor6(cel, index, MK_LBUTTON, TRUE); break;
	case 7:  m_pDecor->PlaceDecor7(cel, index, MK_LBUTTON, FALSE); break;
	case 8:  m_pDecor->PlaceDecor8(cel, index, MK_LBUTTON, FALSE); break;
	case 9:  m_pDecor->PlaceDecor9(cel, index, MK_LBUTTON, FALSE); break;
	case 10: m_pDecor->PlaceDecor10(cel, index, MK_LBUTTON, TRUE); break;
	case MENUCUSTOM: m_pDecor->PlaceDecor11(cel, index, MK_LBUTTON, CustomHasWay(index)); break;
	}
}

void AiHelper::PutStart(const AiPut* pPut, POINT cel)
{
	POINT	pos = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6);
	int		team = pPut->player - 1;

	if (!m_pDecor->BuildHasStart(team) || m_pDecor->m_blupiStartPos[team].x != pos.x || m_pDecor->m_blupiStartPos[team].y != pos.y)
	{
		Place(10, (team < MAXTEAM) ? team + 1 : team - MAXTEAM + DESIGN_BLUPI5, cel);
	}
	m_pDecor->m_blupiStartDir[team] = pPut->dir;
	m_pDecor->SameStarts();
}

// In front of a fan. look: like the four fans.

void AiHelper::PutWind(int look, int nb, POINT cel)
{
	static const POINT	table_way[4] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
	int		i;

	m_pDecor->m_lastDecorIndexes[42] = look;
	for (i = 0; i < nb; i++)
	{
		cel = cel + table_way[look];
		if (!IsInside(cel) || GetIcon(cel.x, cel.y) != -1) return;
		Place(5, 5, cel);
		CellSetPaint(&m_pDecor->m_decor[cel.x][cel.y], 0);
		Touch(cel.x, cel.y);
		g_nbBlock++;
	}
}

// Returns FALSE if nothing was put there.

BOOL AiHelper::Put(const AiPut* pPut, POINT cel)
{
	const AiItem*	pItem = pPut->pItem;
	Cellule*	pCell;
	MoveObject*	pObject;
	std::vector<int>	rank;		// objects whose way ends here: they stay
	std::vector<POINT>	end;
	POINT		at;
	int			i, look, nb, base, old, oldBig, *pLook, now;
	BOOL		bObject = (pItem->kind == AIKIND_OBJECT || pItem->kind == AIKIND_MOVE);

	if (!IsInside(cel))
	{
		Problem("(%d, %d) is outside of the level", cel.x, cel.y);
		return FALSE;
	}
	if (bObject && IsSolid(cel.x, cel.y))
	{
		Problem("%s can't be at (%d, %d): there is a block. Nothing was put there", pItem->pName, cel.x, cel.y);
		return FALSE;
	}
	Touch(cel.x, cel.y);
	if (pItem->kind == AIKIND_START)
	{
		PutStart(pPut, cel);
		return TRUE;
	}

	look  = pPut->look[rand() % pPut->look.size()];
	pLook = GetLook(pItem, pPut->lift, &nb, &base);
	if (pLook != NULL) *pLook = base + min(look, nb - 1);
	if (pItem->menu == 3 && pItem->index == 9) m_pDecor->m_lastDecorIndexes[24] = 0;	// see FixWater
	m_pDecor->m_iconLift = pPut->lift;
	NextSetPaint(pItem->menu, pItem->index, pPut->bPaint ? pPut->paint : 0);
	if ((pItem->menu == 6 && pItem->index < NEXTSLIME) || (pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_CANNON)) NextSetPaint(pItem->menu, pItem->index + NEXTSLIME, pPut->bSlime ? pPut->slime : 0);

	if (bObject)
	{
		m_pDecor->BuildClear(RECT(cel.x, cel.y, cel.x + 1, cel.y + 1));
		for (i = 0; i < g_nbPlace; i++)
		{
			pObject = &m_pDecor->m_moveObject[i];
			at = ObjectGetCel(pObject->posEnd);
			if (pObject->type == 0 || at.x != cel.x || at.y != cel.y) continue;
			rank.push_back(i);
			end.push_back(pObject->posEnd);
			pObject->posEnd = pObject->posStart;
		}
	}
	pCell  = &m_pDecor->m_decor[cel.x][cel.y];
	old    = pCell->icon;
	oldBig = m_pDecor->m_bigDecor[cel.x][cel.y].icon;
	if (pItem->kind == AIKIND_BLOCK) CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_GHOST) | ((pPut->ghost == TRUE) ? PAINT_GHOST : 0));	// see BlockIsWall
	m_pDecor->m_liftEnd = -1;
	Place(pItem->menu, pItem->index, cel);
	m_pDecor->m_liftEnd = -1;
	m_pDecor->PaintPlaced(cel, pItem->menu, pItem->index, old, oldBig);
	if (bObject)
	{
		now = FindIn(cel);
		for (i = 0; i < (int)rank.size(); i++) m_pDecor->m_moveObject[rank[i]].posEnd = end[i];
		if (now == -1)
		{
			if (g_build.bFull) Problem("no more objects are possible. %s at (%d, %d) isn't there", pItem->pName, cel.x, cel.y);
			else Problem("%s can't be together with what is at (%d, %d). It isn't there", pItem->pName, cel.x, cel.y);
			return FALSE;
		}
		g_nbObject++;
		ChangeObject(now, pPut, cel);
		if (pPut->bPaint && pPut->paint != 0 && ObjectGetPaint(&m_pDecor->m_moveObject[now]) < BOMBKINDS) Problem("%s can't have another color", pItem->pName);
		if (pPut->bSlime && !BodyHas(m_pDecor->m_moveObject[now].type)) Problem("slime_color is only for enemy_helicopter, enemy_tank and glue_cannon");
		if (pPut->length != 0) Problem("length is only for lightning, lightning_turned and gravity_machine");
		if (pPut->need > 0) Problem("chests is only for teleporters");
		if (pPut->ghost == TRUE) Problem("walk_through is only for blocks");
		if (pItem->kind == AIKIND_MOVE && !ObjectGetWay(&m_pDecor->m_moveObject[now]) && !(pItem->menu == 6 && pItem->index == 4)) Problem("%s at (%d, %d) has no way: give it end_x and end_y", pItem->pName, cel.x, cel.y);
		if (pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_SIGN && !pPut->bText) Problem("a sign needs a text");
		if (pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_NPC && pPut->npc == 0) Problem("a talking_blupi needs talk, see list_items");
		if (pItem->menu == MENUCUSTOM && (pItem->index == CUSTOM_HUBLEVEL || pItem->index == CUSTOM_HUBWORLD) && pPut->level == -1) Problem("a %s needs door with its level", pItem->pName);
		if (pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_HUBWORLD && pPut->channel == -1) Problem("a world_door needs door with its picture");
		return TRUE;
	}

	g_nbBlock++;
	if (pItem->kind == AIKIND_BACK) pCell = &m_pDecor->m_bigDecor[cel.x][cel.y];
	if (pPut->bPaint && pPut->paint != 0 && pCell->icon != -1 && !(CellGetPaint(pCell) & PAINT_ON)) Problem("%s can't have another color", pItem->pName);
	if (pPut->bSlime) Problem("slime_color is only for enemy_helicopter, enemy_tank and glue_cannon");
	if (pPut->bCannon) Problem("angle, aim, aim_cells, turn, turn_every, shoot_every and first_shot are only for glue_cannon");
	if (pPut->length != 0 && LightningIsMaker(pCell->icon)) m_pDecor->LightningSetLength(cel, pPut->length);
	else if (pPut->length != 0 && GravityIsMachine(pCell->icon)) m_pDecor->GravitySetLength(cel, pPut->length);
	else if (pPut->length != 0) Problem("length is only for lightning, lightning_turned and gravity_machine");
	if (pPut->need != -1 && pItem->kind == AIKIND_BLOCK && TeleHasNeed(pCell->icon)) m_pDecor->TeleSetAll(cel, pPut->need);
	else if (pPut->need > 0) Problem((pItem->menu == 8 && pItem->index == 2) ? "how many chests a chest_door needs is its look" : "chests is only for teleporter and teleporter_in");
	if (pPut->ghost == TRUE && pItem->kind == AIKIND_BACK) Problem("one walks in front of it anyway: walk_through is only for blocks");
	else if (pItem->kind == AIKIND_BLOCK) CellSetPaint(pCell, (pCell->icon == -1) ? 0 : (CellGetPaint(pCell) & ~PAINT_GHOST) | ((pPut->ghost == TRUE) ? PAINT_GHOST : 0));
	if (pPut->bDoor) Problem("door is only for hub_door and world_door");
	if (pPut->bEnd || pPut->bText || pPut->npc != 0 || pPut->seconds > 0 || pPut->shift.x != 0 || pPut->shift.y != 0) Problem("%s isn't an object: it has no way, no text, no seconds and no offset", pItem->pName);
	if (pItem->menu == 5 && pItem->index == 4) PutWind(look, pPut->wind, cel);
	else if (pPut->wind > 0) Problem("wind is only for a fan");
	return TRUE;
}

// The surface of water is where nothing is above it.

void AiHelper::FixWater(RECT area)
{
	int		x, y, icon, deep;

	for (x = max(area.left, 0); x < min(area.right, g_celX); x++)
	{
		for (y = max(area.top, 0); y < min(area.bottom + 1, g_celY); y++)
		{
			icon = m_pDecor->m_decor[x][y].icon;
			if (!WaterIs(icon)) continue;
			deep = WaterIsSurf(icon) ? icon - 1 : icon;
			m_pDecor->m_decor[x][y].icon = deep + m_pDecor->WaterHasSurface(POINT(x, y));
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// The operations

void AiHelper::DoPut(const Json& json)
{
	const Json&	list = json.Get("at");
	AiPut	put;
	RECT	area;
	POINT	cel;
	int		x, y, step;
	size_t	i;

	if (!ReadPut(json, &put)) return;
	step = (put.pItem->kind == AIKIND_BACK && put.pItem->index != 3) ? 2 : 1;
	if (json.Has("at"))
	{
		for (i = 0; i < list.item.size() && !IsLate(); i++)
		{
			if (list.item[i].item.size() == 2 && GetWhole(list.item[i].item[0], (int*)&cel.x) && GetWhole(list.item[i].item[1], (int*)&cel.y)) Put(&put, cel);
			else Problem("at: a list of places like [[3, 5], [7, 5]]");
		}
		if (list.item.empty()) Problem("at: a list of places like [[3, 5], [7, 5]]");
		return;
	}
	if (!ReadArea(json, &area)) return;
	if (put.pItem->kind == AIKIND_START || (put.pItem->menu == 10 && (put.pItem->index == 0 || put.pItem->index == 7)))
	{
		Put(&put, POINT(area.left, area.top));		// one is enough: an area full of them makes no sense
		return;
	}
	for (y = area.top; y < area.bottom; y += step)
	{
		for (x = area.left; x < area.right && !IsLate(); x += step) Put(&put, POINT(x, y));
	}
}

// The letters of a text in UTF-8: each one can have several bytes.

static std::vector<std::string> GetLetters(const std::string& text)
{
	std::vector<std::string>	list;
	size_t	i;

	for (i = 0; i < text.size(); i++)
	{
		if (((BYTE)text[i] & 0xC0) == 0x80 && !list.empty()) list.back() += text[i];
		else list.push_back(std::string(1, text[i]));
	}
	return list;
}

void AiHelper::DoMap(const Json& json)
{
	const Json&	rows = json.Get("rows");
	const Json&	legend = json.Get("legend");
	std::vector<AiPut>	put(legend.item.size());
	std::vector<char>	good(legend.item.size(), FALSE);
	std::vector<std::vector<std::string>>	letter(rows.item.size());
	RECT	all = m_pDecor->BuildGetAll();
	POINT	from;
	Json	item;
	size_t	i, x, y, k, begin;
	int		pass, kind;

	if (!ReadCell(json, "x", "y", &from)) return;
	if (!rows.IsList() || rows.item.empty() || !legend.IsObject())
	{
		Problem("a map needs \"rows\", a list of texts, and \"legend\", like {\"#\": \"rock\", \"c\": {\"item\": \"chest\"}}");
		return;
	}
	for (i = 0; i < legend.item.size(); i++)
	{
		item = legend.item[i];
		if (item.IsText())		// only its name
		{
			item = Json();
			item.kind = JSON_OBJECT;
			item.name.push_back("item");
			item.item.push_back(legend.item[i]);
		}
		if (GetLetters(legend.name[i]).size() != 1)
		{
			AddProblem("in the legend, " + Quote(legend.name[i]) + " must be a single letter", "letter");
			continue;
		}
		CheckKeys(item);
		good[i] = ReadPut(item, &put[i]);
	}
	for (y = 0; y < rows.item.size(); y++)
	{
		letter[y] = GetLetters(rows.item[y].text);
		if (from.y + (int)y >= all.bottom)
		{
			Problem("the map has more rows than the level: y goes up to %d", all.bottom - 1);
			letter[y].clear();
		}
		if (from.x + (int)letter[y].size() > all.right)
		{
			Problem("the row for y = %d is longer than the level: x goes up to %d. The rest was left out", from.y + (int)y, all.right - 1);
			letter[y].resize(all.right - from.x);
		}
	}

	// First what is empty, then the blocks, and what stands between them at last.
	for (pass = 0; pass < 4; pass++)
	{
		for (y = 0; y < letter.size(); y++)
		{
			for (x = 0; x < letter[y].size() && !IsLate(); x++)
			{
				const std::string&	now = letter[y][x];

				for (k = 0; k < legend.name.size() && legend.name[k] != now; k++);
				if (k == legend.name.size() && now == ".")
				{
					for (begin = x; x + 1 < letter[y].size() && letter[y][x + 1] == now; x++);
					if (pass == 0) m_pDecor->BuildErase(RECT(from.x + (int)begin, from.y + (int)y, from.x + (int)x + 1, from.y + (int)y + 1), FALSE);
					Touch(from.x + begin, from.y + y);
					Touch(from.x + x, from.y + y);
					continue;
				}
				if (now == " ") continue;
				if (k == legend.name.size())
				{
					if (pass == 0) AddProblem("the letter " + Quote(now) + " isn't in the legend", now.c_str());
					continue;
				}
				if (!good[k]) continue;
				kind = put[k].pItem->kind;
				if (pass == ((kind == AIKIND_BLOCK) ? 1 : (kind == AIKIND_BACK) ? 2 : 3)) Put(&put[k], POINT(from.x + (int)x, from.y + (int)y));
			}
		}
	}
}

// So many blocks and pictures are there.

int AiHelper::CountCells(RECT area)
{
	int		x, y, nb = 0;

	for (x = area.left; x < area.right; x++)
	{
		for (y = area.top; y < area.bottom; y++) nb += (m_pDecor->m_decor[x][y].icon != -1) + (m_pDecor->m_bigDecor[x][y].icon != -1);
	}
	return nb;
}

void AiHelper::DoErase(const Json& json)
{
	std::string	what = json.Has("what") ? json.Get("what").text : "all";
	RECT	area;
	int		x, y, nb = m_pDecor->BuildCount();

	if (!ReadArea(json, &area)) return;
	g_nbEmpty += CountCells(area);
	if (what == "all") m_pDecor->BuildErase(area, FALSE);
	else if (what == "objects") m_pDecor->BuildClear(area);
	else if (what == "blocks" || what == "background")
	{
		for (x = area.left; x < area.right; x++)
		{
			for (y = area.top; y < area.bottom; y++) CellClear((what == "blocks") ? &m_pDecor->m_decor[x][y] : &m_pDecor->m_bigDecor[x][y], 1);
		}
		m_pDecor->BuildEdges(area);
	}
	else Problem("what: \"all\", \"blocks\", \"background\" or \"objects\"");
	g_nbEmpty -= CountCells(area);
	Touch(area.left, area.top);
	Touch(area.right - 1, area.bottom - 1);
	g_nbErase += nb - m_pDecor->BuildCount();
}

void AiHelper::DoCopy(const Json& json)
{
	BuildPiece*	pPiece;
	RECT	area, all = m_pDecor->BuildGetAll();
	POINT	to, at;
	int		i;

	if (!ReadArea(json, &area) || !ReadCell(json, "at_x", "at_y", &to)) return;
	if (to.x + area.right - area.left > all.right || to.y + area.bottom - area.top > all.bottom)
	{
		Problem("the copy would go beyond the level");
		return;
	}
	pPiece = (BuildPiece*)malloc(sizeof(BuildPiece));
	if (pPiece == NULL) return;
	m_pDecor->BuildCopy(area, pPiece);
	pPiece->starts = 0;
	if (GetTruth(json.Get("mirror"))) PieceMirror(pPiece);
	for (i = 0; i < pPiece->nbObject; i++)
	{
		at = ObjectGetCel(pPiece->object[i].posStart) + to;
		m_pDecor->BuildClear(RECT(at.x, at.y, at.x + 1, at.y + 1));
	}
	if (!m_pDecor->BuildPaste(pPiece, to, GetTruth(json.Get("with_empty")), FALSE)) Problem("no more objects are possible");
	for (i = 0; i < pPiece->nbObject; i++) g_nbObject += !CustomIsText(pPiece->object[i].type);
	Touch(to.x, to.y);
	Touch(to.x + area.right - area.left - 1, to.y + area.bottom - area.top - 1);
	free(pPiece);
}

// Changes what is already there. "only": the name of an item.

void AiHelper::DoSet(const Json& json)
{
	const AiItem*	pOnly = NULL;
	BuildItem	item;
	AiPut		put;
	RECT		area;
	POINT		cel;
	Cellule*	pCell;
	MoveObject*	pObject;
	DWORD		paint;
	int			i, x, y, nb = 0;

	put.pItem = NULL;
	if (!ReadArea(json, &area) || !ReadCommon(json, &put)) return;
	if (json.Has("only"))
	{
		pOnly = AiItemFind(json.Get("only").text.c_str());
		if (pOnly == NULL)
		{
			AddProblem("there is no item " + Quote(json.Get("only").text) + ". list_items has all names", "item");
			return;
		}
	}
	for (x = area.left; x < area.right && (put.bPaint || put.ghost != -1 || put.length != 0 || put.need != -1); x++)
	{
		for (y = area.top; y < area.bottom; y++)
		{
			for (i = 0; i < 2; i++)
			{
				pCell = (i == 0) ? &m_pDecor->m_decor[x][y] : &m_pDecor->m_bigDecor[x][y];
				if (pCell->icon == -1) continue;
				if (pOnly != NULL && (!BuildFindBlock(i == 1, pCell->icon, &item) || item.menu != pOnly->menu || item.index != pOnly->index)) continue;
				paint = CellGetPaint(pCell);
				if (put.bPaint && PaintHasBlock(i == 1, pCell->icon)) paint = (paint & PAINT_KEEP) | put.paint;
				if (put.ghost != -1 && i == 0) paint = (paint & ~PAINT_GHOST) | (put.ghost ? PAINT_GHOST : 0);
				if (put.length != 0 && i == 0 && LightningIsMaker(pCell->icon))
				{
					CellSetPaint(pCell, paint);
					m_pDecor->LightningSetLength(POINT(x, y), put.length);
					nb++;
					continue;
				}
				if (put.length != 0 && i == 0 && GravityIsMachine(pCell->icon))
				{
					CellSetPaint(pCell, paint);
					m_pDecor->GravitySetLength(POINT(x, y), put.length);
					nb++;
					continue;
				}
				if (put.need != -1 && i == 0 && TeleHasNeed(pCell->icon) && TeleGetNeed(pCell) != put.need)
				{
					CellSetPaint(pCell, paint);
					m_pDecor->TeleSetAll(POINT(x, y), put.need);
					nb++;
					continue;
				}
				if (paint == CellGetPaint(pCell)) continue;
				CellSetPaint(pCell, paint);
				if (i == 0 && put.ghost != -1 && m_pDecor->BlockIsWall(POINT(x, y))) m_pDecor->BlockDelete(POINT(x, y));
				nb++;
			}
		}
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		pObject = &m_pDecor->m_moveObject[i];
		cel = ObjectGetCel(pObject->posStart);
		if (pObject->type == 0 || CustomIsText(pObject->type) || !PtInRect(&area, cel)) continue;
		if (pOnly != NULL && (!BuildFindObject(pObject, &item) || item.menu != pOnly->menu || item.index != pOnly->index)) continue;
		if (put.bSlime && BodyHas(pObject->type)) SlimeSet(pObject, put.slime);
		if (put.bPaint && SlimeHas(pObject->type) && !BodyHas(pObject->type)) SlimeSet(pObject, put.paint);
		else if (put.bPaint && PaintHasObject(pObject)) ObjectSetPaint(pObject, put.paint);
		else if (put.bSlime && BodyHas(pObject->type)) ;
		else if (!put.bEnd && !put.bText && put.npc == 0 && !put.bDoor && !put.bCannon && put.seconds < 0 && put.time[0] < 0 && put.time[1] < 0 && put.time[2] < 0 && put.time[3] < 0 && put.shift.x == 0 && put.shift.y == 0) continue;
		if (put.bEnd && !ObjectCanMove(pObject->type)) Problem("%s can't move by itself", (BuildFindObject(pObject, &item) && AiItemOf(item.menu, item.index) != NULL) ? AiItemOf(item.menu, item.index)->pName : "this");
		else ChangeObject(i, &put, cel);
		nb++;
	}
	Touch(area.left, area.top);
	Touch(area.right - 1, area.bottom - 1);
	if (nb == 0) Problem("there is nothing here that this could change");
}

/////////////////////////////////////////////////////////////////////////////
// What the player has chosen in the menus stays as it is.

void AiHelper::KeepChosen(Chosen* pChosen, BOOL bBack)
{
	const BlockKind*	pKind;
	int		i, j;

#define KEEP(a, b)	if (bBack) b = a; else a = b

	for (i = 0; i < 200; i++) { KEEP(pChosen->look[i], m_pDecor->m_lastDecorIndexes[i]); }
	KEEP(pChosen->lift, m_pDecor->m_iconLift);
	KEEP(pChosen->key, g_buildKey);
	KEEP(pChosen->channel, g_buildChannel);
	KEEP(pChosen->bBelt, g_buildBelt);
	if ( bBack )  BuildSetLast();
	KEEP(pChosen->slime, g_buildSlime);
	KEEP(pChosen->keyMore, g_buildKeyMore);
	KEEP(pChosen->chest, g_buildChest);
	KEEP(pChosen->time, g_buildTime);
	KEEP(pChosen->lightning, g_buildLightning);
	KEEP(pChosen->gravity, g_buildGravity);
	KEEP(pChosen->fire, g_buildFire);
	KEEP(pChosen->cannonWay, g_buildCannonWay);
	KEEP(pChosen->cannon, g_buildCannon);
	if (!bBack)
	{
		g_buildFire      = 0;
		g_buildCannonWay = CANNONUSUAL;
		g_buildCannon    = 0;
	}
	for (i = 0; i < NBCUSTOMITEM; i++)
	{
		pKind = KindGet(i);
		if (pKind != NULL) { KEEP(pChosen->kind[i], *pKind->pLast); }
	}
	for (i = 0; i <= MENUCUSTOM; i++)
	{
		for (j = 0; j < MAXNEXT; j++)
		{
			if (bBack) NextSetPaint(i, j, pChosen->paint[i][j]);
			else pChosen->paint[i][j] = NextGetPaint(i, j);
		}
	}
	m_pDecor->m_liftEnd = -1;
}

void AiHelper::Edit(const Json& argument, AiAnswer* pAnswer)
{
	static Chosen	chosen;
	const Json&	list = argument.Get("operations");
	int			i, nb, step = m_pDecor->UndoGetStep(), before = m_pDecor->BuildCount(), gone;
	std::string	op;

	if (!list.IsList() || list.item.empty())
	{
		pAnswer->bError = TRUE;
		pAnswer->text = "\"operations\" must be a list, like [{\"op\": \"put\", \"item\": \"rock\", \"x\": 0, \"y\": 20, \"to_x\": 30, \"to_y\": 24}].";
		return;
	}
	g_problem.clear();
	g_nbMore = g_operation = g_nbBlock = g_nbObject = g_nbErase = g_nbEmpty = 0;
	g_begin = GetTickCount();
	g_bLate = FALSE;
	g_build.bFull = FALSE;
	SetRectEmpty(&g_touch);
	KeepChosen(&chosen, FALSE);
	g_buildSlime = 0;
	g_buildTime  = TIMEDUSUAL;
	g_buildLightning = 0;
	g_buildGravity = 0;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	nb = min((int)list.item.size(), MAXOPERATION);
	for (i = 0; i < nb && !IsLate(); i++)
	{
		const Json&	json = list.item[i];

		g_operation = i + 1;
		if (!json.IsObject())
		{
			Problem("this isn't an object");
			continue;
		}
		CheckKeys(json);
		op = json.Get("op").text;
		if (op == "put" || (!json.Has("op") && json.Has("item"))) DoPut(json);
		else if (op == "map" || (!json.Has("op") && json.Has("rows"))) DoMap(json);
		else if (op == "erase") DoErase(json);
		else if (op == "copy") DoCopy(json);
		else if (op == "set") DoSet(json);
		else Problem("op: \"put\", \"map\", \"erase\", \"copy\" or \"set\"");
	}
	g_operation = 0;
	if (g_build.bFull) Problem("no more objects are possible in this level. Operation %d and the next ones were not done completely", i);
	if (g_bLate) Problem("this was too much for one call. Operation %d and the next ones were not done completely", i);
	if ((int)list.item.size() > MAXOPERATION) Problem("only the first %d operations were done", MAXOPERATION);
	g_build.bFull = FALSE;
	m_pDecor->BuildLightning(g_touch);
	FixWater(g_touch);
	m_pDecor->AscenseurSynchro(0);
	KeepChosen(&chosen, TRUE);
	m_pDecor->UndoAfter(FALSE);
	m_pEvent->BuildButtons();
	Remember(step);
	gone = before - g_nbErase + g_nbObject - m_pDecor->BuildCount();

	pAnswer->text = AiFormat("Done: %d operation%s, %d blocks and pictures, %d objects.", i, (i == 1) ? "" : "s", g_nbBlock, g_nbObject);
	if (g_nbEmpty > 0 || g_nbErase > 0) pAnswer->text += AiFormat(" Erased: %d blocks and pictures, %d objects.", max(g_nbEmpty, 0), g_nbErase);
	if (m_pDecor->UndoGetStep() == step) pAnswer->text += " But the level is the same as before.";
	if (LayersAreUsed())
	{
		pAnswer->text += " The player has locked these layers of the level, and nothing changes there:";
		for (i = 0; i < NBLAYER; i++) if (LayerIsClosed(i)) pAnswer->text += (i == LAYER_OBJECTS) ? " objects." : (i == LAYER_BLOCKS) ? " blocks." : " large pictures.";
	}
	if (gone > 0) pAnswer->text += AiFormat(" %d object%s gone, because something else is at the same place now.", gone, (gone == 1) ? " is" : "s are");
	if (g_problem.empty()) return;
	pAnswer->text += "\nProblems (the rest was done):";
	for (i = 0; i < (int)g_problem.size(); i++)
	{
		pAnswer->text += "\n- ";
		if (g_problem[i].operation > 0) pAnswer->text += AiFormat("operation %d: ", g_problem[i].operation);
		pAnswer->text += g_problem[i].text;
		if (g_problem[i].nb > 1) pAnswer->text += AiFormat(" (and %d more like this)", g_problem[i].nb - 1);
	}
	if (g_nbMore > 0) pAnswer->text += AiFormat("\n- and %d more", g_nbMore);
	if (g_nbBlock == 0 && g_nbObject == 0 && m_pDecor->UndoGetStep() == step) pAnswer->bError = TRUE;
}

RECT AiHelper::GetTouched()
{
	return g_touch;
}

/////////////////////////////////////////////////////////////////////////////
// The AI can only take back what it has done itself, as long as the player hasn't done anything since then.
// step: UndoGetStep before the change

void AiHelper::Remember(int step)
{
	if (m_pDecor->UndoGetStep() == step) return;
	g_aiNb   = (step == g_aiStep) ? g_aiNb + 1 : 1;
	g_aiStep = m_pDecor->UndoGetStep();
}

void AiHelper::Forget()
{
	g_aiNb   = 0;
	g_aiStep = -1;
}

void AiHelper::UndoLast(AiAnswer* pAnswer)
{
	if (g_aiNb == 0 || g_aiStep != m_pDecor->UndoGetStep() || !m_pDecor->UndoIsPossible(FALSE))
	{
		pAnswer->bError = TRUE;
		pAnswer->text = "There is no change of yours to undo: the last one was made by the player, or there is none. The player has his own undo button.";
		return;
	}
	m_pEvent->BuildUndo(FALSE);
	g_aiNb--;
	g_aiStep = m_pDecor->UndoGetStep();
	pAnswer->text = "Your last edit_level is undone.";
}

/////////////////////////////////////////////////////////////////////////////
// Its page

static BOOL ReadSize(const Json& json, const char* pName, LONG now, int need, LONG* pValue, std::string* pText)
{
	int		value;

	*pValue = now;
	if (!json.Has(pName)) return TRUE;
	if (!GetWhole(json.Get(pName), &value) || value < OLDCELX || value > MAXCELX)
	{
		*pText = AiFormat("%s: from %d to %d cells, in steps of %d.", pName, OLDCELX, MAXCELX, CELSTEP);
		return FALSE;
	}
	value = (value + CELSTEP - 1) / CELSTEP * CELSTEP;
	need  = (need + CELSTEP - 1) / CELSTEP * CELSTEP;
	if (value < now && value < need)
	{
		*pText = AiFormat("%s: something is built there. It must be at least %d, or erase that part first.", pName, need);
		return FALSE;
	}
	*pValue = value;
	return TRUE;
}

void AiHelper::SetLevel(const Json& argument, AiAnswer* pAnswer)
{
	POINT	dim = m_pDecor->GetDim(), size, need = m_pDecor->GetNeed();
	int		region = -1, music = -1;
	std::string	name;
	size_t	i;

	pAnswer->bError = TRUE;
	if (JointIsHere())
	{
		pAnswer->text = "The player builds this level together with others: then its name, size, background and music can't change.";
		return;
	}
	if (argument.Has("background") && (!GetWhole(argument.Get("background"), &region) || AiGetRegion(region) == NULL || (region >= REGION_FIRST && !HasFirstGame())))
	{
		pAnswer->text = AiFormat("background: a number from 0 to %d, see list_items.", HasFirstGame() ? 55 : REGION_FIRST - 1);
		return;
	}
	if (argument.Has("music") && (!GetWhole(argument.Get("music"), &music) || AiGetMusic(music) == NULL))
	{
		pAnswer->text = "music: a number from 0 (none) to 10, see list_items.";
		return;
	}
	if (!ReadSize(argument, "width", dim.x, need.x, &size.x, &pAnswer->text) || !ReadSize(argument, "height", dim.y, need.y, &size.y, &pAnswer->text)) return;
	if (argument.Has("name"))
	{
		name = JsonAnsi(argument.Get("name").text).substr(0, 60);
		for (i = 0; i < name.size(); i++)
		{
			if ((BYTE)name[i] < ' ') name[i] = ' ';
		}
		if (name.empty())
		{
			pAnswer->text = "name: a text of up to 60 letters.";
			return;
		}
	}
	pAnswer->bError = FALSE;
	m_pEvent->BuildTouch();
	if (!name.empty()) m_pDecor->SetMissionTitle((char*)name.c_str());
	if (music != -1) m_pDecor->SetMusic(music);
	if (region != -1)
	{
		m_pDecor->SetRegion(region);
		m_pDecor->LoadImages();
	}
	if (size.x != dim.x || size.y != dim.y)
	{
		m_pDecor->Resize(size);
		m_pDecor->UndoForget();
		Forget();
		g_build.bArea = FALSE;
		m_pEvent->BuildButtons();
	}
	pAnswer->text = "Done. ";
	GetLevel(pAnswer);
}
