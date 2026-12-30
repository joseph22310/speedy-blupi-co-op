// BuildPencil.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "buildbox.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "recolor.h"
#include "resource.h"
#include "settings.h"
#include "text.h"
#include "view.h"

// Not in the original: a pencil for the editor. The player chooses a color, and everything that he clicks on gets it, if it can
// have another color (see buildpaint.cpp). The right button gives it its original color again.
//
// - Usually, it is only what is under the mouse, also while the mouse moves with its button pressed.
// - Or it is everything of the same kind that is connected with it, but not farther away than the range. A frame shows what
//   that is before he clicks.
// - With Shift, it is all that is in a rectangle.
// - The middle button takes the color of what is under the mouse.
//
// Its panel is next to the buttons at the lower right. It is the same box as the one above an item (BOX_PENCIL), so the colors
// are chosen in the same way.

#define PAINTUSUAL		0xE82818
#define RANGEUSUAL		10
#define RANGEMAX		999
#define TOOLSLEFT		502			// of the buttons at the lower right, see GetButtonPos
#define PANELRIGHT		10			// from them
#define PANELBOTTOM		36			// above the name of the level
#define PANELROOM		440			// if the picture isn't so high, the panel is small at first
#define BARDY			24
#define MODEDY			22
#define ROWGAP			6
#define STEPLINE		12			// the mouse is so fast that it doesn't come to each cell
#define FRAMETIME		200			// ms: somebody else can have changed something there

static BOOL		g_bRead = FALSE;	// have the settings been read?
static DWORD	g_paint;			// PAINT_ON | color, or 0: the original one
static DWORD	g_rgb;				// the last one that wasn't the original one
static BOOL		g_bAll;
static int		g_range;
static int		g_open = -1;		// are the colors shown, or only the one that he has? -1: not yet known
static BOOL		g_bPress = FALSE;	// the button of the mouse has been pressed in the level
static BOOL		g_bRight;
static POINT	g_from;				// the mouse was here then

/////////////////////////////////////////////////////////////////////////////
// What the player has chosen. It stays for the next time.

static void ReadChoice()
{
	int		paint = GetSetting(SET_PENCILCOLOR), range = GetSetting(SET_PENCILRANGE);

	if ( g_bRead )  return;
	g_bRead = TRUE;
	g_paint = (paint == NOSETTING) ? PAINT_ON|PAINTUSUAL : (paint & PAINT_ON) ? paint & (PAINT_ON|0xFFFFFF) : 0;
	g_rgb   = (g_paint != 0) ? g_paint & 0xFFFFFF : PAINTUSUAL;
	g_bAll  = (GetSetting(SET_PENCILALL) == TRUE);
	g_range = (range == NOSETTING) ? RANGEUSUAL : min(max(range, 1), RANGEMAX);
}

static void WriteChoice()
{
	if ( !g_bRead )  return;
	if ( GetSetting(SET_PENCILCOLOR) != (int)g_paint )  SetSetting(SET_PENCILCOLOR, g_paint);
	if ( GetSetting(SET_PENCILALL) != g_bAll )          SetSetting(SET_PENCILALL, g_bAll);
	if ( GetSetting(SET_PENCILRANGE) != g_range )       SetSetting(SET_PENCILRANGE, g_range);
}

DWORD PencilGetPaint()
{
	ReadChoice();
	return g_paint;
}

DWORD PencilGetLast()
{
	ReadChoice();
	return g_rgb;
}

void PencilSetPaint(DWORD paint)
{
	ReadChoice();
	g_paint = paint;
	if ( paint != 0 )  g_rgb = paint & 0xFFFFFF;
}

int PencilGetRange()
{
	ReadChoice();
	return g_range;
}

void PencilSetRange(int range)
{
	g_range = min(max(range, 1), RANGEMAX);
}

// The next round number

int PencilStepRange(int range, int way)
{
	int		last = range+min(way, 0), step = (last < 20) ? 1 : (last < 100) ? 5 : 50;

	return min((way > 0) ? (range/step+1)*step : (range+step-1)/step*step-step, RANGEMAX);
}

