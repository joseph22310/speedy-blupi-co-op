// DecBuild.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <io.h>
#include "chestdoor.h"
#include "gravity.h"
#include "lightning.h"
#include "paint.h"
#include "def.h"
#include "build.h"
#include "cannon.h"
#include "buildbox.h"
#include "buildview.h"
#include "chest.h"
#include "electric.h"
#include "submarine.h"
#include "colors.h"
#include "deccustom.h"
#include "dectables.h"
#include "game.h"
#include "hub.h"
#include "joint.h"
#include "misc.h"
#include "npc.h"
#include "resource.h"
#include "teleport.h"
#include "text.h"
#include "view.h"

// Not in the original, see build.h.

BuildTool	g_build = { 0 };
int			g_buildKey     = TYPE_CLE1;
int			g_buildChannel = CHBLUPI2;
BOOL		g_buildBelt    = FALSE;
int			g_lastKey      = TYPE_CLE1;
int			g_lastChannel  = CHBLUPI2;
BOOL		g_lastBelt     = FALSE;
BOOL		g_bBuildKeep   = FALSE;

#define COLORFRAME		RGB(255, 220, 48)
#define COLORERASE		RGB(255, 80, 64)
#define COLORTHUMB		RGB(56, 84, 132)

void BuildSetLast()
{
	g_lastKey     = g_buildKey;
	g_lastChannel = g_buildChannel;
	g_lastBelt    = g_buildBelt;
}

void BuildReset()
{
	g_buildTime = TIMEDUSUAL;
	if ( BuildIsLock() )  return;
	g_buildKey     = TYPE_CLE1;
	g_buildChannel = CHBLUPI2;
	g_buildBelt    = FALSE;
	BuildSetLast();
}

/////////////////////////////////////////////////////////////////////////////
// Which item is it?

struct ItemTable
{
	BOOL	bBig;
	int		menu, index, slot;
	int*	pTable;
};

static const ItemTable table_item[] =
{
	{ TRUE,  1, 0, 0,  table_366b0 },
	{ TRUE,  1, 1, 1,  table_366c0 },
	{ TRUE,  1, 2, 2,  table_366d8 },
	{ TRUE,  1, 4, 3,  table_366e8 },
	{ TRUE,  1, 5, 4,  table_366f8 },
	{ TRUE,  1, 6, 5,  table_36710 },
	{ TRUE,  1, 7, 6,  table_36748 },
	{ TRUE,  1, 8, 7,  table_36520 },
	{ FALSE, 1, 9, 8,  table_36670 },
	{ FALSE, 1, 10, 9, table_366a0 },
	{ FALSE, 2, 0, 10, table_36418 },
	{ FALSE, 2, 1, 11, table_36458 },
	{ FALSE, 2, 2, 12, table_36488 },
	{ FALSE, 2, 3, 13, table_364a0 },
	{ FALSE, 2, 4, 14, table_364b0 },
	{ FALSE, 2, 5, 15, table_364d0 },
	{ FALSE, 2, 6, 16, table_364e8 },
	{ FALSE, 3, 2, 22, table_36548 },
	{ FALSE, 3, 9, 24, table_36630 },
	{ FALSE, 4, 0, 30, table_364f8 },
	{ FALSE, 4, 1, 31, table_36510 },
	{ FALSE, 4, 2, 32, table_365f0 },
	{ FALSE, 4, 3, 33, table_36610 },
	{ FALSE, 4, 5, 34, table_365d8 },
	{ FALSE, 4, 6, 35, table_36550 },
	{ FALSE, 4, 7, 37, table_36570 },
	{ FALSE, 4, 8, 38, table_365a8 },
	{ FALSE, 4, 10, 39, table_dream },
	{ FALSE, 5, 3, 40, table_36628 },
	{ FALSE, 5, 4, 41, table_36640 },
	{ FALSE, 5, 5, 42, table_36658 },
	{ FALSE, 5, 8, 43, table_36838 },
	{ FALSE, 8, 1, 70, table_367d0 },
	{ FALSE, 8, 2, 71, table_367e0 },
	{ FALSE, 8, 3, 72, table_36a48 },
	{ FALSE, 10, 5, 90, table_367c0 },
	{ FALSE, 10, 6, 91, table_36760 },
};

// The first game has nine crates that look like a block: seven of them are in the second game, too. The other two look like
// Dream blocks. They come at the end, so that the ones of the second game keep their numbers.

int* SecretCrates()
{
	return FirstItemsAreThere() ? table_secretfirst : table_36a18;
}

// Many blocks take their look from those around them (AdaptMidBorder): all of these are the same item.

struct ItemFamily
{
	int		from, to;		// icons
	int		menu, index, slot, variant;
};

static const ItemFamily table_family[] =
{
	{ 35, 40,	3, 0, 20, 0 },
	{ 144, 153,	3, 0, 20, 0 },
	{ 156, 156,	3, 0, 20, 0 },
	{ 74, 74,	3, 1, 21, 0 },
	{ 154, 154,	3, 1, 21, 0 },
	{ 75, 75,	3, 1, 21, 1 },
	{ 155, 155,	3, 1, 21, 1 },
	{ 107, 109,	3, 8, 23, 0 },
	{ 157, 157,	3, 8, 23, 0 },
	{ 138, 138,	8, 4, -1, 0 },
	{ 202, 202,	8, 4, -1, 0 },
	{ 261, 263,	4, 4, -1, 0 },
	{ 283, 283,	4, 4, -1, 0 },
	{ 341, 363,	3, 7, -1, 0 },
	{ 386, 387,	4, 0, 30, 0 },
	{ 392, 397,	4, 0, 30, 0 },
	{ 250, 260,	2, 7, -1, 0 },
	{ 246, 249,	3, 5, -1, 0 },
	{ 264, 282,	3, 5, -1, 0 },
	{ 339, 339,	3, 6, -1, 0 },
	{ 284, 303,	3, 3, -1, 0 },
	{ 337, 337,	3, 4, -1, 0 },
	{ 304, 305,	5, 10, -1, 0 },
	{ 317, 317,	5, 11, -1, 0 },
	{ 324, 324,	8, 6, -1, 0 },
	{ 364, 364,	8, 7, -1, 0 },
	{ 211, 211,	8, 5, -1, 0 },
	{ 373, 373,	5, 6, -1, 0 },
	{ 404, 404,	5, 7, -1, 0 },
	{ 410, 410,	5, 7, -1, 0 },
	{ 214, 214,	4, 9, -1, 0 },
	{ CEL_LAVAFIRST, CEL_LAVAFIRST, 5, 12, -1, 0 },
	{ ICON_WATER, ICON_WATER+1,					MENUCUSTOM, CUSTOM_WATER, -1, 0 },
	{ ICON_WATER+2, ICON_WATER+3,				MENUCUSTOM, CUSTOM_WATER+1, -1, 0 },
	{ ICON_WATER+4, ICON_WATER+5,				MENUCUSTOM, CUSTOM_WATER+2, -1, 0 },
	{ ICON_WATER+6, ICON_WATER+7,				MENUCUSTOM, CUSTOM_WATER+3, -1, 0 },
	{ ICON_ENTER, ICON_ENTER+3,					MENUCUSTOM, CUSTOM_ENTER, -1, 0 },
	{ ICON_EXIT, ICON_EXIT+3,					MENUCUSTOM, CUSTOM_EXIT, -1, 0 },
	{ ICON_TEAMDOOR, ICON_TEAMDOOR+3,			MENUCUSTOM, CUSTOM_TEAMDOOR, -1, 0 },
	{ ICON_TEAMSWITCH, ICON_TEAMSWITCH+3,		MENUCUSTOM, CUSTOM_TEAMSWITCH, -1, 0 },
	{ ICON_ICE, ICON_ICE+NBICE-1,				MENUCUSTOM, CUSTOM_ICE, -1, 0 },
	{ ICON_ONEWAY, ICON_ONEWAY+NBONEWAY-1,		MENUCUSTOM, CUSTOM_ONEWAY, -1, 0 },
	{ ICON_KEYDOOR, ICON_KEYDOOR+NBKEYMORE-1,	MENUCUSTOM, CUSTOM_KEYDOOR, -1, 0 },
	{ ICON_FIELD, ICON_FIELDOFF,				MENUCUSTOM, CUSTOM_FIELD, -1, 0 },
	{ ICON_GRAVITY, ICON_GRAVITYMORE+NBGRAVITYMORE-1,	MENUCUSTOM, CUSTOM_GRAVITY, -1, 0 },
	{ ICON_SPRINGDOWN, ICON_SPRINGSIDE+1,		MENUCUSTOM, CUSTOM_SPRING, -1, 0 },
	{ ICON_LIGHTNINGMORE, ICON_BLOCKEND-1,		MENUCUSTOM, CUSTOM_LIGHTNING, -1, 0 },
	{ ICON_HUBGATE, ICON_HUBGATE+1,				MENUCUSTOM, CUSTOM_HUBGATE, -1, 0 },
};

