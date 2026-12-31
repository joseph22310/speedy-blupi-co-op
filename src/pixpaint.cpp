// PixPaint.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include "chestdoor.h"
#include "colors.h"
#include "custom.h"
#include "def.h"
#include "hub.h"
#include "ice.h"
#include "paint.h"
#include "pixmap.h"
#include "recolor.h"
#include "surface.h"
#include "teleport.h"

// Not in the original: pictures that are in no file. They are made when they are needed, and kept as long as there is a place
// for them: blocks and objects with another color (paint.h), slime with another color (SlimeGetColor), and ice (ice.h).

#define NOTHING			0x0000FF	// transparent, like in all pictures
#define NBWAY			16			// so many places can have the picture of a key. The oldest one goes first
#define NBSTORE			2
#define NBCELL			2048

typedef struct
{
	int		channel;		// where they are
	int		dim;			// of one of them
	int		nb;
	int		nbRow;			// so many next to each other
}
StoreKind;

typedef struct
{
	DWORD64	key;			// 0: free
	DWORD	time;
	DWORD	batch;			// the last list of jobs that may need it, see drawjob.h
	BOOL	bClear;			// one sees through a part of it
}
StoreCell;

static const StoreKind	table_store[NBSTORE] = { { CHPAINT, 64, NBCELL, 32 }, { CHSLIME, 160, 64, 8 } };

static StoreCell	g_cell[NBSTORE][NBCELL];
static DWORD		g_time = 0;
static int			g_top[CHMAX+1][ICON_CUSTOMEND];	// for the samples of the rules: how bright they are, 0: not known yet

// The pictures of the game are other ones now.

void CPixmap::PaintFlush()
{
	int		i;

	for ( i=0 ; i<NBSTORE ; i++ )  Flush(table_store[i].channel);
	ZeroMemory(g_cell, sizeof(g_cell));
	ZeroMemory(g_top, sizeof(g_top));
}

static int GetHash(DWORD64 key, int nb)
{
	key ^= key >> 33;
	key *= 0xFF51AFD7ED558CCDui64;
	key ^= key >> 33;
	return (int)(key % (DWORD)(nb/NBWAY)) * NBWAY;
}

// How bright is this kind of picture? So many of its pixels (in percent) aren't brighter than that.

int CPixmap::PaintGetTop(const PaintRule* pRule)
{
	static int	nbLevel[256];
	static DWORD	ice[DIMICE*DIMICE];
	int			channel = pRule->channel, x, y, level, nb = 0, sum = 0;
	RECT		rect;
	POINT		offset;
	DWORD		pixel;

	if ( g_top[channel][pRule->sample] != 0 )  return g_top[channel][pRule->sample];
	ZeroMemory(nbLevel, sizeof(nbLevel));
	if ( channel == CHOBJECT && pRule->sample == ICON_ICE )
	{
		IceMake(ice, 0, NBICESHAPE-1);
		for ( x=0 ; x<DIMICE*DIMICE ; x++ )  nbLevel[PaintGetLevel(pRule, ice[x])] ++, nb ++;
	}
	else if ( FindIcon(&channel, pRule->sample, &rect, &offset) )
	{
		for ( y=rect.top ; y<min(rect.bottom, m_pSurface[channel]->GetDy()) ; y++ )
		{
			for ( x=rect.left ; x<min(rect.right, m_pSurface[channel]->GetDx()) ; x++ )
			{
				pixel = m_pSurface[channel]->ReadRow(y)[x] & 0xFFFFFF;
				if ( pixel == NOTHING || !PaintIsPart(pRule, pixel) )  continue;
				nbLevel[PaintGetLevel(pRule, pixel)] ++;
				nb ++;
			}
		}
	}
	for ( level=0 ; level<255 ; level++ )
	{
		sum += nbLevel[level];
		if ( nb > 0 && sum*100 >= nb*pRule->most )  break;
	}
	return g_top[pRule->channel][pRule->sample] = max(level, 32);
}

// The usual color of a picture, about: 0xRRGGBB.

