// Surface.cpp
//

#include <windows.h>
#include <emmintrin.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "surface.h"

DWORD	CSurface::g_version = 0;

/////////////////////////////////////////////////////////////////////////////

// Constructor. The picture is black.

CSurface::CSurface(int dx, int dy)
{
	m_dx = dx;
	m_dy = dy;
	m_colorKey = 0xFFFFFF;
	m_bClear = FALSE;
	m_bLater = FALSE;
	m_batch = 0;
	m_version = ++ g_version;
	m_pPixels = (DWORD*)calloc(dx * dy, sizeof(DWORD));
	if ( m_pPixels == NULL )  m_dx = m_dy = 0;
}

// Destructor.

CSurface::~CSurface()
{
	Ready();
	free(m_pPixels);
}

// Loads a bitmap file. Returns NULL if there is an error.

CSurface* CSurface::Load(const char* pFilename)
{
	HBITMAP		hbm, hbmDst;
	HGDIOBJ		oldSrc, oldDst;
	HDC			hdcSrc, hdcDst;
	BITMAP		bm;
	BITMAPINFO	bi;
	DWORD*		pBits;
	CSurface*	pSurface = NULL;

	hbm = (HBITMAP)LoadImageA(NULL, pFilename, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE|LR_CREATEDIBSECTION);
	if ( hbm == NULL )  return NULL;
	GetObject(hbm, sizeof(bm), &bm);

	ZeroMemory(&bi, sizeof(bi));
	bi.bmiHeader.biSize        = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth       = bm.bmWidth;
	bi.bmiHeader.biHeight      = -bm.bmHeight;  // first row at the top
	bi.bmiHeader.biPlanes      = 1;
	bi.bmiHeader.biBitCount    = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	hdcSrc = CreateCompatibleDC(NULL);
	hdcDst = CreateCompatibleDC(NULL);
	hbmDst = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void**)&pBits, NULL, 0);

	if ( hdcSrc != NULL && hdcDst != NULL && hbmDst != NULL )
	{
		// Windows converts the colors.
		oldSrc = SelectObject(hdcSrc, hbm);
		oldDst = SelectObject(hdcDst, hbmDst);
		if ( BitBlt(hdcDst, 0, 0, bm.bmWidth, bm.bmHeight, hdcSrc, 0, 0, SRCCOPY) )
		{
			GdiFlush();
			pSurface = new CSurface(bm.bmWidth, bm.bmHeight);
			if ( pSurface->m_pPixels == NULL )
			{
				delete pSurface;
				pSurface = NULL;
			}
			else
			{
				for ( int i=0 ; i<bm.bmWidth*bm.bmHeight ; i++ )
				{
					pSurface->m_pPixels[i] = pBits[i] & 0xFFFFFF;
				}
				pSurface->SnapBlue();
			}
		}
		SelectObject(hdcSrc, oldSrc);
		SelectObject(hdcDst, oldDst);
	}

	if ( hbmDst != NULL )  DeleteObject(hbmDst);
	if ( hdcDst != NULL )  DeleteDC(hdcDst);
	if ( hdcSrc != NULL )  DeleteDC(hdcSrc);
	DeleteObject(hbm);
	return pSurface;
}

// The images are made for a 16-bit screen: some have pixels like RGB(0,0,254), which become the
// transparent blue RGB(0,0,255) once stored in 5-6-5. With 32 bits they stay different and appear
// as blue dots around the icons. Give them the exact blue here, as the 16-bit surface did.

void CSurface::SnapBlue()
{
	int		i, r, g, b;

	for ( i=0 ; i<m_dx*m_dy ; i++ )
	{
		r = (m_pPixels[i] >> 16) & 0xFF;
		g = (m_pPixels[i] >>  8) & 0xFF;
		b =  m_pPixels[i]        & 0xFF;

		// The second test is for the few darker pixels, RGB(0,0,240) and up, left around some icons.
		if ( (b >= 0xF8 && g < 0x04 && r < 0x08) ||
			 (b >= 0xF0 && g == 0   && r == 0  ) )
		{
			m_pPixels[i] = 0x0000FF;
		}
	}
}

// Chooses the transparent color.

