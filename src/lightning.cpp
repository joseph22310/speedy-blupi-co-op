// Lightning.cpp
//

#include <windows.h>
#include "decor.h"
#include "def.h"
#include "lightning.h"
#include "misc.h"
#include "paint.h"

int		g_buildLightning = 0;

// How long should it be? A level of the original has no number: there, it is the lightning that it has.

int CDecor::LightningGetLength(POINT cel)
{
	int		i, length = CellGetPaint(&m_decor[cel.x][cel.y]) >> LENGTHSHIFT;

	if ( length != 0 )  return min(length, LIGHTNINGMOST);
	for ( i=1 ; cel.y+i<g_celY && m_decor[cel.x][cel.y+i].icon == ICON_LIGHTNING ; i++ );
	return max(i-1, LIGHTNINGUSUAL);
}

void CDecor::LightningSetLength(POINT cel, int length)
{
	Cellule*	pCell = &m_decor[cel.x][cel.y];

	if ( pCell->icon != ICON_LIGHTNINGMAKER )  return;
	length = min(max(length, 1), LIGHTNINGMOST);
	CellSetPaint(pCell, (CellGetPaint(pCell) & ~PAINT_LENGTH) | ((length == LIGHTNINGUSUAL) ? 0 : (DWORD)length<<LENGTHSHIFT));
	LightningPlace(cel, length);
}

// The lightning of this machine goes down until there is a block. What is below that, or longer, goes away.

void CDecor::LightningPlace(POINT cel, int length)
{
	int		i;

	for ( i=1 ; i<=length && cel.y+i<g_celY ; i++ )
	{
		if ( m_decor[cel.x][cel.y+i].icon == ICON_LIGHTNING )  continue;
		if ( m_decor[cel.x][cel.y+i].icon != -1 )  return;
		m_decor[cel.x][cel.y+i].icon = ICON_LIGHTNING;
	}
	LightningRemove(POINT(cel.x, cel.y+i));
}

// From this cell on

void CDecor::LightningRemove(POINT cel)
{
	for ( ; cel.y<g_celY && m_decor[cel.x][cel.y].icon == ICON_LIGHTNING ; cel.y++ )  m_decor[cel.x][cel.y].icon = -1;
}

// The block of this cell is another one now: is there a machine, or a way for the lightning of one above it?

void CDecor::LightningAdapt(POINT cel)
{
	int		y, icon = m_decor[cel.x][cel.y].icon;

	if ( icon == ICON_LIGHTNINGMAKER )
	{
		LightningPlace(cel, LightningGetLength(cel));
		return;
	}
	if ( icon == ICON_LIGHTNING )  return;
	if ( icon == -1 )
	{
		for ( y=cel.y-1 ; y>=0 && (m_decor[cel.x][y].icon == ICON_LIGHTNING || m_decor[cel.x][y].icon == -1) && cel.y-y<LIGHTNINGMOST ; y-- );
		if ( y >= 0 && m_decor[cel.x][y].icon == ICON_LIGHTNINGMAKER )  LightningPlace(POINT(cel.x, y), LightningGetLength(POINT(cel.x, y)));
		if ( m_decor[cel.x][cel.y].icon == ICON_LIGHTNING )  return;
	}
	LightningRemove(POINT(cel.x, cel.y+1));
}

// The same for an area where many blocks are new. Nothing of the lightning stays without its machine.

void CDecor::BuildLightning(RECT area)
{
	int		x, y, icon;

	for ( x=max(area.left, 0) ; x<min(area.right, g_celX) ; x++ )
	{
		for ( y=max(area.top-LIGHTNINGMOST, 0) ; y<min(area.bottom+LIGHTNINGUSUAL, g_celY) ; y++ )
		{
			icon = m_decor[x][y].icon;
			if ( icon == ICON_LIGHTNINGMAKER )  LightningPlace(POINT(x, y), LightningGetLength(POINT(x, y)));
			if ( icon == ICON_LIGHTNING && (y == 0 || (m_decor[x][y-1].icon != ICON_LIGHTNINGMAKER && m_decor[x][y-1].icon != ICON_LIGHTNING)) )  LightningRemove(POINT(x, y));
		}
	}
}

// Long lightning is seen as a whole when Blupi is next to a part of it, and it is heard where he is. blupi: his place. pPos: the
// one of this cell. pbSound: is it the one that is heard? For all others, and in all levels of the original, nothing is different.

BOOL CDecor::LightningIsNear(POINT cel, POINT blupi, BOOL* pbSound)
{
	int		top, bottom;

	for ( top=cel.y ; top>0 && m_decor[cel.x][top-1].icon == ICON_LIGHTNING ; top-- );
	if ( top == 0 || (CellGetPaint(&m_decor[cel.x][top-1])>>LENGTHSHIFT) <= LIGHTNINGUSUAL )  return FALSE;
	for ( bottom=cel.y ; bottom<g_celY-1 && m_decor[cel.x][bottom+1].icon == ICON_LIGHTNING ; bottom++ );
	*pbSound = (m_decor[cel.x][top-1].icon == ICON_LIGHTNINGMAKER && cel.y == min(max((blupi.y+DIMBLUPIY/2)/DIMOBJY, top), bottom));
	return blupi.y >= top*DIMOBJY-500 && blupi.y <= bottom*DIMOBJY+500;		// the same distance as in BlitzActif
}
