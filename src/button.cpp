// Button.cpp
//

//#include <windows.h>
//#include <stdlib.h>
//#include <stdio.h>
//#include <ddraw.h>

#ifndef POINT
#include <windows.h>
#endif

#include "button.h"
#include "custom.h"
#include "misc.h"
#include "def.h"
#include "pixmap.h"
#include "sound.h"
#include "text.h"
#include "view.h"

//////////////////////////////////////////////////////////

// Constructor

CButton::CButton()
{
	m_type = 0;
	m_bEnable = TRUE;
	m_bDemo = FALSE;
	m_bHide = FALSE;
	m_state = 0;
	m_mouseState = 0;
	m_nbMenu = 0;
	m_nbToolTips = 0;
	m_selMenu = 0;
	m_bMousePress = FALSE;
	m_bMinimizeRedraw = FALSE;
	m_bRedraw = FALSE;
	m_nbRow = 0;
}

// Destructor

CButton::~CButton()
{
}


// Create a new Button

BOOL CButton::Create(HWND hWnd, CPixmap *pPixmap, CSound *pSound,
	POINT pos, int type, BOOL bMinimizeRedraw, UINT message)
{
	POINT iconDim;
	int i, icon;

	static int ttypes[] =
	{
		DIMBUTTONX,DIMBUTTONY,
	};

	if (type < 0 || type > 0) return FALSE;


	iconDim.x = ttypes[type * 2 + 0];
	iconDim.y = ttypes[type * 2 + 1];

	m_hWnd = hWnd;
	m_pPixmap = pPixmap;
	m_pSound = pSound;
	m_type = type;
	m_bMinimizeRedraw = bMinimizeRedraw;
	m_bEnable = TRUE;
	m_bHide = FALSE;
	m_bDemo = FALSE;
	m_message = message;
	m_pos.x = pos.x;
	m_pos.y = pos.y;
	m_dim.x = iconDim.x;
	m_dim.y = iconDim.y;
	m_nbMenu = 0;
	m_nbToolTips = 0;
	m_nbRow = 0;
	m_selMenu = 0;
	m_state = 0;
	m_mouseState = 0;
	m_bMousePress = FALSE;
	m_bRedraw = TRUE;
	return TRUE;
}

void CButton::SetIconMenu(int* pIcons, int nbMenu)
{
	for (int i = 0; i < nbMenu; i++)
	{
		m_iconMenu[i] = pIcons[i];
	}
	m_nbMenu = nbMenu;
}

void CButton::SetToolTips(int* pToolTips, int nbToolTips)
{
	for (int i = 0; i < nbToolTips; i++)
	{
		m_toolTips[i] = pToolTips[i];
	}
	m_nbToolTips = nbToolTips;
}

// Draw a button in its state

void CButton::Draw()
{
	int			i;
	POINT		pos;
	RECT		rect;

	if (m_bMinimizeRedraw && !m_bRedraw) return;
	m_bRedraw = FALSE;

	if (m_bHide) // Hidden button
	{
		pos = m_pos;
		return;
	}

	if (m_bEnable)
	{
		m_pPixmap->DrawIcon(-1, CHBUTTON + m_type, m_mouseState, m_pos);
	}
	else
	{
		m_pPixmap->DrawIcon(-1, CHBUTTON + m_type, m_bDemo ? 5 : 4, m_pos);
	}

	if (m_nbMenu == 0) return;

	pos = m_pos;
	if (m_nbMenu > 0 && (m_bEnable || m_bDemo)) // original: 0x402670, no pictogram on a disabled button
	{
		DrawMenuIcon(m_iconMenu[m_selMenu], pos);
	}

	if (m_nbRow > 0 && m_bEnable) // not in the original
	{
		m_pPixmap->DrawIcon(-1, CHCUSTOMMENU, NBCUSTOMITEM, m_pos);
		if (m_bMousePress) DrawRows();
		return;
	}

	if (m_nbMenu == 1 || !m_bEnable || !m_bMousePress)	 return;

	pos = m_pos;
	pos.x += m_dim.x + 2;
	for (i = 0; i<m_nbMenu; i++)
	{
		m_pPixmap->DrawIcon(-1, CHBUTTON + m_type, i == m_selMenu ? 1 : 0, pos);
		DrawMenuIcon(m_iconMenu[i], pos);
		pos.x += m_dim.x - 1;
	}
}

/*
/Needed Yet?
//////////////////////////////////////////////
void CButton::Redraw()
{
m_bRedraw = TRUE;
}
//////////////////////////////////////////////
*/

// Not in the original: a menu with several rows. Each one has a title. At the bottom, there is what the item is for: that is
// the text after its name.

#define ROWHEAD		15
#define ROWEDGE		8
#define ROWTEXT		300		// width
#define NBROWTEXT	2		// lines

void CButton::SetRows(const int* pRows, const int* pHeads, int nb)
{
	m_nbRow = nb;
	memcpy(m_row, pRows, nb * sizeof(int));
	memcpy(m_head, pHeads, nb * sizeof(int));
}

