// EvSize.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "decor.h"
#include "event.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "sound.h"
#include "text.h"

// Not in the original: how wide and high the level is, on the page with its background (WM_PHASE_REGION). There, the original
// only has the four buttons for its shape, and each level has 100 x 100 cells.

#define ROWX		484
#define ROWWIDTH	114
#define ROWHEIGHT	24
#define BUTTONDIM	24
#define STEPBUTTON	50			// for a click
#define NOTEX		30
#define NOTEY		402
#define NOTEWIDTH	455
#define NOTETIME	6000
#define MAXDIGIT	4

static const int	table_y[2] = { 65, 106 };

static int		g_row = -1;					// this one gets what is typed
static char		g_typed[MAXDIGIT + 1];
static DWORD	g_noteTime = 0;				// since when he knows that it can't be so small, or 0
static POINT	g_need;

static BOOL IsInside(RECT rect, POINT pos)
{
	return pos.x >= rect.left && pos.x < rect.right && pos.y >= rect.top && pos.y < rect.bottom;
}

static RECT GetRow(int row)
{
	return RECT(ROWX, table_y[row], ROWX + ROWWIDTH, table_y[row] + ROWHEIGHT);
}

static RECT GetButton(int row, int way)
{
	RECT	rect = GetRow(row);

	if (way < 0) rect.right = rect.left + BUTTONDIM;
	else rect.left = rect.right - BUTTONDIM;
	return rect;
}

BOOL CEvent::SizeIsPage()
{
	return m_phase == WM_PHASE_REGION || m_phase == WM_PHASE_REGIONFIRST;
}

// Which one is under the mouse? What is as large as the screen has no size.

int CEvent::SizeGetRow(POINT pos)
{
	POINT	dim = m_pDecor->GetDim();
	int		row;

	if (!SizeIsPage()) return -1;
	for (row = 0; row < 2; row++)
	{
		if (IsInside(GetRow(row), pos) && ((row == 0) ? dim.x : dim.y) != 0) return row;
	}
	return -1;
}

void CEvent::SizeSet(int row, int value)
{
	POINT	dim = m_pDecor->GetDim(), old = dim, need;
	LONG&	way = (row == 0) ? dim.x : dim.y;
	int		least;

	g_noteTime = 0;
	value = min(max((value + CELSTEP / 2) / CELSTEP * CELSTEP, OLDCELX), MAXCELX);
	if (value < way)
	{
		need  = m_pDecor->GetNeed();
		least = ((row == 0) ? need.x : need.y);
		least = (least + CELSTEP - 1) / CELSTEP * CELSTEP;
		if (value < least)
		{
			value = least;
			g_need = POINT((need.x + CELSTEP - 1) / CELSTEP * CELSTEP, (need.y + CELSTEP - 1) / CELSTEP * CELSTEP);
			g_noteTime = max(GetTickCount(), (DWORD)1);
		}
	}
	way = value;
	if (dim.x == old.x && dim.y == old.y) return;
	m_pDecor->Resize(dim);
}

// What he has typed is ready.

void CEvent::SizeReady()
{
	int		row = g_row;

	g_row = -1;
	if (row != -1 && g_typed[0] != 0) SizeSet(row, atoi(g_typed));
}

void CEvent::SizeReset()
{
	g_row = -1;
	g_noteTime = 0;
}

void CEvent::SizeStep(int row, int way, int step)
{
	POINT	dim;
	int		value;

	SizeReady();
	dim = m_pDecor->GetDim();
	value = (row == 0) ? dim.x : dim.y;
	SizeSet(row, (way > 0) ? (value / step + 1) * step : (value + step - 1) / step * step - step);
}

BOOL CEvent::SizePress(POINT pos)
{
	int		row = SizeGetRow(pos), way;

	if (row == -1) return FALSE;
	for (way = -1; way <= 1; way += 2)
	{
		if (!IsInside(GetButton(row, way), pos)) continue;
		SizeStep(row, way, STEPBUTTON);
		m_pSound->PlayImage(SOUND_CLICK, pos);
	}
	return TRUE;
}

BOOL CEvent::SizeWheel(int turn)
{
	static int	wheel = 0;
	int			row = SizeGetRow(m_oldMousePos);

	if (row == -1) return FALSE;
	if ((turn < 0) != (wheel < 0)) wheel = 0;
	for (wheel += turn; abs(wheel) >= WHEEL_DELTA; wheel -= (turn < 0) ? -WHEEL_DELTA : WHEEL_DELTA) SizeStep(row, (turn < 0) ? -1 : 1, CELSTEP);
	return TRUE;
}

