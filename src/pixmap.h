// CPixmap.h
#ifndef PIXMAP_H
#define PIXMAP_H

#include <windows.h>
#include "fine.h"
#include "flip.h"

class CSurface;
class CScreen;
struct PaintRule;

/////////////////////////////////////////////////////////////

#define MAXIMAGE    100

#define DIMTAKE		64			// see PaintTake

class CPixmap
{
public:
	CPixmap();
	~CPixmap();

	void    SetDebug(BOOL bDebug);

	BOOL    Create(HWND hwnd, POINT dim, BOOL bFullScreen, int mouseType, BOOL bTrueColor, BOOL bTrueColorDecor);
	BOOL    SetDim(POINT dim, POINT dimHud, int shrink = 1);
	int     GetShrink();
	POINT   GetDim();
	void    VideoSwap(BOOL bOn);	// not in the original, like the next ones: for a video, see evvideo.cpp
	BOOL    VideoHas(POINT dim, POINT dimHud);
	BOOL    VideoGet(BOOL bHud, const DWORD** ppPixel, POINT* pDim);
	int     VideoFine(RECT dest, POINT dim, FineLayer* pLayer);
	void    VideoFree();
	void    SetFullScreen(BOOL bFullScreen);
	BOOL    Flush();
	BOOL    Restore();
	BOOL    InitSysPalette();
	void    Fill(RECT rect, COLORREF color);

	BOOL    SavePalette();
	BOOL    RestorePalette();
	BOOL    Cache(int channel, char *pFilename, POINT totalDim, POINT iconDim, BOOL bUsePalette);
	BOOL    BackgroundCache(int channel, const char* pFilename, POINT totalDim, POINT iconDim, BOOL bUsePalette);
	BOOL    CacheBack(const char* pFilename);
	BOOL    CacheDecor(int region);
	BOOL    CacheSmall(int channel, const char* pFilename, POINT dim);
	BOOL    CacheAll(BOOL cache, HWND hWnd, BOOL bFullScreen, BOOL bTrueColor, BOOL bTrueColorDecor, int mouseType, const char* pFilename, int region);
	int     Benchmark();
	void    Flush(int channel);
	void    SetTransparent(int channel, COLORREF color);
	void    SetTransparent2(int channel, COLORREF color1, COLORREF color2);
	void    HudClear();
	void    HudBegin();
	void    ToolsBegin();
	void    ToolsEnd();
	void    HudEnd();
	void    HudCut(RECT rect);
	void    HudIconZoom(int channel, int rank, POINT pos, double zoom, int slime = 0);
	void    SetInk(int part, COLORREF color = CLR_INVALID);
	void    SetTint(int part, COLORREF color);
	void    SetZoom(double zoom, POINT pos);
	void    SetFlip(int flip, POINT add = POINT(0, 0));
	BOOL    LayerBegin(POINT dim);
	void    LayerEnd(POINT pos, double zoom, int part);
	BOOL    KeepBegin(RECT rect);
	void    KeepEnd();
	void    KeepShow();
	void    KeepFree();
	void    DrawBubble(RECT rect, POINT tip, COLORREF color, int part);
	void    DrawCell(RECT rect, COLORREF color);
	void    SmallReset();
	void    IconSmall(int channel, int rank, POINT pos, double zoom);
	void    DrawPanel(RECT rect, COLORREF color, int part);
	void    FillPart(RECT rect, COLORREF color, int part = 256);	// for the editor, like the next ones
	void    DrawFrame(RECT rect, COLORREF color);
	BOOL    GetSeen(POINT pos, DWORD* pRgb);
	int     GetLineSize();
	void    FarBlt(int channel, POINT pos, const RECT& rect, int part, DWORD ink, BOOL bTint, BOOL bKey);
	void    DrawPath(POINT from, POINT to, COLORREF color);
	void    DrawCross(RECT rect);
	BOOL    ThumbBegin(int thumb, POINT dim, int cell, COLORREF color);
	void    ThumbIcon(int channel, int rank, POINT pos, DWORD paint = 0, int shape = 0);
	BOOL    ThumbReduce(int thumb, POINT dim);
	void    ThumbDraw(int thumb, POINT pos);
	void    ThumbFree();
	void    SetClipping(RECT clip);
	RECT    GetClipping();
	void    HudIcon(int channel, int rank, POINT pos);
	void    QuickIcon(int channel, int rank, POINT pos);
	void    SlimeIcon(int channel, int rank, POINT pos, int slime);	// not in the original, like the next ones: see pixpaint.cpp
	void	PaintSmall(int channel, int rank, RECT dest, DWORD paint, int slime, DWORD ink = 0);
	BOOL	PaintTake(int channel, int rank, POINT most, DWORD paint, int slime, DWORD* pSmall, POINT* pDim);
	void    PaintIcon(int channel, int rank, POINT pos, DWORD paint, int shape = 0);
	void    SetPart(int part);

