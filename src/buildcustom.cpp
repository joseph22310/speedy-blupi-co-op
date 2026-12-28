// BuildCustom.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
#include "def.h"
#include "deccustom.h"
#include "event.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: the last menu of the editor, with the items that neither of the two games has (custom.h).
//
// Some of them have something to choose: a color, a number of seconds, or a text. When the mouse stays on such an item, a
// box appears above it. It is there as long as the mouse is on the item or in the box. A number or a text is just typed.

int		g_buildColor = 0;
int		g_buildSlime = 1;
int		g_buildTime  = TIMEDUSUAL;

/////////////////////////////////////////////////////////////////////////////
// The items in the level

// These begin and end with a click, like a lift.

BOOL CustomHasWay(int index)
{
	return index == CUSTOM_SAW || index == CUSTOM_NESTBIRD || index == CUSTOM_NESTWASP;
}

// These are objects: the old ones in the same cell go.

BOOL CustomIsObjectItem(int index)
{
	return index == CUSTOM_AIR || index == CUSTOM_WALLBOMB || index == CUSTOM_TIMED || index == CUSTOM_HEAVY || index == CUSTOM_SIGN;
}

// The first block of the items with several colors, or -1

static int GetColorIcon(int index)
{
	switch ( index )
	{
		case CUSTOM_ENTER:		return ICON_ENTER;
		case CUSTOM_EXIT:		return ICON_EXIT;
		case CUSTOM_TEAMDOOR:	return ICON_TEAMDOOR;
		case CUSTOM_TEAMSWITCH:	return ICON_TEAMSWITCH;
	}
	return -1;
}

static BOOL IsColorBlock(int icon)
{
	return icon >= ICON_ENTER && icon < MAXQUART;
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
		if ( m_moveObject[i].type != TYPE_BALLE && SlimeHas(m_moveObject[i].type) && IsIn(&m_moveObject[i], cel) )  return i;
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

#define ISWALL(icon)	((icon) != -1 && !IsPassIcon(icon))

// The surface is where nothing or something else is above it. A click on the same water changes that.

void CDecor::PlaceWater(POINT cel, int color, BOOL bMix)
{
	short*	pIcon = &m_decor[cel.x][cel.y].icon;
	int		icon = ICON_WATER + 2*color, above = (cel.y > 0) ? m_decor[cel.x][cel.y-1].icon : 0;

	if ( WaterGetColor(*pIcon) == color )
	{
		if ( bMix )  *pIcon = icon + !WaterIsSurf(*pIcon);
		return;
	}
	*pIcon = icon + (!WaterIs(above) && !ISWALL(above) && cel.y > 0);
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
	const int*	pSpeed = speed[index-CUSTOM_SAW];
	MoveObject*	pObject;
	int			type = (index == CUSTOM_SAW) ? TYPE_SAWMOVE : (index == CUSTOM_NESTBIRD) ? TYPE_NESTBIRD : TYPE_NESTWASP;
	int			rank = m_liftEnd, old, way, time = g_buildTime;
	POINT		pos = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);

	m_liftEnd = -1;
	if ( rank != -1 && m_moveObject[rank].type == type )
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
		if ( index != CUSTOM_SAW )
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

void CDecor::PlaceDecor11(POINT cel, int index, int fwKeys, BOOL bMix)
{
	short*	pIcon;
	int		first = GetColorIcon(index), rank;
	BOOL	bRight;

	if ( !IsValidCel(cel) )  return;
	if ( CustomHasWay(index) )
	{
		if ( bMix )  PlaceWay(cel, index);
		return;
	}
	m_liftEnd = -1;
	pIcon = &m_decor[cel.x][cel.y].icon;

	if ( index < CUSTOM_WATER+NBWATER )  PlaceWater(cel, index-CUSTOM_WATER, bMix);

	if ( first != -1 )
	{
		if ( bMix && *pIcon >= first && *pIcon < first+NBCUSTOMCOLOR )  g_buildColor = (*pIcon-first+1)%NBCUSTOMCOLOR;
		*pIcon = first+g_buildColor;
	}

	if ( index == CUSTOM_AIR && CustomFind(cel, TYPE_AIR) == -1 )  CustomPlace(cel, TYPE_AIR, ICON_AIR);

	if ( index == CUSTOM_WALLBOMB )		// a click on it: the other side
	{
		bRight = (cel.x+1 < g_celX && ISWALL(m_decor[cel.x+1][cel.y].icon)) && !(cel.x > 0 && ISWALL(m_decor[cel.x-1][cel.y].icon));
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

enum { BOX_NONE, BOX_BLOCK, BOX_OBJECT, BOX_TEXT };
enum { ROW_COLOR = -1, ROW_TIME, ROW_WAITSTART, ROW_GO, ROW_WAITEND, ROW_BACK };

#define MAXROW		4
#define STEPSECOND	20			// steps
#define SHOOTWAIT	21			// an enemy that waits for so many steps shoots, see CDecor::MoveObjectStepIcon

int CDecor::BoxFind(const BoxItem* pItem)
{
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == pItem->type && m_moveObject[i].posStart.x == pItem->pos.x && m_moveObject[i].posStart.y == pItem->pos.y )  return i;
	}
	return -1;
}

static BOOL HasTimes(const MoveObject* pObject)
{
	return pObject->type == TYPE_TIMED || NestIs(pObject->type) || (ObjectIsMoving(pObject) && ObjectGetWay(pObject) != 0);
}

// bSlime: the player is about to choose the color of the slime. pAnchor: where the box should be. What moves can be somewhere
// else already when it opens.

BOOL CDecor::BoxGetAt(POINT pos, BOOL bSlime, BoxItem* pItem, POINT* pAnchor)
{
	POINT		view = GetPosView(), cel;
	MoveObject*	pObject;
	int			rank, part;

	if ( pos.x < 0 || pos.y < 0 || pos.x >= g_viewDim.x || pos.y >= g_viewDim.y )  return FALSE;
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
		else if ( HasTimes(pObject) || (SlimeHas(pObject->type) && (bSlime || SlimeGet(pObject) != 0)) )  pItem->kind = BOX_OBJECT;
		if ( pItem->kind != BOX_NONE )  return TRUE;
	}
	if ( !IsValidCel(cel) || !IsColorBlock(m_decor[cel.x][cel.y].icon) )  return FALSE;
	ZeroMemory(pItem, sizeof(*pItem));
	pItem->kind = BOX_BLOCK;
	pItem->cel  = cel;
	*pAnchor = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);
	return TRUE;
}