DWORD CPixmap::PaintGetUsual(int channel, int rank)
{
	const PaintRule*	pRule = PaintGetRule(channel, rank);
	COLORREF	color;
	RECT		rect;
	POINT		offset;
	DWORD		pixel;
	int			c, x, y, nb = 0, sum[3] = { 0 }, top;

	if ( pRule == NULL )  return 0;
	if ( channel == CHOBJECT && pRule->sample == ICON_ICE )  return 0x98C8EC;
	if ( channel == CHOBJECT && TeleIsOneWay(rank) )
	{
		color = CustomGetColor((rank-ICON_ENTER)%NBCUSTOMCOLOR);
		return (DWORD)GetRValue(color)<<16 | (DWORD)GetGValue(color)<<8 | (DWORD)GetBValue(color);
	}
	top = PaintGetTop(pRule);
	if ( !FindIcon(&channel, (channel == CHOBJECT) ? BlockGetRule(rank) : rank, &rect, &offset) )  return 0;
	for ( y=rect.top ; y<min(rect.bottom, m_pSurface[channel]->GetDy()) ; y++ )
	{
		for ( x=rect.left ; x<min(rect.right, m_pSurface[channel]->GetDx()) ; x++ )
		{
			pixel = m_pSurface[channel]->ReadRow(y)[x] & 0xFFFFFF;
			if ( pixel == NOTHING || !PaintIsPart(pRule, pixel) || PaintGetLevel(pRule, pixel) < top*2/3 || PaintGetLevel(pRule, pixel) > top )  continue;
			for ( c=0 ; c<3 ; c++ )  sum[c] += pixel >> 8*c & 0xFF;
			nb ++;
		}
	}
	return (nb == 0) ? 0x808080 : (DWORD)(sum[2]/nb)<<16 | (DWORD)(sum[1]/nb)<<8 | (DWORD)(sum[0]/nb);
}

// Is a picture of CHPAINT partly transparent ? The others are drawn faster.

BOOL CPixmap::PaintIsClear(int rank)
{
	return g_cell[0][rank].bClear;
}

#define NEEDBELOW	0		// where the sign with the number is on a teleporter

// Finds a picture, or makes it. Returns FALSE if it is the usual one (or if there is no memory). In paint, there is a color
// (see PAINT_ON), in slime another one (see SlimeGetColor), in shape a number for ice, or how many chests a teleporter needs.

