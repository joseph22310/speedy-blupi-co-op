// View.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "def.h"
#include "resource.h"
#include "decor.h"
#include "misc.h"
#include "surface.h"
#include "screen.h"
#include "view.h"

#define VIEWFILE	"data\\view.def"
#define TEXTTIME	1500				// how long a new zoom is written on the screen (ms)

// Height of the view in pixels of the game, for each zoom. On a 3840x2160 screen, one pixel of
// the game is 2, 2.5, 3, 4 or 4.5 pixels of the screen.

static const int table_zoom[ZOOM_NEAR] = { 1080, 864, 720, 540, 480 };

static int		g_zoom = ZOOM_DEFAULT;
static BOOL		g_bOriginalView = FALSE;
static BOOL		g_bFixedRatio = FALSE;
static BOOL		g_bIntegerScale = FALSE;
static BOOL		g_bViewText = FALSE;
static DWORD	g_timeViewText;

/////////////////////////////////////////////////////////////////////////////

static void LimitZoom()
{
	if ( g_zoom < ZOOM_FAR  )  g_zoom = ZOOM_FAR;
	if ( g_zoom > ZOOM_NEAR )  g_zoom = ZOOM_NEAR;
}

// Reads the settings. Without the file, the wide view is used.

void ReadView()
{
	FILE*	file;
	char	buffer[200];
	char*	pText;
	int		nb;

	file = fopen(VIEWFILE, "rb");
	if ( file == NULL )  return;
	nb = fread(buffer, 1, sizeof(buffer)-1, file);
	buffer[nb] = 0;
	fclose(file);

	pText = strstr(buffer, "Zoom=");
	if ( pText != NULL )  g_zoom = atoi(pText+5);
	LimitZoom();

	pText = strstr(buffer, "OriginalView=");
	if ( pText != NULL )  g_bOriginalView = (atoi(pText+13) != 0);

	pText = strstr(buffer, "FixedRatio=");
	if ( pText != NULL )  g_bFixedRatio = (atoi(pText+11) != 0);

	pText = strstr(buffer, "IntegerScale=");
	if ( pText != NULL )  g_bIntegerScale = (atoi(pText+13) != 0);
}

static void WriteView()
{
	FILE*	file;

	file = fopen(VIEWFILE, "wb");
	if ( file == NULL )  return;
	fprintf(file, "Zoom=%d\r\nOriginalView=%d\r\nFixedRatio=%d\r\nIntegerScale=%d\r\n",
			g_zoom, g_bOriginalView, g_bFixedRatio, g_bIntegerScale);
	fclose(file);
}

int GetZoom()
{
	return g_zoom;
}

void SetZoom(int zoom)
{
	int		old = g_zoom;

	g_zoom = zoom;
	LimitZoom();
	if ( g_zoom != old )  WriteView();
}

BOOL GetOriginalView()
{
	return g_bOriginalView;
}

void SetOriginalView(BOOL bOriginal)
{
	if ( g_bOriginalView == bOriginal )  return;
	g_bOriginalView = bOriginal;
	WriteView();
}

BOOL GetFixedRatio()
{
	return g_bFixedRatio;
}

void SetFixedRatio(BOOL bFixed)
{
	if ( g_bFixedRatio == bFixed )  return;
	g_bFixedRatio = bFixed;
	WriteView();
}

BOOL GetIntegerScale()
{
	return g_bIntegerScale;
}