static BOOL IsSameItem(const BoxItem* pA, const BoxItem* pB)
{
	return memcmp(pA, pB, sizeof(BoxItem)) == 0;
}

// Which numbers does it have? Returns how many.

int CDecor::BoxGetRows(const BoxItem* pItem, int* pRow)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1, nb = 0;
	BOOL	bNest;

	if ( rank == -1 || !HasTimes(&m_moveObject[rank]) )  return 0;
	bNest = NestIs(pItem->type);
	if ( bNest || pItem->type == TYPE_TIMED )  pRow[nb++] = ROW_TIME;
	if ( pItem->type == TYPE_TIMED || ObjectGetWay(&m_moveObject[rank]) == 0 )  return nb;
	if ( !bNest )  pRow[nb++] = ROW_WAITSTART;
	pRow[nb++] = ROW_GO;
	if ( !bNest )  pRow[nb++] = ROW_WAITEND;
	pRow[nb++] = ROW_BACK;
	return nb;
}

BOOL CDecor::BoxHasSlime(const BoxItem* pItem, BOOL bSlime)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1;

	return rank != -1 && SlimeHas(pItem->type) && (bSlime || SlimeGet(&m_moveObject[rank]) != 0);
}

// Is it still there, with something to choose?

static BOOL IsBox(CDecor* pDecor, const BoxItem* pItem, BOOL bSlime)
{
	int		row[MAXROW];

	if ( pItem->kind == BOX_NONE )    return FALSE;
	if ( pItem->kind == BOX_BLOCK )   return pDecor->BoxGetValue(pItem, ROW_COLOR) != -1;
	if ( pItem->kind == BOX_TEXT )    return pDecor->BoxFind(pItem) != -1;
	return pDecor->BoxGetRows(pItem, row) != 0 || pDecor->BoxHasSlime(pItem, bSlime);
}

static int GetMost(const BoxItem* pItem, int row)
{
	if ( row == ROW_TIME )       return TIMEDMAX;
	if ( NestIs(pItem->type) )   return NESTSTEPMAX;
	if ( row == ROW_WAITEND && SlimeHas(pItem->type) )  return 999;		// the color is above it, see SlimeSet
	return STEPMAX;
}