void CSurface::SetColorKey(COLORREF color)
{
	m_colorKey = (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
}

// Tests if a rectangle is not empty and entirely in the picture.

BOOL CSurface::IsInside(const RECT& rect)
{
	return rect.left >= 0 && rect.left < rect.right  && rect.right  <= m_dx &&
		   rect.top  >= 0 && rect.top  < rect.bottom && rect.bottom <= m_dy;
}

// Copies a part of another picture. Like IDirectDrawSurface::BltFast, nothing at all is drawn
// if a part of the source or of the destination is outside.

BOOL CSurface::BltFast(int x, int y, CSurface* pSrc, const RECT& rect, BOOL bTransparent)
{
	RECT	dest;
	DrawJob	job;

	if ( pSrc == NULL || !pSrc->IsInside(rect) )  return FALSE;

	ZeroMemory(&job, sizeof(job));
	job.kind = bTransparent ? DRAW_KEY : DRAW_COPY;
	job.y    = y;
	job.dx   = rect.right - rect.left;
	job.dy   = rect.bottom - rect.top;
	job.key  = pSrc->m_colorKey;
	dest.left   = x;
	dest.top    = y;
	dest.right  = x + job.dx;
	dest.bottom = y + job.dy;
	if ( !IsInside(dest) )  return FALSE;

	job.pDst = m_pPixels + y * m_dx + x;
	job.pSrc = pSrc->m_pPixels + rect.top * pSrc->m_dx + rect.left;
	Draw(pSrc, job);
	return TRUE;
}

// Draws it now, or later.

void CSurface::Draw(CSurface* pSrc, const DrawJob& job)
{
	DrawJob	copy = job;

	copy.lineDst = m_dx;
	if ( pSrc != NULL )
	{
		copy.lineSrc = pSrc->m_dx;
		pSrc->ReadReady();
	}
	if ( m_bLater && pSrc != this && DrawAdd(&copy) )
	{
		m_batch = g_drawBatch;
		if ( pSrc != NULL )  pSrc->m_batch = g_drawBatch;
		return;
	}
	Ready();
	DrawRows(&copy, copy.y, copy.y + copy.dy);
}

// Fills the picture with another one that is bigger. Each pixel is the average of those that it
// stands for.

void CSurface::Reduce(CSurface* pSrc)
{
	int		x, y, sx, sy, x1, x2, y1, y2, r, g, b, nb;
	DWORD	color;

	for ( y=0 ; y<m_dy ; y++ )
	{
		y1 = y * pSrc->m_dy / m_dy;
		y2 = max((y + 1) * pSrc->m_dy / m_dy, y1 + 1);
		for ( x=0 ; x<m_dx ; x++ )
		{
			x1 = x * pSrc->m_dx / m_dx;
			x2 = max((x + 1) * pSrc->m_dx / m_dx, x1 + 1);
			r = g = b = nb = 0;
			for ( sy=y1 ; sy<y2 ; sy++ )
			{
				for ( sx=x1 ; sx<x2 ; sx++ )
				{
					color = pSrc->GetRow(sy)[sx];
					r += (color >> 16) & 0xFF;
					g += (color >>  8) & 0xFF;
					b +=  color        & 0xFF;
					nb ++;
				}
			}
			GetRow(y)[x] = ((r / nb) << 16) | ((g / nb) << 8) | (b / nb);
		}
	}
}

// Covers a part of the picture with what is at its left and its right, so that nobody can see that
// there was something. The colors go from those at one side to those at the other, and the grain is
// that of the left side.

void CSurface::Cover(RECT rect)
{
	const int	DIM = 5;	// size of the average
	int			x, y, i, j, c, s, pos, width, color;
	int			left[3], right[3], grain[3];
	DWORD		pixel;

	width = rect.right - rect.left;
	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		for ( c=0 ; c<3 ; c++ )
		{
			left[c] = right[c] = 0;
			for ( j=0 ; j<DIM ; j++ )
			{
				for ( i=0 ; i<DIM ; i++ )
				{
					left[c]  += (GetRow(y - DIM/2 + j)[rect.left - 1 - i] >> (c * 8)) & 0xFF;
					right[c] += (GetRow(y - DIM/2 + j)[rect.right + i]    >> (c * 8)) & 0xFF;
				}
			}
		}
		for ( x=0 ; x<width ; x++ )
		{
			// Back and forth in the 32 columns at the left.
			s = x % 60;
			s = rect.left - 1 - DIM/2 - ((s < 30) ? s : 60 - s);
			pixel = 0;
			for ( c=0 ; c<3 ; c++ )
			{
				grain[c] = ((GetRow(y)[s] >> (c * 8)) & 0xFF) * DIM * DIM;
				for ( j=0 ; j<DIM ; j++ )
				{
					for ( i=0 ; i<DIM ; i++ )
					{
						grain[c] -= (GetRow(y - DIM/2 + j)[s - DIM/2 + i] >> (c * 8)) & 0xFF;
					}
				}
				pos = 2 * x + 1;
				color = ((left[c] * (2 * width - pos) + right[c] * pos) / (2 * width) + grain[c]) / (DIM * DIM);
				pixel |= min(max(color, 0), 255) << (c * 8);
			}
			GetRow(y)[rect.left + x] = pixel;
		}
	}
}

// Makes the whole picture transparent.

void CSurface::Clear()
{
	Fill(NOPIXEL);
}

// Several cores do something with a large picture (see drawjob.h): each one takes some of its rows.

#define ROWS_FILL		0
#define ROWS_LAYER		1
#define ROWS_HALF		2
#define ROWS_SHOW		3
#define NBROWS			64

typedef struct
{
	int			kind;
	CSurface*	pDst;
	CSurface*	pSrc;
	RECT		rect;		// these rows, all of them
	DWORD		color;
	int			size;
}
RowsJob;

void CSurface::RowsWork(void* pData, int i)
{
	const RowsJob*	pJob = (const RowsJob*)pData;
	RECT			rect = pJob->rect;

	rect.top    = pJob->rect.top + i*NBROWS;
	rect.bottom = min(rect.top + NBROWS, pJob->rect.bottom);
	switch ( pJob->kind )
	{
		case ROWS_FILL:		pJob->pDst->FillRows(pJob->color, rect.top, rect.bottom);  break;
		case ROWS_LAYER:	pJob->pDst->TakeLayerRows(pJob->pSrc, pJob->size, rect.top, rect.bottom);  break;
		case ROWS_HALF:		pJob->pDst->TakeHalfRows(pJob->pSrc, rect);  break;
		case ROWS_SHOW:		pJob->pDst->ShowLayerRows(pJob->pSrc, rect);  break;
	}
}

void CSurface::Fill(DWORD color)
{
	RowsJob	job = { ROWS_FILL, this, NULL, { 0, 0, m_dx, m_dy }, color, 0 };

	Ready();
	DrawParallel(RowsWork, &job, (m_dy + NBROWS-1) / NBROWS);
}

void CSurface::FillRows(DWORD color, int from, int to)
{
	DWORD	*d, *end = m_pPixels + to * m_dx;

	for ( d=m_pPixels+from*m_dx ; d<end ; d++ )  *d = color;
}

