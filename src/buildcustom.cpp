// BuildCustom.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "buildbox.h"
#include "cannon.h"
#include "buildview.h"
#include "chest.h"
#include "chestdoor.h"
#include "electric.h"
#include "submarine.h"
#include "def.h"
#include "deccustom.h"
#include "event.h"
#include "hub.h"
#include "misc.h"
#include "npc.h"
#include "gravity.h"
#include "lightning.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "teleport.h"
#include "text.h"
#include "view.h"

// Not in the original: the last menu of the editor, with the items that neither of the two games has (custom.h).
//
// Some of them have something to choose: a color, a number of seconds, or a text. When the mouse stays on such an item, a
// box appears above it. It is there as long as the mouse is on the item or in the box. A number or a text is just typed.

static int	g_buildColor  = 0;
static int	g_buildIce    = 0;
static int	g_buildOneWay = ONEWAY_RIGHT;
static int	g_buildField  = 0;				// 1: it is off at the beginning
static BOOL	g_bBuildGhost = TRUE;
static int	g_buildGate   = 0;				// of a hub: next to a level, or to a world
static int	g_buildGravityWay   = 0;		// these three: the first one of their directions, see table_kind
static int	g_buildSpring       = 0;
static int	g_buildLightningWay = 0;
int		g_buildSlime   = 1;
int		g_buildKeyMore = 0;
int		g_buildChest   = 0;
int		g_buildTime  = TIMEDUSUAL;
DWORD64	g_buildNpc   = 0;				// what the next Blupi says. 0: he is a new one

/////////////////////////////////////////////////////////////////////////////
// The items in the level

// These begin and end with a click, like a lift.

BOOL CustomHasWay(int index)
{
	return index == CUSTOM_SAW || index == CUSTOM_NESTBIRD || index == CUSTOM_NESTWASP || index == CUSTOM_SLIMEMOVE || index == CUSTOM_ELECMOVE || index == CUSTOM_FISH;
}

// These are objects: the old ones in the same cell go.

BOOL CustomIsObjectItem(int index)
{
	return index == CUSTOM_AIR || index == CUSTOM_WALLBOMB || index == CUSTOM_TIMED || index == CUSTOM_HEAVY || index == CUSTOM_SIGN || index == CUSTOM_KEY ||
		index == CUSTOM_CANNON || index == CUSTOM_CHEST || index == CUSTOM_SLIMEBOMB || index == CUSTOM_ELECBOMB || index == CUSTOM_NPC || index == CUSTOM_SUBMARINE ||
		(index >= CUSTOM_HUBLEVEL && index <= CUSTOM_HUBBACK);
}

static int	g_buildOne = 0;			// for what has only one look

// The four directions, always clockwise. The second and the last one change places in a mirror.

static const short	table_gravity[4]   = { ICON_GRAVITY, ICON_GRAVITYMORE, ICON_GRAVITYMORE+2, ICON_GRAVITYMORE+1 };
static const short	table_spring[4]    = { 211, ICON_SPRINGSIDE, ICON_SPRINGDOWN, ICON_SPRINGSIDE+1 };
static const short	table_lightning[4] = { ICON_LIGHTNINGMAKER, ICON_LIGHTNINGMORE+2, ICON_LIGHTNINGMORE+4, ICON_LIGHTNINGMORE };	// down first

static const BlockKind	table_kind[] =
{
	{ CUSTOM_ENTER,			ICON_ENTER,			NBCUSTOMCOLOR,	&g_buildColor },
	{ CUSTOM_EXIT,			ICON_EXIT,			NBCUSTOMCOLOR,	&g_buildColor },
	{ CUSTOM_TEAMDOOR,		ICON_TEAMDOOR,		NBCUSTOMCOLOR,	&g_buildColor },
	{ CUSTOM_TEAMSWITCH,	ICON_TEAMSWITCH,	NBCUSTOMCOLOR,	&g_buildColor },
	{ CUSTOM_ICE,			ICON_ICE,			NBICE,			&g_buildIce },
	{ CUSTOM_ONEWAY,		ICON_ONEWAY,		NBONEWAY,		&g_buildOneWay },
	{ CUSTOM_KEYDOOR,		ICON_KEYDOOR,		NBKEYMORE,		&g_buildKeyMore },
	{ CUSTOM_FIELD,			ICON_FIELD,			2,				&g_buildField },
	{ CUSTOM_GRAVITY,		ICON_GRAVITY,		1,				&g_buildOne },		// the only one that version 1.73 has
	{ CUSTOM_GRAVITY,		-1,					4,				&g_buildGravityWay,		table_gravity },
	{ CUSTOM_SPRING,		-1,					4,				&g_buildSpring,			table_spring },
	{ CUSTOM_LIGHTNING,		-1,					4,				&g_buildLightningWay,	table_lightning },
	{ CUSTOM_HUBGATE,		ICON_HUBGATE,		2,				&g_buildGate },
};
#define NBKIND	(sizeof(table_kind)/sizeof(table_kind[0]))

int KindGetIcon(const BlockKind* pKind, int look)
{
	look = max(look, 0)%pKind->nb;
	return (pKind->pIcon != NULL) ? pKind->pIcon[look] : pKind->first+look;
}

int KindGetLook(const BlockKind* pKind, int icon)
{
	int		i;

	for ( i=0 ; i<pKind->nb ; i++ )
	{
		if ( KindGetIcon(pKind, i) == icon )  return i;
	}
	return -1;
}

// Together with somebody who has an older version, some of them aren't there.

static BOOL IsUsed(const BlockKind* pKind)
{
	if ( pKind->pIcon != NULL )       return TurnedCan();
	return pKind->pLast != &g_buildOne || !TurnedCan();
}

const BlockKind* KindFind(int icon)
{
	int		i;

	for ( i=0 ; i<NBKIND ; i++ )
	{
		if ( KindGetLook(&table_kind[i], icon) != -1 && IsUsed(&table_kind[i]) )  return &table_kind[i];
	}
	return NULL;
}

const BlockKind* KindGet(int index)
{
	int		i;

	for ( i=0 ; i<NBKIND ; i++ )
	{
		if ( index == table_kind[i].index && IsUsed(&table_kind[i]) )  return &table_kind[i];
	}
	return NULL;
}

#define FIRSTTEXT	17			// so many items have their texts from TX_CUSTOM1 on

int CustomGetText(int index)
{
	if ( index >= CUSTOM_SPRING )  return TX_SPRING+2*(index-CUSTOM_SPRING);
	if ( index == CUSTOM_NPC )    return TX_NPC;
	if ( index == CUSTOM_GRAVITY )  return TX_GRAVITY;
	if ( index > CUSTOM_GRAVITY )  return TX_HUBITEM1+2*(index-CUSTOM_HUBLEVEL);
	if ( index > CUSTOM_NPC )     return TX_FISHBITE+2*(index-CUSTOM_FISH);
	if ( index >= CUSTOM_CHEST )  return TX_CUSTOM23+2*(index-CUSTOM_CHEST);
	return (index < FIRSTTEXT) ? TX_CUSTOM1+2*index : TX_CUSTOM18+2*(index-FIRSTTEXT);
}

BOOL CustomIsName(int text)
{
	int		i;

	for ( i=0 ; i<NBCUSTOMITEM && CustomGetText(i) != text ; i++ );
	return i < NBCUSTOMITEM;
}

static BOOL IsIn(const MoveObject* pObject, POINT cel)
{
	POINT	at = ObjectGetCel(pObject->posStart);

	return pObject->type != 0 && at.x == cel.x && at.y == cel.y;
}

int CDecor::CustomFind(POINT cel, int type)
{
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == type && IsIn(&m_moveObject[i], cel) )  return i;
	}
	return -1;
}

// What has slime here, or goes away from here and has it

int CDecor::SlimeFind(POINT cel)
{
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_BALLE && SlimeHas(m_moveObject[i].type) && ObjectGetKind(&m_moveObject[i]) == 0 && IsIn(&m_moveObject[i], cel) )  return i;
	}
	return -1;
}

int CDecor::CustomPlace(POINT cel, int type, int icon)
{
	MoveObject*	pObject;
	int			rank;

	MoveObjectDelete(cel);
	rank = MoveObjectFree();
	if ( rank == -1 )  return -1;
	pObject = &m_moveObject[rank];
	pObject->type          = type;
	pObject->stepAdvance   = 1;
	pObject->stepRecede    = 1;
	pObject->timeStopStart = 0;
	pObject->timeStopEnd   = 0;
	pObject->posStart      = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);
	pObject->posEnd        = pObject->posStart;
	pObject->posCurrent    = pObject->posStart;
	pObject->step          = STEP_STOPSTART;
	pObject->time          = 0;
	pObject->phase         = 0;
	pObject->channel       = CHOBJECT;
	pObject->icon          = icon;
	return rank;
}

// A block that stops Blupi. One that nobody touches doesn't: while the level is played, it is only a picture (see paint.h).

BOOL CDecor::BlockIsWall(POINT cel)
{
	const Cellule*	pCell;

	if ( !IsValidCel(cel) )  return FALSE;
	pCell = &m_decor[cel.x][cel.y];
	return pCell->icon != -1 && !IsPassIcon(pCell->icon) && !(CellGetPaint(pCell) & PAINT_GHOST);
}

// Is there a surface, if there is water in this cell?

BOOL CDecor::WaterHasSurface(POINT cel)
{
	POINT	above = POINT(cel.x, cel.y-1);

	if ( cel.y <= 0 )  return FALSE;
	if ( CellGetPaint(&m_decor[above.x][above.y]) & PAINT_GHOST )  return TRUE;
	return !WaterIs(m_decor[above.x][above.y].icon) && !BlockIsWall(above);
}

// The surface is where nothing or something else is above it. A click on the same water changes that.

void CDecor::PlaceWater(POINT cel, int color, BOOL bMix)
{
	short*	pIcon = &m_decor[cel.x][cel.y].icon;
	int		icon = ICON_WATER + 2*color;

	if ( WaterGetColor(*pIcon) == color )
	{
		if ( bMix )  *pIcon = icon + !WaterIsSurf(*pIcon);
		return;
	}
	*pIcon = icon + WaterHasSurface(cel);
	if ( cel.y+1 < g_celY && WaterGetColor(m_decor[cel.x][cel.y+1].icon) != -1 && WaterIsSurf(m_decor[cel.x][cel.y+1].icon) )
	{
		m_decor[cel.x][cel.y+1].icon --;
	}
}

// The first click is where it begins, the second one where its way ends. A nest without the second one also has a way.

#define NESTWAY		4		// cells

void CDecor::PlaceWay(POINT cel, int index)
{
	static const int	speed[3][3] = { { 10, 0, 0 }, { 8, 8, 8 }, { 6, 0, 4 } };	// like TYPE_BOMBEMOVE, TYPE_OISEAU and TYPE_GUEPE
	static const int	fish[3] = { 15, 47, 47 };		// like in PlaceDecor6
	BOOL		bFish = (index == CUSTOM_FISH);
	int			kind = (index == CUSTOM_SLIMEMOVE) ? BOMB_SLIME : (index == CUSTOM_ELECMOVE) ? BOMB_ELECTRIC : bFish ? OBJECT_OTHER : 0;
	const int*	pSpeed = bFish ? fish : speed[(kind != 0) ? 0 : index-CUSTOM_SAW];
	MoveObject*	pObject;
	int			type = bFish ? TYPE_POISSON : (kind != 0) ? TYPE_BOMBEMOVE : (index == CUSTOM_SAW) ? TYPE_SAWMOVE : (index == CUSTOM_NESTBIRD) ? TYPE_NESTBIRD : TYPE_NESTWASP;
	int			rank = m_liftEnd, old, way, time = g_buildTime;
	POINT		pos = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);

	m_liftEnd = -1;
	if ( rank != -1 && m_moveObject[rank].type == type && ObjectGetKind(&m_moveObject[rank]) == kind )
	{
		pObject = &m_moveObject[rank];
		if ( pObject->posStart.x == pos.x && pObject->posStart.y == pos.y )  return;
	}
	else
	{
		old = CustomFind(cel, type);
		if ( old != -1 )  time = m_moveObject[old].timeStopEnd;
		rank = CustomPlace(cel, type, (index == CUSTOM_SAW) ? ICON_SAWMOVE : (index == CUSTOM_NESTBIRD) ? ICON_NESTBIRD : ICON_NESTWASP);
		if ( rank == -1 )  return;
		m_liftEnd = rank;
		pObject = &m_moveObject[rank];
		if ( kind != 0 )
		{
			pObject->channel = CHELEMENT;
			pObject->icon    = bFish ? FISHFIRST+1 : 69;
			ObjectSetRaw(pObject, kind);
		}
		if ( bFish )
		{
			pObject->timeStopStart = fish[1];
			pObject->timeStopEnd   = fish[2];
		}
		if ( NestIs(type) )
		{
			pObject->timeStopEnd = time;
			pos.x += (cel.x+NESTWAY < g_celX) ? NESTWAY*DIMOBJX : -NESTWAY*DIMOBJX;
		}
	}
	pObject->posEnd = pos;
	way = max(abs(pos.x-pObject->posStart.x), abs(pos.y-pObject->posStart.y))/DIMOBJX;
	pObject->stepAdvance = pObject->stepRecede = pSpeed[0]*max(way, 1);
	AscenseurSynchro(rank);
}