RECT CButton::GetRowsRect()
{
	RECT	rect;
	int		i, most = 0;

	for (i = 0; i < m_nbRow; i++) most = max(most, m_row[i]);
	rect.left   = m_pos.x + m_dim.x + 2;
	rect.right  = rect.left + max(most * (m_dim.x - 1) + 1, ROWTEXT) + 2 * ROWEDGE;
	rect.bottom = min(m_pos.y + m_dim.y + 2, g_viewDim.y - 2);
	rect.top    = rect.bottom - m_nbRow * (ROWHEAD + m_dim.y + 2) - (NBROWTEXT + 1) * DIMTEXTY - 2 * ROWEDGE - 2;
	return rect;
}

POINT CButton::GetRowsPos(int menu)
{
	RECT	rect = GetRowsRect();
	int		i;

	for (i = 0; i < m_nbRow - 1 && menu >= m_row[i]; i++) menu -= m_row[i];
	return POINT(rect.left + ROWEDGE + menu * (m_dim.x - 1), rect.top + ROWEDGE + i * (ROWHEAD + m_dim.y + 2) + ROWHEAD);
}

void CButton::DrawRows()
{
	RECT		rect = GetRowsRect();
	POINT		pos;
	const char*	pText;
	char		text[100], line[100];
	int			i, first;

	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 236);
	for (i = first = 0; i < m_nbRow; first += m_row[i++])
	{
		LoadString(m_head[i], text, sizeof(text));
		pos = GetRowsPos(first);
		DrawText(m_pPixmap, POINT(pos.x + 2, pos.y - ROWHEAD), text, FONTGOLD);
	}
	for (i = 0; i < m_nbMenu; i++)
	{
		pos = GetRowsPos(i);
		m_pPixmap->DrawIcon(-1, CHBUTTON + m_type, i == m_selMenu ? 1 : 0, pos);
		DrawMenuIcon(m_iconMenu[i], pos);
	}
	pos = POINT(rect.left + ROWEDGE + 2, rect.bottom - ROWEDGE - (NBROWTEXT + 1) * DIMTEXTY);
	LoadString(GetTip(m_selMenu), text, sizeof(text));
	DrawText(m_pPixmap, pos, text, FONTGOLD);
	LoadString(GetTip(m_selMenu) + 1, text, sizeof(text));
	for (i = 1, pText = text; i <= NBROWTEXT && *pText != 0; i++)
	{
		pText = GetTextLine(pText, line, ROWTEXT, FONTWHITE);
		DrawText(m_pPixmap, POINT(pos.x, pos.y + i * DIMTEXTY), line, FONTWHITE);
	}
}

// Not in the original.

void CButton::DrawMenuIcon(int icon, POINT pos)
{
	if (icon >= MENU_CUSTOM) m_pPixmap->DrawIcon(-1, CHCUSTOMMENU, icon - MENU_CUSTOM, pos);
	else if (icon >= MENU_COLOR) m_pPixmap->DrawIcon(-1, CHCOLOR, icon - MENU_COLOR, pos);
	else m_pPixmap->DrawIcon(-1, CHBUTTON + m_type, icon + 6, pos);
}

// Not in the original.

void CButton::SetPos(POINT pos)
{
	m_pos = pos;
}

int CButton::GetState()
{
	return m_state;
}

void CButton::SetState(int state)
{
	if (m_state != state ||
		m_mouseState != state)
	{
		m_bRedraw = TRUE;
	}

	m_state = state;
	m_mouseState = state;
}

int CButton::GetMenu()
{
	return m_selMenu;
}

void CButton::SetMenu(int menu)
{
	if (m_selMenu != menu)
	{
		m_bRedraw = TRUE;
	}

	m_selMenu = menu;
}

// Not in the original: what an item of the menu shows.

int CButton::GetNbMenu()
{
	return m_nbMenu;
}

int CButton::GetIcon(int menu)
{
	return (menu >= 0 && menu < m_nbMenu) ? m_iconMenu[menu] : 0;
}

int CButton::GetTip(int menu)
{
	return (menu >= 0 && menu < m_nbToolTips) ? m_toolTips[menu] : 0;
}

void CButton::SetEnable(BOOL bEnable)
{
	if (m_bEnable != bEnable)
	{
		m_bRedraw = TRUE;
	}

	m_bEnable = bEnable;

	if (bEnable) m_bDemo = FALSE;
}

void CButton::SetDemo(BOOL bDemo)
{
	if (m_bDemo != bDemo)
	{
		m_bRedraw = TRUE;
	}

	m_bDemo = bDemo;

	if (bDemo) m_bEnable = FALSE;
}


BOOL CButton::GetEnable()
{
	return m_bEnable;
}

BOOL CButton::GetHide()
{
	return m_bHide;
}


void CButton::SetHide(BOOL bHide)
{
	if (m_bHide != bHide)
	{
		m_bRedraw = TRUE;
	}

	m_bHide = bHide;
}

