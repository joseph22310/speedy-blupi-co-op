// View.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "coop.h"
#include "def.h"
#include "resource.h"
#include "decor.h"
#include "misc.h"
#include "settings.h"
#include "surface.h"
#include "screen.h"
#include "view.h"

#define TEXTTIME	1500				// how long a new zoom is written on the screen (ms)
#define NOTETIME	3500				// the same for another text
#define MAXVIEW		(OLDCELX * DIMOBJX)	// largest picture with ZOOM_BUILD: a whole level of the original

// Height of the view in pixels of the game, for each zoom. On a 3840x2160 screen, one pixel of
// the game is 2, 2.5, 3, 4 or 4.5 pixels of the screen.

static const int table_zoom[ZOOM_NEAR] = { 1080, 864, 720, 540, 480 };

// The choices for the pictures per second.

static const int table_rate[] = { RATE_ORIGINAL, 30, 40, 60, 75, 90, 120, 144, 165, 240, 360 };

static int		g_zoom[2] = { ZOOM_DEFAULT, ZOOM_FAR };	// for playing, and for the editor
static BOOL		g_bEditor = FALSE;			// which one is it now?
static BOOL		g_bZoomStep = FALSE;		// see ZoomIsStep
static int		g_frameRate = RATE_SCREEN;
static BOOL		g_bOriginalView = FALSE;
static BOOL		g_bFixedRatio = FALSE;
static BOOL		g_bIntegerScale = TRUE;
static BOOL		g_bViewText = FALSE;
static DWORD	g_timeViewText;
static int		g_note = 0;					// this text is there instead
static int		g_noteValue;
static char		g_noteName[64] = "";		// or this one

/////////////////////////////////////////////////////////////////////////////

static int GetFirstZoom(BOOL bEditor)
{
	return bEditor ? ZOOM_FIRST : ZOOM_FAR;
}

static int LimitZoom(int zoom, BOOL bEditor)
{
	return min(max(zoom, GetFirstZoom(bEditor)), ZOOM_NEAR);
}

// Takes the settings of the player. Without them, the wide view and the integer scale are used.

void ReadView()
{
	if ( GetSetting(SET_ZOOM) != NOSETTING )       g_zoom[FALSE] = LimitZoom(GetSetting(SET_ZOOM), FALSE);
	if ( GetSetting(SET_BUILDZOOM) != NOSETTING )  g_zoom[TRUE]  = LimitZoom(GetSetting(SET_BUILDZOOM) + (GetSetting(SET_BUILDZOOM) < 0), TRUE);
	g_bOriginalView = (GetSetting(SET_ORIGINALVIEW) == 1);
	g_bFixedRatio   = (GetSetting(SET_FIXEDRATIO) == 1);
	g_bIntegerScale = (GetSetting(SET_INTEGERSCALE) != 0);
	g_frameRate     = max(GetSetting(SET_FRAMERATE), RATE_SCREEN);
	if ( g_frameRate != RATE_SCREEN )  g_frameRate = min(max(g_frameRate, RATE_ORIGINAL), 1000);
}

// The editor has a zoom of its own, and some more steps to see more of the level.

void SetEditorView(BOOL bEditor)
{
	g_bEditor = (bEditor != FALSE);
}

int GetZoom()
{
	return g_zoom[g_bEditor];
}

void SetZoom(int zoom)
{
	g_zoom[g_bEditor] = LimitZoom(zoom, g_bEditor);
	SetSetting(g_bEditor ? SET_BUILDZOOM : SET_ZOOM, GetZoom() - (GetZoom() < 0));	// -1 would be NOSETTING
}

BOOL GetOriginalView()
{
	return g_bOriginalView;
}

void SetOriginalView(BOOL bOriginal)
{
	g_bOriginalView = bOriginal;
	SetSetting(SET_ORIGINALVIEW, bOriginal);
}

BOOL GetFixedRatio()
{
	return g_bFixedRatio;
}

void SetFixedRatio(BOOL bFixed)
{
	g_bFixedRatio = bFixed;
	SetSetting(SET_FIXEDRATIO, bFixed);
}

BOOL GetIntegerScale()
{
	return g_bIntegerScale;
}

void SetIntegerScale(BOOL bInteger)
{
	g_bIntegerScale = bInteger;
	SetSetting(SET_INTEGERSCALE, bInteger);
}

int GetFrameRate()
{
	return g_frameRate;
}

// Takes the next higher or lower rate. The one of the screen comes after the last number.