BOOL CPixmap::PaintFind(int* pChannel, int* pRank, DWORD paint, int slime, int shape)
{
	static DWORD		ice[DIMICE*DIMICE], door[DIMDOOR*DIMDOOR], color[256], body[NBBODYSHADE];
	const DWORD*		pIce = NULL;
	const PaintRule*	pRule = NULL;
	const StoreKind*	pStore;
	StoreCell*			pCell;
	CSurface*			pSurface;
	RECT				rect;
	POINT				offset;
	DWORD64				key;
	const DWORD			*pSrc, *pOther = NULL;
	DWORD				*pDst, pixel;
	int					channel = *pChannel, i, best, first, store, x, y, dx, dy, top = 0;
	BOOL				bIce = (channel == CHOBJECT && *pRank >= ICON_ICE && *pRank < ICON_ICE+NBICE), bClear = FALSE;
	BOOL				bNeed = (channel == CHOBJECT && shape != 0 && TeleHasNeed(*pRank));
	BOOL				bSign = (channel == CHOBJECT && HubSignIs(*pRank));
	BOOL				bDoor = (channel == CHOBJECT && ChestDoorIs(*pRank)), bBody = (channel == CHBLUPI && (paint & PAINT_ON) && slime == 0 && m_pSurface[CHBLUPI4] != NULL);

	if ( bSign )  paint = slime = 0;		// its picture has it, see HubSignMake
	if ( paint & PAINT_ON )
	{
		pRule = PaintGetRule(channel, *pRank);
		if ( pRule != NULL )  top = PaintGetTop(pRule);
	}
	if ( pRule == NULL && !bBody )  paint = 0;
	if ( slime != 0 )  paint = 0;
	if ( paint != 0 && channel == CHOBJECT && TeleIsOneWay(*pRank) )  *pRank += 2-(*pRank-ICON_ENTER)%NBCUSTOMCOLOR;	// they are all made of the blue one
	if ( paint == 0 && slime == 0 && !bIce && !bDoor && !bNeed && !bSign )  return FALSE;

	if ( bIce )
	{
		SetRect(&rect, 0, 0, DIMICE, DIMICE);
		offset = POINT(0, 0);
		shape  = IceSimplify(*pRank-ICON_ICE, shape);
	}
	else if ( bDoor || bNeed || bSign )
	{
		SetRect(&rect, 0, 0, DIMDOOR, DIMDOOR);
		offset = POINT(0, 0);
	}
	else if ( !FindIcon(&channel, *pRank, &rect, &offset) || offset.x < 0 || offset.y < 0 )  return FALSE;
	dx = offset.x + rect.right-rect.left;
	dy = offset.y + rect.bottom-rect.top;
	store = (dx <= table_store[0].dim && dy <= table_store[0].dim) ? 0 : 1;
	pStore = &table_store[store];
	if ( dx > pStore->dim || dy > pStore->dim )  return FALSE;

	if ( m_pSurface[pStore->channel] == NULL )
	{
		pSurface = new CSurface(pStore->nbRow*pStore->dim, pStore->nb/pStore->nbRow*pStore->dim);
		if ( pSurface->GetDx() == 0 )
		{
			delete pSurface;
			return FALSE;
		}
		m_pSurface[pStore->channel] = pSurface;
		m_totalDim[pStore->channel] = POINT(pSurface->GetDx(), pSurface->GetDy());
		m_iconDim[pStore->channel]  = POINT(pStore->dim, pStore->dim);
		SetTransparent(pStore->channel, RGB(0, 0, 255));
		if ( store == 0 )  pSurface->SetClear();		// for ice
		ZeroMemory(g_cell[store], sizeof(g_cell[store]));
	}
	pSurface = m_pSurface[pStore->channel];

	key = (DWORD64)(channel*1000 + *pRank + 1) << 44 | (DWORD64)((bIce || bNeed) ? shape : 0) << 34 | (DWORD64)(slime != 0) << 33 | (DWORD64)(bDoor != FALSE) << 63;
	key |= (slime != 0) ? (DWORD)slime : paint & (PAINT_ON|0xFFFFFF);
	if ( bSign )  key = (DWORD64)3 << 62 | HubSignGetSerial(*pRank);
	first = GetHash(key, pStore->nb);
	*pChannel = pStore->channel;
	for ( i=first ; i<first+NBWAY && bSign && g_cell[store][i].key != key ; i++ );
	if ( bSign && i == first+NBWAY )  HubSignMake(*pRank, door);		// this can need one of these places, too
	best = first;
	for ( i=first ; i<first+NBWAY ; i++ )
	{
		pCell = &g_cell[store][i];
		if ( pCell->key == key )
		{
			pCell->time  = ++g_time;
			pCell->batch = g_drawBatch;
			*pRank = i;
			return TRUE;
		}
		if ( pCell->time < g_cell[store][best].time )  best = i;
	}

	if ( g_cell[store][best].batch == g_drawBatch )  DrawFlush();
	if ( bIce )
	{
		pIce = IceGet(*pRank-ICON_ICE, shape);
		if ( pIce == NULL )
		{
			IceMake(ice, *pRank-ICON_ICE, shape);
			pIce = ice;
		}
		for ( i=0 ; i<256 ; i++ )  color[i] = (pRule != NULL) ? PaintChange(i<<16, pRule, top, paint & 0xFFFFFF) : 0;	// only this byte counts, see PaintGetLevel
	}
	if ( bDoor )  ChestDoorMake(door, ChestDoorGet(*pRank));
	if ( bNeed )
	{
		ChestDoorRead(*pRank, door);
		for ( i=0 ; i<DIMDOOR*DIMDOOR && pRule != NULL ; i++ )  door[i] = PaintChange(door[i], pRule, top, paint & 0xFFFFFF);
		ChestSignMake(door, shape, NEEDBELOW);
	}
	if ( bBody )  BodyMakeShades(paint & 0xFFFFFF, body);
	for ( y=0 ; y<pStore->dim ; y++ )
	{
		pDst = pSurface->GetRowNow(best/pStore->nbRow*pStore->dim + y) + best%pStore->nbRow*pStore->dim;
		if ( bIce )
		{
			for ( x=0 ; x<DIMICE ; x++ )
			{
				pixel = *pIce++;
				if ( pixel >> 24 != 0 )  bClear = TRUE;
				if ( pRule != NULL && (pixel & 0xFFFFFF) != NOTHING )  pixel = (pixel & 0xFF000000) | color[pixel >> 16 & 0xFF];
				pDst[x] = pixel;
			}
			continue;
		}
		if ( bNeed || bSign )
		{
			memcpy(pDst, door+y*DIMDOOR, DIMDOOR*sizeof(DWORD));
			continue;
		}
		if ( bDoor )
		{
			for ( x=0 ; x<DIMDOOR ; x++ )  pDst[x] = (pRule != NULL) ? PaintChange(door[y*DIMDOOR+x], pRule, top, paint & 0xFFFFFF) : door[y*DIMDOOR+x];
			continue;
		}
		for ( x=0 ; x<pStore->dim ; x++ )  pDst[x] = NOTHING;
		if ( y < offset.y || y >= dy || rect.top+y-offset.y >= m_pSurface[channel]->GetDy() )  continue;
		pSrc = m_pSurface[channel]->ReadRow(rect.top+y-offset.y) + rect.left;
		if ( bBody )  pOther = m_pSurface[CHBLUPI4]->ReadRow(rect.top+y-offset.y) + rect.left;
		for ( x=offset.x ; x<dx && rect.left+x-offset.x < m_pSurface[channel]->GetDx() ; x++ )
		{
			pDst[x] = pSrc[x-offset.x] & 0xFFFFFF;
			if ( slime != 0 )            pDst[x] = SlimeChange(pDst[x], slime);
			else if ( bBody )          pDst[x] = BodyChange(pDst[x], pOther[x-offset.x], body);
			else if ( pRule != NULL )  pDst[x] = PaintChange(pDst[x], pRule, top, paint & 0xFFFFFF);
		}
	}
	g_cell[store][best].bClear = bClear;
	g_cell[store][best].batch = g_drawBatch;
	g_cell[store][best].key  = key;
	g_cell[store][best].time = ++g_time;
	*pRank = best;
	return TRUE;
}

