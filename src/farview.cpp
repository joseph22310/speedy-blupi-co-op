// FarView.cpp
//

#include <windows.h>
#include <string.h>
#include "def.h"
#include "farview.h"
#include "misc.h"

#define NBFAR		16384				// a power of 2
#define MAXFAR		12000				// not more of them, or it would take longer to find one
#define MAXFARPIXEL	(6*1024*1024)		// all of them together

typedef struct
{
	CSurface*	pSrc;
	DWORD		version;			// of its pixels, see CSurface::GetVersion
	RECT		rect;
	POINT		offset;
	int			size;
	BOOL		bKey;
	CSurface*	pSmall;
}
FarIcon;

static FarIcon	g_far[NBFAR];		// pSrc is NULL where there is none
static int		g_nbFar = 0;
static int		g_nbPixel = 0;

void FarFree()
{
	int		i;

	for ( i=0 ; i<NBFAR ; i++ )  delete g_far[i].pSmall;		// what is still to be drawn with it is drawn now
	ZeroMemory(g_far, sizeof(g_far));
	g_nbFar = g_nbPixel = 0;
}

static DWORD GetPlace(const CSurface* pSrc, const RECT& rect, POINT offset, int size, BOOL bKey)
{
	DWORD	hash = (DWORD)(DWORD_PTR)pSrc >> 4;

	hash = hash*31 + rect.left;
	hash = hash*8191 + rect.top;
	hash = hash*131 + rect.right;
	hash = hash*131 + rect.bottom;
	hash = hash*31 + offset.x + offset.y*4 + size*16 + bKey*128;
	hash *= 2654435769u;
	return hash >> 18;		// NBFAR
}

// Each pixel is the mean of all those that it stands for. Its highest byte tells how transparent it is, see surface.h.

static CSurface* MakeSmall(CSurface* pSrc, const RECT& rect, POINT offset, int size, BOOL bKey)
{
	int			dx = rect.right-rect.left, dy = rect.bottom-rect.top, x, y, sx, sy, part, all, sum[3], c;
	POINT		dim = POINT((offset.x+dx+size-1)/size, (offset.y+dy+size-1)/size);
	CSurface*	pSmall = new CSurface(dim.x, dim.y);
	DWORD		key = pSrc->GetKey(), pixel;
	const DWORD*	s;
	DWORD*		d;
	BOOL		bClear = FALSE;

	if ( pSmall->GetDx() == 0 )
	{
		delete pSmall;
		return NULL;
	}
	pSmall->SetNoKey();
	for ( y=0 ; y<dim.y ; y++ )
	{
		d = pSmall->GetRow(y);
		for ( x=0 ; x<dim.x ; x++ )
		{
			all = sum[0] = sum[1] = sum[2] = 0;
			for ( sy=max(y*size-offset.y, 0) ; sy<min((y+1)*size-offset.y, dy) ; sy++ )
			{
				s = pSrc->ReadRow(rect.top+sy)+rect.left;
				for ( sx=max(x*size-offset.x, 0) ; sx<min((x+1)*size-offset.x, dx) ; sx++ )
				{
					pixel = s[sx];
					if ( bKey && pixel == key )  continue;
					part = 255-(pSrc->IsClear() ? pixel >> 24 : 0);
					all += part;
					for ( c=0 ; c<3 ; c++ )  sum[c] += ((pixel >> (c*8)) & 0xFF)*part;
				}
			}
			if ( all == 0 )
			{
				d[x] = NOPIXEL;
				bClear = TRUE;
				continue;
			}
			pixel = (DWORD)(255-all/(size*size)) << 24;
			if ( pixel != 0 )  bClear = TRUE;
			for ( c=0 ; c<3 ; c++ )  pixel |= (DWORD)((sum[c]+all/2)/all) << (c*8);
			d[x] = pixel;
		}
	}
	if ( bClear )  pSmall->SetClear();		// without it, drawing is faster
	return pSmall;
}

CSurface* FarGet(CSurface* pSrc, const RECT& rect, POINT offset, int size, BOOL bKey)
{
	FarIcon*	pIcon;
	DWORD		place;

	if ( pSrc == NULL || rect.left < 0 || rect.top < 0 || rect.left >= rect.right || rect.top >= rect.bottom ||
		 rect.right > pSrc->GetDx() || rect.bottom > pSrc->GetDy() )  return NULL;

	for ( place=GetPlace(pSrc, rect, offset, size, bKey) ; g_far[place].pSrc!=NULL ; place=(place+1)%NBFAR )
	{
		pIcon = &g_far[place];
		if ( pIcon->pSrc == pSrc && pIcon->size == size && pIcon->bKey == bKey && pIcon->offset.x == offset.x && pIcon->offset.y == offset.y &&
			 EqualRect(&pIcon->rect, &rect) )  break;
	}
	pIcon = &g_far[place];
	if ( pIcon->pSrc != NULL && pIcon->version == pSrc->GetVersion() )  return pIcon->pSmall;

	if ( pIcon->pSrc != NULL )		// something else has been drawn there since then
	{
		if ( pIcon->pSmall != NULL )  g_nbPixel -= pIcon->pSmall->GetDx()*pIcon->pSmall->GetDy();
		delete pIcon->pSmall;
		pIcon->pSmall = NULL;
	}
	else
	{
		if ( g_nbFar >= MAXFAR || g_nbPixel >= MAXFARPIXEL )
		{
			FarFree();
			pIcon = &g_far[GetPlace(pSrc, rect, offset, size, bKey)];
		}
		pIcon->pSrc   = pSrc;
		pIcon->rect   = rect;
		pIcon->offset = offset;
		pIcon->size   = size;
		pIcon->bKey   = bKey;
		g_nbFar ++;
	}
	pIcon->version = pSrc->GetVersion();
	pIcon->pSmall  = MakeSmall(pSrc, rect, offset, size, bKey);
	if ( pIcon->pSmall != NULL )  g_nbPixel += pIcon->pSmall->GetDx()*pIcon->pSmall->GetDy();
	return pIcon->pSmall;
}