// Draws another picture with another size. Its pixels with NOPIXEL are transparent.

void CSurface::DrawZoom(int x, int y, CSurface* pSrc, double zoom)
{
	int		i, j, sx, sy;
	DWORD	color;

	for ( j=max(y, 0) ; j<m_dy ; j++ )
	{
		sy = (int)((j - y + 0.5) / zoom);
		if ( sy >= pSrc->m_dy )  break;
		for ( i=max(x, 0) ; i<m_dx ; i++ )
		{
			sx = (int)((i - x + 0.5) / zoom);
			if ( sx >= pSrc->m_dx )  break;
			color = pSrc->GetRow(sy)[sx];
			if ( color != NOPIXEL )  GetRow(j)[i] = color;
		}
	}
}

// Copies a part of another picture with another size, without smoothing. The pixels are chosen
// like IDirectDrawSurface::Blt does (measured on Windows 11).

BOOL CSurface::Shrink(const RECT& dest, CSurface* pSrc, const RECT& src)
{
	int		x, y, sx, sy, dx, dy;
	DWORD	*d, *s;

	if ( pSrc == NULL || !pSrc->IsInside(src) || !IsInside(dest) )  return FALSE;

	sx = src.right - src.left;
	sy = src.bottom - src.top;
	dx = dest.right - dest.left;
	dy = dest.bottom - dest.top;

	for ( y=0 ; y<dy ; y++ )
	{
		d = GetRow(dest.top + y) + dest.left;
		s = pSrc->GetRow(src.top + min((2*y*sy + dy) / (2*dy) + 1, sy-1)) + src.left;
		for ( x=0 ; x<dx ; x++ )
		{
			d[x] = s[min((2*x*sx + dx) / (2*dx) + 1, sx-1)];
		}
	}
	return TRUE;
}

// Draws a pixel that is partly transparent: 256 = not at all, 0 = nothing to see.

static void Blend(DWORD* d, DWORD color, int part)
{
	DWORD	result = 0;
	int		c, a, b, src, dst, all;

	if ( part >= 256 )
	{
		*d = color;
		return;
	}
	src = part * 255 / 256;
	if ( *d == NOPIXEL && src > 0 )
	{
		*d = (color & 0xFFFFFF) | ((DWORD)(255 - src) << 24);	// the same as below
		return;
	}
	dst = (255 - (*d >> 24)) * (255 - src) / 255;	// what can still be seen of the pixel below
	all = src + dst;
	if ( all == 0 )  return;
	if ( (*d >> 24) == 0 )
	{
		all = 255;
		dst = 255 - src;
	}
	for ( c=0 ; c<24 ; c+=8 )
	{
		a = (*d >> c) & 0xFF;
		b = (color >> c) & 0xFF;
		result |= (DWORD)((a * dst + b * src) / all) << c;
	}
	*d = result | ((DWORD)(255 - all) << 24);
}

// What is white gets this color, what is black stays black.

static DWORD Tint(DWORD color, DWORD ink)
{
	DWORD	result = 0;
	int		c;

	for ( c=0 ; c<24 ; c+=8 )  result |= (((color >> c) & 0xFF) * ((ink >> c) & 0xFF) / 0xFF) << c;
	return result;
}

void BlendPixel(DWORD* d, DWORD color, int part)
{
	Blend(d, color, part);
}

DWORD TintPixel(DWORD color, DWORD ink)
{
	return Tint(color, ink);
}

// Copies a part of another picture that is partly transparent. With ink, all its pixels have this color,
// otherwise it is NOPIXEL. bTint: a white text with a black edge keeps its edge.

// The same as Blend, for four pixels at once and without a division. key is not drawn, and with bClear, the highest byte of a
// pixel tells how transparent it is. Returns where it had to stop, Blend does the others.

static int BlendRow(DWORD* d, const DWORD* s, int i, int end, int part, BOOL bClear, DWORD key)
{
	const __m128i	zero = _mm_setzero_si128(), keys = _mm_set1_epi32(key), one = _mm_set1_epi16(1), full = _mm_set1_epi16(255);
	const __m128i	most = _mm_set1_epi32(254), all = _mm_set1_epi32(255), rgb = _mm_set1_epi32(0xFFFFFF);
	__m128i			src, dst, skip, clear, solid, weight = _mm_set1_epi32(part*255/256), low, high, wl, wh;
	int				k, table[4];
	BOOL			bAll;

	for ( ; i+4<=end ; i+=4 )
	{
		src  = _mm_loadu_si128((const __m128i*)(s+i));
		skip = _mm_cmpeq_epi32(src, keys);
		if ( _mm_movemask_epi8(skip) == 0xFFFF )  continue;
		dst   = _mm_loadu_si128((const __m128i*)(d+i));
		clear = _mm_srli_epi32(src, 24);
		solid = _mm_cmpeq_epi32(clear, zero);
		bAll  = !bClear || _mm_movemask_epi8(solid) == 0xFFFF;
		if ( bAll && part >= 256 )
		{
			_mm_storeu_si128((__m128i*)(d+i), _mm_or_si128(_mm_and_si128(skip, dst), _mm_andnot_si128(skip, src)));
			continue;
		}
		if ( _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_srli_epi32(dst, 24), zero)) != 0xFFFF )  return i;	// Blend knows what to do then

		if ( bClear && part >= 256 )	// 256*(255-clear)/255 * 255/256 is 254-clear, or 0. What is not transparent at all has 255
		{
			weight = _mm_subs_epu16(most, clear);
			weight = _mm_or_si128(_mm_and_si128(solid, all), _mm_andnot_si128(solid, weight));
		}
		else if ( bClear )
		{
			for ( k=0 ; k<4 ; k++ )  table[k] = ((s[i+k] >> 24 != 0) ? part*(int)(255-(s[i+k] >> 24))/255 : part) * 255/256;
			weight = _mm_loadu_si128((const __m128i*)table);
		}
		wl   = _mm_or_si128(weight, _mm_slli_epi32(weight, 16));
		wh   = _mm_unpackhi_epi32(wl, wl);
		wl   = _mm_unpacklo_epi32(wl, wl);
		src  = _mm_and_si128(src, rgb);
		low  = _mm_add_epi16(_mm_mullo_epi16(_mm_unpacklo_epi8(src, zero), wl), _mm_mullo_epi16(_mm_unpacklo_epi8(dst, zero), _mm_sub_epi16(full, wl)));
		high = _mm_add_epi16(_mm_mullo_epi16(_mm_unpackhi_epi8(src, zero), wh), _mm_mullo_epi16(_mm_unpackhi_epi8(dst, zero), _mm_sub_epi16(full, wh)));
		low  = _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(low, one), _mm_srli_epi16(low, 8)), 8);		// exactly low / 255
		high = _mm_srli_epi16(_mm_add_epi16(_mm_add_epi16(high, one), _mm_srli_epi16(high, 8)), 8);
		_mm_storeu_si128((__m128i*)(d+i), _mm_or_si128(_mm_and_si128(skip, dst), _mm_andnot_si128(skip, _mm_packus_epi16(low, high))));
	}
	return i;
}

