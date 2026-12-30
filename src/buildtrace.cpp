// BuildTrace.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <vector>
#include "build.h"
#include "buildview.h"
#include "decor.h"
#include "def.h"
#include "pixmap.h"
#include "settings.h"
#include "view.h"

// Not in the original: the way of Blupi in the last test of the level. The editor shows it as a row of points. After each
// accident they have another color, and a cross shows where it was. It is only kept until another level is there.

#define TRACEMOST		20000		// points
#define TRACEWAY		14			// from one point to the next one
#define MIDDLEX			30			// of his picture
#define MIDDLEY			34

struct TracePoint
{
	POINT	pos;
	BYTE	run;					// how many accidents he had before it
	BOOL	bDead;
};

static const COLORREF	table_color[] = { RGB(90, 225, 255), RGB(255, 225, 70), RGB(140, 235, 110), RGB(255, 150, 215) };
#define NBCOLOR			(sizeof(table_color)/sizeof(table_color[0]))
#define COLORDEAD		RGB(225, 40, 30)

static std::vector<TracePoint>	g_point;
static DWORD		g_level = 0;
static POINT		g_dimLevel;
static int			g_run = 0;
static BOOL			g_bDead = FALSE;		// he isn't back yet
static POINT		g_last;

BOOL TraceIsOn()
{
	return GetSetting(SET_BUILDTRACE) == TRUE;
}

BOOL TraceIsThere(DWORD level)
{
	return !g_point.empty() && level == g_level && g_dimLevel.x == g_celX && g_dimLevel.y == g_celY;
}

void TraceBegin(DWORD level)
{
	g_point.clear();
	g_level    = level;
	g_dimLevel = POINT(g_celX, g_celY);
	g_run      = 0;
	g_bDead    = FALSE;
}

static void Add(POINT pos, BOOL bDead)
{
	TracePoint	point;

	if ( g_point.size() >= TRACEMOST )  return;
	point.pos   = pos;
	point.run   = g_run;
	point.bDead = bDead;
	g_point.push_back(point);
}

static BOOL IsDying(int action)
{
	return action == ACTION_CLEAR1 || (action >= ACTION_CLEAR2 && action <= ACTION_CLEAR8) || action == ACTION_DROWN || action == ACTION_GLU || action == ACTION_ELECTRO;
}

// After each step of the test. As soon as he isn't dying any more, he is where he begins again.

void CDecor::TraceStep()
{
	POINT	pos = POINT(m_blupiPos.x+MIDDLEX, m_blupiPos.y+MIDDLEY);
	BOOL	bDead = IsDying(m_blupiAction);

	if ( m_phase != WM_PHASE_PLAYTEST )  return;
	if ( bDead )
	{
		if ( !g_bDead )  Add(pos, TRUE);
		g_bDead = TRUE;
		return;
	}
	if ( g_bDead )  g_run ++;
	else if ( !g_point.empty() && abs(pos.x-g_last.x)+abs(pos.y-g_last.y) < TRACEWAY )  return;
	g_bDead = FALSE;
	g_last  = pos;
	Add(pos, FALSE);
}

void CDecor::TraceDraw()
{
	POINT	view = GetPosView(), pos;
	int		size = GetViewShrink(), i, dim;

	if ( !TraceIsOn() || !TraceIsThere(GetLevelNumber()) )  return;
	for ( i=0 ; i<(int)g_point.size() ; i++ )
	{
		pos = g_point[i].pos-view;
		if ( g_point[i].bDead || pos.x < 0 || pos.y < 0 || pos.x >= g_viewDim.x || pos.y >= g_viewDim.y || i%size != 0 )  continue;
		dim = (i == 0 || i == (int)g_point.size()-1) ? 5*size : 2*size;		// where it begins, and where it ends
		m_pPixmap->FillPart(RECT(pos.x-dim-size, pos.y-dim-size, pos.x+dim+size, pos.y+dim+size), RGB(0, 0, 0));
		m_pPixmap->FillPart(RECT(pos.x-dim, pos.y-dim, pos.x+dim, pos.y+dim), table_color[g_point[i].run%NBCOLOR]);
	}
	for ( i=0 ; i<(int)g_point.size() ; i++ )
	{
		if ( !g_point[i].bDead )  continue;
		pos = g_point[i].pos-view;
		dim = 10*size;
		if ( pos.x < -dim || pos.y < -dim || pos.x >= g_viewDim.x+dim || pos.y >= g_viewDim.y+dim )  continue;
		m_pPixmap->FillPart(RECT(pos.x-dim-size, pos.y-dim-size, pos.x+dim+size, pos.y+dim+size), RGB(0, 0, 0));
		m_pPixmap->FillPart(RECT(pos.x-dim, pos.y-dim, pos.x+dim, pos.y+dim), COLORDEAD);
		for ( dim=-6 ; dim<6 ; dim++ )
		{
			m_pPixmap->FillPart(RECT(pos.x+(dim-1)*size, pos.y+dim*size, pos.x+(dim+2)*size, pos.y+(dim+1)*size), RGB(255, 255, 255));
			m_pPixmap->FillPart(RECT(pos.x+(dim-1)*size, pos.y-(dim+1)*size, pos.x+(dim+2)*size, pos.y-dim*size), RGB(255, 255, 255));
		}
	}
}
