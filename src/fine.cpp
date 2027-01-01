// Fine.cpp
//

#include <windows.h>
#include <math.h>
#include <emmintrin.h>
#include "def.h"
#include "surface.h"
#include "drawjob.h"
#include "fine.h"

#define MAXFINEICON	8			// for one Blupi: he, and what is around him
#define BANDFINE	32			// each core takes so many rows at once
#define HIDDEN		0xFF000001	// for nobody else, see MakeBand
#define SIZEFINE	128			// the pictures for the screen have a multiple of it, so they seldom need another size

#define MAXMEAN		6			// the smallest size has less than 4 pixels in each one of the screen

typedef struct
{
	int		first, nb;			// so many of his pixels
	WORD	part[MAXMEAN];		// 256 is everything
}
Mean;

typedef struct
{
	DWORD*	pPixel;				// a copy, each pixel is multiplied with its highest byte (255: not transparent)
	int		most;				// there is space for so many
	int		dx, dy;
	double	x, y, zoom;			// in the picture of the level
	int		part;
	WORD*	pWide;				// its rows with the width that they have on the screen, 4 numbers for each pixel
	int		mostWide;
	Mean*	pMean;				// what each column of the window is made of
	int		mostMean;
	int		first, width;		// the columns of the window
	double	top, size;			// and its rows. size: of one pixel
}
FineIcon;

typedef struct
{
	CSurface*	pPicture;
	RECT		rect;			// this part of it can be different because of him
	DWORD*		pBefore;		// what was there before him...
	DWORD*		pAfter;			// ...and with him
	int			most[2];
	FineIcon	icon[MAXFINEICON];
	int			nbIcon;
	BOOL		bBad;			// too much of it, or not enough memory
}
Fine;

static Fine			g_fine[NBFINE];
static int			g_nbFine = 0;
static BOOL			g_bFine = FALSE;	// g_fine[g_nbFine] has begun
static CSurface*	g_pScreen[NBFINE] = { NULL };
static POINT		g_dimScreen[NBFINE];

static BOOL GetSpace(void** ppMemory, int* pMost, int size)
{
	void*	pNew;

	if ( size <= *pMost )  return TRUE;
	pNew = realloc(*ppMemory, size);
	if ( pNew == NULL )  return FALSE;
	*ppMemory = pNew;
	*pMost    = size;
	return TRUE;
}

void FineClear()
{
	g_nbFine = 0;
	g_bFine  = FALSE;
}

BOOL FineIsThere()
{
	return g_nbFine > 0;
}

void FineBegin(CSurface* pPicture)
{
	Fine*	p = &g_fine[g_nbFine];

	g_bFine = (pPicture != NULL && g_nbFine < NBFINE);
	if ( !g_bFine )  return;
	p->pPicture = pPicture;
	p->nbIcon   = 0;
	p->bBad     = FALSE;
	SetRectEmpty(&p->rect);
}

static void CopyPart(CSurface* pPicture, RECT rect, DWORD* pPixel)
{
	int		y, dx = rect.right-rect.left;

	for ( y=rect.top ; y<rect.bottom ; y++ )  memcpy(pPixel+(y-rect.top)*dx, pPicture->ReadRow(y)+rect.left, dx*sizeof(DWORD));
}

// The part that he needs gets larger. What is new there is still like before him.

static BOOL Extend(Fine* p, RECT rect)
{
	RECT	all;
	DWORD*	pOld;
	int		y, dx, oldDx = p->rect.right-p->rect.left;

	UnionRect(&all, &p->rect, &rect);
	if ( EqualRect(&all, &p->rect) )  return TRUE;
	dx = all.right-all.left;
	if ( IsRectEmpty(&p->rect) )
	{
		if ( !GetSpace((void**)&p->pBefore, &p->most[0], dx*(all.bottom-all.top)*sizeof(DWORD)) )  return FALSE;
		CopyPart(p->pPicture, all, p->pBefore);
	}
	else
	{
		pOld = p->pBefore;
		p->pBefore = (DWORD*)malloc(dx*(all.bottom-all.top)*sizeof(DWORD));
		if ( p->pBefore == NULL )
		{
			p->pBefore = pOld;
			return FALSE;
		}
		p->most[0] = dx*(all.bottom-all.top)*sizeof(DWORD);
		CopyPart(p->pPicture, all, p->pBefore);
		for ( y=p->rect.top ; y<p->rect.bottom ; y++ )
		{
			memcpy(p->pBefore+(y-all.top)*dx+p->rect.left-all.left, pOld+(y-p->rect.top)*oldDx, oldDx*sizeof(DWORD));
		}
		free(pOld);
	}
	p->rect = all;
	return TRUE;
}