void GhostBegin(BOOL bGhost)
{
	g_bBuildGhost = bGhost;
}

void CDecor::PlaceDecor11(POINT cel, int index, int fwKeys, BOOL bMix)
{
	short*	pIcon;
	const BlockKind*	pKind = KindGet(index);
	Cellule*	pCell;
	int		rank, i;
	BOOL	bRight, bKeep = (g_bBuildKeep && bMix);

	if ( !IsValidCel(cel) )  return;
	if ( CustomHasWay(index) )
	{
		if ( bMix )  PlaceWay(cel, index);
		return;
	}
	m_liftEnd = -1;
	pIcon = &m_decor[cel.x][cel.y].icon;
	if ( bKeep )  bMix = FALSE;		// like all others while the button is pressed

	if ( index == CUSTOM_GHOST )	// a click on it: the other way round
	{
		pCell = &m_decor[cel.x][cel.y];
		if ( bMix || bKeep )  g_bBuildGhost = bKeep || !(CellGetPaint(pCell) & PAINT_GHOST);
		if ( pCell->icon != -1 )  CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_GHOST) | (g_bBuildGhost ? PAINT_GHOST : 0));
		if ( BlockIsWall(cel) )  BlockDelete(cel);		// it was in there, and nobody could get it now
		return;
	}

	if ( index < CUSTOM_WATER+NBWATER )  PlaceWater(cel, index-CUSTOM_WATER, bMix);

	if ( pKind != NULL )			// a click on it: the next one
	{
		if ( bMix && KindGetLook(pKind, *pIcon) != -1 )  *pKind->pLast = (KindGetLook(pKind, *pIcon)+1)%pKind->nb;
		*pIcon = KindGetIcon(pKind, *pKind->pLast);
		if ( index == CUSTOM_FIELD )  FieldAdapt(cel);
	}

	if ( index == CUSTOM_KEY )
	{
		for ( i=0, rank=-1 ; i<NBKEYMORE && rank == -1 ; i++ )  rank = CustomFind(cel, TYPE_CLE4+i);
		if ( rank == -1 || bMix || bKeep )
		{
			if ( rank != -1 && !bKeep )  g_buildKeyMore = (m_moveObject[rank].type-TYPE_CLE4+1)%NBKEYMORE;
			rank = CustomPlace(cel, TYPE_CLE4+g_buildKeyMore, ICON_KEYMORE+g_buildKeyMore*7+3);
			if ( rank != -1 )
			{
				m_moveObject[rank].posStart  = m_moveObject[rank].posStart+ObjectGetRest(TYPE_CLE4);
				m_moveObject[rank].posEnd    = m_moveObject[rank].posStart;
				m_moveObject[rank].posCurrent = m_moveObject[rank].posStart;
			}
		}
	}

	if ( index == CUSTOM_AIR && CustomFind(cel, TYPE_AIR) == -1 )  CustomPlace(cel, TYPE_AIR, ICON_AIR);

	if ( index == CUSTOM_WALLBOMB )		// a click on it: the other side
	{
		bRight = BlockIsWall(POINT(cel.x+1, cel.y)) && !BlockIsWall(POINT(cel.x-1, cel.y));
		if ( CustomFind(cel, TYPE_BOMBELEFT) == -1 && CustomFind(cel, TYPE_BOMBERIGHT) == -1 )  bMix = TRUE;
		else if ( bMix )  bRight = CustomFind(cel, TYPE_BOMBELEFT) != -1;
		if ( bMix )  CustomPlace(cel, bRight ? TYPE_BOMBERIGHT : TYPE_BOMBELEFT, ICON_WALLBOMB + (bRight ? 9 : 0));
	}

	if ( index == CUSTOM_TIMED && CustomFind(cel, TYPE_TIMED) == -1 )
	{
		rank = CustomPlace(cel, TYPE_TIMED, ICON_TIMED);
		if ( rank != -1 )  m_moveObject[rank].timeStopEnd = g_buildTime;
	}

	if ( index == CUSTOM_HEAVY )
	{
		rank = CustomFind(cel, TYPE_CAISSE);
		if ( rank == -1 || m_moveObject[rank].icon != ICON_HEAVY )  CustomPlace(cel, TYPE_CAISSE, ICON_HEAVY);
	}

	if ( index == CUSTOM_SIGN && CustomFind(cel, TYPE_SIGN) == -1 )  CustomPlace(cel, TYPE_SIGN, ICON_SIGN);

	if ( index == CUSTOM_NPC && CustomFind(cel, TYPE_NPC) == -1 )
	{
		rank = CustomPlace(cel, TYPE_NPC, 0);
		if ( rank != -1 )
		{
			m_moveObject[rank].channel = CHBLUPI;
			ObjectMoveTo(rank, m_moveObject[rank].posStart+ObjectGetRest(TYPE_NPC));
			NpcSetKey(&m_moveObject[rank], (g_buildNpc != 0) ? g_buildNpc : NpcGetFirst());
		}
	}

	if ( index >= CUSTOM_HUBLEVEL && index <= CUSTOM_HUBBACK )  HubPlace(cel, index);

	if ( index == CUSTOM_CANNON )		// a click on it turns it
	{
		rank = CustomFind(cel, TYPE_CANNON);
		if ( rank == -1 )
		{
			rank = CustomPlace(cel, TYPE_CANNON, ICON_CANNON);
			if ( rank != -1 )  CannonSetKey(&m_moveObject[rank], g_buildCannon);
		}
		else if ( bMix )  g_buildCannonWay = (CannonGet(&m_moveObject[rank], CANNON_WAY)/CANNONCLICK+1)*CANNONCLICK%NBCANNON;
		if ( rank != -1 )  CannonSet(&m_moveObject[rank], CANNON_WAY, g_buildCannonWay);
	}

	if ( index == CUSTOM_SUBMARINE )
	{
		rank = CustomFind(cel, TYPE_HELICO);
		if ( rank == -1 || !SubIs(&m_moveObject[rank]) )
		{
			rank = CustomPlace(cel, TYPE_HELICO, 68);
			if ( rank != -1 )
			{
				m_moveObject[rank].channel = CHELEMENT;
				ObjectMoveTo(rank, m_moveObject[rank].posStart+ObjectGetRest(TYPE_HELICO));
				ObjectSetRaw(&m_moveObject[rank], OBJECT_OTHER);
			}
		}
	}

	if ( index == CUSTOM_SLIMEBOMB || index == CUSTOM_ELECBOMB )  PlaceBomb(cel, (index == CUSTOM_SLIMEBOMB) ? BOMB_SLIME : BOMB_ELECTRIC, bMix);

	if ( index == CUSTOM_CHEST )		// one that is there becomes one of them
	{
		rank = CustomFind(cel, TYPE_TRESOR);
		if ( rank == -1 )
		{
			PlaceDecor7(cel, 0, fwKeys, bMix);
			rank = CustomFind(cel, TYPE_TRESOR);
		}
		if ( rank != -1 )  ChestSetGroup(&m_moveObject[rank], g_buildChest+1);
	}

	if ( index == CUSTOM_SLIME )
	{
		rank = SlimeFind(cel);
		if ( rank == -1 )
		{
			PlaceDecor7(cel, 5, fwKeys, bMix);
			rank = SlimeFind(cel);
		}
		else if ( bMix && SlimeGet(&m_moveObject[rank]) == g_buildSlime )  g_buildSlime = (g_buildSlime+1)%NBSLIME;
		if ( rank != -1 )  SlimeSet(&m_moveObject[rank], g_buildSlime);
	}

	AdaptBorder(cel);
}

/////////////////////////////////////////////////////////////////////////////
// What can be chosen for an item: a color, numbers, or a text

// A new Blupi of the editor waves, and says hello.

#define EMOTE_WAVE	1

DWORD64 NpcGetFirst()
{
	static Npc	npc;

	NpcNew(&npc);
	npc.come = EMOTE_WAVE;
	LoadString(TX_NPCHELLO, npc.box[0].text, NPCTEXT+1);
	return NpcKeep(&npc);
}

#define STEPSECOND	20			// steps
#define TALKDIM		25			// the button for what a Blupi says
#define HUBDIM		19			// the name of the level behind a door
#define SHOOTWAIT	21			// an enemy that waits for so many steps shoots, see CDecor::MoveObjectStepIcon

int CDecor::BoxFind(const BoxItem* pItem)
{
	int		i = PlaceGetRank(pItem);

	if ( i != -1 )  return i;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == pItem->type && m_moveObject[i].posStart.x == pItem->pos.x && m_moveObject[i].posStart.y == pItem->pos.y )  return i;
	}
	return -1;
}

// The three new keys: their color is their type.

static BOOL IsKeyMore(int type)
{
	return type >= TYPE_CLE4 && type <= TYPE_CLE6;
}

// The way back has nothing to choose.

static BOOL IsHubBox(const MoveObject* pObject)
{
	HubDoor	door;

	if ( pObject->type != TYPE_HUBDOOR )  return FALSE;
	HubGetDoor(pObject, &door);
	return !door.bBack;
}

// How often does it shoot?

static BOOL HasFire(const MoveObject* pObject)
{
	return FireHas(pObject->type) && ObjectGetKind(pObject) == 0 && TurnedCan();
}

static BOOL HasTimes(const MoveObject* pObject)
{
	return pObject->type == TYPE_TIMED || NestIs(pObject->type) || (ObjectIsMoving(pObject) && ObjectGetWay(pObject) != 0);
}

// bSlime: the player is about to choose the color of the slime. pAnchor: where the box should be. What moves can be somewhere
// else already when it opens.

BOOL CDecor::BoxGetAt(POINT pos, BOOL bSlime, BOOL bPaint, BoxItem* pItem, POINT* pAnchor)
{
	POINT		view = GetPosView(), cel;
	MoveObject*	pObject;
	int			rank, part;

	if ( !ViewHasPos(pos) )  return FALSE;
	ZeroMemory(pItem, sizeof(*pItem));
	cel = POINT((view.x+pos.x)/DIMOBJX, (view.y+pos.y)/DIMOBJY);
	rank = BuildFindAt(pos, &part);
	if ( rank != -1 )
	{
		pObject = &m_moveObject[rank];
		pItem->type = pObject->type;
		pItem->pos  = pObject->posStart;
		*pAnchor = ((part == PART_END) ? pObject->posEnd : (part == PART_START) ? pObject->posStart : pObject->posCurrent)-ObjectGetRest(pObject->type);
		if ( pObject->type == TYPE_SIGN )  pItem->kind = BOX_TEXT;
		else if ( IsKeyMore(pObject->type) || pObject->type == TYPE_NPC || IsHubBox(pObject) || HasTimes(pObject) || ChestGetGroup(pObject) != 0 || (SlimeHas(pObject->type) && ObjectGetKind(pObject) == 0 && (bSlime || SlimeGet(pObject) != 0 || BodyHas(pObject->type))) )  pItem->kind = BOX_OBJECT;
		if ( pItem->kind != BOX_NONE )  return TRUE;
		pItem->kind = BOX_OBJECT;
		if ( bPaint && BoxHasPaint(pItem) )  return TRUE;
	}
	return BoxGetBlockAt(cel, bPaint, pItem, pAnchor);
}

