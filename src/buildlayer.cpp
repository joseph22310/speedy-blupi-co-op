// BuildLayer.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildtour.h"
#include "buildview.h"
#include "decor.h"
#include "def.h"
#include "event.h"
#include "mapfile.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"

// Not in the original: a level has three layers, the objects, the blocks and the decoration behind them. In this window (see
// buildside.h), the player can hide them and lock them. What is hidden or locked isn't found by the mouse, and it stays as it is
// whatever he does: CDecor::LayersKeep puts it back after each change (see CDecor::UndoAfter). Only the undo and what others build
// at the same time still change it. This is only for the editor: it isn't kept with the level, and each test shows everything.

#define ROWDY		22
#define STATEDX		54			// the two buttons of a layer

static const int	table_name[NBLAYER] = { TX_LAYEROBJECTS, TX_LAYERBLOCKS, TX_LAYERBACK };

static int			g_hide = 0, g_lock = 0;		// a bit for each layer
static int			g_level = -1;				// in this level

BOOL LayerIsHidden(int layer)
{
	return (g_hide >> layer) & 1;
}

BOOL LayerIsClosed(int layer)
{
	return ((g_hide|g_lock) >> layer) & 1;
}

BOOL LayersAreUsed()
{
	return (g_hide|g_lock) != 0;
}

// In another level, everything is open again.

void LayersOpen(int level)
{
	if ( level != g_level )  g_hide = g_lock = 0;
	g_level = level;
}

void LayersTour(int what)
{
	static int	hide = 0, lock = 0;

	if ( what == TOUR_KEEP )
	{
		hide = g_hide;
		lock = g_lock;
	}
	g_hide = (what == TOUR_BACK) ? hide : 0;
	g_lock = (what == TOUR_BACK) ? lock : 0;
}

// For example "Hidden: Blocks   Locked: Decoration"

void LayersGetText(char* pText, int size)
{
	char	text[60];
	int		i, k, layers;

	*pText = 0;
	for ( k=0 ; k<2 ; k++ )
	{
		layers = (k == 0) ? g_hide : g_lock & ~g_hide;
		if ( layers == 0 )  continue;
		if ( *pText != 0 )  strncat(pText, "   ", size-strlen(pText)-1);
		LoadString((k == 0) ? TX_LAYERHIDDEN : TX_LAYERLOCKED, text, sizeof(text));
		strncat(pText, text, size-strlen(pText)-1);
		for ( i=0 ; i<NBLAYER ; i++ )
		{
			if ( !((layers >> i) & 1) )  continue;
			strncat(pText, ((layers & ((1<<i)-1)) == 0) ? ": " : ", ", size-strlen(pText)-1);
			LoadString(table_name[i], text, sizeof(text));
			strncat(pText, text, size-strlen(pText)-1);
		}
	}
}

// Is this one left out in the picture that is drawn now? Not in the maps and in the pictures for the AI helper.

BOOL CDecor::LayerHides(int layer)
{
	return g_hide != 0 && m_phase == WM_PHASE_BUILD && !g_bMap && LayerIsHidden(layer);
}

/////////////////////////////////////////////////////////////////////////////
// The window

void CEvent::LayersPlace(SideLook* pLook)
{
	pLook->name   = TX_LAYERS;
	pLook->nbRow  = NBLAYER;
	pLook->dyRow  = ROWDY;
	pLook->dyFoot = 3*DIMLITTLEY+6;
}

void CEvent::LayersPress(int what, int value)
{
	int		bit = 1<<value, all = (1<<NBLAYER)-1;

	if ( what == HIT_ROW )
	{
		if ( (g_hide|g_lock) == (all & ~bit) )  g_hide = g_lock = 0;		// again: all of them
		else
		{
			g_hide &= ~bit;
			g_lock  = all & ~bit;
		}
	}
	else if ( what == HIT_SHOW )  g_hide ^= bit;
	else if ( what == HIT_LOCK )  g_lock ^= bit;
	else return;
	BuildDragStop();
	BoxClose();
	PileClose();
	BuildShow();
}

static void DrawState(CPixmap* pPixmap, int what, int row, RECT rect, int name, BOOL bOn)
{
	char	text[40];

	SideAddHit(what, row, rect);
	SideDrawButton(pPixmap, what, row, rect, bOn);
	LoadString(name, text, sizeof(text));
	pPixmap->SetInk(256, bOn ? RGB(255, 255, 255) : RGB(190, 178, 150));
	BoxDrawMiddle(pPixmap, (rect.left+rect.right)/2, rect.top+1, text, FONTLITTLE);
	pPixmap->SetInk(256);
}

void CEvent::LayersDrawRow(int row, RECT rect)
{
	char	text[60];
	RECT	state = RECT(rect.right-STATEDX-3, rect.top+3, rect.right-3, rect.bottom-3);
	int		all = (1<<NBLAYER)-1;

	SideDrawRow(m_pPixmap, row, rect, (g_hide|g_lock) == (all & ~(1<<row)));
	LoadString(table_name[row], text, sizeof(text));
	SideDrawFit(m_pPixmap, POINT(rect.left+7, rect.top+2), text, rect.right-rect.left-2*STATEDX-20, FONTWHITE);
	if ( !LayerIsHidden(row) )  DrawState(m_pPixmap, HIT_LOCK, row, state, LayerIsClosed(row) ? TX_LAYERLOCKED : TX_LAYERFREE, LayerIsClosed(row));
	OffsetRect(&state, -STATEDX-4, 0);
	DrawState(m_pPixmap, HIT_SHOW, row, state, LayerIsHidden(row) ? TX_LAYERHIDDEN : TX_LAYERSHOWN, LayerIsHidden(row));
}

void CEvent::LayersDraw(RECT foot)
{
	char	text[200];

	LoadString(TX_LAYERSFOOT, text, sizeof(text));
	SideDrawLines(m_pPixmap, RECT(foot.left+2, foot.top+4, foot.right, foot.bottom), text, FONTLITTLE, 3);
}