// Like QuickIcon.

void CPixmap::PaintIcon(int channel, int rank, POINT pos, DWORD paint, int shape)
{
	PaintFind(&channel, &rank, paint, 0, shape);
	QuickIcon(channel, rank, pos);
}

void CPixmap::SlimeIcon(int channel, int rank, POINT pos, int slime)
{
	if ( slime != 0 )  PaintFind(&channel, &rank, 0, slime, 0);
	QuickIcon(channel, rank, pos);
}

// Draws it in the middle of this rectangle, as large as possible, but not larger than usual. It can be one of a button too.
// ink: all of it has this color, 0xRRGGBB (0: its own colors).

void CPixmap::PaintSmall(int channel, int rank, RECT dest, DWORD paint, int slime, DWORD ink)
{
	static DWORD	small_[DIMTAKE*DIMTAKE];
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	POINT		most = POINT(dest.right-dest.left, dest.bottom-dest.top), dim;
	int			i;

	if ( pDst == NULL || !PaintTake(channel, rank, most, paint, slime, small_, &dim) )  return;
	for ( i=0 ; i<DIMTAKE*DIMTAKE && ink != 0 ; i++ )  small_[i] = (small_[i] & 0xFF000000) | ink;
	pDst->DrawSmall(dest.left+(most.x-dim.x)/2, dest.top+(most.y-dim.y)/2, small_, DIMTAKE);
}

// Only makes this small picture: DIMTAKE * DIMTAKE pixels like those of CSurface::GetSmall. It is at the left above, and so
// large. Returns FALSE if there is none.

BOOL CPixmap::PaintTake(int channel, int rank, POINT most, DWORD paint, int slime, DWORD* pSmall, POINT* pDim)
{
	CSurface*	pSrc;
	RECT		rect, part;
	POINT		offset;
	double		zoom;
	int			x, y, nbx;

	PaintFind(&channel, &rank, paint, slime, 0);
	if ( !FindIcon(&channel, rank, &rect, &offset) )
	{
		if ( channel < 0 || channel >= MAXIMAGE || m_pSurface[channel] == NULL || m_iconDim[channel].x == 0 )  return FALSE;
		nbx = max(m_totalDim[channel].x/m_iconDim[channel].x, 1);
		rect.left   = rank%nbx*m_iconDim[channel].x;
		rect.top    = rank/nbx*m_iconDim[channel].y;
		rect.right  = rect.left+m_iconDim[channel].x;
		rect.bottom = rect.top+m_iconDim[channel].y;
	}
	pSrc = m_pSurface[channel];
	rect.right  = min(rect.right, pSrc->GetDx());
	rect.bottom = min(rect.bottom, pSrc->GetDy());

	part = RECT(rect.right, rect.bottom, rect.left, rect.top);		// without what is empty around it
	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		for ( x=rect.left ; x<rect.right ; x++ )
		{
			if ( (pSrc->ReadRow(y)[x] & 0xFFFFFF) == NOTHING )  continue;
			part.left   = min(part.left, x);
			part.right  = max(part.right, x+1);
			part.top    = min(part.top, y);
			part.bottom = max(part.bottom, y+1);
		}
	}
	if ( part.left >= part.right )  return FALSE;
	zoom = min((double)min(most.x, DIMTAKE)/(part.right-part.left), (double)min(most.y, DIMTAKE)/(part.bottom-part.top));
	zoom = min(zoom, 1.0);
	pSrc->GetSmall(pSmall, DIMTAKE, part, POINT(0, 0), zoom);
	*pDim = POINT((int)ceil((part.right-part.left)*zoom-0.001), (int)ceil((part.bottom-part.top)*zoom-0.001));
	return TRUE;
}
