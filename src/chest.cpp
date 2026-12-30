// Chest.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "build.h"
#include "buildbox.h"
#include "chest.h"
#include "custom.h"
#include "def.h"
#include "game.h"
#include "misc.h"
#include "pixmap.h"
#include "text.h"
#include "view.h"

int ChestGetGroup(const MoveObject* pObject)
{
	int		group = pObject->icon >> CHESTBITS;

	return (pObject->type == TYPE_TRESOR && group > 0 && group <= MAXCHESTGROUP) ? group : 0;
}

void ChestSetGroup(MoveObject* pObject, int group)
{
	pObject->icon = (pObject->icon & ((1<<CHESTBITS)-1)) | min(max(group, 0), MAXCHESTGROUP)<<CHESTBITS;
}

// How many chests are there, for the counter?

int CDecor::ChestCount()
{
	BYTE	bSeen[MAXCHESTGROUP+1] = { 0 };
	int		i, group, nb = 0;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_TRESOR )  continue;
		group = ChestGetGroup(&m_moveObject[i]);
		if ( group == 0 || !bSeen[group] )  nb ++;
		bSeen[group] = TRUE;
	}
	return nb;
}

// Blupi has taken this one: the others go too. Those that he may see leave some stars.

void CDecor::ChestTakeOthers(int rank)
{
	static const int	star[4] = { -60, 60, 10, -10 };
	int		group = ChestGetGroup(&m_moveObject[rank]), i, j;
	POINT	pos, from = m_moveObject[rank].posCurrent;

	if ( group == 0 )  return;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( i == rank || ChestGetGroup(&m_moveObject[i]) != group )  continue;
		pos = m_moveObject[i].posCurrent;
		m_moveObject[i].type = 0;
		if ( HasFirstRules() || abs(pos.x-from.x) > LXIMAGE || abs(pos.y-from.y) > LYIMAGE )  continue;
		for ( j=0 ; j<4 ; j++ )  ObjectStart(pos, TYPE_TRESORTRACK, star[j]);
	}
}

/////////////////////////////////////////////////////////////////////////////
// In the editor: the number of each connected chest is above it (CDecor::CustomDrawInfo), and dots go from one to the next one.
// All of them are shown as long as the player has this item, otherwise only those of the chest under his mouse.

#define DOTSTEP		9			// pixels in the layer of the counters

static void DrawDots(CPixmap* pPixmap, POINT from, POINT to)
{
	POINT	dim = GetHudDim(), pos;
	int		i, nb = max(max(abs(to.x-from.x), abs(to.y-from.y))/DOTSTEP, 1);

	if ( max(from.x, to.x) < 0 || max(from.y, to.y) < 0 || min(from.x, to.x) > dim.x || min(from.y, to.y) > dim.y )  return;
	for ( i=1 ; i<nb ; i++ )
	{
		pos = POINT(from.x+(to.x-from.x)*i/nb, from.y+(to.y-from.y)*i/nb);
		if ( pos.x < 0 || pos.y < 0 || pos.x > dim.x || pos.y > dim.y )  continue;
		pPixmap->FillPart(RECT(pos.x-2, pos.y-2, pos.x+2, pos.y+2), RGB(0, 0, 0));
		pPixmap->FillPart(RECT(pos.x-1, pos.y-1, pos.x+1, pos.y+1), COLOREDGE);
	}
}

void CDecor::ChestDrawLines()
{
	POINT	last[MAXCHESTGROUP+1], view = GetPosView(), pos;
	BYTE	bSeen[MAXCHESTGROUP+1] = { 0 };
	int		i, group, part, only = 0;

	if ( !BuildShowsChests() )
	{
		i = BuildFindAt(g_build.mouse, &part);
		if ( i != -1 )  only = ChestGetGroup(&m_moveObject[i]);
		if ( only == 0 )  return;
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		group = ChestGetGroup(&m_moveObject[i]);
		if ( group == 0 || (only != 0 && group != only) )  continue;
		pos = ViewToHud(POINT(m_moveObject[i].posStart.x+DIMOBJX/2-view.x, m_moveObject[i].posStart.y+DIMOBJY/2-view.y));
		if ( bSeen[group] )  DrawDots(m_pPixmap, last[group], pos);
		last[group]  = pos;
		bSeen[group] = TRUE;
	}
}
