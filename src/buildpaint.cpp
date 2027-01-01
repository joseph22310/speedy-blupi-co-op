// BuildPaint.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "buildbox.h"
#include "cannon.h"
#include "colors.h"
#include "electric.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "hub.h"
#include "gravity.h"
#include "lightning.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "recolor.h"
#include "resource.h"
#include "teleport.h"
#include "text.h"
#include "view.h"

// Not in the original: another color for a block or an object, in the editor (see paint.h for how it is kept).
//
// When the mouse stays on something that can have another color, a small button appears on it. It opens a box with all colors.
// The next ones of the same item get this color too, until the player chooses another one, or the original color.

/////////////////////////////////////////////////////////////////////////////
// What the next one of an item gets. 0: its original color. For what has slime, it is the color of the slime (SlimeGet).

static DWORD	g_next[MENUCUSTOM+1][MAXNEXT];

DWORD NextGetPaint(int menu, int index)
{
	return (menu >= 0 && menu <= MENUCUSTOM && index >= 0 && index < MAXNEXT) ? g_next[menu][index] : 0;
}

void NextSetPaint(int menu, int index, DWORD paint)
{
	if ( menu >= 0 && menu <= MENUCUSTOM && index >= 0 && index < MAXNEXT )  g_next[menu][index] = paint;
}

int PaintGetChannel(BOOL bBig, int icon)
{
	return (bBig && icon != BIGMARINE) ? CHEXPLO : CHOBJECT;
}

BOOL PaintHasBlock(BOOL bBig, int icon)
{
	return icon != -1 && PaintGetRule(PaintGetChannel(bBig, icon), icon) != NULL;
}

BOOL PaintHasObject(const MoveObject* pObject)
{
	HubDoor	door;

	if ( pObject->type == TYPE_HUBDOOR )		// that of its picture
	{
		HubGetDoor(pObject, &door);
		return HubHasPaint(door.channel, door.icon);
	}
	if ( ObjectGetKind(pObject) != 0 )  return FALSE;
	if ( BodyHas(pObject->type) || pObject->type == TYPE_NPC )  return BodyCan();
	return SlimeHas(pObject->type) || PaintGetRule(ObjectGetChannel(pObject), ObjectGetIcon(pObject)) != NULL;
}

/////////////////////////////////////////////////////////////////////////////
// The edges of cheese and of caves. The editor puts them next to these blocks by itself (CDecor::AdaptMidBorder), so they have
// the color of the block that they belong to. The pencil can give them another one.

#define NBNEXT		4

static const POINT	table_next[NBNEXT] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };

enum { EDGE_NONE, EDGE_CHEESE, EDGE_CAVE };

static int GetEdge(int icon)
{
	if ( icon >= 264 && icon <= 282 )                 return EDGE_CHEESE;
	if ( icon >= 285 && icon <= 303 && icon != 301 )  return EDGE_CAVE;
	return EDGE_NONE;
}

static BOOL HasEdge(int edge, int icon)		// see CDecor::IsFromage and CDecor::IsGrotte
{
	if ( edge == EDGE_CHEESE )  return (icon >= 246 && icon <= 249) || icon == 339;
	if ( edge == EDGE_CAVE )    return icon == 284 || icon == 301 || icon == 337;
	return FALSE;
}

static DWORD GetColor(const Cellule* pCell)
{
	return CellGetPaint(pCell) & ~PAINT_KEEP;
}

static void SetColor(Cellule* pCell, DWORD paint)
{
	CellSetPaint(pCell, (paint & ~PAINT_KEEP) | (CellGetPaint(pCell) & PAINT_KEEP));
}

// The block that an edge belongs to: the one with this color, otherwise the first one. NULL: there is none.

static const Cellule* FindOwner(const Grid<Cellule>& decor, int x, int y, DWORD paint)
{
	const Cellule	*pFirst = NULL, *pCell;
	int				i, edge = GetEdge(decor[x][y].icon);

	for ( i=0 ; i<NBNEXT ; i++ )
	{
		if ( x+table_next[i].x < 0 || x+table_next[i].x >= decor.dimX || y+table_next[i].y < 0 || y+table_next[i].y >= decor.dimY )  continue;
		pCell = &decor[x+table_next[i].x][y+table_next[i].y];
		if ( !HasEdge(edge, pCell->icon) )  continue;
		if ( GetColor(pCell) == paint )  return pCell;
		if ( pFirst == NULL )  pFirst = pCell;
	}
	return pFirst;
}