void StepFrameRate(int step)
{
	int		nb = sizeof(table_rate) / sizeof(table_rate[0]);
	int		i = 0;

	while ( i < nb && (g_frameRate == RATE_SCREEN || table_rate[i] < g_frameRate) )  i ++;
	if ( step < 0 )
	{
		if ( i > 0 )  g_frameRate = table_rate[i-1];
	}
	else
	{
		if ( i < nb && table_rate[i] == g_frameRate )  i ++;
		g_frameRate = (i < nb) ? table_rate[i] : RATE_SCREEN;
	}
	SetSetting(SET_FRAMERATE, g_frameRate);
}

/////////////////////////////////////////////////////////////////////////////

// Returns the size of a pixel of the original view, which is as large as possible.

static double GetLimit(POINT dimWindow)
{
	return min(dimWindow.x / (double)LXIMAGE, dimWindow.y / (double)LYIMAGE);
}

// Returns the size of a pixel of the counters.

static double GetScaleHud(POINT dimWindow)
{
	double	limit = GetLimit(dimWindow);

	return (g_bIntegerScale && limit >= 1) ? floor(limit) : limit;
}

// Returns the size of a pixel of a level that scrolls in both directions.

static double GetScale(POINT dimWindow, int zoom)
{
	double	scale, whole;

	if ( zoom < ZOOM_BUILD )  return GetScale(dimWindow, ZOOM_BUILD) / (1<<(ZOOM_BUILD-zoom));
	if ( zoom == ZOOM_BUILD )
	{
		whole = GetScale(dimWindow, ZOOM_FAR);
		scale = whole / 2;
		if ( g_bIntegerScale && scale > 1 )  scale = floor(scale);
		return min(max(scale, max(dimWindow.x, dimWindow.y) / (double)MAXVIEW), whole);
	}
	scale = GetLimit(dimWindow) * LYIMAGE / table_zoom[zoom-1];

	// All pixels have the same size with a whole number.
	whole = floor(scale + 0.5);
	if ( g_bIntegerScale || fabs(scale - whole) <= whole / 10 )  scale = whole;

	// Never smaller than the pixels of the screen, and never less than the original view.
	if ( scale < 1 )  scale = 1;
	return min(scale, GetScaleHud(dimWindow));
}

// With the integer scale, some zooms are the same. The player only sees those that are different,
// with the numbers 1, 2, 3...

static BOOL IsSameZoom(int zoom1, int zoom2)
{
	POINT	dim = GetWindowDim();

	return g_bIntegerScale && GetScale(dim, zoom1) == GetScale(dim, zoom2);
}

int GetZoomNumber()
{
	int		zoom, number = 1;

	if ( GetZoom() <= ZOOM_BUILD )  return GetZoom();
	for ( zoom=ZOOM_FAR ; zoom<GetZoom() ; zoom++ )
	{
		if ( !IsSameZoom(zoom, zoom+1) )  number ++;
	}
	return number;
}

// Returns the next zoom that is different, or the same zoom if there is none.
// step is 1 to see less of the level, -1 to see more.

static int GetNextZoom(int step)
{
	int		zoom;

	for ( zoom=GetZoom()+step ; zoom>=GetFirstZoom(g_bEditor) && zoom<=ZOOM_NEAR ; zoom+=step )
	{
		if ( !IsSameZoom(zoom, GetZoom()) )  return zoom;
	}
	return GetZoom();
}

BOOL CanStepZoom(int step)
{
	return GetNextZoom(step) != GetZoom();
}

void StepZoom(int step)
{
	if ( g_bEditor && CanStepZoom(step) )  g_bZoomStep = TRUE;
	SetZoom(GetNextZoom(step));
}

// For the slider of the editor (buildview.cpp). The zooms are counted from the one that shows most of the level.

static int GetStepZoom(int step)
{
	int		zoom, last = GetFirstZoom(g_bEditor);

	for ( zoom=last+1 ; zoom<=ZOOM_NEAR && step>0 ; zoom++ )
	{
		if ( IsSameZoom(zoom, last) )  continue;
		last = zoom;
		step --;
	}
	return last;
}

int ZoomGetSteps(int* pNow)
{
	int		nb = 0, last;

	*pNow = 0;
	if ( g_bOriginalView )  return 1;
	do
	{
		last = GetStepZoom(nb);
		if ( last == GetZoom() || IsSameZoom(last, GetZoom()) )  *pNow = nb;
		nb ++;
	}
	while ( GetStepZoom(nb) != last );
	return nb;
}

void ZoomSetStep(int step)
{
	int		zoom = GetStepZoom(step);

	if ( g_bOriginalView || zoom == GetZoom() )  return;
	g_bZoomStep = TRUE;
	SetZoom(zoom);
}

BOOL ZoomIsStep()
{
	BOOL	bStep = g_bZoomStep;

	g_bZoomStep = FALSE;
	return bStep;
}

