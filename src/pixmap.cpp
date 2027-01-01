// CPixmap.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include <sys/timeb.h>
#include "chestdoor.h"
#include "ice.h"
#include "paint.h"
#include "recolor.h"
#include "farview.h"
#include "def.h"
#include "pixmap.h"
#include "misc.h"
#include "surface.h"
#include "screen.h"
#include "view.h"
#include "game.h"
#include "colors.h"
#include "pixtables.h"
#include "custom.h"
#include "hub.h"

/////////////////////////////////////////////////////////////////////////////


// Constructeur.

CPixmap::CPixmap()
{
	int		i;
	
	m_bFullScreen  = FALSE;
	m_bBenchmarkSuccess = TRUE;
	m_bTrueColorBack   = FALSE;
	m_bTrueColorDecor = FALSE;
	m_mouseType    = MOUSETYPEGRA;
	m_bDebug       = TRUE;

	m_mouseSprite  = SPRITE_WAIT;
	MouseHotSpot();
	m_mousePos.x   = LXIMAGE/2;
	m_mousePos.y   = LYIMAGE/2;
	m_mouseBackPos = m_mousePos;
	m_bMouseBack   = FALSE;
	m_bMouseShow   = TRUE;
	m_bBackDisplayed = FALSE;

	m_pScreen      = NULL;
	m_shrink = 1; // not in the original
	m_pSurfaceBack = NULL;
	m_pSurfaceMouse = NULL;
	m_pSurfaceHud  = NULL;
	m_pSurfaceTools = NULL;
	m_pSurfaceKeep  = NULL;
	m_bHud         = FALSE;
	m_bMouseHud    = FALSE;
	m_bMouseAlone  = FALSE;
	m_pSurfaceAlone = NULL;
	m_bMouseBackHud = FALSE;
	SetRectEmpty(&m_rectMouse);
	m_bVideo       = FALSE;
	m_timeDisplay  = 0;

	for ( i=0 ; i<MAXIMAGE ; i++ )
	{
		m_pSurface[i] = NULL;
	}
}

// Destructeur.

CPixmap::~CPixmap()
{
	ReleaseAll();

	delete m_pScreen;
	m_pScreen = NULL;
}

// Frees all the pictures.

void CPixmap::ReleaseAll()
{
	int		i;

	ThumbFree();

	delete m_pSurfaceBack;
	m_pSurfaceBack = NULL;

	delete m_pSurfaceMouse;
	m_pSurfaceMouse = NULL;
	delete m_pSurfaceAlone;
	m_pSurfaceAlone = NULL;

	delete m_pSurfaceHud;
	m_pSurfaceHud = NULL;
	delete m_pSurfaceTools;
	m_pSurfaceTools = NULL;
	VideoFree();

	for ( i=0 ; i<MAXIMAGE ; i++ )
	{
		delete m_pSurface[i];
		m_pSurface[i] = NULL;
	}
}


void CPixmap::SetDebug(BOOL bDebug)
{
	m_bDebug = bDebug;
}


// Prepares the window and the pictures in memory.
// Not in the original: DirectDraw is not used any more, and the resolution of the screen never
// changes. The game draws in m_pSurfaceBack, which CScreen then shows in the window.
// Retourne FALSE en cas d'erreur.

BOOL CPixmap::Create(HWND hwnd, POINT dim,
					 BOOL bFullScreen, int mouseType, BOOL bTrueColorDecor, BOOL bTrueColor)
{
	POINT				pos;

	m_hWnd        = hwnd;
	m_bFullScreen = bFullScreen;
	m_mouseType   = mouseType;
	m_dim         = dim;
	m_bTrueColorDecor = bTrueColorDecor;
	m_bTrueColorBack = bTrueColor;

	m_clipRect.left   = 0;
	m_clipRect.top    = 0;
	m_clipRect.right  = dim.x;
	m_clipRect.bottom = dim.y;

	if ( m_pScreen == NULL )
	{
		m_pScreen = new CScreen;
		m_pScreen->Create(hwnd, dim);
	}
	else
	{
		m_pScreen->SetDim(dim);
	}

	if ( m_mouseType == MOUSETYPEGRA )
	{
		// The ugly Windows pointer is hidden over the picture by WM_SETCURSOR.
		pos = PictureToClient(m_mousePos);
		ClientToScreen(m_hWnd, &pos);
		SetCursorPos(pos.x, pos.y);  // met la souris au centre
	}

	// Create the back buffer.
	m_pSurfaceBack = new CSurface(dim.x, dim.y);
	m_pSurfaceBack->SetLater();	// not in the original: see drawjob.h

	// Create the mouse buffer.
	m_pSurfaceMouse = new CSurface(DIMOBJX, DIMOBJY);  // original: 0x428b65, 0x40 x 0x40 (not DIMBLUPIX/DIMBLUPIY)

	return m_pSurfaceBack->GetDx() != 0 && m_pSurfaceMouse->GetDx() != 0;
}

// Not in the original: changes the size of the picture. It is black until something is drawn.
// dimHud is the size of the layer of the counters. Without it, they are drawn in the picture.

BOOL CPixmap::SetDim(POINT dim, POINT dimHud, int shrink)
{
	CSurface*	pSurface;
	CSurface*	pHud = NULL;

	pSurface = new CSurface(dim.x/shrink, dim.y/shrink);
	if ( dimHud.x != 0 )  pHud = new CSurface(dimHud.x, dimHud.y);
	if ( pSurface->GetDx() == 0 || (pHud != NULL && pHud->GetDx() == 0) )
	{
		delete pSurface;
		delete pHud;
		return FALSE;
	}
	delete m_pSurfaceBack;
	delete m_pSurfaceHud;
	delete m_pSurfaceTools;		// see ToolsBegin
	m_pSurfaceTools = NULL;
	m_pSurfaceBack = pSurface;
	m_pSurfaceBack->SetLater();
	m_pSurfaceHud  = pHud;
	m_shrink = shrink;
	if ( shrink == 1 )  FarFree();
	if ( !m_bVideo )  m_pScreen->SetDim(dim);
	HudClear();

	m_dim = dim;
	SetRect(&m_clipRect, 0, 0, dim.x, dim.y);
	SetRectEmpty(&m_rectMouse);
	m_bMouseBack     = FALSE;
	m_bBackDisplayed = FALSE;
	return TRUE;
}

// While a video is made, the level is drawn in other pictures than what is on the screen, with other sizes. The two sets
// change places, so all functions draw in the one that is needed.

static struct
{
	CSurface*	pBack;
	CSurface*	pHud;
	CSurface*	pTools;
	POINT		dim;
	int			shrink;
	RECT		clip;
	RECT		rectMouse;
	BOOL		bMouseBack;
	BOOL		bMouseBackHud;
	BOOL		bBackDisplayed;
}
g_other = { NULL, NULL, NULL, { 0, 0 }, 1 };

template <class T> static void Exchange(T* p1, T* p2)
{
	T	keep = *p1;

	*p1 = *p2;
	*p2 = keep;
}

void CPixmap::VideoSwap(BOOL bOn)
{
	if ( bOn == m_bVideo )  return;
	m_bVideo = bOn;
	FineClear();
	Exchange(&m_pSurfaceBack,	&g_other.pBack);
	Exchange(&m_pSurfaceHud,	&g_other.pHud);
	Exchange(&m_pSurfaceTools,	&g_other.pTools);
	Exchange(&m_dim,			&g_other.dim);
	Exchange(&m_shrink,			&g_other.shrink);
	Exchange(&m_clipRect,		&g_other.clip);
	Exchange(&m_rectMouse,		&g_other.rectMouse);
	Exchange(&m_bMouseBack,		&g_other.bMouseBack);
	Exchange(&m_bMouseBackHud,	&g_other.bMouseBackHud);
	Exchange(&m_bBackDisplayed,	&g_other.bBackDisplayed);
}

// Do these pictures have the right sizes already? At first, there are none.

BOOL CPixmap::VideoHas(POINT dim, POINT dimHud)
{
	if ( m_pSurfaceBack == NULL || m_shrink != 1 || m_dim.x != dim.x || m_dim.y != dim.y )  return FALSE;
	if ( m_pSurfaceHud == NULL )  return dimHud.x == 0;
	return m_pSurfaceHud->GetDx() == dimHud.x && m_pSurfaceHud->GetDy() == dimHud.y;
}

// The pixels of the level, or those of the layer of the counters. FALSE: there is no such layer.

BOOL CPixmap::VideoGet(BOOL bHud, const DWORD** ppPixel, POINT* pDim)
{
	CSurface*	pSurface = bHud ? m_pSurfaceHud : m_pSurfaceBack;

	if ( pSurface == NULL )  return FALSE;
	*ppPixel = pSurface->ReadRow(0);
	*pDim = POINT(pSurface->GetDx(), pSurface->GetDy());
	return TRUE;
}

// The Blupis with another size, see fine.h. dest: where the picture of the level is in the video.

int CPixmap::VideoFine(RECT dest, POINT dim, FineLayer* pLayer)
{
	return FineMake(m_pSurfaceBack, dest, dim, pLayer);
}

void CPixmap::VideoFree()
{
	VideoSwap(FALSE);
	delete g_other.pBack;
	delete g_other.pHud;
	delete g_other.pTools;
	g_other.pBack = g_other.pHud = g_other.pTools = NULL;
}

POINT CPixmap::GetDim()
{
	return m_dim;
}

int CPixmap::GetShrink()
{
	return m_shrink;
}

// Draws a part of a picture in that of the level, if this one is smaller than the level.

void CPixmap::FarBlt(int channel, POINT pos, const RECT& rect, int part, DWORD ink, BOOL bTint, BOOL bKey)
{
	POINT		place = POINT(FarDiv(pos.x, m_shrink), FarDiv(pos.y, m_shrink));
	CSurface*	pSmall;

	if ( m_pSurfaceBack == NULL || pos.x >= m_dim.x || pos.y >= m_dim.y || pos.x+rect.right-rect.left <= 0 || pos.y+rect.bottom-rect.top <= 0 )  return;
	pSmall = FarGet(m_pSurface[channel], rect, POINT(pos.x-place.x*m_shrink, pos.y-place.y*m_shrink), m_shrink, bKey);
	if ( pSmall != NULL )  m_pSurfaceBack->BltPart(place.x, place.y, pSmall, RECT(0, 0, pSmall->GetDx(), pSmall->GetDy()), part, ink, bTint);
}

// Removes everything from the layer of the counters.

void CPixmap::HudClear()
{
	FineClear();
	if ( m_bMouseBackHud )  m_bMouseBack = FALSE;	// the mouse is removed too
	if ( m_pSurfaceHud != NULL )  m_pSurfaceHud->Clear();
}

// The same for a part of it: something in the picture of the level (that is where this rectangle is) is above it.

void CPixmap::HudCut(RECT rect)
{
	CSurface*	pHud = (m_pSurfaceKeep != NULL) ? m_pSurfaceKeep : m_pSurfaceHud;
	POINT		first = ViewToHud(ToolsToView(POINT(rect.left, rect.top))), last = ViewToHud(ToolsToView(POINT(rect.right, rect.bottom)));
	int			x, y;

	if ( pHud == NULL || !IsHud() )  return;
	for ( y=max(first.y, 0) ; y<min(last.y, pHud->GetDy()) ; y++ )
	{
		for ( x=max(first.x, 0) ; x<min(last.x, pHud->GetDx()) ; x++ )  pHud->GetRow(y)[x] = NOPIXEL;
	}
}

// Everything drawn between HudBegin and HudEnd goes to the layer of the counters, if there is one.

void CPixmap::HudBegin()
{
	if ( m_pSurfaceHud == NULL || m_bHud || !IsHud() )  return;

	m_bHud = TRUE;
	m_clipBack = m_clipRect;
	SetRect(&m_clipRect, 0, 0, m_pSurfaceHud->GetDx(), m_pSurfaceHud->GetDy());
}

void CPixmap::HudEnd()
{
	if ( !m_bHud )  return;

	m_bHud = FALSE;
	m_clipRect = m_clipBack;
}

// The same for what has the size of the buttons of the editor. If the level is smaller, all this is drawn in a layer of its own
// at first, and then it goes to the picture of the level with this size.

void CPixmap::ToolsBegin()
{
	POINT	dim = GetToolsDim();

	if ( GetToolsZoom() == 1 || m_pSurfaceHud == NULL || m_bHud )  return;
	if ( m_pSurfaceTools == NULL )
	{
		m_pSurfaceTools = new CSurface(dim.x, dim.y);
		if ( m_pSurfaceTools->GetDx() == 0 )	// not enough memory
		{
			delete m_pSurfaceTools;
			m_pSurfaceTools = NULL;
			return;
		}
		m_pSurfaceTools->Clear();
	}
	m_pSurfaceKeep = m_pSurfaceHud;
	m_pSurfaceHud  = m_pSurfaceTools;
	HudBegin();
}

void CPixmap::ToolsEnd()
{
	if ( m_pSurfaceKeep == NULL )  return;
	HudEnd();
	m_pSurfaceHud  = m_pSurfaceKeep;
	m_pSurfaceKeep = NULL;
	m_pSurfaceBack->TakeLayer(m_pSurfaceTools, max(GetToolsZoom()/m_shrink, 1));
}

// Draws an icon with another size in the layer of the counters.

