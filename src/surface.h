// surface.h
//
#ifndef SURFACE_H
#define SURFACE_H

#include <windows.h>

// A pixel where nothing is drawn, in a picture that is shown above another one.
#define NOPIXEL		0xFF000000

// The highest byte of a pixel in such a picture tells how transparent it is: 0 = not at all, 255 = NOPIXEL.

// Not in the original: a picture in memory, with 32 bits per pixel (0x00RRGGBB). It takes the
// place of the DirectDraw surfaces and draws exactly the same pixels.

class CSurface
{
public:
	CSurface(int dx, int dy);
	~CSurface();

	static CSurface* Load(const char* pFilename);

	int		GetDx()			{ return m_dx; }
	int		GetDy()			{ return m_dy; }
	DWORD*	GetRow(int y)	{ return m_pPixels + y * m_dx; }

	void	SetColorKey(COLORREF color);
	void	SetClear()		{ m_bClear = TRUE; }
	BOOL	BltFast(int x, int y, CSurface* pSrc, const RECT& rect, BOOL bTransparent);
	BOOL	Shrink(const RECT& dest, CSurface* pSrc, const RECT& src);
	void	Reduce(CSurface* pSrc);
	void	Cover(RECT rect);
	void	Clear();
	void	Fill(DWORD color);
	void	DrawZoom(int x, int y, CSurface* pSrc, double zoom);
	void	BltZoom(int x, int y, CSurface* pSrc, const RECT& rect, double zoom, RECT clip, int part, DWORD ink, BOOL bTint);
	void	BltPart(int x, int y, CSurface* pSrc, const RECT& rect, int part, DWORD ink, BOOL bTint = FALSE);
	void	GetSmall(DWORD* pPixel, int dim, const RECT& rect, POINT offset, double zoom);
	void	DrawSmall(int x, int y, const DWORD* pPixel, int dim);
	void	DrawBubble(RECT rect, POINT tip, DWORD line, DWORD frame, DWORD paper, int part);
	void	FillPart(RECT rect, DWORD color, int part);
	void	TakeLayer(CSurface* pLayer, int size);
	void	TakeHalf(CSurface* pSrc, RECT rect);
	void	DrawPicture(const DWORD* pPixel, POINT dim, RECT dest);
	void	Widen(RECT dest, int left, int right);

protected:
	BOOL	IsInside(const RECT& rect);
	void	SnapBlue();

protected:
	int		m_dx;
	int		m_dy;
	DWORD*	m_pPixels;
	DWORD	m_colorKey;
	BOOL	m_bClear;		// its pixels can be partly transparent, too (BltPart, BltZoom)
};

void ReducePixels(const DWORD* pSrc, POINT dimSrc, DWORD* pDst, POINT dimDst);

#endif