/////////////////////////////////////////////////////////////////////////////

// Returns the size of the picture for the part dx x dy of the window, when one of its pixels has
// the size scale. The picture either fills this part, and its last pixel can be partly outside of
// the window, or it is not larger than this part. It is in the middle of the window.

static POINT FitView(POINT dimWindow, double dx, double dy, double scale, BOOL bFill, RECT* pRect)
{
	POINT	dim, size;

	if ( bFill )
	{
		dim.x = (int)ceil(dx / scale - 0.001);
		dim.y = (int)ceil(dy / scale - 0.001);
	}
	else
	{
		dim.x = (int)floor(dx / scale + 0.001);
		dim.y = (int)floor(dy / scale + 0.001);
	}
	size.x = (int)floor(dim.x * scale + 0.5);
	size.y = (int)floor(dim.y * scale + 0.5);
	pRect->left   = max((dimWindow.x - size.x) / 2, 0);
	pRect->top    = max((dimWindow.y - size.y) / 2, 0);
	pRect->right  = pRect->left + size.x;
	pRect->bottom = pRect->top + size.y;
	return dim;
}

// Chooses the view for a level (dimDecor is 0 in a direction that does not scroll).

void GetView(POINT dimWindow, POINT dimDecor, VIEW* pView)
{
	double	scaleHud, scale, dx, dy;

	ZeroMemory(pView, sizeof(VIEW));
	pView->dim.x = LXIMAGE;
	pView->dim.y = LYIMAGE;
	pView->shrink = 1;

	// There is nothing to see beside a level that does not scroll.
	if ( g_bOriginalView || dimDecor.x == 0 )  return;

	scaleHud = GetScaleHud(dimWindow);

	// The part of the window that is used.
	dx = g_bFixedRatio ? GetLimit(dimWindow) * LXIMAGE : dimWindow.x;
	dy = g_bFixedRatio ? GetLimit(dimWindow) * LYIMAGE : dimWindow.y;

	if ( dimDecor.y == 0 )
	{
		if ( g_bFixedRatio || dimWindow.x * LYIMAGE <= dimWindow.y * LXIMAGE )  return;
		scale = scaleHud;
		dy = scale * LYIMAGE;
	}
	else
	{
		scale = GetScale(dimWindow, max(GetZoom(), ZOOM_BUILD));
		if ( GetZoom() <= ZOOM_BUILD && scale*1.5 < GetScale(dimWindow, ZOOM_FAR) )  pView->tools = 2;
		if ( GetZoom() < ZOOM_BUILD )  pView->shrink = 1<<(ZOOM_BUILD-GetZoom());
	}

	pView->dim = FitView(dimWindow, dx, dy, scale, !g_bFixedRatio, &pView->rect);
	if ( pView->shrink != 1 )		// the picture itself has the same size as with ZOOM_BUILD
	{
		pView->dim.x *= pView->shrink;
		pView->dim.y *= pView->shrink;
		pView->tools = max(pView->tools, 1)*pView->shrink;
	}
	else if ( pView->dim.x <= LXIMAGE && pView->dim.y <= LYIMAGE )  // the original view
	{
		pView->dim.x = LXIMAGE;
		pView->dim.y = LYIMAGE;
		SetRectEmpty(&pView->rect);
		pView->tools = 0;
		return;
	}
	pView->dimHud = FitView(dimWindow, dx, dy, scaleHud, !g_bFixedRatio, &pView->rectHud);
}

// The same for a video, whatever the player has chosen for his screen. height is how much of the level is seen from the top
// to the bottom, if it scrolls in both directions. The counters always have their usual size.

void GetVideoView(POINT dimVideo, POINT dimDecor, int height, VIEW* pView)
{
	double	scaleHud = dimVideo.y / (double)LYIMAGE;
	double	scale = (dimDecor.y == 0) ? scaleHud : dimVideo.y / (double)height;

	ZeroMemory(pView, sizeof(VIEW));
	pView->shrink = 1;
	if ( dimDecor.x == 0 )		// there is nothing beside it
	{
		pView->dim = FitView(dimVideo, scaleHud*LXIMAGE, dimVideo.y, scaleHud, FALSE, &pView->rect);
		return;
	}
	pView->dim    = FitView(dimVideo, dimVideo.x, dimVideo.y, scale, TRUE, &pView->rect);
	pView->dimHud = FitView(dimVideo, dimVideo.x, dimVideo.y, scaleHud, TRUE, &pView->rectHud);
}

/////////////////////////////////////////////////////////////////////////////