void CPixmap::HudIconZoom(int channel, int rank, POINT pos, double zoom, int slime)
{
	CSurface	icon(128, 128);		// larger than all icons
	CSurface*	pHud = m_pSurfaceHud;
	POINT		origin = { 0, 0 };

	if ( pHud == NULL || icon.GetDx() == 0 )  return;

	icon.Clear();
	m_pSurfaceHud = &icon;
	HudBegin();
	SlimeIcon(channel, rank, origin, slime);
	HudEnd();
	m_pSurfaceHud = pHud;
	pHud->DrawZoom(pos.x, pos.y, &icon, zoom);
}

// The texts and icons that come now (with DrawIcon) are partly transparent: 256 = not at all, 0 = nothing to see.
// With a color, all their pixels have it. SetTint: a white text gets this color, but keeps its black edge.

static int		g_inkPart  = 256;
static DWORD	g_inkColor = NOPIXEL;
static BOOL		g_bInkTint = FALSE;

static DWORD GetPixelColor(COLORREF color)
{
	return (GetRValue(color) << 16) | (GetGValue(color) << 8) | GetBValue(color);
}

void CPixmap::SetInk(int part, COLORREF color)
{
	g_inkPart  = part;
	g_inkColor = (color == CLR_INVALID) ? NOPIXEL : GetPixelColor(color);
	g_bInkTint = FALSE;
}

void CPixmap::SetTint(int part, COLORREF color)
{
	SetInk(part, color);
	g_bInkTint = TRUE;
}

// From now on, what is drawn in the picture (not above it, see HudBegin) has another size. pos is the point of the
// picture that stays where it is.

static double	g_zoom = 1;
static POINT	g_zoomPos;

void CPixmap::SetZoom(double zoom, POINT pos)
{
	FineEnd();
	g_zoom    = zoom;
	g_zoomPos = pos;
	if ( zoom != floor(zoom) && GetViewShrink() == 1 )  FineBegin(m_pSurfaceBack);		// otherwise all pixels are equally large
}

// The same, but turned. Upside down: what would be at y is at add.y-y. To the right: what would be at (x, y) is at (y, x)+add. To the
// left: at (add.x-y, x+add.y). With another size, g_zoomPos is there where it stays then.

static int		g_flip = FLIP_NONE;
static POINT	g_flipAdd;

void CPixmap::SetFlip(int flip, POINT add)
{
	g_flip    = flip;
	g_flipAdd = add;
}

void CPixmap::BltZoom(int channel, POINT pos, const RECT& rect, int part, DWORD ink, BOOL bTint)
{
	if ( g_flip == FLIP_UP )     pos.y = g_flipAdd.y-(pos.y+rect.bottom-rect.top);
	if ( g_flip == FLIP_RIGHT )  pos = POINT(pos.y+g_flipAdd.x, pos.x+g_flipAdd.y);
	if ( g_flip == FLIP_LEFT )   pos = POINT(g_flipAdd.x-(pos.y+rect.bottom-rect.top), pos.x+g_flipAdd.y);

	int		x = g_zoomPos.x + (int)floor((pos.x - g_zoomPos.x) * g_zoom);
	int		y = g_zoomPos.y + (int)floor((pos.y - g_zoomPos.y) * g_zoom);
	int		shrink = GetViewShrink();
	RECT	clip = m_clipRect;

	if ( shrink != 1 )		// the picture is smaller than the level
	{
		x = FarDiv(x, shrink);
		y = FarDiv(y, shrink);
		clip = RECT(clip.left/shrink, clip.top/shrink, clip.right/shrink, clip.bottom/shrink);
	}
	FineAdd(m_pSurface[channel], rect, g_zoomPos.x+(pos.x-g_zoomPos.x)*g_zoom, g_zoomPos.y+(pos.y-g_zoomPos.y)*g_zoom, g_zoom, clip, part, ink, bTint, g_flip);
	if ( m_pSurfaceBack != NULL )  m_pSurfaceBack->BltZoom(x, y, m_pSurface[channel], rect, g_zoom/shrink, clip, part, ink, bTint, shrink == 1, g_flip);
}

// What is drawn between these two gets another size, but still looks smooth: at first, it is in a layer of its own, and nothing
// is drawn outside of it. pos: where its left upper corner goes. There can be one more layer in it.

#define MAXLAYER	2

struct Layer
{
	CSurface*	pSurface;
	POINT		dim;
	CSurface*	pHud;		// as it was before
	BOOL		bHud;
	RECT		clip;
};

static Layer	g_layer[MAXLAYER] = { { NULL } };
static int		g_nbLayer = 0;

BOOL CPixmap::LayerBegin(POINT dim)
{
	Layer*		p = &g_layer[g_nbLayer];
	POINT		size = dim;
	DWORD*		pRow;
	int			x, y;

	if ( g_nbLayer == MAXLAYER || dim.x <= 0 || dim.y <= 0 )  return FALSE;
	if ( p->pSurface != NULL && (p->pSurface->GetDx() < dim.x || p->pSurface->GetDy() < dim.y) )
	{
		size = POINT(max((int)dim.x, p->pSurface->GetDx()), max((int)dim.y, p->pSurface->GetDy()));
		delete p->pSurface;
		p->pSurface = NULL;
	}
	if ( p->pSurface == NULL )  p->pSurface = new CSurface(size.x, size.y);
	if ( p->pSurface->GetDx() == 0 )		// not enough memory
	{
		delete p->pSurface;
		p->pSurface = NULL;
		return FALSE;
	}
	for ( y=0 ; y<dim.y ; y++ )
	{
		pRow = p->pSurface->GetRow(y);
		for ( x=0 ; x<dim.x ; x++ )  pRow[x] = NOPIXEL;
	}
	p->dim  = dim;
	p->pHud = m_pSurfaceHud;
	p->bHud = m_bHud;
	p->clip = m_clipRect;
	m_pSurfaceHud = p->pSurface;
	m_bHud = TRUE;
	SetRect(&m_clipRect, 0, 0, dim.x, dim.y);
	g_nbLayer ++;
	return TRUE;
}

void CPixmap::LayerEnd(POINT pos, double zoom, int part)
{
	Layer*		p;
	CSurface*	pDst;

	if ( g_nbLayer == 0 )  return;
	p = &g_layer[--g_nbLayer];
	m_pSurfaceHud = p->pHud;
	m_bHud = p->bHud;
	m_clipRect = p->clip;
	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	if ( pDst != NULL )  pDst->DrawSoft(pos.x, pos.y, p->pSurface, p->dim, zoom, part);
}

// A large window that is seldom different: what is drawn between the first two is kept, in its place, and the third one shows it.
// So it doesn't have to be drawn for each picture. There is only one.

static CSurface*	g_pKept = NULL;
static Layer		g_kept;
static RECT			g_keptRect;

BOOL CPixmap::KeepBegin(RECT rect)
{
	DWORD*	pRow;
	int		x, y;

	if ( g_pKept != NULL && (g_pKept->GetDx() != rect.right || g_pKept->GetDy() != rect.bottom) )  KeepFree();
	if ( rect.left < 0 || rect.top < 0 || rect.right <= rect.left || rect.bottom <= rect.top )  return FALSE;
	if ( g_pKept == NULL )  g_pKept = new CSurface(rect.right, rect.bottom);
	if ( g_pKept->GetDx() == 0 )		// not enough memory
	{
		KeepFree();
		return FALSE;
	}
	for ( y=rect.top ; y<rect.bottom ; y++ )
	{
		pRow = g_pKept->GetRow(y);
		for ( x=rect.left ; x<rect.right ; x++ )  pRow[x] = NOPIXEL;
	}
	g_keptRect  = rect;
	g_kept.pHud = m_pSurfaceHud;
	g_kept.bHud = m_bHud;
	g_kept.clip = m_clipRect;
	m_pSurfaceHud = g_pKept;
	m_bHud = TRUE;
	m_clipRect = rect;
	return TRUE;
}

void CPixmap::KeepEnd()
{
	m_pSurfaceHud = g_kept.pHud;
	m_bHud = g_kept.bHud;
	m_clipRect = g_kept.clip;
}

void CPixmap::KeepShow()
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;

	if ( pDst != NULL && g_pKept != NULL )  pDst->ShowLayer(g_pKept, g_keptRect);
}

void CPixmap::KeepFree()
{
	delete g_pKept;
	g_pKept = NULL;
}

// Draws the bubble of a player who says something. Its tip goes to tip, above or below it.

void CPixmap::DrawBubble(RECT rect, POINT tip, COLORREF color, int part)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;

	if ( pDst != NULL )  pDst->DrawBubble(rect, tip, 0x1C1814, GetPixelColor(color), 0xFFFFFA, part);
}

// Draws what is behind a chosen picture in such a bubble: the same without a tip, in a light tone of his color.

void CPixmap::DrawCell(RECT rect, COLORREF color)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	COLORREF	paper = RGB(255-(255-GetRValue(color))/2, 255-(255-GetGValue(color))/2, 255-(255-GetBValue(color))/2);

	if ( pDst != NULL )  pDst->DrawBubble(rect, POINT(rect.left, rect.top + 1), 0x1C1814, GetPixelColor(color), GetPixelColor(paper), 256);
}

// Draws a picture of Blupi that is smaller, but still looks smooth. That takes a while, so the small pictures are kept
// until SmallReset.

#define MAXSMALL	64
#define DIMSMALL	46

typedef struct
{
	int		channel, rank;
	double	zoom;
	DWORD	pixel[DIMSMALL * DIMSMALL];
}
SmallIcon;

static SmallIcon	g_small[MAXSMALL];
static int			g_nbSmall = 0;

void CPixmap::SmallReset()
{
	g_nbSmall = 0;
}

void CPixmap::IconSmall(int channel, int rank, POINT pos, double zoom)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	short*		pTable = (channel == CHELEMENT) ? table_icon_element : table_icon_blupi;
	RECT		rect;
	int			i;

	channel = GetExistingChannel(channel);
	if ( channel != CHELEMENT && !IsBlupiChannel(channel) )  return;
	if ( pDst == NULL || m_pSurface[channel] == NULL || rank < 0 || rank >= pTable[0] )  return;

	for ( i=0 ; i<g_nbSmall ; i++ )
	{
		if ( g_small[i].channel == channel && g_small[i].rank == rank && g_small[i].zoom == zoom )  break;
	}
	if ( i == g_nbSmall )
	{
		if ( i == MAXSMALL )  i = g_nbSmall = 0;
		g_nbSmall ++;
		g_small[i].channel = channel;
		g_small[i].rank    = rank;
		g_small[i].zoom    = zoom;
		pTable += 1 + rank*6;
		rect.left   = pTable[0];
		rect.top    = pTable[1];
		rect.right  = rect.left + pTable[4];
		rect.bottom = rect.top + pTable[5];
		m_pSurface[channel]->GetSmall(g_small[i].pixel, DIMSMALL, rect, POINT(pTable[2], pTable[3]), zoom);
	}
	pDst->DrawSmall(pos.x, pos.y, g_small[i].pixel, DIMSMALL);
}

// A dark panel with a frame of this color, for a light text.

void CPixmap::DrawPanel(RECT rect, COLORREF color, int part)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;

	if ( pDst != NULL )  pDst->DrawBubble(rect, POINT(rect.left, rect.top), 0x0C0A08, GetPixelColor(color), 0x2C2824, part);
}

/////////////////////////////////////////////////////////////////////////////
// For the editor

void CPixmap::FillPart(RECT rect, COLORREF color, int part)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	int			shrink = m_bHud ? 1 : GetViewShrink();

	if ( shrink != 1 )		// at least one pixel
	{
		rect.left   = FarDiv(rect.left, shrink);
		rect.top    = FarDiv(rect.top, shrink);
		rect.right  = max(FarDiv(rect.right, shrink), rect.left+1);
		rect.bottom = max(FarDiv(rect.bottom, shrink), rect.top+1);
	}
	if ( pDst != NULL )  pDst->FillPart(rect, GetPixelColor(color), part);
}

// How thick the lines are that show something in the level

int CPixmap::GetLineSize()
{
	if ( m_bHud )  return 1;
	return (GetViewShrink() != 1) ? GetViewShrink() : GetToolsZoom();
}

// A line around a rectangle, with a black edge. It is inside of it.

void CPixmap::DrawFrame(RECT rect, COLORREF color)
{
	RECT	side;
	int		i, size = GetLineSize();

	for ( i=0 ; i<4 ; i++ )
	{
		side = rect;
		if ( i == 0 )  side.bottom = side.top + 4*size;
		if ( i == 1 )  side.top = side.bottom - 4*size;
		if ( i >= 2 )
		{
			side.top += 4*size;
			side.bottom -= 4*size;
		}
		if ( i == 2 )  side.right = side.left + 4*size;
		if ( i == 3 )  side.left = side.right - 4*size;
		FillPart(side, RGB(0, 0, 0));
	}
	InflateRect(&rect, -size, -size);
	for ( i=0 ; i<4 ; i++ )
	{
		side = rect;
		if ( i == 0 )  side.bottom = side.top + 2*size;
		if ( i == 1 )  side.top = side.bottom - 2*size;
		if ( i == 2 )  side.right = side.left + 2*size;
		if ( i == 3 )  side.left = side.right - 2*size;
		FillPart(side, color);
	}
}

// A white cross in the middle of a rectangle.

