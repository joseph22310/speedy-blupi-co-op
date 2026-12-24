// view.h
//
#ifndef VIEW_H
#define VIEW_H

#include <windows.h>

// Not in the original: how much of a level is shown. The original view always has
// LXIMAGE x LYIMAGE pixels. The wide view fills the window, and shows more or less of the level
// according to the zoom. With the fixed ratio, it is not wider than the 4:3 screen of the original.
// The integer scale is for all screens: a pixel of the game is always 1, 2, 3... pixels of the
// window, and what remains is black. With the smooth camera, the view of a level also moves between
// two steps of the game (see CDecor::BuildSmooth). See settings.h for how they are kept.

#define ZOOM_FAR		1
#define ZOOM_DEFAULT	3
#define ZOOM_NEAR		5

extern void		ReadView();
extern int		GetZoom();
extern void		SetZoom(int zoom);
extern int		GetZoomNumber();
extern BOOL		CanStepZoom(int step);
extern void		StepZoom(int step);
extern BOOL		GetOriginalView();
extern void		SetOriginalView(BOOL bOriginal);
extern BOOL		GetFixedRatio();
extern void		SetFixedRatio(BOOL bFixed);
extern BOOL		GetIntegerScale();
extern void		SetIntegerScale(BOOL bInteger);
extern BOOL		GetSmoothCamera();
extern void		SetSmoothCamera(BOOL bSmooth);

// The wide view has two layers. The counters are above the level, and keep the size that they
// have in the original view, whatever the zoom.

struct VIEW
{
	POINT	dim;		// size of the picture of the level, in pixels of the game
	RECT	rect;		// where it is in the window (empty: in the middle, like the menus)
	POINT	dimHud;		// size of the layer of the counters (0: they are in the picture)
	RECT	rectHud;
};

extern void		GetView(POINT dimWindow, POINT dimDecor, VIEW* pView);
extern void		SetView(const VIEW* pView);
extern void		EnableHud(BOOL bEnable);
extern BOOL		IsHud();
extern POINT	GetHudDim();
extern POINT	HudPos(int x, int y);
extern POINT	ViewToHud(POINT pos);
extern double	GetHudZoom();

extern void		ShowViewText();
extern BOOL		GetViewText(char* pText);

#endif