// Can this block need chests? What nobody touches is only a picture.

static BOOL HasNeed(const Cellule* pCell)
{
	return TeleHasNeed(pCell->icon) && !(CellGetPaint(pCell) & PAINT_GHOST) && BodyCan();
}

// The block in this cell

BOOL CDecor::BoxGetBlockAt(POINT cel, BOOL bPaint, BoxItem* pItem, POINT* pAnchor)
{
	BOOL	bBlock;
	int		i;

	if ( !IsValidCel(cel) )  return FALSE;
	bBlock = (m_decor[cel.x][cel.y].icon != -1);
	ZeroMemory(pItem, sizeof(*pItem));
	*pAnchor = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);
	pItem->kind = BOX_BLOCK;
	pItem->cel  = cel;
	if ( LayerIsClosed(LAYER_BLOCKS) )  bBlock = FALSE;
	else if ( KindFind(m_decor[cel.x][cel.y].icon) != NULL || ChestDoorGet(m_decor[cel.x][cel.y].icon) != 0 || (LightningIsMaker(m_decor[cel.x][cel.y].icon) && BodyCan()) || HasNeed(&m_decor[cel.x][cel.y]) || (bPaint && BoxHasPaint(pItem)) )  return TRUE;
	pItem->bBig = TRUE;
	for ( i=0 ; i<4 && bPaint && !bBlock && !LayerIsClosed(LAYER_BACK) ; i++ )		// most of these pictures are larger than a cell
	{
		pItem->cel = POINT(cel.x-i%2, cel.y-i/2);
		if ( IsValidCel(pItem->cel) && BoxHasPaint(pItem) && (i == 0 || PaintGetChannel(TRUE, BoxGetCell(pItem)->icon) == CHEXPLO) )  return TRUE;
	}
	pItem->kind = BOX_NONE;
	return FALSE;
}

static BOOL IsSameItem(const BoxItem* pA, const BoxItem* pB)
{
	return memcmp(pA, pB, sizeof(BoxItem)) == 0;
}

// Which numbers does it have? Returns how many.

int CDecor::BoxGetRows(const BoxItem* pItem, int* pRow)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1, nb = 0;
	BOOL	bNest, bFar;
	const MoveObject*	pObject;

	if ( PlaceIsBox() )  return PlaceGetRows(pItem, pRow);

	if ( pItem->kind == BOX_BLOCK && !pItem->bBig && ChestDoorGet(m_decor[pItem->cel.x][pItem->cel.y].icon) != 0 )  pRow[nb++] = ROW_DOOR;
	if ( pItem->kind == BOX_BLOCK && !pItem->bBig && LightningIsMaker(m_decor[pItem->cel.x][pItem->cel.y].icon) && BodyCan() )  pRow[nb++] = ROW_LENGTH;
	if ( pItem->kind == BOX_BLOCK && !pItem->bBig && GravityIsMachine(m_decor[pItem->cel.x][pItem->cel.y].icon) )  pRow[nb++] = ROW_LENGTH;
	if ( pItem->kind == BOX_BLOCK && !pItem->bBig && HasNeed(&m_decor[pItem->cel.x][pItem->cel.y]) )  pRow[nb++] = ROW_NEED;
	if ( rank == -1 )  return nb;
	if ( ChestGetGroup(&m_moveObject[rank]) != 0 )  pRow[nb++] = ROW_CHEST;
	if ( pItem->type == TYPE_NPC )  pRow[nb++] = ROW_SIZE;
	if ( IsHubBox(&m_moveObject[rank]) )
	{
		pRow[nb++] = ROW_HUBNUMBER;
		pRow[nb++] = ROW_HUBLEVEL;
		pRow[nb++] = ROW_HUBFREE;
	}
	pObject = &m_moveObject[rank];
	if ( pItem->type == TYPE_CANNON )
	{
		pRow[nb++] = ROW_CANNONWAY;
		pRow[nb++] = ROW_CANNONAIM;
		bFar = (CannonGet(pObject, CANNON_AIM) && FarCan());	// always as many rows: so the box stays where it is
		if ( bFar )   pRow[nb++] = ROW_CANNONFAR;
		pRow[nb++] = ROW_CANNONTURN;
		if ( !bFar )  pRow[nb++] = ROW_CANNONEVERY;
		pRow[nb++] = ROW_CANNONRATE;
		pRow[nb++] = ROW_CANNONFIRST;
		return nb;
	}
	bNest = NestIs(pItem->type);
	if ( HasTimes(pObject) && (bNest || pItem->type == TYPE_TIMED) )  pRow[nb++] = ROW_TIME;
	if ( HasTimes(pObject) && pItem->type != TYPE_TIMED && ObjectGetWay(pObject) != 0 )
	{
		if ( !bNest )  pRow[nb++] = ROW_WAITSTART;
		pRow[nb++] = ROW_GO;
		if ( !bNest )  pRow[nb++] = ROW_WAITEND;
		pRow[nb++] = ROW_BACK;
	}
	if ( HasFire(pObject) )  pRow[nb++] = ROW_FIRE;
	return nb;
}

// How long is it, in steps, until it is at the same place again and goes the same way? 0 if it doesn't go anywhere. For a nest:
// how long each one that comes out is on its way.

int CDecor::BoxGetCycle(const BoxItem* pItem)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1;

	if ( rank == -1 || !HasTimes(&m_moveObject[rank]) || pItem->type == TYPE_TIMED || ObjectGetWay(&m_moveObject[rank]) == 0 )  return 0;
	return ObjectGetCycle(&m_moveObject[rank]);
}

BOOL CDecor::BoxHasSlime(const BoxItem* pItem, BOOL bSlime)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1;

	return rank != -1 && SlimeHas(pItem->type) && ObjectGetKind(&m_moveObject[rank]) == 0 && (bSlime || SlimeGet(&m_moveObject[rank]) != 0 || BodyHas(pItem->type));
}

// Is it still there, with something to choose that isn't only its color?

static BOOL IsBox(CDecor* pDecor, const BoxItem* pItem, BOOL bSlime)
{
	int		row[MAXROW];

	if ( pItem->kind == BOX_NONE )    return FALSE;
	if ( PlaceIsBox() )               return pDecor->BoxFind(pItem) != -1;
	if ( pItem->kind == BOX_BLOCK )   return !pItem->bBig && (pDecor->BoxGetValue(pItem, ROW_COLOR) != -1 || pDecor->BoxGetRows(pItem, row) != 0);
	if ( IsKeyMore(pItem->type) )     return pDecor->BoxFind(pItem) != -1;
	if ( pItem->kind == BOX_TEXT )    return pDecor->BoxFind(pItem) != -1;
	return pDecor->BoxGetRows(pItem, row) != 0 || pDecor->BoxHasSlime(pItem, bSlime);
}

// CANNON_... , or -1

static int CannonFromRow(int row)
{
	switch ( row )
	{
		case ROW_CANNONWAY:		return CANNON_WAY;
		case ROW_CANNONAIM:		return CANNON_AIM;
		case ROW_CANNONFAR:		return CANNON_FAR;
		case ROW_CANNONTURN:	return CANNON_TURN;
		case ROW_CANNONEVERY:	return CANNON_EVERY;
		case ROW_CANNONRATE:	return CANNON_RATE;
		case ROW_CANNONFIRST:	return CANNON_FIRST;
	}
	return -1;
}

// Some of its numbers don't count if it aims, or if it doesn't turn.

static BOOL RowIsOff(CDecor* pDecor, int row)
{
	if ( row != ROW_CANNONTURN && row != ROW_CANNONEVERY )  return FALSE;
	return pDecor->BoxGetValue(&g_box.item, ROW_CANNONAIM) != 0 || (row == ROW_CANNONEVERY && pDecor->BoxGetValue(&g_box.item, ROW_CANNONTURN) == 0);
}

static int GetMost(const BoxItem* pItem, int row)
{
	if ( row == ROW_TIME )       return TIMEDMAX;
	if ( row == ROW_CHEST )      return MAXCHESTGROUP;
	if ( row == ROW_DOOR )       return MAXCHESTDOOR;
	if ( row == ROW_LENGTH )     return LIGHTNINGMOST;
	if ( row == ROW_NEED )       return TELEMOST;
	if ( row == ROW_SIZE )       return NPCSIZEMAX;
	if ( row == ROW_HUBNUMBER )  return HUBNUMBERMOST;
	if ( row == ROW_HUBLEVEL )   return NBCUSTOM;
	if ( row == ROW_HUBFREE )    return 1;
	if ( row >= ROW_RED )        return 255;
	if ( row == ROW_FIRE )       return FIREMOST;
	if ( CannonFromRow(row) != -1 )  return CannonGetMost(CannonFromRow(row));
	if ( NestIs(pItem->type) )   return NESTSTEPMAX;
	if ( row == ROW_WAITEND && SlimeHas(pItem->type) )  return 999;		// the color is above it, see SlimeSet
	return STEPMAX;
}

static int GetLeast(int row)
{
	if ( row == ROW_SIZE )  return NPCSIZEMIN;
	if ( row == ROW_FIRE )  return 0;
	if ( CannonFromRow(row) != -1 )  return CannonGetLeast(CannonFromRow(row));
	return (row == ROW_WAITSTART || row == ROW_WAITEND || row == ROW_NEED || row == ROW_HUBLEVEL || row == ROW_HUBFREE || row >= ROW_RED) ? 0 : 1;
}

// Seconds for ROW_TIME, otherwise steps

int CDecor::BoxGetValue(const BoxItem* pItem, int row)
{
	const MoveObject*	pObject;
	const BlockKind*	pKind;
	int					rank, value;

	if ( row >= ROW_RED )     return ColorGetPart(row);
	if ( row == ROW_RANGE )   return PencilGetRange();
	if ( PlaceIsRow(row) )    return PlaceGetValue(pItem, row);
	if ( pItem->kind == BOX_BLOCK && row == ROW_DOOR )
	{
		value = ChestDoorGet(m_decor[pItem->cel.x][pItem->cel.y].icon);
		return (value == 0) ? -1 : value;
	}
	if ( pItem->kind == BOX_BLOCK && row == ROW_LENGTH && GravityIsMachine(m_decor[pItem->cel.x][pItem->cel.y].icon) )  return GravityGetLength(pItem->cel);
	if ( pItem->kind == BOX_BLOCK && row == ROW_LENGTH )  return LightningIsMaker(m_decor[pItem->cel.x][pItem->cel.y].icon) ? LightningGetLength(pItem->cel) : -1;
	if ( pItem->kind == BOX_BLOCK && row == ROW_NEED )    return TeleHasNeed(m_decor[pItem->cel.x][pItem->cel.y].icon) ? TeleGetNeed(&m_decor[pItem->cel.x][pItem->cel.y]) : -1;
	if ( pItem->kind == BOX_BLOCK )
	{
		pKind = KindFind(m_decor[pItem->cel.x][pItem->cel.y].icon);
		return (pKind == NULL || pKind->nb == 1) ? -1 : KindGetLook(pKind, m_decor[pItem->cel.x][pItem->cel.y].icon);
	}
	rank = BoxFind(pItem);
	if ( rank == -1 )  return 0;
	pObject = &m_moveObject[rank];
	if ( CannonFromRow(row) != -1 )  return CannonGet(pObject, CannonFromRow(row));
	switch ( row )
	{
		case ROW_FIRE:		return FireGet(pObject);
		case ROW_TIME:		return pObject->timeStopEnd;
		case ROW_WAITSTART:	return pObject->timeStopStart;
		case ROW_GO:		return pObject->stepAdvance;
		case ROW_WAITEND:	return SlimeGetStop(pObject);
		case ROW_BACK:		return pObject->stepRecede;
		case ROW_CHEST:		return ChestGetGroup(pObject);
		case ROW_SIZE:		return NpcGetSize(NpcGetKey(pObject));
		case ROW_HUBNUMBER:
		case ROW_HUBLEVEL:
		case ROW_HUBFREE:	return HubGetValue(rank, row);
	}
	return IsKeyMore(pItem->type) ? pObject->type-TYPE_CLE4 : SlimeGet(pObject);
}

// Which of its colors is it? None of them if it has another one.