void CSurface::BltPart(int x, int y, CSurface* pSrc, const RECT& rect, int part, DWORD ink, BOOL bTint)
{
	DrawJob	job;
	int		left = max(0, -x), top = max(0, -y);

	if ( pSrc == NULL || !pSrc->IsInside(rect) )  return;

	ZeroMemory(&job, sizeof(job));
	job.kind   = DRAW_PART;
	if ( part >= 256 && ink == NOPIXEL && !pSrc->m_bClear )  job.kind = (pSrc->m_colorKey == NOPIXEL) ? DRAW_COPY : DRAW_KEY;	// the same, but faster
	job.y      = y + top;
	job.dx     = min(rect.right-rect.left, m_dx-x) - left;
	job.dy     = min(rect.bottom-rect.top, m_dy-y) - top;
	job.part   = part;
	job.key    = pSrc->m_colorKey;
	job.ink    = ink;
	job.bClear = pSrc->m_bClear;
	job.bTint  = bTint;
	if ( job.dx <= 0 || job.dy <= 0 )  return;

	job.pDst = m_pPixels + job.y * m_dx + x + left;
	job.pSrc = pSrc->m_pPixels + (rect.top + top) * pSrc->m_dx + rect.left + left;
	Draw(pSrc, job);
}

// Draws the rows of a job that are between these two rows of the picture (without the second one).

void DrawRows(const DrawJob* pJob, int from, int to)
{
	const __m128i	keys = _mm_set1_epi32(pJob->key);
	__m128i			src, dst, mask;
	DWORD*			d;
	const DWORD*	s;
	int				i, y;

	from = max(from, pJob->y);
	to   = min(to, pJob->y + pJob->dy);
	for ( y=from ; y<to ; y++ )
	{
		d = pJob->pDst + (y - pJob->y) * pJob->lineDst;
		s = pJob->pSrc + (y - pJob->y) * pJob->lineSrc;
		i = 0;
		switch ( pJob->kind )
		{
			case DRAW_COPY:
				memmove(d, s, pJob->dx * sizeof(DWORD));
				break;

			case DRAW_KEY:
				for ( ; i+4<=pJob->dx ; i+=4 )
				{
					src  = _mm_loadu_si128((const __m128i*)(s + i));
					mask = _mm_cmpeq_epi32(src, keys);  // the transparent pixels
					dst  = _mm_loadu_si128((const __m128i*)(d + i));
					_mm_storeu_si128((__m128i*)(d + i), _mm_or_si128(_mm_and_si128(mask, dst), _mm_andnot_si128(mask, src)));
				}
				for ( ; i<pJob->dx ; i++ )
				{
					if ( s[i] != pJob->key )  d[i] = s[i];
				}
				break;

			case DRAW_PART:
				if ( pJob->ink == NOPIXEL )  i = BlendRow(d, s, i, pJob->dx, pJob->part, pJob->bClear, pJob->key);
				for ( ; i<pJob->dx ; i++ )
				{
					if ( pJob->bClear && s[i] >> 24 != 0 )  Blend(&d[i], (pJob->ink == NOPIXEL) ? s[i] & 0xFFFFFF : pJob->bTint ? Tint(s[i] & 0xFFFFFF, pJob->ink) : pJob->ink, pJob->part * (int)(255 - (s[i] >> 24)) / 255);
					else if ( s[i] != pJob->key )  Blend(&d[i], (pJob->ink == NOPIXEL) ? s[i] : pJob->bTint ? Tint(s[i], pJob->ink) : pJob->ink, pJob->part);
				}
				break;

			case DRAW_FILL:
				for ( ; i<pJob->dx ; i++ )  Blend(&d[i], pJob->ink, pJob->part);
				break;
		}
	}
}

// A picture that is partly transparent (see NOPIXEL), with another size: each pixel is the mean of a part of it that is at least
// as large as one of its pixels. With a whole number, they stay sharp.