void CPixmap::DrawCross(RECT rect)
{
	POINT	middle = POINT((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2);
	int		i;

	for ( i=-5 ; i<5 ; i++ )
	{
		FillPart(RECT(middle.x + i, middle.y + i, middle.x + i + 2, middle.y + i + 1), RGB(255, 255, 255));
		FillPart(RECT(middle.x + i, middle.y - i - 1, middle.x + i + 2, middle.y - i), RGB(255, 255, 255));
	}
}

// The way of something that moves in a level: a row of small points.

#define PATHSTEP	12

void CPixmap::DrawPath(POINT from, POINT to, COLORREF color)
{
	double	dx = to.x - from.x, dy = to.y - from.y;
	int		size = GetLineSize(), nb = (int)(sqrt(dx * dx + dy * dy) / (PATHSTEP * size)), i, x, y;

	if ( m_pSurfaceBack == NULL )  return;
	for ( i=0 ; i<=nb ; i++ )
	{
		x = from.x + (int)floor(dx * i / max(nb, 1) + 0.5);
		y = from.y + (int)floor(dy * i / max(nb, 1) + 0.5);
		if ( x < -4*size || y < -4*size || x > m_dim.x + 4*size || y > m_dim.y + 4*size )  continue;
		FillPart(RECT(x - 3*size, y - 2*size, x + 3*size, y + 2*size), RGB(0, 0, 0));
		FillPart(RECT(x - 2*size, y - 3*size, x + 2*size, y + 3*size), RGB(0, 0, 0));
		FillPart(RECT(x - 2*size, y - 2*size, x + 2*size, y + 2*size), color);
	}
}

// Finds the place of an icon in its picture, and where it is drawn in its cell.

BOOL CPixmap::FindIcon(int* pChannel, int rank, RECT* pRect, POINT* pOffset)
{
	short*	pTable;

	*pChannel = GetExistingChannel(*pChannel);
	pOffset->x = pOffset->y = 0;
	if ( *pChannel < 0 || *pChannel >= MAXIMAGE || rank < 0 || m_pSurface[*pChannel] == NULL )  return FALSE;
	if ( FirstGameIcon(pChannel, &rank, pRect, pOffset) )  return TRUE;

	if ( *pChannel == CHOBJECT )            pTable = table_icon_object;
	else if ( *pChannel == CHELEMENT )      pTable = table_icon_element;
	else if ( *pChannel == CHEXPLO )        pTable = table_icon_explo;
	else if ( IsBlupiChannel(*pChannel) )   pTable = table_icon_blupi;
	else                                    return FALSE;
	if ( rank >= pTable[0] )  return FALSE;

	pTable += 1 + rank*6;
	pRect->left   = pTable[0];
	pRect->top    = pTable[1];
	pRect->right  = pRect->left + pTable[4];
	pRect->bottom = pRect->top + pTable[5];
	pOffset->x = pTable[2];
	pOffset->y = pTable[3];
	return TRUE;
}

// Small pictures of a whole level, or of a part of it: a cell has only some pixels. Each icon is made smaller once, and
// kept as long as the cells have the same size.

#define MAXTHUMB	11			// see THUMBMAP
#define TINYRANK	1024		// more than all icons, see ICON_CUSTOMEND
#define TINYSHAPE	12			// so large must a cell be to see the edge of ice (ice.h)

typedef struct
{
	int		dim;
	DWORD	pixel[1];		// dim * dim
}
TinyIcon;

static CSurface*	g_pThumb[MAXTHUMB] = { NULL };
static CSurface*	g_pThumbNow = NULL;				// the one that is being drawn
static TinyIcon**	g_pTiny = NULL;					// for all channels and ranks

#define NBTINYMORE	4096
#define TINYFAR		8

typedef struct
{
	DWORD64		key;
	TinyIcon*	pIcon;
}
TinyMore;

static TinyMore		g_tinyMore[NBTINYMORE] = { 0 };	// those with another color, and ice
static int			g_tinyCell = 0;

static void TinyFree()
{
	int		i;

	for ( i=0 ; i<NBTINYMORE ; i++ )  free(g_tinyMore[i].pIcon);
	ZeroMemory(g_tinyMore, sizeof(g_tinyMore));
	if ( g_pTiny == NULL )  return;
	for ( i=0 ; i<MAXIMAGE*TINYRANK ; i++ )  free(g_pTiny[i]);
	free(g_pTiny);
	g_pTiny = NULL;
}

void CPixmap::ThumbFree()
{
	int		i;

	TinyFree();
	for ( i=0 ; i<MAXTHUMB ; i++ )
	{
		delete g_pThumb[i];
		g_pThumb[i] = NULL;
	}
	g_pThumbNow = NULL;
}

BOOL CPixmap::ThumbBegin(int thumb, POINT dim, int cell, COLORREF color)
{
	if ( thumb < 0 || thumb >= MAXTHUMB || dim.x <= 0 || dim.y <= 0 )  return FALSE;
	if ( cell != g_tinyCell )  TinyFree();
	g_tinyCell = cell;
	if ( g_pTiny == NULL )  g_pTiny = (TinyIcon**)calloc(MAXIMAGE*TINYRANK, sizeof(TinyIcon*));

	g_pThumbNow = NULL;
	if ( g_pThumb[thumb] != NULL && (g_pThumb[thumb]->GetDx() != dim.x || g_pThumb[thumb]->GetDy() != dim.y) )
	{
		delete g_pThumb[thumb];
		g_pThumb[thumb] = NULL;
	}
	if ( g_pThumb[thumb] == NULL )  g_pThumb[thumb] = new CSurface(dim.x, dim.y);
	if ( g_pTiny == NULL || g_pThumb[thumb]->GetDx() == 0 )  return FALSE;
	g_pThumbNow = g_pThumb[thumb];
	g_pThumbNow->Fill(GetPixelColor(color));
	return TRUE;
}

// Finds its place in the table: the last one that is looked at goes away if there is none.

static TinyMore* TinyFind(DWORD64 key)
{
	DWORD		hash = (DWORD)((key ^ key >> 29) * 0x9E3779B97F4A7C15ui64 >> 40);
	TinyMore*	pMore;
	int			i;

	for ( i=0 ; i<TINYFAR ; i++ )
	{
		pMore = &g_tinyMore[(hash+i) % NBTINYMORE];
		if ( pMore->pIcon == NULL || pMore->key == key )  break;
	}
	if ( pMore->key != key )
	{
		free(pMore->pIcon);
		pMore->pIcon = NULL;
		pMore->key = key;
	}
	return pMore;
}

// pos: in pixels of the level, from the left upper corner of the picture. paint, shape: see PaintFind.

void CPixmap::ThumbIcon(int channel, int rank, POINT pos, DWORD paint, int shape)
{
	double		zoom = (double)g_tinyCell / DIMOBJX;
	TinyIcon**	ppIcon;
	TinyIcon*	pIcon;
	POINT		offset;
	RECT		rect;
	int			dim;
	BOOL		bSign = (channel == CHOBJECT && HubSignIs(rank)), bDoor = bSign || (channel == CHOBJECT && ChestDoorIs(rank));	// they are made when they are needed

	if ( g_pThumbNow == NULL || g_pTiny == NULL || channel < 0 || channel >= MAXIMAGE || rank < 0 || (rank >= TINYRANK && !bDoor) )  return;
	ppIcon = &g_pTiny[channel*TINYRANK + (bDoor ? 0 : rank)];
	if ( bSign )  ppIcon = &TinyFind((DWORD64)3 << 62 | HubSignGetSerial(rank))->pIcon;
	else if ( (paint & PAINT_ON) || shape != 0 )
	{
		if ( g_tinyCell < TINYSHAPE && shape != 0 )  shape = NBICESHAPE-1;		// its edge would be too small to see it
		if ( shape != 0 )  shape |= ICESHAPE_ODDX | ICESHAPE_ODDY;
		ppIcon = &TinyFind((DWORD64)(bDoor != FALSE) << 63 | (DWORD64)(channel*TINYRANK + rank + 1) << 40 | (DWORD64)shape << 26 | (paint & (PAINT_ON|0xFFFFFF)))->pIcon;
	}
	else if ( bDoor )  ppIcon = &TinyFind((DWORD64)1 << 63 | (DWORD64)rank << 40)->pIcon;
	if ( *ppIcon == NULL )
	{
		PaintFind(&channel, &rank, paint, 0, shape);
		if ( channel == CHPAINT || channel == CHSLIME )
		{
			offset = POINT(0, 0);
			rect.left   = rank % (m_totalDim[channel].x/m_iconDim[channel].x) * m_iconDim[channel].x;
			rect.top    = rank / (m_totalDim[channel].x/m_iconDim[channel].x) * m_iconDim[channel].y;
			rect.right  = rect.left + m_iconDim[channel].x;
			rect.bottom = rect.top + m_iconDim[channel].y;
		}
		else if ( !FindIcon(&channel, rank, &rect, &offset) )  return;
		dim = (int)ceil(max(offset.x + rect.right - rect.left, offset.y + rect.bottom - rect.top) * zoom);
		if ( dim <= 0 || dim > 512 )  return;
		pIcon = (TinyIcon*)malloc(sizeof(TinyIcon) + dim * dim * sizeof(DWORD));
		if ( pIcon == NULL )  return;
		pIcon->dim = dim;
		m_pSurface[channel]->GetSmall(pIcon->pixel, dim, rect, offset, zoom);
		*ppIcon = pIcon;
	}
	pIcon = *ppIcon;
	g_pThumbNow->DrawSmall((int)floor(pos.x * zoom + 0.5), (int)floor(pos.y * zoom + 0.5), pIcon->pixel, pIcon->dim);
}

// Makes the whole picture smaller.

BOOL CPixmap::ThumbReduce(int thumb, POINT dim)
{
	CSurface*	pSrc = g_pThumb[thumb];
	CSurface*	pDst;

	if ( pSrc == NULL )  return FALSE;
	pDst = new CSurface(dim.x, dim.y);
	if ( pDst->GetDx() == 0 )
	{
		delete pDst;
		return FALSE;
	}
	ReducePixels(pSrc->GetRow(0), POINT(pSrc->GetDx(), pSrc->GetDy()), pDst->GetRow(0), dim);
	delete pSrc;
	g_pThumb[thumb] = pDst;
	g_pThumbNow = NULL;
	return TRUE;
}

void CPixmap::ThumbDraw(int thumb, POINT pos)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;
	RECT		rect;

	if ( pDst == NULL || thumb < 0 || thumb >= MAXTHUMB || g_pThumb[thumb] == NULL )  return;
	SetRect(&rect, 0, 0, min(g_pThumb[thumb]->GetDx(), pDst->GetDx() - pos.x), min(g_pThumb[thumb]->GetDy(), pDst->GetDy() - pos.y));
	if ( pos.x < 0 || pos.y < 0 || rect.right <= 0 || rect.bottom <= 0 )  return;
	pDst->BltFast(pos.x, pos.y, g_pThumb[thumb], rect, FALSE);
}

/////////////////////////////////////////////////////////////////////////////

void CPixmap::SetFullScreen(BOOL bFullScreen)
{
	m_bFullScreen = bFullScreen;
}

// Libére les bitmaps.

BOOL CPixmap::Flush()
{
	return TRUE;
}

// Restitue les bitmaps.

BOOL CPixmap::Restore()
{
	return TRUE;
}

// Not in the original: the icons that are different in the first game (Speedy Blupi), as x, y,
// offset x, offset y, width and height in its own pictures. They come from pixtables.h of
// missingno7/blupi_recon, the decompilation of that game. The Dream blocks are not in the pictures
// of the second game, so they are always taken from there. The others are for the levels that have a
// background of the first game.

static int table_first_dream[] = // CHOBJECT, 48..67
{
	320, 603, 0, 0, 64, 64,
	384, 603, 0, 0, 64, 64,
	448, 603, 0, 0, 64, 64,
	512, 603, 0, 0, 64, 64,
	576, 603, 0, 0, 64, 64,
	640, 603, 0, 0, 64, 64,
	704, 603, 0, 0, 64, 64,
	768, 603, 0, 0, 64, 64,
	832, 603, 0, 0, 64, 64,
	0, 667, 0, 0, 64, 64,
	64, 667, 0, 0, 64, 64,
	128, 667, 0, 0, 64, 64,
	192, 667, 0, 0, 64, 64,
	256, 667, 0, 0, 64, 64,
	320, 667, 0, 0, 64, 64,
	384, 667, 0, 0, 64, 64,
	448, 667, 0, 0, 64, 64,
	512, 667, 0, 0, 64, 64,
	576, 667, 0, 0, 64, 64,
	640, 667, 0, 0, 64, 64,
};
static int table_first_lava[] = // CHOBJECT, 68..72
{
	149, 0, 0, 33, 64, 31,
	341, 0, 0, 29, 64, 35,
	405, 0, 0, 29, 64, 35,
	213, 0, 0, 30, 64, 34,
	469, 0, 0, 29, 64, 35,
};
static int table_first_world[] = // CHOBJECT, 158..173
{
	612, 100, 12, 4, 40, 60,
	652, 100, 12, 4, 40, 60,
	692, 100, 12, 4, 40, 60,
	732, 100, 12, 4, 40, 60,
	772, 100, 12, 4, 40, 60,
	812, 100, 12, 4, 40, 60,
	852, 100, 12, 4, 40, 60,
	0, 160, 12, 4, 40, 60,
	777, 0, 12, 16, 40, 48,
	817, 0, 12, 16, 40, 48,
	0, 48, 12, 16, 40, 48,
	40, 48, 12, 16, 40, 48,
	80, 48, 12, 16, 40, 48,
	120, 48, 12, 16, 40, 48,
	160, 48, 12, 16, 40, 48,
	200, 48, 12, 16, 40, 48,
};
static int table_first_shield[] = // CHELEMENT, 144..151
{
	0, 0, 24, 23, 13, 14,
	44, 0, 21, 21, 19, 19,
	306, 24, 18, 18, 25, 25,
	445, 51, 15, 15, 31, 31,
	535, 82, 12, 12, 37, 37,
	249, 121, 10, 10, 41, 41,
	180, 373, 7, 7, 47, 47,
	40, 474, 4, 4, 53, 53,
};

