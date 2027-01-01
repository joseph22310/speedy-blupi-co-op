// Lightning.cpp
//

#include <windows.h>
#include "custom.h"
#include "decor.h"
#include "dectables.h"
#include "def.h"
#include "lightning.h"
#include "misc.h"
#include "paint.h"

int		g_buildLightning = 0;

static const POINT	table_way[NBLIGHTNINGWAY] = { { 0, 1 }, { 1, 0 }, { -1, 0 }, { 0, -1 } };

static int WayMaker(int way)
{
	return (way == 0) ? ICON_LIGHTNINGMAKER : ICON_LIGHTNINGMORE+(way-1)*2;
}

static int FindWay(int icon)		// of a machine, or of its lightning. -1: it is something else
{
	if ( icon == ICON_LIGHTNINGMAKER || icon == ICON_LIGHTNING )  return 0;
	return (icon >= ICON_LIGHTNINGMORE && icon < ICON_LIGHTNINGMORE+(NBLIGHTNINGWAY-1)*2) ? 1+(icon-ICON_LIGHTNINGMORE)/2 : -1;
}

BOOL LightningIsMaker(int icon)
{
	int		way = FindWay(icon);

	return way != -1 && icon == WayMaker(way);
}

BOOL LightningIs(int icon)
{
	int		way = FindWay(icon);

	return way != -1 && icon != WayMaker(way);
}

POINT LightningGetWay(int icon)
{
	return table_way[max(FindWay(icon), 0)];
}

int LightningGetPicture(int icon, int rank)
{
	int		picture = table_decor_blitz[rank];

	return (picture == -1 || table_way[max(FindWay(icon), 0)].x == 0) ? picture : ICON_LIGHTNINGSIDE+picture-ICON_LIGHTNING;
}

// How long should it be? A level of the original has no number: there, it is the lightning that it has.

int CDecor::LightningGetLength(POINT cel)
{
	POINT	way = LightningGetWay(m_decor[cel.x][cel.y].icon);
	int		i, length = CellGetPaint(&m_decor[cel.x][cel.y]) >> LENGTHSHIFT;

	if ( length != 0 )  return min(length, LIGHTNINGMOST);
	for ( i=1 ; GetCellIcon(cel.x+way.x*i, cel.y+way.y*i) == m_decor[cel.x][cel.y].icon+1 ; i++ );
	return max(i-1, LIGHTNINGUSUAL);
}

void CDecor::LightningSetLength(POINT cel, int length)
{
	Cellule*	pCell = &m_decor[cel.x][cel.y];

	if ( !LightningIsMaker(pCell->icon) )  return;
	length = min(max(length, 1), LIGHTNINGMOST);
	CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_LENGTH) | ((length == LIGHTNINGUSUAL) ? 0 : (DWORD)length<<LENGTHSHIFT));
	LightningPlace(cel, length);
}

// The lightning of this machine goes on until there is a block. What is behind that, or longer, goes away.

void CDecor::LightningPlace(POINT cel, int length)
{
	int		i, icon = m_decor[cel.x][cel.y].icon+1;
	POINT	way = LightningGetWay(icon), at = cel;

	for ( i=1 ; i<=length ; i++ )
	{
		at = POINT(cel.x+way.x*i, cel.y+way.y*i);
		if ( !IsValidCel(at) )  return;
		if ( m_decor[at.x][at.y].icon == icon )  continue;
		if ( m_decor[at.x][at.y].icon != -1 )  return;
		m_decor[at.x][at.y].icon = icon;
	}
	LightningRemove(POINT(cel.x+way.x*i, cel.y+way.y*i), icon);
}

// From this cell on, as far as there is this lightning. Where it was, that of another machine can go through.

void CDecor::LightningRemove(POINT cel, int icon)
{
	POINT	way = LightningGetWay(icon), at;

	for ( at=cel ; GetCellIcon(at.x, at.y) == icon ; at.x+=way.x, at.y+=way.y )  m_decor[at.x][at.y].icon = -1;
	for ( ; cel.x!=at.x || cel.y!=at.y ; cel.x+=way.x, cel.y+=way.y )  LightningFill(cel);
}

// This cell is empty. Is there a machine whose lightning comes as far as this?

void CDecor::LightningFill(POINT cel)
{
	int		w, i, icon;
	POINT	at;

	for ( w=0 ; w<NBLIGHTNINGWAY && m_decor[cel.x][cel.y].icon==-1 ; w++ )
	{
		for ( i=1 ; i<=LIGHTNINGMOST ; i++ )
		{
			at   = POINT(cel.x-table_way[w].x*i, cel.y-table_way[w].y*i);
			icon = GetCellIcon(at.x, at.y);
			if ( !IsValidCel(at) || (icon != -1 && icon != WayMaker(w)+1) )  break;
		}
		if ( i > LIGHTNINGMOST || !IsValidCel(at) || icon != WayMaker(w) || LightningGetLength(at) < i )  continue;
		LightningPlace(at, LightningGetLength(at));
	}
}