void CSurface::DrawSoft(int x, int y, CSurface* pSrc, POINT dim, double zoom, int part)
{
	double	size, left, top, wy, w, all, sum[3], *pWeight, *pw;
	int		i, j, c, sx, sy, dx, dy, nb, *pFrom, *pTo;
	const DWORD*	s;
	DWORD*	d;

	if ( zoom <= 0 )  return;
	dim.x = min((int)dim.x, pSrc->m_dx);
	dim.y = min((int)dim.y, pSrc->m_dy);
	if ( zoom == floor(zoom) )
	{
		c = (int)zoom;
		for ( j=max(-y, 0) ; j<dim.y*c && y+j<m_dy ; j++ )
		{
			s = pSrc->ReadRow(j/c);
			d = GetRow(y+j)+x;
			for ( i=max(-x, 0) ; i<dim.x*c && x+i<m_dx ; i++ )
			{
				if ( s[i/c] >> 24 == 0 && part >= 256 )  d[i] = s[i/c];
				else if ( s[i/c] != NOPIXEL )  Blend(d+i, s[i/c] & 0xFFFFFF, part*(255-(int)(s[i/c] >> 24))/255);
			}
		}
		return;
	}
	size = max(1/zoom, 1.0);
	dx   = (int)ceil(dim.x*zoom);
	dy   = (int)ceil(dim.y*zoom);
	if ( dx <= 0 )  return;

	// Which of its pixels belong to a column, and how much of them? It is the same in all rows.
	nb      = (int)size+3;
	pWeight = (double*)malloc(dx*(nb*sizeof(double)+2*sizeof(int)));
	if ( pWeight == NULL )  return;
	pFrom = (int*)(pWeight+dx*nb);
	pTo   = pFrom+dx;
	for ( i=0 ; i<dx ; i++ )
	{
		left = (i+0.5)/zoom-size/2;
		pFrom[i] = max((int)floor(left), 0);
		for ( sx=pFrom[i] ; sx<left+size && sx<dim.x ; sx++ )  pWeight[i*nb+sx-pFrom[i]] = min(left+size, sx+1.0)-max(left, (double)sx);
		pTo[i] = sx;
	}

	for ( j=max(-y, 0) ; j<dy && y+j<m_dy ; j++ )
	{
		top = (j+0.5)/zoom-size/2;
		d   = GetRow(y+j)+x;
		for ( i=max(-x, 0) ; i<dx && x+i<m_dx ; i++ )
		{
			all = sum[0] = sum[1] = sum[2] = 0;
			for ( sy=max((int)floor(top), 0) ; sy<top+size && sy<dim.y ; sy++ )
			{
				wy = min(top+size, sy+1.0)-max(top, (double)sy);
				s  = pSrc->ReadRow(sy);
				pw = pWeight+i*nb;
				for ( sx=pFrom[i] ; sx<pTo[i] ; sx++, pw++ )
				{
					if ( s[sx] == NOPIXEL )  continue;
					w = (s[sx] >> 24 == 0) ? *pw*wy : *pw*wy*(255-(s[sx] >> 24))/255;
					all += w;
					sum[0] += w*(int)(s[sx] & 0xFF);
					sum[1] += w*(int)(s[sx] >> 8 & 0xFF);
					sum[2] += w*(int)(s[sx] >> 16 & 0xFF);
				}
			}
			if ( all <= 0 )  continue;
			Blend(d+i, (DWORD)(sum[0]/all) | (DWORD)(sum[1]/all) << 8 | (DWORD)(sum[2]/all) << 16, (int)(part*all/(size*size)+0.5));
		}
	}
	free(pWeight);
}

// The same as BltPart with another size, but only inside of clip. If it gets smaller, each pixel is the mean of all those that
// it covers, or the nearest one of them with bSharp. If it gets bigger, the pixels stay sharp. flip: see surface.h.

void CSurface::BltZoom(int x, int y, CSurface* pSrc, const RECT& rect, double zoom, RECT clip, int part, DWORD ink, BOOL bTint, BOOL bSharp, int flip)
{
	int		i, j, c, sx, sy, left, top, right, bottom, nb, clear, sum[3], dx = rect.right - rect.left, dy = rect.bottom - rect.top;
	const DWORD*	s;
	DWORD	color, pixel;
	BOOL	bTurn = (flip == FLIP_RIGHT || flip == FLIP_LEFT);

	if ( pSrc == NULL || !pSrc->IsInside(rect) || zoom <= 0 )  return;
	if ( bTurn )
	{
		i  = dx;
		dx = dy;
		dy = i;
	}
	for ( j=max(y, max(clip.top, 0)) ; j<min(clip.bottom, m_dy) ; j++ )
	{
		top = (int)((j - y + (bSharp ? 0.5 : 0)) / zoom);
		if ( top >= dy )  break;
		bottom = bSharp ? top + 1 : min(max((int)((j - y + 1) / zoom), top + 1), dy);
		for ( i=max(x, max(clip.left, 0)) ; i<min(clip.right, m_dx) ; i++ )
		{
			left = (int)((i - x + (bSharp ? 0.5 : 0)) / zoom);
			if ( left >= dx )  break;
			right = bSharp ? left + 1 : min(max((int)((i - x + 1) / zoom), left + 1), dx);

			nb = clear = sum[0] = sum[1] = sum[2] = 0;
			for ( sy=top ; sy<bottom ; sy++ )
			{
				s = bTurn ? NULL : pSrc->ReadRow((flip == FLIP_UP) ? rect.bottom - 1 - sy : rect.top + sy) + rect.left;
				for ( sx=left ; sx<right ; sx++ )
				{
					pixel = bTurn ? pSrc->ReadRow((flip == FLIP_LEFT) ? rect.bottom - 1 - sx : rect.top + sx)[rect.left + sy] : s[sx];
					if ( pixel == pSrc->m_colorKey )  continue;
					for ( c=0 ; c<3 ; c++ )  sum[c] += (pixel >> (c * 8)) & 0xFF;
					if ( pSrc->m_bClear )  clear += pixel >> 24;
					nb ++;
				}
			}
			if ( nb == 0 )  continue;
			color = (sum[0] / nb) | ((sum[1] / nb) << 8) | ((sum[2] / nb) << 16);
			if ( ink != NOPIXEL )  color = bTint ? Tint(color, ink) : ink;
			c = part * nb / ((bottom - top) * (right - left));
			Blend(GetRow(j) + i, color, (clear == 0) ? c : c * (255 * nb - clear) / (255 * nb));
		}
	}
}

