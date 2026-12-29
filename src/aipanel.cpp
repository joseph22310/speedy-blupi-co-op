// AiPanel.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "aibuild.h"
#include "aihelp.h"
#include "buildbox.h"
#include "buildtour.h"
#include "def.h"
#include "event.h"
#include "json.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "text.h"
#include "view.h"

// Not in the original: the panel of the AI helper in the editor (aihelp.h). It switches it on and off, and it has the text that
// an AI app needs to find it. And here is the moment when the game does what an AI app has asked for.

#define PANELLEFT		80			// see table_panel in evbuild.cpp
#define PANELWIDTH		452
#define LINEDY			15
#define USERTIME		4000		// ms: so long after the player has done something, the view stays where it is
#define COPYTIME		4000		// so long it says that the text is copied

#define COLOREDGE		RGB(255, 210, 60)

enum { BUTTON_OFF, BUTTON_ON, BUTTON_APP, BUTTON_CODE, NBBUTTON };

static const RECT	table_button[NBBUTTON] =
{
	{ 80, 104, 150, 124 },
	{ 154, 104, 224, 124 },
	{ 80, 200, 300, 220 },
	{ 304, 200, 532, 220 },
};

static const int	table_buttontext[NBBUTTON] = { TX_AIOFF, TX_AION, TX_AICOPYAPP, TX_AICOPYCODE };

static DWORD	g_copied = 0;		// when, or 0
static BOOL		g_bCopied;			// or it didn't work

BOOL AiIsOn()
{
	return GetSetting(SET_BUILDAI) == TRUE;
}

void AiSwitch(BOOL bOn, HWND hWnd)
{
	SetSetting(SET_BUILDAI, bOn);
	AiPipeSwitch(bOn, hWnd);
}

/////////////////////////////////////////////////////////////////////////////
// What the player puts into the settings of his AI app

static std::string GetProgram()
{
	WCHAR	path[2 * MAX_PATH];
	char	text[6 * MAX_PATH];
	DWORD	nb = GetModuleFileNameW(NULL, path, sizeof(path) / sizeof(WCHAR));

	if (nb == 0 || nb >= sizeof(path) / sizeof(WCHAR)) return "";
	return WideCharToMultiByte(CP_UTF8, 0, path, -1, text, sizeof(text), NULL, NULL) ? text : "";
}

static BOOL CopyText(HWND hWnd, const std::string& text)
{
	int		nb = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, NULL, 0);
	HGLOBAL	hData = GlobalAlloc(GMEM_MOVEABLE, nb * sizeof(WCHAR));
	BOOL	bOK = FALSE;

	if (hData == NULL) return FALSE;
	MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, (WCHAR*)GlobalLock(hData), nb);
	GlobalUnlock(hData);
	if (OpenClipboard(hWnd))
	{
		EmptyClipboard();
		bOK = (SetClipboardData(CF_UNICODETEXT, hData) != NULL);
		CloseClipboard();
	}
	if (!bOK) GlobalFree(hData);
	return bOK;
}

// The "--" is in quotes because PowerShell would keep it for itself, if claude is a script there.

static std::string GetSetupText(BOOL bCode)
{
	std::string	program = GetProgram();

	if (program.empty()) return "";
	if (bCode) return "claude mcp add --scope user " AINAME " \"--\" \"" + program + "\" " AIOPTION;
	return "{\r\n  \"mcpServers\": {\r\n    \"" AINAME "\": {\r\n      \"command\": " + JsonText(program) + ",\r\n      \"args\": [\"" AIOPTION "\"]\r\n    }\r\n  }\r\n}\r\n";
}

/////////////////////////////////////////////////////////////////////////////
// The panel. pos: in the 640 x 480 pixels of the original screen

BOOL CEvent::AiPress(POINT pos)
{
	int		i;
	std::string	text;

	for (i = 0; i < NBBUTTON && !BoxIsInside(table_button[i], pos); i++);
	if (i == NBBUTTON) return FALSE;
	BuildClick();
	if (i == BUTTON_OFF || i == BUTTON_ON)
	{
		AiSwitch(i == BUTTON_ON, m_hWnd);
		BuildShow();
		return TRUE;
	}
	text = GetSetupText(i == BUTTON_CODE);
	g_bCopied = !text.empty() && CopyText(m_hWnd, text);
	g_copied  = max(GetTickCount(), (DWORD)1);
	return TRUE;
}

static int DrawLines(CPixmap* pPixmap, POINT pos, int text, int font)
{
	char		res[500], line[100];
	const char*	pText = res;

	LoadString(text, res, sizeof(res));
	while (*pText != 0)
	{
		pText = GetTextLine(pText, line, PANELWIDTH, font);
		DrawText(pPixmap, pos, line, font);
		pos.y += LINEDY;
	}
	return pos.y;
}