static const int table_objectitem[][3] =	// type, menu, index
{
	{ TYPE_BOMBEDOWN, 5, 0 }, { TYPE_BOMBEUP, 5, 1 }, { TYPE_BOMBEFOLLOW1, 5, 2 }, { TYPE_BOMBEFOLLOW2, 5, 2 }, { TYPE_INVERT, 5, 9 },
	{ TYPE_ASCENSEURs, 6, 4 }, { TYPE_ASCENSEURsi, 6, 4 }, { TYPE_BULLDOZER, 6, 5 }, { TYPE_POISSON, 6, 6 }, { TYPE_OISEAU, 6, 7 },
	{ TYPE_GUEPE, 6, 8 }, { TYPE_CREATURE, 6, 9 }, { TYPE_BOMBEMOVE, 6, 10 }, { TYPE_BLUPIHELICO, 6, 11 }, { TYPE_BLUPITANK, 6, 12 },
	{ TYPE_TRESOR, 7, 0 }, { TYPE_EGG, 7, 1 }, { TYPE_POWER, 7, 2 }, { TYPE_SHIELD, 7, 3 }, { TYPE_DRINK, 7, 4 },
	{ TYPE_BULLET, 7, 5 }, { TYPE_CHARGE, 7, 6 }, { TYPE_DYNAMITE, 7, 8 },
	{ TYPE_CLE1, 8, 0 }, { TYPE_CLE2, 8, 0 }, { TYPE_CLE3, 8, 0 },
	{ TYPE_OVER, 9, 0 }, { TYPE_HELICO, 9, 1 }, { TYPE_SKATE, 9, 2 }, { TYPE_JEEP, 9, 3 }, { TYPE_TANK, 9, 4 },
	{ TYPE_GOAL, 10, 0 }, { TYPE_CLE, 10, 7 },
	{ TYPE_BOMBELEFT, MENUCUSTOM, CUSTOM_WALLBOMB }, { TYPE_BOMBERIGHT, MENUCUSTOM, CUSTOM_WALLBOMB }, { TYPE_SAWMOVE, MENUCUSTOM, CUSTOM_SAW },
	{ TYPE_TIMED, MENUCUSTOM, CUSTOM_TIMED }, { TYPE_AIR, MENUCUSTOM, CUSTOM_AIR }, { TYPE_NESTBIRD, MENUCUSTOM, CUSTOM_NESTBIRD },
	{ TYPE_NESTWASP, MENUCUSTOM, CUSTOM_NESTWASP }, { TYPE_SIGN, MENUCUSTOM, CUSTOM_SIGN }, { TYPE_NPC, MENUCUSTOM, CUSTOM_NPC },
	{ TYPE_CANNON, MENUCUSTOM, CUSTOM_CANNON },
	{ TYPE_CLE4, MENUCUSTOM, CUSTOM_KEY }, { TYPE_CLE5, MENUCUSTOM, CUSTOM_KEY }, { TYPE_CLE6, MENUCUSTOM, CUSTOM_KEY },
};

static int FindInTable(const int* pTable, int icon)
{
	int		i;

	for ( i=0 ; i<pTable[0] ; i++ )
	{
		if ( pTable[i+1] == icon )  return i;
	}
	return -1;
}

static void SetItem(BuildItem* pItem, int menu, int index, int slot, int variant)
{
	ZeroMemory(pItem, sizeof(*pItem));
	pItem->menu    = menu;
	pItem->index   = index;
	pItem->slot    = slot;
	pItem->variant = variant;
	pItem->lift    = -1;
	pItem->key     = TYPE_CLE1;
	pItem->channel = CHBLUPI2;
	pItem->color   = -1;
	pItem->time    = TIMEDUSUAL;
}

int BuildGetSlot(int menu, int index, int** ppTable)
{
	int		i;

	if ( menu == 3 && index == 0 )
	{
		*ppTable = table_36530;
		return 20;
	}
	if ( menu == 3 && index == 1 )
	{
		*ppTable = table_36538;
		return 21;
	}
	if ( menu == 3 && index == 8 )
	{
		*ppTable = table_365d0;
		return 23;
	}
	for ( i=0 ; i<sizeof(table_item)/sizeof(table_item[0]) ; i++ )
	{
		if ( table_item[i].menu != menu || table_item[i].index != index )  continue;
		*ppTable = table_item[i].pTable;
		return table_item[i].slot;
	}
	*ppTable = NULL;
	return -1;
}

BOOL BuildFindBlock(BOOL bBig, int icon, BuildItem* pItem)
{
	int		i, variant;

	if ( bBig && icon == BIGMARINE )
	{
		SetItem(pItem, 1, 3, -1, 0);
		return TRUE;
	}
	for ( i=0 ; i<sizeof(table_family)/sizeof(table_family[0]) && !bBig ; i++ )
	{
		if ( icon < table_family[i].from || icon > table_family[i].to )  continue;
		SetItem(pItem, table_family[i].menu, table_family[i].index, table_family[i].slot, table_family[i].variant);
		if ( KindFind(icon) != NULL )  pItem->color = KindGetLook(KindFind(icon), icon);
		return TRUE;
	}
	if ( ChestDoorGet(icon) != 0 && !bBig )
	{
		SetItem(pItem, 8, 2, SLOTCHESTDOOR, ChestDoorGet(icon)-1);
		return TRUE;
	}
	for ( i=0 ; i<sizeof(table_item)/sizeof(table_item[0]) ; i++ )
	{
		if ( table_item[i].bBig != bBig )  continue;
		variant = FindInTable(table_item[i].pTable, icon);
		if ( variant == -1 )  continue;
		SetItem(pItem, table_item[i].menu, table_item[i].index, table_item[i].slot, variant);
		return TRUE;
	}
	return FALSE;
}

BOOL BuildFindObject(const MoveObject* pObject, BuildItem* pItem)
{
	static const int	speed[4][3] = { { 20, 20, 20 }, { 10, 10, 10 }, { 6, 6, 3 }, { 5, 22, 2 } };	// see PlaceDecor6
	int		type = pObject->type, way = ObjectGetWay(pObject);
	int		i, gap, best = -1, variant;
	HubDoor	door;

	if ( type == TYPE_ASCENSEUR )
	{
		if ( way == 0 )  way = DIMOBJX;
		SetItem(pItem, 6, 0, 50, 0);
		for ( i=0 ; i<4 ; i++ )
		{
			gap = abs(pObject->stepAdvance-speed[i][0]*way/DIMOBJX) + abs(pObject->stepRecede-speed[i][1]*way/DIMOBJX) + abs(pObject->timeStopStart-speed[i][2]);
			if ( best != -1 && gap >= best )  continue;
			best = gap;
			pItem->index = i;
		}
		for ( i=0 ; i<=50 ; i++ )
		{
			if ( i == 8 )   i = 20;		// only these have a table of their own
			if ( i == 29 )  i = 40;
			variant = FindInTable(GetLiftTable(i), pObject->icon);
			if ( variant == -1 )  continue;
			pItem->lift    = i;
			pItem->variant = variant;
			return TRUE;
		}
		pItem->slot = -1;
		return TRUE;
	}
	if ( type == TYPE_CAISSE && pObject->icon == ICON_HEAVY )
	{
		SetItem(pItem, MENUCUSTOM, CUSTOM_HEAVY, -1, 0);
		return TRUE;
	}
	if ( BombGetKind(pObject) != BOMB_USUAL )
	{
		SetItem(pItem, MENUCUSTOM, ((BombGetKind(pObject) == BOMB_SLIME) ? CUSTOM_SLIMEBOMB : CUSTOM_ELECBOMB) + (pObject->type == TYPE_BOMBEMOVE), -1, 0);
		return TRUE;
	}
	if ( type == TYPE_HUBDOOR )
	{
		HubGetDoor(pObject, &door);
		SetItem(pItem, MENUCUSTOM, HubGetItem(&door), -1, 0);
		pItem->npc = NpcGetKey(pObject);
		return TRUE;
	}
	if ( FishBites(pObject) || SubIs(pObject) )
	{
		SetItem(pItem, MENUCUSTOM, SubIs(pObject) ? CUSTOM_SUBMARINE : CUSTOM_FISH, -1, 0);
		return TRUE;
	}
	if ( ChestGetGroup(pObject) != 0 )
	{
		SetItem(pItem, MENUCUSTOM, CUSTOM_CHEST, -1, 0);
		pItem->color = ChestGetGroup(pObject)-1;
		return TRUE;
	}
	if ( ShieldIsFirst(pObject) )
	{
		SetItem(pItem, 7, ITEM_SHIELDFIRST, -1, 0);
		return TRUE;
	}
	if ( type == TYPE_CAISSE )
	{
		variant = FindInTable(table_36a08, pObject->icon);
		if ( variant != -1 )
		{
			SetItem(pItem, 8, 8, 73, variant);
			return TRUE;
		}
		variant = FindInTable(table_secretfirst, pObject->icon);
		SetItem(pItem, 8, 9, (variant == -1) ? -1 : 73, variant);
		return TRUE;
	}
	if ( type >= TYPE_BOMBEPERSO1 && type <= TYPE_BOMBEPERSO8 )
	{
		SetItem(pItem, 7, 7, 60, type-TYPE_BOMBEPERSO1);
		return TRUE;
	}
	for ( i=0 ; i<sizeof(table_objectitem)/sizeof(table_objectitem[0]) ; i++ )
	{
		if ( table_objectitem[i][0] != type )  continue;
		SetItem(pItem, table_objectitem[i][1], table_objectitem[i][2], -1, 0);
		if ( type >= TYPE_CLE1 && type <= TYPE_CLE3 )  pItem->key = type;
		if ( type >= TYPE_CLE4 && type <= TYPE_CLE6 )  pItem->color = type-TYPE_CLE4;
		if ( type == TYPE_ASCENSEURsi )  pItem->bBelt = TRUE;
		if ( type == TYPE_NPC )  pItem->npc = NpcGetKey(pObject);
		if ( type == TYPE_TIMED || NestIs(type) )  pItem->time = pObject->timeStopEnd;
		if ( (type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK) && pObject->channel >= CHBLUPI1 && pObject->channel <= CHBLUPI3 )  pItem->channel = pObject->channel;
		pItem->fire = FireGet(pObject);
		if ( type == TYPE_CANNON )
		{
			pItem->color = CannonGet(pObject, CANNON_WAY);
			pItem->npc   = CannonGetKey(pObject);
		}
		return TRUE;
	}
	return FALSE;
}