// The same as CSurface::BltZoom, which comes after it. x and y don't have to be whole numbers here.

void FineAdd(CSurface* pSrc, const RECT& rect, double x, double y, double zoom, RECT clip, int part, DWORD ink, BOOL bTint, int flip)
{
	Fine*			p = &g_fine[g_nbFine];
	FineIcon*		pIcon;
	RECT			place, all;
	const DWORD*	s;
	DWORD			*d, color, pixel;
	int				i, j, c, clear, dx = rect.right-rect.left, dy = rect.bottom-rect.top;
	BOOL			bTurn = (flip == FLIP_RIGHT || flip == FLIP_LEFT);

	if ( bTurn )
	{
		i  = dx;
		dx = dy;
		dy = i;
	}
	if ( !g_bFine || p->bBad || pSrc == NULL )  return;
	if ( rect.left < 0 || rect.top < 0 || rect.right > pSrc->GetDx() || rect.bottom > pSrc->GetDy() || rect.left >= rect.right || rect.top >= rect.bottom )  return;

	// One more around it, because the pixels of the level are larger.
	SetRect(&place, (int)floor(x)-1, (int)floor(y)-1, (int)ceil(x+dx*zoom)+1, (int)ceil(y+dy*zoom)+1);
	SetRect(&all, 0, 0, p->pPicture->GetDx(), p->pPicture->GetDy());
	if ( !IntersectRect(&place, &place, &all) || !IntersectRect(&place, &place, &clip) )  return;

	pIcon = &p->icon[p->nbIcon];
	if ( p->nbIcon == MAXFINEICON || !GetSpace((void**)&pIcon->pPixel, &pIcon->most, (rect.right-rect.left)*(rect.bottom-rect.top)*sizeof(DWORD)) || !Extend(p, place) )
	{
		p->bBad = TRUE;
		return;
	}
	pIcon->dx   = dx;
	pIcon->dy   = dy;
	pIcon->x    = x;
	pIcon->y    = y;
	pIcon->zoom = zoom;
	pIcon->part = part;
	for ( j=0 ; j<pIcon->dy ; j++ )
	{
		s = bTurn ? NULL : pSrc->ReadRow((flip == FLIP_UP) ? rect.bottom-1-j : rect.top+j)+rect.left;
		d = pIcon->pPixel+j*pIcon->dx;
		for ( i=0 ; i<pIcon->dx ; i++ )
		{
			pixel = bTurn ? pSrc->ReadRow((flip == FLIP_LEFT) ? rect.bottom-1-i : rect.top+i)[rect.left+j] : s[i];
			clear = pSrc->IsClear() ? pixel >> 24 : 0;
			if ( pixel == pSrc->GetKey() || clear == 255 )
			{
				d[i] = 0;
				continue;
			}
			color = pixel & 0xFFFFFF;
			if ( ink != NOPIXEL )  color = bTint ? TintPixel(color, ink) : (ink & 0xFFFFFF);
			d[i] = (DWORD)(255-clear) << 24;
			for ( c=0 ; c<24 ; c+=8 )  d[i] |= (((color >> c) & 0xFF)*(255-clear)/255) << c;
		}
	}
	p->nbIcon ++;
}

void FineEnd()
{
	Fine*	p = &g_fine[g_nbFine];

	if ( !g_bFine )  return;
	g_bFine = FALSE;
	if ( p->bBad || p->nbIcon == 0 )  return;
	if ( !GetSpace((void**)&p->pAfter, &p->most[1], (p->rect.right-p->rect.left)*(p->rect.bottom-p->rect.top)*sizeof(DWORD)) )  return;
	CopyPart(p->pPicture, p->rect, p->pAfter);
	g_nbFine ++;
}

/////////////////////////////////////////////////////////////////////////////
// For the screen

typedef struct
{
	Fine*		p;
	CSurface*	pPicture;
	CSurface*	pSurface;
	POINT		dim;
	RECT		rect;			// in the window
	int*		pColumn;		// the column of p->rect for each one of the window
	int			most;
	double		start, size;	// the rows of the picture: where the first one is, and how large they are
	int			band;			// the number of its first band
}
FineJob;

static FineJob		g_job[NBFINE];
static int			g_nbJob;