int CDecor::BoxGetSwatch(const BoxItem* pItem)
{
	if ( pItem->kind == BOX_BLOCK && !pItem->bBig && TeleIsOneWay(m_decor[pItem->cel.x][pItem->cel.y].icon) && (BoxGetPaint(pItem) & PAINT_ON) )  return -1;
	return BoxGetValue(pItem, ROW_COLOR);
}

void CDecor::BoxGetTitle(const BoxItem* pItem, char* pText)
{
	int		row[MAXROW], text = TX_BOXTIMES, icon;

	if ( PlaceIsBox() )                       text = TX_PLACEBOX;
	else if ( pItem->kind == BOX_PENCIL )     text = TX_PENCIL;
	else if ( pItem->kind == BOX_BLOCK && !pItem->bBig && TeleIs(m_decor[pItem->cel.x][pItem->cel.y].icon) )  text = (g_box.view != VIEW_COLOR && BoxGetRows(pItem, row) != 0) ? TX_BOXDOOR : TX_BOXCOLOR;
	else if ( g_box.view == VIEW_COLOR )      text = (pItem->kind == BOX_OBJECT && SlimeHas(pItem->type) && (pItem->bSlime || !BodyHas(pItem->type))) ? TX_BOXSLIME : TX_BOXPAINT;
	else if ( pItem->kind == BOX_BLOCK )
	{
		icon = m_decor[pItem->cel.x][pItem->cel.y].icon;
		text = (ChestDoorGet(icon) != 0) ? TX_BOXDOOR : (icon == ICON_HUBGATE || icon == ICON_HUBGATE+1) ? TX_BOXGATE : LightningIsMaker(icon) ? TX_BOXLIGHTNING : GravityIsMachine(icon) ? TX_BOXGRAVITY : (KindFind(icon) != NULL && KindFind(icon)->pIcon != NULL) ? TX_BOXONEWAY : (icon >= ICON_ICE && icon < ICON_ICE+NBICE) ? TX_BOXICE : (icon >= ICON_ONEWAY && icon < ICON_ONEWAY+NBONEWAY) ? TX_BOXONEWAY : FieldIs(icon) ? TX_BOXFIELD : TX_BOXCOLOR;
	}
	else if ( IsKeyMore(pItem->type) )        text = TX_BOXCOLOR;
	else if ( pItem->kind == BOX_TEXT )       text = TX_BOXTEXT;
	else if ( pItem->type == TYPE_TIMED )     text = TX_BOXTIMED;
	else if ( pItem->type == TYPE_NPC )       text = TX_NPCSIZE;
	else if ( pItem->type == TYPE_HUBDOOR )   text = TX_BOXHUB;
	else if ( BoxGetRows(pItem, row) == 0 )   text = TX_BOXSLIME;
	else if ( row[0] == ROW_CHEST )           text = TX_BOXCHEST;
	else if ( pItem->type == TYPE_CANNON )    text = TX_BOXDEGREES;
	else if ( row[0] == ROW_FIRE )            text = TX_BOXFIRE;
	else if ( FireHas(pItem->type) && BoxGetValue(pItem, ROW_FIRE) == 0 )  text = TX_BOXSHOOTER;
	LoadString(text, pText, 100);
}

static void NpcSetSize(MoveObject* pObject, int size)
{
	static Npc	npc;
	DWORD64		key;

	NpcRead(NpcGetKey(pObject), &npc);
	npc.size = size;
	key = NpcKeep(&npc);
	if ( key != 0 )  NpcSetKey(pObject, key);
}

// bNew: it is a step of its own for undo. A number that is being typed is only one step.