// AdaptMidBorder has chosen the block of this cell. old: what was there before.

void CDecor::EdgeAppears(POINT cel, int old)
{
	Cellule*		pCell = &m_decor[cel.x][cel.y];
	const Cellule*	pOwner;

	if ( pCell->icon == -1 )  CellSetPaint(pCell, 0);
	if ( GetEdge(pCell->icon) == EDGE_NONE || GetEdge(pCell->icon) == GetEdge(old) )  return;
	pOwner = FindOwner(m_decor, cel.x, cel.y, PAINT_GHOST);		// that is no color: always the first one
	CellSetPaint(pCell, (pOwner == NULL) ? 0 : GetColor(pOwner));
}

// A block has been placed in this cell: its edges get its color.

void CDecor::EdgeSet(POINT cel, DWORD paint)
{
	POINT	next;
	int		i;

	for ( i=0 ; i<NBNEXT ; i++ )
	{
		next = cel+table_next[i];
		if ( IsValidCel(next) && HasEdge(GetEdge(m_decor[next.x][next.y].icon), m_decor[cel.x][cel.y].icon) )  SetColor(&m_decor[next.x][next.y], paint);
	}
}

// The level was like this before. An edge that had the color of its block, but this block is gone now or has another color: then
// the edge has another one, too.

void CDecor::EdgeFollow(const BuildState* pBefore)
{
	const Cellule	*pOld, *pOwner;
	Cellule*		pCell;
	int				x, y, edge;

	if ( !pBefore->decor.IsSameDim(m_decor) )  return;
	for ( x=0 ; x<g_celX ; x++ )
	{
		for ( y=0 ; y<g_celY ; y++ )
		{
			pCell = &m_decor[x][y];
			edge = GetEdge(pCell->icon);
			if ( edge == EDGE_NONE )  continue;
			pOld = &pBefore->decor[x][y];
			if ( GetEdge(pOld->icon) != edge || GetColor(pOld) != GetColor(pCell) )  continue;
			pOwner = FindOwner(m_decor, x, y, GetColor(pCell));
			if ( pOwner == NULL || GetColor(pOwner) == GetColor(pCell) )  continue;
			pOld = FindOwner(pBefore->decor, x, y, GetColor(pCell));
			if ( pOld != NULL && GetColor(pOld) == GetColor(pCell) )  SetColor(pCell, GetColor(pOwner));
		}
	}
}

// An item has just been placed in this cell. old, oldBig: the blocks that were there before.

void CDecor::PaintPlaced(POINT cel, int menu, int index, int old, int oldBig)
{
	DWORD		paint = NextGetPaint(menu, index);
	BuildItem	item, was;
	Cellule*	pCell;
	MoveObject*	pObject;
	BOOL		bItem;
	int			i, before;

	if ( !IsValidCel(cel) || (menu == MENUCUSTOM && (index == CUSTOM_SLIME || index == CUSTOM_GHOST)) )  return;
	for ( i=0 ; i<2 ; i++ )
	{
		pCell = (i == 0) ? &m_decor[cel.x][cel.y] : &m_bigDecor[cel.x][cel.y];
		if ( pCell->icon == -1 )  continue;
		before = (i == 0) ? old : oldBig;
		bItem = BuildFindBlock(i == 1, pCell->icon, &item) && item.menu == menu && item.index == index;
		if ( i == 0 && menu == MENUCUSTOM && KindGet(index) != NULL && KindGetLook(KindGet(index), pCell->icon) != -1 )  bItem = TRUE;
		if ( !bItem )		// it was there before, maybe it only has another look now. Or it is an edge
		{
			if ( pCell->icon == before || (i == 0 && GetEdge(pCell->icon) != EDGE_NONE) )  continue;
			if ( before != -1 && BuildFindBlock(i == 1, before, &was) && BuildFindBlock(i == 1, pCell->icon, &item) && was.menu == item.menu && was.index == item.index )  continue;
		}
		CellSetPaint(pCell, PaintHasBlock(i == 1, pCell->icon) ? paint : 0);
		if ( i == 0 && bItem )  EdgeSet(cel, paint);
		if ( i == 0 && bItem && LightningIsMaker(pCell->icon) && BodyCan() )  LightningSetLength(cel, (g_buildLightning == 0) ? LIGHTNINGUSUAL : g_buildLightning);
		if ( i == 0 && bItem && GravityIsMachine(pCell->icon) )  GravitySetLength(cel, (g_buildGravity == 0) ? GRAVITYMOST : g_buildGravity);
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( pObject->type == 0 || ObjectGetCel(pObject->posStart).x != cel.x || ObjectGetCel(pObject->posStart).y != cel.y )  continue;
		if ( !BuildFindObject(pObject, &item) || item.menu != menu || item.index != index )  continue;
		if ( BodyHas(pObject->type) )
		{
			ObjectSetPaint(pObject, BodyCan() ? paint : 0);
			SlimeSet(pObject, NextGetPaint(menu, index+NEXTSLIME));
			if ( FireHas(pObject->type) && TurnedCan() )  FireSet(pObject, g_buildFire);
		}
		else if ( SlimeHas(pObject->type) )  SlimeSet(pObject, paint);
		else if ( ObjectGetKind(pObject) == 0 )  ObjectSetPaint(pObject, PaintHasObject(pObject) ? paint : 0);
	}
}