BOOL CDecor::BuildHasStart(int team)
{
	if ( team == 0 )  return TRUE;
	if ( m_bBuildBattle )  return team < MAXTEAM || (m_startTeams & 1<<team);
	return (m_startCoop & 1<<team) != 0;
}

static POINT GetCel(POINT pos)
{
	return POINT(pos.x/DIMOBJX, pos.y/DIMOBJY);
}

// Finds what is under the mouse: what is drawn above something else comes first.

BOOL CDecor::BuildPick(POINT pos, BuildItem* pItem)
{
	static const POINT	table_around[4] = { { 0, 0 }, { 0, -1 }, { -1, 0 }, { -1, -1 } };
	POINT		place = GetPosView()+pos, cel = GetCel(place), at;
	int			i, part;

	if ( place.x < 0 || place.y < 0 || !IsValidCel(cel) )  return FALSE;

	i = BuildFindStart(pos);
	if ( i != -1 )
	{
		SetItem(pItem, 10, (i < MAXTEAM) ? i+1 : i-MAXTEAM+DESIGN_BLUPI5, -1, 0);
		return TRUE;
	}
	i = BuildFindAt(pos, &part);
	if ( i != -1 && BuildTakeObject(i, pItem) )  return TRUE;
	if ( BuildTakeBlock(FALSE, cel, pItem) )     return TRUE;
	for ( i=0 ; i<4 ; i++ )
	{
		at = cel+table_around[i];
		if ( i != 0 && IsValidCel(at) && m_bigDecor[at.x][at.y].icon == BIGMARINE )  continue;
		if ( BuildTakeBlock(TRUE, at, pItem) )  return TRUE;
	}
	return FALSE;
}

BOOL CDecor::BuildTakeObject(int rank, BuildItem* pItem)
{
	const MoveObject*	pObject = &m_moveObject[rank];

	if ( !BuildFindObject(pObject, pItem) )  return FALSE;
	pItem->paint = (SlimeHas(pObject->type) && !BodyHas(pObject->type)) ? SlimeGet(pObject) : ObjectGetPaint(pObject);
	if ( BodyHas(pObject->type) )  pItem->slime = SlimeGet(pObject);
	if ( ObjectGetKind(pObject) != 0 )  pItem->paint = 0;
	return TRUE;
}

BOOL CDecor::BuildTakeBlock(BOOL bBig, POINT cel, BuildItem* pItem)
{
	const Cellule*	pCell;

	if ( !IsValidCel(cel) || LayerIsClosed(bBig ? LAYER_BACK : LAYER_BLOCKS) )  return FALSE;
	pCell = bBig ? &m_bigDecor[cel.x][cel.y] : &m_decor[cel.x][cel.y];
	if ( pCell->icon == -1 || !BuildFindBlock(bBig, pCell->icon, pItem) )  return FALSE;
	pItem->paint = CellGetPaint(pCell);
	if ( bBig )  return TRUE;
	pItem->paint &= ~PAINT_KEEP;
	if ( LightningIsMaker(pCell->icon) )  pItem->length = LightningGetLength(cel);
	if ( GravityIsMachine(pCell->icon) )  pItem->length = GravityGetLength(cel);
	return TRUE;
}

// All that is here, from the front to the back, but each one only once.

static BOOL IsSameItem(const BuildItem* pA, const BuildItem* pB)
{
	return pA->menu == pB->menu && pA->index == pB->index && pA->variant == pB->variant && pA->lift == pB->lift && pA->key == pB->key && pA->channel == pB->channel &&
		   pA->color == pB->color && pA->paint == pB->paint && pA->slime == pB->slime && pA->fire == pB->fire &&
		   (pA->menu != MENUCUSTOM || pA->index != CUSTOM_CANNON || pA->npc == pB->npc);
}

int CDecor::BuildPickAll(POINT pos, PileItem* pItem, int max)
{
	static const POINT	table_around[4] = { { 0, 0 }, { 0, -1 }, { -1, 0 }, { -1, -1 } };
	POINT	place = GetPosView()+pos, cel, at;
	int		rank[20], nbRank, nb = 0, i, j;

	if ( place.x < 0 || place.y < 0 )  return 0;
	cel = GetCel(place);
	if ( !IsValidCel(cel) )  return 0;
	nbRank = BuildFindAll(pos, rank, 20);
	if ( nbRank == 0 )		// where it goes to, or beside its picture: like BuildPick
	{
		rank[0] = BuildFindAt(pos, &j);
		nbRank  = (rank[0] != -1);
	}
	for ( i=-1 ; i<nbRank+5 && nb<max ; i++ )
	{
		if ( i == -1 )
		{
			j = BuildFindStart(pos);
			if ( j == -1 )  continue;
			SetItem(&pItem[nb].item, 10, (j < MAXTEAM) ? j+1 : j-MAXTEAM+DESIGN_BLUPI5, -1, 0);
			pItem[nb].channel = -1;
			pItem[nb].paint   = 0;
		}
		else if ( i < nbRank )
		{
			if ( !BuildTakeObject(rank[i], &pItem[nb].item) )  continue;
			pItem[nb].channel = ObjectGetChannel(&m_moveObject[rank[i]]);
			pItem[nb].icon    = ObjectGetIcon(&m_moveObject[rank[i]]);
			pItem[nb].paint   = ObjectGetPaint(&m_moveObject[rank[i]]);
		}
		else
		{
			j  = i-nbRank-1;		// -1: the block, then the large ones that reach here
			at = (j == -1) ? cel : cel+table_around[j];
			if ( j > 0 && IsValidCel(at) && m_bigDecor[at.x][at.y].icon == BIGMARINE )  continue;
			if ( !BuildTakeBlock(j != -1, at, &pItem[nb].item) )  continue;
			pItem[nb].icon    = (j == -1) ? m_decor[at.x][at.y].icon : m_bigDecor[at.x][at.y].icon;
			pItem[nb].channel = (j == -1 || pItem[nb].icon == BIGMARINE) ? CHOBJECT : CHEXPLO;
			if ( j == -1 )  pItem[nb].icon = GetShownIcon(pItem[nb].icon);
			pItem[nb].paint   = pItem[nb].item.paint;
		}
		for ( j=0 ; j<nb && !IsSameItem(&pItem[j].item, &pItem[nb].item) ; j++ );
		if ( j == nb )  nb ++;
	}
	return nb;
}

// Besides its slime, it has a color of its own.

static BOOL HasSlimeToo(int menu, int index)
{
	return (menu == 6 && (index == 11 || index == 12)) || (menu == MENUCUSTOM && index == CUSTOM_CANNON);
}

// How the next one of this item will look.

