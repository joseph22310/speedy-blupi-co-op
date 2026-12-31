// BuildView.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildtour.h"
#include "buildview.h"
#include "def.h"
#include "event.h"
#include "mapfile.h"
#include "joint.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "screen.h"
#include "settings.h"
#include "text.h"
#include "view.h"

// See buildview.h. Both are as large as the buttons, and they aren't there while a menu or a panel needs the room.

#define CORNERTOP		4
#define CORNERDX		150			// not more than this
#define CORNERDY		110
#define CORNEREDGE		4
#define CORNERSLOW		20			// ms. A level that needs more is only drawn again when he has stopped building for a moment...
#define CORNERREST		700			// ...as long as this
#define CORNERLOAD		20			// 1/20 of the time is for the map

#define STATUSLEFT		60
#define STATUSDX		620			// not more than this
#define STATUSDY		18
#define STATUSRIGHT		10			// to the buttons
#define STATUSEDGE		8
#define STATUSCELL		136			// for the place of the mouse, more in a large level
#define STATUSNAME		90			// so much should be left for what is there
#define STATUSCOUNT		74			// for the number of the objects
#define SLIDERDX		72
#define SLIDERSTEP		14			// for the signs at its ends
#define SLIDERNUMBER	16
#define KNOBDX			6

static RECT		g_corner = { 0, 0, 0, 0 };		// empty while it isn't there
static double	g_cell = 0;
static POINT	g_dim = { 0, 0 };				// of the small picture
static POINT	g_level = { 0, 0 };				// the level had this size then
static DWORD	g_number = 0;
static int		g_change = -1, g_seen = -1;		// CDecor::UndoGetChange
static DWORD	g_since = 0, g_made = 0;
static int		g_time = 0;						// that long it has taken
static BOOL		g_bGo = FALSE;					// the mouse moves the view

static RECT		g_status = { 0, 0, 0, 0 };
static RECT		g_slider;
static BOOL		g_bSlide = FALSE;
static int		g_slideX, g_slideStep;			// the mouse was here then (in the window), and the zoom was this one
static double	g_slideWay;						// from one zoom to the next one, in the window
static int		g_wheel = 0;

static RECT		g_chip = { 0, 0, 0, 0 };		// which layers are hidden or locked: a click opens their window
static RECT		g_picture;			// the same for a picture that is being made, see buildpicture.cpp

BOOL CornerIsOn()
{
	return GetSetting(SET_BUILDCORNER) == TRUE;
}

BOOL StatusIsOn()
{
	return GetSetting(SET_BUILDSTATUS) == TRUE;
}

int CornerGetBottom()
{
	return IsRectEmpty(&g_corner) ? 0 : g_corner.bottom;
}

void ViewReset()
{
	SetRectEmpty(&g_corner);
	SetRectEmpty(&g_status);
	g_change = -1;
	g_bGo = g_bSlide = FALSE;
}

BOOL ViewHasMouse(POINT pos)
{
	if ( g_build.panel != PANEL_NONE )  return FALSE;
	pos = ViewToTools(pos);
	return PtInRect(&g_corner, pos) || PtInRect(&g_chip, pos) || PtInRect(&g_picture, pos) || PtInRect(&g_status, pos);
}

// For the tutorial. value: a cell of the level, or how many steps from the middle of the slider to one of its signs.

