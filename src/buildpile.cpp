// BuildPile.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildview.h"
#include "def.h"
#include "event.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: several items can be in the same place. The pipette, the key Q and the middle button take the one that is
// in front. If there are others behind it, a small list beside the mouse shows all of them, and a click takes another one. It
// goes away as soon as the player does something else.

#define MAXPILE			10
#define PILEDX			168
#define PILEROW			24
#define PILEPICTURE		20
#define PILEHEAD		15
#define PILEEDGE		6
#define PILEAWAY		18			// from the mouse
#define PILEFAR			56			// if the mouse is that far from it, he doesn't want it

static PileItem		g_item[MAXPILE];
static int			g_nb = 0;
static int			g_now = 0;		// he has this one
static int			g_over = -1;
static RECT			g_rect = { 0, 0, 0, 0 };
static POINT		g_view;			// the level was here then

void PileClose()
{
	g_nb = 0;
	SetRectEmpty(&g_rect);
}

BOOL PileIsOpen()
{
	return g_nb > 0;
}

BOOL PileHasMouse(POINT pos)
{
	return g_nb > 0 && PtInRect(&g_rect, ViewToTools(pos));
}

static RECT GetRow(int row)
{
	return RECT(g_rect.left+PILEEDGE, g_rect.top+PILEEDGE+PILEHEAD+row*PILEROW, g_rect.right-PILEEDGE, g_rect.top+PILEEDGE+PILEHEAD+(row+1)*PILEROW-2);
}

static int GetRowAt(POINT pos)
{
	RECT	row;
	int		i;

	for ( i=0 ; i<g_nb ; i++ )
	{
		row = GetRow(i);
		if ( PtInRect(&row, pos) )  return i;
	}
	return -1;
}

// He has just taken what is in front here.

void CEvent::PileOpen(POINT pos)
{
	POINT	mouse = ViewToTools(pos), dim = GetToolsDim();
	int		i, nb, height;

	PileClose();
	nb = m_pDecor->BuildPickAll(pos, g_item, MAXPILE);
	for ( i=0 ; i<nb ; )
	{
		if ( BuildFindMenu(g_item[i].item.menu, g_item[i].item.index) != -1 )
		{
			i ++;
			continue;
		}
		memmove(&g_item[i], &g_item[i+1], (nb-i-1)*sizeof(g_item[0]));		// this level doesn't have it
		nb --;
	}
	if ( nb < 2 )  return;
	g_nb   = nb;
	g_now  = 0;
	g_over = -1;
	g_view = m_pDecor->GetPosView();
	height = 2*PILEEDGE+PILEHEAD+nb*PILEROW-2;
	g_rect.left = (mouse.x+PILEAWAY+PILEDX > dim.x-4) ? mouse.x-PILEAWAY-PILEDX : mouse.x+PILEAWAY;
	g_rect.top  = max(min(mouse.y-PILEEDGE-PILEHEAD-PILEROW/2, dim.y-4-height), 4);
	g_rect.right  = g_rect.left+PILEDX;
	g_rect.bottom = g_rect.top+height;
}

void CEvent::PileChoose(int row)
{
	BuildItem	item = g_item[row].item;
	CButton*	pMenu;

	PileClose();
	if ( !BuildChoose(item.menu, item.index) )  return;
	m_pDecor->BuildUse(&item);
	BuildRemember(item.menu, item.index);
	BuildClick();
	pMenu = BuildGetButton(WM_DECOR1+item.menu);
	if ( pMenu != NULL )  ShowNote(pMenu->GetTip(pMenu->GetMenu()));
}

// Returns TRUE if the buttons and the level don't get it.

BOOL CEvent::PileMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN);
	POINT	at = ViewToTools(pos), view;
	RECT	near_ = g_rect;

	if ( g_nb == 0 )  return FALSE;
	view = m_pDecor->GetPosView();
	InflateRect(&near_, PILEFAR, PILEFAR);
	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || view.x != g_view.x || view.y != g_view.y || !PtInRect(&near_, at) || (bDown && !PtInRect(&g_rect, at)) )
	{
		PileClose();
		return FALSE;
	}
	if ( (!bDown && message != WM_MOUSEMOVE) || !PtInRect(&g_rect, at) )
	{
		g_over = -1;
		return FALSE;
	}
	g_build.mouse = pos;
	g_over = GetRowAt(at);
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildNoButton();
	if ( !bDown )  return TRUE;
	BuildIgnore();
	if ( message == WM_LBUTTONDOWN && g_over != -1 )  PileChoose(g_over);
	return TRUE;
}

void CEvent::PileDraw()
{
	char	text[100];
	POINT	view = m_pDecor->GetPosView();
	RECT	row, picture;
	int		i, name;

	if ( g_nb == 0 )  return;
	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || g_build.drag != DRAG_NONE || view.x != g_view.x || view.y != g_view.y )
	{
		PileClose();
		return;
	}
	m_pPixmap->ToolsBegin();
	m_pPixmap->HudCut(g_rect);
	m_pPixmap->DrawPanel(g_rect, COLOREDGE, 250);
	LoadString(TX_PILE, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_rect.left+PILEEDGE+2, g_rect.top+PILEEDGE-1), text, FONTLITTLE);
	for ( i=0 ; i<g_nb ; i++ )
	{
		row = GetRow(i);
		m_pPixmap->FillPart(row, (i == g_over || i == g_now) ? COLOREDGE : RGB(92, 84, 68));
		InflateRect(&row, -1, -1);
		m_pPixmap->FillPart(row, (i == g_over) ? COLOROVER : (i == g_now) ? COLORROWNOW : COLORROW);
		picture = RECT(row.left+3, row.top, row.left+3+PILEPICTURE, row.top+PILEPICTURE);
		if ( g_item[i].channel == -1 )  ItemsDrawPicture(g_item[i].item.menu, g_item[i].item.index, picture);
		else                            m_pPixmap->PaintSmall(g_item[i].channel, g_item[i].icon, picture, g_item[i].paint, 0);
		name = ItemsGetName(g_item[i].item.menu, g_item[i].item.index, TRUE);
		if ( name == 0 )  continue;
		LoadString(name, text, sizeof(text));
		SideDrawFit(m_pPixmap, POINT(picture.right+5, row.top+2), text, row.right-picture.right-8, FONTWHITE);
	}
	m_pPixmap->ToolsEnd();
}
