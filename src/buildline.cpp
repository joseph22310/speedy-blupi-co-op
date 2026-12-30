// BuildLine.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "build.h"
#include "buildtour.h"
#include "decor.h"
#include "def.h"
#include "event.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: TOOL_LINE. It puts the current item into all cells of a line, from where the button of the mouse is pressed
// up to where it is released. With Shift, the line is horizontal, vertical, or goes up or down with 45 degrees. The right button
// empties these cells.

#define COLORLINE		RGB(255, 220, 48)
#define COLOREMPTY		RGB(255, 80, 60)

static std::vector<POINT>	g_line;

static int Sign(int value)
{
	return (value > 0) - (value < 0);
}

// The cells of the line. A large picture needs more than one: then there is only one for each of them.

static void LineFind(POINT to, BOOL bStraight)
{
	POINT	from = g_build.from, way;
	int		step = max(g_build.step, 1), nb, i, x, y;

	g_line.clear();
	way = POINT((to.x-from.x)/step, (to.y-from.y)/step);
	if ( bStraight )
	{
		if ( abs(way.x) > 2*abs(way.y) )       way.y = 0;
		else if ( abs(way.y) > 2*abs(way.x) )  way.x = 0;
		else
		{
			nb  = max(abs(way.x), abs(way.y));
			way = POINT(nb*Sign(way.x), nb*Sign(way.y));
		}
	}
	nb = max(abs(way.x), abs(way.y));
	for ( i=0 ; i<=nb ; i++ )
	{
		x = (nb == 0) ? 0 : (2*i*abs(way.x)+nb)/(2*nb)*Sign(way.x);
		y = (nb == 0) ? 0 : (2*i*abs(way.y)+nb)/(2*nb)*Sign(way.y);
		x = from.x+x*step;
		y = from.y+y*step;
		if ( x >= 0 && y >= 0 && x < g_celX && y < g_celY )  g_line.push_back(POINT(x, y));
	}
}

static BOOL IsStraight()
{
	return TourIsOn() ? TourHasShift() : GetKeyState(VK_SHIFT) < 0;
}

void CEvent::LinePress(POINT pos, int key, int fwKeys)
{
	if ( key == MK_LBUTTON && m_menuIndex != 0 && !BuildIsFillItem() )
	{
		ShowNote(TX_LINENO);
		return;
	}
	m_pDecor->BuildNoLift();
	BuildDragStart(DRAG_LINE, key, pos, fwKeys);
	g_build.bErase = (key == MK_RBUTTON || m_menuIndex == 0);
	g_build.step   = g_build.bErase ? 1 : m_pDecor->BuildCellDim();
	if ( !g_build.bErase )  BuildRemember(m_menuIndex, BuildGetItem());
}

void CEvent::LineEnd(POINT cel, int fwKeys)
{
	size_t	i;
	BOOL	bGhost = BuildIsGhost();

	LineFind(cel, IsStraight());
	if ( g_line.empty() )  return;
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	if ( bGhost )  GhostBegin(!g_build.bErase);
	g_build.bFull = FALSE;
	for ( i=0 ; i<g_line.size() && !g_build.bFull ; i++ )
	{
		if ( g_build.bErase && !bGhost )  m_pDecor->BuildErase(RECT(g_line[i].x, g_line[i].y, g_line[i].x+1, g_line[i].y+1), TRUE);
		else                              BuildFillOne(g_line[i], fwKeys);
	}
	m_pDecor->UndoAfter(g_build.bErase && !bGhost);
	BuildClick();
}

void CDecor::LineDraw(POINT cel)
{
	POINT	pos, dim = GetToolsDim();
	RECT	area;
	size_t	i;
	char	text[20];

	if ( cel.x == -1 )  return;
	LineFind(cel, IsStraight());
	for ( i=0 ; i<g_line.size() ; i++ )
	{
		area = BuildToScreen(RECT(g_line[i].x, g_line[i].y, g_line[i].x+g_build.step, g_line[i].y+g_build.step));
		if ( area.right > 0 && area.bottom > 0 && area.left < g_viewDim.x && area.top < g_viewDim.y )  m_pPixmap->DrawFrame(area, g_build.bErase ? COLOREMPTY : COLORLINE);
	}
	sprintf(text, "%d", (int)g_line.size());
	pos = ViewToTools(g_build.mouse)+POINT(20, -20);
	pos.x = min(max(pos.x, 4), dim.x-GetTextWidth(text)-4);
	pos.y = min(max(pos.y, 4), dim.y-DIMTEXTY-4);
	m_pPixmap->ToolsBegin();
	DrawText(m_pPixmap, pos, text, FONTWHITE);
	m_pPixmap->ToolsEnd();
}