// Each pixel of the screen gets the mean of what it covers. If his pixels are larger than those of the screen, they are all sharp,
// and only between two of them there can be a mixture. So they all look equally large.
// a, b: what it covers, in his pixels. There are dim of them.

static void GetMean(Mean* pMean, double a, double b, int dim)
{
	int		i, to = min((int)ceil(b), dim), part, all = 0;

	pMean->first = max((int)floor(a), 0);
	pMean->nb    = 0;
	for ( i=pMean->first ; i<to && pMean->nb<MAXMEAN ; i++ )
	{
		part = min((int)((min(b, i+1.0)-max(a, (double)i))/(b-a)*256+0.5), 256-all);
		all += part;
		if ( part <= 0 )
		{
			if ( pMean->nb == 0 )  pMean->first ++;
			continue;
		}
		pMean->part[pMean->nb++] = (WORD)part;
	}
}

static BOOL PrepareWide(FineIcon* pIcon, double left, double size, RECT rect)
{
	int		first, last, x;

	first = max((int)floor(left), (int)rect.left);
	last  = min((int)ceil(left+pIcon->dx*size), (int)rect.right);
	pIcon->first = first;
	pIcon->width = max(last-first, 0);
	if ( !GetSpace((void**)&pIcon->pWide, &pIcon->mostWide, pIcon->width*pIcon->dy*4*sizeof(WORD)) )  return FALSE;
	if ( !GetSpace((void**)&pIcon->pMean, &pIcon->mostMean, pIcon->width*sizeof(Mean)) )  return FALSE;
	for ( x=0 ; x<pIcon->width ; x++ )  GetMean(&pIcon->pMean[x], (first+x-left)/size, (first+x+1-left)/size, pIcon->dx);
	return TRUE;
}

// This is the first half: the rows of the icons get their width.

static void MakeWide(void* pData, int i)
{
	Fine*			p = g_job[i/MAXFINEICON].p;
	FineIcon*		pIcon = &p->icon[i%MAXFINEICON];
	const DWORD*	s;
	const Mean*		pMean;
	WORD*			d;
	__m128i			zero = _mm_setzero_si128(), sum;
	int				x, y, k;

	if ( i%MAXFINEICON >= p->nbIcon )  return;
	for ( y=0 ; y<pIcon->dy ; y++ )
	{
		s = pIcon->pPixel+y*pIcon->dx;
		d = pIcon->pWide+y*pIcon->width*4;
		for ( x=0 ; x<pIcon->width ; x++ )
		{
			pMean = &pIcon->pMean[x];
			sum   = zero;
			for ( k=0 ; k<pMean->nb ; k++ )
			{
				sum = _mm_add_epi16(sum, _mm_mullo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(s[pMean->first+k]), zero), _mm_set1_epi16(pMean->part[k])));
			}
			_mm_storel_epi64((__m128i*)(d+x*4), sum);
		}
	}
}

// And the second one: a row of the window. FALSE: it is the same as the last one.

static BOOL MakeFineRow(const FineIcon* pIcon, int row, int* pLast, DWORD* pColor)
{
	Mean		mean;
	int			x, k, width = pIcon->width;
	const WORD*	s;
	__m128i		half = _mm_set1_epi16(127), sum;

	GetMean(&mean, (row-pIcon->top)/pIcon->size, (row+1-pIcon->top)/pIcon->size, pIcon->dy);
	if ( mean.nb == 1 && mean.part[0] == 256 )
	{
		if ( *pLast == mean.first )  return FALSE;
		*pLast = mean.first;
		s = pIcon->pWide+mean.first*width*4;
		for ( x=0 ; x+1<width ; x+=2 )
		{
			sum = _mm_srli_epi16(_mm_add_epi16(_mm_loadu_si128((const __m128i*)(s+x*4)), half), 8);
			_mm_storel_epi64((__m128i*)(pColor+x), _mm_packus_epi16(sum, sum));
		}
		if ( x < width )
		{
			sum = _mm_srli_epi16(_mm_add_epi16(_mm_loadl_epi64((const __m128i*)(s+x*4)), half), 8);
			pColor[x] = _mm_cvtsi128_si32(_mm_packus_epi16(sum, sum));
		}
		return TRUE;
	}

	*pLast = -1;
	for ( x=0 ; x<width ; x++ )
	{
		sum = half;
		for ( k=0 ; k<mean.nb ; k++ )
		{
			s   = pIcon->pWide+((mean.first+k)*width+x)*4;
			sum = _mm_add_epi16(sum, (mean.part[k] == 256) ? _mm_loadl_epi64((const __m128i*)s) :
															 _mm_mulhi_epu16(_mm_loadl_epi64((const __m128i*)s), _mm_set1_epi16((short)(mean.part[k] << 8))));
		}
		sum = _mm_srli_epi16(sum, 8);
		pColor[x] = _mm_cvtsi128_si32(_mm_packus_epi16(sum, sum));
	}
	return TRUE;
}