void CDecor::BuildGetNext(int menu, int index, BuildItem* pItem)
{
	int*	pTable;
	int		slot = BuildGetSlot(menu, index, &pTable);

	if ( menu == 6 && index < 4 )  slot = 50;
	if ( menu == 7 && index == 7 )  slot = 60;
	if ( menu == 8 && index >= 8 && index <= 9 )
	{
		slot   = 73;
		pTable = (index == 8) ? table_36a08 : SecretCrates();
		if ( m_lastDecorIndexes[slot] >= pTable[0] )  m_lastDecorIndexes[slot] = 0;		// it was that of the other crate
	}
	SetItem(pItem, menu, index, slot, (slot != -1) ? m_lastDecorIndexes[slot] : 0);
	if ( slot == 50 )  pItem->lift = m_iconLift;
	pItem->key     = g_buildKey;
	pItem->channel = g_buildChannel;
	pItem->bBelt   = g_buildBelt;
	pItem->time    = g_buildTime;
	pItem->paint   = NextGetPaint(menu, index);
	if ( HasSlimeToo(menu, index) )  pItem->slime = NextGetPaint(menu, index+NEXTSLIME);
	if ( menu == 6 && (index == 11 || index == 12) )  pItem->fire = g_buildFire;
	if ( menu != MENUCUSTOM )  return;
	if ( index == CUSTOM_KEY )              pItem->color = g_buildKeyMore;
	else if ( index == CUSTOM_CHEST )       pItem->color = g_buildChest;
	else if ( index == CUSTOM_NPC )         pItem->npc = g_buildNpc;
	else if ( index == CUSTOM_CANNON )
	{
		pItem->color = g_buildCannonWay;
		pItem->npc   = CannonGetNext();
	}
	else if ( index >= CUSTOM_HUBLEVEL && index <= CUSTOM_HUBBACK )  pItem->npc = HubGetNext(index);
	else if ( KindGet(index) != NULL )      pItem->color = *KindGet(index)->pLast;
}

// The menu already has the right item. Now it also gets the same look.

void CDecor::BuildUse(const BuildItem* pItem)
{
	if ( pItem->slot != -1 )  m_lastDecorIndexes[pItem->slot] = pItem->variant;
	if ( pItem->lift != -1 )  m_iconLift = pItem->lift;
	g_buildTime = pItem->time;
	if ( pItem->menu == 8 && pItem->index == 0 )  g_buildKey = pItem->key;		// the other ones stay locked
	if ( pItem->menu == 6 && pItem->index == 4 )  g_buildBelt = pItem->bBelt;
	if ( pItem->menu == 6 && (pItem->index == 11 || pItem->index == 12) )  g_buildChannel = pItem->channel, g_buildFire = pItem->fire;
	BuildSetLast();
	NextSetPaint(pItem->menu, pItem->index, pItem->paint);
	if ( HasSlimeToo(pItem->menu, pItem->index) )  NextSetPaint(pItem->menu, pItem->index+NEXTSLIME, pItem->slime);
	if ( pItem->length != 0 && pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_GRAVITY )  g_buildGravity = pItem->length;
	else if ( pItem->length != 0 )  g_buildLightning = pItem->length;
	if ( pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_NPC )  g_buildNpc = pItem->npc;
	if ( pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_HUBWORLD )  HubTakeNext(pItem->npc);
	if ( pItem->color == -1 || pItem->menu != MENUCUSTOM )  return;
	if ( pItem->index == CUSTOM_KEY )             g_buildKeyMore = pItem->color;
	else if ( pItem->index == CUSTOM_CHEST )      g_buildChest = pItem->color;
	else if ( pItem->index == CUSTOM_CANNON )
	{
		g_buildCannonWay = pItem->color;
		g_buildCannon    = pItem->npc;
	}
	else if ( KindGet(pItem->index) != NULL )     *KindGet(pItem->index)->pLast = pItem->color;
}

/////////////////////////////////////////////////////////////////////////////

int CDecor::BuildCount()
{
	int		i, nb = 0;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != 0 && !CustomIsText(m_moveObject[i].type) )  nb ++;
	}
	return nb;
}

int CDecor::BuildCellDim()
{
	return m_dimCelHili.x;
}

BOOL CDecor::BuildIsLift()
{
	return m_liftEnd != -1;
}

void CDecor::BuildNoLift()
{
	m_liftEnd = -1;
}

// The cells that can be seen in the level.

RECT CDecor::BuildGetAll()
{
	return RECT(0, 0, (m_dimDecor.x != 0) ? g_celX : DIMSCREENX, (m_dimDecor.y != 0) ? g_celY : DIMSCREENY);
}

// This cell is shown in the middle.

void CDecor::BuildLookAt(POINT cel)
{
	POINT	view = GetPosView();

	ScrollView(cel.x*DIMOBJX+DIMOBJX/2 - g_viewDim.x/2 - view.x, cel.y*DIMOBJY+DIMOBJY/2 - g_viewDim.y/2 - view.y);
	m_posCelHili.x = -1;
}

BOOL CDecor::BuildCanScroll(BOOL bVertical)
{
	return bVertical ? (m_dimDecor.y != 0 && g_viewDim.y < g_celY*DIMOBJY) : (m_dimDecor.x != 0 && g_viewDim.x < g_celX*DIMOBJX);
}

RECT CDecor::BuildGetView()
{
	POINT	view = GetPosView();

	return RECT(view.x, view.y, view.x+g_viewDim.x, view.y+g_viewDim.y);
}

/////////////////////////////////////////////////////////////////////////////
// A part of the level

static BOOL IsInside(RECT area, POINT cel)
{
	return cel.x >= area.left && cel.x < area.right && cel.y >= area.top && cel.y < area.bottom;
}

// bAll: with what the player has hidden or locked, too

void CDecor::BuildCopy(RECT area, BuildPiece* pPiece, BOOL bAll)
{
	BOOL	bBlock = bAll || !LayerIsClosed(LAYER_BLOCKS), bBack = bAll || !LayerIsClosed(LAYER_BACK), bObject = bAll || !LayerIsClosed(LAYER_OBJECTS);
	POINT	origin;
	int		i, x, y;

	area.left   = max(area.left, 0);
	area.top    = max(area.top, 0);
	area.right  = min(area.right, g_celX);
	area.bottom = min(area.bottom, g_celY);
	ZeroMemory(pPiece, sizeof(*pPiece));
	pPiece->dim = POINT(max(area.right-area.left, 0), max(area.bottom-area.top, 0));
	origin = POINT(area.left*DIMOBJX, area.top*DIMOBJY);
	for ( x=0 ; x<pPiece->dim.x ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			pPiece->decor[x][y].icon = pPiece->bigDecor[x][y].icon = -1;
			if ( bBlock )  pPiece->decor[x][y]    = m_decor[area.left+x][area.top+y];
			if ( bBack )   pPiece->bigDecor[x][y] = m_bigDecor[area.left+x][area.top+y];
		}
	}
	for ( i=0 ; i<g_nbPlace && bObject ; i++ )
	{
		if ( m_moveObject[i].type == 0 || !IsInside(area, ObjectGetCel(m_moveObject[i].posStart)) )  continue;
		MoveObject* pObject = &pPiece->object[pPiece->nbObject++];
		*pObject = m_moveObject[i];
		pObject->posStart = pObject->posStart-origin;
		pObject->posEnd   = pObject->posEnd-origin;
		pObject->posCurrent = pObject->posStart;
		pObject->step  = STEP_STOPSTART;
		pObject->time  = 0;
		pObject->phase = 0;
	}
	for ( i=0 ; i<NBTEAM && bObject ; i++ )
	{
		if ( !BuildHasStart(i) || !IsInside(area, ObjectGetCel(m_blupiStartPos[i])) )  continue;
		pPiece->starts |= 1<<i;
		pPiece->startPos[i] = m_blupiStartPos[i]-origin;
		pPiece->startDir[i] = m_blupiStartDir[i];
	}
}

// The blocks at the edge of this area, and those next to them, take their look from each other again.

void CDecor::BuildEdges(RECT area)
{
	int		x, y;

	for ( x=area.left-1 ; x<=area.right ; x++ )
	{
		for ( y=area.top-1 ; y<=area.bottom ; y++ )
		{
			if ( x > area.left && x < area.right-1 && y > area.top && y < area.bottom-1 )  continue;
			AdaptMidBorder(POINT(x, y));
		}
	}
	BuildLightning(area);
}

// bEnds: also the moving objects that only have the end of their way there.

void CDecor::BuildErase(RECT area, BOOL bEnds)
{
	int		i, x, y;

	for ( x=max(area.left, 0) ; x<min(area.right, g_celX) ; x++ )
	{
		for ( y=max(area.top, 0) ; y<min(area.bottom, g_celY) ; y++ )
		{
			CellClear(&m_decor[x][y], 1);
			CellClear(&m_bigDecor[x][y], 1);
			DeleteStart(POINT(x, y));
		}
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == 0 )  continue;
		if ( IsInside(area, ObjectGetCel(m_moveObject[i].posStart)) || (bEnds && IsInside(area, ObjectGetCel(m_moveObject[i].posEnd))) )  m_moveObject[i].type = 0;
	}
	BuildEdges(area);
	m_liftEnd = -1;
}

// Only the objects go.

void CDecor::BuildClear(RECT area)
{
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != 0 && IsInside(area, ObjectGetCel(m_moveObject[i].posStart)) )  m_moveObject[i].type = 0;
	}
}

// Puts a piece into the level. The empty cells of the piece change nothing there, except with bAll. bStarts: the start places
// too. Returns FALSE if there is no room for all of its objects: then the level is only half changed.

