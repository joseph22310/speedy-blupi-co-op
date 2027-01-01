// surface.h
//
#ifndef SURFACE_H
#define SURFACE_H

#include <windows.h>
#include "drawjob.h"
#include "flip.h"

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
	DWORD*	GetRow(int y)	{ Ready(); return m_pPixels + y * m_dx; }

	const DWORD* ReadRow(int y)	{ ReadReady(); return m_pPixels + y * m_dx; }		// its pixels are not changed
	DWORD*	GetRowNow(int y)	{ return m_pPixels + y * m_dx; }					// no job needs this row (see drawjob.h)
	void	SetLater()		{ m_bLater = TRUE; }									// what is drawn in this picture is only written down
	void	Ready()			{ m_version = ++ g_version; if ( m_batch == g_drawBatch )  DrawFlush(); }	// before the pixels are changed
	void	ReadReady()		{ if ( m_bLater && m_batch == g_drawBatch )  DrawFlush(); }	// before they are read

	void	SetColorKey(COLORREF color);
	void	SetNoKey()		{ m_colorKey = NOPIXEL; }								// all colors can be seen
	DWORD	GetKey()		{ return m_colorKey; }
	void	SetClear()		{ m_bClear = TRUE; }
	BOOL	IsClear()		{ return m_bClear; }
	DWORD	GetVersion()	{ return m_version; }									// another one as soon as its pixels can have changed
	BOOL	BltFast(int x, int y, CSurface* pSrc, const RECT& rect, BOOL bTransparent);
	BOOL	Shrink(const RECT& dest, CSurface* pSrc, const RECT& src);
	void	Reduce(CSurface* pSrc);
	void	Cover(RECT rect);
	void	Clear();
	void	Fill(DWORD color);
	void	DrawZoom(int x, int y, CSurface* pSrc, double zoom);
	void	BltZoom(int x, int y, CSurface* pSrc, const RECT& rect, double zoom, RECT clip, int part, DWORD ink, BOOL bTint, BOOL bSharp = FALSE, int flip = FLIP_NONE);
	void	DrawSoft(int x, int y, CSurface* pSrc, POINT dim, double zoom, int part);
	void	BltPart(int x, int y, CSurface* pSrc, const RECT& rect, int part, DWORD ink, BOOL bTint = FALSE);
	void	GetSmall(DWORD* pPixel, int dim, const RECT& rect, POINT offset, double zoom);
	void	DrawSmall(int x, int y, const DWORD* pPixel, int dim);
	void	DrawBubble(RECT rect, POINT tip, DWORD line, DWORD frame, DWORD paper, int part);
	void	FillPart(RECT rect, DWORD color, int part);
	void	TakeLayer(CSurface* pLayer, int size);
	void	ShowLayer(CSurface* pLayer, RECT rect);
	void	TakeHalf(CSurface* pSrc, RECT rect);
	void	DrawPicture(const DWORD* pPixel, POINT dim, RECT dest);
	void	Widen(RECT dest, int left, int right);

protected:
	BOOL	IsInside(const RECT& rect);
	void	Draw(CSurface* pSrc, const DrawJob& job);
	void	FillRows(DWORD color, int from, int to);
	void	TakeLayerRows(CSurface* pLayer, int size, int from, int to);
	void	ShowLayerRows(CSurface* pLayer, RECT rect);
	void	TakeHalfRows(CSurface* pSrc, RECT rect);
	static void	RowsWork(void* pData, int i);
	void	SnapBlue();

protected:
	int		m_dx;
	int		m_dy;
	DWORD*	m_pPixels;
	DWORD	m_colorKey;
	BOOL	m_bClear;		// its pixels can be partly transparent, too (BltPart, BltZoom)
	BOOL	m_bLater;		// see SetLater
	DWORD	m_batch;		// the last list of jobs that needs it
	DWORD	m_version;		// see GetVersion

	static DWORD	g_version;
};

void	BlendPixel(DWORD* d, DWORD color, int part);		// 256 = not transparent
DWORD	TintPixel(DWORD color, DWORD ink);

void ReducePixels(const DWORD* pSrc, POINT dimSrc, DWORD* pDst, POINT dimDst);

#endif