BOOL CButton::TreatEvent(UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT		pos;

	if (m_bHide || !m_bEnable) return FALSE;

	pos = ConvLongToPos(lParam);

	switch (message)
	{
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
		if (MouseDown(pos))  return TRUE;
		break;

	case WM_MOUSEMOVE:
		if (MouseMove(pos))  return TRUE;
		break;

	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
		if (MouseUp(pos))	  return FALSE;
		break;
	}

	return FALSE;
}

// All buttons must receive the BUTTONUP event!

// Indicates whether the mouse is over this button.

BOOL CButton::MouseOnButton(POINT pos)
{
	return Detect(pos);
}

// Return the tooltips for a button, depending
// on mouse position.

int CButton::GetToolTips(POINT pos)
{
	int		 width = m_dim.x;
	int		 rank;

	if (m_bHide || (!m_bEnable && !m_bDemo)) return -1;  // original: 0x40294a
	if (m_nbRow > 0 && m_bMousePress) return -1; // not in the original: see DrawRows

	if (m_nbMenu > 1 && m_bMousePress) // Drop-down submenu?
	{
		width += 2 + (m_dim.x - 1)*m_nbMenu;
	}

	if (pos.x < m_pos.x ||
		pos.x > m_pos.x + width ||
		pos.y < m_pos.y ||
		pos.y > m_pos.y + m_dim.y)  return -1;

	rank = (pos.x - (m_pos.x + 2 + 1)) / (m_dim.x - 1);  // original: 0x4029b2
	if (rank < 0)	  rank = 0;
	// original: 0x4029c1
	if (m_nbMenu > 1 && m_bMousePress)
	{
		if (rank > m_nbToolTips)  return -1;
	}
	else
	{
		if (rank >= m_nbToolTips)  return -1;
	}

	if (m_nbMenu > 1)
	{
		if (m_bMousePress && rank > 0)
		{
			rank--;
		}
		else
		{
			rank = m_selMenu;
		}
	}

	// original: 0x402a0c, a "demo" (greyed) button returns the negated tooltip number
	if (m_bDemo) return -m_toolTips[rank];
	return m_toolTips[rank];
}

BOOL CButton::Detect(POINT pos)
{
	int		 width = m_dim.x;

	if (m_bHide || !m_bEnable) 	return FALSE;

	if (m_nbRow > 0 && m_bMousePress) // not in the original
	{
		RECT rect = GetRowsRect();
		if (PtInRect(&rect, pos)) return TRUE;
	}
	else if (m_nbMenu > 1 && m_bMousePress)
	{
		width += 2 + (m_dim.x - 1)*m_nbMenu;
	}

	if (pos.x < m_pos.x ||
		pos.x > m_pos.x + width ||
		pos.y < m_pos.y ||
		pos.y > m_pos.y + m_dim.y)  return FALSE;

	return TRUE;
}

BOOL CButton::MouseMove(POINT pos)
{
	int selMenu = m_selMenu;
	int mouseState;
	BOOL BVar3;
	int iVar4;
	int iVar5;
	BOOL BVar6;
	int iVar7;

	mouseState = m_mouseState;
	BVar6 = Detect(pos);
	BVar3 = m_bMousePress;
	if (!m_bMousePress) {
		if (!Detect(pos)) {
			m_mouseState = m_state;
		}
		else {
			m_mouseState = m_state + 2;
		}
	}
	else if (Detect(pos)) {
		m_mouseState = 1;
	}
	else {
		m_mouseState = m_state;
	}
	if (m_nbRow > 0 && m_bMousePress) // not in the original
	{
		for (int i = 0; i < m_nbMenu; i++)
		{
			POINT place = GetRowsPos(i);
			if (pos.x >= place.x && pos.x < place.x + m_dim.x - 1 && pos.y >= place.y && pos.y < place.y + m_dim.y) m_selMenu = i;
		}
	}
	else if (m_nbMenu > 1 && m_bMousePress) {
		if ((m_pos.x + m_dim.x + 2 < pos.x))
		{
			m_selMenu = (pos.x - m_pos.x - m_dim.x - 2) / (m_dim.x - 1);
			if (m_selMenu >= m_nbMenu) m_selMenu = m_nbMenu - 1;
		}
	}
	if (mouseState != m_mouseState || selMenu != m_selMenu) m_bRedraw = TRUE;
	return BVar3;
}


BOOL CButton::MouseDown(POINT pos)
{
	if (!Detect(pos))  return FALSE;

	m_mouseState = 1;
	m_bMousePress = TRUE;
	m_bRedraw = TRUE;
	//	PostMessage(m_hWnd, WM_UPDATE, 0, 0);

	m_pSound->PlayImage(SOUND_CLICK, pos);
	return TRUE;
}

BOOL CButton::MouseUp(POINT pos)
{
	BOOL 	bDetect;

	bDetect = Detect(pos);

	m_mouseState = m_state;
	m_bMousePress = FALSE;
	m_bRedraw = TRUE;

	if (!bDetect)  return FALSE;

	if (m_message != -1)
	{
		PostMessage(m_hWnd, m_message, 0, 0);
	}

	return TRUE;
}