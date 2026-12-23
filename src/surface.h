// surface.h
//
#ifndef SURFACE_H
#define SURFACE_H

#include <windows.h>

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
	BOOL	BltFast(int x, int y, CSurface* pSrc, const RECT& rect, BOOL bTransparent);
	BOOL	Shrink(const RECT& dest, CSurface* pSrc, const RECT& src);

protected:
	BOOL	IsInside(const RECT& rect);
	void	SnapBlue();

protected:
	int		m_dx;
	int		m_dy;
	DWORD*	m_pPixels;
	DWORD	m_colorKey;
};

#endif