	BOOL    IsIconPixel(int channel, int rank, POINT pos);

	void    DrawChar(int rank, POINT pos, double size);
	BOOL    DrawIcon(int chDst, int channel, int rank, POINT pos, int mode=0, BOOL bMask=FALSE);
	BOOL	DrawIconDemi(int chDst, int channel, int rank, POINT pos, int mode=0, BOOL bMask=FALSE);
	BOOL	DrawIconPart(int chDst, int channel, int rank, POINT pos, int startY, int endY, int mode=0, BOOL bMask=FALSE);
	BOOL	DrawPart(int chDst, int channel, POINT dest, RECT rect, int mode=0, BOOL bMask=FALSE);
	BOOL	DrawImage(int chDst, int channel, RECT rect, int mode=0);
	BOOL    DrawMap(int channel, RECT src, RECT dest);
	BOOL	GetPicture(int channel, DWORD* pPixel, POINT dim);	// not in the original, like the next ones: for small pictures of levels
	BOOL	GetBack(POINT pos, DWORD* pPixel, POINT dim, int line);
	void	DrawPicture(const DWORD* pPixel, POINT dim, RECT dest);
	static void	ReducePicture(const DWORD* pSrc, POINT dimSrc, DWORD* pDst, POINT dimDst);

	BOOL	BuildIconMask(int channelMask, int rankMask,
						  int channel, int rankSrc, int rankDst);
	
	BOOL	Display();
	BOOL	Redisplay();
	BOOL	WaitTurn();
	void	SetFilm(BOOL bFilm);
	DWORD	DisplayMouse();

	void	SetMousePosSprite(POINT pos, int sprite, BOOL bDemoPlay);
	void	SetMousePos(POINT pos, BOOL bDemoPlay);
	void	SetMouseSprite(int sprite, BOOL bDemoPlay);
	void	MouseShow(BOOL bShow);
	void	MouseInvalidate();
	void	MouseBackClear();
	void	MouseBackDraw();
	void	SetMouseHud(BOOL bHud, BOOL bAlone);
	void    SetBenchmarkSuccess(BOOL bSuccess);
	BOOL	GetBenchmarkSuccess();
	void    SetTrueColorBack(BOOL bTrueColor);
	void    SetTrueColorDecor(BOOL bTrueColorDecor);
	BOOL    GetTrueColorBack();
	BOOL    GetTrueColorDecor();

protected:
	void	ReleaseAll();
	BOOL	CacheRegion(int game);
	BOOL	CacheCheat();
	BOOL	CacheCoop();
	BOOL	CacheCoopSettings();
	BOOL	CacheLevels();
	void	CacheColors();
	void	CacheCustom();
	void	PaintFlush();
	int		PaintGetTop(const PaintRule* pRule);
	BOOL	PaintIsClear(int rank);
public:
	DWORD	PaintGetUsual(int channel, int rank);
protected:
	BOOL	PaintFind(int* pChannel, int* pRank, DWORD paint, int slime, int shape);
	BOOL	ChestDoorRead(int icon, DWORD* pPixel);		// see chestdoor.h
	void	ChestDoorMake(DWORD* pPixel, int nb);
	void	ChestSignMake(DWORD* pPixel, int nb, int below);
	void	HubReadDigit(int value, void* pResult);		// hubsign.cpp, like the next ones
	void	HubDrawNumber(DWORD* pPixel, int nb, int below, DWORD color);
	void	HubSignMake(int icon, DWORD* pPixel);
	int		GetExistingChannel(int channel);
	BOOL	FirstGameIcon(int* pChannel, int* pRank, RECT* pRect, POINT* pPos);
	BOOL	FindIcon(int* pChannel, int rank, RECT* pRect, POINT* pOffset);
	void	BltZoom(int channel, POINT pos, const RECT& rect, int part, DWORD ink, BOOL bTint);
	BOOL	BltFast(int chDst, int channel, POINT dst, RECT rcRect, int mode);
	BOOL	BltFast(CSurface* pDst,
					int channel, POINT dst, RECT rcRect, int mode);