BOOL PencilIsOpen()
{
	return g_open == TRUE;
}

// While the tutorial shows something, what it chooses isn't what the player has chosen (buildtour.h). The panel is small then:
// there must be room for the rest.

void PencilTour(int what)
{
	static DWORD	paint, rgb;
	static int		range, open;
	static BOOL		bAll;

	if ( what == TOUR_KEEP )
	{
		ReadChoice();
		paint = g_paint;
		rgb   = g_rgb;
		bAll  = g_bAll;
		range = g_range;
		open  = g_open;
		return;
	}
	g_bPress = FALSE;
	g_paint = (what == TOUR_BACK) ? paint : PAINT_ON|PAINTUSUAL;
	g_rgb   = (what == TOUR_BACK) ? rgb   : PAINTUSUAL;
	g_bAll  = (what == TOUR_BACK) ? bAll  : FALSE;
	g_range = (what == TOUR_BACK) ? range : RANGEUSUAL;
	g_open  = (what == TOUR_BACK) ? open  : FALSE;
}

void PencilLeave()
{
	g_bPress = FALSE;
	WriteChoice();
}

/////////////////////////////////////////////////////////////////////////////
// What gets the color

static Grid<BYTE>	g_found;		// these cells are connected with the first one
static Grid<int>	g_first;		// the first object of this kind in a cell, or -1...
static int			g_next[MAXMOVEOBJECT];	// ...and the one after it
static Grid<int>	g_list;			// the cells that have been found: x*dimY+y
static int			g_nbFound = 0;
static RECT			g_reach;		// these cells were looked at
static BoxItem		g_start;		// from where...
static int			g_startRange = -1;	// ...and how far
static DWORD		g_startTime;

#define MAXKNOWN	1024

struct Kind
{
	BOOL		bBig;
	int			icon;
	int			material;
	BOOL		bItem;				// is it an item of the menus?
	BuildItem	item;
	char		known[MAXKNOWN];	// for each block: 1 -> it is one of these, -1 -> it isn't
};

// What it is made of. All slime is one kind, also what is a trap or hangs from above. It is the same for stone, metal and all
// the others with their edges, corners and slopes: they have one rule for their color, or several with the same sample.

#define TECHNICAL		5			// their sample...
#define TECHNICALLAST	29			// ...and their last block. The next ones are machines with the same blue: fans, springs...
#define TECHNICALMORE	73

static int GetMaterial(int channel, int icon)
{
	const PaintRule*	pRule = PaintGetRule(channel, icon);

	if ( pRule == NULL )  return -1;
	if ( channel == CHOBJECT && pRule->sample == TECHNICAL && icon > TECHNICALLAST && icon != TECHNICALMORE )  return -1;
	return pRule->sample;
}

static BOOL IsSameKind(const Kind* pKind, int icon)
{
	BuildItem	item;

	if ( !PaintHasBlock(pKind->bBig, icon) )  return FALSE;
	if ( icon == pKind->icon )  return TRUE;
	if ( pKind->material != -1 && GetMaterial(PaintGetChannel(pKind->bBig, icon), icon) == pKind->material )  return TRUE;
	return pKind->bItem && BuildFindBlock(pKind->bBig, icon, &item) && item.menu == pKind->item.menu && item.index == pKind->item.index;
}

static BOOL IsKind(Kind* pKind, int icon)
{
	if ( icon < 0 )  return FALSE;
	if ( icon >= MAXKNOWN )  return IsSameKind(pKind, icon);
	if ( pKind->known[icon] == 0 )  pKind->known[icon] = IsSameKind(pKind, icon) ? 1 : -1;
	return pKind->known[icon] == 1;
}

// A lift is made of a block. Everything else is the same item, or it only looks a bit different.