void CDecor::BoxSetValue(const BoxItem* pItem, int row, int value, const char* pText, BOOL bNew)
{
	MoveObject*	pObject;
	BuildItem	item;
	const BlockKind*	pKind;
	int			rank = (pItem->kind == BOX_BLOCK) ? -1 : BoxFind(pItem);

	if ( rank == -1 && (pItem->kind != BOX_BLOCK || BoxGetValue(pItem, row) == -1) )  return;
	if ( bNew )  UndoStroke();
	UndoBefore();
	if ( pItem->kind == BOX_BLOCK && row == ROW_DOOR )
	{
		m_decor[pItem->cel.x][pItem->cel.y].icon = ChestDoorIcon(value);
		m_lastDecorIndexes[SLOTCHESTDOOR] = min(max(value, 1), MAXCHESTDOOR)-1;		// for the next one
		UndoAfter(FALSE);
		return;
	}
	if ( pItem->kind == BOX_BLOCK && row == ROW_LENGTH && GravityIsMachine(m_decor[pItem->cel.x][pItem->cel.y].icon) )
	{
		GravitySetLength(pItem->cel, value);
		g_buildGravity = GravityGetLength(pItem->cel);		// for the next one
		UndoAfter(FALSE);
		return;
	}
	if ( pItem->kind == BOX_BLOCK && row == ROW_LENGTH )
	{
		LightningSetLength(pItem->cel, value);
		g_buildLightning = min(max(value, 1), LIGHTNINGMOST);		// for the next one
		UndoAfter(FALSE);
		return;
	}
	if ( pItem->kind == BOX_BLOCK && row == ROW_NEED )
	{
		TeleSetAll(pItem->cel, value);
		UndoAfter(FALSE);
		return;
	}
	if ( pItem->kind == BOX_BLOCK )
	{
		pKind = KindFind(m_decor[pItem->cel.x][pItem->cel.y].icon);
		m_decor[pItem->cel.x][pItem->cel.y].icon = KindGetIcon(pKind, value);
		if ( TeleIsOneWay(m_decor[pItem->cel.x][pItem->cel.y].icon) )		// instead of the color that it has
		{
			CellSetPaint(&m_decor[pItem->cel.x][pItem->cel.y], CellGetPaint(&m_decor[pItem->cel.x][pItem->cel.y]) & PAINT_GHOST);
			NextSetPaint(MENUCUSTOM, CUSTOM_ENTER, 0);
			NextSetPaint(MENUCUSTOM, CUSTOM_EXIT, 0);
		}
		*pKind->pLast = value;
		FieldAdapt(pItem->cel);
		if ( pKind->index == CUSTOM_LIGHTNING )  LightningAdapt(pItem->cel);
		UndoAfter(FALSE);
		return;
	}
	pObject = &m_moveObject[rank];
	if ( pItem->kind == BOX_TEXT )
	{
		if ( !SignSetText(pItem->pos, pText) )
		{
			UndoCancel();
			g_build.bFull = TRUE;
		}
		UndoAfter(FALSE);
		return;
	}
	if ( row == ROW_COLOR && IsKeyMore(pObject->type) )
	{
		pObject->type  = TYPE_CLE4+value;
		pObject->icon  = ICON_KEYMORE+value*7+3;
		g_buildKeyMore = value;
		UndoAfter(FALSE);
		return;
	}
	if ( row == ROW_COLOR )
	{
		SlimeSet(pObject, value);
		g_buildSlime = value;
		if ( BodyHas(pObject->type) && BuildFindObject(pObject, &item) )  NextSetPaint(item.menu, item.index+NEXTSLIME, value);
		UndoAfter(FALSE);
		return;
	}
	value = min(max(value, GetLeast(row)), GetMost(pItem, row));
	if ( CannonFromRow(row) != -1 )
	{
		if ( row == ROW_CANNONAIM )  CannonSetAim(pObject, value);
		else                         CannonSet(pObject, CannonFromRow(row), value);
		if ( CannonGet(pObject, CANNON_AIM) )  g_buildCannonFar = CannonGet(pObject, CANNON_FAR);
		g_buildCannon    = CannonGetKey(pObject);		// for the next one
		g_buildCannonWay = CannonGet(pObject, CANNON_WAY);
		UndoAfter(FALSE);
		return;
	}
	switch ( row )
	{
		case ROW_FIRE:		FireSet(pObject, (value == 0) ? 0 : max(value, FIRELEAST)); break;
		case ROW_TIME:		pObject->timeStopEnd = value; break;
		case ROW_WAITSTART:	pObject->timeStopStart = value; break;
		case ROW_GO:		pObject->stepAdvance = value; break;
		case ROW_WAITEND:	SlimeSetStop(pObject, value); break;
		case ROW_BACK:		pObject->stepRecede = value; break;
		case ROW_CHEST:
			ChestSetGroup(pObject, value);
			g_buildChest = value-1;
			break;
		case ROW_SIZE:
			NpcSetSize(pObject, value);
			break;
		case ROW_HUBNUMBER:
		case ROW_HUBLEVEL:
		case ROW_HUBFREE:
			HubSetValue(rank, row, value);
			break;
	}
	if ( row != ROW_FIRE && row != ROW_TIME && row != ROW_CHEST && row != ROW_SIZE && pObject->type != TYPE_HUBDOOR )  AscenseurSynchro(rank);
	UndoAfter(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// The box

#define BOXWAIT		350			// ms until it appears
#define BOXWAITWAY	600			// the same for what moves: there is much of it in a level
#define BOXGAP		5			// above the item
#define BOXTIMEGAP	19			// above the seconds of a switch or a nest (CustomDrawInfo)
#define BOXNEAR		6			// the mouse can be so far from it
#define BOXREST		250			// ms: when it stops for so long on its way to the box, it doesn't go there
#define CHIPWAIT	500			// the button for the color: nearly everything has it
#define CHIPABOVE	26			// in a smaller cell it is above it
#define COLORNEAR	24			// BOXNEAR for the colors
#define BUTTONDIM	24
#define SWATCHDIM	22
#define SWATCHSTEP	26
#define TIMEWIDTH	140			// of a single number
#define ROWWIDTH	224			// of several ones, with what they are
#define ROWLABEL	112
#define ROWDIM		26
#define TEXTWIDTH	240			// of a line
#define PICTUREDIM	34			// instead of a color: a small picture
#define SLIMELABEL	15			// above the colors of the slime, if there is something else in the box
#define CYCLEDIM	21			// below the times: how long all of it takes

BoxState	g_box;

BOOL BoxIsOpen()
{
	return g_box.item.kind != BOX_NONE;
}

BOOL BoxIsText()
{
	return g_box.item.kind == BOX_TEXT;
}

BOOL BoxIsMinus()
{
	return g_box.item.kind != BOX_NONE && g_box.nbRow > 0 && g_box.row[g_box.select] == ROW_CANNONTURN;
}

BOOL BoxIsTyping()
{
	return g_box.item.kind != BOX_NONE && g_box.bTyping;
}

void BoxClose()
{
	ColorClose();
	PlaceLeave();
	g_box.item.kind = BOX_NONE;
	g_box.wait.kind = BOX_NONE;
	g_box.bTyping   = FALSE;
	g_box.bPress    = FALSE;
}

// While the tutorial shows something, what it chooses isn't what the player has chosen (buildtour.h).

void CustomTour(int what)
{
	static int		kept[15];
	static DWORD64	npc, cannon;

	HubTour(what);
	if ( what == TOUR_KEEP )
	{
		kept[0] = g_buildColor;
		kept[1] = g_buildIce;
		kept[2] = g_buildOneWay;
		kept[3] = g_bBuildGhost;
		kept[4] = g_buildChest;
		kept[5] = g_buildField;
		kept[6] = g_buildLightning;
		kept[7] = g_buildGravity;
		kept[8] = g_buildGate;
		kept[9] = g_buildGravityWay;
		kept[10] = g_buildSpring;
		kept[11] = g_buildLightningWay;
		kept[12] = g_buildFire;
		kept[13] = g_buildCannonWay;
		kept[14] = g_buildCannonFar;
		npc     = g_buildNpc;
		cannon  = g_buildCannon;
		return;
	}
	g_buildColor  = (what == TOUR_BACK) ? kept[0] : 0;
	g_buildIce    = (what == TOUR_BACK) ? kept[1] : 0;
	g_buildOneWay = (what == TOUR_BACK) ? kept[2] : ONEWAY_RIGHT;
	g_bBuildGhost = (what == TOUR_BACK) ? kept[3] : TRUE;
	g_buildChest  = (what == TOUR_BACK) ? kept[4] : 0;
	g_buildField  = (what == TOUR_BACK) ? kept[5] : 0;
	g_buildLightning = (what == TOUR_BACK) ? kept[6] : 0;
	g_buildGravity = (what == TOUR_BACK) ? kept[7] : 0;
	g_buildGate   = (what == TOUR_BACK) ? kept[8] : 0;
	g_buildGravityWay   = (what == TOUR_BACK) ? kept[9] : 0;
	g_buildSpring       = (what == TOUR_BACK) ? kept[10] : 0;
	g_buildLightningWay = (what == TOUR_BACK) ? kept[11] : 0;
	g_buildFire         = (what == TOUR_BACK) ? kept[12] : 0;
	g_buildCannonWay    = (what == TOUR_BACK) ? kept[13] : CANNONUSUAL;
	g_buildCannonFar    = (what == TOUR_BACK) ? kept[14] : FARUSUAL;
	g_buildNpc    = (what == TOUR_BACK) ? npc : 0;
	g_buildCannon = (what == TOUR_BACK) ? cannon : 0;
}

BOOL BoxIsInside(RECT rect, POINT pos)
{
	return pos.x >= rect.left && pos.x < rect.right && pos.y >= rect.top && pos.y < rect.bottom;
}

// The text of the sign in lines. The cursor is a part of it, so that it has its place.

static int GetLines(const char* pText, char line[][100], int max)
{
	int		nb = 0;

	while ( *pText != 0 && nb < max )  pText = GetTextLine(pText, line[nb++], TEXTWIDTH, FONTWHITE);
	return nb;
}

#define MAXLINE		20

// Of the swatches

static const BlockKind* GetKind(CDecor* pDecor)
{
	return (g_box.item.kind == BOX_BLOCK && !g_box.item.bBig) ? KindFind(pDecor->GetCell(g_box.item.cel)->icon) : NULL;
}

static BOOL HasPictures(CDecor* pDecor)
{
	const BlockKind*	pKind = GetKind(pDecor);

	return pKind != NULL && (pKind->pIcon != NULL || pKind->index == CUSTOM_ICE || pKind->index == CUSTOM_ONEWAY || pKind->index == CUSTOM_FIELD || pKind->index == CUSTOM_HUBGATE);
}

// Is the button for the color next to them?

static BOOL HasTile(CDecor* pDecor)
{
	return HasPictures(pDecor) || (GetKind(pDecor) != NULL && TeleIsOneWay(pDecor->GetCell(g_box.item.cel)->icon));
}

static int	g_nbSwatch;			// of the box that is open
static int	g_nbTile;			// with the button for the color, if it is next to them
static int	g_swatchDim;
static BOOL	g_bCycle;			// is there a line with the whole time?

static int GetRowTop(int row)
{
	return g_box.rect.top+BOXEDGE-2+BOXHEAD+row*ROWDIM;
}

static RECT GetSwatch(int i)
{
	int		step = g_swatchDim+SWATCHSTEP-SWATCHDIM;
	int		x = (g_box.rect.left+g_box.rect.right-g_nbTile*step)/2+(SWATCHSTEP-SWATCHDIM)/2+i*step, y = g_box.rect.bottom-BOXEDGE-g_swatchDim;

	return RECT(x, y, x+g_swatchDim, y+g_swatchDim);
}

// Is this place on the way from the item to its box? These are all places where the one goes when it becomes the other. Without
// it, the mouse would come to the next item first, and that one has a box of its own.

static BOOL IsOnWay(RECT from, RECT to, POINT pos)
{
	RECT	rect;
	int		i;

	for ( i=0 ; i<=64 ; i++ )
	{
		rect = RECT(from.left+(to.left-from.left)*i/64, from.top+(to.top-from.top)*i/64, from.right+(to.right-from.right)*i/64, from.bottom+(to.bottom-from.bottom)*i/64);
		if ( BoxIsInside(rect, pos) )  return TRUE;
	}
	return FALSE;
}

// The box is above what the tutorial says.

static POINT GetRoom()
{
	POINT	screen = IsHud() ? GetHudDim() : g_viewDim;

	screen.y = TourGetRoom(screen.y, TRUE);
	return screen;
}

// The button for the color is in the upper right corner of its cell.

void CEvent::ChipPlace()
{
	POINT	view = m_pDecor->GetPosView(), screen = GetRoom();
	POINT	top = ViewToHud(POINT(g_box.anchor.x-view.x, g_box.anchor.y-view.y)), bottom = ViewToHud(POINT(g_box.anchor.x+DIMOBJX-view.x, g_box.anchor.y+DIMOBJY-view.y));

	int		dim = min(max((bottom.x-top.x)*3/8, CHIPTINY), CHIPDIM);		// a click in the middle isn't for it

	g_box.nbRow     = 0;
	g_box.bSlime    = FALSE;
	g_box.rect.left = bottom.x-dim-1;
	g_box.rect.top  = top.y+1;
	if ( bottom.x-top.x < CHIPABOVE )
	{
		g_box.rect.left = (top.x+bottom.x-dim)/2;
		g_box.rect.top  = (top.y-dim-2 < 4) ? bottom.y+2 : top.y-dim-2;
	}
	g_box.rect.left   = min(max(g_box.rect.left, 58), screen.x-dim-2);
	g_box.rect.top    = min(max(g_box.rect.top, 2), screen.y-dim-2);
	g_box.rect.right  = g_box.rect.left+dim;
	g_box.rect.bottom = g_box.rect.top+dim;
	g_box.mouse = g_box.rect;
	InflateRect(&g_box.mouse, 3, 3);
}

void CEvent::BoxPlace()
{
	char	text[SIGNTEXT+2], line[MAXLINE][100];
	POINT	view = m_pDecor->GetPosView(), screen = GetRoom(), top, bottom, dim;
	int		i, side;
	BOOL	bSlimeTile;

	g_box.bPaint = BuildHasPaint() && !PlaceIsBox() && m_pDecor->BoxHasPaint(&g_box.item);
	if ( g_box.view == VIEW_COLOR )
	{
		if ( !g_box.bPaint )  g_box.view = VIEW_ITEM;
	}
	else  g_box.view = IsBox(m_pDecor, &g_box.item, m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME) ? VIEW_ITEM : VIEW_CHIP;
	if ( g_box.view == VIEW_CHIP )
	{
		ChipPlace();
		return;
	}
	g_box.nbRow  = m_pDecor->BoxGetRows(&g_box.item, g_box.row);
	g_box.bSlime = !PlaceIsBox() && m_pDecor->BoxHasSlime(&g_box.item, m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME);
	if ( g_box.view != VIEW_COLOR )  g_box.select = min(max(g_box.select, 0), max(g_box.nbRow-1, 0));

	g_swatchDim = HasPictures(m_pDecor) ? PICTUREDIM : SWATCHDIM;
	g_nbSwatch  = g_box.bSlime ? NBSLIME : 0;
	if ( GetKind(m_pDecor) != NULL && GetKind(m_pDecor)->nb > 1 )  g_nbSwatch = GetKind(m_pDecor)->nb;
	if ( g_box.item.kind == BOX_OBJECT && IsKeyMore(g_box.item.type) && !PlaceIsBox() )  g_nbSwatch = NBKEYMORE;
	bSlimeTile = (g_box.bSlime && BodyHas(g_box.item.type) && BuildHasPaint());
	g_nbTile = g_nbSwatch+(((HasTile(m_pDecor) && g_box.bPaint) || bSlimeTile) ? 1 : 0);
	g_bCycle = (g_box.view != VIEW_COLOR && g_box.nbRow > 1 && !PlaceIsBox() && m_pDecor->BoxGetCycle(&g_box.item) != 0);
	dim = POINT((g_box.nbRow > 1) ? ROWWIDTH : TIMEWIDTH, BOXHEAD+BUTTONDIM);
	if ( g_nbSwatch > 0 && !g_box.bSlime )  dim = POINT(max(g_nbTile*(g_swatchDim+4), 170), BOXHEAD+g_swatchDim+2+((g_box.nbRow > 0) ? g_box.nbRow*ROWDIM+SLIMELABEL : 0));
	else if ( g_box.item.kind == BOX_OBJECT )
	{
		dim.y = BOXHEAD+g_box.nbRow*ROWDIM-((g_box.nbRow > 0) ? ROWDIM-BUTTONDIM : 0)+(g_bCycle ? CYCLEDIM : 0)+((g_box.item.type == TYPE_NPC && !PlaceIsBox()) ? TALKDIM : 0)+((g_box.item.type == TYPE_HUBDOOR && !PlaceIsBox()) ? HUBDIM+TALKDIM : 0);
		if ( g_box.bSlime )
		{
			dim.x = max(g_nbTile*SWATCHSTEP, (g_box.nbRow > 0) ? dim.x : 0);
			dim.y += SWATCHDIM+2+((g_box.nbRow > 0) ? 4+SLIMELABEL : 0);
		}
	}
	if ( g_box.item.kind == BOX_TEXT )
	{
		m_pDecor->SignGetText(g_box.item.pos, text);
		strcat(text, "|");
		dim = POINT(TEXTWIDTH+10, BOXHEAD+GetLines(text, line, MAXLINE)*DIMTEXTY);
	}
	if ( g_box.view == VIEW_COLOR )
	{
		dim = ColorGetDim();
		g_nbSwatch  = 0;
		g_box.nbRow = 3;
		for ( i=0 ; i<3 ; i++ )  g_box.row[i] = ROW_RED+i;
		g_box.select = min(max(g_box.select, 0), 2);
	}
	dim.x += 2*BOXEDGE;
	dim.y += 2*BOXEDGE-2;
	top    = ViewToHud(POINT(g_box.anchor.x+DIMOBJX/2-view.x, g_box.anchor.y-view.y));
	bottom = ViewToHud(POINT(0, g_box.anchor.y+DIMOBJY-view.y));
	g_box.rect.left = min(max(top.x-dim.x/2, 58), screen.x-dim.x-4);
	g_box.rect.top  = top.y-((g_box.nbRow > 0 && (g_box.row[0] == ROW_TIME || g_box.row[0] == ROW_CHEST)) ? BOXTIMEGAP : BOXGAP)-dim.y;
	if ( g_box.rect.top < 4 )  g_box.rect.top = bottom.y+BOXGAP;
	if ( g_box.view == VIEW_COLOR && g_box.rect.top+dim.y > screen.y-4 )		// there is no room above or below it
	{
		side = top.y-bottom.y;
		g_box.rect.left = (top.x-side/2+BOXGAP+dim.x > screen.x-4) ? top.x+side/2-BOXGAP-dim.x : top.x-side/2+BOXGAP;
		g_box.rect.top  = min(max(top.y-dim.y/2, 4), screen.y-4-dim.y);
	}
	g_box.rect.right  = g_box.rect.left+dim.x;
	g_box.rect.bottom = g_box.rect.top+dim.y;
	g_box.chip = RECT(g_box.rect.right-BOXEDGE-CHIPSMALL+4, g_box.rect.top+5, g_box.rect.right-BOXEDGE+4, g_box.rect.top+5+CHIPSMALL);
	SetRectEmpty(&g_box.talk);
	if ( g_box.view != VIEW_COLOR && g_box.item.kind == BOX_OBJECT && (g_box.item.type == TYPE_NPC || g_box.item.type == TYPE_HUBDOOR) && !PlaceIsBox() )  g_box.talk = RECT(g_box.rect.left+BOXEDGE, g_box.rect.bottom-BOXEDGE-TALKDIM+4, g_box.rect.right-BOXEDGE, g_box.rect.bottom-BOXEDGE+1);
	SetRectEmpty(&g_box.slime);
	if ( bSlimeTile && g_box.view != VIEW_COLOR )  g_box.slime = GetSwatch(g_nbSwatch);
	else if ( g_nbTile > g_nbSwatch )              g_box.chip = GetSwatch(g_nbSwatch);
	g_box.mouse = g_box.rect;
	if ( g_box.view == VIEW_COLOR )		// the mouse is still on the item then
	{
		g_box.mouse.left   = min(g_box.mouse.left, top.x+(top.y-bottom.y)/2);
		g_box.mouse.top    = min(g_box.mouse.top, top.y);
		g_box.mouse.right  = max(g_box.mouse.right, top.x-(top.y-bottom.y)/2);
		g_box.mouse.bottom = max(g_box.mouse.bottom, bottom.y);
	}
	InflateRect(&g_box.mouse, (g_box.view == VIEW_COLOR) ? COLORNEAR : BOXNEAR, (g_box.view == VIEW_COLOR) ? COLORNEAR : BOXNEAR);
	if ( g_box.rect.top < top.y )  g_box.mouse.bottom = max(g_box.mouse.bottom, top.y);
}

static int GetRowAt(POINT pos)
{
	int		i;

	if ( pos.x < g_box.rect.left || pos.x >= g_box.rect.right )  return -1;
	for ( i=0 ; i<g_box.nbRow ; i++ )
	{
		if ( g_box.view == VIEW_COLOR )
		{
			if ( BoxIsInside((g_box.row[i] == ROW_RANGE) ? PencilGetRow() : ColorGetRow(i), pos) )  return i;
			continue;
		}
		if ( pos.y >= GetRowTop(i) && pos.y < GetRowTop(i)+ROWDIM )  return i;
	}
	return -1;
}

static void SelectRow(int row)
{
	if ( row < 0 || row >= g_box.nbRow || row == g_box.select )  return;
	g_box.select   = row;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
}

// Opens or closes it. bNow: without waiting.

void CEvent::BoxUpdate(BOOL bNow)
{
	static POINT	last = { -1, -1 };
	static DWORD	moved = 0;
	POINT	view = m_pDecor->GetPosView(), pos = BuildGetMouse(), mouse = ViewToHud(pos), place = view+pos, anchor, start, end;
	BOOL	bPaint = BuildHasPaint(), bSlime = (m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME), bMoved = (last.x != pos.x || last.y != pos.y);
	BoxItem	item;
	int		row[MAXROW], wait;

	last = pos;
	if ( bMoved )  moved = GetTickCount();
	if ( !m_bMousePress )  g_box.bPress = FALSE;
	if ( PileIsOpen() && !PlaceIsBox() )
	{
		BoxClose();
		return;
	}
	if ( PencilUpdate() )
	{
		if ( bMoved && !m_bMousePress && BoxHasMouse(pos) )  SelectRow(GetRowAt(mouse));
		return;
	}
	if ( PlaceIsBox() && m_phase == WM_PHASE_BUILD && g_build.panel == PANEL_NONE && g_build.tool == TOOL_ITEM && g_build.drag == DRAG_NONE &&
		 (!m_bMousePress || g_box.bPress) && m_pDecor->PlaceFollow(&g_box.item) )		// this one stays until he closes it
	{
		BoxPlace();
		if ( bMoved && BoxHasMouse(pos) )  SelectRow(GetRowAt(mouse));
		return;
	}
	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || g_build.tool != TOOL_ITEM || g_build.drag != DRAG_NONE ||
		 m_pDecor->BuildIsLift() || (m_bMousePress && !g_box.bPress && !PickIsColor()) )
	{
		BoxClose();
		return;
	}
	if ( g_box.item.kind != BOX_NONE )
	{
		if ( IsBox(m_pDecor, &g_box.item, bSlime) || (bPaint && m_pDecor->BoxHasPaint(&g_box.item)) )
		{
			BoxPlace();
			if ( ColorIsDrag() || JumpHasMouse(pos) || PickIsColor() )  return;
			if ( BoxIsInside(g_box.mouse, mouse) )
			{
				if ( bMoved )  SelectRow(GetRowAt(mouse));
				return;
			}
			if ( BoxIsInside(RECT(g_box.anchor.x, g_box.anchor.y, g_box.anchor.x+DIMOBJX, g_box.anchor.y+DIMOBJY), place) )  return;
			if ( (g_box.item.kind == BOX_TEXT || g_box.view == VIEW_COLOR) && g_box.bTyping )  return;
			start = ViewToHud(POINT(g_box.anchor.x-view.x, g_box.anchor.y-view.y));
			end   = ViewToHud(POINT(g_box.anchor.x+DIMOBJX-view.x, g_box.anchor.y+DIMOBJY-view.y));
			if ( (int)(GetTickCount()-moved) < BOXREST && IsOnWay(RECT(start.x, start.y, end.x, end.y), g_box.rect, mouse) )  return;
		}
		BoxClose();
	}
	if ( MouseOnButton(pos) || JumpHasMouse(pos) || !m_pDecor->BoxGetAt(pos, bSlime, bPaint, &item, &anchor) )
	{
		g_box.wait.kind = BOX_NONE;
		return;
	}
	if ( !IsSameItem(&item, &g_box.wait) )
	{
		g_box.wait = item;
		g_box.time = GetTickCount();
	}
	wait = !IsBox(m_pDecor, &item, bSlime) ? CHIPWAIT : (m_pDecor->BoxGetRows(&item, row) > 1) ? BOXWAITWAY : BOXWAIT;
	if ( !bNow && (int)(GetTickCount()-g_box.time) < wait )  return;
	if ( !bNow && wait == CHIPWAIT && (BuildIsGhost() || m_menuIndex == 0) )  return;		// a click there is for the block
	g_box.item   = item;
	g_box.view   = VIEW_ITEM;
	g_box.anchor = anchor;
	g_box.select = 0;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
	BoxPlace();
}

// Instead of what is in it: the colors.

static void OpenColor()
{
	g_box.view     = VIEW_COLOR;
	g_box.select   = 0;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
}

// The same with a key, for what is under the mouse.

BOOL CEvent::BoxPaint()
{
	BoxItem	item;
	POINT	anchor;

	if ( m_phase != WM_PHASE_BUILD || !BuildHasPaint() || g_build.tool != TOOL_ITEM || g_build.drag != DRAG_NONE || m_bMousePress || MouseOnButton(BuildGetMouse()) )  return FALSE;
	if ( BoxHasMouse(BuildGetMouse()) )  return FALSE;
	if ( !m_pDecor->BoxGetAt(BuildGetMouse(), FALSE, TRUE, &item, &anchor) || !m_pDecor->BoxHasPaint(&item) )  return FALSE;
	BoxClose();
	g_box.item   = item;
	g_box.anchor = anchor;
	OpenColor();
	BoxPlace();
	return TRUE;
}

void CEvent::BoxSet(int row, int value, const char* pText)
{
	BOOL	bNew = !g_box.bTyping || pText == NULL;

	if ( row >= ROW_RED )
	{
		ColorSetPart(row, value, bNew);
		return;
	}
	if ( row == ROW_RANGE )
	{
		PencilSetRange(value);
		return;
	}

	if ( PlaceIsRow(row) )  m_pDecor->PlaceSetValue(row, value, bNew);
	else                    m_pDecor->BoxSetValue(&g_box.item, row, value, pText, bNew);
	BuildButtons();
}

static RECT GetTimeButton(int row, int way)
{
	int		x = (way > 0) ? g_box.rect.right-BOXEDGE-BUTTONDIM : g_box.rect.left+BOXEDGE+((g_box.nbRow > 1) ? ROWLABEL : 0), y = GetRowTop(row);

	return RECT(x, y, x+BUTTONDIM, y+BUTTONDIM);
}

// For the tutorial: where the mouse must go for this one.

BOOL BoxGetSpot(int spot, int value, POINT* pPos)
{
	RECT	rect;
	BOOL	bPencil = (g_box.item.kind == BOX_PENCIL);

	if ( g_box.item.kind == BOX_NONE )  return FALSE;
	if ( spot == SPOT_CHIP && !bPencil && g_box.view != VIEW_COLOR && g_box.bPaint )  rect = ChipGetRect();
	else if ( (spot == SPOT_PLUS || spot == SPOT_MINUS) && g_box.view == VIEW_ITEM && value < g_box.nbRow )  rect = GetTimeButton(value, (spot == SPOT_PLUS) ? 1 : -1);
	else if ( spot == SPOT_TALK && g_box.view == VIEW_ITEM && g_box.talk.right > g_box.talk.left )  rect = g_box.talk;
	else if ( spot == SPOT_SWATCH && g_box.view == VIEW_COLOR && (!bPencil || PencilIsOpen()) )  rect = ColorGetSwatch(value);
	else if ( spot == SPOT_SWATCH && g_box.view == VIEW_ITEM && value < g_nbSwatch )  rect = GetSwatch(value);
	else if ( !bPencil || !PencilGetSpot(spot, value, &rect) )  return FALSE;
	*pPos = POINT((rect.left+rect.right)/2, (rect.top+rect.bottom)/2);
	return TRUE;
}

static int GetSwatchAt(POINT pos)
{
	int		i, nb = g_nbSwatch;

	for ( i=0 ; i<nb && !BoxIsInside(GetSwatch(i), pos) ; i++ );
	return (i < nb) ? i : -1;
}

// The next whole number of cells. The usual one is between two of them.

static int FarStep(int value, int way)
{
	if ( value == FARUSUAL || value+way == FARUSUAL )  return value+way;
	return value+2*way;
}

// The next round number of seconds

void CEvent::BoxStep(int row, int way)
{
	int		value = m_pDecor->BoxGetValue(&g_box.item, g_box.row[row]), step;

	if ( RowIsOff(m_pDecor, g_box.row[row]) )  return;
	if ( g_box.row[row] == ROW_TIME || g_box.row[row] == ROW_CHEST || g_box.row[row] == ROW_DOOR || g_box.row[row] == ROW_LENGTH || g_box.row[row] == ROW_NEED || g_box.row[row] == ROW_HUBNUMBER )  value += way;
	else if ( g_box.row[row] == ROW_HUBLEVEL )  value = HubStep(value, way);
	else if ( g_box.row[row] == ROW_HUBFREE || g_box.row[row] == ROW_CANNONAIM )   value = !value;
	else if ( g_box.row[row] == ROW_CANNONWAY )  value = (value+way+NBCANNON)%NBCANNON;
	else if ( g_box.row[row] == ROW_CANNONTURN )  value += way;
	else if ( g_box.row[row] == ROW_CANNONFAR )  value = FarStep(value, way);
	else if ( g_box.row[row] == ROW_FIRE && value == 0 )  value = (way > 0) ? FIREUSUAL : 0;
	else if ( PlaceIsRow(g_box.row[row]) )  value = min(max(value+((GetKeyState(VK_SHIFT) < 0) ? 8*way : way), 0), PlaceGetMost(g_box.row[row]));
	else if ( g_box.row[row] == ROW_SIZE )  value = (way > 0) ? (value/NPCSIZESTEP+1)*NPCSIZESTEP : (value-1)/NPCSIZESTEP*NPCSIZESTEP;
	else if ( g_box.row[row] >= ROW_RED )  value += 5*way;
	else if ( g_box.row[row] == ROW_RANGE )  value = PencilStepRange(value, way);
	else
	{
		step = (value+way <= 2*STEPSECOND) ? STEPSECOND/10 : (value+way <= 10*STEPSECOND) ? STEPSECOND/2 : STEPSECOND;
		value = (way > 0) ? (value/step+1)*step : (value+step-1)/step*step-step;
		if ( g_box.row[row] == ROW_FIRE && value < FIRELEAST )  value = 0;
	}
	g_box.select   = row;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
	BoxSet(g_box.row[row], (g_box.row[row] == ROW_CANNONTURN) ? value : max(value, 0), NULL);
	BuildClick();
}

// Is the mouse in it? Then the level doesn't get what it does.

BOOL CEvent::BoxHasMouse(POINT pos)
{
	return g_box.item.kind != BOX_NONE && BoxIsInside(g_box.rect, ViewToHud(pos));
}

BOOL CEvent::BoxPress(POINT pos, int key)
{
	int		i;

	if ( JumpPress(pos, key) )  return TRUE;
	if ( g_box.item.kind == BOX_NONE )  return FALSE;
	if ( !BoxHasMouse(pos) )
	{
		if ( !PlaceIsBox() && (g_box.item.kind != BOX_TEXT || !g_box.bTyping) )  return FALSE;
		BoxClose();		// the text is ready, or the place
		return TRUE;
	}
	g_box.bPress = TRUE;
	pos = ViewToHud(pos);
	if ( key != MK_LBUTTON )  return TRUE;
	if ( g_box.view == VIEW_COLOR )
	{
		SelectRow(GetRowAt(pos));
		if ( g_box.item.kind == BOX_PENCIL && PencilPanelPress(pos) )  return TRUE;
		ColorPress(pos);
		return TRUE;
	}
	if ( g_box.bPaint && BoxIsInside(ChipGetRect(), pos) )
	{
		OpenColor();
		BoxPlace();
		BuildClick();
		return TRUE;
	}
	if ( BoxIsInside(g_box.slime, pos) )
	{
		g_box.item.bSlime = TRUE;
		OpenColor();
		BoxPlace();
		BuildClick();
		return TRUE;
	}
	if ( BoxIsInside(g_box.talk, pos) )
	{
		if ( g_box.item.type == TYPE_HUBDOOR )  HubPickOpen();
		else                                    NpcEditOpen();
		return TRUE;
	}
	for ( i=0 ; i<g_box.nbRow ; i++ )
	{
		if ( BoxIsInside(GetTimeButton(i, -1), pos) )  BoxStep(i, -1);
		if ( BoxIsInside(GetTimeButton(i, 1), pos) )   BoxStep(i, 1);
	}
	SelectRow(GetRowAt(pos));
	i = GetSwatchAt(pos);
	if ( i != -1 && i != m_pDecor->BoxGetSwatch(&g_box.item) )
	{
		BoxSet(ROW_COLOR, i, NULL);
		BuildClick();
	}
	return TRUE;
}

BOOL CEvent::BoxWheel(int turn)
{
	int		row = GetRowAt(ViewToHud(BuildGetMouse()));

	if ( (g_box.item.kind != BOX_OBJECT && g_box.view != VIEW_COLOR && g_box.nbRow == 0) || !BoxHasMouse(BuildGetMouse()) || row == -1 )  return FALSE;
	BoxStep(row, (turn > 0) ? 1 : -1);
	return TRUE;
}

// Does this key write something?

static BOOL IsLetter(WPARAM key)
{
	if ( GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 )  return FALSE;	// both are for some letters
	return key == VK_SPACE || (key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z') || (key >= VK_NUMPAD0 && key <= VK_DIVIDE) || key >= VK_OEM_1;
}

// 47 steps are 2.35 seconds.

static BOOL IsWhole(int row)
{
	return row == ROW_TIME || row >= ROW_CHEST;
}

static BOOL IsYesNo(int row)
{
	return row == ROW_HUBFREE || row == ROW_CANNONAIM;
}

static BOOL IsDegrees(int row)
{
	return row == ROW_CANNONWAY || row == ROW_CANNONTURN;
}

static void WriteValue(char* pText, int row, int value)
{
	int		len;

	if ( row == ROW_CANNONFAR )
	{
		sprintf(pText, (value%2 != 0) ? "%d.5" : "%d", value/2);
		return;
	}
	if ( IsWhole(row) )
	{
		sprintf(pText, "%d", IsDegrees(row) ? value*CANNONANGLE : value);
		return;
	}
	sprintf(pText, "%d.%.2d", value/STEPSECOND, value%STEPSECOND*100/STEPSECOND);
	for ( len=strlen(pText) ; pText[len-1] == '0' ; len-- )  pText[len-1] = 0;
	if ( pText[len-1] == '.' )  pText[len-1] = 0;
}

static int ReadValue(const char* pText, int row)
{
	int		value = atoi(pText);

	if ( IsDegrees(row) )		// the nearest direction that it has
	{
		value = (value < 0) ? -((-value+CANNONANGLE/2)/CANNONANGLE) : (value+CANNONANGLE/2)/CANNONANGLE;
		if ( row == ROW_CANNONWAY )  return value%NBCANNON;
		return (value == -NBCANNON/2) ? NBCANNON/2 : value;		// half a turn is the same to both sides
	}
	if ( row == ROW_CANNONFAR )  return (int)(atof(pText)*2+0.5);
	return IsWhole(row) ? value : (int)(atof(pText)*STEPSECOND+0.5);
}

BOOL CEvent::BoxKeyNumber(WPARAM key)
{
	int		len = strlen(g_box.typed), row = g_box.row[g_box.select], digit;
	BOOL	bTwo = (row == ROW_TIME || row == ROW_CHEST || row == ROW_LENGTH);		// from 1 to 99
	int		most = (bTwo || row == ROW_NEED || row == ROW_CANNONFAR) ? 2 : (row == ROW_DOOR || row == ROW_HUBLEVEL || PlaceIsRow(row)) ? 5 : (row == ROW_HUBNUMBER) ? 4 : 3;		// digits
	BOOL	bDot = (key == VK_OEM_PERIOD || key == VK_OEM_COMMA || key == VK_DECIMAL) && (!IsWhole(row) || row == ROW_CANNONFAR);
	BOOL	bMinus = (row == ROW_CANNONTURN && (key == VK_SUBTRACT || key == VK_OEM_MINUS));
	char*	pDot;

	if ( RowIsOff(m_pDecor, row) )  return key == VK_BACK || (key >= '0' && key <= '9') || (key >= VK_NUMPAD0 && key <= VK_NUMPAD9);
	digit = (key >= '0' && key <= '9') ? key-'0' : (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) ? key-VK_NUMPAD0 : -1;
	if ( IsYesNo(row) && GetKeyState(VK_CONTROL) >= 0 )		// yes or no
	{
		if ( digit != 0 && digit != 1 && key != 'Y' && key != 'N' && key != VK_SPACE )  return digit != -1;
		if ( !g_box.bTyping )  m_pDecor->UndoStroke();
		BoxSet(row, (key == VK_SPACE) ? !m_pDecor->BoxGetValue(&g_box.item, row) : (digit == 1 || key == 'Y'), "");
		return TRUE;
	}
	if ( digit == -1 && !bDot && !bMinus && key != VK_BACK )  return FALSE;
	if ( key != VK_BACK && GetKeyState(VK_CONTROL) < 0 )  return FALSE;
	if ( key == VK_BACK )
	{
		if ( !g_box.bTyping )		// the first one takes the last digit of what is there
		{
			WriteValue(g_box.typed, row, m_pDecor->BoxGetValue(&g_box.item, row));
			len = strlen(g_box.typed);
		}
		if ( len > 0 )  len --;
		g_box.typed[len] = 0;
	}
	else
	{
		if ( !g_box.bTyping )  len = 0;
		g_box.typed[len] = 0;
		pDot = strchr(g_box.typed, '.');
		if ( g_box.typed[0] == '-' )  most ++;
		if ( bMinus )		// the other way round
		{
			if ( g_box.typed[0] == '-' )  memmove(g_box.typed, g_box.typed+1, len--);
			else                          memmove(g_box.typed+1, g_box.typed, ++len), g_box.typed[0] = '-';
		}
		else if ( bDot )
		{
			if ( pDot != NULL )  return TRUE;
			if ( len == 0 )  g_box.typed[len++] = '0';
			g_box.typed[len++] = '.';
		}
		else
		{
			if ( pDot != NULL && strlen(pDot) > 2 )  return TRUE;				// two digits behind it
			if ( pDot == NULL && len == most )  len = 0;	// a new number
			if ( (bTwo || row == ROW_DOOR || row == ROW_HUBNUMBER) && len == 0 && digit == 0 )  return TRUE;
			if ( len == 1 && g_box.typed[0] == '0' )  len = 0;
			g_box.typed[len++] = '0'+digit;
		}
		g_box.typed[len] = 0;
	}
	if ( row >= ROW_RED && atoi(g_box.typed) > 255 )  strcpy(g_box.typed, "255");
	if ( row == ROW_CANNONWAY && atoi(g_box.typed) > 360 )  strcpy(g_box.typed, "360");
	if ( row == ROW_CANNONTURN && abs(atoi(g_box.typed)) > 180 )  strcpy(g_box.typed, "180");
	if ( row == ROW_CANNONFAR && atof(g_box.typed)*2 > FARMOST )  sprintf(g_box.typed, "%d", FARMOST/2);
	if ( row == ROW_DOOR && atoi(g_box.typed) > MAXCHESTDOOR )  sprintf(g_box.typed, "%d", MAXCHESTDOOR);
	if ( PlaceIsRow(row) && atoi(g_box.typed) > PlaceGetMost(row) )  sprintf(g_box.typed, "%d", PlaceGetMost(row));
	if ( row == ROW_HUBLEVEL && atoi(g_box.typed) > NBCUSTOM )  sprintf(g_box.typed, "%d", NBCUSTOM);
	if ( row == ROW_NEED && atoi(g_box.typed) > TELEMOST )  sprintf(g_box.typed, "%d", TELEMOST);
	if ( row == ROW_LENGTH && atoi(g_box.typed) > LIGHTNINGMOST )  sprintf(g_box.typed, "%d", LIGHTNINGMOST);
	if ( !g_box.bTyping )  m_pDecor->UndoStroke();
	g_box.bTyping = TRUE;
	BoxSet(row, ReadValue(g_box.typed, row), "");
	return TRUE;
}

BOOL CEvent::BoxKey(WPARAM key, LPARAM lParam)
{
	char	text[SIGNTEXT+1];
	BoxItem	item;
	POINT	anchor;
	int		len, row[MAXROW];
	BOOL	bSlime = (m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME);

	if ( m_phase != WM_PHASE_BUILD || IsTalking() || g_build.panel != PANEL_NONE )  return FALSE;
	if ( key == VK_ESCAPE && PickIsColor() )
	{
		PickEnd();
		ShowNote(0);
		return TRUE;
	}
	// The keys 1 to 8 are also for the last items. So a box with several numbers must be there already.
	if ( (IsLetter(key) || key == VK_BACK) && m_pDecor->BoxGetAt(BuildGetMouse(), FALSE, FALSE, &item, &anchor) && IsBox(m_pDecor, &item, bSlime) && m_pDecor->BoxGetRows(&item, row) < 2 )  BoxUpdate(TRUE);
	if ( g_box.item.kind == BOX_NONE || g_box.view == VIEW_CHIP )  return FALSE;

	if ( g_box.item.kind == BOX_PENCIL )
	{
		if ( !g_box.bTyping && !BoxHasMouse(BuildGetMouse()) )  return FALSE;		// 1 to 8 are for the last items
		if ( key == VK_RETURN || key == VK_ESCAPE )
		{
			if ( !g_box.bTyping )  return FALSE;
			g_box.bTyping = FALSE;
			return TRUE;
		}
	}
	if ( key == VK_RETURN || (key == VK_ESCAPE && (g_box.bTyping || g_box.view == VIEW_COLOR || PlaceIsBox() || BoxHasMouse(BuildGetMouse()))) )
	{
		item = g_box.item;
		BoxClose();
		g_box.wait = item;			// it doesn't appear again at once
		g_box.wait.bSlime = FALSE;
		g_box.time = GetTickCount()+3*BOXWAIT;
		return TRUE;
	}
	if ( GetKeyState(VK_CONTROL) < 0 && (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN) )	// they move the item, see PlaceNudge
	{
		g_box.bTyping = FALSE;
		return FALSE;
	}
	if ( g_box.nbRow > 1 && (key == VK_TAB || ((key == VK_DOWN || key == VK_UP) && (g_box.bTyping || PlaceIsBox() || BoxHasMouse(BuildGetMouse())))) )
	{
		SelectRow((g_box.select+((key == VK_UP) ? g_box.nbRow-1 : 1))%g_box.nbRow);
		return TRUE;
	}
	if ( g_box.nbRow > 0 )  return BoxKeyNumber(key);
	if ( g_box.item.kind != BOX_TEXT )  return FALSE;
	if ( key == VK_BACK )
	{
		m_pDecor->SignGetText(g_box.item.pos, text);
		len = strlen(text);
		if ( len == 0 )  return TRUE;
		text[len-1] = 0;
		if ( !g_box.bTyping )  m_pDecor->UndoStroke();
		g_box.bTyping = TRUE;
		BoxSet(ROW_COLOR, 0, text);
		return TRUE;
	}
	return IsLetter(key);		// it comes with WM_CHAR
}

BOOL CEvent::BoxChar(WPARAM letter)
{
	char	text[SIGNTEXT+1], line[MAXLINE][100];
	int		len;

	if ( m_phase != WM_PHASE_BUILD || g_box.item.kind != BOX_TEXT )  return FALSE;
	if ( letter < ' ' || letter > 0xff || letter == 0x7f )  return TRUE;
	m_pDecor->SignGetText(g_box.item.pos, text);
	len = strlen(text);
	if ( len == SIGNTEXT || (len == 0 && letter == ' ') )  return TRUE;
	text[len]   = (char)letter;
	text[len+1] = 0;
	if ( GetLines(text, line, MAXLINE) == MAXLINE )  return TRUE;
	if ( !g_box.bTyping )  m_pDecor->UndoStroke();
	g_box.bTyping = TRUE;
	BoxSet(ROW_COLOR, 0, text);
	return TRUE;
}

void BoxDrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font)
{
	DrawText(pPixmap, POINT(x-GetTextWidth(pText, font)/2, y), pText, font);
}

static int RowGetLabel(int row)
{
	static const int	label[] = { TX_BOXEACH, TX_BOXWAITSTART, TX_BOXGO, TX_BOXWAITEND, TX_BOXBACK, TX_BOXFIRE, TX_BOXFIRE, TX_BOXFIRST, TX_BOXEVERY, TX_BOXNUMBER };

	if ( PlaceIsRow(row) )        return TX_PLACEX+row-ROW_PLACEX;
	if ( row >= ROW_HUBNUMBER && row <= ROW_HUBFREE )  return TX_HUBROW1+row-ROW_HUBNUMBER;
	if ( row == ROW_CANNONWAY )   return TX_BOXWAY;
	if ( row == ROW_CANNONTURN )  return TX_BOXTURN;
	if ( row == ROW_CANNONAIM )   return TX_BOXAIM;
	if ( row == ROW_CANNONFAR )   return TX_BOXFAR;
	return (row >= 0 && row <= ROW_CHEST) ? label[row] : TX_BOXNUMBER;
}

// Instead of a number, or 0

static int RowGetWord(int row, int value)
{
	if ( IsYesNo(row) )  return value ? TX_HUBYES : TX_HUBNO;
	if ( row == ROW_CANNONTURN && value == 0 )  return TX_HUBNO;
	return (row == ROW_FIRE && value == 0) ? TX_BOXUSUAL : 0;
}

// bOff: it doesn't count now

static void DrawRow(CPixmap* pPixmap, int i, int value, POINT mouse, BOOL bCursor, BOOL bOff)
{
	char	text[20], res[100];
	RECT	rect;
	int		way, x, y = GetRowTop(i), width, word = RowGetWord(g_box.row[i], value);
	BOOL	bSelect = (i == g_box.select && !bOff);

	if ( g_box.nbRow > 1 )
	{
		LoadString(RowGetLabel(g_box.row[i]), res, sizeof(res));
		DrawText(pPixmap, POINT(g_box.rect.left+BOXEDGE, y+4), res, bSelect ? FONTGOLD : FONTWHITE);
	}
	if ( bOff )
	{
		BoxDrawMiddle(pPixmap, (GetTimeButton(i, -1).left+GetTimeButton(i, 1).right)/2, y+3, (char*)"-", FONTWHITE);
		return;
	}
	for ( way=-1 ; way<=1 ; way+=2 )
	{
		rect = GetTimeButton(i, way);
		pPixmap->FillPart(rect, BoxIsInside(rect, mouse) ? COLOREDGE : RGB(120, 110, 90));
		InflateRect(&rect, -2, -2);
		pPixmap->FillPart(rect, RGB(40, 36, 30));
		BoxDrawMiddle(pPixmap, (rect.left+rect.right)/2, (rect.top+rect.bottom-DIMTEXTY)/2+1, (char*)((way < 0) ? "-" : "+"), FONTGOLD);
	}
	if ( bSelect && g_box.bTyping )  strcpy(text, g_box.typed);
	else if ( word != 0 )            LoadString(word, text, sizeof(text));
	else                             WriteValue(text, g_box.row[i], value);
	res[0] = 0;
	if ( g_box.nbRow == 1 && (word == 0 || (bSelect && g_box.bTyping)) && g_box.row[i] != ROW_CHEST && g_box.row[i] != ROW_DOOR && g_box.row[i] != ROW_NEED )  LoadString((g_box.row[i] == ROW_LENGTH) ? TX_BOXCELLS : (g_box.row[i] == ROW_SIZE) ? TX_NPCPERCENT : TX_BOXSECONDS, res, sizeof(res));
	width = GetTextWidth(text)+((res[0] != 0) ? GetTextWidth(res)+8 : 0);
	x = (GetTimeButton(i, -1).right+GetTimeButton(i, 1).left-width)/2;
	DrawText(pPixmap, POINT(x, y+3), text, FONTWHITE);
	x += GetTextWidth(text);
	if ( bSelect && bCursor && !IsYesNo(g_box.row[i]) )  DrawText(pPixmap, POINT(x, y+3), (char*)"|", FONTGOLD);
	if ( res[0] != 0 )  DrawText(pPixmap, POINT(x+8, y+3), res, FONTWHITE);
}

// Below the times: their sum. It also has the moments when it turns, so it is a bit more than the four numbers.

static void DrawCycle(CPixmap* pPixmap, int cycle)
{
	char	text[20], res[100];
	int		y = GetRowTop(g_box.nbRow-1)+BUTTONDIM+4;

	pPixmap->FillPart(RECT(g_box.rect.left+BOXEDGE, y, g_box.rect.right-BOXEDGE, y+1), RGB(120, 110, 90));
	LoadString(TX_BOXCYCLE, res, sizeof(res));
	DrawText(pPixmap, POINT(g_box.rect.left+BOXEDGE, y+3), res, FONTGOLD);
	WriteValue(text, ROW_GO, cycle);
	BoxDrawMiddle(pPixmap, (GetTimeButton(0, -1).right+GetTimeButton(0, 1).left)/2, y+3, text, FONTGOLD);
}

// The button for any color, when such a color has been chosen with it

static void DrawOwn(CPixmap* pPixmap, RECT rect, DWORD paint)
{
	pPixmap->FillPart(rect, RGB(255, 255, 255));
	InflateRect(&rect, -2, -2);
	pPixmap->FillPart(rect, RGB(0, 0, 0));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, RGB(paint >> 16 & 0xFF, paint >> 8 & 0xFF, paint & 0xFF));
}