BOOL ViewGetSpot(int spot, POINT value, POINT* pPos)
{
	POINT	pos;

	if ( g_build.panel != PANEL_NONE )  return FALSE;
	if ( spot == SPOT_CORNER && !IsRectEmpty(&g_corner) )
	{
		pos = POINT(g_corner.left+CORNEREDGE+(int)((value.x+0.5)*g_cell), g_corner.top+CORNEREDGE+(int)((value.y+0.5)*g_cell));
	}
	else if ( spot == SPOT_ZOOM && !IsRectEmpty(&g_status) )
	{
		pos = POINT((g_slider.left+g_slider.right)/2+value.x*(SLIDERDX+SLIDERSTEP)/2, (g_status.top+g_status.bottom)/2);
	}
	else  return FALSE;
	*pPos = ViewToHud(ToolsToView(pos));
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The corner map

static BOOL IsDue(DWORD number, int change)
{
	DWORD	now = GetTickCount();

	if ( change != g_seen )
	{
		g_seen  = change;
		g_since = now;
	}
	if ( g_change == -1 || number != g_number || g_level.x != g_celX || g_level.y != g_celY )  return TRUE;
	if ( change == g_change || (int)(now-g_made) < g_time*CORNERLOAD )  return FALSE;
	return g_time < CORNERSLOW || (int)(now-g_since) >= CORNERREST;
}

void CEvent::CornerDraw()
{
	int		change = m_pDecor->UndoGetChange(), right = GetButtonPos(GetButtonIndex(WM_PHASE_INFO)).x+DIMBUTTONX+2;
	DWORD	number = m_pDecor->GetLevelNumber(), start = GetTickCount();
	RECT	rect;

	if ( IsDue(number, change) )
	{
		BuildMapRead(THUMBCORNER, CORNERDX, CORNERDY, &g_cell);
		g_dim    = BuildMapGetDim(g_cell);
		g_number = number;
		g_change = change;
		g_level  = POINT(g_celX, g_celY);
		g_made   = GetTickCount();
		g_time   = g_made-start;
	}
	g_corner = RECT(right-g_dim.x-2*CORNEREDGE, CORNERTOP, right, CORNERTOP+g_dim.y+2*CORNEREDGE);
	m_pPixmap->HudCut(g_corner);
	m_pPixmap->DrawPanel(g_corner, COLOREDGE, 250);
	rect = RECT(g_corner.left+CORNEREDGE, g_corner.top+CORNEREDGE, g_corner.right-CORNEREDGE, g_corner.bottom-CORNEREDGE);
	m_pPixmap->ThumbDraw(THUMBCORNER, POINT(rect.left, rect.top));
	BuildMapMarks(POINT(rect.left, rect.top), g_cell, 2);
}

void CEvent::CornerGo(POINT pos)
{
	if ( g_cell <= 0 )  return;
	pos.x = min(max((int)((pos.x-g_corner.left-CORNEREDGE)/g_cell), 0), g_celX-1);
	pos.y = min(max((int)((pos.y-g_corner.top -CORNEREDGE)/g_cell), 0), g_celY-1);
	m_pDecor->BuildLookAt(pos);
}

/////////////////////////////////////////////////////////////////////////////
// The status line

static void DrawFit(CPixmap* pPixmap, int left, int right, int y, char* pText, int font)
{
	if ( right > left )  SideDrawFit(pPixmap, POINT(left, y), pText, right-left, font);
}

static int SliderGetPlace(int step, int nb)
{
	return KNOBDX/2+((nb > 1) ? step*(SLIDERDX-KNOBDX)/(nb-1) : (SLIDERDX-KNOBDX)/2);
}

// So much room does the place of the mouse need, wherever it is in this level: what comes next doesn't move then.

static int GetPlaceWidth(const char* pFormat)
{
	char	text[200], *p;

	sprintf(text, pFormat, g_celX-1, g_celY-1, g_celX*DIMOBJX-1, g_celY*DIMOBJY-1);
	for ( p=text ; *p!=0 ; p++ )  if ( *p >= '0' && *p <= '9' )  *p = '0';		// a wide one
	return max(GetTextWidth(text, FONTLITTLE)+12, (strstr(pFormat, "   ") != NULL) ? STATUSCELL : 0);
}

void CEvent::StatusDraw()
{
	POINT	mouse = BuildGetMouse(), place = m_pDecor->GetPosView()+mouse, dim = GetToolsDim();
	BuildItem	item;
	char	text[200], format[100];
	int		right = min(GetButtonPos(GetButtonIndex(WM_BUILDTOOLS)).x-STATUSRIGHT, STATUSLEFT+STATUSDX), bottom = dim.y-4, y, x, i, nb, now, name;
	RECT	rect;
	BOOL	bHere = !MouseOnButton(mouse) && place.x >= 0 && place.y >= 0 && place.x < g_celX*DIMOBJX && place.y < g_celY*DIMOBJY && m_pDecor->ViewHasPos(mouse);

	if ( TourIsOn() )  bottom = min(bottom, (int)ViewToTools(POINT(0, TourGetRoom(g_viewDim.y, FALSE))).y-4);
	g_status = RECT(STATUSLEFT, bottom-STATUSDY, right, bottom);
	m_pPixmap->HudCut(g_status);
	m_pPixmap->DrawPanel(g_status, COLOREDGE, 250);
	y = g_status.top+3;

	// The zoom
	nb = ZoomGetSteps(&now);
	g_slider = RECT(right-STATUSEDGE-SLIDERNUMBER-SLIDERSTEP-SLIDERDX, g_status.top, right-STATUSEDGE-SLIDERNUMBER-SLIDERSTEP, g_status.bottom);
	rect = RECT(g_slider.left, y+5, g_slider.right, y+7);
	m_pPixmap->FillPart(rect, RGB(112, 102, 82));
	for ( i=0 ; i<nb ; i++ )
	{
		x = g_slider.left+SliderGetPlace(i, nb);
		m_pPixmap->FillPart(RECT(x, y+3, x+1, y+9), RGB(112, 102, 82));
	}
	x = g_slider.left+SliderGetPlace(now, nb)-KNOBDX/2;
	m_pPixmap->FillPart(RECT(x, y, x+KNOBDX, y+12), (g_bSlide || PtInRect(&g_slider, ViewToTools(mouse))) ? RGB(255, 255, 255) : (nb > 1) ? COLOREDGE : RGB(112, 102, 82));
	DrawText(m_pPixmap, POINT(g_slider.left-SLIDERSTEP+3, y), (char*)"-", FONTLITTLE);
	DrawText(m_pPixmap, POINT(g_slider.right+5, y), (char*)"+", FONTLITTLE);
	sprintf(text, "%d", GetZoomNumber());
	DrawText(m_pPixmap, POINT(right-STATUSEDGE-GetTextWidth(text, FONTLITTLE), y), text, FONTLITTLE);
	right = g_slider.left-SLIDERSTEP-6;

	// How many objects there are
	LoadString(TX_BUILDCOUNT, format, sizeof(format));
	sprintf(text, format, m_pDecor->BuildCount());
	if ( JointIsHere() && !JointIsLarge() )  sprintf(text+strlen(text), "/%d", OLDOBJECT);
	x = max(GetTextWidth(text, FONTLITTLE), STATUSCOUNT);
	DrawFit(m_pPixmap, right-x, right, y, text, FONTLITTLE);
	right -= x+6;

	// The mouse
	if ( !bHere )
	{
		LoadString(0x66, text, sizeof(text));
		DrawFit(m_pPixmap, g_status.left+STATUSEDGE, right, y, text, FONTLITTLE);
		return;
	}
	LoadString(TX_STATUSCELL, format, sizeof(format));
	x = GetPlaceWidth(format);
	if ( g_status.left+STATUSEDGE+x > right-STATUSNAME && strstr(format, "   ") != NULL )		// no room for the pixels
	{
		*strstr(format, "   ") = 0;
		x = GetPlaceWidth(format);
	}
	sprintf(text, format, (int)place.x/DIMOBJX, (int)place.y/DIMOBJY, (int)place.x, (int)place.y);
	DrawFit(m_pPixmap, g_status.left+STATUSEDGE, right, y, text, FONTLITTLE);
	if ( !m_pDecor->BuildPick(mouse, &item) )  return;
	name = ItemsGetName(item.menu, item.index, FALSE);
	if ( name == 0 )  return;
	m_pPixmap->SetInk(256, RGB(255, 255, 255));
	LoadString(name, text, sizeof(text));
	DrawFit(m_pPixmap, g_status.left+STATUSEDGE+x, right, y, text, FONTLITTLE);
	m_pPixmap->SetInk(256);
}

// The buttons can have another size with the next zoom, and so the slider too. So it only counts how far the mouse goes in the window.

void CEvent::SlideBegin(POINT pos)
{
	int		nb, now, x = ViewToTools(pos).x-g_slider.left, step;

	nb = ZoomGetSteps(&now);
	if ( nb < 2 )  return;
	if ( x < 0 || x >= SLIDERDX )
	{
		step = now+((x < 0) ? -1 : 1);
		if ( step >= 0 && step < nb )  ZoomSetStep(step);
		ShowViewText();
		return;
	}
	step = min(max((int)floor((x-KNOBDX/2)*(nb-1)/(double)(SLIDERDX-KNOBDX)+0.5), 0), nb-1);
	g_slideWay  = (PictureToClient(ToolsToView(POINT(g_slider.right, 0))).x-PictureToClient(ToolsToView(POINT(g_slider.left, 0))).x)/(double)(nb-1);
	g_slideX    = PictureToClient(pos).x;
	g_slideStep = step;
	g_bSlide    = TRUE;
	if ( step != now )  ZoomSetStep(step), ShowViewText();
}

void CEvent::SlideMove(POINT pos)
{
	int		nb, now, step;

	nb   = ZoomGetSteps(&now);
	step = g_slideStep+(int)floor((PictureToClient(pos).x-g_slideX)/max(g_slideWay, 1)+0.5);
	step = min(max(step, 0), nb-1);
	if ( step == now )  return;
	ZoomSetStep(step);
	ShowViewText();
}

/////////////////////////////////////////////////////////////////////////////

// For each picture, before the window with a list and before the panels.

void CEvent::HintDraw(RECT* pChip, char* pText, int row)
{
	int		bottom = GetToolsDim().y-4-(row+1)*(STATUSDY+4);

	*pChip = RECT(STATUSLEFT, bottom-STATUSDY, STATUSLEFT+GetTextWidth(pText, FONTLITTLE)+2*STATUSEDGE, bottom);
	m_pPixmap->HudCut(*pChip);
	m_pPixmap->DrawPanel(*pChip, PtInRect(pChip, ViewToTools(BuildGetMouse())) ? RGB(255, 255, 255) : COLOREDGE, 250);
	DrawText(m_pPixmap, POINT(pChip->left+STATUSEDGE, pChip->top+3), pText, FONTLITTLE);
}

void CEvent::ViewDraw()
{
	char	text[200];

	SetRectEmpty(&g_corner);
	SetRectEmpty(&g_status);
	SetRectEmpty(&g_chip);
	SetRectEmpty(&g_picture);
	if ( !CornerIsOn() && !StatusIsOn() && !LayersAreUsed() && !PictureGoes() )  return;
	m_pPixmap->ToolsBegin();
	if ( LayersAreUsed() && SideGet() != SIDE_LAYERS && g_build.panel == PANEL_NONE )
	{
		LayersGetText(text, sizeof(text));
		HintDraw(&g_chip, text, 0);
	}
	if ( PictureGoes() && !TourIsOn() && g_build.panel == PANEL_NONE )
	{
		PictureGetText(text, sizeof(text));
		HintDraw(&g_picture, text, IsRectEmpty(&g_chip) ? 0 : 1);
	}
	if ( CornerIsOn() && g_build.panel == PANEL_NONE )                      CornerDraw();
	if ( StatusIsOn() && (g_build.panel == PANEL_NONE || BuildIsMenu()) )  StatusDraw();
	m_pPixmap->ToolsEnd();
}

// Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::ViewMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN), bCorner;
	POINT	at = ViewToTools(pos);

	if ( m_phase != WM_PHASE_BUILD || g_build.drag != DRAG_NONE )  return FALSE;
	if ( !(fwKeys & MK_LBUTTON) || g_build.panel != PANEL_NONE )  g_bGo = g_bSlide = FALSE;
	if ( !g_bGo && !g_bSlide && !ViewHasMouse(pos) )  return FALSE;
	if ( !bDown && message != WM_MOUSEMOVE )  return FALSE;
	if ( message == WM_MOUSEMOVE && (fwKeys & (MK_LBUTTON|MK_RBUTTON)) && !g_bGo && !g_bSlide && !m_pDecor->BuildIsLift() )  return FALSE;	// something that has begun in the level

	bCorner = PtInRect(&g_corner, at);
	g_build.mouse = pos;
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildNoButton();
	BoxUpdate(FALSE);
	if ( bDown )
	{
		BuildIgnore();
		if ( message != WM_LBUTTONDOWN )  return TRUE;
		if ( PtInRect(&g_chip, at) )
		{
			BuildClick();
			SideTurn(SIDE_LAYERS);
			return TRUE;
		}
		if ( PtInRect(&g_picture, at) )
		{
			BuildClick();
			PictureStop();
			return TRUE;
		}
		if ( bCorner )                                                                                      g_bGo = TRUE;
		else if ( at.x >= g_slider.left-SLIDERSTEP && at.x < g_slider.right+SLIDERSTEP )  SlideBegin(pos);
	}
	if ( g_bGo )             CornerGo(at);
	if ( g_bSlide && !bDown )  SlideMove(pos);
	return TRUE;
}

BOOL CEvent::ViewWheel(int turn)
{
	int		way;

	if ( m_phase != WM_PHASE_BUILD || !ViewHasMouse(g_build.mouse) || !PtInRect(&g_status, ViewToTools(g_build.mouse)) )  return FALSE;
	g_wheel += turn;
	while ( abs(g_wheel) >= WHEEL_DELTA )
	{
		way = (g_wheel > 0) ? 1 : -1;
		g_wheel -= way*WHEEL_DELTA;
		if ( !GetOriginalView() )  StepZoom(way);
		ShowViewText();
	}
	return TRUE;
}