static BOOL IsSameObjectKind(const MoveObject* pA, const MoveObject* pB)
{
	BuildItem	a, b;
	int			material = GetMaterial(pA->channel, pA->icon);

	if ( pA->type == pB->type && pA->channel == pB->channel )
	{
		if ( pA->icon == pB->icon || (material != -1 && material == GetMaterial(pB->channel, pB->icon)) )  return TRUE;
	}
	if ( pA->type == TYPE_ASCENSEUR || pB->type == TYPE_ASCENSEUR )  return FALSE;
	return BuildFindObject(pA, &a) && BuildFindObject(pB, &b) && a.menu == b.menu && a.index == b.index;
}

static BOOL HasPaint(const MoveObject* pObject)
{
	return PaintHasObject(pObject);
}

static void PutPaint(MoveObject* pObject, DWORD paint)
{
	if ( SlimeHas(pObject->type) && !BodyHas(pObject->type) )  SlimeSet(pObject, paint);
	else                            ObjectSetPaint(pObject, paint);
}

static void PutPaint(Cellule* pCell, DWORD paint)
{
	CellSetPaint(pCell, paint | (CellGetPaint(pCell) & PAINT_KEEP));
}

// What is under the mouse. If the first thing there can't have another color, it is the block behind it.

BOOL CDecor::PencilGetAt(POINT pos, BoxItem* pItem, POINT* pAnchor)
{
	POINT	view = GetPosView();

	if ( BoxGetAt(pos, FALSE, TRUE, pItem, pAnchor) && BoxHasPaint(pItem) )  return TRUE;
	if ( !ViewHasPos(pos) )  return FALSE;
	return BoxGetBlockAt(POINT((view.x+pos.x)/DIMOBJX, (view.y+pos.y)/DIMOBJY), TRUE, pItem, pAnchor) && BoxHasPaint(pItem);
}

void CDecor::PencilPut(const BoxItem* pItem, DWORD paint)
{
	int		rank = (pItem->kind == BOX_OBJECT) ? BoxFind(pItem) : -1;

	if ( pItem->kind == BOX_BLOCK )  PutPaint(BoxGetCell(pItem), paint);
	else if ( rank != -1 )           PutPaint(&m_moveObject[rank], paint);
}

// Is there something of this kind in the cell?

BOOL CDecor::PencilIsIn(const BoxItem* pItem, void* pKind, POINT cel)
{
	if ( cel.x < g_reach.left || cel.x >= g_reach.right || cel.y < g_reach.top || cel.y >= g_reach.bottom )  return FALSE;
	if ( pItem->kind == BOX_OBJECT )  return g_first[cel.x][cel.y] != -1;
	return IsKind((Kind*)pKind, GetCell(cel, pItem->bBig)->icon);
}

// Finds everything that is connected with it. Things are connected if they are next to each other: not only at a corner.