// Makes a part of this picture smaller. Each pixel is the mean of all those that it covers, and its highest byte says
// how much of them there is. pPixel: dim * dim pixels. offset is where the part begins, with the size that it has here.

void CSurface::GetSmall(DWORD* pPixel, int dim, const RECT& rect, POINT offset, double zoom)
{
	int		i, j, c, sx, sy, dx = rect.right - rect.left, dy = rect.bottom - rect.top;
	double	left, top, wx, wy, all, part, sum[3];
	DWORD	pixel, color;

	ZeroMemory(pPixel, dim * dim * sizeof(DWORD));
	if ( !IsInside(rect) || zoom <= 0 || zoom > 1 )  return;

	for ( j=max((int)(offset.y * zoom), 0) ; j<(offset.y + dy) * zoom && j<dim ; j++ )
	{
		for ( i=max((int)(offset.x * zoom), 0) ; i<(offset.x + dx) * zoom && i<dim ; i++ )
		{
			left = i / zoom - offset.x;
			top  = j / zoom - offset.y;
			all  = sum[0] = sum[1] = sum[2] = 0;
			for ( sy=max((int)floor(top), 0) ; sy<top + 1 / zoom && sy<dy ; sy++ )
			{
				wy = min(sy + 1, top + 1 / zoom) - max(sy, top);
				for ( sx=max((int)floor(left), 0) ; sx<left + 1 / zoom && sx<dx ; sx++ )
				{
					pixel = ReadRow(rect.top + sy)[rect.left + sx];
					if ( pixel == m_colorKey )  continue;
					wx = min(sx + 1, left + 1 / zoom) - max(sx, left);
					part = wx * wy;
					all += part;
					for ( c=0 ; c<3 ; c++ )  sum[c] += ((pixel >> (c * 8)) & 0xFF) * part;
				}
			}
			if ( all <= 0 )  continue;
			color = (DWORD)min(255 * all * zoom * zoom + 0.5, 255) << 24;
			for ( c=0 ; c<3 ; c++ )  color |= (DWORD)min(sum[c] / all + 0.5, 255) << (c * 8);
			pPixel[j * dim + i] = color;
		}
	}
}

// Draws the result of GetSmall.

void CSurface::DrawSmall(int x, int y, const DWORD* pPixel, int dim)
{
	int		i, j, part;
	DWORD	pixel;

	for ( j=max(0, -y) ; j<dim && y+j<m_dy ; j++ )
	{
		for ( i=max(0, -x) ; i<dim && x+i<m_dx ; i++ )
		{
			pixel = pPixel[j * dim + i];
			part  = pixel >> 24;
			if ( part != 0 )  Blend(&GetRow(y + j)[x + i], pixel & 0xFFFFFF, part + (part >> 7));
		}
	}
}

// Fills a rectangle, which can be partly outside.

void CSurface::FillPart(RECT rect, DWORD color, int part)
{
	DrawJob	job;

	ZeroMemory(&job, sizeof(job));
	rect.left  = max(rect.left, 0);
	job.kind   = DRAW_FILL;
	job.y      = max(rect.top, 0);
	job.dx     = min(rect.right, m_dx) - rect.left;
	job.dy     = min(rect.bottom, m_dy) - job.y;
	job.part   = part;
	job.ink    = color;
	if ( job.dx <= 0 || job.dy <= 0 )  return;

	job.pDst = m_pPixels + job.y * m_dx + rect.left;
	Draw(NULL, job);
}

// Takes everything that is drawn in a layer above this picture. There, its pixels are squares with this size. The layer is
// empty afterwards.

void CSurface::TakeLayer(CSurface* pLayer, int size)
{
	RowsJob	job = { ROWS_LAYER, this, pLayer, { 0, 0, pLayer->m_dx, pLayer->m_dy }, 0, size };

	Ready();
	pLayer->Ready();
	DrawParallel(RowsWork, &job, (pLayer->m_dy + NBROWS-1) / NBROWS);
}

void CSurface::TakeLayerRows(CSurface* pLayer, int size, int from, int to)
{
	const __m128i	empty = _mm_set1_epi32(NOPIXEL);
	int		x, y, i, j;
	DWORD	*s, *d;

	for ( y=from ; y<to ; y++ )
	{
		s = pLayer->GetRow(y);
		for ( x=0 ; x<pLayer->m_dx ; x++ )
		{
			while ( x+4 <= pLayer->m_dx && _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_loadu_si128((__m128i*)(s+x)), empty)) == 0xFFFF )  x += 4;	// most of it
			if ( x >= pLayer->m_dx )  break;
			if ( s[x] == NOPIXEL )  continue;
			for ( j=y*size ; j<min((y+1)*size, m_dy) ; j++ )
			{
				d = GetRow(j);
				for ( i=x*size ; i<min((x+1)*size, m_dx) ; i++ )
				{
					if ( s[x] >> 24 == 0 )  d[i] = s[x];
					else                    Blend(&d[i], s[x] & 0xFFFFFF, 256 - (s[x] >> 24));
				}
			}
			s[x] = NOPIXEL;
		}
	}
}