static POINT	g_dimHud = { 0, 0 };
static double	g_hudZoom = 1;
static double	g_hudX = 0, g_hudY = 0;		// the level in the layer of the counters
static BOOL		g_bHudEnable = TRUE;
static int		g_toolsZoom = 1;
static int		g_viewShrink = 1;
static VIEW		g_lastView;

void GetLastView(VIEW* pView)
{
	*pView = g_lastView;
}

void SetView(const VIEW* pView)
{
	double	scale;

	g_lastView = *pView;
	g_dimHud  = pView->dimHud;
	g_hudZoom = 1;
	g_hudX = g_hudY = 0;
	g_toolsZoom = max(pView->tools, 1);
	g_viewShrink = max(pView->shrink, 1);
	if ( IsHud() )
	{
		scale = (double)(pView->rectHud.right - pView->rectHud.left) / pView->dimHud.x;
		g_hudZoom = (double)(pView->rect.right - pView->rect.left) / pView->dim.x / scale;
		g_hudX = (pView->rect.left - pView->rectHud.left) / scale;
		g_hudY = (pView->rect.top  - pView->rectHud.top ) / scale;
	}
}

// The small pictures of the levels are always made like the original view.

void EnableHud(BOOL bEnable)
{
	g_bHudEnable = bEnable;
}

// Are the counters in their own layer ?

BOOL IsHud()
{
	return g_bHudEnable && g_dimHud.x != 0;
}

POINT GetHudDim()
{
	return g_dimHud;
}

// Converts a position on the original screen for the layer of the counters. They stay in the
// middle of a wide view, at the top and at the bottom of a high one.

POINT HudPos(int x, int y)
{
	POINT	pos = { x, y };

	if ( IsHud() )
	{
		pos.x += (g_dimHud.x - LXIMAGE) / 2;
		if ( y > LYIMAGE / 2 )  pos.y += g_dimHud.y - LYIMAGE;
	}
	return pos;
}

// Converts a position in the picture of the level.

POINT ViewToHud(POINT pos)
{
	pos.x = (int)floor(pos.x * g_hudZoom + g_hudX + 0.5);
	pos.y = (int)floor(pos.y * g_hudZoom + g_hudY + 0.5);
	return pos;
}

POINT HudToView(POINT pos)
{
	pos.x = (int)floor((pos.x - g_hudX) / g_hudZoom + 0.5);
	pos.y = (int)floor((pos.y - g_hudY) / g_hudZoom + 0.5);
	return pos;
}

// Returns the size of a pixel of the level, in pixels of the counters (1 or less).

double GetHudZoom()
{
	return g_hudZoom;
}

// The buttons of the editor

int GetToolsZoom()
{
	return IsHud() ? g_toolsZoom : 1;
}

int GetViewShrink()
{
	return IsHud() ? g_viewShrink : 1;
}

POINT GetToolsDim()
{
	return ViewToTools(g_viewDim);
}

POINT ViewToTools(POINT pos)
{
	return POINT(pos.x / GetToolsZoom(), pos.y / GetToolsZoom());
}

POINT ToolsToView(POINT pos)
{
	return POINT(pos.x * GetToolsZoom(), pos.y * GetToolsZoom());
}

/////////////////////////////////////////////////////////////////////////////

// Writes the new setting on the screen for a moment.

void ShowViewText()
{
	g_bViewText = TRUE;
	g_timeViewText = GetTickCount();
	g_note = 0;
}

void ShowNote(int text, int value)
{
	if ( text == 0 )	// nothing any more
	{
		g_bViewText = FALSE;
		return;
	}
	ShowViewText();
	g_note        = text;
	g_noteValue   = value;
	g_noteName[0] = 0;
}

// The same with a name in it.

void ShowNoteName(int text, const char* pName)
{
	ShowNote(text);
	strncpy(g_noteName, pName, sizeof(g_noteName)-1);
}

BOOL GetViewText(char* pText)
{
	char	res[100];

	if ( !g_bViewText )  return FALSE;
	if ( GetTickCount() - g_timeViewText > (DWORD)(g_note != 0 ? NOTETIME : TEXTTIME) )
	{
		g_bViewText = FALSE;
		return FALSE;
	}

	if ( g_note != 0 )
	{
		LoadString(g_note, res, sizeof(res));
		if ( g_noteName[0] != 0 )  sprintf(pText, res, g_noteName);
		else                       sprintf(pText, res, g_noteValue, NBCUSTOM);
		return TRUE;
	}

	if ( g_bOriginalView )
	{
		LoadString(TX_ORIGINALVIEW, pText, 50);
	}
	else
	{
		LoadString(TX_ZOOM, pText, 50);
		sprintf(pText+strlen(pText), " %d", GetZoomNumber());
	}
	return TRUE;
}
