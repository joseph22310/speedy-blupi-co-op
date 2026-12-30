// BuildFill.cpp
//

#include <windows.h>
#include <string.h>
#include "build.h"
#include "def.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "view.h"

// Not in the original: fills a part of the level with one click (the key F).
//
// - An area without blocks gets the current item, up to the blocks around it. What is behind it and in it doesn't matter:
//   pictures and objects are no blocks.
// - A click on a block is for all blocks of the same item that are connected with it. They become the current one.
// - The right button deletes them.
//
// A frame shows what that is before he clicks. What happens then is in CEvent::FillPress.

#define MAXKNOWN		1024
#define FRAMETIME		200			// ms: somebody else can have changed something there
#define FRAMECOST		20			// it is looked for again after so many times what it takes: a level can be large
#define COLORFILL		RGB(255, 220, 48)
#define COLORNOFILL		RGB(110, 110, 110)

static Grid<BYTE>	g_found;		// these cells belong to it
static Grid<int>	g_list;			// the same: x*dimY+y
static int			g_nbFound = 0;
static DWORD		g_time, g_cost;

struct FillKind
{
	int			icon;
	BOOL		bItem;				// is it an item of the menus?
	BuildItem	item;
	char		known[MAXKNOWN];	// for each block: 1 -> it is one of these, -1 -> it isn't
};

static BOOL IsSameKind(const FillKind* pKind, int icon)
{
	BuildItem	item;

	if ( icon == pKind->icon )              return TRUE;
	if ( icon == -1 || pKind->icon == -1 )  return FALSE;
	return pKind->bItem && BuildFindBlock(FALSE, icon, &item) && item.menu == pKind->item.menu && item.index == pKind->item.index;
}

static BOOL IsKind(FillKind* pKind, int icon)
{
	if ( icon < 0 || icon >= MAXKNOWN )  return IsSameKind(pKind, icon);
	if ( pKind->known[icon] == 0 )  pKind->known[icon] = IsSameKind(pKind, icon) ? 1 : -1;
	return pKind->known[icon] == 1;
}

POINT FillGet(int rank)
{
	return POINT(g_list.cell[rank]/g_list.dimY, g_list.cell[rank]%g_list.dimY);
}

BOOL FillIsIn(int x, int y)
{
	return x >= 0 && y >= 0 && x < g_found.dimX && y < g_found.dimY && g_found[x][y];
}

// The cell under the mouse. With a large picture, ScreenPosToCelPos isn't always this one.

POINT CDecor::FillGetCel(POINT pos)
{
	POINT	view = GetPosView();

	if ( !ViewHasPos(pos) )  return POINT(-1, -1);
	pos = POINT((view.x+pos.x)/DIMOBJX, (view.y+pos.y)/DIMOBJY);
	return IsValidCel(pos) ? pos : POINT(-1, -1);
}

// Finds all that is connected with this cell. Only a corner isn't enough. The first one is the cell itself.

int CDecor::FillFind(POINT cel, BOOL bNow)
{
	static const int	table_side[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	static FillKind		kind;
	DWORD	begin = GetTickCount();
	POINT	at;
	int		i, side;

	if ( !bNow && g_nbFound > 0 && g_found.dimX == g_celX && g_found.dimY == g_celY && FillIsIn(cel.x, cel.y) && begin-g_time < max(FRAMETIME, g_cost*FRAMECOST) )  return g_nbFound;
	g_nbFound = 0;
	g_found.SetDim(g_celX, g_celY);
	g_list.SetDim(g_celX, g_celY);
	ZeroMemory(g_found.cell, g_found.GetSize());
	if ( !IsValidCel(cel) )  return 0;

	ZeroMemory(&kind, sizeof(kind));
	kind.icon  = m_decor[cel.x][cel.y].icon;
	kind.bItem = (kind.icon != -1 && BuildFindBlock(FALSE, kind.icon, &kind.item));
	g_found[cel.x][cel.y] = TRUE;
	g_list.cell[g_nbFound++] = cel.x*g_celY+cel.y;
	for ( i=0 ; i<g_nbFound ; i++ )
	{
		cel = FillGet(i);
		for ( side=0 ; side<4 ; side++ )
		{
			at = POINT(cel.x+table_side[side][0], cel.y+table_side[side][1]);
			if ( !IsValidCel(at) || g_found[at.x][at.y] || !IsKind(&kind, m_decor[at.x][at.y].icon) )  continue;
			g_found[at.x][at.y] = TRUE;
			g_list.cell[g_nbFound++] = at.x*g_celY+at.y;
		}
	}
	g_time = GetTickCount();
	g_cost = g_time-begin;
	return g_nbFound;
}

// Deletes the blocks that have been found.

void CDecor::FillEmpty()
{
	int		i;

	for ( i=0 ; i<g_nbFound ; i++ )  CellClear(&m_decor[FillGet(i).x][FillGet(i).y], 1);
	for ( i=0 ; i<g_nbFound ; i++ )  AdaptBorder(FillGet(i));
	m_liftEnd = -1;
}

void CDecor::FillDraw()
{
	POINT	cel = FillGetCel(g_build.mouse);

	if ( m_posCelHili.x == -1 || cel.x == -1 )  return;
	if ( !BuildHasFill(m_decor[cel.x][cel.y].icon == -1) )
	{
		m_pPixmap->DrawFrame(BuildToScreen(RECT(cel.x, cel.y, cel.x+1, cel.y+1)), COLORNOFILL);
		return;
	}
	FillFind(cel, FALSE);
	DrawAround(FillIsIn, COLORFILL);
}
