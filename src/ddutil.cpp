/*==========================================================================
 *
 *  Copyright (C) 1995-1997 Microsoft Corporation. All Rights Reserved.
 *
 *  File:       ddutil.cpp
 *  Content:    Routines for loading bitmap and palettes from resources
 *
 ***************************************************************************/
#undef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <ddraw.h>
#include <stdio.h>
#include <stdlib.h>
#include "ddutil.h"
#include "misc.h"

BOOL g_bDebug = TRUE;

void DDSetDebug(BOOL bDebug)
{
	g_bDebug = bDebug;
}


/*
 *  DDLoadBitmap
 *
 *  create a DirectDrawSurface from a bitmap resource.
 *
 */
extern "C" IDirectDrawSurface * DDLoadBitmap(IDirectDraw *pdd, LPCSTR szBitmap, int dx, int dy)
{
	HBITMAP             hbm;
	BITMAP              bm;
	DDSURFACEDESC       ddsd;
	IDirectDrawSurface *pdds;
	HRESULT             hr;

	if (g_bDebug) OutputDebug("DDLoadBitmap\n");  // original: 0x402c53

	//
	//  try to load the bitmap as a resource, if that fails, try it as a file
	//
	hbm = (HBITMAP)LoadImageA(GetModuleHandle(NULL), szBitmap, IMAGE_BITMAP, dx, dy, LR_CREATEDIBSECTION);

	if (g_bDebug) OutputDebug("DDLoadBitmap\n");  // original: 0x402c99 (the same string a second time)

	if (hbm == NULL)
	hbm = (HBITMAP)LoadImageA(NULL, szBitmap, IMAGE_BITMAP, dx, dy, LR_LOADFROMFILE|LR_CREATEDIBSECTION);

	if (hbm == NULL)
	return NULL;

	//
	// get size of the bitmap
	//
	if (g_bDebug) OutputDebug("DDLoadBitmap: GetObject\n");  // original: 0x402cd4
	GetObject(hbm, sizeof(bm), &bm);      // get size of bitmap

	//
	// create a DirectDrawSurface for this bitmap
	//
	ZeroMemory(&ddsd, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT |DDSD_WIDTH;
	ddsd.ddsCaps.dwCaps = DDSCAPS_SYSTEMMEMORY;  // original: 0x402d1b (0x800)
	ddsd.dwWidth = bm.bmWidth;
	ddsd.dwHeight = bm.bmHeight;

	if (g_bDebug) OutputDebug("DDLoadBitmap: CreateSurface\n");  // original: 0x402d30
	hr = pdd->CreateSurface(&ddsd, &pdds, NULL);
	if (hr != DD_OK)
	{
		TraceErrorDD(hr, "", 0);  // original: 0x402d5c (the string is an empty global at 0x48a514)
		return NULL;
	}

	DDCopyBitmap(pdds, hbm, 0, 0, 0, 0);

	if (g_bDebug) OutputDebug("DDLoadBitmap: DeleteObject\n");  // original: 0x402d94
	DeleteObject(hbm);

	if (g_bDebug) OutputDebug("DDLoadBitmap: return\n");  // original: 0x402db1
	return pdds;
}

/*
 *  DDReLoadBitmap
 *
 *  load a bitmap from a file or resource into a directdraw surface.
 *  normaly used to re-load a surface after a restore.
 *
 */
HRESULT DDReLoadBitmap(IDirectDrawSurface *pdds, LPCSTR szBitmap)
{
	HBITMAP             hbm;
	HRESULT             hr;

	//
	//  try to load the bitmap as a resource, if that fails, try it as a file
	//
	hbm = (HBITMAP)LoadImageA(GetModuleHandle(NULL), szBitmap, IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION);

	if (hbm == NULL)
	hbm = (HBITMAP)LoadImageA(NULL, szBitmap, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE|LR_CREATEDIBSECTION);

	if (hbm == NULL)
	{
	if (g_bDebug) OutputDebug("handle is null\n");  // original: 0x402e0c
	return E_FAIL;
	}

	hr = DDCopyBitmap(pdds, hbm, 0, 0, 0, 0);
	if (hr != DD_OK)
	{
	if (g_bDebug) OutputDebug("ddcopybitmap failed\n");  // original: 0x402e47
	}


	DeleteObject(hbm);
	return hr;
}

/*
 *  DDSnapBlue
 *
 *  Not in the original. The images are made for a 16-bit screen: some have pixels like
 *  RGB(0,0,254), which become the transparent blue RGB(0,0,255) once stored in 5-6-5.
 *  With a 24 or 32-bit screen they stay different and appear as blue dots around the icons.
 *  Give them the exact blue here, as the 16-bit surface did.
 */
static void DDSnapBlue(IDirectDrawSurface *pdds)
{
	DDSURFACEDESC       ddsd;
	DWORD               x, y, size;
	BYTE *              p;

	ZeroMemory(&ddsd, sizeof(ddsd));
	ddsd.dwSize = sizeof(ddsd);
	if (pdds->Lock(NULL, &ddsd, DDLOCK_WAIT, NULL) != DD_OK)
	return;

	size = ddsd.ddpfPixelFormat.dwRGBBitCount / 8;
	if ((size == 3 || size == 4) &&
		ddsd.ddpfPixelFormat.dwRBitMask == 0x00FF0000 &&
		ddsd.ddpfPixelFormat.dwGBitMask == 0x0000FF00 &&
		ddsd.ddpfPixelFormat.dwBBitMask == 0x000000FF)
	{
	for (y = 0; y < ddsd.dwHeight; y++)
	{
		p = (BYTE*)ddsd.lpSurface + y * ddsd.lPitch;
		for (x = 0; x < ddsd.dwWidth; x++, p += size)
		{
		// p[0] blue, p[1] green, p[2] red
		// The second test is for the few darker pixels, RGB(0,0,240) and up, left around some icons.
		if ((p[0] >= 0xF8 && p[1] < 0x04 && p[2] < 0x08) ||
			(p[0] >= 0xF0 && p[1] == 0 && p[2] == 0))
		{
			p[0] = 0xFF;
			p[1] = 0x00;
			p[2] = 0x00;
		}
		}
	}
	}
	pdds->Unlock(NULL);
}

/*
 *  DDCopyBitmap
 *
 *  draw a bitmap into a DirectDrawSurface
 *
 */
extern "C" HRESULT DDCopyBitmap(IDirectDrawSurface *pdds, HBITMAP hbm, int x, int y, int dx, int dy)
{
	HDC                 hdcImage;
	HDC                 hdc;
	BITMAP              bm;
	DDSURFACEDESC       ddsd;
	HRESULT             hr;

	if (g_bDebug) OutputDebug("DDCopyBitmap\n");  // original: 0x402e83

	if (hbm == NULL || pdds == NULL)
	return E_FAIL;

	//
	// make sure this surface is restored.
	//
	if (g_bDebug) OutputDebug("DDCopyBitmap: Restore\n");  // original: 0x402eb7
	pdds->Restore();

	//
	//  select bitmap into a memoryDC so we can use it.
	//
	if (g_bDebug) OutputDebug("DDCopyBitmap: CreateCompatibleDC\n");  // original: 0x402ed3
	hdcImage = CreateCompatibleDC(NULL);
	if (!hdcImage)
	OutputDebug("createcompatible dc failed\n");  // original: 0x402eee (not guarded by g_bDebug)
	if (g_bDebug) OutputDebug("DDCopyBitmap: SelectObject\n");  // original: 0x402f04
	SelectObject(hdcImage, hbm);

	//
	// get size of the bitmap
	//
	if (g_bDebug) OutputDebug("DDCopyBitmap: GetObject\n");  // original: 0x402f22
	GetObject(hbm, sizeof(bm), &bm);    // get size of bitmap
	dx = dx == 0 ? bm.bmWidth  : dx;    // use the passed size, unless zero
	dy = dy == 0 ? bm.bmHeight : dy;

	//
	// get size of surface.
	//
	if (g_bDebug) OutputDebug("DDCopyBitmap: GetSurfaceDesc\n");  // original: 0x402f72
	ddsd.dwSize = sizeof(ddsd);
	ddsd.dwFlags = DDSD_HEIGHT | DDSD_WIDTH;
	pdds->GetSurfaceDesc(&ddsd);

	if (g_bDebug) OutputDebug("DDCopyBitmap: StretchBlt\n");  // original: 0x402fa1
	if ((hr = pdds->GetDC(&hdc)) == DD_OK)
	{
	if (g_bDebug) OutputDebug("DDCopyBitmap: StretchBlt-go\n");  // original: 0x402fc6
	StretchBlt(hdc, 0, 0, ddsd.dwWidth, ddsd.dwHeight, hdcImage, x, y, dx, dy, SRCCOPY);
	if (g_bDebug) OutputDebug("DDCopyBitmap: ReleaseDC\n");  // original: 0x40301b
	pdds->ReleaseDC(hdc);
	DDSnapBlue(pdds);
	}

	if (g_bDebug) OutputDebug("DDCopyBitmap: DeleteDC\n");  // original: 0x40303a
	DeleteDC(hdcImage);

	return hr;
}

//
//  DDLoadPalette
//
//  Create a DirectDraw palette object from a bitmap resoure
//
//  if the resource does not exist or NULL is passed create a
//  default 332 palette.
//
extern "C" IDirectDrawPalette * DDLoadPalette(IDirectDraw *pdd, LPCSTR szBitmap)
{
	IDirectDrawPalette* ddpal;
	int                 i;
	int                 n;
	int                 fh;
	HRSRC               h;
	LPBITMAPINFOHEADER  lpbi;
	PALETTEENTRY        ape[256];
	RGBQUAD *           prgb;

	//
	// build a 332 palette as the default.
	//
	for (i=0; i<256; i++)
	{
	ape[i].peRed   = (BYTE)(((i >> 5) & 0x07) * 255 / 7);
	ape[i].peGreen = (BYTE)(((i >> 2) & 0x07) * 255 / 7);
	ape[i].peBlue  = (BYTE)(((i >> 0) & 0x03) * 255 / 3);
	ape[i].peFlags = (BYTE)0;
	}

	//
	// get a pointer to the bitmap resource.
	//
	if (szBitmap && (h = FindResourceA(NULL, szBitmap, (LPCSTR)RT_BITMAP)))
	{
	if (g_bDebug) OutputDebug("DDLoadPalette -a\n");  // original: 0x403127
	lpbi = (LPBITMAPINFOHEADER)LockResource(LoadResource(NULL, h));
	if (!lpbi)
		OutputDebug("lock resource failed\n");  // original: 0x40314a (not guarded by g_bDebug)
	prgb = (RGBQUAD*)((BYTE*)lpbi + lpbi->biSize);

	if (lpbi == NULL || lpbi->biSize < sizeof(BITMAPINFOHEADER))
		n = 0;
	else if (lpbi->biBitCount > 8)
		n = 0;
	else if (lpbi->biClrUsed == 0)
		n = 1 << lpbi->biBitCount;
	else
		n = lpbi->biClrUsed;

	//
	//  a DIB color table has its colors stored BGR not RGB
	//  so flip them around.
	//
	for(i=0; i<n; i++ )
	{
		ape[i].peRed   = prgb[i].rgbRed;
		ape[i].peGreen = prgb[i].rgbGreen;
		ape[i].peBlue  = prgb[i].rgbBlue;
		ape[i].peFlags = 0;
	}
	}
	else if (szBitmap && (fh = _lopen(szBitmap, OF_READ)) != -1)
	{
	BITMAPFILEHEADER bf;
	BITMAPINFOHEADER bi;
	char             string[50];

	if (g_bDebug) OutputDebug("DDLoadPalette -b\n");  // original: 0x4031f9
	_lread(fh, &bf, sizeof(bf));
	_lread(fh, &bi, sizeof(bi));
	_lread(fh, ape, sizeof(ape));
	_lclose(fh);

	if (bi.biSize != sizeof(BITMAPINFOHEADER))
		n = 0;
	else if (bi.biBitCount > 8)
		n = 0;
	else if (bi.biClrUsed == 0)
		n = 1 << bi.biBitCount;
	else
		n = bi.biClrUsed;

	sprintf(string, "DDLoadPalette n=%d\n", n);  // original: 0x40325f
	if (g_bDebug) OutputDebug(string);

	//
	//  a DIB color table has its colors stored BGR not RGB
	//  so flip them around.
	//
	for(i=0; i<n; i++ )
	{
		BYTE r = ape[i].peRed;
		ape[i].peRed  = ape[i].peBlue;
		ape[i].peBlue = r;
	}
	}

	pdd->CreatePalette(DDPCAPS_8BIT, ape, &ddpal, NULL);

	return ddpal;
}

/*
 * DDColorMatch
 *
 * convert a RGB color to a pysical color.
 *
 * we do this by leting GDI SetPixel() do the color matching
 * then we lock the memory and see what it got mapped to.
 */
extern "C" DWORD DDColorMatch(IDirectDrawSurface *pdds, COLORREF rgb)
{
	COLORREF rgbT;
	HDC hdc;
	DWORD dw = CLR_INVALID;
	DDSURFACEDESC ddsd;
	HRESULT hres;

	//
	//  use GDI SetPixel to color match for us
	//
	if (rgb != CLR_INVALID && pdds->GetDC(&hdc) == DD_OK)
	{
	rgbT = GetPixel(hdc, 0, 0);             // save current pixel value
	SetPixel(hdc, 0, 0, rgb);               // set our value
	pdds->ReleaseDC(hdc);
	}

	//
	// now lock the surface so we can read back the converted color
	//
	ddsd.dwSize = sizeof(ddsd);
	while ((hres = pdds->Lock(NULL, &ddsd, 0, NULL)) == DDERR_WASSTILLDRAWING)
	;

	if (hres == DD_OK)
	{
	dw  = *(DWORD *)ddsd.lpSurface;                     // get DWORD
		if(ddsd.ddpfPixelFormat.dwRGBBitCount < 32)
			dw &= (1 << ddsd.ddpfPixelFormat.dwRGBBitCount)-1;  // mask it to bpp
	pdds->Unlock(NULL);
	}

	//
	//  now put the color that was there back.
	//
	if (rgb != CLR_INVALID && pdds->GetDC(&hdc) == DD_OK)
	{
	SetPixel(hdc, 0, 0, rgbT);
	pdds->ReleaseDC(hdc);
	}

	return dw;
}

/*
 * DDSetColorKey
 *
 * set a color key for a surface, given a RGB.
 * if you pass CLR_INVALID as the color key, the pixel
 * in the upper-left corner will be used.
 */
extern "C" HRESULT DDSetColorKey(IDirectDrawSurface *pdds, COLORREF rgb)
{
	DDCOLORKEY          ddck;

	ddck.dwColorSpaceLowValue  = DDColorMatch(pdds, rgb);
	ddck.dwColorSpaceHighValue = ddck.dwColorSpaceLowValue;
	return pdds->SetColorKey(DDCKEY_SRCBLT, &ddck);
}

extern "C" HRESULT DDSetColorKey2(IDirectDrawSurface* pdds, COLORREF rgb1,
	COLORREF rgb2)
{
	DDCOLORKEY          ddck;

	ddck.dwColorSpaceLowValue = DDColorMatch(pdds, rgb1);
	ddck.dwColorSpaceHighValue = DDColorMatch(pdds, rgb2);
	return pdds->SetColorKey(DDCKEY_SRCBLT, &ddck);
}