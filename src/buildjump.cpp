// BuildJump.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "build.h"
#include "buildbox.h"
#include "buildtour.h"
#include "custom.h"
#include "def.h"
#include "event.h"
#include "farview.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "teleport.h"
#include "text.h"
#include "view.h"

// Not in the original: when the mouse is on a teleporter in the editor, a small button appears in the upper left corner of its
// cell (the one for the color is in the upper right corner). It shows the other teleporter, the one where Blupi gets to from
// here. This one is then at the same place on the screen if possible, so that a second click goes back. The arrow points to it.

#define JUMPWAIT	250			// ms until it appears
#define JUMPABOVE	26			// in a smaller cell it is beside it
#define JUMPNEAR	3			// the mouse can be so far from it
#define JUMPCHECK	200			// ms: somebody can have changed the level
#define JUMPSHOW	1600		// ms: a frame shows where the other one is
#define COLORJUMP	RGB(120, 220, 255)

struct JumpState
{
	POINT	cel;			// the teleporter, or -1
	POINT	other;
	DWORD	check;			// when it was looked for: that takes a while in large levels
	RECT	rect;			// in the layer of the counters
	int		right;			// of it, or of the cell
	POINT	wait;			// the mouse is on this one...
	DWORD	time;			// ...since then
	RECT	show;			// a frame around these cells...
	DWORD	begin;			// ...since then
	BOOL	bShow;
};

static JumpState	g_jump = { { -1, -1 } };

/////////////////////////////////////////////////////////////////////////////
// Which one is it?

BOOL CDecor::TeleportIs(POINT cel)
{
	return IsValidCel(cel) && TeleIs(m_decor[cel.x][cel.y].icon);
}

// See teleport.h. An exit has all entrances that lead to it: the next one after the last one that was shown.

BOOL CDecor::TeleportGetOther(POINT cel, POINT* pOther)
{
	static int	last = -1;
	TelePlace*	pList;
	int			i, rank, nb, other = -1;

	if ( !TeleportIs(cel) )  return FALSE;
	nb = TeleCollect(m_decor.cell, m_decor.GetNb(), &pList);
	for ( rank=0 ; rank<nb && pList[rank].cell != cel.x*g_celY+cel.y ; rank++ );
	if ( rank < nb )  other = TeleGetGoal(pList, nb, rank);
	if ( other != -1 )  last = pList[rank].cell;
	if ( rank < nb && pList[rank].icon >= ICON_EXIT )
	{
		for ( i=0 ; i<nb ; i++ )
		{
			if ( TeleGetGoal(pList, nb, i) != rank )  continue;
			if ( other == -1 )  other = i;
			if ( pList[i].cell <= last )  continue;
			other = i;
			break;
		}
	}
	if ( other != -1 )  *pOther = POINT(pList[other].cell/g_celY, pList[other].cell%g_celY);
	free(pList);
	return other != -1;
}

/////////////////////////////////////////////////////////////////////////////
// The button

static void JumpPlace(CDecor* pDecor)
{
	POINT	view = pDecor->GetPosView(), screen = IsHud() ? GetHudDim() : g_viewDim;
	POINT	top = ViewToHud(POINT(g_jump.cel.x*DIMOBJX-view.x, g_jump.cel.y*DIMOBJY-view.y)), bottom = ViewToHud(POINT((g_jump.cel.x+1)*DIMOBJX-view.x, (g_jump.cel.y+1)*DIMOBJY-view.y));
	int		dim = min(max((bottom.x-top.x)*3/8, CHIPTINY), CHIPDIM);
	POINT	pos = POINT(top.x+1, top.y+1);

	if ( bottom.x-top.x < JUMPABOVE )
	{
		pos = POINT(top.x-dim-2, (top.y+bottom.y-dim)/2);
		if ( pos.x < 58 )  pos.x = bottom.x+2;
	}
	pos.x = min(max(pos.x, 2), screen.x-dim-2);
	pos.y = min(max(pos.y, 2), screen.y-dim-2);
	g_jump.rect  = RECT(pos.x, pos.y, pos.x+dim, pos.y+dim);
	g_jump.right = max(pos.x+dim, bottom.x);
}

void JumpClose()
{
	g_jump.cel.x  = -1;
	g_jump.wait.x = -1;
}

static BOOL IsNear(POINT pos, int near_)
{
	RECT	rect = g_jump.rect;

	InflateRect(&rect, near_, near_);
	return g_jump.cel.x != -1 && BoxIsInside(rect, ViewToHud(pos));
}

BOOL JumpHasMouse(POINT pos)
{
	return IsNear(pos, 0);
}

BOOL JumpGetSpot(int spot, POINT* pPos)
{
	if ( spot != SPOT_JUMP || g_jump.cel.x == -1 )  return FALSE;
	*pPos = POINT((g_jump.rect.left+g_jump.rect.right)/2, (g_jump.rect.top+g_jump.rect.bottom)/2);
	return TRUE;
}

