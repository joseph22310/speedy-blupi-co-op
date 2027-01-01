// Paint.cpp
//

#include <windows.h>
#include <string.h>
#include "build.h"
#include "buildview.h"
#include "coop.h"
#include "custom.h"
#include "deccustom.h"
#include "ice.h"
#include "mapfile.h"
#include "misc.h"
#include "paint.h"
#include "electric.h"
#include "gravity.h"
#include "lightning.h"
#include "pixmap.h"
#include "recolor.h"
#include "teleport.h"
#include "view.h"

// Not in the original, see paint.h.

DWORD CellGetPaint(const Cellule* pCell)
{
	return pCell->flag<<24 | pCell->red<<16 | pCell->green<<8 | pCell->blue;
}

// What looks the same must also have the same numbers.

static DWORD Usual(DWORD paint)
{
	return (paint & PAINT_ON) ? paint : paint & PAINT_KEEP;
}

void CellSetPaint(Cellule* pCell, DWORD paint)
{
	paint = Usual(paint);
	pCell->flag  = (BYTE)(paint >> 24);
	pCell->red   = (BYTE)(paint >> 16);
	pCell->green = (BYTE)(paint >> 8);
	pCell->blue  = (BYTE)paint;
}

BOOL CellIsSame(const Cellule* pA, const Cellule* pB)
{
	return memcmp(pA, pB, sizeof(Cellule)) == 0;
}

void CellClear(Cellule* pCell, int nb)
{
	static const Cellule	none = { -1 };

	while ( nb-- > 0 )  *pCell++ = none;
}

void CellRead(Cellule* pCell, const FileCell* pFrom, int nb)
{
	CellClear(pCell, nb);
	while ( nb-- > 0 )  (pCell++)->icon = (pFrom++)->icon;
}

void CellWrite(FileCell* pTo, const Cellule* pCell, int nb)
{
	while ( nb-- > 0 )  (pTo++)->icon = (pCell++)->icon;
}

/////////////////////////////////////////////////////////////////////////////
// An object. The files of the original have 0 or 0xCDCD in both numbers.

#define DEPTHPAINT		0x5000		// MoveObject::depth: this, the red part above 4 bits, and the depth
#define DEPTHKIND		0x6000		// the same for a kind of bomb in the place of a color (electric.h), above 4 bits
#define DEPTHBODY		0x7000		// the same for PAINT_BODY
#define DEPTHMASK		0xF008
#define DEPTHBOTH		0x8000		// for PAINT_BOTH: above 3 bits, there are 11 bits of it
#define DEPTHBOTHMASK	0xC000

static BOOL HasPaint(const MoveObject* pObject)
{
	return (pObject->depth & DEPTHMASK) == DEPTHPAINT;
}

static BOOL HasKind(const MoveObject* pObject)
{
	return (pObject->depth & DEPTHMASK) == DEPTHKIND;
}

static BOOL HasBody(const MoveObject* pObject)
{
	return (pObject->depth & DEPTHMASK) == DEPTHBODY && BodyHas(pObject->type);
}

static BOOL HasBoth(const MoveObject* pObject)
{
	return (pObject->depth & DEPTHBOTHMASK) == DEPTHBOTH && BodyHas(pObject->type);
}

DWORD ObjectGetRaw(const MoveObject* pObject)
{
	if ( HasKind(pObject) )  return pObject->depth>>4 & 0xFF;
	if ( HasBody(pObject) )  return PAINT_BODY | (pObject->depth>>4 & 0xFF)<<16 | (WORD)pObject->unknown2;
	if ( HasBoth(pObject) )  return PAINT_BOTH | (pObject->depth>>3 & 0x7FF)<<16 | (WORD)pObject->unknown2;
	return HasPaint(pObject) ? PAINT_ON | (pObject->depth>>4 & 0xFF)<<16 | (WORD)pObject->unknown2 : 0;
}

static void Set(MoveObject* pObject, int depth, DWORD paint)
{
	if ( paint & PAINT_BOTH )
	{
		pObject->depth    = (short)(DEPTHBOTH | (paint>>16 & 0x7FF)<<3 | depth);
		pObject->unknown2 = (short)paint;
		return;
	}
	if ( paint & (PAINT_ON|PAINT_BODY) )
	{
		pObject->depth    = (short)(((paint & PAINT_BODY) ? DEPTHBODY : DEPTHPAINT) | (paint>>16 & 0xFF)<<4 | depth);
		pObject->unknown2 = (short)paint;
		return;
	}
	if ( HasPaint(pObject) || HasBody(pObject) || HasBoth(pObject) )  pObject->unknown2 = 0;
	pObject->depth = (short)((paint != 0 && paint < BOMBKINDS) ? DEPTHKIND | paint<<4 | depth : depth);
}

