// Surface.cpp
//

#include <windows.h>
#include <emmintrin.h>
#include <stdlib.h>
#include <string.h>
#include "surface.h"

/////////////////////////////////////////////////////////////////////////////

// Constructor. The picture is black.

CSurface::CSurface(int dx, int dy)
{
	m_dx = dx;
	m_dy = dy;
	m_colorKey = 0xFFFFFF;
	m_pPixels = (DWORD*)calloc(dx * dy, sizeof(DWORD));
	if ( m_pPixels == NULL )  m_dx = m_dy = 0;
}

// Destructor.

CSurface::~CSurface()
{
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
	DWORD	*d, *s, key;
	int		i, j, dx, dy;

	if ( pSrc == NULL || !pSrc->IsInside(rect) )  return FALSE;

	dx = rect.right - rect.left;
	dy = rect.bottom - rect.top;
	dest.left   = x;
	dest.top    = y;
	dest.right  = x + dx;
	dest.bottom = y + dy;
	if ( !IsInside(dest) )  return FALSE;

	key = pSrc->m_colorKey;
	for ( j=0 ; j<dy ; j++ )
	{
		d = GetRow(y + j) + x;
		s = pSrc->GetRow(rect.top + j) + rect.left;

		if ( !bTransparent )
		{
			memmove(d, s, dx * sizeof(DWORD));
			continue;
		}

		i = 0;
		__m128i keys = _mm_set1_epi32(key);
		for ( ; i+4<=dx ; i+=4 )
		{
			__m128i src  = _mm_loadu_si128((__m128i*)(s + i));
			__m128i mask = _mm_cmpeq_epi32(src, keys);  // the transparent pixels
			__m128i dst  = _mm_loadu_si128((__m128i*)(d + i));
			_mm_storeu_si128((__m128i*)(d + i), _mm_or_si128(_mm_and_si128(mask, dst), _mm_andnot_si128(mask, src)));
		}
		for ( ; i<dx ; i++ )
		{
			if ( s[i] != key )  d[i] = s[i];
		}
	}
	return TRUE;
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
	int		i;

	for ( i=0 ; i<m_dx*m_dy ; i++ )  m_pPixels[i] = NOPIXEL;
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