void CDecor::PencilConnect(const BoxItem* pItem, int range, BOOL bNow)
{
	static Kind	kind;
	POINT		cel = pItem->cel, at;
	RECT		all = RECT(0, 0, g_celX, g_celY);
	MoveObject*	pObject;
	int			i, x, y, dx, dy, rank = -1, far_ = 1;

	if ( !bNow && g_startRange == range && memcmp(&g_start, pItem, sizeof(BoxItem)) == 0 && GetTickCount()-g_startTime < FRAMETIME )  return;
	g_start      = *pItem;
	g_startRange = range;
	g_startTime  = GetTickCount();
	g_nbFound    = 0;

	if ( pItem->kind == BOX_OBJECT )
	{
		rank = BoxFind(pItem);
		if ( rank == -1 )  return;
		cel = ObjectGetCel(pItem->pos);
	}
	if ( !IsValidCel(cel) )  return;
	g_reach = RECT(cel.x-range, cel.y-range, cel.x+range+1, cel.y+range+1);
	IntersectRect(&g_reach, &g_reach, &all);
	g_found.SetDim(g_celX, g_celY);
	g_list.SetDim(g_celX, g_celY);
	for ( x=g_reach.left ; x<g_reach.right ; x++ )  ZeroMemory(&g_found[x][g_reach.top], g_reach.bottom-g_reach.top);

	if ( rank == -1 )
	{
		ZeroMemory(&kind, sizeof(kind));
		kind.bBig  = pItem->bBig;
		kind.icon  = GetCell(cel, pItem->bBig)->icon;
		kind.material = GetMaterial(PaintGetChannel(kind.bBig, kind.icon), kind.icon);
		kind.bItem = BuildFindBlock(kind.bBig, kind.icon, &kind.item);
		if ( kind.bBig && PaintGetChannel(TRUE, kind.icon) == CHEXPLO )  far_ = 2;		// it is as large as 2 x 2 cells
	}
	else
	{
		g_first.SetDim(g_celX, g_celY);
		for ( x=g_reach.left ; x<g_reach.right ; x++ )
		{
			for ( y=g_reach.top ; y<g_reach.bottom ; y++ )  g_first[x][y] = -1;
		}
		for ( i=0 ; i<g_nbPlace ; i++ )
		{
			pObject = &m_moveObject[i];
			if ( pObject->type == 0 || !HasPaint(pObject) || !IsSameObjectKind(&m_moveObject[rank], pObject) )  continue;
			at = ObjectGetCel(pObject->posStart);
			if ( at.x < g_reach.left || at.x >= g_reach.right || at.y < g_reach.top || at.y >= g_reach.bottom )  continue;
			g_next[i] = g_first[at.x][at.y];
			g_first[at.x][at.y] = i;
		}
	}

	if ( !PencilIsIn(pItem, &kind, cel) )  return;
	g_found[cel.x][cel.y] = TRUE;
	g_list.cell[g_nbFound++] = cel.x*g_celY+cel.y;
	for ( i=0 ; i<g_nbFound ; i++ )
	{
		cel = POINT(g_list.cell[i]/g_celY, g_list.cell[i]%g_celY);
		for ( dx=-far_ ; dx<=far_ ; dx++ )
		{
			for ( dy=-far_ ; dy<=far_ ; dy++ )
			{
				at = POINT(cel.x+dx, cel.y+dy);
				if ( (abs(dx) == far_ && abs(dy) == far_) || !PencilIsIn(pItem, &kind, at) || g_found[at.x][at.y] )  continue;
				g_found[at.x][at.y] = TRUE;
				g_list.cell[g_nbFound++] = at.x*g_celY+at.y;
			}
		}
	}
}

// All that has been found gets the color.

void CDecor::PencilPutAll(DWORD paint)
{
	POINT	cel;
	int		i, rank;

	for ( i=0 ; i<g_nbFound ; i++ )
	{
		cel = POINT(g_list.cell[i]/g_celY, g_list.cell[i]%g_celY);
		if ( g_start.kind == BOX_BLOCK )
		{
			PutPaint(g_start.bBig ? &m_bigDecor[cel.x][cel.y] : &m_decor[cel.x][cel.y], paint);
			continue;
		}
		for ( rank=g_first[cel.x][cel.y] ; rank!=-1 ; rank=g_next[rank] )  PutPaint(&m_moveObject[rank], paint);
	}
}

void CDecor::PencilFill(RECT area, DWORD paint)
{
	POINT	cel;
	int		i, x, y;

	for ( x=area.left ; x<area.right ; x++ )
	{
		for ( y=area.top ; y<area.bottom ; y++ )
		{
			if ( PaintHasBlock(FALSE, m_decor[x][y].icon) )    PutPaint(&m_decor[x][y], paint);
			if ( PaintHasBlock(TRUE, m_bigDecor[x][y].icon) )  PutPaint(&m_bigDecor[x][y], paint);
		}
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		cel = ObjectGetCel(m_moveObject[i].posStart);
		if ( m_moveObject[i].type == 0 || cel.x < area.left || cel.x >= area.right || cel.y < area.top || cel.y >= area.bottom )  continue;
		if ( HasPaint(&m_moveObject[i]) )  PutPaint(&m_moveObject[i], paint);
	}
}