void CEvent::BoxDraw()
{
	char		text[SIGNTEXT+2], res[100], line[MAXLINE][100], name[HUBTEXT];
	POINT		mouse = ViewToHud(BuildGetMouse()), center;
	RECT		rect;
	COLORREF	color;
	int			i, nb, value, first, width;
	double		zoom;
	BOOL		bCursor = (GetTickCount()/400)%2 == 0;

	JumpDraw();
	BoxUpdate(FALSE);
	if ( g_box.item.kind == BOX_NONE )  return;
	center = POINT((g_box.rect.left+g_box.rect.right)/2, g_box.rect.top+BOXEDGE-2);
	m_pPixmap->HudBegin();
	if ( g_box.view == VIEW_CHIP )
	{
		ChipDraw(m_pPixmap, mouse);
		m_pPixmap->HudEnd();
		return;
	}
	m_pPixmap->DrawPanel(g_box.rect, COLOREDGE, 236);
	m_pDecor->BoxGetTitle(&g_box.item, res);
	BoxDrawMiddle(m_pPixmap, center.x, center.y, res, FONTLITTLE);
	if ( g_box.view == VIEW_COLOR )
	{
		if ( g_box.item.kind != BOX_PENCIL || PencilIsOpen() )  ColorDraw(mouse, bCursor);
		if ( g_box.item.kind == BOX_PENCIL )  PencilPanelDraw(mouse, bCursor);
		m_pPixmap->HudEnd();
		return;
	}
	if ( g_box.bPaint )  ChipDraw(m_pPixmap, mouse);

	nb    = g_nbSwatch;
	first = HasPictures(m_pDecor) ? KindGetIcon(GetKind(m_pDecor), 0) : -1;
	value = (nb > 0) ? m_pDecor->BoxGetSwatch(&g_box.item) : 0;
	if ( value == -1 && g_box.bPaint )  DrawOwn(m_pPixmap, ChipGetRect(), m_pDecor->BoxGetPaint(&g_box.item));		// a teleporter with a color of its own
	if ( !IsRectEmpty(&g_box.slime) )
	{
		if ( value & PAINT_ON )  DrawOwn(m_pPixmap, g_box.slime, value);
		else                     ChipDrawAt(m_pPixmap, g_box.slime, mouse);
		if ( g_box.nbRow > 0 )
		{
			LoadString(TX_BOXSLIME, res, sizeof(res));
			BoxDrawMiddle(m_pPixmap, center.x, GetSwatch(0).top-SLIMELABEL+1, res, FONTLITTLE);
		}
	}
	if ( nb > 0 && !g_box.bSlime && g_box.nbRow > 0 )		// an entrance: the number is above its colors
	{
		LoadString(HasPictures(m_pDecor) ? TX_BOXONEWAY : TX_BOXCOLOR, res, sizeof(res));
		BoxDrawMiddle(m_pPixmap, center.x, GetSwatch(0).top-SLIMELABEL+1, res, FONTLITTLE);
	}
	for ( i=0 ; i<nb ; i++ )
	{
		rect  = GetSwatch(i);
		color = g_box.bSlime ? SlimeGetColor(i) : (g_box.item.kind == BOX_OBJECT || GetKind(m_pDecor)->index == CUSTOM_KEYDOOR) ? KeyGetColor(NBKEYUSUAL+i) : CustomGetColor(i);
		m_pPixmap->FillPart(rect, (i == value) ? RGB(255, 255, 255) : (i == GetSwatchAt(mouse)) ? COLOREDGE : RGB(90, 82, 66));
		InflateRect(&rect, -2, -2);
		m_pPixmap->FillPart(rect, RGB(0, 0, 0));
		InflateRect(&rect, -1, -1);
		if ( first == -1 )
		{
			m_pPixmap->FillPart(rect, color);
			continue;
		}
		m_pPixmap->FillPart(rect, RGB(70, 66, 58));
		zoom = (double)(rect.right-rect.left)/DIMOBJX;
		m_pPixmap->HudEnd();
		m_pPixmap->HudIconZoom(CHOBJECT, GetShownIcon(KindGetIcon(GetKind(m_pDecor), i)), POINT(rect.left, rect.top), zoom);
		m_pPixmap->HudBegin();
	}
	for ( i=0 ; i<g_box.nbRow ; i++ )  DrawRow(m_pPixmap, i, m_pDecor->BoxGetValue(&g_box.item, g_box.row[i]), mouse, bCursor, RowIsOff(m_pDecor, g_box.row[i]));
	if ( g_bCycle )  DrawCycle(m_pPixmap, m_pDecor->BoxGetCycle(&g_box.item));
	if ( !IsRectEmpty(&g_box.talk) )
	{
		rect = g_box.talk;
		m_pPixmap->FillPart(rect, BoxIsInside(rect, mouse) ? RGB(255, 255, 255) : COLOREDGE);
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, BoxIsInside(rect, mouse) ? RGB(120, 106, 78) : RGB(40, 36, 30));
		LoadString((g_box.item.type == TYPE_HUBDOOR) ? TX_HUBPICTURE : TX_NPCEDIT, res, sizeof(res));
		BoxDrawMiddle(m_pPixmap, center.x, (rect.top+rect.bottom-DIMLITTLEY)/2, res, FONTLITTLE);
	}
	if ( !IsRectEmpty(&g_box.talk) && g_box.item.type == TYPE_HUBDOOR )		// where it leads to
	{
		HubGetName(m_pDecor->BoxGetValue(&g_box.item, ROW_HUBLEVEL), name);
		width = g_box.rect.right-g_box.rect.left-2*BOXEDGE;
		for ( i=strlen(name) ; i > 3 && GetTextWidth(name) > width ; )  strcpy(name+(--i)-2, "..");
		BoxDrawMiddle(m_pPixmap, center.x, g_box.talk.top-HUBDIM+1, name, FONTGOLD);
	}
	if ( g_box.item.kind == BOX_TEXT )
	{
		m_pDecor->SignGetText(g_box.item.pos, text);
		strcat(text, "|");
		nb = GetLines(text, line, MAXLINE);
		for ( i=0 ; i<nb ; i++ )
		{
			if ( i == nb-1 && !bCursor )  line[i][max((int)strlen(line[i])-1, 0)] = 0;
			DrawText(m_pPixmap, POINT(g_box.rect.left+BOXEDGE+4, center.y+BOXHEAD+i*DIMTEXTY), line[i], FONTWHITE);
		}
	}
	m_pPixmap->HudEnd();
}
