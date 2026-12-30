// BuildPick.cpp
//

#include <windows.h>
#include "build.h"
#include "buildview.h"
#include "buildbox.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: the pipette of the editor. The left button takes what is under the mouse: from now on, the player builds
// with this item, in the same look and in the same color. That is the same as the key Q or the middle button, but a frame shows
// what it will be. The right button only takes the color, and gives it to the pencil (buildpencil.cpp).
//
// The box with the colors has a pipette too (buildpaint.cpp), also the one of the pencil. The next click in the level is only
// for its color then. If something there has a color of its own, it is exactly this one. Otherwise it is what is seen there.

#define COLORPICK		RGB(255, 220, 48)
#define COLORNOPICK		RGB(140, 140, 140)
#define SWATCHWAY		14				// from the mouse
#define SWATCHDIM		18

extern CEvent*	g_pEvent;

static BOOL		g_bColor = FALSE;		// the next click is for the color of the open box...
static BOOL		g_bPencil = FALSE;		// ...or for the one of the pencil
static int		g_back = TOOL_ITEM;		// what he had before the pipette
static BOOL		g_bAsk = FALSE;			// he has clicked here. The next picture says which color it is
static BOOL		g_bAskPencil;			// with the right button
static POINT	g_ask;
static DWORD	g_seen;					// this is seen there, or else under the mouse
static BOOL		g_bSeen = FALSE;

/////////////////////////////////////////////////////////////////////////////

BOOL PickIsColor()
{
	return g_bColor;
}

BOOL PickIsOn()
{
	return g_bColor || g_build.tool == TOOL_PICK;
}

void PickEnd()
{
	g_bColor = FALSE;
}

// The box is closed. The pencil doesn't need its own one.

void PickClose()
{
	if ( !g_bPencil )  g_bColor = FALSE;
}

// The level has just been drawn, but no frames or buttons yet.

void PickSee(CPixmap* pPixmap)
{
	g_bSeen = pPixmap->GetSeen(g_bAsk ? g_ask : BuildGetMouse(), &g_seen);
}

// Has something its own color here? Then it doesn't matter where exactly the mouse is, and how dark it is there.

BOOL CDecor::PickGetOwn(POINT pos, DWORD* pRgb)
{
	BoxItem		item;
	POINT		anchor;
	DWORD		paint;
	COLORREF	color;
	int			part, rank = BuildFindAt(pos, &part);

	if ( rank != -1 && !PaintHasObject(&m_moveObject[rank]) )  return FALSE;		// what is behind it isn't seen
	if ( !PencilGetAt(pos, &item, &anchor) )  return FALSE;
	paint = BoxGetPaint(&item);
	if ( paint == 0 )  return FALSE;
	color = SlimeGetColor(paint);
	*pRgb = (paint & PAINT_ON) ? paint & 0xFFFFFF : GetRValue(color)<<16 | GetGValue(color)<<8 | GetBValue(color);
	return TRUE;
}

// Where the item is that BuildPick finds, in the picture. Returns FALSE if there is nothing: then it is the cell.

BOOL CDecor::PickGetRect(POINT pos, RECT* pRect)
{
	static const POINT	table_around[4] = { { 0, 0 }, { 0, -1 }, { -1, 0 }, { -1, -1 } };
	POINT		view = GetPosView(), cel = POINT((view.x+pos.x)/DIMOBJX, (view.y+pos.y)/DIMOBJY), at = POINT(cel.x*DIMOBJX, cel.y*DIMOBJY);
	MoveObject*	pObject;
	int			i, part, dim = 1, icon;
	BOOL		bFound = TRUE;

	i = BuildFindStart(pos);
	if ( i != -1 )  at = m_blupiStartPos[i];
	else if ( (i = BuildFindAt(pos, &part)) != -1 )
	{
		pObject = &m_moveObject[i];
		at = ((part == PART_END) ? pObject->posEnd : (part == PART_START) ? pObject->posStart : pObject->posCurrent)-ObjectGetRest(pObject->type);
	}
	else if ( !IsValidCel(cel) )  bFound = FALSE;
	else if ( m_decor[cel.x][cel.y].icon == -1 || LayerIsClosed(LAYER_BLOCKS) )
	{
		bFound = FALSE;
		for ( i=0 ; i<4 && !bFound && !LayerIsClosed(LAYER_BACK) ; i++ )
		{
			if ( !IsValidCel(cel+table_around[i]) )  continue;
			icon = m_bigDecor[cel.x+table_around[i].x][cel.y+table_around[i].y].icon;
			if ( icon == -1 || (icon == BIGMARINE && i != 0) )  continue;
			at     = POINT((cel.x+table_around[i].x)*DIMOBJX, (cel.y+table_around[i].y)*DIMOBJY);
			dim    = (icon == BIGMARINE) ? 1 : 2;
			bFound = TRUE;
		}
	}
	*pRect = RECT(at.x-view.x, at.y-view.y, at.x-view.x+dim*DIMOBJX, at.y-view.y+dim*DIMOBJY);
	return bFound;
}