/////////////////////////////////////////////////////////////////////////////
// A frame around what will get the color, in this color

static COLORREF GetRef(DWORD paint)
{
	return (paint == 0) ? RGB(255, 255, 255) : RGB(paint>>16 & 0xFF, paint>>8 & 0xFF, paint & 0xFF);
}

COLORREF PencilGetColor()
{
	return GetRef(PencilGetPaint());
}

// Does this cell show something of it? A large picture is also in the cells next to its own.

static BOOL		g_bLarge;

static BOOL IsShown(int x, int y)
{
	int		i;

	for ( i=0 ; i<(g_bLarge ? 4 : 1) ; i++ )
	{
		if ( x-i%2 < g_reach.left || x-i%2 >= g_reach.right || y-i/2 < g_reach.top || y-i/2 >= g_reach.bottom )  continue;
		if ( g_found[x-i%2][y-i/2] )  return TRUE;
	}
	return FALSE;
}

// Draws a line around these cells.

void CDecor::DrawAround(BOOL (*pIsIn)(int x, int y), COLORREF color)
{
	POINT	view = GetPosView();
	RECT	rect, side;
	int		i, x, y, pass, edge, dim, size = GetViewShrink();
	BOOL	bSide[4];

	for ( pass=0 ; pass<2 ; pass++ )		// first the black edge
	{
		for ( x=view.x/DIMOBJX ; x<=(view.x+g_viewDim.x)/DIMOBJX ; x++ )
		{
			for ( y=view.y/DIMOBJY ; y<=(view.y+g_viewDim.y)/DIMOBJY ; y++ )
			{
				if ( !pIsIn(x, y) )  continue;
				rect = BuildToScreen(RECT(x, y, x+1, y+1));
				bSide[0] = !pIsIn(x, y-1);
				bSide[1] = !pIsIn(x, y+1);
				bSide[2] = !pIsIn(x-1, y);
				bSide[3] = !pIsIn(x+1, y);
				edge = (pass == 0) ? 0 : size;
				dim  = (pass == 0) ? 4*size : 2*size;
				if ( bSide[0] )  rect.top    += edge;
				if ( bSide[1] )  rect.bottom -= edge;
				if ( bSide[2] )  rect.left   += edge;
				if ( bSide[3] )  rect.right  -= edge;
				for ( i=0 ; i<4 ; i++ )
				{
					if ( !bSide[i] )  continue;
					side = rect;
					if ( i == 0 )  side.bottom = side.top+dim;
					if ( i == 1 )  side.top    = side.bottom-dim;
					if ( i == 2 )  side.right  = side.left+dim;
					if ( i == 3 )  side.left   = side.right-dim;
					m_pPixmap->FillPart(side, (pass == 0) ? RGB(0, 0, 0) : color);
				}
			}
		}
	}
}

void CDecor::PencilDraw()
{
	POINT		view = GetPosView(), cel = ScreenPosToCelPos(g_build.mouse), pos, anchor;
	COLORREF	color = PencilGetColor();
	BoxItem		item;
	int			i, rank, dim;
	BOOL		bLarge;

	if ( m_posCelHili.x == -1 || cel.x == -1 )  return;
	if ( !PencilGetAt(g_build.mouse, &item, &anchor) )
	{
		m_pPixmap->DrawFrame(BuildToScreen(RECT(cel.x, cel.y, cel.x+1, cel.y+1)), RGB(110, 110, 110));
		return;
	}
	bLarge = (item.kind == BOX_BLOCK && item.bBig && PaintGetChannel(TRUE, BoxGetCell(&item)->icon) == CHEXPLO);
	if ( !g_bAll )
	{
		dim = bLarge ? 2 : 1;
		pos = anchor-view;
		m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+dim*DIMOBJX, pos.y+dim*DIMOBJY), color);
		return;
	}
	PencilConnect(&item, g_range, FALSE);
	if ( item.kind == BOX_OBJECT )
	{
		for ( i=0 ; i<g_nbFound ; i++ )
		{
			for ( rank=g_first.cell[g_list.cell[i]] ; rank!=-1 ; rank=g_next[rank] )
			{
				pos = m_moveObject[rank].posCurrent-ObjectGetRest(m_moveObject[rank].type)-view;
				if ( pos.x < -DIMOBJX || pos.y < -DIMOBJY || pos.x > g_viewDim.x || pos.y > g_viewDim.y )  continue;
				m_pPixmap->DrawFrame(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), color);
			}
		}
		return;
	}
	g_bLarge = bLarge;
	DrawAround(IsShown, color);
}