/////////////////////////////////////////////////////////////////////////////
// The color of what the box is for

const Cellule* CDecor::GetCell(POINT cel, BOOL bBig)
{
	static const Cellule	none = { -1 };

	if ( !IsValidCel(cel) )  return &none;
	return bBig ? &m_bigDecor[cel.x][cel.y] : &m_decor[cel.x][cel.y];
}

Cellule* CDecor::BoxGetCell(const BoxItem* pItem)
{
	return pItem->bBig ? &m_bigDecor[pItem->cel.x][pItem->cel.y] : &m_decor[pItem->cel.x][pItem->cel.y];
}

BOOL CDecor::BoxHasPaint(const BoxItem* pItem)
{
	int		rank;

	if ( pItem->kind == BOX_PENCIL )  return TRUE;
	if ( pItem->kind == BOX_BLOCK )   return PaintHasBlock(pItem->bBig, BoxGetCell(pItem)->icon);
	if ( pItem->kind != BOX_OBJECT )  return FALSE;
	rank = BoxFind(pItem);
	return rank != -1 && (pItem->bSlime || PaintHasObject(&m_moveObject[rank]));
}

// Is this color the one of the slime?

static BOOL IsForSlime(const BoxItem* pItem)
{
	return SlimeHas(pItem->type) && (pItem->bSlime || !BodyHas(pItem->type));
}

// PAINT_ON with a color, 0 for the original one, or a small number: slime with one of the colors of SlimeGetColor.

DWORD CDecor::BoxGetPaint(const BoxItem* pItem)
{
	int		rank;

	if ( pItem->kind == BOX_PENCIL )  return PencilGetPaint();
	if ( pItem->kind == BOX_BLOCK )   return CellGetPaint(BoxGetCell(pItem)) & ~PAINT_KEEP;
	rank = BoxFind(pItem);
	if ( rank == -1 )  return 0;
	return IsForSlime(pItem) ? SlimeGet(&m_moveObject[rank]) : ObjectGetPaint(&m_moveObject[rank]);
}

// bNew: it is a step of its own for undo.