BOOL CDecor::BuildPaste(const BuildPiece* pPiece, POINT cel, BOOL bAll, BOOL bStarts)
{
	POINT	origin = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY), at;
	int		i, x, y, icon, rank, way;

	for ( i=0 ; i<g_nbPlace && bAll ; i++ )
	{
		if ( m_moveObject[i].type == 0 )  continue;
		at = ObjectGetCel(m_moveObject[i].posStart);
		x = at.x-cel.x;
		y = at.y-cel.y;
		if ( x >= 0 && x < pPiece->dim.x && y >= 0 && y < pPiece->dim.y )  m_moveObject[i].type = 0;
	}
	for ( x=0 ; x<pPiece->dim.x ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			at = POINT(cel.x+x, cel.y+y);
			if ( !IsValidCel(at) )  continue;
			icon = pPiece->decor[x][y].icon;
			if ( icon != -1 || bAll )  m_decor[at.x][at.y] = pPiece->decor[x][y];
			if ( icon != -1 && BlockIsWall(at) )  BlockDelete(at);
			icon = pPiece->bigDecor[x][y].icon;
			if ( icon != -1 || bAll )  m_bigDecor[at.x][at.y] = pPiece->bigDecor[x][y];
		}
	}

	for ( i=0 ; i<pPiece->nbObject ; i++ )
	{
		at = ObjectGetCel(pPiece->object[i].posStart)+cel;
		if ( IsValidCel(at) && !BuildIsStack() )  MoveObjectDelete(at);
	}
	for ( i=0 ; i<pPiece->nbObject ; i++ )
	{
		at = ObjectGetCel(pPiece->object[i].posStart)+cel;
		if ( !IsValidCel(at) )  continue;
		rank = MoveObjectFree();
		if ( rank == -1 )  return FALSE;
		MoveObject* pObject = &m_moveObject[rank];
		*pObject = pPiece->object[i];
		way = ObjectGetWay(pObject);
		pObject->posStart = pObject->posStart+origin;
		pObject->posEnd   = pObject->posEnd+origin;
		at = POINT(max(-pObject->posStart.x, 0), max(-pObject->posStart.y, 0));	// a part of it would be outside
		pObject->posStart = pObject->posStart+at;
		pObject->posEnd   = pObject->posEnd+at;
		if ( pObject->posEnd.x < 0 )                  pObject->posEnd.x = 0;
		if ( pObject->posEnd.y < 0 )                  pObject->posEnd.y = 0;
		if ( pObject->posEnd.x >= g_celX*DIMOBJX )  pObject->posEnd.x = (g_celX-1)*DIMOBJX;
		if ( pObject->posEnd.y >= g_celY*DIMOBJY )  pObject->posEnd.y = (g_celY-1)*DIMOBJY;
		if ( ObjectGetWay(pObject) != way )  ObjectChangeWay(pObject, way);
		pObject->posCurrent = pObject->posStart;
	}

	for ( i=0 ; i<NBTEAM && bStarts ; i++ )
	{
		if ( !(pPiece->starts & 1<<i) )  continue;
		at = ObjectGetCel(pPiece->startPos[i])+cel;
		if ( !IsValidCel(at) )  continue;
		m_blupiStartPos[i] = pPiece->startPos[i]+origin;
		m_blupiStartPos[i] = POINT(max(m_blupiStartPos[i].x, 0), max(m_blupiStartPos[i].y, 0));
		m_blupiStartDir[i] = pPiece->startDir[i];
		if ( i == 0 )  continue;
		if ( !m_bBuildBattle )       m_startCoop  |= 1<<i;
		else if ( i >= MAXTEAM )     m_startTeams |= 1<<i;
	}
	SameStarts();

	for ( x=0 ; x<pPiece->dim.x && pPiece->bTurned ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			at = POINT(cel.x+x, cel.y+y);
			if ( pPiece->decor[x][y].icon != -1 || GetCell(at)->icon == -1 )  AdaptMidBorder(at);
		}
	}
	BuildEdges(RECT(cel.x, cel.y, cel.x+pPiece->dim.x, cel.y+pPiece->dim.y));
	AscenseurSynchro(0);
	m_liftEnd = -1;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Left and right change places

static const short table_swap[][2] =
{
	{ 15, 17 }, { 16, 18 }, { 74, 75 }, { 154, 155 }, { 87, 89 }, { 88, 90 }, { 108, 109 },
	{ 110, 114 }, { 111, 115 }, { 112, 116 }, { 113, 117 }, { 126, 129 }, { 127, 130 }, { 128, 131 },
	{ 196, 197 }, { 266, 267 }, { 287, 288 }, { 291, 292 }, { 293, 294 }, { 295, 296 }, { 306, 308 },
	{ ICON_ONEWAY+ONEWAY_RIGHT, ICON_ONEWAY+ONEWAY_LEFT }, { ICON_GRAVITYMORE, ICON_GRAVITYMORE+1 }, { ICON_SPRINGSIDE, ICON_SPRINGSIDE+1 },
	{ ICON_LIGHTNINGMORE, ICON_LIGHTNINGMORE+2 }, { ICON_LIGHTNINGMORE+1, ICON_LIGHTNINGMORE+3 },
};

#define ADAPTROWS		9		// of table_adapt_decor. In each one, the bit 4 of the place is for a neighbor at the right, 8 at the left
#define ADAPTFROMAGE	2

static int MirrorAdapted(const int* pTable, int rows, int icon)
{
	int		i, other;

	for ( i=0 ; i<rows*16 ; i++ )
	{
		if ( pTable[i] != icon )  continue;
		other = pTable[(i & ~12) | ((i & 4) ? 8 : 0) | ((i & 8) ? 4 : 0)];
		return (other == icon) ? -1 : other;
	}
	return -1;
}

static int MirrorIcon(int icon)
{
	int		i, base = icon, other;

	if ( icon == -1 )  return icon;
	for ( i=0 ; i<sizeof(table_swap)/sizeof(table_swap[0]) ; i++ )
	{
		if ( table_swap[i][0] == icon )  return table_swap[i][1];
		if ( table_swap[i][1] == icon )  return table_swap[i][0];
	}

	// Some of them have several pictures, see AdaptMidBorder.
	if ( icon == 156 )                       base = 35;
	if ( icon == 252 || icon == 253 )        base = 251;
	if ( icon == 255 )                       base = 254;
	if ( icon == 362 )                       base = 347;
	if ( icon == 363 )                       base = 348;
	if ( icon >= 342 && icon <= 346 )        base = 341;
	other = MirrorAdapted(table_adapt_decor, ADAPTROWS, base);
	if ( other == -1 )  other = MirrorAdapted(table_adapt_fromage, ADAPTFROMAGE, base);
	return (other == -1) ? icon : other;
}