static BOOL g_bFirstLook = FALSE;	// TRUE -> the level has a background of the first game

// Finds a button in the picture of the first game. The first icons are the button itself.

static BOOL FirstGameButton(int* pRank)
{
	if ( *pRank == IC_BT_LAVAFIRST+6 )
	{
		*pRank = IC_BT_LAVA+6;
		return TRUE;
	}
	if ( *pRank == IC_BT_SHIELDFIRST+6 )
	{
		*pRank = IC_BT_SHIELD+6;
		return TRUE;
	}
	if ( *pRank == IC_BT_SHIELDSECOND+6 )  *pRank = IC_BT_SHIELD+6;
	if ( GetLook() != GAME_FIRST )  return FALSE;

	switch ( *pRank-6 )
	{
		case IC_BT_LAVA:		// that of the second game, next to the one of the first
			return g_bFirstLook;
		case IC_BT_DYNAMITE:	// all these are something else, or nothing, in the first game
		case IC_BT_CHEESE:
		case IC_BT_INVERTER:
		case IC_BT_PIPES:
		case IC_BT_HOMINGBOMB:
		case IC_BT_BRICKS:
		case IC_BT_WASP:
			return FALSE;
	}
	return *pRank < IC_BT_CAVE+6;
}

// Finds an icon in the pictures of the first game. Returns FALSE when it is the one of the second. Then rank can be another one:
// the usual shield, if the pictures of the first game are not there.

BOOL CPixmap::FirstGameIcon(int* pChannel, int* pRank, RECT* pRect, POINT* pPos)
{
	int*	pTable = NULL;
	int		channel, first, rank = *pRank;
	BOOL	bSecond;

	if ( *pChannel == CHBUTTON )
	{
		bSecond = (rank == IC_BT_SHIELDSECOND+6 && !g_bFirstLook);
		if ( rank == IC_BT_SHIELDFIRST+6 || rank == IC_BT_SHIELDSECOND+6 )  *pRank = IC_BT_SHIELD+6;
		if ( bSecond || m_pSurface[CHBUTTONFIRST] == NULL || !FirstGameButton(&rank) )  return FALSE;
		pRect->left   = rank % 6 * DIMBUTTONX;
		pRect->top    = rank / 6 * DIMBUTTONY;
		pRect->right  = pRect->left + DIMBUTTONX;
		pRect->bottom = pRect->top + DIMBUTTONY;
		*pChannel = CHBUTTONFIRST;
		return TRUE;
	}

	if ( *pChannel == CHOBJECT && rank >= ICON_CUSTOM )		// those of no game, see custom.h
	{
		rank -= ICON_CUSTOM;
		if ( rank >= ICON_CUSTOMEND - ICON_CUSTOM || m_pSurface[CHCUSTOM] == NULL )  return FALSE;
		pRect->left   = rank % (m_totalDim[CHCUSTOM].x / DIMOBJX) * DIMOBJX;
		pRect->top    = rank / (m_totalDim[CHCUSTOM].x / DIMOBJX) * DIMOBJY;
		pRect->right  = pRect->left + DIMOBJX;
		pRect->bottom = pRect->top + DIMOBJY;
		*pChannel = CHCUSTOM;
		return TRUE;
	}

	if ( *pChannel == CHOBJECT )
	{
		channel = CHOBJECTFIRST;
		if ( rank >= 48 && rank <= 67 )                    pTable = table_first_dream, first = 48;
		if ( rank >= 68 && rank <= 72 && g_bFirstLook )    pTable = table_first_lava, first = 68;
		if ( rank >= 158 && rank <= 173 && g_bFirstLook )  pTable = table_first_world, first = 158;
		if ( rank >= ICON_LAVAFIRST && rank < ICON_LAVAFIRST+5 )  pTable = table_first_lava, first = ICON_LAVAFIRST;
	}
	else if ( *pChannel == CHELEMENT )
	{
		channel = CHELEMENTFIRST;
		if ( rank >= 144 && rank <= 151 && g_bFirstLook )  pTable = table_first_shield, first = 144;
		if ( rank >= ICON_SHIELDFIRST && rank < ICON_SHIELDFIRSTEND )
		{
			pTable = table_first_shield, first = ICON_SHIELDFIRST;
			*pRank = rank-ICON_SHIELDFIRST+144;
		}
	}
	if ( pTable == NULL || m_pSurface[channel] == NULL )  return FALSE;

	pTable += (rank - first) * 6;
	pRect->left   = pTable[0];
	pRect->top    = pTable[1];
	pRect->right  = pRect->left + pTable[4];
	pRect->bottom = pRect->top + pTable[5];
	pPos->x += pTable[2];
	pPos->y += pTable[3];
	*pChannel = channel;
	return TRUE;
}

// Not in the original: if the pictures of a color could not be made, there is always the yellow Blupi.

int CPixmap::GetExistingChannel(int channel)
{
	if (channel >= CHBLUPI4 && channel <= CHBLUPI7 && m_pSurface[channel] == NULL) return CHBLUPI;
	return channel;
}

// Not in the original: what is drawn in the level with QuickIcon is partly transparent now. 256: not at all.

static int	g_viewPart = 256;

void CPixmap::SetPart(int part)
{
	g_viewPart = part;
}