void CDecor::PickDraw()
{
	BuildItem	item;
	RECT		rect;
	BOOL		bFound;

	if ( m_posCelHili.x == -1 )  return;		// the mouse is on a button
	bFound = PickGetRect(g_build.mouse, &rect) && BuildPick(g_build.mouse, &item) && g_pEvent->BuildFindMenu(item.menu, item.index) != -1;
	m_pPixmap->DrawFrame(rect, bFound ? COLORPICK : COLORNOPICK);
}

/////////////////////////////////////////////////////////////////////////////
// The mouse and the keys

// The button, or the key I.

void CEvent::PickTurn()
{
	BOOL	bPencil = BuildIsPencil(), bBox = (g_box.item.kind != BOX_NONE && g_box.view == VIEW_COLOR);

	if ( g_bColor )                          PickEnd(), ShowNote(0);
	else if ( g_build.tool == TOOL_PICK )    BuildEnd(), ShowNote(0);
	else if ( g_build.panel == PANEL_NONE && (bPencil || bBox) )
	{
		g_bColor  = TRUE;
		g_bPencil = bPencil;
		g_box.bTyping = FALSE;
		ShowNote(TX_PICKCOLOR);
	}
	else
	{
		g_back = g_build.tool;
		BuildSetTool(TOOL_PICK);
	}
	BuildShow();
}

void CEvent::PickAsk(POINT pos, BOOL bPencil)
{
	if ( !m_pDecor->ViewHasPos(pos) )  return;
	g_ask        = pos;
	g_bAsk       = TRUE;
	g_bAskPencil = bPencil;
	g_bSeen      = FALSE;
}

// The color for a box. Returns TRUE if nobody else gets this click.

BOOL CEvent::PickPress(POINT pos, int key)
{
	if ( !g_bColor )  return FALSE;
	if ( key == MK_LBUTTON && BoxHasMouse(pos) )
	{
		if ( !BoxIsInside(ColorGetPipette(), ViewToHud(pos)) )  PickEnd();		// he has chosen another way
		return FALSE;
	}
	if ( key == MK_LBUTTON )  PickAsk(pos, FALSE);
	else                      PickEnd(), ShowNote(0);
	g_box.bPress = TRUE;		// the box stays
	return TRUE;
}

// The pipette itself

void CEvent::PickItem(POINT pos)
{
	BuildItem	item;

	if ( !m_pDecor->BuildPick(pos, &item) )
	{
		ShowNote(TX_PICKNONE);
		return;
	}
	BuildPickItem(pos);
	if ( g_build.tool == TOOL_ITEM && (g_back == TOOL_FILL || g_back == TOOL_LINE) )  BuildSetTool(g_back);
}

void CEvent::PickTake(DWORD rgb)
{
	BOOL	bPencil = g_bAskPencil;

	PickEnd();
	if ( bPencil )
	{
		PencilSetPaint(PAINT_ON|rgb);
		BuildSetTool(TOOL_PENCIL);
		BuildClick();
		return;
	}
	ShowNote(0);
	if ( g_box.item.kind != BOX_NONE && g_box.view == VIEW_COLOR )  ColorTake(rgb);
	else if ( BuildIsPencil() )  PencilSetPaint(PAINT_ON|rgb), BuildClick();
}

// For each picture, when the level has been drawn.

void CEvent::PickUpdate()
{
	POINT	mouse = ViewToHud(BuildGetMouse()), dim = IsHud() ? GetHudDim() : g_viewDim;
	RECT	rect;
	DWORD	rgb;

	if ( g_bPencil && !BuildIsPencil() )  PickEnd();
	ToolsShow();
	if ( !PickIsOn() || !g_bSeen )
	{
		if ( !PickIsOn() )  g_bAsk = FALSE;
		return;
	}
	if ( !m_pDecor->PickGetOwn(g_bAsk ? g_ask : BuildGetMouse(), &rgb) )  rgb = g_seen;
	if ( g_bAsk )
	{
		g_bAsk = FALSE;
		PickTake(rgb);
		return;
	}
	if ( MouseOnButton(BuildGetMouse()) || BoxHasMouse(BuildGetMouse()) || g_build.panel != PANEL_NONE || !BuildHasPaint() )  return;
	rect.left   = (mouse.x+SWATCHWAY+SWATCHDIM > dim.x) ? mouse.x-SWATCHWAY-SWATCHDIM : mouse.x+SWATCHWAY;
	rect.top    = max(mouse.y-SWATCHWAY-SWATCHDIM, 0);
	rect.right  = rect.left+SWATCHDIM;
	rect.bottom = rect.top+SWATCHDIM;
	m_pPixmap->HudBegin();
	m_pPixmap->FillPart(rect, RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	m_pPixmap->FillPart(rect, RGB(255, 255, 255));
	InflateRect(&rect, -1, -1);
	m_pPixmap->FillPart(rect, RGB(rgb>>16 & 0xFF, rgb>>8 & 0xFF, rgb & 0xFF));
	m_pPixmap->HudEnd();
}