void ObjectSetRaw(MoveObject* pObject, DWORD raw)
{
	Set(pObject, ObjectGetDepth(pObject), raw);
}

DWORD ObjectGetPaint(const MoveObject* pObject)
{
	return BodyHas(pObject->type) ? BodyGet(pObject) : ObjectGetRaw(pObject);
}

void ObjectSetPaint(MoveObject* pObject, DWORD paint)
{
	if ( BodyHas(pObject->type) )  BodySet(pObject, paint);
	else                           ObjectSetRaw(pObject, paint);
}

int ObjectGetDepth(const MoveObject* pObject)
{
	if ( HasPaint(pObject) || HasKind(pObject) || HasBody(pObject) || HasBoth(pObject) )  return pObject->depth & MAXDEPTH;
	return (pObject->depth > 0 && pObject->depth <= MAXDEPTH) ? pObject->depth : 0;		// in old files, there can be anything
}

void ObjectSetDepth(MoveObject* pObject, int depth)
{
	Set(pObject, min(max(depth, 0), MAXDEPTH), ObjectGetRaw(pObject));
}

BOOL LevelHasObjectPaint(const void* pLevel, int size)
{
	const MoveObject*	pObject;
	int		i;

	for ( i=0 ; pLevel!=NULL && i<LevelGetNbObject(pLevel, size) ; i++ )
	{
		pObject = LevelGetObject((void*)pLevel, i);
		if ( pObject->type != 0 && ObjectGetRaw(pObject) != 0 )  return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// In a file

#define PAINT_MAGIC		0x746E6950		// "Pint"

#pragma pack(push, 1)

typedef struct
{
	DWORD	magic;
	int		nbRun;			// so many of them come behind it. First the blocks of m_decor, then those of m_bigDecor
}
PaintPart;

typedef struct				// so many cells with the same paint, one after the other. Those behind the last one have none
{
	WORD	nb;
	DWORD	paint;
}
PaintRun;

#pragma pack(pop)

static DWORD GetPaint(const Cellule* pDecor, const Cellule* pBigDecor, int nb, int i)
{
	return (i < nb) ? CellGetPaint(&pDecor[i]) : CellGetPaint(&pBigDecor[i-nb]);
}

// Returns how many there are. pRun can be NULL.

static int Pack(PaintRun* pRun, const Cellule* pDecor, const Cellule* pBigDecor, int nb)
{
	int		i, j, nbRun = 0, last = 2*nb;
	DWORD	paint;

	while ( last > 0 && GetPaint(pDecor, pBigDecor, nb, last-1) == 0 )  last --;
	for ( i=0 ; i<last ; i+=j, nbRun++ )
	{
		paint = GetPaint(pDecor, pBigDecor, nb, i);
		for ( j=1 ; j<0xFFFF && i+j<last && GetPaint(pDecor, pBigDecor, nb, i+j) == paint ; j++ );
		if ( pRun == NULL )  continue;
		pRun[nbRun].nb    = (WORD)j;
		pRun[nbRun].paint = paint;
	}
	return nbRun;
}

int PaintSize(const Cellule* pDecor, const Cellule* pBigDecor, int nb)
{
	int		nbRun = Pack(NULL, pDecor, pBigDecor, nb);

	return (nbRun == 0) ? 0 : sizeof(PaintPart)+nbRun*sizeof(PaintRun);
}

void PaintWrite(BYTE* pPart, const Cellule* pDecor, const Cellule* pBigDecor, int nb)
{
	PaintPart	part = { PAINT_MAGIC };

	part.nbRun = Pack((PaintRun*)(pPart+sizeof(part)), pDecor, pBigDecor, nb);
	memcpy(pPart, &part, sizeof(part));
}

int PaintGetSize(const void* pPart, int size)
{
	PaintPart	part;

	if ( size < (int)sizeof(part) )  return 0;
	memcpy(&part, pPart, sizeof(part));
	if ( part.magic != PAINT_MAGIC || part.nbRun <= 0 || part.nbRun > (size-(int)sizeof(part))/(int)sizeof(PaintRun) )  return 0;
	return sizeof(part)+part.nbRun*sizeof(PaintRun);
}

// Such a part can come from somebody else. What isn't possible doesn't count.

void PaintRead(const void* pPart, int size, Cellule* pDecor, Cellule* pBigDecor, int nb, BOOL bPlay)
{
	const PaintRun*	pRun = (const PaintRun*)((const BYTE*)pPart+sizeof(PaintPart));
	int		i = 0, j, nbRun;

	size = PaintGetSize(pPart, size);
	if ( size == 0 )  return;
	nbRun = (size-(int)sizeof(PaintPart))/(int)sizeof(PaintRun);
	for ( ; nbRun>0 ; nbRun--, pRun++ )
	{
		for ( j=0 ; j<pRun->nb && i<2*nb ; j++, i++ )
		{
			if ( pRun->paint == 0 )  continue;
			if ( i >= nb )                                                     CellSetPaint(&pBigDecor[i-nb], pRun->paint & ~PAINT_KEEP);
			else if ( LightningIsMaker(pDecor[i].icon) || GravityIsMachine(pDecor[i].icon) || TeleHasNeed(pDecor[i].icon) || bPlay )  CellSetPaint(&pDecor[i], pRun->paint);
			else                                                               CellSetPaint(&pDecor[i], pRun->paint & ~PAINT_LENGTH);
		}
	}
	for ( i=0 ; i<nb && !bPlay ; i++ )
	{
		if ( pDecor[i].icon == -1 )     CellSetPaint(&pDecor[i], 0);
		if ( pBigDecor[i].icon == -1 )  CellSetPaint(&pBigDecor[i], 0);
	}
}

void PaintFindSome(const void* pPart, int size, const int* pCell, DWORD* pPaint, int step, int nb)
{
	const PaintRun*	pRun = (const PaintRun*)((const BYTE*)pPart+sizeof(PaintPart));
	int		end = 0, nbRun;

	size = PaintGetSize(pPart, size);
	if ( size == 0 )  return;
	nbRun = (size-(int)sizeof(PaintPart))/(int)sizeof(PaintRun);
	for ( ; nbRun>0 && nb>0 ; nbRun--, pRun++ )
	{
		end += pRun->nb;
		for ( ; nb>0 && *pCell<end ; nb-- )
		{
			*pPaint = pRun->paint;
			pCell   = (const int*)((const BYTE*)pCell+step);
			pPaint  = (DWORD*)((BYTE*)pPaint+step);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// A level is played: what nobody touches is only a picture from now on

void CDecor::GhostHide()
{
	int		i, x, y, icon;

	for ( i=0 ; i<m_decor.GetNb() ; i++ )
	{
		if ( !(CellGetPaint(&m_decor.cell[i]) & PAINT_GHOST) || m_decor.cell[i].icon == -1 )  continue;
		m_ghost.cell[i] = m_decor.cell[i].icon;
		m_decor.cell[i].icon = -1;
	}

	// Up to version 1.63, water below such a block had no surface, as below any other block: he could not get out there.
	for ( x=0 ; x<g_celX ; x++ )
	{
		for ( y=1 ; y<g_celY ; y++ )
		{
			icon = m_decor[x][y].icon;
			if ( !WaterIsDeep(icon) || m_ghost[x][y-1] == -1 || m_decor[x][y-1].icon != -1 )  continue;
			m_ghost[x][y] = icon;			// for GhostShow
			m_decor[x][y].icon = icon+1;
		}
	}
}

// Back in the editor.

void CDecor::GhostShow()
{
	int		i;

	for ( i=0 ; i<m_decor.GetNb() ; i++ )
	{
		if ( m_ghost.cell[i] == -1 )  continue;
		m_decor.cell[i].icon = m_ghost.cell[i];
		m_ghost.cell[i] = -1;
	}
}

// The block that the picture shows here.

int CDecor::GetShownCell(int x, int y)
{
	if ( LayerHides(LAYER_BLOCKS) )  return -1;
	return (m_decor[x][y].icon == -1) ? m_ghost[x][y] : m_decor[x][y].icon;
}

// What is around a block of ice, see ice.h. Outside of the level, it goes on.

static BOOL IceGoesOn(int icon, BOOL bThin)
{
	return icon >= ICON_ICE && icon < ICON_ICE+NBICE && (bThin || icon != ICON_ICE+NBICE-1);
}

static const POINT	table_near[8] = { { 0, -1 }, { 1, -1 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 } };

int CDecor::IceGetShape(int x, int y)
{
	int		i, shape = 0;
	BOOL	bThin = (GetShownCell(x, y) == ICON_ICE+NBICE-1);
	POINT	cel;

	for ( i=0 ; i<8 ; i++ )
	{
		cel = POINT(x+table_near[i].x, y+table_near[i].y);
		if ( !IsValidCel(cel) || IceGoesOn(GetShownCell(cel.x, cel.y), bThin) )  shape |= 1<<i;
	}
	if ( x & 1 )  shape |= ICESHAPE_ODDX;
	if ( y & 1 )  shape |= ICESHAPE_ODDY;
	return shape;
}

// The same in a piece, see decbuild.cpp.

int PieceGetShape(const BuildPiece* pPiece, int x, int y)
{
	int		i, shape = 0;
	BOOL	bThin = (pPiece->decor[x][y].icon == ICON_ICE+NBICE-1);
	POINT	cel;

	for ( i=0 ; i<8 ; i++ )
	{
		cel = POINT(x+table_near[i].x, y+table_near[i].y);
		if ( cel.x < 0 || cel.x >= pPiece->dim.x || cel.y < 0 || cel.y >= pPiece->dim.y )  continue;
		if ( IceGoesOn(pPiece->decor[cel.x][cel.y].icon, bThin) )  shape |= 1<<i;
	}
	if ( x & 1 )  shape |= ICESHAPE_ODDX;
	if ( y & 1 )  shape |= ICESHAPE_ODDY;
	return shape;
}

// The blocks that nobody touches: a dotted line around them, in the editor and with the cheat that shows what is hidden.

#define DOTLONG		6
#define DOTSTEP		10

void CDecor::GhostDrawFrames(POINT posDecor)
{
	COLORREF	color = RGB(120, 255, 255);
	POINT		pos;
	int			x, y, i;

	if ( g_bMap || (m_phase != WM_PHASE_BUILD && !m_bDrawSecret) )  return;
	for ( x=max(posDecor.x/DIMOBJX, 0) ; x<=(posDecor.x+g_viewDim.x)/DIMOBJX && x<g_celX ; x++ )
	{
		for ( y=max(posDecor.y/DIMOBJY, 0) ; y<=(posDecor.y+g_viewDim.y)/DIMOBJY && y<g_celY ; y++ )
		{
			if ( !(CellGetPaint(&m_decor[x][y]) & PAINT_GHOST) || GetShownCell(x, y) == -1 )  continue;
			pos = POINT(x*DIMOBJX-posDecor.x, y*DIMOBJY-posDecor.y);
			if ( GetViewShrink() != 1 )		// too small for the dots
			{
				m_pPixmap->FillPart(RECT(pos.x, pos.y, pos.x+DIMOBJX, pos.y+DIMOBJY), color, 70);
				continue;
			}
			for ( i=2 ; i<DIMOBJX ; i+=DOTSTEP )
			{
				m_pPixmap->FillPart(RECT(pos.x+i, pos.y+1, pos.x+i+DOTLONG, pos.y+3), color);
				m_pPixmap->FillPart(RECT(pos.x+i, pos.y+DIMOBJY-3, pos.x+i+DOTLONG, pos.y+DIMOBJY-1), color);
				m_pPixmap->FillPart(RECT(pos.x+1, pos.y+i, pos.x+3, pos.y+i+DOTLONG), color);
				m_pPixmap->FillPart(RECT(pos.x+DIMOBJX-3, pos.y+i, pos.x+DIMOBJX-1, pos.y+i+DOTLONG), color);
			}
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// Which levels have any of this?

BOOL CDecor::PaintIsLevel()
{
	int		i;

	for ( i=0 ; i<m_decor.GetNb() ; i++ )
	{
		if ( CellGetPaint(&m_decor.cell[i]) != 0 || CellGetPaint(&m_bigDecor.cell[i]) != 0 )  return TRUE;
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != 0 && ObjectGetRaw(&m_moveObject[i]) != 0 )  return TRUE;
	}
	return FALSE;
}