static void MakeBand(void* pData, int band)
{
	const FineJob*	pJob = &g_job[g_nbJob-1];
	Fine*			p;
	int				dx, x, y, k, c, row, lastRow = -1, alpha, column, last[MAXFINEICON];
	const DWORD		*pNow, *pBefore, *pAfter;
	DWORD			*d, *pColor, *pMemory, *pUnder, color, pixel;
	const FineIcon*	pIcon;

	while ( pJob->band > band )  pJob --;
	band -= pJob->band;
	p  = pJob->p;
	dx = p->rect.right-p->rect.left;
	pMemory = (DWORD*)malloc(pJob->dim.x*(p->nbIcon+1)*sizeof(DWORD));
	if ( pMemory == NULL )		// then he is only seen with the pixels of the level
	{
		for ( y=band*BANDFINE ; y<min((band+1)*BANDFINE, (int)pJob->dim.y) ; y++ )
		{
			d = pJob->pSurface->GetRowNow(y);
			for ( x=0 ; x<pJob->dim.x ; x++ )  d[x] = NOPIXEL;
		}
		return;
	}
	pUnder = pMemory+pJob->dim.x*p->nbIcon;
	for ( k=0 ; k<p->nbIcon ; k++ )  last[k] = -1;

	for ( y=band*BANDFINE ; y<min((band+1)*BANDFINE, (int)pJob->dim.y) ; y++ )
	{
		d   = pJob->pSurface->GetRowNow(y);
		row = min(max((int)floor((pJob->rect.top+y+0.5-pJob->start)/pJob->size), (int)p->rect.top), (int)p->rect.bottom-1);
		if ( row != lastRow )
		{
			// What is below him: 1 = something is in front of him, so it doesn't matter.
			pNow    = pJob->pPicture->ReadRow(row)+p->rect.left;
			pBefore = p->pBefore+(row-p->rect.top)*dx;
			pAfter  = p->pAfter+(row-p->rect.top)*dx;
			for ( x=0 ; x<pJob->dim.x ; x++ )
			{
				column    = pJob->pColumn[x];
				pUnder[x] = (pNow[column] != pAfter[column]) ? HIDDEN : (pBefore[column] != pAfter[column]) ? pBefore[column] & 0xFFFFFF : NOPIXEL;
			}
			lastRow = row;
		}
		memcpy(d, pUnder, pJob->dim.x*sizeof(DWORD));

		for ( k=0 ; k<p->nbIcon ; k++ )
		{
			pIcon = &p->icon[k];
			if ( pIcon->width == 0 || pJob->rect.top+y+1 <= pIcon->top || pJob->rect.top+y >= pIcon->top+pIcon->dy*pIcon->size )  continue;
			pColor = pMemory+k*pJob->dim.x;
			MakeFineRow(pIcon, pJob->rect.top+y, &last[k], pColor);
			c = pIcon->first-pJob->rect.left;
			for ( x=0 ; x<pIcon->width ; x++ )
			{
				pixel = pColor[x];
				alpha = pixel >> 24;
				if ( alpha == 0 || d[c+x] == HIDDEN )  continue;
				if ( alpha == 255 )  color = pixel & 0xFFFFFF;
				else
				{
					color  = min((pixel & 0xFF)*255/alpha, 255);
					color |= min((pixel >> 8 & 0xFF)*255/alpha, 255) << 8;
					color |= min((pixel >> 16 & 0xFF)*255/alpha, 255) << 16;
				}
				if ( alpha == 255 && pIcon->part >= 256 )  d[c+x] = color;
				else                                       BlendPixel(&d[c+x], color, (alpha+(alpha >> 7))*pIcon->part/256);
			}
		}
		for ( x=0 ; x<pJob->dim.x ; x++ )
		{
			if ( d[x] == HIDDEN )  d[x] = NOPIXEL;
		}
	}
	free(pMemory);
}

// A picture for the screen that is large enough. Beside the used part, it is always empty.