void PieceMirror(BuildPiece* pPiece)
{
	static BuildPiece	old;
	POINT	dim = pPiece->dim;
	int		i, x, y, to, shift;

	old = *pPiece;
	for ( x=0 ; x<dim.x ; x++ )
	{
		for ( y=0 ; y<dim.y ; y++ )
		{
			pPiece->decor[dim.x-1-x][y]      = old.decor[x][y];
			pPiece->decor[dim.x-1-x][y].icon = MirrorIcon(old.decor[x][y].icon);
			CellClear(&pPiece->bigDecor[x][y], 1);
		}
	}
	for ( x=0 ; x<dim.x ; x++ )
	{
		for ( y=0 ; y<dim.y ; y++ )
		{
			if ( old.bigDecor[x][y].icon == -1 )  continue;
			to = dim.x-2-x;			// it has two cells
			if ( old.bigDecor[x][y].icon == BIGMARINE )  to = dim.x-1-x;
			pPiece->bigDecor[max(to, 0)][y] = old.bigDecor[x][y];
		}
	}
	for ( i=0 ; i<pPiece->nbObject ; i++ )
	{
		MoveObject* pObject = &pPiece->object[i];
		shift = ObjectGetRest(pObject->type).x;	// many are not at the edge of their cell
		pObject->posStart.x = (dim.x-1)*DIMOBJX - (pObject->posStart.x-shift) + shift;
		pObject->posEnd.x   = (dim.x-1)*DIMOBJX - (pObject->posEnd.x-shift) + shift;
		pObject->posCurrent = pObject->posStart;
		if ( pObject->type == TYPE_ASCENSEUR )  pObject->icon = MirrorIcon(pObject->icon);
		if ( pObject->type == TYPE_ASCENSEURs )        pObject->type = TYPE_ASCENSEURsi;
		else if ( pObject->type == TYPE_ASCENSEURsi )  pObject->type = TYPE_ASCENSEURs;
		if ( pObject->type == TYPE_BOMBELEFT )         pObject->type = TYPE_BOMBERIGHT;
		else if ( pObject->type == TYPE_BOMBERIGHT )   pObject->type = TYPE_BOMBELEFT;
		if ( pObject->type == TYPE_CANNON )            CannonMirror(pObject);
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( !(pPiece->starts & 1<<i) )  continue;
		pPiece->startPos[i].x = (dim.x-1)*DIMOBJX - (pPiece->startPos[i].x-2) + 2;	// 2: see CDecor::PlaceDecor10
		pPiece->startDir[i] = (pPiece->startDir[i] == DIR_LEFT) ? DIR_RIGHT : DIR_LEFT;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The pieces that the player keeps: data\piece001.blp...

#define PIECEMAGIC		0x43504253		// "SBPC"
#define PIECEVERSION	1

typedef struct
{
	DWORD	magic;
	short	version;
	short	dimX, dimY;
	short	nbObject;
}
PieceHeader;

static void GetPiecePath(int number, char* pPath)
{
	sprintf(pPath, "data\\piece%.3d.blp", number);
	AddUserPath(pPath);
}

// A file can be damaged, or come from somebody else: like in a level (CoopCheckLevel), nothing in it may lead the game out of
// its tables. Returns FALSE if it is no piece.

static BOOL CheckObject(MoveObject* pObject)
{
	if ( pObject->type <= 0 || pObject->type > TYPE_BOMBEPERSO8 || pObject->channel < 0 || pObject->channel > CHBLUPI7 || pObject->icon < 0 )  return FALSE;
	if ( pObject->type >= TYPE_BOMBEPERSO1 )  pObject->channel = GetPersoChannel(pObject->type);
	else if ( pObject->channel > CHMAX )  return FALSE;
	pObject->posCurrent    = pObject->posStart;
	pObject->stepAdvance   = max(pObject->stepAdvance, 1);
	pObject->stepRecede    = max(pObject->stepRecede, 1);
	pObject->timeStopStart = max(pObject->timeStopStart, 0);
	pObject->timeStopEnd   = max(pObject->timeStopEnd, 0);
	CustomCheck(pObject);
	pObject->step  = STEP_STOPSTART;
	pObject->time  = 0;
	pObject->phase = 0;
	return TRUE;
}

static BOOL CheckPos(POINT pos, POINT dim)
{
	return pos.x >= -DIMOBJX && pos.x < dim.x*DIMOBJX && pos.y >= -DIMOBJY && pos.y < dim.y*DIMOBJY;	// like in CoopCheckLevel
}

BOOL BuildCheckObject(MoveObject* pObject, POINT dim)
{
	return pObject->type != TYPE_BALLE && CheckPos(pObject->posStart, dim) && CheckPos(pObject->posEnd, dim) && CheckObject(pObject);
}

BOOL PieceCheck(BuildPiece* pPiece)
{
	POINT	cel;
	int		i, x, y, nb = 0;

	if ( pPiece->dim.x < 1 || pPiece->dim.x > MAXCELX || pPiece->dim.y < 1 || pPiece->dim.y > MAXCELY )  return FALSE;
	if ( pPiece->nbObject < 0 || pPiece->nbObject > MAXMOVEOBJECT )  return FALSE;

	for ( x=0 ; x<pPiece->dim.x ; x++ )
	{
		for ( y=0 ; y<pPiece->dim.y ; y++ )
		{
			if ( !BlockIsKnown(pPiece->decor[x][y].icon) )  pPiece->decor[x][y].icon = -1;
			if ( pPiece->bigDecor[x][y].icon < -1 || pPiece->bigDecor[x][y].icon >= MAXQUART )  pPiece->bigDecor[x][y].icon = -1;
			if ( pPiece->decor[x][y].icon == -1 )     CellClear(&pPiece->decor[x][y], 1);
			if ( pPiece->bigDecor[x][y].icon == -1 )  CellClear(&pPiece->bigDecor[x][y], 1);
		}
	}
	for ( i=0 ; i<pPiece->nbObject ; i++ )
	{
		MoveObject	object = pPiece->object[i];

		if ( !CheckObject(&object) )  continue;
		cel = ObjectGetCel(object.posStart);
		if ( cel.x < 0 || cel.x >= pPiece->dim.x || cel.y < 0 || cel.y >= pPiece->dim.y )  continue;
		object.posEnd.x = min(max(object.posEnd.x, -MAXCELX*DIMOBJX), MAXCELX*DIMOBJX);
		object.posEnd.y = min(max(object.posEnd.y, -MAXCELY*DIMOBJY), MAXCELY*DIMOBJY);
		pPiece->object[nb++] = object;
	}
	pPiece->nbObject = nb;
	pPiece->starts = 0;		// the start places only go to another place of the same level
	return TRUE;
}

// The colors come behind everything else (paint.h). Older versions don't look there.

static void PieceReadPaint(FILE* file, BuildPiece* pPiece)
{
	Grid<Cellule>*	pCells = (Grid<Cellule>*)malloc(2*sizeof(Grid<Cellule>));
	int		i, x, from = ftell(file), size;
	BYTE*	pPaint;

	if ( pCells == NULL )  return;
	fseek(file, 0, SEEK_END);
	size = min(ftell(file)-from, pPiece->dim.x*pPiece->dim.y*12+16);
	fseek(file, from, SEEK_SET);
	pPaint = (BYTE*)malloc(max(size, 1));
	for ( i=0 ; i<2 ; i++ )
	{
		pCells[i].SetDim(pPiece->dim.x, pPiece->dim.y);
		for ( x=0 ; x<pPiece->dim.x ; x++ )  memcpy(pCells[i][x], (i == 0) ? pPiece->decor[x] : pPiece->bigDecor[x], pPiece->dim.y*sizeof(Cellule));
	}
	if ( pPaint != NULL && size > 0 && fread(pPaint, size, 1, file) == 1 )  PaintRead(pPaint, size, pCells[0].cell, pCells[1].cell, pCells[0].GetNb());
	for ( i=0 ; i<2 ; i++ )
	{
		for ( x=0 ; x<pPiece->dim.x ; x++ )  memcpy((i == 0) ? pPiece->decor[x] : pPiece->bigDecor[x], pCells[i][x], pPiece->dim.y*sizeof(Cellule));
	}
	free(pPaint);
	free(pCells);
}

static BOOL PieceWritePaint(FILE* file, const BuildPiece* pPiece)
{
	Grid<Cellule>*	pCells = (Grid<Cellule>*)malloc(2*sizeof(Grid<Cellule>));
	int		i, x, size;
	BYTE*	pPaint;
	BOOL	bOK = FALSE;

	if ( pCells == NULL )  return FALSE;
	for ( i=0 ; i<2 ; i++ )
	{
		pCells[i].SetDim(pPiece->dim.x, pPiece->dim.y);
		for ( x=0 ; x<pPiece->dim.x ; x++ )  memcpy(pCells[i][x], (i == 0) ? pPiece->decor[x] : pPiece->bigDecor[x], pPiece->dim.y*sizeof(Cellule));
	}
	size   = PaintSize(pCells[0].cell, pCells[1].cell, pCells[0].GetNb());
	pPaint = (BYTE*)malloc(size+1);
	if ( pPaint != NULL && size > 0 )  PaintWrite(pPaint, pCells[0].cell, pCells[1].cell, pCells[0].GetNb());
	if ( pPaint != NULL )  bOK = (size == 0 || fwrite(pPaint, size, 1, file) == 1);
	free(pPaint);
	free(pCells);
	return bOK;
}

// What its Blupis say is at the end of the file, and its size behind it.

static void PieceReadNpc(FILE* file)
{
	int		size, all;
	BYTE*	pPart;

	fseek(file, -(int)sizeof(size), SEEK_END);
	all = ftell(file);
	if ( fread(&size, sizeof(size), 1, file) != 1 || size <= 0 || size > all-(int)sizeof(PieceHeader) || fseek(file, all-size, SEEK_SET) != 0 )  return;
	pPart = (BYTE*)malloc(size);
	if ( pPart != NULL && fread(pPart, size, 1, file) == 1 && NpcCheckPart(pPart, size) == size )  NpcReadPart(pPart, size);
	free(pPart);
}

static BOOL PieceWriteNpc(FILE* file, const BuildPiece* pPiece)
{
	int		size;
	BYTE*	pPart = NpcMakePart(pPiece->object, pPiece->nbObject, &size);
	BOOL	bOK;

	if ( pPart == NULL )  return TRUE;
	bOK = fwrite(pPart, size, 1, file) == 1 && fwrite(&size, sizeof(size), 1, file) == 1;
	free(pPart);
	return bOK;
}

// The tutorial keeps a piece too, but it isn't written to a file (buildtour.h).

static BuildPiece*	g_pTourPiece = NULL;

void PieceTour(int what)
{
	free(g_pTourPiece);
	g_pTourPiece = NULL;
}

BOOL PieceRead(int number, BuildPiece* pPiece)
{
	static FileCell	column[MAXCELY];
	PieceHeader	header;
	char		path[MAX_PATH];
	FILE*		file;
	int			x;
	BOOL		bOK = TRUE;

	ZeroMemory(pPiece, sizeof(*pPiece));
	if ( TourIsOn() )
	{
		if ( g_pTourPiece != NULL )  *pPiece = *g_pTourPiece;
		return g_pTourPiece != NULL;
	}
	GetPiecePath(number, path);
	file = fopen(path, "rb");
	if ( file == NULL )  return FALSE;

	if ( fread(&header, sizeof(header), 1, file) != 1 || header.magic != PIECEMAGIC || header.version != PIECEVERSION ||
		 header.dimX < 1 || header.dimX > MAXCELX || header.dimY < 1 || header.dimY > MAXCELY ||
		 header.nbObject < 0 || header.nbObject > MAXMOVEOBJECT )
	{
		fclose(file);
		return FALSE;
	}
	pPiece->dim = POINT(header.dimX, header.dimY);
	pPiece->nbObject = header.nbObject;
	for ( x=0 ; x<2*header.dimX && bOK ; x++ )
	{
		bOK = fread(column, sizeof(FileCell), header.dimY, file) == (size_t)header.dimY;
		if ( bOK )  CellRead((x < header.dimX) ? pPiece->decor[x] : pPiece->bigDecor[x-header.dimX], column, header.dimY);
	}
	if ( bOK )  bOK = fread(pPiece->object, sizeof(MoveObject), header.nbObject, file) == (size_t)header.nbObject;
	if ( bOK )  PieceReadPaint(file, pPiece);
	if ( bOK )  PieceReadNpc(file);
	fclose(file);
	return bOK && PieceCheck(pPiece);
}

BOOL PieceWrite(int number, const BuildPiece* pPiece)
{
	static FileCell	column[MAXCELY];
	PieceHeader	header = { PIECEMAGIC, PIECEVERSION, (short)pPiece->dim.x, (short)pPiece->dim.y, (short)pPiece->nbObject };
	char		path[MAX_PATH];
	FILE*		file;
	int			x;
	BOOL		bOK;

	if ( TourIsOn() )
	{
		if ( g_pTourPiece == NULL )  g_pTourPiece = (BuildPiece*)malloc(sizeof(BuildPiece));
		if ( g_pTourPiece == NULL )  return FALSE;
		*g_pTourPiece = *pPiece;
		return PieceCheck(g_pTourPiece);
	}
	GetPiecePath(number, path);
	file = fopen(path, "wb");
	if ( file == NULL )  return FALSE;

	bOK = fwrite(&header, sizeof(header), 1, file) == 1;
	for ( x=0 ; x<2*pPiece->dim.x && bOK ; x++ )
	{
		CellWrite(column, (x < pPiece->dim.x) ? pPiece->decor[x] : pPiece->bigDecor[x-pPiece->dim.x], pPiece->dim.y);
		bOK = fwrite(column, sizeof(FileCell), pPiece->dim.y, file) == (size_t)pPiece->dim.y;
	}
	if ( bOK )  bOK = fwrite(pPiece->object, sizeof(MoveObject), pPiece->nbObject, file) == (size_t)pPiece->nbObject;
	if ( bOK )  bOK = PieceWritePaint(file, pPiece);
	if ( bOK )  bOK = PieceWriteNpc(file, pPiece);
	if ( fclose(file) != 0 )  bOK = FALSE;
	if ( !bOK )  remove(path);
	return bOK;
}

BOOL PieceDelete(int number)
{
	char	path[MAX_PATH];

	if ( TourIsOn() )
	{
		PieceTour(TOUR_CLEAN);
		return TRUE;
	}
	GetPiecePath(number, path);
	return remove(path) == 0;
}

// Returns how many there are, and their numbers.

int PieceList(int* pList, int max)
{
	char	path[MAX_PATH];
	int		i, nb = 0;

	if ( TourIsOn() )
	{
		if ( g_pTourPiece != NULL && max > 0 )  pList[nb++] = 1;
		return nb;
	}
	for ( i=1 ; i<=MAXPIECE && nb<max ; i++ )
	{
		GetPiecePath(i, path);
		if ( _access(path, 0) == 0 )  pList[nb++] = i;
	}
	return nb;
}

/////////////////////////////////////////////////////////////////////////////
// The ways of what moves

BOOL IsMovingType(int type)
{
	return type == TYPE_ASCENSEUR || type == TYPE_ASCENSEURs || type == TYPE_ASCENSEURsi || type == TYPE_BOMBEMOVE || type == TYPE_BULLDOZER ||
		type == TYPE_POISSON || type == TYPE_OISEAU || type == TYPE_GUEPE || type == TYPE_CREATURE || type == TYPE_BLUPIHELICO || type == TYPE_BLUPITANK ||
		type == TYPE_SAWMOVE || NestIs(type);
}

// Finds the object that has one end of its way here.

int CDecor::BuildFindLift(POINT pos, BOOL* pbEnd)
{
	int		i, pass;
	POINT	place = GetPosView()+pos, at;

	for ( pass=0 ; pass<2 ; pass++ )
	{
		for ( i=g_nbPlace-1 ; i>=0 ; i-- )
		{
			if ( m_moveObject[i].type == 0 || !ObjectIsMoving(&m_moveObject[i]) )  continue;
			at = ((pass == 0) ? m_moveObject[i].posEnd : m_moveObject[i].posStart)-ObjectGetRest(m_moveObject[i].type);
			if ( place.x < at.x || place.x >= at.x+DIMOBJX || place.y < at.y || place.y >= at.y+DIMOBJY )  continue;
			*pbEnd = (pass == 0);
			return i;
		}
	}
	return -1;
}

BOOL CDecor::BuildIsMoving(int rank)
{
	return rank >= 0 && rank < g_nbPlace && IsMovingType(m_moveObject[rank].type);
}

/////////////////////////////////////////////////////////////////////////////
// The pictures of the editor

static POINT GetMiddle(POINT pos)
{
	return POINT(pos.x+DIMOBJX/2, pos.y+DIMOBJY/2);
}

// Where its way begins and ends, also while the mouse is moving something.

void CDecor::BuildGetEnds(int rank, POINT* pStart, POINT* pEnd)
{
	POINT	snap = BuildSnap(g_build.mouse, BuildGetGrid()), rest = ObjectGetRest(m_moveObject[rank].type), way;

	*pStart = m_moveObject[rank].posStart;
	*pEnd   = m_moveObject[rank].posEnd;
	if ( rank == m_liftEnd && m_posCelHili.x != -1 && snap.x != -1 )  *pEnd = snap+rest;
	if ( g_build.drag == DRAG_LIFT && rank == g_build.lift && snap.x != -1 )
	{
		if ( g_build.bEnd )  *pEnd   = snap+rest;
		else                 *pStart = snap+rest;
	}
	if ( g_build.drag == DRAG_OBJECT && g_build.bMoved && rank == BuildDragFind() )
	{
		way = BuildGetDragPos()-g_build.dragFrom;
		if ( g_build.part != PART_END )    *pStart = *pStart+way;
		if ( g_build.part != PART_START )  *pEnd   = *pEnd+way;
	}
	*pStart = *pStart-rest;
	*pEnd   = *pEnd-rest;
}

void CDecor::BuildDrawPaths(POINT posDecor)
{
	POINT	start, end;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == 0 || (!ObjectIsMoving(&m_moveObject[i]) && i != m_liftEnd) )  continue;
		BuildGetEnds(i, &start, &end);
		if ( start.x == end.x && start.y == end.y )  continue;
		m_pPixmap->DrawPath(GetMiddle(start-posDecor), GetMiddle(end-posDecor), COLORFRAME);
	}
}