	void	MouseUpdate();
	BOOL	MouseQuickDraw(RECT rect);
	void	MouseBackSave();
	void	MouseBackRestore();
	BOOL	IsMouseHud();
	BOOL	IsMouseAlone();
	void	MouseAlone();
	void	MouseRectSprite(RECT *rect, POINT *offset);
	void	MouseHotSpot();

   

protected:
	BOOL                   m_bFullScreen;
	BOOL                   m_bBenchmarkSuccess;
	BOOL                   m_bTrueColorBack;
	BOOL                   m_bTrueColorDecor;
	BOOL                   m_field5_0x14; //Need to figure out
	BOOL                   m_field5_0x18; //Need to figure out
	int                    m_mouseType;
	BOOL                   m_bDebug;
	HWND                   m_hWnd;
	POINT                  m_dim;
	int                  m_shrink;	// so many pixels of the level are one of the picture in memory, see farview.h
	RECT                   m_clipRect;

	POINT                  m_mousePos;
	int                    m_mouseSprite;
	POINT                  m_mouseHotSpot;
	POINT                  m_mouseBackPos;
	BOOL                   m_bMouseBack;
	BOOL                   m_bMouseShow;
	BOOL                   m_bBackDisplayed;

	CScreen*               m_pScreen;
	CSurface*              m_pSurfaceBack;
	CSurface*              m_pSurfaceMouse;
	CSurface*              m_pSurface[MAXIMAGE];
	CSurface*              m_pSurfaceHud;	// counters above a wide view, or NULL
	BOOL                   m_bHud;			// TRUE -> draws in m_pSurfaceHud
	BOOL                   m_bMouseHud;		// the mouse is above the counters
	BOOL                   m_bMouseAlone;	// and it is not in their layer, but in one of its own
	CSurface*              m_pSurfaceAlone;	// this one, or NULL
	BOOL                   m_bMouseBackHud;	// what is in m_pSurfaceMouse comes from m_pSurfaceHud
	RECT                   m_clipBack;		// m_clipRect outside of m_pSurfaceHud
	CSurface*              m_pSurfaceTools;	// buttons of the editor that are larger than the level, or NULL
	CSurface*              m_pSurfaceKeep;	// the counters, while this one is in their place, or NULL
	RECT                   m_rectMouse;		// part of m_pSurfaceBack to show again
	BOOL                   m_bVideo;		// what is drawn now is for a video: see VideoSwap
	DWORD                  m_timeDisplay;
	COLORREF               m_colorSurface[2*MAXIMAGE];

	char                   m_filename[MAXIMAGE][40];	// original: 20
	POINT                  m_totalDim[MAXIMAGE];
	POINT                  m_iconDim[MAXIMAGE];
};

static inline BOOL IsBlupiChannel(int channel);

#endif