/////////////////////////////////////////////////////////////////////////////
// The mouse in the level

BOOL CEvent::BuildIsPencil()
{
	return m_phase == WM_PHASE_BUILD && g_build.tool == TOOL_PENCIL;
}

// From the last place of the mouse to this one

void CEvent::PencilLine(POINT to)
{
	DWORD	paint = g_bRight ? 0 : PencilGetPaint();
	POINT	pos, anchor;
	BoxItem	item;
	int		i, nb = max(abs(to.x-g_from.x), abs(to.y-g_from.y))/STEPLINE+1;

	m_pDecor->UndoBefore();
	for ( i=1 ; i<=nb ; i++ )
	{
		pos = POINT(g_from.x+(to.x-g_from.x)*i/nb, g_from.y+(to.y-g_from.y)*i/nb);
		if ( m_pDecor->PencilGetAt(pos, &item, &anchor) )  m_pDecor->PencilPut(&item, paint);
	}
	m_pDecor->UndoAfter(FALSE, FALSE);
	g_from = to;
	BuildButtons();
}

void CEvent::PencilPress(POINT pos, BOOL bRight)
{
	DWORD	paint = bRight ? 0 : PencilGetPaint();
	POINT	anchor;
	BoxItem	item;

	g_bPress = TRUE;
	g_bRight = bRight;
	g_from   = pos;
	if ( !m_pDecor->PencilGetAt(pos, &item, &anchor) )
	{
		ShowNote(TX_PENCILNO);
		return;
	}
	if ( !bRight )  ColorKeep(paint);
	g_box.bTyping = FALSE;
	WriteChoice();
	if ( !g_bAll )
	{
		PencilLine(pos);
		return;
	}
	m_pDecor->UndoBefore();
	m_pDecor->PencilConnect(&item, g_range, TRUE);
	m_pDecor->PencilPutAll(paint);
	m_pDecor->UndoAfter(FALSE, FALSE);
	BuildButtons();
}

// bOutside: the mouse is above the panel.

void CEvent::PencilMove(POINT pos, int fwKeys, BOOL bOutside)
{
	if ( !(fwKeys & (MK_LBUTTON|MK_RBUTTON)) )  g_bPress = FALSE;
	if ( !g_bPress || g_bAll )  return;			// all that is connected: only with a click
	if ( bOutside || g_from.x == -1 )
	{
		g_from = bOutside ? POINT(-1, -1) : pos;
		if ( bOutside )  return;
	}
	PencilLine(pos);
}

// The middle button: this color from now on

void CEvent::PencilPick(POINT pos)
{
	POINT	anchor;
	BoxItem	item;
	DWORD	paint;
	COLORREF	color;

	if ( !m_pDecor->PencilGetAt(pos, &item, &anchor) )
	{
		ShowNote(TX_PENCILNO);
		return;
	}
	paint = m_pDecor->BoxGetPaint(&item);
	if ( paint != 0 && !(paint & PAINT_ON) )		// slime with one of the usual colors
	{
		color = SlimeGetColor(paint);
		paint = PAINT_ON | GetRValue(color)<<16 | GetGValue(color)<<8 | GetBValue(color);
	}
	PencilSetPaint(paint);
	BuildClick();
}

/////////////////////////////////////////////////////////////////////////////
// Its panel: the colors, if they are open, then what it does with them

