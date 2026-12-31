// view.h
//
#ifndef VIEW_H
#define VIEW_H

#include <windows.h>

// Not in the original: how much of a level is shown. The original view always has
// LXIMAGE x LYIMAGE pixels. The wide view fills the window, and shows more or less of the level
// according to the zoom. With the fixed ratio, it is not wider than the 4:3 screen of the original.
// The integer scale is for all screens: a pixel of the game is always 1, 2, 3... pixels of the
// window, and what remains is black. See settings.h for how they are kept.

#define RATE_ORIGINAL	20		// pictures per second in the original, one for each step
#define RATE_SCREEN		0		// as many as the screen can show

#define ZOOM_BUILD		0		// only in the editor: half as large as with ZOOM_FAR
#define ZOOM_FIRST		(-2)	// each step before it is half as large as the next one, see farview.h
#define ZOOM_FAR		1
#define ZOOM_DEFAULT	3
#define ZOOM_NEAR		5

extern void		ReadView();
extern void		SetEditorView(BOOL bEditor);		// the zoom is that of the editor from now on, or that for playing
extern int		GetZoom();
extern void		SetZoom(int zoom);
extern int		GetZoomNumber();
extern BOOL		CanStepZoom(int step);
extern int		ZoomGetSteps(int* pNow);	// how many different ones there are, and which one is chosen
extern void		ZoomSetStep(int step);
extern void		StepZoom(int step);
extern BOOL		ZoomIsStep();		// has StepZoom changed the zoom of the editor since the last call?
extern BOOL		GetOriginalView();
extern void		SetOriginalView(BOOL bOriginal);
extern BOOL		GetFixedRatio();
extern void		SetFixedRatio(BOOL bFixed);
extern BOOL		GetIntegerScale();
extern void		SetIntegerScale(BOOL bInteger);
extern int		GetFrameRate();
extern void		StepFrameRate(int step);

// The wide view has two layers. The counters are above the level, and keep the size that they
// have in the original view, whatever the zoom.

struct VIEW
{
	POINT	dim;		// size of the picture of the level, in pixels of the game
	RECT	rect;		// where it is in the window (empty: in the middle, like the menus)
	POINT	dimHud;		// size of the layer of the counters (0: they are in the picture)
	RECT	rectHud;
	int		tools;		// 2: the buttons of the editor are twice as large as the level
	int		shrink;		// 2: a pixel of the picture shows 2 x 2 pixels of the level. dim has those of the level
};

extern void		GetView(POINT dimWindow, POINT dimDecor, VIEW* pView);
extern void		SetView(const VIEW* pView);
extern void		GetLastView(VIEW* pView);	// what SetView has got
extern void		GetVideoView(POINT dimVideo, POINT dimDecor, int height, VIEW* pView);	// for a video, see evvideo.cpp
extern void		EnableHud(BOOL bEnable);
extern BOOL		IsHud();
extern POINT	GetHudDim();
extern POINT	HudPos(int x, int y);
extern POINT	ViewToHud(POINT pos);
extern POINT	HudToView(POINT pos);
extern double	GetHudZoom();

// With ZOOM_BUILD, the buttons of the editor, its item menu and its texts keep the size that they have with ZOOM_FAR. They have
// a layer of their own then, see CPixmap::ToolsBegin. With all other zooms, it is the same as the picture of the level.

extern int		GetToolsZoom();
extern int		GetViewShrink();	// see VIEW::shrink, always 1 or more
extern POINT	GetToolsDim();
extern POINT	ViewToTools(POINT pos);
extern POINT	ToolsToView(POINT pos);

extern void		ShowViewText();
extern void		ShowNote(int text, int value = 0);	// a text of the editor, in its place
extern void		ShowNoteName(int text, const char* pName);
extern BOOL		GetViewText(char* pText);

#endif