void CDecor::BoxSetPaint(const BoxItem* pItem, DWORD paint, BOOL bNew)
{
	BuildItem	item;
	Cellule*	pCell;
	int			rank;

	if ( pItem->kind == BOX_PENCIL )
	{
		PencilSetPaint(paint);
		return;
	}
	if ( !BoxHasPaint(pItem) )  return;
	rank = (pItem->kind == BOX_BLOCK) ? -1 : BoxFind(pItem);
	if ( bNew )  UndoStroke();
	UndoBefore();
	if ( rank == -1 )
	{
		pCell = BoxGetCell(pItem);
		CellSetPaint(pCell, paint | (CellGetPaint(pCell) & PAINT_KEEP));
		if ( BuildFindBlock(pItem->bBig, pCell->icon, &item) )  NextSetPaint(item.menu, item.index, paint);
		if ( !pItem->bBig && TeleIsOneWay(pCell->icon) )		// the next one is for this one
		{
			NextSetPaint(MENUCUSTOM, CUSTOM_ENTER, paint);
			NextSetPaint(MENUCUSTOM, CUSTOM_EXIT, paint);
		}
	}
	else if ( pItem->bSlime )
	{
		SlimeSet(&m_moveObject[rank], paint);
		if ( BuildFindObject(&m_moveObject[rank], &item) )  NextSetPaint(item.menu, item.index+NEXTSLIME, paint);
	}
	else if ( IsForSlime(pItem) )
	{
		SlimeSet(&m_moveObject[rank], 0);
		if ( BuildFindObject(&m_moveObject[rank], &item) )  NextSetPaint(item.menu, item.index, paint);
		SlimeSet(&m_moveObject[rank], paint);
		if ( paint != 0 )  g_buildSlime = paint;
	}
	else
	{
		ObjectSetPaint(&m_moveObject[rank], paint);
		if ( BuildFindObject(&m_moveObject[rank], &item) )  NextSetPaint(item.menu, item.index, paint);
	}
	UndoAfter(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// Colors: 0xRRGGBB, and how one chooses them (hue 0...6, how strong 0...1, how bright 0...1)

struct Hsv
{
	double	h, s, v;
};

static DWORD FromHsv(Hsv color)
{
	double	part[3], low = color.v*(1-color.s), h;
	int		i;

	for ( i=0 ; i<3 ; i++ )		// red is at 0, green at 2, blue at 4
	{
		h = fabs(color.h-2*i);
		if ( h > 3 )  h = 6-h;
		part[i] = low + (color.v-low)*min(max(2-h, 0.0), 1.0);
	}
	return (DWORD)(part[0]*255+0.5)<<16 | (DWORD)(part[1]*255+0.5)<<8 | (DWORD)(part[2]*255+0.5);
}

// What can't be seen (the hue of gray) stays as it is.

static void ToHsv(DWORD rgb, Hsv* pColor)
{
	double	r = (rgb>>16 & 0xFF)/255.0, g = (rgb>>8 & 0xFF)/255.0, b = (rgb & 0xFF)/255.0, top = max(r, max(g, b)), low = min(r, min(g, b));

	pColor->v = top;
	if ( top == 0 )  return;
	pColor->s = (top-low)/top;
	if ( top == low )  return;
	if ( top == r )       pColor->h = (g-b)/(top-low);
	else if ( top == g )  pColor->h = 2+(b-r)/(top-low);
	else                  pColor->h = 4+(r-g)/(top-low);
	if ( pColor->h < 0 )  pColor->h += 6;
}

static COLORREF ToRef(DWORD rgb)
{
	return RGB(rgb>>16 & 0xFF, rgb>>8 & 0xFF, rgb & 0xFF);
}

static DWORD FromRef(COLORREF color)
{
	return GetRValue(color)<<16 | GetGValue(color)<<8 | GetBValue(color);
}

/////////////////////////////////////////////////////////////////////////////
// The box with the colors

#define FIELDDX		130			// to the right: how strong, up: how bright
#define FIELDDY		84
#define HUEDY		12
#define RIGHTX		140			// what is at the right of it
#define ROWDY		20
#define NBSWATCH	12
#define COLORDX		(NBSWATCH*18-2)
#define HUEY		(FIELDDY+5)
#define SWATCHY		(HUEY+HUEDY+7)
#define LASTY		(SWATCHY+18)
#define RESETY		(LASTY+22)
#define RESETDY		20

enum { DRAG_NOTHING, DRAG_FIELD, DRAG_HUE };

static const DWORD	table_swatch[NBSWATCH] =
{
	0xE82818, 0xF88018, 0xF8D820, 0x88D028, 0x209838, 0x20B8A8, 0x48B8F8, 0x2848D8, 0x9038D8, 0xF870B8, 0xF8F8F8, 0x383840
};

static Hsv		g_color;				// what is shown
static DWORD	g_shown = 0;			// the paint that it belongs to
static DWORD	g_set = 0;				// the same, as he has chosen it: an enemy with two colors only has BodyRound of it
static BOOL		g_bShown = FALSE;
static int		g_drag = DRAG_NOTHING;
static DWORD	g_last[NBSWATCH];		// what the player has chosen before: PAINT_ON | color
static DWORD	g_field[FIELDDX*FIELDDY];
static double	g_fieldHue = -1;

POINT ColorGetDim()
{
	return POINT(COLORDX, BOXHEAD+2+RESETY+RESETDY);
}

RECT ColorGetRect(int x, int y, int dx, int dy)
{
	x += g_box.rect.left+BOXEDGE;
	y += g_box.rect.top+BOXEDGE-2+BOXHEAD+2;
	return RECT(x, y, x+dx, y+dy);
}

RECT ColorGetRow(int row)
{
	return ColorGetRect(RIGHTX, row*ROWDY, COLORDX-RIGHTX, ROWDY-2);
}

static RECT GetSwatch(int i)
{
	return ColorGetRect(i%NBSWATCH*18, (i < NBSWATCH) ? SWATCHY : LASTY, 16, 16);
}

RECT ColorGetSwatch(int i)
{
	return GetSwatch(i);
}

// While the tutorial shows something, what it chooses isn't what the player has chosen (buildtour.h).

void PaintTour(int what)
{
	static DWORD	next[MENUCUSTOM+1][MAXNEXT], last[NBSWATCH];

	if ( what == TOUR_KEEP )
	{
		memcpy(next, g_next, sizeof(next));
		memcpy(last, g_last, sizeof(last));
	}
	if ( what == TOUR_CLEAN )
	{
		ZeroMemory(g_next, sizeof(g_next));
		ZeroMemory(g_last, sizeof(g_last));
	}
	if ( what == TOUR_BACK )
	{
		memcpy(g_next, next, sizeof(next));
		memcpy(g_last, last, sizeof(last));
	}
}

#define PIPETTEDX	30

RECT ColorGetPipette()
{
	return ColorGetRect(COLORDX-PIPETTEDX, 3*ROWDY+4, PIPETTEDX, HUEY+HUEDY-3*ROWDY-4);
}

static RECT GetReset()
{
	return ColorGetRect(0, RESETY, COLORDX, RESETDY);
}

static DWORD GetRgb()
{
	return FromHsv(g_color);
}

int ColorGetPart(int row)
{
	return GetRgb() >> 8*(ROW_BLUE-row) & 0xFF;
}

// The next box begins with the color that its item has. This one is kept for later.

void ColorKeep(DWORD paint)
{
	int		i;

	if ( !(paint & PAINT_ON) )  return;
	for ( i=0 ; i<NBSWATCH ; i++ )
	{
		if ( (paint & 0xFFFFFF) == table_swatch[i] || paint == BodyRound(table_swatch[i]) )  return;
	}
	for ( i=0 ; i<NBSWATCH-1 && g_last[i] != paint && (g_last[i] == 0 || BodyRound(g_last[i]) != paint) ; i++ );
	if ( g_last[i] != 0 && BodyRound(g_last[i]) == paint )  paint = g_last[i];
	memmove(&g_last[1], &g_last[0], i*sizeof(DWORD));
	g_last[0] = paint;
}

static void KeepLast()
{
	if ( g_bShown )  ColorKeep(g_set);
}

void ColorClose()
{
	if ( g_box.view == VIEW_COLOR )  KeepLast();
	g_bShown = FALSE;
	g_drag   = DRAG_NOTHING;
	PickClose();
}

// It can have changed in the meantime: undo, or somebody else.

void CEvent::ColorUpdate()
{
	DWORD	paint = m_pDecor->BoxGetPaint(&g_box.item);

	if ( g_bShown && paint == g_shown )  return;
	g_bShown = TRUE;
	g_shown  = g_set = paint;
	if ( paint & PAINT_ON )  ToHsv(paint & 0xFFFFFF, &g_color);
	else                     ToHsv(m_pDecor->BoxGetUsual(&g_box.item), &g_color);
}

// What the original color looks like, more or less

DWORD CDecor::BoxGetUsual(const BoxItem* pItem)
{
	const Cellule*	pCell;
	int				rank;
	HubDoor			door;

	if ( pItem->kind == BOX_PENCIL )  return PencilGetLast();
	if ( pItem->kind == BOX_BLOCK )
	{
		pCell = BoxGetCell(pItem);
		return m_pPixmap->PaintGetUsual(PaintGetChannel(pItem->bBig, pCell->icon), pCell->icon);
	}
	rank = BoxFind(pItem);
	if ( rank == -1 )  return 0;
	if ( IsForSlime(pItem) )  return FromRef(SlimeGetColor(BoxGetPaint(pItem)));
	if ( pItem->type == TYPE_NPC )  return FromRef(GetBlupiColor(0));
	if ( HubGetAt(rank, &door) )
	{
		if ( HubHasSlime(door.channel, door.icon) )  return FromRef(SlimeGetColor(0));
		if ( door.channel == CHBLUPI || (door.channel >= CHBLUPI1 && door.channel <= CHBLUPI3) )  return FromRef(GetBlupiColor((door.channel == CHBLUPI) ? 0 : door.channel-CHBLUPI1+1));
		return m_pPixmap->PaintGetUsual(door.channel, door.icon);
	}
	if ( BodyHas(pItem->type) && pItem->type != TYPE_CANNON )  return FromRef(GetBlupiColor(m_moveObject[rank].channel-CHBLUPI1+1));
	return m_pPixmap->PaintGetUsual(m_moveObject[rank].channel, ObjectGetIcon(&m_moveObject[rank]));
}

void CEvent::ColorSet(DWORD paint, BOOL bNew)
{
	if ( paint == g_set && !bNew )  return;
	g_shown = g_set = paint;
	m_pDecor->BoxSetPaint(&g_box.item, paint, bNew);
	if ( (paint & PAINT_ON) && m_pDecor->BoxGetPaint(&g_box.item) == BodyRound(paint) )  g_shown = BodyRound(paint);	// else the hue would jump
	BuildButtons();
}

// Red, green or blue has been typed.

void CEvent::ColorSetPart(int row, int value, BOOL bNew)
{
	int		shift = 8*(ROW_BLUE-row);
	DWORD	rgb = (GetRgb() & ~(0xFF<<shift)) | min(max(value, 0), 255)<<shift;

	ToHsv(rgb, &g_color);
	ColorSet(PAINT_ON|rgb, bNew);
}

static double GetPart(int pos, int from, int to)
{
	return min(max((double)(pos-from)/(to-1-from), 0.0), 1.0);
}

static void SetFromMouse(POINT pos)
{
	RECT	field = ColorGetRect(0, 0, FIELDDX, FIELDDY);

	if ( g_drag == DRAG_HUE )
	{
		g_color.h = 5.999*GetPart(pos.x, field.left, field.right);
		return;
	}
	g_color.s = GetPart(pos.x, field.left, field.right);
	g_color.v = 1-GetPart(pos.y, field.top, field.bottom);
}

static int GetSwatchAt(POINT pos)
{
	int		i;

	for ( i=0 ; i<2*NBSWATCH && !BoxIsInside(GetSwatch(i), pos) ; i++ );
	return (i < NBSWATCH || (i < 2*NBSWATCH && g_last[i-NBSWATCH] != 0)) ? i : -1;
}

// pos: in the layer of the counters, like g_box.rect.

void CEvent::ColorPress(POINT pos)
{
	int		i = GetSwatchAt(pos);
	DWORD	rgb;

	g_box.bTyping = FALSE;
	if ( BoxIsInside(ColorGetPipette(), pos) )
	{
		PickTurn();
		BuildClick();
		return;
	}
	if ( BoxIsInside(ColorGetRect(0, 0, FIELDDX, FIELDDY), pos) )  g_drag = DRAG_FIELD;
	if ( BoxIsInside(ColorGetRect(0, HUEY-2, FIELDDX, HUEDY+4), pos) )  g_drag = DRAG_HUE;
	if ( g_drag != DRAG_NOTHING )
	{
		SetFromMouse(pos);
		ColorSet(PAINT_ON|GetRgb(), TRUE);
		return;
	}
	if ( i != -1 )
	{
		KeepLast();
		rgb = ((i < NBSWATCH) ? table_swatch[i] : g_last[i-NBSWATCH]) & 0xFFFFFF;
		ToHsv(rgb, &g_color);
		ColorSet(PAINT_ON|rgb, TRUE);
		BuildClick();
	}
	if ( BoxIsInside(GetReset(), pos) )
	{
		KeepLast();
		ColorSet(0, TRUE);
		g_bShown = FALSE;
		ColorUpdate();
		BuildClick();
	}
}

// The pipette has found this one.

void CEvent::ColorTake(DWORD rgb)
{
	KeepLast();
	ToHsv(rgb, &g_color);
	ColorSet(PAINT_ON|rgb, TRUE);
	BuildClick();
}

// The mouse moves with its button pressed. Returns FALSE if it isn't about the color.

BOOL CEvent::ColorDrag(POINT pos, BOOL bPressed)
{
	if ( g_drag == DRAG_NOTHING )  return FALSE;
	if ( !bPressed || g_box.view != VIEW_COLOR || g_box.item.kind == BOX_NONE )
	{
		g_drag = DRAG_NOTHING;
		return FALSE;
	}
	SetFromMouse(ViewToHud(pos));
	ColorSet(PAINT_ON|GetRgb(), FALSE);
	return TRUE;
}

BOOL ColorIsDrag()
{
	return g_drag != DRAG_NOTHING;
}

static void DrawEdge(CPixmap* pPixmap, RECT rect, COLORREF color)
{
	InflateRect(&rect, 1, 1);
	pPixmap->FillPart(rect, color);
}

static void DrawSpot(CPixmap* pPixmap, int x, int y, COLORREF color)
{
	pPixmap->FillPart(RECT(x-4, y-4, x+5, y+5), RGB(0, 0, 0));
	pPixmap->FillPart(RECT(x-3, y-3, x+4, y+4), RGB(255, 255, 255));
	pPixmap->FillPart(RECT(x-2, y-2, x+3, y+3), color);
}

void CEvent::ColorDraw(POINT mouse, BOOL bCursor)
{
	static const int	label[3] = { TX_BOXRED, TX_BOXGREEN, TX_BOXBLUE };
	DWORD	hue[FIELDDX];
	char	text[100];
	RECT	rect;
	Hsv		color;
	int		i, x, y;
	BOOL	bReset;

	ColorUpdate();
	bReset = !(g_shown & PAINT_ON);
	if ( g_fieldHue != g_color.h )
	{
		g_fieldHue = g_color.h;
		color.h = g_color.h;
		for ( y=0 ; y<FIELDDY ; y++ )
		{
			for ( x=0 ; x<FIELDDX ; x++ )
			{
				color.s = (double)x/(FIELDDX-1);
				color.v = 1-(double)y/(FIELDDY-1);
				g_field[y*FIELDDX+x] = FromHsv(color);
			}
		}
	}
	rect = ColorGetRect(0, 0, FIELDDX, FIELDDY);
	DrawEdge(m_pPixmap, rect, RGB(12, 10, 8));
	m_pPixmap->DrawPicture(g_field, POINT(FIELDDX, FIELDDY), rect);
	DrawSpot(m_pPixmap, rect.left+(int)(g_color.s*(FIELDDX-1)+0.5), rect.top+(int)((1-g_color.v)*(FIELDDY-1)+0.5), ToRef(GetRgb()));

	color.s = color.v = 1;
	for ( x=0 ; x<FIELDDX ; x++ )
	{
		color.h = 5.999*x/(FIELDDX-1);
		hue[x]  = FromHsv(color);
	}
	rect = ColorGetRect(0, HUEY, FIELDDX, HUEDY);
	DrawEdge(m_pPixmap, rect, RGB(12, 10, 8));
	for ( y=rect.top ; y<rect.bottom ; y++ )  m_pPixmap->DrawPicture(hue, POINT(FIELDDX, 1), RECT(rect.left, y, rect.right, y+1));
	color.h = g_color.h;
	DrawSpot(m_pPixmap, rect.left+(int)(g_color.h/5.999*(FIELDDX-1)+0.5), (rect.top+rect.bottom)/2, ToRef(FromHsv(color)));

	for ( i=0 ; i<3 ; i++ )
	{
		rect = ColorGetRow(i);
		LoadString(label[i], text, sizeof(text));
		DrawText(m_pPixmap, POINT(rect.left, rect.top+1), text, (i == g_box.select) ? FONTGOLD : FONTWHITE);
		rect.left = rect.right-32;
		m_pPixmap->FillPart(rect, (i == g_box.select) ? COLOREDGE : RGB(120, 110, 90));
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, RGB(40, 36, 30));
		if ( i == g_box.select && g_box.bTyping )  sprintf(text, "%s%s", g_box.typed, bCursor ? "|" : "");
		else                                       sprintf(text, "%d", ColorGetPart(ROW_RED+i));
		DrawText(m_pPixmap, POINT(rect.left+3, rect.top), text, FONTWHITE);
	}
	rect = ColorGetRect(RIGHTX, 3*ROWDY+4, COLORDX-RIGHTX-PIPETTEDX-4, HUEY+HUEDY-3*ROWDY-4);
	DrawEdge(m_pPixmap, rect, RGB(12, 10, 8));
	m_pPixmap->FillPart(rect, ToRef(GetRgb()));
	rect = ColorGetPipette();
	m_pPixmap->FillPart(rect, (PickIsColor() || BoxIsInside(rect, mouse)) ? COLOREDGE : RGB(120, 110, 90));
	InflateRect(&rect, PickIsColor() ? -2 : -1, PickIsColor() ? -2 : -1);
	m_pPixmap->FillPart(rect, PickIsColor() ? RGB(110, 98, 74) : RGB(78, 70, 54));
	InflateRect(&rect, PickIsColor() ? -1 : -2, 0);
	m_pPixmap->PaintSmall(CHBUTTON, IC_BT_PICK+6, rect, 0, 0);

	for ( i=0 ; i<2*NBSWATCH ; i++ )
	{
		rect = GetSwatch(i);
		if ( i >= NBSWATCH && g_last[i-NBSWATCH] == 0 )
		{
			m_pPixmap->FillPart(rect, RGB(60, 54, 44));
			InflateRect(&rect, -1, -1);
			m_pPixmap->FillPart(rect, RGB(40, 36, 30));
			continue;
		}
		m_pPixmap->FillPart(rect, (i == GetSwatchAt(mouse)) ? RGB(255, 255, 255) : RGB(12, 10, 8));
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, ToRef(((i < NBSWATCH) ? table_swatch[i] : g_last[i-NBSWATCH]) & 0xFFFFFF));
	}

	rect = GetReset();
	m_pPixmap->FillPart(rect, BoxIsInside(rect, mouse) ? COLOREDGE : RGB(120, 110, 90));
	InflateRect(&rect, -2, -2);
	m_pPixmap->FillPart(rect, RGB(40, 36, 30));
	LoadString(TX_BOXRESET, text, sizeof(text));
	BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, (rect.top+rect.bottom-DIMTEXTY)/2+1, text, bReset ? FONTGOLD : FONTWHITE);
}

/////////////////////////////////////////////////////////////////////////////
// The small button

RECT ChipGetRect()
{
	return (g_box.view == VIEW_CHIP) ? g_box.rect : g_box.chip;
}

void ChipDraw(CPixmap* pPixmap, POINT mouse)
{
	ChipDrawAt(pPixmap, ChipGetRect(), mouse);
}

void ChipDrawAt(CPixmap* pPixmap, RECT rect, POINT mouse)
{
	static const COLORREF	color[4] = { RGB(235, 60, 45), RGB(250, 210, 50), RGB(60, 180, 80), RGB(70, 130, 240) };
	RECT	part;
	int		i, dx, dy;
	BOOL	bOver = BoxIsInside(rect, mouse);

	pPixmap->FillPart(rect, RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, bOver ? RGB(255, 255, 255) : COLOREDGE);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	dx = (rect.right-rect.left+1)/2;
	dy = (rect.bottom-rect.top+1)/2;
	for ( i=0 ; i<4 ; i++ )
	{
		part.left   = rect.left+i%2*dx;
		part.top    = rect.top+i/2*dy;
		part.right  = min(part.left+dx, rect.right);
		part.bottom = min(part.top+dy, rect.bottom);
		pPixmap->FillPart(part, color[i]);
	}
}