RECT BuildGetRect(POINT cel)
{
	RECT	rect;
	int		step = max(g_build.step, 1), nbX, nbY;

	nbX = (abs(cel.x-g_build.from.x)+step/2)/step;
	nbY = (abs(cel.y-g_build.from.y)+step/2)/step;
	rect.left   = (cel.x < g_build.from.x) ? g_build.from.x-nbX*step : g_build.from.x;
	rect.top    = (cel.y < g_build.from.y) ? g_build.from.y-nbY*step : g_build.from.y;
	rect.right  = rect.left+(nbX+1)*step;
	rect.bottom = rect.top+(nbY+1)*step;
	return rect;
}

RECT BuildGetPlace(POINT cel)
{
	POINT	dim = (g_build.pPiece != NULL) ? g_build.pPiece->dim : POINT(1, 1);

	cel = cel-g_build.grip;
	return RECT(cel.x, cel.y, cel.x+dim.x, cel.y+dim.y);
}

RECT CDecor::BuildToScreen(RECT area)
{
	POINT	view = GetPosView();

	return RECT(area.left*DIMOBJX-view.x, area.top*DIMOBJY-view.y, area.right*DIMOBJX-view.x, area.bottom*DIMOBJY-view.y);
}

// How a block looks that is drawn by CDecor::Build in another way.

int GetShownIcon(int icon)
{
	if ( icon == CEL_LAVAFIRST )  return HasFirstGame() ? ICON_LAVAFIRST : 68;
	if ( icon == 410 )            return 404;
	return icon;
}

// Draws a piece: into the level, or as a small picture (see CPixmap::ThumbBegin).