static int GetLeast(int row)
{
	return (row == ROW_WAITSTART || row == ROW_WAITEND) ? 0 : 1;
}

// Seconds for ROW_TIME, otherwise steps

int CDecor::BoxGetValue(const BoxItem* pItem, int row)
{
	const MoveObject*	pObject;
	int					rank;

	if ( pItem->kind == BOX_BLOCK )
	{
		if ( !IsColorBlock(m_decor[pItem->cel.x][pItem->cel.y].icon) )  return -1;
		return (m_decor[pItem->cel.x][pItem->cel.y].icon-ICON_ENTER)%NBCUSTOMCOLOR;
	}
	rank = BoxFind(pItem);
	if ( rank == -1 )  return 0;
	pObject = &m_moveObject[rank];
	switch ( row )
	{
		case ROW_TIME:		return pObject->timeStopEnd;
		case ROW_WAITSTART:	return pObject->timeStopStart;
		case ROW_GO:		return pObject->stepAdvance;
		case ROW_WAITEND:	return SlimeGetStop(pObject);
		case ROW_BACK:		return pObject->stepRecede;
	}
	return SlimeGet(pObject);
}

void CDecor::BoxGetTitle(const BoxItem* pItem, char* pText)
{
	int		row[MAXROW], text = TX_BOXTIMES;

	if ( pItem->kind == BOX_BLOCK )           text = TX_BOXCOLOR;
	else if ( pItem->kind == BOX_TEXT )       text = TX_BOXTEXT;
	else if ( pItem->type == TYPE_TIMED )     text = TX_BOXTIMED;
	else if ( BoxGetRows(pItem, row) == 0 )   text = TX_BOXSLIME;
	else if ( pItem->type == TYPE_BLUPIHELICO || pItem->type == TYPE_BLUPITANK )  text = TX_BOXSHOOTER;
	LoadString(text, pText, 100);
}

// bNew: it is a step of its own for undo. A number that is being typed is only one step.