// The block of this cell is another one now: is there a machine, or a way for the lightning of another one?

void CDecor::LightningAdapt(POINT cel)
{
	int		w, icon = m_decor[cel.x][cel.y].icon;

	if ( LightningIsMaker(icon) )  LightningPlace(cel, LightningGetLength(cel));
	if ( icon == -1 )  LightningFill(cel);
	icon = m_decor[cel.x][cel.y].icon;
	for ( w=0 ; w<NBLIGHTNINGWAY ; w++ )
	{
		if ( icon != WayMaker(w) && icon != WayMaker(w)+1 )  LightningRemove(cel+table_way[w], WayMaker(w)+1);
	}
}

// The same for an area where many blocks are new. Nothing of the lightning stays without its machine.

void CDecor::BuildLightning(RECT area)
{
	int		x, y, icon, pass;
	POINT	way;

	InflateRect(&area, LIGHTNINGMOST, LIGHTNINGMOST);
	for ( pass=0 ; pass<2 ; pass++ )
	{
		for ( x=max(area.left, 0) ; x<min(area.right, g_celX) ; x++ )
		{
			for ( y=max(area.top, 0) ; y<min(area.bottom, g_celY) ; y++ )
			{
				icon = m_decor[x][y].icon;
				if ( FindWay(icon) == -1 )  continue;
				way = LightningGetWay(icon);
				if ( pass == 1 && LightningIsMaker(icon) )  LightningPlace(POINT(x, y), LightningGetLength(POINT(x, y)));
				if ( pass == 0 && LightningIs(icon) && GetCellIcon(x-way.x, y-way.y) != icon && GetCellIcon(x-way.x, y-way.y) != icon-1 )  LightningRemove(POINT(x, y), icon);
			}
		}
	}
}

// Long lightning, and all that doesn't go down, is seen as a whole when Blupi is next to a part of it, and it is heard where he is.
// blupi: his place. pbSound: is this cell the one that is heard? For all others, and in all levels of the original, nothing is
// different.

BOOL CDecor::LightningIsNear(POINT cel, POINT blupi, BOOL* pbSound)
{
	int		icon = m_decor[cel.x][cel.y].icon, place, from, to;
	POINT	way = LightningGetWay(icon), first = cel, last = cel;

	while ( GetCellIcon(first.x-way.x, first.y-way.y) == icon )  first = first-way;
	while ( GetCellIcon(last.x+way.x, last.y+way.y) == icon )    last  = last+way;
	first = first-way;
	if ( !IsValidCel(first) )  return FALSE;
	if ( icon == 305 && (CellGetPaint(&m_decor[first.x][first.y])>>LENGTHSHIFT) <= LIGHTNINGUSUAL )  return FALSE;
	*pbSound = (m_decor[first.x][first.y].icon == icon-1);
	first = first+way;

	place = (way.x == 0) ? cel.y : cel.x;			// along the lightning
	from  = (way.x == 0) ? min(first.y, last.y) : min(first.x, last.x);
	to    = (way.x == 0) ? max(first.y, last.y) : max(first.x, last.x);
	if ( way.x != 0 )  blupi.y = blupi.x;
	if ( place != min(max((blupi.y+DIMBLUPIY/2)/DIMOBJY, from), to) )  *pbSound = FALSE;
	return blupi.y >= from*DIMOBJY-500 && blupi.y <= to*DIMOBJY+500;		// the same distance as in BlitzActif
}

// Is Blupi in lightning that goes to the side? That of the original goes down and hits him when his middle is in its cell. Here, it is
// the line in the middle of the row that he has to touch.

#define LINETOP		10
#define LINEBOTTOM	50

BOOL CDecor::LightningIsAcross(POINT pos, BOOL bAlways)
{
	POINT	cel;
	int		icon;

	if ( pos.x < -DIMBLUPIX/2 || pos.y < 0 )  return FALSE;
	cel  = POINT((pos.x+DIMBLUPIX/2)/DIMOBJX, (pos.y+LINEBOTTOM)/DIMOBJY);
	if ( cel.y*DIMOBJY+DIMOBJY/2 > pos.y+LINEBOTTOM )  cel.y --;
	icon = GetCellIcon(cel.x, cel.y);
	if ( !LightningIs(icon) || LightningGetWay(icon).x == 0 || cel.y*DIMOBJY+DIMOBJY/2 < pos.y+LINETOP )  return FALSE;
	return bAlways || BlitzActif(cel);
}