void CEvent::AiDraw(POINT origin, POINT mouse)
{
	static const int	table_state[] = { TX_AISTATEOFF, TX_AISTATEWAITS, TX_AISTATETHERE, TX_AISTATEWORKS, TX_AISTATEOTHER };
	char	client[60], res[200], line[300];
	RECT	rect;
	int		i, state = AiPipeGetState(client, sizeof(client)), y;
	BOOL	bOn = AiIsOn(), bChosen, bOver;

	DrawLines(m_pPixmap, origin + POINT(PANELLEFT, 38), TX_AITITLE, FONTGOLD);
	DrawLines(m_pPixmap, origin + POINT(PANELLEFT, 56), TX_AIABOUT, FONTWHITE);
	for (i = 0; i < NBBUTTON; i++)
	{
		bChosen = (i == (bOn ? BUTTON_ON : BUTTON_OFF));
		bOver   = BoxIsInside(table_button[i], mouse);
		rect    = table_button[i];
		OffsetRect(&rect, origin.x, origin.y);
		m_pPixmap->FillPart(rect, (bChosen || bOver) ? COLOREDGE : RGB(120, 110, 90));
		InflateRect(&rect, bChosen ? -2 : -1, bChosen ? -2 : -1);
		m_pPixmap->FillPart(rect, bChosen ? RGB(78, 70, 54) : RGB(40, 36, 30));
		LoadString(table_buttontext[i], res, sizeof(res));
		BoxDrawMiddle(m_pPixmap, (rect.left + rect.right) / 2, (rect.top + rect.bottom - DIMTEXTY) / 2 + 1, res, bChosen ? FONTGOLD : FONTWHITE);
	}

	LoadString(table_state[state], res, sizeof(res));
	if (client[0] == 0) strcpy(client, "?");
	sprintf(line, res, client);
	while (strlen(line) > 1 && GetTextWidth(line) > PANELLEFT + PANELWIDTH - 236) line[strlen(line) - 1] = 0;
	DrawText(m_pPixmap, origin + POINT(236, 107), line, (state == AI_THERE || state == AI_WORKS) ? FONTGOLD : FONTWHITE);

	DrawLines(m_pPixmap, origin + POINT(PANELLEFT, 146), TX_AICONNECT, FONTGOLD);
	DrawLines(m_pPixmap, origin + POINT(PANELLEFT, 164), TX_AISTEP1, FONTWHITE);
	y = 226;
	if (g_copied != 0 && GetTickCount() - g_copied < COPYTIME) DrawLines(m_pPixmap, origin + POINT(PANELLEFT, y), g_bCopied ? TX_AICOPIED : TX_AINOTCOPIED, FONTGOLD);
	y = DrawLines(m_pPixmap, origin + POINT(PANELLEFT, y + 18), TX_AISTEP2, FONTWHITE) - origin.y;
	y = DrawLines(m_pPixmap, origin + POINT(PANELLEFT, y + 6), TX_AISTEP3, FONTWHITE) - origin.y;
	DrawLines(m_pPixmap, origin + POINT(PANELLEFT, y + 6), TX_AISTEP4, FONTWHITE);
}

/////////////////////////////////////////////////////////////////////////////
// Has an AI app asked for something? As long as the player is doing something himself, it has to wait: aipipe.cpp comes again.

static BOOL IsUserHere(HWND hWnd)
{
	LASTINPUTINFO	info = { sizeof(info) };

	return GetForegroundWindow() == hWnd && GetLastInputInfo(&info) && GetTickCount() - info.dwTime < USERTIME;
}

void CEvent::AiStep()
{
	static BOOL	bDoing = FALSE;
	AiRequest*	pRequest;
	AiAnswer	answer;
	RECT		area, view;
	POINT		mid;

	if (bDoing || !AiIsOn()) return;
	if (m_phase == WM_PHASE_BUILD && (TourIsOn() || g_build.drag != DRAG_NONE || m_pDecor->BuildIsLift() || BoxIsTyping() || IsMouseRelease())) return;
	pRequest = AiPipeTake();
	if (pRequest == NULL) return;
	bDoing = TRUE;
	if (m_phase == WM_PHASE_BUILD)
	{
		AiHelper::Do(this, pRequest->tool, *pRequest->pArgument, &answer);
		if (pRequest->tool == "edit_level" && !answer.bError)
		{
			area = AiHelper::GetTouched();
			mid  = POINT((area.left + area.right) / 2, (area.top + area.bottom) / 2);
			view = m_pDecor->BuildGetView();
			InflateRect(&view, -2 * DIMOBJX, -2 * DIMOBJY);
			if (!IsRectEmpty(&area) && !PtInRect(&view, POINT(mid.x * DIMOBJX, mid.y * DIMOBJY)) && !IsUserHere(m_hWnd)) m_pDecor->BuildLookAt(mid);
			ShowNote(TX_AIBUILT);
		}
	}
	else
	{
		answer.text   = "No level is open in the editor at this moment. Ask the player to open a level there (where blocks can be placed), and then try again.";
		answer.pKind  = NULL;
		answer.bError = TRUE;
	}
	AiPipeAnswer(AiWriteAnswer(answer));
	bDoing = FALSE;
}