static int GetTop()
{
	return PencilIsOpen() ? ColorGetDim().y-BOXHEAD-2+8 : BARDY+ROWGAP+2;
}

static int GetWidth()
{
	return ColorGetDim().x;
}

static RECT GetBar()
{
	return ColorGetRect(0, 0, GetWidth(), BARDY);
}

static RECT GetMode(int mode)
{
	int		width = (GetWidth()-4)/2;

	return ColorGetRect(mode*(width+4), GetTop(), width, MODEDY);
}

static RECT GetStep(int way)
{
	return ColorGetRect((way < 0) ? 116 : GetWidth()-MODEDY, GetTop()+MODEDY+ROWGAP, MODEDY, MODEDY);
}

static RECT GetTurn()
{
	return RECT(g_box.rect.right-BOXEDGE-14, g_box.rect.top+5, g_box.rect.right-BOXEDGE, g_box.rect.top+19);
}

RECT PencilGetRow()
{
	return ColorGetRect(0, GetTop()+MODEDY+ROWGAP, GetWidth(), MODEDY);
}

BOOL PencilGetSpot(int spot, int value, RECT* pRect)
{
	if ( spot == SPOT_PENCILTURN )       *pRect = GetTurn();
	else if ( spot == SPOT_PENCILMODE )  *pRect = GetMode(value);
	else if ( spot == SPOT_PENCILPLUS && g_bAll )  *pRect = GetStep(1);
	else  return FALSE;
	return TRUE;
}

void CEvent::PencilPlace()
{
	POINT	screen = IsHud() ? GetHudDim() : g_viewDim, dim, tools;
	int		i;

	if ( g_open == -1 )  g_open = (screen.y >= PANELROOM);
	dim   = POINT(GetWidth()+2*BOXEDGE, BOXHEAD+2+GetTop()+2*MODEDY+ROWGAP+2*BOXEDGE-2);
	tools = ViewToHud(ToolsToView(POINT(GetToolsDim().x-LXIMAGE+TOOLSLEFT, 0)));
	g_box.rect.right  = max(tools.x-PANELRIGHT, dim.x+58);
	g_box.rect.left   = g_box.rect.right-dim.x;
	g_box.rect.bottom = max(TourIsOn() ? TourGetRoom(screen.y, TRUE)-4 : screen.y-PANELBOTTOM, dim.y+2);
	g_box.rect.top    = g_box.rect.bottom-dim.y;
	g_box.mouse = g_box.rect;
	g_box.nbRow = 0;
	for ( i=0 ; i<3 && PencilIsOpen() ; i++ )  g_box.row[g_box.nbRow++] = ROW_RED+i;
	if ( g_bAll )  g_box.row[g_box.nbRow++] = ROW_RANGE;
	g_box.select = min(max(g_box.select, 0), max(g_box.nbRow-1, 0));
}

// Instead of the box above an item. Returns FALSE if the player doesn't have the pencil.

BOOL CEvent::PencilUpdate()
{
	if ( !BuildIsPencil() )
	{
		if ( g_box.item.kind == BOX_PENCIL )  BoxClose(), PencilLeave();
		return FALSE;
	}
	if ( g_build.panel != PANEL_NONE || BuildIsHidden() )
	{
		BoxClose();
		return TRUE;
	}
	ReadChoice();
	if ( g_box.item.kind != BOX_PENCIL )
	{
		BoxClose();
		ZeroMemory(&g_box.item, sizeof(g_box.item));
		g_box.item.kind = BOX_PENCIL;
		g_box.view   = VIEW_COLOR;
		g_box.select = 0;
	}
	PencilPlace();
	return TRUE;
}

// Shows the colors, or hides them.

void CEvent::PencilTurn()
{
	if ( BuildIsHidden() )  return;
	if ( PencilIsOpen() )  ColorKeep(PencilGetPaint());
	g_open = !PencilIsOpen();
	g_box.bTyping = FALSE;
	PencilUpdate();
	BuildClick();
}

// Returns FALSE if it is about the colors.