static CSurface* GetScreen(int i, POINT dim)
{
	CSurface*	pSurface = g_pScreen[i];
	POINT		size;
	int			x, y;
	DWORD*		d;

	if ( pSurface == NULL || pSurface->GetDx() < dim.x || pSurface->GetDy() < dim.y )
	{
		size.x = (max((int)dim.x, (pSurface == NULL) ? 0 : pSurface->GetDx())+SIZEFINE-1)/SIZEFINE*SIZEFINE;
		size.y = (max((int)dim.y, (pSurface == NULL) ? 0 : pSurface->GetDy())+SIZEFINE-1)/SIZEFINE*SIZEFINE;
		delete pSurface;
		pSurface = g_pScreen[i] = new CSurface(size.x, size.y);
		if ( pSurface->GetDx() == 0 )
		{
			delete pSurface;
			return g_pScreen[i] = NULL;
		}
		pSurface->Clear();
	}
	else
	{
		for ( y=0 ; y<g_dimScreen[i].y ; y++ )
		{
			d = pSurface->GetRow(y);
			for ( x=(y < dim.y) ? dim.x : 0 ; x<g_dimScreen[i].x ; x++ )  d[x] = NOPIXEL;
		}
	}
	g_dimScreen[i] = dim;
	pSurface->Ready();
	return pSurface;
}

int FineMake(CSurface* pPicture, RECT dest, POINT dim, FineLayer* pLayer)
{
	double		zoomX, zoomY;
	FineJob*	pJob;
	Fine*		p;
	RECT		rect, all;
	int			i, k, x, band = 0;

	g_nbJob = 0;
	if ( g_nbFine == 0 || pPicture == NULL || pPicture->GetDx() == 0 || pPicture->GetDy() == 0 )  return 0;
	zoomX = (double)(dest.right-dest.left)/pPicture->GetDx();
	zoomY = (double)(dest.bottom-dest.top)/pPicture->GetDy();
	if ( zoomX <= 1.01 || zoomY <= 1.01 )  return 0;		// the screen has no more pixels than the level
	SetRect(&all, 0, 0, dim.x, dim.y);

	for ( i=0 ; i<g_nbFine ; i++ )
	{
		p    = &g_fine[i];
		pJob = &g_job[g_nbJob];
		if ( p->pPicture != pPicture || p->rect.right > pPicture->GetDx() || p->rect.bottom > pPicture->GetDy() )  continue;
		SetRect(&rect, dest.left+(int)floor(p->rect.left*zoomX+0.5), dest.top+(int)floor(p->rect.top*zoomY+0.5),
					   dest.left+(int)floor(p->rect.right*zoomX+0.5), dest.top+(int)floor(p->rect.bottom*zoomY+0.5));
		if ( !IntersectRect(&pJob->rect, &rect, &all) )  continue;
		pJob->dim = POINT(pJob->rect.right-pJob->rect.left, pJob->rect.bottom-pJob->rect.top);
		if ( !GetSpace((void**)&pJob->pColumn, &pJob->most, pJob->dim.x*sizeof(int)) )  continue;
		for ( x=0 ; x<pJob->dim.x ; x++ )
		{
			pJob->pColumn[x] = min(max((int)floor((pJob->rect.left+x+0.5-dest.left)/zoomX)-(int)p->rect.left, 0), (int)(p->rect.right-p->rect.left)-1);
		}
		for ( k=0 ; k<p->nbIcon ; k++ )
		{
			p->icon[k].top  = dest.top+p->icon[k].y*zoomY;
			p->icon[k].size = p->icon[k].zoom*zoomY;
			if ( !PrepareWide(&p->icon[k], dest.left+p->icon[k].x*zoomX, p->icon[k].zoom*zoomX, pJob->rect) )  break;
		}
		if ( k < p->nbIcon || (pJob->pSurface = GetScreen(g_nbJob, pJob->dim)) == NULL )  continue;
		pJob->p        = p;
		pJob->pPicture = pPicture;
		pJob->start    = dest.top;
		pJob->size     = zoomY;
		pJob->band     = band;
		band += (pJob->dim.y+BANDFINE-1)/BANDFINE;

		pLayer[g_nbJob].pSurface = pJob->pSurface;
		pLayer[g_nbJob].dim      = pJob->dim;
		pLayer[g_nbJob].rect     = pJob->rect;
		g_nbJob ++;
	}
	if ( g_nbJob == 0 )  return 0;
	pPicture->ReadReady();
	DrawParallel(MakeWide, NULL, g_nbJob*MAXFINEICON);
	DrawParallel(MakeBand, NULL, band);
	return g_nbJob;
}
