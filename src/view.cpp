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
#include "view.h"

#define VIEWFILE	"data\\view.def"
#define TEXTTIME	1500				// how long a new zoom is written on the screen (ms)

// Height of the view in pixels of the game, for each zoom. On a 3840x2160 screen, one pixel of
// the game is 2, 2.5, 3, 4 or 4.5 pixels of the screen.

static const int table_zoom[ZOOM_NEAR] = { 1080, 864, 720, 540, 480 };

static int		g_zoom = ZOOM_DEFAULT;
static BOOL		g_bOriginalView = FALSE;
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
}

static void WriteView()
{
	FILE*	file;

	file = fopen(VIEWFILE, "wb");
	if ( file == NULL )  return;
	fprintf(file, "Zoom=%d\r\nOriginalView=%d\r\n", g_zoom, g_bOriginalView);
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

/////////////////////////////////////////////////////////////////////////////

// Returns the smallest picture that fills the window when one of its pixels has the size scale.
// The last pixel can be partly outside of the window.

static POINT FillWindow(POINT dimWindow, double scale, RECT* pRect)
{
	POINT	dim;

	dim.x = (int)ceil(dimWindow.x / scale - 0.001);
	dim.y = (int)ceil(dimWindow.y / scale - 0.001);
	SetRect(pRect, 0, 0, (int)floor(dim.x * scale + 0.5), (int)floor(dim.y * scale + 0.5));
	return dim;
}

// Chooses the view for a level (dimDecor is 0 in a direction that does not scroll).

void GetView(POINT dimWindow, POINT dimDecor, VIEW* pView)
{
	double	limit, scale, whole;

	ZeroMemory(pView, sizeof(VIEW));
	pView->dim.x = LXIMAGE;
	pView->dim.y = LYIMAGE;

	// There is nothing to see beside a level that does not scroll.
	if ( g_bOriginalView || dimDecor.x == 0 )  return;

	// The size of a pixel in the original view.
	limit = min(dimWindow.x / (double)LXIMAGE, dimWindow.y / (double)LYIMAGE);

	if ( dimDecor.y == 0 )
	{
		if ( dimWindow.x * LYIMAGE <= dimWindow.y * LXIMAGE )  return;
		scale = limit;
	}
	else
	{
		scale = limit * LYIMAGE / table_zoom[g_zoom-1];

		// All pixels have the same size with a whole number.
		whole = floor(scale + 0.5);
		if ( fabs(scale - whole) <= whole / 10 )  scale = whole;

		// Never smaller than the pixels of the screen, and never less than the original view.
		if ( scale < 1 )  scale = 1;
		if ( scale > limit )  scale = limit;
	}

	pView->dim = FillWindow(dimWindow, scale, &pView->rect);
	if ( pView->dim.x <= LXIMAGE && pView->dim.y <= LYIMAGE )  // the original view
	{
		pView->dim.x = LXIMAGE;
		pView->dim.y = LYIMAGE;
		SetRectEmpty(&pView->rect);
		return;
	}
	pView->dimHud = FillWindow(dimWindow, limit, &pView->rectHud);
}

/////////////////////////////////////////////////////////////////////////////

static POINT	g_dimHud = { 0, 0 };
static double	g_hudZoom = 1;
static BOOL		g_bHudEnable = TRUE;

void SetView(const VIEW* pView)
{
	g_dimHud  = pView->dimHud;
	g_hudZoom = 1;
	if ( IsHud() )
	{
		g_hudZoom = ((double)pView->rect.right / pView->dim.x) / ((double)pView->rectHud.right / pView->dimHud.x);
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
	pos.x = (int)floor(pos.x * g_hudZoom + 0.5);
	pos.y = (int)floor(pos.y * g_hudZoom + 0.5);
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