void SetIntegerScale(BOOL bInteger)
{
	if ( g_bIntegerScale == bInteger )  return;
	g_bIntegerScale = bInteger;
	WriteView();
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

static void ChooseView(POINT dimWindow, POINT dimDecor, int zoom, VIEW* pView)
{
	double	limit, scaleHud, scale, whole, dx, dy;
	BOOL	bInteger;

	ZeroMemory(pView, sizeof(VIEW));
	pView->dim.x = LXIMAGE;
	pView->dim.y = LYIMAGE;

	// There is nothing to see beside a level that does not scroll.
	if ( g_bOriginalView || dimDecor.x == 0 )  return;

	// The size of a pixel in the original view, and of the counters.
	limit = min(dimWindow.x / (double)LXIMAGE, dimWindow.y / (double)LYIMAGE);
	bInteger = (g_bIntegerScale && limit >= 1);
	scaleHud = bInteger ? floor(limit) : limit;

	// The part of the window that is used.
	dx = g_bFixedRatio ? limit * LXIMAGE : dimWindow.x;
	dy = g_bFixedRatio ? limit * LYIMAGE : dimWindow.y;

	if ( dimDecor.y == 0 )
	{
		if ( g_bFixedRatio || dimWindow.x * LYIMAGE <= dimWindow.y * LXIMAGE )  return;
		scale = scaleHud;
		dy = scale * LYIMAGE;
	}
	else
	{
		scale = limit * LYIMAGE / table_zoom[zoom-1];

		// All pixels have the same size with a whole number.
		whole = floor(scale + 0.5);
		if ( bInteger || fabs(scale - whole) <= whole / 10 )  scale = whole;

		// Never smaller than the pixels of the screen, and never less than the original view.
		if ( scale < 1 )  scale = 1;
		if ( scale > scaleHud )  scale = scaleHud;
	}

	pView->dim = FitView(dimWindow, dx, dy, scale, !g_bFixedRatio, &pView->rect);
	if ( pView->dim.x <= LXIMAGE && pView->dim.y <= LYIMAGE )  // the original view
	{
		pView->dim.x = LXIMAGE;
		pView->dim.y = LYIMAGE;
		SetRectEmpty(&pView->rect);
		return;
	}
	pView->dimHud = FitView(dimWindow, dx, dy, scaleHud, !g_bFixedRatio, &pView->rectHud);
}

void GetView(POINT dimWindow, POINT dimDecor, VIEW* pView)
{
	ChooseView(dimWindow, dimDecor, g_zoom, pView);
}

// Goes to the next zoom that looks different in this window. In a small window, or with the
// integer scale, some of them are the same.

void StepZoom(int step)
{
	POINT	dimDecor = { 1, 1 };	// a level that scrolls in both directions
	VIEW	view, next;
	int		zoom;

	GetView(GetWindowDim(), dimDecor, &view);
	for ( zoom=g_zoom+step ; zoom>=ZOOM_FAR && zoom<=ZOOM_NEAR ; zoom+=step )
	{
		ChooseView(GetWindowDim(), dimDecor, zoom, &next);
		if ( next.dim.x != view.dim.x || next.dim.y != view.dim.y )
		{
			SetZoom(zoom);
			return;
		}
	}
}

/////////////////////////////////////////////////////////////////////////////

static POINT	g_dimHud = { 0, 0 };
static double	g_hudZoom = 1;
static double	g_hudX = 0, g_hudY = 0;		// the level in the layer of the counters
static BOOL		g_bHudEnable = TRUE;

void SetView(const VIEW* pView)
{
	double	scale;

	g_dimHud  = pView->dimHud;
	g_hudZoom = 1;
	g_hudX = g_hudY = 0;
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

// Returns the size of a pixel of the level, in pixels of the counters (1 or less).

double GetHudZoom()
{
	return g_hudZoom;
}

/////////////////////////////////////////////////////////////////////////////

// Writes the new setting on the screen for a moment.

void ShowViewText()
{
	g_bViewText = TRUE;
	g_timeViewText = GetTickCount();
}

BOOL GetViewText(char* pText)
{
	if ( !g_bViewText )  return FALSE;
	if ( GetTickCount() - g_timeViewText > TEXTTIME )
	{
		g_bViewText = FALSE;
		return FALSE;
	}

	if ( g_bOriginalView )
	{
		LoadString(TX_ORIGINALVIEW, pText, 50);
	}
	else
	{
		LoadString(TX_ZOOM, pText, 50);
		sprintf(pText+strlen(pText), " %d", g_zoom);
	}
	return TRUE;
}