// The same with a layer that has the size of this picture, and stays as it is. Only this part of it.

void CSurface::ShowLayer(CSurface* pLayer, RECT rect)
{
	RowsJob	job = { ROWS_SHOW, this, pLayer, rect, 0, 0 };

	rect.left   = job.rect.left   = max(rect.left, 0);
	rect.top    = job.rect.top    = max(rect.top, 0);
	rect.right  = job.rect.right  = min(rect.right, min(m_dx, pLayer->m_dx));
	rect.bottom = job.rect.bottom = min(rect.bottom, min(m_dy, pLayer->m_dy));
	if ( rect.left >= rect.right || rect.top >= rect.bottom )  return;
	Ready();
	pLayer->ReadReady();
	DrawParallel(RowsWork, &job, (rect.bottom-rect.top + NBROWS-1) / NBROWS);
}

void CSurface::ShowLayerRows(CSurface* pLayer, RECT rect)
{
	const DWORD*	s;
	DWORD*	d;
	int		x, y;

	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		s = pLayer->GetRowNow(y);
		d = GetRowNow(y);
		for ( x=rect.left ; x<rect.right ; x++ )
		{
			if ( s[x] >> 24 == 0 )       d[x] = s[x];
			else if ( s[x] != NOPIXEL )  Blend(&d[x], s[x] & 0xFFFFFF, 256 - (s[x] >> 24));
		}
	}
}

// Each pixel in rect gets the average of 2 x 2 pixels of a picture that is twice as large.

void CSurface::TakeHalf(CSurface* pSrc, RECT rect)
{
	RowsJob	job = { ROWS_HALF, this, pSrc, rect, 0, 0 };

	Ready();
	pSrc->ReadReady();
	DrawParallel(RowsWork, &job, (rect.bottom-rect.top + NBROWS-1) / NBROWS);
}

void CSurface::TakeHalfRows(CSurface* pSrc, RECT rect)
{
	__m128i		zero = _mm_setzero_si128(), two = _mm_set1_epi16(2), a, b, low, high;
	DWORD		*s, *t, *d;
	int			x, y;

	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		s = pSrc->GetRow(2*y);
		t = s + pSrc->m_dx;
		d = GetRow(y);
		for ( x=rect.left ; x+1<rect.right ; x+=2 )		// two of them at once
		{
			a    = _mm_loadu_si128((const __m128i*)&s[2*x]);
			b    = _mm_loadu_si128((const __m128i*)&t[2*x]);
			low  = _mm_add_epi16(_mm_unpacklo_epi8(a, zero), _mm_unpacklo_epi8(b, zero));
			high = _mm_add_epi16(_mm_unpackhi_epi8(a, zero), _mm_unpackhi_epi8(b, zero));
			a    = _mm_add_epi16(_mm_unpacklo_epi64(low, high), _mm_unpackhi_epi64(low, high));
			a    = _mm_srli_epi16(_mm_add_epi16(a, two), 2);
			_mm_storel_epi64((__m128i*)&d[x], _mm_packus_epi16(a, a));
		}
		if ( x < rect.right )
		{
			d[x]  = ((s[2*x] & 0xFF00FF) + (s[2*x+1] & 0xFF00FF) + (t[2*x] & 0xFF00FF) + (t[2*x+1] & 0xFF00FF) + 0x20002) >> 2 & 0xFF00FF;
			d[x] |= ((s[2*x] & 0xFF00) + (s[2*x+1] & 0xFF00) + (t[2*x] & 0xFF00) + (t[2*x+1] & 0xFF00) + 0x200) >> 2 & 0xFF00;
		}
	}
}

// Makes a picture smaller, with the average of all its pixels.

void ReducePixels(const DWORD* pSrc, POINT dimSrc, DWORD* pDst, POINT dimDst)
{
	int		x, y, c, sx, sy, x1, x2, y1, y2, part;
	int		sum[3], all;
	DWORD	pixel;

	for ( y=0 ; y<dimDst.y ; y++ )
	{
		y1 = y * dimSrc.y * 16 / dimDst.y;				// in 16ths of a pixel
		y2 = max((y + 1) * dimSrc.y * 16 / dimDst.y, y1 + 1);
		for ( x=0 ; x<dimDst.x ; x++ )
		{
			x1  = x * dimSrc.x * 16 / dimDst.x;
			x2  = max((x + 1) * dimSrc.x * 16 / dimDst.x, x1 + 1);
			all = sum[0] = sum[1] = sum[2] = 0;
			for ( sy=y1/16 ; sy*16<y2 && sy<dimSrc.y ; sy++ )
			{
				for ( sx=x1/16 ; sx*16<x2 && sx<dimSrc.x ; sx++ )
				{
					pixel = pSrc[sy * dimSrc.x + sx];
					part  = (min(sx*16 + 16, x2) - max(sx*16, x1)) * (min(sy*16 + 16, y2) - max(sy*16, y1));
					all  += part;
					for ( c=0 ; c<3 ; c++ )  sum[c] += ((pixel >> (c * 8)) & 0xFF) * part;
				}
			}
			pixel = 0;
			for ( c=0 ; c<3 && all>0 ; c++ )  pixel |= (DWORD)((sum[c] + all/2) / all) << (c * 8);
			pDst[y * dimDst.x + x] = pixel;
		}
	}
}

// Draws it like this, or as it is. It can be partly outside.