void CDecor::BuildDrawPiece(const BuildPiece* pPiece, POINT origin, BOOL bThumb)
{
	RECT	clip = RECT(-DIMOBJX*2, -DIMOBJY*2, g_viewDim.x, g_viewDim.y);
	POINT	pos;
	int		i, x, y, icon, channel, pass, shape;
	DWORD	paint;

	for ( pass=0 ; pass<2 ; pass++ )
	{
		for ( x=0 ; x<pPiece->dim.x ; x++ )
		{
			for ( y=0 ; y<pPiece->dim.y ; y++ )
			{
				icon = (pass == 0) ? pPiece->bigDecor[x][y].icon : pPiece->decor[x][y].icon;
				if ( icon == -1 )  continue;
				pos = POINT(origin.x+x*DIMOBJX, origin.y+y*DIMOBJY);
				if ( !bThumb && (pos.x < clip.left || pos.x > clip.right || pos.y < clip.top || pos.y > clip.bottom) )  continue;
				channel = CHOBJECT;
				if ( pass == 0 )
				{
					pos.y += 2;
					if ( icon >= 66 && icon <= 68 )  pos.y -= 13;
					if ( icon >= 87 && icon <= 89 )  pos.y -= 2;
					if ( icon == BIGMARINE )  icon = table_marine[0];
					else                      channel = CHEXPLO;
				}
				else  icon = GetShownIcon(icon);
				paint = CellGetPaint((pass == 0) ? &pPiece->bigDecor[x][y] : &pPiece->decor[x][y]);
				shape = (pass == 1 && icon >= ICON_ICE && icon < ICON_ICE+NBICE) ? PieceGetShape(pPiece, x, y) : (pass == 1) ? TeleGetNeed(&pPiece->decor[x][y]) : 0;
				if ( bThumb )  m_pPixmap->ThumbIcon(channel, icon, pos, paint, shape);
				else           m_pPixmap->PaintIcon(channel, icon, pos, paint, shape);
			}
		}
	}
	for ( pass=MAXDEPTH ; pass>=0 ; pass-- )
	{
		for ( i=0 ; i<pPiece->nbObject ; i++ )
		{
			if ( CustomIsText(pPiece->object[i].type) || ObjectGetDepth(&pPiece->object[i]) != pass )  continue;
			pos = pPiece->object[i].posStart+origin;
			paint = ObjectGetPaint(&pPiece->object[i]);
			if ( bThumb )  m_pPixmap->ThumbIcon(ObjectGetChannel(&pPiece->object[i]), ObjectGetIcon(&pPiece->object[i]), pos, paint);
			else           m_pPixmap->PaintIcon(ObjectGetChannel(&pPiece->object[i]), ObjectGetIcon(&pPiece->object[i]), pos, paint);
		}
	}
	for ( i=NBTEAM-1 ; i>=0 ; i-- )
	{
		if ( !(pPiece->starts & 1<<i) )  continue;
		pos = pPiece->startPos[i]+origin;
		icon = (pPiece->startDir[i] == DIR_LEFT) ? 4 : 0;
		if ( bThumb )  m_pPixmap->ThumbIcon(GetBlupiChannel(i), icon, pos);
		else           m_pPixmap->QuickIcon(GetBlupiChannel(i), icon, pos);
	}
}

// Makes a small picture of a piece. Returns its size. A cell can be smaller than a pixel: then the picture is made larger first.

POINT CDecor::BuildThumb(int thumb, const BuildPiece* pPiece, double cell)
{
	int		full = (int)ceil(cell);
	POINT	dim = POINT(pPiece->dim.x*full, pPiece->dim.y*full);

	if ( !m_pPixmap->ThumbBegin(thumb, dim, full, COLORTHUMB) )  return POINT(0, 0);
	BuildDrawPiece(pPiece, POINT(0, 0), TRUE);
	if ( full == cell )  return dim;
	dim = POINT(max((int)(pPiece->dim.x*cell+0.5), 1), max((int)(pPiece->dim.y*cell+0.5), 1));
	return m_pPixmap->ThumbReduce(thumb, dim) ? dim : POINT(0, 0);
}

// What the mouse is doing. Returns FALSE if the cell under it is shown like in the original.

BOOL CDecor::BuildDraw()
{
	POINT	cel = ScreenPosToCelPos(g_build.mouse), pos;
	RECT	area;
	char	text[50];
	BOOL	bRect = (g_build.drag == DRAG_FILL || g_build.drag == DRAG_AREA);

	if ( (g_build.panel == PANEL_ALIGN || g_build.panel == PANEL_PICTURE) && g_build.bArea )  m_pPixmap->DrawFrame(BuildToScreen(g_build.area), COLORFRAME);
	if ( g_build.panel != PANEL_NONE )  return TRUE;
	if ( PlaceIsBox() )
	{
		PlaceDraw();
		return TRUE;
	}
	if ( g_build.drag == DRAG_LINE )
	{
		LineDraw(cel);
		return TRUE;
	}
	if ( cel.x == -1 && bRect )  bRect = FALSE;

	if ( bRect )
	{
		area = BuildGetRect(cel);
		m_pPixmap->DrawFrame(BuildToScreen(area), (g_build.tool == TOOL_PENCIL) ? (g_build.bErase ? RGB(255, 255, 255) : PencilGetColor()) : g_build.bErase ? COLORERASE : COLORFRAME);
		sprintf(text, "%d x %d", (int)(area.right-area.left), (int)(area.bottom-area.top));
		pos = ViewToTools(g_build.mouse)+POINT(20, -20);
		pos.x = min(max(pos.x, 4), GetToolsDim().x-GetTextWidth(text)-4);
		pos.y = min(max(pos.y, 4), GetToolsDim().y-DIMTEXTY-4);
		m_pPixmap->ToolsBegin();
		DrawText(m_pPixmap, pos, text, FONTWHITE);
		m_pPixmap->ToolsEnd();
		return TRUE;
	}
	if ( g_build.bArea )  m_pPixmap->DrawFrame(BuildToScreen(g_build.area), COLORFRAME);
	if ( g_build.drag == DRAG_VIEW )  return TRUE;
	if ( g_build.drag == DRAG_OBJECT )
	{
		BuildDrawDrag();
		return TRUE;
	}

	if ( (g_build.tool == TOOL_PASTE || g_build.drag == DRAG_MOVE) && g_build.pPiece != NULL && cel.x != -1 && m_posCelHili.x != -1 )
	{
		area = BuildGetPlace(cel);
		area = BuildToScreen(area);
		BuildDrawPiece(g_build.pPiece, POINT(area.left, area.top), FALSE);
		m_pPixmap->DrawFrame(area, COLORFRAME);
		return TRUE;
	}
	if ( PickIsColor() )  return TRUE;		// no frame: it is about a single place
	if ( g_build.tool == TOOL_PICK )
	{
		PickDraw();
		return TRUE;
	}
	if ( g_build.tool == TOOL_PENCIL )
	{
		PencilDraw();
		return TRUE;
	}
	if ( g_build.tool == TOOL_FILL )
	{
		FillDraw();
		return TRUE;
	}
	if ( g_build.tool == TOOL_PLACE )
	{
		PlaceDrawMouse();
		return TRUE;
	}
	if ( g_build.tool == TOOL_HERE && cel.x != -1 && m_posCelHili.x != -1 )
	{
		area = BuildToScreen(RECT(cel.x, cel.y, cel.x+1, cel.y+1));
		m_pPixmap->QuickIcon(CHBLUPI, 0, POINT(area.left+2, area.top+BLUPIOFFY));
		m_pPixmap->DrawFrame(area, COLORFRAME);
		return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// A test can begin where the player wants it

static BOOL		g_bTestHere = FALSE;
static POINT	g_testCel;

void CDecor::BuildTestAt(POINT cel)
{
	g_bTestHere = IsValidCel(cel);
	g_testCel = cel;
}

// PlayPrepare has made everything ready. If there is a block, Blupi begins as near as possible.

#define TESTFAR		6

void CDecor::BuildTestBegin()
{
	POINT	cel, pos, best = { -1, -1 };
	int		dx, dy, way, bestWay = 0;

	TraceBegin(GetLevelNumber());
	if ( !g_bTestHere )  return;
	g_bTestHere = FALSE;
	for ( dx=-TESTFAR ; dx<=TESTFAR ; dx++ )
	{
		for ( dy=-TESTFAR ; dy<=TESTFAR ; dy++ )
		{
			cel = POINT(g_testCel.x+dx, g_testCel.y+dy);
			if ( !IsValidCel(cel) )  continue;
			way = dx*dx+dy*dy;
			if ( best.x != -1 && way >= bestWay )  continue;
			pos = POINT(cel.x*DIMOBJX+2, cel.y*DIMOBJY+BLUPIOFFY);
			if ( !JoinIsPlace(pos, 0) )  continue;
			best    = pos;
			bestWay = way;
		}
	}
	if ( best.x == -1 )
	{
		ShowNote(TX_BUILDNOPLACE);
		return;
	}
	m_blupiPos = m_blupiValidPos = m_scrollPoint = best;
	m_blupiDir  = DIR_RIGHT;
	m_blupiIcon = 0;
}