BOOL CEvent::SizeKey(WPARAM key)
{
	int		row = (g_row != -1) ? g_row : SizeGetRow(m_oldMousePos), digit, len;
	POINT	dim;

	if (!SizeIsPage() || row == -1) return FALSE;
	if (g_row != -1 && (key == VK_RETURN || key == VK_ESCAPE))
	{
		if (key == VK_ESCAPE) g_row = -1;
		SizeReady();
		return TRUE;
	}
	digit = (key >= '0' && key <= '9') ? key - '0' : (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) ? key - VK_NUMPAD0 : -1;
	if (digit == -1 && key != VK_BACK) return FALSE;
	if (g_row == -1)
	{
		dim = m_pDecor->GetDim();
		g_typed[0] = 0;
		if (key == VK_BACK) sprintf(g_typed, "%d", (int)((row == 0) ? dim.x : dim.y));	// it takes the last digit of what is there
		g_row = row;
		g_noteTime = 0;
	}
	len = strlen(g_typed);
	if (key == VK_BACK) len = max(len - 1, 0);
	else if (len < MAXDIGIT && (len > 0 || digit != 0)) g_typed[len++] = '0' + digit;
	g_typed[len] = 0;
	return TRUE;
}

static void DrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font)
{
	DrawText(pPixmap, POINT(x - GetTextWidth(pText, font) / 2, y), pText, font);
}

void CEvent::SizeDraw()
{
	static const int	label[2] = { TX_SIZEWIDTH, TX_SIZEHEIGHT };
	POINT	dim;
	RECT	rect, part;
	char	text[200], res[100], line[100];
	const char*	pText;
	int		row, way, value, over, y;

	if (g_row != -1 && SizeGetRow(m_oldMousePos) != g_row) SizeReady();	// the mouse has gone away
	over = SizeGetRow(m_oldMousePos);
	dim  = m_pDecor->GetDim();
	for (row = 0; row < 2; row++)
	{
		rect  = GetRow(row);
		value = (row == 0) ? dim.x : dim.y;
		LoadString(label[row], res, sizeof(res));
		DrawMiddle(m_pPixmap, (rect.left + rect.right) / 2, rect.top - 13, res, FONTLITTLE);
		m_pPixmap->FillPart(rect, (row == over) ? RGB(255, 210, 60) : RGB(0, 70, 0), 256);
		InflateRect(&rect, -1, -1);
		m_pPixmap->FillPart(rect, RGB(16, 50, 16), 256);
		if (value == 0)
		{
			LoadString(TX_SIZESCREEN, res, sizeof(res));
			DrawMiddle(m_pPixmap, (rect.left + rect.right) / 2, rect.top + 3, res, FONTWHITE);
			continue;
		}
		for (way = -1; way <= 1; way += 2)
		{
			part = GetButton(row, way);
			m_pPixmap->FillPart(part, IsInside(part, m_oldMousePos) ? RGB(255, 210, 60) : RGB(0, 110, 0), 256);
			InflateRect(&part, -2, -2);
			m_pPixmap->FillPart(part, RGB(0, 170, 0), 256);
			strcpy(text, (way < 0) ? "-" : "+");
			DrawMiddle(m_pPixmap, (part.left + part.right) / 2, (part.top + part.bottom - DIMTEXTY) / 2 + 1, text, FONTWHITE);
		}
		if (row == g_row) sprintf(text, "%s%s", g_typed, (GetTickCount() / 400 % 2 == 0) ? "|" : "");
		else sprintf(text, "%d", value);
		DrawMiddle(m_pPixmap, (rect.left + rect.right) / 2, rect.top + 3, text, FONTWHITE);
	}

	text[0] = 0;
	if (g_noteTime != 0 && GetTickCount() - g_noteTime < NOTETIME)
	{
		LoadString(TX_SIZENEED, res, sizeof(res));
		sprintf(text, res, (int)g_need.x, (int)g_need.y);
	}
	else if (over != -1) LoadString(TX_SIZEHINT, text, 100);
	else if (g_celX > OLDCELX || g_celY > OLDCELY) LoadString(TX_SIZELARGE, text, 100);
	for (pText = text, y = NOTEY; *pText != 0; y += DIMTEXTY + 2)
	{
		pText = GetTextLine(pText, line, NOTEWIDTH, FONTWHITE);
		DrawText(m_pPixmap, POINT(NOTEX, y), line, FONTWHITE);
	}
}
