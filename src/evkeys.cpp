// EvKeys.cpp
//

#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <string.h>
#include "button.h"
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "keys.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "text.h"

// Not in the original: the page where the player chooses his keys, and the buttons of his controller, see keys.h. He clicks
// the button of an action, and then presses the new key. The page comes from the settings: before a game, or in a level
// (WM_PHASE_KEYSp). It is the same one, but there it goes back to the settings of the level.

void FitText(char* pText, int width);	// evcoop.cpp

#define KEYROWS			7			// in each of the two columns
#define KEYROWY			43
#define KEYTOP			74
#define KEYLEFT			56			// the buttons, and the texts next to them
#define KEYRIGHT		352
#define KEYTEXT			(DIMBUTTONX + 8)
#define KEYWIDTH		196

static const int	g_row[2][2 * KEYROWS] =
{
	{
		KEYS_LEFT, KEYS_RIGHT, KEYS_UP, KEYS_DOWN, KEYS_JUMP, KEYS_FIRE, -1,
		KEYS_CHAT, KEYS_EMOTE, KEYS_WARP, KEYS_IDLE, KEYS_PAUSE, -1, -1
	},
	{
		-1, KEYS_JUMP, KEYS_HIGH, KEYS_SMALL, KEYS_FIRE, -1, -1,	// the first one is the stick
		KEYS_CHAT, KEYS_EMOTE, KEYS_WARP, KEYS_IDLE, KEYS_PAUSE, KEYS_MENU, -1
	}
};

static BOOL		g_bPad = FALSE;			// the page of the controller
static int		g_wait = -1;			// the row that waits for a key
static DWORD	g_padButtons = ~0u;		// those that were down the last time
static int		g_keyInfo = 0;			// what has happened: a text, or 0
static int		g_keyOther = 0;			// the action in it

BOOL CEvent::IsKeysPage()
{
	return m_phase == WM_PHASE_KEYS || m_phase == WM_PHASE_KEYSp;
}

void CEvent::KeysInit()
{
	g_bPad = m_joyIndex > 0;
	g_keyInfo = 0;
	ListJoysticks();
	KeysShow();
}

// Also when a controller was plugged in or removed.

void CEvent::KeysShow()
{
	int		i;

	if (m_nbJoy == 0) g_bPad = FALSE;
	g_wait = -1;
	for (i = 0; i < 2 * KEYROWS; i++)
	{
		SetHide(WM_BUTTON1 + i, g_row[g_bPad][i] == -1);
		SetState(WM_BUTTON1 + i, FALSE);
	}
	SetHide(WM_BUTTON15, m_nbJoy == 0);
	SetHide(WM_BUTTON16, m_nbJoy == 0);
	SetState(WM_BUTTON15, !g_bPad);
	SetState(WM_BUTTON16, g_bPad);
}

void CEvent::KeysWait(int row)
{
	if (g_wait != -1) SetState(WM_BUTTON1 + g_wait, FALSE);
	g_wait = row;
	if (row != -1) SetState(WM_BUTTON1 + row, TRUE);
	g_padButtons = ~0u; // those that are down now don't count
}

void CEvent::KeysButton(int message)
{
	int		row = message - WM_BUTTON1;

	g_keyInfo = 0;
	if (row >= 0 && row < 2 * KEYROWS)
	{
		KeysWait((row == g_wait) ? -1 : row);
		return;
	}
	KeysWait(-1);
	if (message == WM_BUTTON15 || message == WM_BUTTON16)
	{
		g_bPad = (message == WM_BUTTON16);
		KeysShow();
	}
	if (message == WM_BUTTON17) KeysUsual(g_bPad);
}

void CEvent::KeysTake(int key)
{
	g_keyOther = KeysSet(g_bPad, g_row[g_bPad][g_wait], key);
	g_keyInfo = (g_keyOther != -1) ? TX_KEYSSWAP : 0;
	KeysWait(-1);
	m_pSound->PlayImage(SOUND_CLICK, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1);
}

BOOL CEvent::KeysKey(WPARAM wParam)
{
	if (g_wait == -1)
	{
		if (wParam != VK_ESCAPE && wParam != VK_RETURN) return FALSE;
		ChangePhase(WM_PHASE_SETUP);
		return TRUE;
	}
	g_keyInfo = 0;
	if (wParam == VK_ESCAPE) KeysWait(-1);
	else if (g_bPad) return TRUE;
	else if (KeysIsAllowed(wParam)) KeysTake(wParam);
	else g_keyInfo = TX_KEYSREFUSED;
	return TRUE;
}