void CSurface::DrawPicture(const DWORD* pPixel, POINT dim, RECT dest)
{
	DWORD*	pSmall = NULL;
	POINT	size = { dest.right - dest.left, dest.bottom - dest.top };
	int		x, y;

	if ( size.x <= 0 || size.y <= 0 )  return;
	if ( size.x != dim.x || size.y != dim.y )
	{
		pSmall = (DWORD*)malloc(size.x * size.y * sizeof(DWORD));
		if ( pSmall == NULL )  return;
		ReducePixels(pPixel, dim, pSmall, size);
		pPixel = pSmall;
	}
	for ( y=max(0, -dest.top) ; y<size.y && dest.top+y<m_dy ; y++ )
	{
		for ( x=max(0, -dest.left) ; x<size.x && dest.left+x<m_dx ; x++ )
		{
			GetRow(dest.top + y)[dest.left + x] = pPixel[y * size.x + x] & 0xFFFFFF;
		}
	}
	free(pSmall);
}

// Fills this rectangle with the columns from left to right, which are in the same lines and become wider.

void CSurface::Widen(RECT dest, int left, int right)
{
	DWORD*	pLine = (DWORD*)malloc((right - left + 1) * sizeof(DWORD));
	DWORD	pixel;
	int		x, y, c, s, part, dx = dest.right - dest.left;

	for ( y=dest.top ; y<dest.bottom && pLine!=NULL && dx>1 ; y++ )
	{
		memcpy(pLine, GetRow(y) + left, (right - left) * sizeof(DWORD));
		pLine[right - left] = pLine[right - left - 1];
		for ( x=0 ; x<dx ; x++ )
		{
			s     = x * (right - left - 1) * 256 / (dx - 1);
			part  = s % 256;
			s    /= 256;
			pixel = 0;
			for ( c=0 ; c<24 ; c+=8 )  pixel |= ((((pLine[s] >> c) & 0xFF) * (256 - part) + ((pLine[s + 1] >> c) & 0xFF) * part) >> 8) << c;
			GetRow(y)[dest.left + x] = pixel;
		}
	}
	free(pLine);
}

// A line of a bubble: that of the rectangle with round corners, and that of the tip.

typedef struct
{
	int		x1, x2, t1, t2;		// x2 and t2 are outside
}
Span;

#define BUBBLETIP		4		// half of its width at the bubble
#define BUBBLETIPEND	8		// where it begins to be narrower

static Span GetSpan(int y, const RECT& rect, POINT tip)
{
	static const int	corner[4] = { 4, 2, 1, 1 };
	Span	span = { 0, 0, 0, 0 };
	int		row = min(y - rect.top, rect.bottom - 1 - y);
	int		base, edge, dim, away;
	double	x, half;

	if ( row >= 0 )
	{
		span.x1 = rect.left  + ((row < 4) ? corner[row] : 0);
		span.x2 = rect.right - ((row < 4) ? corner[row] : 0);
	}

	edge = (tip.y >= rect.bottom) ? rect.bottom - 2 : rect.top + 1;		// it begins inside
	dim  = abs(tip.y - edge);
	away = (tip.y >= rect.bottom) ? y - edge : edge - y;
	if ( away < 0 || away > dim || (tip.y >= rect.top && tip.y < rect.bottom) )  return span;
	base = max(rect.left + 10, min(tip.x, rect.right - 10));
	x    = base + (double)(tip.x - base) * away / dim;
	half = BUBBLETIP * min(1.0, (double)(dim - away) / BUBBLETIPEND);
	span.t1 = (int)(x - half);
	span.t2 = (int)(x + half) + 1;
	return span;
}

static BOOL IsIn(int x, const Span& span)
{
	return (x >= span.x1 && x < span.x2) || (x >= span.t1 && x < span.t2);
}

// Draws the bubble in which a player says something. A dark line is around it, and a frame with his color inside.

void CSurface::DrawBubble(RECT rect, POINT tip, DWORD line, DWORD frame, DWORD paper, int part)
{
	Span	span[5];			// from two lines above to two lines below
	DWORD	*d, color;
	int		x, y, i, x1, x2, in1, in2;

	y = min(rect.top, tip.y);
	for ( i=0 ; i<4 ; i++ )  span[i + 1] = GetSpan(y - 2 + i, rect, tip);
	for ( ; y<=max(rect.bottom, tip.y) ; y++ )
	{
		for ( i=0 ; i<4 ; i++ )  span[i] = span[i + 1];
		span[4] = GetSpan(y + 2, rect, tip);
		if ( y < 0 || y >= m_dy )  continue;

		d  = GetRow(y);
		x1 = (span[2].x2 == 0) ? span[2].t1 : (span[2].t2 == 0) ? span[2].x1 : min(span[2].x1, span[2].t1);
		x2 = min(max(span[2].x2, span[2].t2), m_dx);
		in1 = 0;
		in2 = m_dx;
		for ( i=0 ; i<5 ; i++ )			// most of it is far away from all edges
		{
			in1 = max(in1, span[i].x1 + 2);
			in2 = min(in2, span[i].x2 - 2);
		}
		for ( x=max(x1, 0) ; x<x2 ; x++ )
		{
			if ( x == in1 )
			{
				for ( ; x<min(in2, x2) ; x++ )  Blend(&d[x], paper, part);
				if ( x >= x2 )  break;
			}
			if ( !IsIn(x, span[2]) )  continue;
			if ( !IsIn(x, span[1]) || !IsIn(x, span[3]) || !IsIn(x-1, span[2]) || !IsIn(x+1, span[2]) )       color = line;
			else if ( !IsIn(x, span[0]) || !IsIn(x, span[4]) || !IsIn(x-2, span[2]) || !IsIn(x+2, span[2]) )  color = frame;
			else                                                                                             color = paper;
			Blend(&d[x], color, part);
		}
	}
}