void CEvent::JumpUpdate()
{
	POINT	view = m_pDecor->GetPosView(), pos = BuildGetMouse(), cel = POINT(FarDiv(view.x+pos.x, DIMOBJX), FarDiv(view.y+pos.y, DIMOBJY)), other;

	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || g_build.tool != TOOL_ITEM || g_build.drag != DRAG_NONE || m_pDecor->BuildIsLift() )
	{
		JumpClose();
		return;
	}
	if ( g_jump.cel.x != -1 && (int)(GetTickCount()-g_jump.check) >= JUMPCHECK )
	{
		if ( m_pDecor->TeleportGetOther(g_jump.cel, &other) )  g_jump.other = other;
		else                                                   g_jump.cel.x = -1;
		g_jump.check = GetTickCount();
	}
	if ( g_jump.cel.x != -1 )
	{
		JumpPlace(m_pDecor);
		if ( IsNear(pos, JUMPNEAR) || (cel.x == g_jump.cel.x && cel.y == g_jump.cel.y) )  return;
	}
	g_jump.cel.x = -1;
	if ( m_bMousePress || !m_pDecor->ViewHasPos(pos) || MouseOnButton(pos) || BoxHasMouse(pos) || !m_pDecor->TeleportIs(cel) )
	{
		g_jump.wait.x = -1;
		return;
	}
	if ( cel.x != g_jump.wait.x || cel.y != g_jump.wait.y )
	{
		g_jump.wait = cel;
		g_jump.time = GetTickCount();
	}
	if ( (int)(GetTickCount()-g_jump.time) < JUMPWAIT || !m_pDecor->TeleportGetOther(cel, &other) )  return;
	g_jump.cel   = cel;
	g_jump.check = GetTickCount();
	g_jump.other = other;
	JumpPlace(m_pDecor);
}

static void ShowFrame(RECT area)
{
	g_jump.show  = area;
	g_jump.begin = GetTickCount();
	g_jump.bShow = TRUE;
}

// The view goes to these cells.

void CEvent::JumpShow(RECT area)
{
	BuildDragStop();
	BoxClose();
	JumpClose();
	m_pDecor->BuildLookAt(POINT((area.left+area.right-1)/2, (area.top+area.bottom-1)/2));
	ShowFrame(area);
}

BOOL CEvent::JumpPress(POINT pos, int key)
{
	POINT	cel = g_jump.cel, other;

	if ( !JumpHasMouse(pos) )  return FALSE;
	if ( key != MK_LBUTTON || !m_pDecor->TeleportGetOther(cel, &other) )  return TRUE;
	BoxClose();
	m_pDecor->ScrollView((other.x-cel.x)*DIMOBJX, (other.y-cel.y)*DIMOBJY);
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	g_jump.cel   = other;			// there it is at once
	g_jump.other = cel;
	g_jump.check = 0;
	ShowFrame(RECT(other.x, other.y, other.x+1, other.y+1));
	BuildClick();
	return TRUE;
}

// An arrow to the left, to the right, up or down.

static void DrawArrow(CPixmap* pPixmap, RECT rect, POINT way, COLORREF color)
{
	int		i, away, from, to, dim = rect.right-rect.left, half = dim/2;
	BOOL	bSide = abs(way.x) >= abs(way.y), bBack = bSide ? (way.x < 0) : (way.y < 0);

	for ( i=0 ; i<dim ; i++ )
	{
		away = abs(2*i-(dim-1));					// from the middle of the arrow
		from = (away*3 <= dim) ? 0 : half;
		to   = half+(dim+1-away)/2;
		if ( from >= to )  continue;
		if ( bBack )
		{
			away = dim-to;
			to   = dim-from;
			from = away;
		}
		if ( bSide )  pPixmap->FillPart(RECT(rect.left+from, rect.top+i, rect.left+to, rect.top+i+1), color);
		else          pPixmap->FillPart(RECT(rect.left+i, rect.top+from, rect.left+i+1, rect.top+to), color);
	}
}

void CEvent::JumpDraw()
{
	POINT	mouse, view;
	RECT	rect, text;
	char	res[100];
	int		dim;
	BOOL	bOver;

	JumpUpdate();
	if ( g_jump.bShow && (m_phase != WM_PHASE_BUILD || (int)(GetTickCount()-g_jump.begin) >= JUMPSHOW) )  g_jump.bShow = FALSE;
	if ( g_jump.bShow && (GetTickCount()-g_jump.begin)/200%2 == 0 )
	{
		view = m_pDecor->GetPosView();
		m_pPixmap->DrawFrame(RECT(g_jump.show.left*DIMOBJX-view.x, g_jump.show.top*DIMOBJY-view.y, g_jump.show.right*DIMOBJX-view.x, g_jump.show.bottom*DIMOBJY-view.y), COLORJUMP);
	}
	if ( g_jump.cel.x == -1 )  return;
	mouse = ViewToHud(BuildGetMouse());
	rect  = g_jump.rect;
	bOver = BoxIsInside(rect, mouse);
	m_pPixmap->HudBegin();
	if ( bOver )
	{
		LoadString(TX_BUILDJUMP, res, sizeof(res));
		dim  = GetTextWidth(res, FONTLITTLE)+12;
		text = RECT(rect.left-dim-4, (rect.top+rect.bottom)/2-10, rect.left-4, (rect.top+rect.bottom)/2+10);
		if ( text.left < 58 )  OffsetRect(&text, g_jump.right+4-text.left, 0);
		if ( text.top < 2 )    OffsetRect(&text, 0, 2-text.top);
		m_pPixmap->DrawPanel(text, COLORJUMP, 236);
		BoxDrawMiddle(m_pPixmap, (text.left+text.right)/2, (text.top+text.bottom-DIMLITTLEY)/2+1, res, FONTLITTLE);
	}
	m_pPixmap->FillPart(rect, RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	m_pPixmap->FillPart(rect, bOver ? RGB(255, 255, 255) : COLORJUMP);
	InflateRect(&rect, -1, -1);
	m_pPixmap->FillPart(rect, RGB(24, 40, 60));
	dim = max((rect.right-rect.left)/8, 1);
	InflateRect(&rect, -dim, -dim);
	DrawArrow(m_pPixmap, rect, POINT(g_jump.other.x-g_jump.cel.x, g_jump.other.y-g_jump.cel.y), RGB(255, 255, 255));
	m_pPixmap->HudEnd();
}