void CEvent::KeysDraw()
{
	char	text[200], name[100], res[100];
	POINT	pos;
	int		i, action;

	LoadString(g_bPad ? TX_KEYSTITLEPAD : TX_KEYSTITLE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);

	for (i = 0; i < 2 * KEYROWS; i++)
	{
		action = g_row[g_bPad][i];
		if (action == -1 && (!g_bPad || i != 0)) continue;
		pos = POINT(((i < KEYROWS) ? KEYLEFT : KEYRIGHT) + KEYTEXT, KEYTOP + i % KEYROWS * KEYROWY + 5);
		LoadString((action == -1) ? TX_KEYSMOVES : TX_KEYSLEFT + action, text, 100);
		FitText(text, KEYWIDTH);
		DrawTextLeft(m_pPixmap, pos, text, FONTWHITE);

		if (action == -1) LoadString(TX_KEYSSTICK, text, 100);
		else if (i == g_wait) LoadString(g_bPad ? TX_KEYSPRESSPAD : TX_KEYSPRESS, text, 100);
		else
		{
			KeysGetName(g_bPad, action, text);
			if (!g_bPad && action == KEYS_FIRE && KeysSpaceIsFire()) strcat(text, ", Space");
		}
		DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 16), text, FONTGOLD);
	}

	if (g_keyInfo == TX_KEYSSWAP)
	{
		LoadString(TX_KEYSLEFT + g_keyOther, name, 100);
		LoadString(TX_KEYSSWAP, res, 100);
		sprintf(text, res, name);
		KeysGetName(g_bPad, g_keyOther, name);
	}
	else
	{
		LoadString((g_keyInfo != 0) ? g_keyInfo : g_bPad ? TX_KEYSHINTPAD : TX_KEYSHINT, text, 100);
		LoadString((g_wait != -1) ? TX_KEYSCANCEL : (g_bPad && m_joyIndex == 0) ? TX_KEYSNOTUSED : TX_KEYSHINT2, name, 100);
	}
	DrawTextLeft(m_pPixmap, POINT(56, 414), text, FONTWHITE);
	DrawTextLeft(m_pPixmap, POINT(56, 430), name, FONTGOLD);
}

// The page with the help has one key in each line, or two together. A line only changes if the player has chosen other ones.

void CEvent::KeysHelp(int line, char* pText)
{
	static const struct { int key, with; const char* pBetween; } help[] =
	{
		{ KEYS_LEFT, KEYS_RIGHT, " or " },
		{ KEYS_JUMP, -1 },
		{ KEYS_JUMP, KEYS_UP, "+" },
		{ KEYS_JUMP, KEYS_DOWN, "+" },
		{ KEYS_UP, -1 },
		{ KEYS_DOWN, -1 },
		{ KEYS_FIRE, -1 }
	};
	static const int	pad[] = { -1, KEYS_JUMP, KEYS_HIGH, KEYS_SMALL, -1, -1, KEYS_FIRE };
	char	name[40];
	int		key, with;

	if (line >= sizeof(help) / sizeof(help[0])) return;
	if (m_joyIndex > 0)
	{
		if (pad[line] != -1 && !KeysIsUsual(TRUE, pad[line])) KeysGetName(TRUE, pad[line], pText);
		return;
	}
	key = help[line].key;
	with = help[line].with;
	if (KeysIsUsual(FALSE, key) && (with == -1 || KeysIsUsual(FALSE, with)) && (key != KEYS_FIRE || KeysSpaceIsFire())) return;
	KeysGetName(FALSE, key, pText);
	if (with != -1)
	{
		KeysGetName(FALSE, with, name);
		strcat(pText, help[line].pBetween);
		strcat(pText, name);
	}
	FitText(pText, 114);
}

/////////////////////////////////////////////////////////////////////////////
// The controller

// Moves, jumps and the action are in ReadInput. The other buttons do the same as their keys. While he types a message, the
// button for the chat sends it, and the one for the menu closes the line, like Enter and Esc.

void CEvent::PadKeys()
{
	static const int	action[] = { KEYS_MENU, KEYS_CHAT, KEYS_EMOTE, KEYS_WARP, KEYS_IDLE, KEYS_PAUSE };
	JOYINFOEX	info;
	DWORD		old = g_padButtons;
	BOOL		bPage = IsKeysPage();
	BOOL		bLevel = m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST;
	BOOL		bMenu = m_phase == WM_PHASE_STOP || m_phase == WM_PHASE_HELP;
	UINT		key;
	int			i;

	KeysUsePad(m_joyIndex > 0);
	if (bPage ? (g_wait == -1 || !g_bPad || m_nbJoy == 0) : (m_joyIndex == 0 || m_bDemoPlay || RecIsShown() || (!bLevel && !bMenu)))
	{
		g_padButtons = ~0u;
		return;
	}
	ZeroMemory(&info, sizeof(info));
	info.dwSize = sizeof(info);
	info.dwFlags = JOY_RETURNBUTTONS;
	if (GetForegroundWindow() != m_hWnd || joyGetPosEx((m_joyIndex > 0) ? m_joyID : m_joyIDList[0], &info) != JOYERR_NOERROR)
	{
		g_padButtons = ~0u;
		return;
	}
	g_padButtons = info.dwButtons;

	if (bPage)
	{
		for (i = 0; i < PADBUTTONS && !(info.dwButtons & ~old & (1u << i)); i++);
		if (i < PADBUTTONS) KeysTake(i + 1);
		return;
	}
	for (i = 0; i < sizeof(action) / sizeof(action[0]); i++)
	{
		key = KeysGetUsual(action[i]);
		if (action[i] == KEYS_EMOTE && !PadIsDown(info.dwButtons, KEYS_EMOTE) && PadIsDown(old, KEYS_EMOTE)) KeysPress(key, FALSE);
		if (!PadIsDown(info.dwButtons & ~old, action[i])) continue;
		if (action[i] != KEYS_MENU)
		{
			if (!bLevel || (IsTalking() && action[i] != KEYS_CHAT)) continue;
			if (IsTalking()) key = VK_RETURN;
		}
		KeysPress(key, TRUE);
		return; // it can be another page now
	}
}