BOOL CEvent::PencilPanelPress(POINT pos)
{
	int		i;

	if ( BoxIsInside(GetTurn(), pos) || (!PencilIsOpen() && BoxIsInside(GetBar(), pos)) )
	{
		PencilTurn();
		return TRUE;
	}
	for ( i=0 ; i<2 ; i++ )
	{
		if ( !BoxIsInside(GetMode(i), pos) )  continue;
		g_bAll = i;
		g_box.bTyping = FALSE;
		PencilPlace();
		if ( g_bAll )  g_box.select = g_box.nbRow-1;
		WriteChoice();
		BuildClick();
		return TRUE;
	}
	for ( i=-1 ; i<=1 && g_bAll ; i+=2 )
	{
		if ( !BoxIsInside(GetStep(i), pos) )  continue;
		BoxStep(g_box.nbRow-1, i);
		return TRUE;
	}
	return !PencilIsOpen() || pos.y >= GetMode(0).top-ROWGAP/2;
}

static void DrawButton(CPixmap* pPixmap, RECT rect, const char* pText, BOOL bChosen, BOOL bOver)
{
	pPixmap->FillPart(rect, (bChosen || bOver) ? COLOREDGE : RGB(120, 110, 90));
	InflateRect(&rect, bChosen ? -2 : -1, bChosen ? -2 : -1);
	pPixmap->FillPart(rect, bChosen ? RGB(78, 70, 54) : RGB(40, 36, 30));
	BoxDrawMiddle(pPixmap, (rect.left+rect.right)/2, (rect.top+rect.bottom-DIMTEXTY)/2+1, (char*)pText, bChosen ? FONTGOLD : FONTWHITE);
}

void CEvent::PencilPanelDraw(POINT mouse, BOOL bCursor)
{
	static const int	table_mode[2] = { TX_PENCILONE, TX_PENCILALL };
	char	text[100];
	RECT	rect, row = PencilGetRow();
	int		i;
	BOOL	bSelect = (g_bAll && g_box.select == g_box.nbRow-1);

	DrawButton(m_pPixmap, GetTurn(), PencilIsOpen() ? "-" : "+", FALSE, BoxIsInside(GetTurn(), mouse));
	if ( !PencilIsOpen() )
	{
		rect = GetBar();
		m_pPixmap->FillPart(rect, BoxIsInside(rect, mouse) ? RGB(255, 255, 255) : COLOREDGE);
		InflateRect(&rect, -2, -2);
		m_pPixmap->FillPart(rect, (g_paint == 0) ? RGB(40, 36, 30) : GetRef(g_paint));
		LoadString(TX_BOXRESET, text, sizeof(text));
		if ( g_paint == 0 )  BoxDrawMiddle(m_pPixmap, (rect.left+rect.right)/2, (rect.top+rect.bottom-DIMTEXTY)/2+1, text, FONTGOLD);
	}
	for ( i=0 ; i<2 ; i++ )
	{
		LoadString(table_mode[i], text, sizeof(text));
		DrawButton(m_pPixmap, GetMode(i), text, i == g_bAll, BoxIsInside(GetMode(i), mouse));
	}
	LoadString(g_bAll ? TX_PENCILRANGE : TX_PENCILSHIFT, text, sizeof(text));
	DrawText(m_pPixmap, POINT(row.left, row.top+3), text, bSelect ? FONTGOLD : FONTWHITE);
	if ( !g_bAll )  return;
	for ( i=-1 ; i<=1 ; i+=2 )  DrawButton(m_pPixmap, GetStep(i), (i < 0) ? "-" : "+", FALSE, BoxIsInside(GetStep(i), mouse));
	if ( bSelect && g_box.bTyping )  wsprintf(text, "%s%s", g_box.typed, bCursor ? "|" : "");
	else                             wsprintf(text, "%d", g_range);
	BoxDrawMiddle(m_pPixmap, (GetStep(-1).right+GetStep(1).left)/2, row.top+3, text, FONTWHITE);
}