void CPixmap::QuickIcon(int channel, int rank, POINT pos)
{
	int num;
	RECT rect;

	if ((unsigned)channel > CHMAX && (channel < CHBLUPI4 || channel > CHPAINT)) return;
	channel = GetExistingChannel(channel);
	if (rank < 0 || m_pSurface[channel] == NULL) return;
	if (channel == CHOBJECT && (ChestDoorIs(rank) || HubSignIs(rank)) && !PaintFind(&channel, &rank, 0, 0, 0)) return; // not in the original

	if (FirstGameIcon(&channel, &rank, &rect, &pos))
	{
		// not in the original
	}
	else if (channel == CHOBJECT)
	{
		if (table_icon_object[0] <= rank) return;
		rect.left = table_icon_object[rank * 6 + 0 + 1];
		rect.top = table_icon_object[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_object[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_object[rank * 6 + 5 + 1];
		pos.x += table_icon_object[rank * 6 + 2 + 1];
		pos.y += table_icon_object[rank * 6 + 3 + 1];
	}
	else if (channel == CHELEMENT)
	{
		if (table_icon_element[0] <= rank) return;
		rect.left = table_icon_element[rank * 6 + 0 + 1];
		rect.top = table_icon_element[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_element[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_element[rank * 6 + 5 + 1];
		pos.x += table_icon_element[rank * 6 + 2 + 1];
		pos.y += table_icon_element[rank * 6 + 3 + 1];
	}
	else if (IsBlupiChannel(channel))
	{
		if (table_icon_blupi[0] <= rank) return;
		rect.left = table_icon_blupi[rank * 6 + 0 + 1];
		rect.top = table_icon_blupi[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_blupi[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_blupi[rank * 6 + 5 + 1];
		pos.x += table_icon_blupi[rank * 6 + 2 + 1];
		pos.y += table_icon_blupi[rank * 6 + 3 + 1];
	}
	else if (channel == CHEXPLO)
	{
		if (table_icon_explo[0] <= rank) return;
		rect.left = table_icon_explo[rank * 6 + 0 + 1];
		rect.top = table_icon_explo[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_explo[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_explo[rank * 6 + 5 + 1];
		pos.x += table_icon_explo[rank * 6 + 2 + 1];
		pos.y += table_icon_explo[rank * 6 + 3 + 1];
	}
	else
	{
		if (m_iconDim[channel].x == 0 || m_iconDim[channel].y == 0) return; // not in the original: a picture without icons
		rect.right = m_iconDim[channel].x;
		num = m_totalDim[channel].x / rect.right;
		rect.bottom = m_iconDim[channel].y;
		if (rank < 0)
		{
			return;
		}
		if ((m_totalDim[channel].y / rect.bottom) * num <= rank)
		{
			return;
		}
		rect.left = (rank % num) * rect.right;
		rect.right = rect.left + rect.right;
		rect.top = (rank / num) * rect.bottom;
		rect.bottom = rect.top + rect.bottom;
	}

	if (GetViewShrink() != 1 && !m_bHud && g_zoom == 1 && g_flip == FLIP_NONE) // not in the original, like the next one
	{
		FarBlt(channel, pos, rect, g_viewPart, NOPIXEL, FALSE, TRUE);
		return;
	}
	if ((g_zoom != 1 || g_flip != FLIP_NONE) && !m_bHud)
	{
		BltZoom(channel, pos, rect, g_viewPart, NOPIXEL, FALSE);
		return;
	}

	num = m_clipRect.left;
	if (pos.x < num)
	{
		num -= pos.x;
		pos.x = m_clipRect.left;
		rect.left += num;
	}
	num = (m_clipRect.right + rect.left) - pos.x;
	if (num < rect.right)
	{
		rect.right = num;
	}
	num = m_clipRect.top;
	if (pos.y < num)
	{
		num -= pos.y;
		pos.y = m_clipRect.top;
		rect.top += num;
	}
	num = (m_clipRect.bottom + rect.top) - pos.y;
	if (num < rect.bottom)
	{
		rect.bottom = num;
	}
	if (rect.left < rect.right && rect.top < rect.bottom)
	{
		if (m_bHud && g_inkPart < 256) m_pSurfaceHud->BltPart(pos.x, pos.y, m_pSurface[channel], rect, g_inkPart, NOPIXEL); // not in the original: who is out
		else if (!m_bHud && (g_viewPart < 256 || (channel == CHPAINT && PaintIsClear(rank)))) m_pSurfaceBack->BltPart(pos.x, pos.y, m_pSurface[channel], rect, g_viewPart, NOPIXEL);
		else (m_bHud ? m_pSurfaceHud : m_pSurfaceBack)->BltFast(pos.x, pos.y, m_pSurface[channel], rect, TRUE);
	}
	return;
}

// There is no palette any more: the pictures in memory always have 32 bits per pixel.
// These functions stay for the places where the original calls them.

BOOL CPixmap::InitSysPalette()
{
	return TRUE;
}

BOOL CPixmap::SavePalette()
{
	return TRUE;
}

BOOL CPixmap::RestorePalette()
{
	return TRUE;
}

BOOL CPixmap::GetTrueColorBack()
{
	return m_bTrueColorBack;
}

BOOL CPixmap::GetTrueColorDecor()
{
	return m_bTrueColorDecor;
}

void CPixmap::SetBenchmarkSuccess(BOOL bSuccess)
{
	m_bBenchmarkSuccess = bSuccess;
}

BOOL CPixmap::GetBenchmarkSuccess()
{
	return m_bBenchmarkSuccess;
}

void CPixmap::SetTrueColorBack(BOOL bTrueColor)
{
	m_bTrueColorBack = bTrueColor;
}

void CPixmap::SetTrueColorDecor(BOOL bTrueColorDecor)
{
	m_bTrueColorDecor = bTrueColorDecor;
}
/*
void CPixmap::DrawChar(int rank, POINT pos, double size)
{
	pos.x = (int)((double)pos.x + originX);
	pos.y = (int)((double)pos.y + originY);
	RECT rect;
	rect.left = pos.x,
		rect.top = pos.y,
		rect.right = pos.x + (int)(32.0 * size),
		rect.bottom = pos.y + (int)(32.0 * size);
	DrawIcon(6, rank, rect, 1.0, FALSE);
}
*/

// Rempli une zone rectangulaire avec une couleur uniforme.

void CPixmap::Fill(RECT rect, COLORREF color)
{
	// à faire si nécessaire ...
}


// Effectue un appel BltFast.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::BltFast(int chDst, int channel,
					  POINT dst, RECT rcRect, int mode)
{
	int			limit;

	if ( GetViewShrink() != 1 && chDst < 0 && !m_bHud && g_zoom == 1 && g_flip == FLIP_NONE )	// not in the original, like the next one
	{
		FarBlt(channel, dst, rcRect, g_inkPart, g_inkColor, g_bInkTint, mode == 0);
		return TRUE;
	}
	if ( (g_zoom != 1 || g_flip != FLIP_NONE) && chDst < 0 && !m_bHud )
	{
		BltZoom(channel, dst, rcRect, g_inkPart, g_inkColor, g_bInkTint);
		return TRUE;
	}

	// Effectue un peu de clipping.
	if ( dst.x < m_clipRect.left )
	{
		rcRect.left += m_clipRect.left-dst.x;
		dst.x = m_clipRect.left;
	}
	limit = (m_clipRect.right-dst.x)+rcRect.left;
	if ( rcRect.right > limit )
	{
		rcRect.right = limit;
	}
	if ( dst.y < m_clipRect.top )
	{
		rcRect.top += m_clipRect.top-dst.y;
		dst.y = m_clipRect.top;
	}
	limit = (m_clipRect.bottom-dst.y)+rcRect.top;
	if ( rcRect.bottom > limit )
	{
		rcRect.bottom = limit;
	}

	if ( rcRect.left >= rcRect.right ||
		 rcRect.top  >= rcRect.bottom )  return TRUE;

	return BltFast((chDst < 0) ? (m_bHud ? m_pSurfaceHud : m_pSurfaceBack) : m_pSurface[chDst], channel, dst, rcRect, mode);
}

// Effectue un appel BltFast.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::BltFast(CSurface* pDst,
					  int channel, POINT dst, RECT rcRect, int mode)
{
	if ( pDst == NULL )  return FALSE;
	if ( (g_inkPart != 256 || g_inkColor != NOPIXEL) && (pDst == m_pSurfaceBack || pDst == m_pSurfaceHud) ) // not in the original
	{
		pDst->BltPart(dst.x, dst.y, m_pSurface[channel], rcRect, g_inkPart, g_inkColor, g_bInkTint);
		return TRUE;
	}

	return pDst->BltFast(dst.x, dst.y, m_pSurface[channel], rcRect, mode == 0);
}

BOOL CPixmap::DrawMap(int channel, RECT src, RECT dest)
{
	if ((channel < 0) || (channel >= MAXIMAGE))  // original: 0x428f6c
	{
		return FALSE;
	}
	if (m_pSurface[channel] == NULL) return FALSE;

	// Not in the original: the level is now in m_pSurfaceBack, and must not come on the screen when the
	// mouse moves before the next picture.
	m_bBackDisplayed = FALSE;

	return m_pSurface[channel]->Shrink(dest, m_pSurfaceBack, src);
}

// Not in the original: which color has the picture here, as far as it has been drawn? 0xRRGGBB

BOOL CPixmap::GetSeen(POINT pos, DWORD* pRgb)
{
	pos = POINT(FarDiv(pos.x, m_shrink), FarDiv(pos.y, m_shrink));
	if (m_pSurfaceBack == NULL || pos.x < 0 || pos.y < 0 || pos.x >= m_pSurfaceBack->GetDx() || pos.y >= m_pSurfaceBack->GetDy()) return FALSE;
	*pRgb = m_pSurfaceBack->ReadRow(pos.y)[pos.x] & 0xFFFFFF;
	return TRUE;
}

// Not in the original: gives the pixels of a picture, to draw it later.

BOOL CPixmap::GetPicture(int channel, DWORD* pPixel, POINT dim)
{
	CSurface*	pSrc = m_pSurface[channel];
	int			y;

	if (pSrc == NULL || pSrc->GetDx() < dim.x || pSrc->GetDy() < dim.y) return FALSE;
	for (y = 0; y < dim.y; y++) memcpy(pPixel + y * dim.x, pSrc->ReadRow(y), dim.x * sizeof(DWORD));
	return TRUE;
}

// The same for what has just been drawn. line: so many pixels from a row to the next one.

BOOL CPixmap::GetBack(POINT pos, DWORD* pPixel, POINT dim, int line)
{
	int			y;

	if (m_pSurfaceBack == NULL || m_pSurfaceBack->GetDx() < pos.x + dim.x || m_pSurfaceBack->GetDy() < pos.y + dim.y) return FALSE;
	m_bBackDisplayed = FALSE;	// see DrawMap
	for (y = 0; y < dim.y; y++) memcpy(pPixel + y * line, m_pSurfaceBack->GetRow(pos.y + y) + pos.x, dim.x * sizeof(DWORD));
	return TRUE;
}

void CPixmap::DrawPicture(const DWORD* pPixel, POINT dim, RECT dest)
{
	CSurface*	pDst = m_bHud ? m_pSurfaceHud : m_pSurfaceBack;

	if (pDst != NULL) pDst->DrawPicture(pPixel, dim, dest);
}

void CPixmap::ReducePicture(const DWORD* pSrc, POINT dimSrc, DWORD* pDst, POINT dimDst)
{
	ReducePixels(pSrc, dimSrc, pDst, dimDst);
}

// Cache une image globale.

BOOL CPixmap::Cache(int channel, char* pFilename, POINT totalDim, POINT iconDim, BOOL bUsePalette)
{
	if ((channel < 0) || (channel >= MAXIMAGE))
	{
		return FALSE;
	}

	if (m_pSurface[channel] != NULL)
	{
		Flush(channel);
	}

	m_pSurface[channel] = CSurface::Load(pFilename);
	if (m_pSurface[channel] == NULL)
	{
		OutputDebug("Fatal error: CSurface::Load\n");
		return FALSE;
	}
	m_pSurface[channel]->SetColorKey(RGB(255, 255, 255));

	strcpy(m_filename[channel], pFilename);

	m_totalDim[channel] = totalDim;
	m_iconDim[channel] = iconDim;

	return TRUE;
}

BOOL CPixmap::BackgroundCache(int channel, const char* pFilename, POINT totalDim, POINT iconDim, BOOL bUsePalette)
{	
	BOOL decor;
	char file[100];
	const char* folder = "";

	// not in the original
	if (strncmp(pFilename, PICTURE_FIRST, strlen(PICTURE_FIRST)) == 0)
	{
		folder = PICTURE_FIRST;
		pFilename += strlen(PICTURE_FIRST);
	}

	decor = strstr(pFilename, "blupi") != pFilename &&
		strstr(pFilename, "element") != pFilename &&
		strstr(pFilename, "explo") != pFilename &&
		strstr(pFilename, "object") != pFilename;
	// original: 0x42909d, sprite sheets (blupi/element/explo/object) depend on m_bTrueColorDecor,
	// every other image on m_bTrueColorBack
	if (!bUsePalette && (decor ? m_bTrueColorBack : m_bTrueColorDecor))
	{
		strcpy(file, folder);
		strcat(file, "image16\\");
		strcat(file, pFilename);
		if (Cache(channel, file, totalDim, iconDim, FALSE))
		{
			return TRUE;
		}
	}
	strcpy(file, folder);
	strcat(file, "image08\\");
	strcat(file, pFilename);
	return Cache(channel, file, totalDim, iconDim, bUsePalette);
}

// Not in the original: loads the picture of a menu. The first game has the same ones.

BOOL CPixmap::CacheBack(const char* pFilename)
{
	POINT totalDim = { LXIMAGE, LYIMAGE };
	POINT iconDim = { 0, 0 };
	char filename[52];

	if (strcmp(pFilename, PICTURE_FIRST "region.blp") == 0) return CacheRegion(GAME_FIRST);
	if (strcmp(pFilename, "region.blp") == 0) return CacheRegion(GAME_SECOND);
	if (strcmp(pFilename, "cheat.blp") == 0) return CacheCheat();
	if (strcmp(pFilename, "coop.blp") == 0) return CacheCoop();
	if (strcmp(pFilename, "coopset.blp") == 0) return CacheCoopSettings();
	if (strcmp(pFilename, "levels.blp") == 0) return CacheLevels();

	if (GetLook() == GAME_FIRST)
	{
		sprintf(filename, PICTURE_FIRST "%s", pFilename);
		if (BackgroundCache(CHBACK, filename, totalDim, iconDim, FALSE)) return TRUE;
	}
	return BackgroundCache(CHBACK, pFilename, totalDim, iconDim, FALSE);
}

// Not in the original: this menu has small pictures of the backgrounds of one game. When the menus
// look like those of the other one, they are moved there.

#define YREGION		58		// position of the columns of small pictures
#define DXREGION	54
#define DYREGION	321

static int table_region_first[] = { 110, 230, 350, -1 };
static int table_region[] = { 88, 188, 288, 388, -1 };

BOOL CPixmap::CacheRegion(int game)
{
	POINT totalDim = { LXIMAGE, LYIMAGE };
	POINT iconDim = { 0, 0 };
	const char* pFilename = (game == GAME_FIRST) ? PICTURE_FIRST "region.blp" : "region.blp";
	const char* pLook = (GetLook() == GAME_FIRST) ? PICTURE_FIRST "region.blp" : "region.blp";
	int* pOld = (GetLook() == GAME_FIRST) ? table_region_first : table_region;
	int* pNew = (game == GAME_FIRST) ? table_region_first : table_region;
	CSurface* pSurface;

	if (GetLook() == game || !BackgroundCache(CHBACK, pLook, totalDim, iconDim, FALSE))
	{
		return BackgroundCache(CHBACK, pFilename, totalDim, iconDim, FALSE);
	}

	pSurface = m_pSurface[CHBACK];
	m_pSurface[CHBACK] = NULL;
	if (!BackgroundCache(CHBACK, pFilename, totalDim, iconDim, FALSE))
	{
		delete pSurface;
		return FALSE;
	}
	for (; *pOld != -1; pOld++)
	{
		pSurface->Cover(RECT(*pOld, YREGION, *pOld + DXREGION, YREGION + DYREGION));
	}
	for (; *pNew != -1; pNew++)
	{
		pSurface->BltFast(*pNew, YREGION, m_pSurface[CHBACK], RECT(*pNew, YREGION, *pNew + DXREGION, YREGION + DYREGION), FALSE);
	}
	delete m_pSurface[CHBACK];
	m_pSurface[CHBACK] = pSurface;
	return TRUE;
}

// Not in the original: there is no picture for the menu of the cheats, this is the one of the
// backgrounds without the small pictures.

BOOL CPixmap::CacheCheat()
{
	POINT totalDim = { LXIMAGE, LYIMAGE };
	POINT iconDim = { 0, 0 };
	int* pPos = table_region;

	if (GetLook() == GAME_FIRST && BackgroundCache(CHBACK, PICTURE_FIRST "region.blp", totalDim, iconDim, FALSE))
	{
		pPos = table_region_first;
	}
	else if (!BackgroundCache(CHBACK, "region.blp", totalDim, iconDim, FALSE)) return FALSE;

	for (; *pPos != -1; pPos++)
	{
		m_pSurface[CHBACK]->Cover(RECT(*pPos, YREGION, *pPos + DXREGION, YREGION + DYREGION));
	}
	return TRUE;
}

// Not in the original: the lobby of a game together. The panel of the map is longer than in the one of a battle, down
// over the small panel below it: there is a list of what the host has chosen.

BOOL CPixmap::CacheCoop()
{
	BOOL		bFirst = (GetLook() == GAME_FIRST);
	RECT		rect = bFirst ? RECT(369, 145, 590, 243) : RECT(371, 155, 592, 243);
	CSurface*	pPart;

	if (!CacheBack("multi.blp")) return FALSE;
	pPart = new CSurface(rect.right - rect.left, rect.bottom - rect.top);
	pPart->BltFast(0, 0, m_pSurface[CHBACK], rect, FALSE);
	m_pSurface[CHBACK]->BltFast(rect.left, rect.top + 71, pPart, RECT(0, 0, rect.right - rect.left, rect.bottom - rect.top), FALSE);
	delete pPart;
	return TRUE;
}

// Not in the original: the settings of the host. It is the picture of the usual settings, with the big panel also at the
// left, over the three small ones.

BOOL CPixmap::CacheCoopSettings()
{
	CSurface*	pBack;
	int			i, j, k, x, y, from;
	static const struct
	{
		BOOL	bRight, bBottom;
		int		size;
	}
	corner[3] = { { FALSE, FALSE, 9 }, { TRUE, FALSE, 6 }, { TRUE, TRUE, 9 } };

	if (!CacheBack("setup.blp")) return FALSE;
	pBack = m_pSurface[CHBACK];
	if (GetLook() == GAME_FIRST)
	{
		pBack->BltFast(26, 64, pBack, RECT(324, 64, 611, 380), FALSE);
		return TRUE;
	}
	pBack->BltFast(40, 64, pBack, RECT(337, 64, 604, 386), FALSE);

	// This panel has its corners cut off. What came along outside of them is replaced by what is next to it.
	for (k = 0; k < 3; k++)
	{
		from = corner[k].bRight ? 307 : 39;
		for (j = 0; j < corner[k].size; j++)
		{
			y = corner[k].bBottom ? 385 - j : 64 + j;
			for (i = 0; i < corner[k].size - j; i++)
			{
				x = corner[k].bRight ? 306 - i : 40 + i;
				pBack->BltFast(x, y, pBack, RECT(from, y, from + 1, y + 1), FALSE);
			}
		}
	}
	return TRUE;
}

// Not in the original: for the small pictures of all levels, both panels of it become a large one. The ends stay as they are.

BOOL CPixmap::CacheLevels()
{
	const int	END = 20;

	if (!CacheCoopSettings()) return FALSE;
	if (GetLook() == GAME_FIRST) m_pSurface[CHBACK]->Widen(RECT(26 + END, 64, 611 - END, 380), 324 + END, 611 - END);
	else m_pSurface[CHBACK]->Widen(RECT(40 + END, 64, 604 - END, 386), 337 + END, 604 - END);
	return TRUE;
}

// Not in the original: loads the background of a level. See game.h for those of the first game.

BOOL CPixmap::CacheDecor(int region)
{
	POINT totalDim = { LXIMAGE, LYIMAGE };
	POINT iconDim = { 0, 0 };
	char filename[52];

	if (g_bFirstLook != (region >= REGION_FIRST)) PaintFlush();	// the lava with another color is the one of the other game
	g_bFirstLook = region >= REGION_FIRST;
	if (region >= REGION_FIRST)
	{
		region -= REGION_FIRST;
		sprintf(filename, PICTURE_FIRST "decor%.3d.blp", region);
		if (HasFirstGame() && BackgroundCache(CHDECOR, filename, totalDim, iconDim, FALSE)) return TRUE;
	}
	sprintf(filename, "decor%.3d.blp", region);
	return BackgroundCache(CHDECOR, filename, totalDim, iconDim, FALSE);
}

// Not in the original: loads a picture with another size, to draw it with DrawIcon.

BOOL CPixmap::CacheSmall(int channel, const char* pFilename, POINT dim)
{
	CSurface* pSmall;

	if (!BackgroundCache(channel, pFilename, dim, dim, FALSE)) return FALSE;

	pSmall = new CSurface(dim.x, dim.y);
	pSmall->Reduce(m_pSurface[channel]);
	delete m_pSurface[channel];
	m_pSurface[channel] = pSmall;
	return TRUE;
}

// Not in the original: makes the pictures for the other colors of Blupi, from those that are already
// loaded. See colors.cpp. If it is not possible, the game goes on without them.

void CPixmap::CacheColors()
{
	CSurface* pSheet[MAXTEAM];
	CSurface* pColor[MAXCOLOR-MAXTEAM];
	int i, channel;

	for (channel = CHBLUPI4; channel <= CHARROW; channel++) Flush(channel);

	for (i = 0; i < MAXTEAM; i++) pSheet[i] = m_pSurface[GetBlupiChannel(i)];
	if (MakeColorSheets(pSheet, pColor))
	{
		for (i = MAXTEAM; i < MAXCOLOR; i++)
		{
			channel = GetBlupiChannel(i);
			m_pSurface[channel] = pColor[i-MAXTEAM];
			m_totalDim[channel] = m_totalDim[CHBLUPI];
			m_iconDim[channel] = m_iconDim[CHBLUPI];
			SetTransparent(channel, RGB(0, 0, 255));
		}
	}

	m_pSurface[CHCOLOR] = MakeColorIcons(m_pSurface[CHBUTTON]);
	m_totalDim[CHCOLOR] = POINT( MAXCOLOR*DIMBUTTONX, ICON_COLORMAX/MAXCOLOR*DIMBUTTONY );
	m_iconDim[CHCOLOR] = POINT( DIMBUTTONX, DIMBUTTONY );
	SetTransparent(CHCOLOR, RGB(0, 0, 255));

	m_pSurface[CHARROW] = MakeColorArrows();
	m_totalDim[CHARROW] = POINT( MAXARROW*DIMARROW, MAXCOLOR*DIMARROW );
	m_iconDim[CHARROW] = POINT( DIMARROW, DIMARROW );
	SetTransparent(CHARROW, RGB(0, 0, 255));
}

// Not in the original: makes the pictures of the items that only own levels have, see custom.cpp. If it is not possible,
// the game goes on without them.

void CPixmap::CacheCustom()
{
	Flush(CHCUSTOM);
	Flush(CHCUSTOMMENU);
	PaintFlush();

	m_pSurface[CHCUSTOM] = MakeCustomIcons(m_pSurface[CHOBJECT], m_pSurface[CHELEMENT]);
	if ( m_pSurface[CHCUSTOM] == NULL )  return;
	m_totalDim[CHCUSTOM] = POINT( m_pSurface[CHCUSTOM]->GetDx(), m_pSurface[CHCUSTOM]->GetDy() );
	m_iconDim[CHCUSTOM]  = POINT( DIMOBJX, DIMOBJY );
	SetTransparent(CHCUSTOM, RGB(0, 0, 255));

	m_pSurface[CHCUSTOMMENU] = MakeCustomMenu(m_pSurface[CHCUSTOM], m_pSurface[CHOBJECT], m_pSurface[CHELEMENT], m_pSurface[CHBLUPI]);
	if ( m_pSurface[CHCUSTOMMENU] == NULL )  return;
	m_totalDim[CHCUSTOMMENU] = POINT( m_pSurface[CHCUSTOMMENU]->GetDx(), DIMBUTTONY );
	m_iconDim[CHCUSTOMMENU]  = POINT( DIMBUTTONX, DIMBUTTONY );
	SetTransparent(CHCUSTOMMENU, RGB(0, 0, 255));
}

BOOL CPixmap::CacheAll(BOOL cache, HWND hWnd, BOOL bFullScreen, BOOL bTrueColor, BOOL bTrueColorDecor, int mouseType, const char* pFilename, int region)
{
	char filename[100];
	char image[12];
	POINT totalDim;
	POINT iconDim;
	RECT rect;
	POINT dim;


	totalDim.x = 640;
	totalDim.y = 480;
	iconDim.x = 0;
	iconDim.y = 0;

	dim.x = LXIMAGE;
	dim.y = LYIMAGE;

	if (cache == FALSE)
	{
		ReleaseAll();  // original: 0x4282b1
		hWnd = m_hWnd;
		bFullScreen = m_bFullScreen;
		bTrueColor = m_bTrueColorBack;
		bTrueColorDecor = m_bTrueColorDecor;
		mouseType = m_mouseType;
	}

	if (Create(hWnd, dim, bFullScreen, mouseType, bTrueColorDecor, bTrueColor) == FALSE)
	{
		return FALSE;
	}

	OutputDebug("Image: init\n");
	if (BackgroundCache(0, "init.blp", totalDim, iconDim, TRUE) == FALSE)
	{
		return FALSE;
	}

	OutputDebug("SavePalette\n");
	SavePalette();
	OutputDebug("InitSysPalette\n");
	InitSysPalette();
	SetDebug(FALSE);  // original: 0x428377

	if (cache == FALSE)
	{
		if (CacheBack(pFilename) == FALSE)
		{
			return FALSE;
		}
	}
	else
	{
		if (GetLook() == GAME_FIRST && CacheBack(pFilename) == FALSE) return FALSE; // not in the original
		// original: 0x42838c, DrawImage(-1, CHBACK, {0, 0, 640, 480}, 1)
		rect.left = 0;
		rect.top = 0;
		rect.right = LXIMAGE;
		rect.bottom = LYIMAGE;
		DrawImage(-1, CHBACK, rect, 1);
		Display();
	}
	totalDim.x = 1024;
	totalDim.y = 1280;
	iconDim.x = 64;
	iconDim.y = 64;
	if (!BackgroundCache(CHOBJECT, "object.blp", totalDim, iconDim, FALSE) )
	{
		return FALSE;
	}
	SetTransparent(CHOBJECT, RGB(0, 0, 255));
	totalDim.x = 960;
	totalDim.y = 1200;
	iconDim.x = 60;
	iconDim.y = 60;
	if (BackgroundCache(CHBLUPI, "blupi000.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHBLUPI, RGB(0, 0, 255));
	totalDim.x = 960;
	totalDim.y = 1200;
	iconDim.x = 60;
	iconDim.y = 60;
	if (BackgroundCache(CHBLUPI1, "blupi001.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHBLUPI1, RGB(0, 0, 255));
	totalDim.x = 960;
	totalDim.y = 1200;
	iconDim.x = 60;
	iconDim.y = 60;
	if (BackgroundCache(CHBLUPI2, "blupi002.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHBLUPI2, RGB(0, 0, 255));
	totalDim.x = 960;
	totalDim.y = 1200;
	iconDim.x = 60;
	iconDim.y = 60;
	if (BackgroundCache(CHBLUPI3, "blupi003.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHBLUPI3, RGB(0, 0, 255));
	totalDim.x = 64;
	totalDim.y = 64;
	iconDim.x = 64;
	iconDim.y = 64;
	if (BackgroundCache(CHTEMP, "temp.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHTEMP, RGB(0, 0, 255));
	totalDim.x = 208;
	totalDim.y = 160;
	iconDim.x = 208;
	iconDim.y = 160;
	if (BackgroundCache(CHMAP, "map.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHMAP, RGB(0, 0, 255));
	totalDim.x = 960;
	totalDim.y = 1200;
	iconDim.x = 60;
	iconDim.y = 60;
	if (BackgroundCache(CHELEMENT, "element.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHELEMENT, RGB(0, 0, 255));
	totalDim.x = 2048;
	totalDim.y = 640;
	iconDim.x = 128;
	iconDim.y = 128;
	if (BackgroundCache(CHEXPLO, "explo.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHEXPLO, RGB(0, 0, 255));
	if (HasFirstGame()) // not in the original
	{
		totalDim.x = 960;
		totalDim.y = 1280;
		iconDim.x = 64;
		iconDim.y = 64;
		BackgroundCache(CHOBJECTFIRST, PICTURE_FIRST "object.blp", totalDim, iconDim, FALSE);
		BackgroundCache(CHELEMENTFIRST, PICTURE_FIRST "element.blp", totalDim, iconDim, FALSE);
		SetTransparent(CHOBJECTFIRST, RGB(0, 0, 255));
		SetTransparent(CHELEMENTFIRST, RGB(0, 0, 255));
	}
	if (CacheDecor(region) == FALSE)
	{
		return FALSE;
	}
	totalDim.x = 240;
	totalDim.y = 1040;
	iconDim.x = 40;
	iconDim.y = 40;
	if (BackgroundCache(CHBUTTON, "button00.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	m_pSurface[CHBUTTON] = DrawOwnIcons(m_pSurface[CHBUTTON]); // not in the original, like the next one
	m_totalDim[CHBUTTON].y = m_pSurface[CHBUTTON]->GetDy();
	SetTransparent(CHBUTTON, RGB(0, 0, 255));
	if (HasFirstGame()) // not in the original
	{
		totalDim.y = 840;
		BackgroundCache(CHBUTTONFIRST, PICTURE_FIRST "button00.blp", totalDim, iconDim, FALSE);
		SetTransparent(CHBUTTONFIRST, RGB(0, 0, 255));
	}
	CacheColors(); // not in the original
	CacheCustom();
	totalDim.x = 124;
	totalDim.y = 88;
	iconDim.x = 124;
	iconDim.y = 22;
	if (BackgroundCache(CHJAUGE, "jauge.blp", totalDim, iconDim, FALSE) == FALSE)
	{
		return FALSE;
	}
	SetTransparent(CHJAUGE, RGB(0, 0, 255));
	totalDim.x = 256;
	totalDim.y = 384;
	iconDim.x = 16;
	iconDim.y = 16;
	if (BackgroundCache(CHTEXT, "text.blp", totalDim, iconDim, FALSE) != FALSE)
	{
		SetTransparent(CHTEXT, RGB(0, 0, 255));
		totalDim.x = 256;
		totalDim.y = 96;
		iconDim.x = 16;
		iconDim.y = 12;
		if (BackgroundCache(CHLITTLE, "little.blp", totalDim, iconDim, FALSE) != FALSE)
		{
			SetTransparent(CHLITTLE, RGB(0, 0, 255));
			Benchmark();
			return TRUE;
		}
		return FALSE;
	}
	return FALSE;
}

int CPixmap::Benchmark()
{
	timeb tstruct;
	int        i, j, t1, t2, time;
	RECT    rect;
	POINT    dest;

	ftime(&tstruct);
	t1 = tstruct.millitm;

	for (j = 0; j < 10; j++)
	{
		dest.x = POSDRAWX;
		dest.y = POSDRAWY;
		rect.left = 29;
		rect.right = 29 + LXIMAGE;
		rect.top = 29;
		rect.bottom = 29 + LYIMAGE;
		DrawPart(-1, CHDECOR, dest, rect, 1);

		dest.x = 13;  // position quelconque non-multiple de 16
		dest.y = 13;
		for (i = 0; i < 120; i++)
		{
			QuickIcon(CHOBJECT, 1, dest);
		}
	}

	ftime(&tstruct);
	t2 = tstruct.millitm;

	if (t1 > t2)  t2 += 1000;
	time = t2 - t1;

	FILE* file = NULL;
	char        string[100];
	sprintf(string, "Benchmark = %d\r\n", time);
	file = fopen("data\\bench.blp", "wb");
	if (file == NULL)  return time;
	fwrite(string, strlen(string), 1, file);
	fclose(file);

	return time;
}


// Purge une image.

void CPixmap::Flush(int channel)
{
	if ( channel < 0 || channel >= MAXIMAGE )  return;
	if (  m_pSurface[channel] == NULL )     return;

	delete m_pSurface[channel];
	m_pSurface[channel] = NULL;
}

// Définition de la couleur transparente.

void CPixmap::SetTransparent(int channel, COLORREF color)
{
	if ( channel < 0 || channel >= MAXIMAGE )  return;
	if (  m_pSurface[channel] == NULL )     return;

	m_pSurface[channel]->SetColorKey(color);
	m_colorSurface[2*channel+0] = color;
	m_colorSurface[2*channel+1] = color;
}

// Définition de la couleur transparente.

void CPixmap::SetTransparent2(int channel, COLORREF color1, COLORREF color2)
{
	if ( channel < 0 || channel >= MAXIMAGE )  return;
	if (  m_pSurface[channel] == NULL )     return;

	m_pSurface[channel]->SetColorKey(color1);  // DirectDraw only used the first one
	m_colorSurface[2*channel+0] = color1;
	m_colorSurface[2*channel+1] = color2;
}


// Modifie la région de clipping.

void CPixmap::SetClipping(RECT clip)
{
	m_clipRect.left   = clip.left;
	m_clipRect.top    = clip.top;
	m_clipRect.right  = clip.right;
	m_clipRect.bottom = clip.bottom;
}

// Retourne la région de clipping.

RECT CPixmap::GetClipping()
{
	return m_clipRect;
}


// Teste si un point fait partie d'une icône.
//decomp: Rough rewritten code, might need improvement




// Dessine une partie d'image rectangulaire.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::DrawIcon(int chDst, int channel, int rank, POINT pos,
					   int mode, BOOL bMask)
{
	int			nbx, nby;
	RECT		rect;
	BOOL		bOK;
	COLORREF	oldColor1, oldColor2;

	channel = GetExistingChannel(channel);
	if (FirstGameIcon(&channel, &rank, &rect, &pos))
	{
		// not in the original
	}
	else if (channel == CHOBJECT)
	{
		if (table_icon_object[0] <= rank) return FALSE;
		rect.left = table_icon_object[rank * 6 + 0 + 1];
		rect.top = table_icon_object[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_object[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_object[rank * 6 + 5 + 1];
		pos.x += table_icon_object[rank * 6 + 2 + 1];
		pos.y += table_icon_object[rank * 6 + 3 + 1];
	}
	else if (channel == CHELEMENT)
	{
		if (table_icon_element[0] <= rank) return FALSE;
		rect.left = table_icon_element[rank * 6 + 0 + 1];
		rect.top = table_icon_element[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_element[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_element[rank * 6 + 5 + 1];
		pos.x += table_icon_element[rank * 6 + 2 + 1];
		pos.y += table_icon_element[rank * 6 + 3 + 1];
	}
	else if (IsBlupiChannel(channel))
	{
		if (table_icon_blupi[0] <= rank) return FALSE;
		rect.left = table_icon_blupi[rank * 6 + 0 + 1];
		rect.top = table_icon_blupi[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_blupi[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_blupi[rank * 6 + 5 + 1];
		pos.x += table_icon_blupi[rank * 6 + 2 + 1];
		pos.y += table_icon_blupi[rank * 6 + 3 + 1];
	}
	else if (channel == CHEXPLO)
	{
		if (table_icon_explo[0] <= rank) return FALSE;
		rect.left = table_icon_explo[rank * 6 + 0 + 1];
		rect.top = table_icon_explo[rank * 6 + 1 + 1];
		rect.right = rect.left + table_icon_explo[rank * 6 + 4 + 1];
		rect.bottom = rect.top + table_icon_explo[rank * 6 + 5 + 1];
		pos.x += table_icon_explo[rank * 6 + 2 + 1];
		pos.y += table_icon_explo[rank * 6 + 3 + 1];
	}
	else
	{
		if (channel < 0 || channel >= MAXIMAGE) return FALSE;
		if (m_pSurface[channel] == NULL) return FALSE;
		if (m_iconDim[channel].x == 0 ||
			m_iconDim[channel].y == 0) return FALSE;

		nbx = m_totalDim[channel].x / m_iconDim[channel].x;
		nby = m_totalDim[channel].y / m_iconDim[channel].y;

		if (rank < 0 || rank >= nbx * nby) return FALSE;

		rect.left = (rank%nbx)*m_iconDim[channel].x;
		rect.top = (rank / nbx)*m_iconDim[channel].y;
		rect.right = rect.left + m_iconDim[channel].x;
		rect.bottom = rect.top + m_iconDim[channel].y;
	}

	oldColor1 = m_colorSurface[2*channel+0];
	oldColor2 = m_colorSurface[2*channel+1];
	if ( bMask )  SetTransparent(channel, RGB(255,0,0));  // original: 0x429a0b pushes 0x0000FF
	bOK = BltFast(chDst, channel, pos, rect, mode);
	if ( bMask )  SetTransparent2(channel, oldColor1, oldColor2);

	return bOK;
}

// Dessine une partie d'image rectangulaire.
// Les modes sont 0=transparent, 1=opaque.
//
// Correspondances in,out :
//	 0,0	 2,1	...
//	 1,16	 3,17
//
//	32,32	34,33
//	33,48	35,49

BOOL CPixmap::DrawIconDemi(int chDst, int channel, int rank, POINT pos,
						   int mode, BOOL bMask)
{
	int			nbx, nby;
	RECT		rect;
	BOOL		bOK;
	COLORREF	oldColor1, oldColor2;

	if ( channel < 0 || channel >= MAXIMAGE )  return FALSE;
	if (  m_pSurface[channel] == NULL )     return FALSE;

	if ( m_iconDim[channel].x == 0 ||
		 m_iconDim[channel].y == 0 )  return FALSE;

	nbx = m_totalDim[channel].x /  m_iconDim[channel].x;
	nby = m_totalDim[channel].y / (m_iconDim[channel].y/2);

	rank = (rank/32)*32+((rank%32)/2)+((rank%2)*16);

	if ( rank < 0 || rank >= nbx*nby )  return FALSE;

	rect.left   = (rank%nbx)* m_iconDim[channel].x;
	rect.top    = (rank/nbx)*(m_iconDim[channel].y/2);
	rect.right  = rect.left + m_iconDim[channel].x;
	rect.bottom = rect.top  +(m_iconDim[channel].y/2);

	oldColor1 = m_colorSurface[2*channel+0];
	oldColor2 = m_colorSurface[2*channel+1];
	if ( bMask )  SetTransparent(channel, RGB(255,255,255));  // blanc
	bOK = BltFast(chDst, channel, pos, rect, mode);
	if ( bMask )  SetTransparent2(channel, oldColor1, oldColor2);

	return bOK;
}

// Dessine une partie d'image rectangulaire.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::DrawIconPart(int chDst, int channel, int rank, POINT pos,
						   int startY, int endY,
						   int mode, BOOL bMask)
{
	int			nbx, nby;
	RECT		rect;
	BOOL		bOK;
	COLORREF	oldColor1, oldColor2;

	if ( channel < 0 || channel >= MAXIMAGE )  return FALSE;
	if (  m_pSurface[channel] == NULL )     return FALSE;

	if ( m_iconDim[channel].x == 0 ||
		 m_iconDim[channel].y == 0 )  return FALSE;

	nbx = m_totalDim[channel].x / m_iconDim[channel].x;
	nby = m_totalDim[channel].y / m_iconDim[channel].y;

	if ( rank < 0 || rank >= nbx*nby )  return FALSE;

	rect.left   = (rank%nbx)*m_iconDim[channel].x;
	rect.top    = (rank/nbx)*m_iconDim[channel].y;
	rect.right  = rect.left + m_iconDim[channel].x;
	rect.bottom = rect.top  + endY;

	pos.y    += startY;
	rect.top += startY;

	oldColor1 = m_colorSurface[2*channel+0];
	oldColor2 = m_colorSurface[2*channel+1];
	if ( bMask )  SetTransparent(channel, RGB(255,255,255));  // blanc
	bOK = BltFast(chDst, channel, pos, rect, mode);
	if ( bMask )  SetTransparent2(channel, oldColor1, oldColor2);

	return bOK;
}

// Dessine une partie d'image n'importe où.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::DrawPart(int chDst, int channel, POINT dest, RECT rect,
					   int mode, BOOL bMask)
{
	BOOL		bOK;
	COLORREF	oldColor1, oldColor2;

	if ( channel < 0 || channel >= MAXIMAGE )  return FALSE;
	if (  m_pSurface[channel] == NULL )     return FALSE;

	oldColor1 = m_colorSurface[2*channel+0];
	oldColor2 = m_colorSurface[2*channel+1];
	if ( bMask )  SetTransparent(channel, RGB(255,0,0));  // original: 0x429ac1 pushes 0x0000FF
	bOK = BltFast(chDst, channel, dest, rect, mode);
	if ( bMask )  SetTransparent2(channel, oldColor1, oldColor2);

	return bOK;
}

// Dessine une partie d'image rectangulaire.
// Les modes sont 0=transparent, 1=opaque.

BOOL CPixmap::DrawImage(int chDst, int channel, RECT rect, int mode)
{
	POINT		dst;
	BOOL		bOK;

	if ( channel < 0 || channel >= MAXIMAGE )  return FALSE;
	if (  m_pSurface[channel] == NULL )     return FALSE;

	dst.x = rect.left;
	dst.y = rect.top;

	bOK = BltFast(chDst, channel, dst, rect, mode);

	if ( !bOK )  return FALSE;

	if ( channel == CHBACK )
	{
		MouseBackSave();  // sauve ce qui sera sous la souris
		m_bBackDisplayed = FALSE;
	}

	return TRUE;
}


// Construit une icône en utilisant un masque.

BOOL CPixmap::BuildIconMask(int channelMask, int rankMask,
							int channel, int rankSrc, int rankDst)
{
	int			nbx, nby;
	POINT		posDst;
	RECT		rect;
	BOOL		bOK;

	if ( channel < 0 || channel >= MAXIMAGE )  return FALSE;
	if (  m_pSurface[channel] == NULL )     return FALSE;

	if ( m_iconDim[channel].x == 0 ||
		 m_iconDim[channel].y == 0 )  return FALSE;

	nbx = m_totalDim[channel].x / m_iconDim[channel].x;
	nby = m_totalDim[channel].y / m_iconDim[channel].y;

	if ( rankSrc < 0 || rankSrc >= nbx*nby )  return FALSE;
	if ( rankDst < 0 || rankDst >= nbx*nby )  return FALSE;

	rect.left   = (rankSrc%nbx)*m_iconDim[channel].x;
	rect.top    = (rankSrc/nbx)*m_iconDim[channel].y;
	rect.right  = rect.left + m_iconDim[channel].x;
	rect.bottom = rect.top  + m_iconDim[channel].y;
	posDst.x    = (rankDst%nbx)*m_iconDim[channel].x;
	posDst.y    = (rankDst/nbx)*m_iconDim[channel].y;
	bOK = BltFast(m_pSurface[channel], channel, posDst, rect, 1);
	if ( !bOK )  return FALSE;

	if ( m_iconDim[channelMask].x == 0 ||
		 m_iconDim[channelMask].y == 0 )  return FALSE;

	nbx = m_totalDim[channelMask].x / m_iconDim[channelMask].x;
	nby = m_totalDim[channelMask].y / m_iconDim[channelMask].y;

	if ( rankMask < 0 || rankMask >= nbx*nby )  return FALSE;

	rect.left   = (rankMask%nbx)*m_iconDim[channelMask].x;
	rect.top    = (rankMask/nbx)*m_iconDim[channelMask].y;
	rect.right  = rect.left + m_iconDim[channelMask].x;
	rect.bottom = rect.top  + m_iconDim[channelMask].y;
	bOK = BltFast(m_pSurface[channel], channelMask, posDst, rect, 0);
	if ( !bOK )  return FALSE;

	return TRUE;
}


// Affiche le pixmap à l'écran.
// Retourne FALSE en cas d'erreur.

BOOL CPixmap::Display()
{
	RECT		rect;

	m_bBackDisplayed = TRUE;
	SetRectEmpty(&m_rectMouse);
	m_timeDisplay = timeGetTime();

	SetRect(&rect, 0, 0, m_dim.x/m_shrink, m_dim.y/m_shrink);
	MouseAlone();
	return m_pScreen->Display(m_pSurfaceBack, rect, m_pSurfaceHud);
}

// Not in the original: waits until the screen can take the next picture, if this is possible.

BOOL CPixmap::WaitTurn()
{
	return m_pScreen != NULL && m_pScreen->WaitTurn();
}

// Not in the original: tells the screen that a film begins (before it is opened) or ends.

void CPixmap::SetFilm(BOOL bFilm)
{
	if ( m_pScreen == NULL )  return;
	m_pScreen->SetFilm(bFilm);
	if ( bFilm )  Redisplay();
}

// Shows the same picture again, after a change of the window.

BOOL CPixmap::Redisplay()
{
	if ( m_pScreen == NULL || !m_bBackDisplayed )  return FALSE;

	return Display();
}

// Shows the last movements of the mouse, between two pictures of the game. They are grouped,
// because the mouse can send many more messages than the screen can show.
// Returns the time to wait before the next call, in milliseconds.

DWORD CPixmap::DisplayMouse()
{
	RECT		rect;
	DWORD		time;

	if ( IsRectEmpty(&m_rectMouse) )  return INFINITE;

	time = timeGetTime() - m_timeDisplay;
	if ( time < 5 )  return 5 - time;

	rect = m_rectMouse;
	SetRect(&rect, FarDiv(rect.left, m_shrink), FarDiv(rect.top, m_shrink), FarDiv(rect.right, m_shrink)+1, FarDiv(rect.bottom, m_shrink)+1);
	SetRectEmpty(&m_rectMouse);
	m_timeDisplay = timeGetTime();
	MouseAlone();
	if ( m_bBackDisplayed )  m_pScreen->Display(m_pSurfaceBack, rect, m_pSurfaceHud);
	return INFINITE;
}


// Positionne la souris et change le lutin.

void CPixmap::SetMousePosSprite(POINT pos, int sprite, BOOL bDemoPlay)
{
	if ( m_mousePos.x == pos.x &&
		 m_mousePos.y == pos.y &&
		 m_mouseSprite == sprite )  return;

	m_mousePos    = pos;
	m_mouseSprite = sprite;
	MouseHotSpot();

	if ( !bDemoPlay )
	{
		MouseUpdate();
	}
}

/*
// Positionne la souris.

void CPixmap::SetMousePos(POINT pos, BOOL bDemoPlay)
{
	if ( m_mousePos.x == pos.x &&
		 m_mousePos.y == pos.y )  return;

	m_mousePos = pos;

	if ( !bDemoPlay )
	{
		MouseUpdate();
	}
}
*/

// Change le lutin de la souris.

void CPixmap::SetMouseSprite(int sprite, BOOL bDemoPlay)
{
	if ( m_mouseSprite == sprite )  return;

	m_mouseSprite = sprite;
	MouseHotSpot();

	if ( !bDemoPlay )
	{
		MouseUpdate();
	}
}

// Montre ou cache la souris.

void CPixmap::MouseShow(BOOL bShow)
{
	m_bMouseShow = bShow;
}

// Met à jour le dessin de la souris.

void CPixmap::MouseUpdate()
{
	RECT	oldRect, newRect, rcRect;

	if ( m_pSurface[CHELEMENT] == NULL )  return;
	if ( m_mouseType != MOUSETYPEGRA )  return;
	if ( m_mouseSprite == SPRITE_EMPTY )  return;
	if (m_mouseSprite == SPRITE_DISABLE)  return;
	if ( !m_bMouseShow )  return;

	oldRect.left   = m_mouseBackPos.x;
	oldRect.top    = m_mouseBackPos.y;
	oldRect.right  = m_mouseBackPos.x + DIMBLUPIX;
	oldRect.bottom = m_mouseBackPos.y + DIMBLUPIY;

	newRect.left   = m_mousePos.x - m_mouseHotSpot.x;
	newRect.top    = m_mousePos.y - m_mouseHotSpot.y;
	newRect.right  = newRect.left + DIMBLUPIX;
	newRect.bottom = newRect.top  + DIMBLUPIY;

	BOOL	bHud = (m_bMouseBack && m_bMouseBackHud) || (IsMouseHud() && !IsMouseAlone());

	MouseBackRestore();  // enlève la souris dans m_pSurfaceBack
	MouseBackDraw();     // dessine la souris dans m_pSurfaceBack

	if ( bHud ) // not in the original: this layer is only shown again with the whole picture
	{
		SetRect(&m_rectMouse, 0, 0, m_dim.x, m_dim.y);
	}
	else if ( IsMouseAlone() ) // nothing in the other layers has changed, but they must be shown again
	{
		SetRect(&rcRect, 0, 0, 1, 1);
		MouseQuickDraw(rcRect);
	}
	else if ( m_bBackDisplayed )
	{
		if ( IntersectRect(&rcRect, &oldRect, &newRect) )
		{
			UnionRect(&rcRect, &oldRect, &newRect);
			MouseQuickDraw(rcRect);
		}
		else
		{
			MouseQuickDraw(oldRect);
			MouseQuickDraw(newRect);
		}
	}
}

// Dessine rapidement la souris dans l'écran.
// Il s'agit en fait de dessiner un petit morceau rectangulaire
// de m_pSurfaceBack dans l'écran (see DisplayMouse).

BOOL CPixmap::MouseQuickDraw(RECT rect)
{
	UnionRect(&m_rectMouse, &m_rectMouse, &rect);
	return TRUE;
}

// Invalide la copie sous la souris.

void CPixmap::MouseInvalidate()
{
	m_bMouseBack = FALSE;
}

// Enlève la souris dans m_pSurfaceBack.

void CPixmap::MouseBackClear()
{
	if ( m_mouseType != MOUSETYPEGRA || m_mouseSprite == SPRITE_DISABLE)  return;
	MouseBackRestore();  // enlève la souris dans m_pSurfaceBack
}

// Not in the original: the mouse is drawn above the counters and what else is in their layer, if there is one. It has
// the same size there as in the menus. In the editor, it has a layer of its own (bAlone). So it is always as large as the
// buttons: also if the level is smaller, and if there is a box, whose pixels are larger.

void CPixmap::SetMouseHud(BOOL bHud, BOOL bAlone)
{
	m_bMouseHud   = bHud;
	m_bMouseAlone = bAlone;
}

BOOL CPixmap::IsMouseHud()
{
	return m_bMouseHud && m_pSurfaceHud != NULL && IsHud();
}

BOOL CPixmap::IsMouseAlone()
{
	return m_bMouseAlone && IsMouseHud();
}

// Tells the screen where the layer of the mouse is, before a picture is shown.

void CPixmap::MouseAlone()
{
	RECT	rect, icon;
	POINT	pos = { 0, 0 };
	int		size = max(GetToolsZoom()/m_shrink, 1);

	if ( !IsMouseAlone() || m_pSurface[CHELEMENT] == NULL || m_mouseType != MOUSETYPEGRA || !m_bMouseShow ||
		 m_mouseSprite == SPRITE_EMPTY || m_mouseSprite == SPRITE_DISABLE || m_mouseSprite == SPRITE_WAIT )
	{
		SetRectEmpty(&rect);
		m_pScreen->SetMouse(NULL, rect);
		return;
	}

	if ( m_pSurfaceAlone == NULL )  m_pSurfaceAlone = new CSurface(DIMOBJX, DIMOBJY);
	if ( m_pSurfaceAlone->GetDx() != 0 )
	{
		m_pSurfaceAlone->Clear();
		MouseRectSprite(&icon, &pos);
		BltFast(m_pSurfaceAlone, CHELEMENT, pos, icon, 0);
	}
	rect.left   = m_mousePos.x/m_shrink - m_mouseHotSpot.x*size;
	rect.top    = m_mousePos.y/m_shrink - m_mouseHotSpot.y*size;
	rect.right  = rect.left + DIMOBJX*size;
	rect.bottom = rect.top  + DIMOBJY*size;
	m_pScreen->SetMouse(m_pSurfaceAlone, rect);
}

// Dessine la souris dans m_pSurfaceBack.

void CPixmap::MouseBackDraw()
{
	POINT	dst;
	RECT	rcRect;
	CSurface*	pDst = IsMouseHud() ? m_pSurfaceHud : m_pSurfaceBack; // original: always m_pSurfaceBack, and its size
	POINT	dim;

	if ( m_pSurface[CHELEMENT] == NULL )  return;
	if ( m_mouseType != MOUSETYPEGRA )  return;
	if ( m_mouseSprite == SPRITE_EMPTY || m_mouseSprite == SPRITE_DISABLE)  return;
	if ( !m_bMouseShow )  return;

	MouseBackSave();  // sauve ce qui sera sous la souris
	if ( IsMouseAlone() )  return; // not in the original

	dim.x = pDst->GetDx();
	dim.y = pDst->GetDy();
	dst = m_mouseBackPos;
	MouseRectSprite(&rcRect, &dst);

	if ( dst.x < 0 )
	{
		rcRect.left -= dst.x;
		dst.x = 0;
	}
	if ( dst.x + rcRect.right - rcRect.left > dim.x )
	{
		rcRect.right -= (dst.x + rcRect.right - rcRect.left)-dim.x;
	}
	if ( dst.y < 0 )
	{
		rcRect.top -= dst.y;
		dst.y = 0;
	}
	if ( dst.y + rcRect.bottom - rcRect.top > dim.y )
	{
		rcRect.bottom -= (dst.y + rcRect.bottom - rcRect.top)-dim.y;
	}

	// Dessine le lutin dans m_pSurfaceBack.
	BltFast(pDst, CHELEMENT, dst, rcRect, 0);
}

// Sauve le fond sous la souris.
// m_pSurfaceMouse <- m_pSurfaceBack

void CPixmap::MouseBackSave()
{
	POINT		dst;
	POINT		pos;
	CSurface*	pSrc;
	RECT		rcRect;

	if ( m_pSurface[CHELEMENT] == NULL )  return;
	if ( m_mouseType != MOUSETYPEGRA )  return;
	if ( m_mouseSprite == SPRITE_EMPTY || m_mouseSprite == SPRITE_DISABLE)  return;
	if ( !m_bMouseShow )  return;

	m_bMouseBackHud = IsMouseHud(); // not in the original
	if ( IsMouseAlone() ) // nothing is below it
	{
		m_bMouseBack = m_bMouseBackHud = FALSE;
		return;
	}
	pSrc = m_bMouseBackHud ? m_pSurfaceHud : m_pSurfaceBack;
	pos  = m_bMouseBackHud ? ViewToHud(m_mousePos) : m_mousePos;

	m_mouseBackPos.x = pos.x - m_mouseHotSpot.x;
	m_mouseBackPos.y = pos.y - m_mouseHotSpot.y;
	m_bMouseBack = TRUE;

	dst.x = 0;
	dst.y = 0;

	rcRect.left   = m_mouseBackPos.x;
	rcRect.top    = m_mouseBackPos.y;
	rcRect.right  = m_mouseBackPos.x + DIMBLUPIX;
	rcRect.bottom = m_mouseBackPos.y + DIMBLUPIY;

	if ( rcRect.left < 0 )
	{
		dst.x -= rcRect.left;
		rcRect.left = 0;
	}
	if ( rcRect.right > pSrc->GetDx() )
	{
		rcRect.right = pSrc->GetDx();
	}
	if ( rcRect.top < 0 )
	{
		dst.y -= rcRect.top;
		rcRect.top = 0;
	}
	if ( rcRect.bottom > pSrc->GetDy() )
	{
		rcRect.bottom = pSrc->GetDy();
	}

	m_pSurfaceMouse->BltFast(dst.x, dst.y, pSrc, rcRect, FALSE);
}

// Restitue le fond sous la souris.
// m_pSurfaceBack <- m_pSurfaceMouse

void CPixmap::MouseBackRestore()
{
	POINT		dst;
	RECT		rcRect;
	CSurface*	pDst = (m_bMouseBackHud && m_pSurfaceHud != NULL) ? m_pSurfaceHud : m_pSurfaceBack; // not in the original

	if ( m_pSurface[CHELEMENT] == NULL )  return;
	if ( !m_bMouseBack )  return;

	dst.x = m_mouseBackPos.x;
	dst.y = m_mouseBackPos.y;

	rcRect.left   = 0;
	rcRect.top    = 0;
	rcRect.right  = DIMBLUPIX;
	rcRect.bottom = DIMBLUPIY;

	if ( dst.x < 0 )
	{
		rcRect.left -= dst.x;
		dst.x = 0;
	}
	if ( dst.x+ rcRect.right - rcRect.left > pDst->GetDx() )
	{
		rcRect.right -= (dst.x+ rcRect.right - rcRect.left)-pDst->GetDx();
	}
	if ( dst.y < 0 )
	{
		rcRect.top -= dst.y;
		dst.y = 0;
	}
	if ( dst.y+DIMBLUPIY > pDst->GetDy() )  // original: 0x42a1b1
	{
		rcRect.bottom = pDst->GetDy()-dst.y;
	}

	pDst->BltFast(dst.x, dst.y, m_pSurfaceMouse, rcRect, FALSE);
}

// Retourne le rectangle correspondant au sprite
// de la souris dans CHBLUPI.

void CPixmap::MouseRectSprite(RECT *rect, POINT *offset)
{
	int		rank, nbx;
	RECT	rcRect;

	rank = 37;
	if ( m_mouseSprite == SPRITE_POINTER )  rank = 38;
	if ( m_mouseSprite == SPRITE_WAIT )  rank = 39;

	rect->left = table_icon_element[rank * 6 + 0 + 1];
	rect->right = rect->left + table_icon_element[rank * 6 + 4 + 1];
	rect->top = table_icon_element[rank * 6 + 1 + 1];
	rect->bottom = rect->top + table_icon_element[rank * 6 + 5 + 1];
	offset->x += table_icon_element[rank * 6 + 2 + 1];
	offset->y += table_icon_element[rank * 6 + 3 + 1];

	return;
}

// Initialise le hot spot selon le sprite en cours.

void CPixmap::MouseHotSpot()
{
	int		rank;

	static int table_mouse_hotspot[4*2] =
	{
		25, 0,
		30, 30,		// SPRITE_ARROW
		20, 15,		// SPRITE_POINTER
		30, 30,		// SPRITE_EMPTY
	};

	rank = m_mouseSprite;
	if ( rank >= 4 && rank <= SPRITE_WAIT )
	{
		// The table of the original has only 4 entries as well. It reads the file names that
		// follow in memory, so SPRITE_WAIT has a huge hot spot and is never visible.
		m_mouseHotSpot.x = 100000;
		m_mouseHotSpot.y = 100000;
	}
	else if ( rank >= SPRITE_ARROW && rank < 4 )
	{
		m_mouseHotSpot.x = table_mouse_hotspot[rank*2+0];
		m_mouseHotSpot.y = table_mouse_hotspot[rank*2+1];
	}
	else
	{
		m_mouseHotSpot.x = 0;
		m_mouseHotSpot.y = 0;
	}
}


static inline BOOL IsBlupiChannel(int channel)
{
	return channel == CHBLUPI || channel == CHBLUPI1 || channel == CHBLUPI2 || channel == CHBLUPI3 ||
		(channel >= CHBLUPI4 && channel <= CHBLUPI7);
}