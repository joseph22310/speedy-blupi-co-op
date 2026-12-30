// Teleport.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "custom.h"
#include "def.h"
#include "misc.h"
#include "paint.h"
#include "teleport.h"

#define FIRST		330			// the usual ones: four kinds
#define NBKIND		4

static BOOL IsUsual(int icon)
{
	return icon >= FIRST && icon < FIRST+NBKIND;
}

static BOOL IsEnter(int icon)
{
	return icon >= ICON_ENTER && icon < ICON_ENTER+NBCUSTOMCOLOR;
}

static BOOL IsExit(int icon)
{
	return icon >= ICON_EXIT && icon < ICON_EXIT+NBCUSTOMCOLOR;
}

BOOL TeleIsOneWay(int icon)
{
	return IsEnter(icon) || IsExit(icon);
}

BOOL TeleIs(int icon)
{
	return IsUsual(icon) || TeleIsOneWay(icon);
}

// Can the first one lead to the second one at all?

static BOOL IsFor(int from, int to)
{
	return IsUsual(from) ? IsUsual(to) : (IsEnter(from) && IsExit(to));
}

static BOOL IsSameKind(int from, int to)
{
	return IsUsual(from) ? from == to : from-ICON_ENTER == to-ICON_EXIT;
}

static void Link(TelePlace* pList, int nb)
{
	int		i, j;

	for ( i=0 ; i<nb ; i++ )
	{
		for ( j=0 ; j<nb && pList[i].paint != 0 ; j++ )
		{
			if ( i == j || pList[i].paint != pList[j].paint || (!IsFor(pList[i].icon, pList[j].icon) && !IsFor(pList[j].icon, pList[i].icon)) )  continue;
			pList[i].bLinked = TRUE;
			break;
		}
	}
}

int TeleGetGoal(const TelePlace* pList, int nb, int rank)
{
	const TelePlace*	p = &pList[rank];
	int		i, first = -1;

	for ( i=0 ; i<nb ; i++ )
	{
		if ( i == rank || !IsFor(p->icon, pList[i].icon) || p->bLinked != pList[i].bLinked )  continue;
		if ( p->bLinked && p->paint != pList[i].paint )  continue;
		if ( IsSameKind(p->icon, pList[i].icon) )  return i;
		if ( p->bLinked && first == -1 )  first = i;
	}
	return first;
}

BOOL TeleIsNewest(const TelePlace* pList, int nb)
{
	int		i, j;

	for ( i=0 ; i<nb && !pList[i].bLinked ; i++ );
	if ( i == nb )  return FALSE;
	for ( i=0 ; i<nb ; i++ )
	{
		for ( j=0 ; j<nb && (i == j || !IsFor(pList[i].icon, pList[j].icon) || !IsSameKind(pList[i].icon, pList[j].icon)) ; j++ );
		if ( TeleGetGoal(pList, nb, i) != ((j < nb) ? j : -1) )  return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////

static int Count(int (*pGet)(const void*, int), const void* pCell, int nb)
{
	int		i, count = 0;

	for ( i=0 ; i<nb ; i++ )  count += TeleIs(pGet(pCell, i)) ? 1 : 0;
	return count;
}

static int GetIcon(const void* pCell, int i)
{
	return ((const Cellule*)pCell)[i].icon;
}

static int GetFileIcon(const void* pCell, int i)
{
	return ((const FileCell*)pCell)[i].icon;
}

int TeleCollect(const Cellule* pCell, int nb, TelePlace** ppList)
{
	TelePlace*	pList = (TelePlace*)calloc(Count(GetIcon, pCell, nb)+1, sizeof(TelePlace));
	DWORD		paint;
	int			i, count = 0;

	*ppList = pList;
	if ( pList == NULL )  return 0;
	for ( i=0 ; i<nb ; i++ )
	{
		if ( !TeleIs(pCell[i].icon) )  continue;
		paint = CellGetPaint(&pCell[i]);
		if ( paint & PAINT_GHOST )  continue;
		pList[count].cell  = i;
		pList[count].icon  = pCell[i].icon;
		pList[count].paint = (paint & PAINT_ON) ? paint : 0;
		count ++;
	}
	Link(pList, count);
	return count;
}

int TeleCollectFile(const void* pLevel, int size, TelePlace** ppList)
{
	const FileCell*	pCell = (const FileCell*)((const BYTE*)pLevel+sizeof(DescFile));
	int			nb = LevelGetNbCell(pLevel), i, count = 0, nbKept = 0, paint = LevelGetPaint(pLevel, size);
	TelePlace*	pList = (TelePlace*)calloc(Count(GetFileIcon, pCell, nb)+1, sizeof(TelePlace));

	*ppList = pList;
	if ( pList == NULL )  return 0;
	for ( i=0 ; i<nb ; i++ )
	{
		if ( !TeleIs(pCell[i].icon) )  continue;
		pList[count].cell = i;
		pList[count].icon = pCell[i].icon;
		count ++;
	}
	if ( paint == 0 )  return count;
	PaintFindSome((const BYTE*)pLevel+paint, size-paint, &pList[0].cell, &pList[0].paint, sizeof(TelePlace), count);
	for ( i=0 ; i<count ; i++ )
	{
		if ( pList[i].paint & PAINT_GHOST )  continue;
		if ( !(pList[i].paint & PAINT_ON) )  pList[i].paint = 0;
		pList[nbKept++] = pList[i];
	}
	Link(pList, nbKept);
	return nbKept;
}