void CDecor::BoxSetValue(const BoxItem* pItem, int row, int value, const char* pText, BOOL bNew)
{
	MoveObject*	pObject;
	int			rank = (pItem->kind == BOX_BLOCK) ? -1 : BoxFind(pItem);

	if ( rank == -1 && (pItem->kind != BOX_BLOCK || BoxGetValue(pItem, row) == -1) )  return;
	if ( bNew )  UndoStroke();
	UndoBefore();
	if ( pItem->kind == BOX_BLOCK )
	{
		m_decor[pItem->cel.x][pItem->cel.y].icon += value - BoxGetValue(pItem, row);
		g_buildColor = value;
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
	if ( row == ROW_COLOR )
	{
		SlimeSet(pObject, value);
		g_buildSlime = value;
		UndoAfter(FALSE);
		return;
	}
	value = min(max(value, GetLeast(row)), GetMost(pItem, row));
	switch ( row )
	{
		case ROW_TIME:		pObject->timeStopEnd = value; break;
		case ROW_WAITSTART:	pObject->timeStopStart = value; break;
		case ROW_GO:		pObject->stepAdvance = value; break;
		case ROW_WAITEND:	SlimeSetStop(pObject, value); break;
		case ROW_BACK:		pObject->stepRecede = value; break;
	}
	if ( row != ROW_TIME )  AscenseurSynchro(rank);
	UndoAfter(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// The box

#define BOXWAIT		350			// ms until it appears
#define BOXWAITWAY	600			// the same for what moves: there is much of it in a level
#define BOXGAP		5			// above the item
#define BOXTIMEGAP	19			// above the seconds of a switch or a nest (CustomDrawInfo)
#define BOXNEAR		6			// the mouse can be so far from it
#define BOXEDGE		8
#define BOXHEAD		15			// of the title
#define BUTTONDIM	24
#define SWATCHDIM	22
#define SWATCHSTEP	26
#define TIMEWIDTH	140			// of a single number
#define ROWWIDTH	224			// of several ones, with what they are
#define ROWLABEL	112
#define ROWDIM		26
#define TEXTWIDTH	240			// of a line
#define MAXTYPED	6

#define COLOREDGE	RGB(255, 210, 60)

static struct
{
	BoxItem	item;
	POINT	anchor;			// above this place in the level
	RECT	rect;			// in the layer of the counters
	RECT	mouse;			// the mouse can be here: up to the item
	int		row[MAXROW];	// ROW_...
	int		nbRow;
	BOOL	bSlime;			// colors below them
	int		select;			// this row gets what is typed
	char	typed[MAXTYPED+1];	// the digits of a number
	BOOL	bTyping;
	BOOL	bPress;			// the button was pressed in it
	BoxItem	wait;			// the mouse is on this item...
	DWORD	time;			// ...since then
}
g_box;

BOOL BoxIsOpen()
{
	return g_box.item.kind != BOX_NONE;
}

BOOL BoxIsText()
{
	return g_box.item.kind == BOX_TEXT;
}

BOOL BoxIsTyping()
{
	return g_box.item.kind != BOX_NONE && g_box.bTyping;
}

void BoxClose()
{
	g_box.item.kind = BOX_NONE;
	g_box.wait.kind = BOX_NONE;
	g_box.bTyping   = FALSE;
	g_box.bPress    = FALSE;
}

static BOOL IsInside(RECT rect, POINT pos)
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

static int GetRowTop(int row)
{
	return g_box.rect.top+BOXEDGE-2+BOXHEAD+row*ROWDIM;
}

void CEvent::BoxPlace()
{
	char	text[SIGNTEXT+2], line[MAXLINE][100];
	POINT	view = m_pDecor->GetPosView(), screen = IsHud() ? GetHudDim() : g_viewDim, top, bottom, dim;

	g_box.nbRow  = m_pDecor->BoxGetRows(&g_box.item, g_box.row);
	g_box.bSlime = m_pDecor->BoxHasSlime(&g_box.item, m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME);
	g_box.select = min(max(g_box.select, 0), max(g_box.nbRow-1, 0));

	dim = POINT((g_box.nbRow > 1) ? ROWWIDTH : TIMEWIDTH, BOXHEAD+BUTTONDIM);
	if ( g_box.item.kind == BOX_BLOCK )  dim = POINT(max(NBCUSTOMCOLOR*SWATCHSTEP, 170), BOXHEAD+SWATCHDIM+2);
	if ( g_box.item.kind == BOX_OBJECT )
	{
		dim.y = BOXHEAD+g_box.nbRow*ROWDIM-((g_box.nbRow > 0) ? ROWDIM-BUTTONDIM : 0);
		if ( g_box.bSlime )
		{
			dim.x = max(NBSLIME*SWATCHSTEP, (g_box.nbRow > 0) ? dim.x : 0);
			dim.y += SWATCHDIM+2+((g_box.nbRow > 0) ? 4 : 0);
		}
	}
	if ( g_box.item.kind == BOX_TEXT )
	{
		m_pDecor->SignGetText(g_box.item.pos, text);
		strcat(text, "|");
		dim = POINT(TEXTWIDTH+10, BOXHEAD+GetLines(text, line, MAXLINE)*DIMTEXTY);
	}
	dim.x += 2*BOXEDGE;
	dim.y += 2*BOXEDGE-2;
	top    = ViewToHud(POINT(g_box.anchor.x+DIMOBJX/2-view.x, g_box.anchor.y-view.y));
	bottom = ViewToHud(POINT(0, g_box.anchor.y+DIMOBJY-view.y));
	g_box.rect.left = min(max(top.x-dim.x/2, 58), screen.x-dim.x-4);
	g_box.rect.top  = top.y-((g_box.nbRow > 0 && g_box.row[0] == ROW_TIME) ? BOXTIMEGAP : BOXGAP)-dim.y;
	if ( g_box.rect.top < 4 )  g_box.rect.top = bottom.y+BOXGAP;
	g_box.rect.right  = g_box.rect.left+dim.x;
	g_box.rect.bottom = g_box.rect.top+dim.y;
	g_box.mouse = g_box.rect;
	InflateRect(&g_box.mouse, BOXNEAR, BOXNEAR);
	if ( g_box.rect.top < top.y )  g_box.mouse.bottom = max(g_box.mouse.bottom, top.y);
}

static int GetRowAt(POINT pos)
{
	int		i;

	if ( pos.x < g_box.rect.left || pos.x >= g_box.rect.right )  return -1;
	for ( i=0 ; i<g_box.nbRow ; i++ )
	{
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
	POINT	view = m_pDecor->GetPosView(), pos = BuildGetMouse(), mouse = ViewToHud(pos), place = view+pos, anchor;
	BOOL	bSlime = (m_menuIndex == MENUCUSTOM && BuildGetItem() == CUSTOM_SLIME), bMoved = (last.x != pos.x || last.y != pos.y);
	BoxItem	item;
	int		row[MAXROW];

	last = pos;
	if ( !m_bMousePress )  g_box.bPress = FALSE;
	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || g_build.tool != TOOL_ITEM || g_build.drag != DRAG_NONE ||
		 m_pDecor->BuildIsLift() || (m_bMousePress && !g_box.bPress) )
	{
		BoxClose();
		return;
	}
	if ( g_box.item.kind != BOX_NONE )
	{
		if ( IsBox(m_pDecor, &g_box.item, bSlime) )
		{
			BoxPlace();
			if ( IsInside(g_box.mouse, mouse) )
			{
				if ( bMoved )  SelectRow(GetRowAt(mouse));
				return;
			}
			if ( IsInside(RECT(g_box.anchor.x, g_box.anchor.y, g_box.anchor.x+DIMOBJX, g_box.anchor.y+DIMOBJY), place) )  return;
			if ( g_box.item.kind == BOX_TEXT && g_box.bTyping )  return;
		}
		BoxClose();
	}
	if ( MouseOnButton(pos) || !m_pDecor->BoxGetAt(pos, bSlime, &item, &anchor) )
	{
		g_box.wait.kind = BOX_NONE;
		return;
	}
	if ( !IsSameItem(&item, &g_box.wait) )
	{
		g_box.wait = item;
		g_box.time = GetTickCount();
	}
	if ( !bNow && (int)(GetTickCount()-g_box.time) < ((m_pDecor->BoxGetRows(&item, row) > 1) ? BOXWAITWAY : BOXWAIT) )  return;
	g_box.item   = item;
	g_box.anchor = anchor;
	g_box.select = 0;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
	BoxPlace();
}

void CEvent::BoxSet(int row, int value, const char* pText)
{
	BOOL	bNew = !g_box.bTyping || pText == NULL;

	m_pDecor->BoxSetValue(&g_box.item, row, value, pText, bNew);
	BuildButtons();
}

static RECT GetTimeButton(int row, int way)
{
	int		x = (way > 0) ? g_box.rect.right-BOXEDGE-BUTTONDIM : g_box.rect.left+BOXEDGE+((g_box.nbRow > 1) ? ROWLABEL : 0), y = GetRowTop(row);

	return RECT(x, y, x+BUTTONDIM, y+BUTTONDIM);
}

static int GetNbSwatch()
{
	return (g_box.item.kind == BOX_BLOCK) ? NBCUSTOMCOLOR : g_box.bSlime ? NBSLIME : 0;
}

static RECT GetSwatch(int i)
{
	int		nb = GetNbSwatch();
	int		x = (g_box.rect.left+g_box.rect.right-nb*SWATCHSTEP)/2+(SWATCHSTEP-SWATCHDIM)/2+i*SWATCHSTEP, y = g_box.rect.bottom-BOXEDGE-SWATCHDIM;

	return RECT(x, y, x+SWATCHDIM, y+SWATCHDIM);
}

static int GetSwatchAt(POINT pos)
{
	int		i, nb = GetNbSwatch();

	for ( i=0 ; i<nb && !IsInside(GetSwatch(i), pos) ; i++ );
	return (i < nb) ? i : -1;
}

// The next round number of seconds

void CEvent::BoxStep(int row, int way)
{
	int		value = m_pDecor->BoxGetValue(&g_box.item, g_box.row[row]), step;

	if ( g_box.row[row] == ROW_TIME )  value += way;
	else
	{
		step = (value+way <= 2*STEPSECOND) ? STEPSECOND/10 : (value+way <= 10*STEPSECOND) ? STEPSECOND/2 : STEPSECOND;
		value = (way > 0) ? (value/step+1)*step : (value+step-1)/step*step-step;
	}
	g_box.select   = row;
	g_box.bTyping  = FALSE;
	g_box.typed[0] = 0;
	BoxSet(g_box.row[row], max(value, 0), NULL);
	BuildClick();
}

// Is the mouse in it? Then the level doesn't get what it does.

BOOL CEvent::BoxHasMouse(POINT pos)
{
	return g_box.item.kind != BOX_NONE && IsInside(g_box.rect, ViewToHud(pos));
}

BOOL CEvent::BoxPress(POINT pos, int key)
{
	int		i;

	if ( g_box.item.kind == BOX_NONE )  return FALSE;
	if ( !BoxHasMouse(pos) )
	{
		if ( g_box.item.kind != BOX_TEXT || !g_box.bTyping )  return FALSE;
		BoxClose();		// the text is ready
		return TRUE;
	}
	g_box.bPress = TRUE;
	pos = ViewToHud(pos);
	if ( key != MK_LBUTTON )  return TRUE;
	for ( i=0 ; i<g_box.nbRow ; i++ )
	{
		if ( IsInside(GetTimeButton(i, -1), pos) )  BoxStep(i, -1);
		if ( IsInside(GetTimeButton(i, 1), pos) )   BoxStep(i, 1);
	}
	SelectRow(GetRowAt(pos));
	i = GetSwatchAt(pos);
	if ( i != -1 && i != m_pDecor->BoxGetValue(&g_box.item, ROW_COLOR) )
	{
		BoxSet(ROW_COLOR, i, NULL);
		BuildClick();
	}
	return TRUE;
}

BOOL CEvent::BoxWheel(int turn)
{
	int		row = GetRowAt(ViewToHud(BuildGetMouse()));

	if ( g_box.item.kind != BOX_OBJECT || !BoxHasMouse(BuildGetMouse()) || row == -1 )  return FALSE;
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

static void WriteValue(char* pText, int row, int value)
{
	int		len;

	if ( row == ROW_TIME )
	{
		sprintf(pText, "%d", value);
		return;
	}
	sprintf(pText, "%d.%.2d", value/STEPSECOND, value%STEPSECOND*100/STEPSECOND);
	for ( len=strlen(pText) ; pText[len-1] == '0' ; len-- )  pText[len-1] = 0;
	if ( pText[len-1] == '.' )  pText[len-1] = 0;
}

static int ReadValue(const char* pText, int row)
{
	return (row == ROW_TIME) ? atoi(pText) : (int)(atof(pText)*STEPSECOND+0.5);
}

BOOL CEvent::BoxKeyNumber(WPARAM key)
{
	int		len = strlen(g_box.typed), row = g_box.row[g_box.select], digit;
	BOOL	bDot = (key == VK_OEM_PERIOD || key == VK_OEM_COMMA || key == VK_DECIMAL) && row != ROW_TIME;
	char*	pDot;

	digit = (key >= '0' && key <= '9') ? key-'0' : (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) ? key-VK_NUMPAD0 : -1;
	if ( digit == -1 && !bDot && key != VK_BACK )  return FALSE;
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
		if ( bDot )
		{
			if ( pDot != NULL )  return TRUE;
			if ( len == 0 )  g_box.typed[len++] = '0';
			g_box.typed[len++] = '.';
		}
		else
		{
			if ( pDot != NULL && strlen(pDot) > 2 )  return TRUE;				// two digits behind it
			if ( pDot == NULL && len == ((row == ROW_TIME) ? 2 : 3) )  len = 0;	// a new number
			if ( row == ROW_TIME && len == 0 && digit == 0 )  return TRUE;
			if ( len == 1 && g_box.typed[0] == '0' )  len = 0;
			g_box.typed[len++] = '0'+digit;
		}
		g_box.typed[len] = 0;
	}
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

	if ( m_phase != WM_PHASE_BUILD || IsTalking() || g_build.panel != PANEL_NONE )  return FALSE;
	// The keys 1 to 8 are also for the last items. So a box with several numbers must be there already.
	if ( (IsLetter(key) || key == VK_BACK) && m_pDecor->BoxGetAt(BuildGetMouse(), FALSE, &item, &anchor) && m_pDecor->BoxGetRows(&item, row) < 2 )  BoxUpdate(TRUE);
	if ( g_box.item.kind == BOX_NONE )  return FALSE;

	if ( key == VK_RETURN || (key == VK_ESCAPE && (g_box.bTyping || BoxHasMouse(BuildGetMouse()))) )
	{
		item = g_box.item;
		BoxClose();
		g_box.wait = item;			// it doesn't appear again at once
		g_box.time = GetTickCount()+3*BOXWAIT;
		return TRUE;
	}
	if ( g_box.nbRow > 1 && (key == VK_TAB || ((key == VK_DOWN || key == VK_UP) && (g_box.bTyping || BoxHasMouse(BuildGetMouse())))) )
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

static void DrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font)
{
	DrawText(pPixmap, POINT(x-GetTextWidth(pText, font)/2, y), pText, font);
}

static void DrawRow(CPixmap* pPixmap, int i, int value, POINT mouse, BOOL bCursor)
{
	static const int	label[] = { TX_BOXEACH, TX_BOXWAITSTART, TX_BOXGO, TX_BOXWAITEND, TX_BOXBACK };
	char	text[20], res[100];
	RECT	rect;
	int		way, x, y = GetRowTop(i), width;
	BOOL	bSelect = (i == g_box.select);

	if ( g_box.nbRow > 1 )
	{
		LoadString(label[g_box.row[i]], res, sizeof(res));
		DrawText(pPixmap, POINT(g_box.rect.left+BOXEDGE, y+4), res, bSelect ? FONTGOLD : FONTWHITE);
	}
	for ( way=-1 ; way<=1 ; way+=2 )
	{
		rect = GetTimeButton(i, way);
		pPixmap->FillPart(rect, IsInside(rect, mouse) ? COLOREDGE : RGB(120, 110, 90));
		InflateRect(&rect, -2, -2);
		pPixmap->FillPart(rect, RGB(40, 36, 30));
		DrawMiddle(pPixmap, (rect.left+rect.right)/2, (rect.top+rect.bottom-DIMTEXTY)/2+1, (char*)((way < 0) ? "-" : "+"), FONTGOLD);
	}
	if ( bSelect && g_box.bTyping )  strcpy(text, g_box.typed);
	else                             WriteValue(text, g_box.row[i], value);
	res[0] = 0;
	if ( g_box.nbRow == 1 )  LoadString(TX_BOXSECONDS, res, sizeof(res));
	width = GetTextWidth(text)+((res[0] != 0) ? GetTextWidth(res)+8 : 0);
	x = (GetTimeButton(i, -1).right+GetTimeButton(i, 1).left-width)/2;
	DrawText(pPixmap, POINT(x, y+3), text, FONTWHITE);
	x += GetTextWidth(text);
	if ( bSelect && bCursor )  DrawText(pPixmap, POINT(x, y+3), (char*)"|", FONTGOLD);
	if ( res[0] != 0 )  DrawText(pPixmap, POINT(x+8, y+3), res, FONTWHITE);
}

void CEvent::BoxDraw()
{
	char		text[SIGNTEXT+2], res[100], line[MAXLINE][100];
	POINT		mouse = ViewToHud(BuildGetMouse()), center;
	RECT		rect;
	COLORREF	color;
	int			i, nb, value;
	BOOL		bCursor = (GetTickCount()/400)%2 == 0;

	BoxUpdate(FALSE);
	if ( g_box.item.kind == BOX_NONE )  return;
	center = POINT((g_box.rect.left+g_box.rect.right)/2, g_box.rect.top+BOXEDGE-2);
	m_pPixmap->HudBegin();
	m_pPixmap->DrawPanel(g_box.rect, COLOREDGE, 236);
	m_pDecor->BoxGetTitle(&g_box.item, res);
	DrawMiddle(m_pPixmap, center.x, center.y, res, FONTLITTLE);

	nb    = GetNbSwatch();
	value = (nb > 0) ? m_pDecor->BoxGetValue(&g_box.item, ROW_COLOR) : 0;
	for ( i=0 ; i<nb ; i++ )
	{
		rect  = GetSwatch(i);
		color = (g_box.item.kind == BOX_BLOCK) ? CustomGetColor(i) : SlimeGetColor(i);
		m_pPixmap->FillPart(rect, (i == value) ? RGB(255, 255, 255) : (i == GetSwatchAt(mouse)) ? COLOREDGE : RGB(90, 82, 66));
		InflateRect(&rect, -2, -2);
		m_pPixmap->FillPart(rect, RGB(0, 0, 0));
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, color);
	}
	for ( i=0 ; i<g_box.nbRow ; i++ )  DrawRow(m_pPixmap, i, m_pDecor->BoxGetValue(&g_box.item, g_box.row[i]), mouse, bCursor);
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
