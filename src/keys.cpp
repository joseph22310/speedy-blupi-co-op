// Keys.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "def.h"
#include "event.h"
#include "keys.h"
#include "settings.h"

extern CEvent*	g_pEvent;

// Not in the original: the keys that the player has chosen, see keys.h.

static const UINT	g_usual[KEYS_MAX] =
{
	VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN, VK_CONTROL, VK_SHIFT, 'T', 'V', VK_TAB, 'I', VK_PAUSE, VK_ESCAPE, 0, 0
};

// The first four are those of the original. The next ones are at the top of most controllers.

static const int	g_usualPad[KEYS_MAX] =
{
	0, 0, 0, 0, 1, 4, 7, 5, 6, 0, 0, 8, 2, 3
};

static WORD		g_down[256];			// what this key has been turned into while it is down, + 1
static UINT		g_real = 0;
static BOOL		g_bPress = FALSE;		// it comes from the controller
static BOOL		g_bPad = FALSE;

UINT KeysGetUsual(int action)
{
	return g_usual[action];
}

// The others always have the same meaning in a level: the menu, help, speed, zoom...

BOOL KeysIsAllowed(int key)
{
	if (key <= VK_CANCEL || key >= 255) return FALSE;
	if (key >= VK_F1 && key <= VK_F24) return FALSE;
	switch (key)
	{
	case VK_ESCAPE:
	case VK_MENU:
	case VK_LWIN:
	case VK_RWIN:
	case VK_APPS:
	case VK_NUMLOCK:
	case VK_SNAPSHOT:
	case VK_ADD:
	case VK_SUBTRACT:
	case VK_OEM_PLUS:
	case VK_OEM_MINUS:
	case VK_PROCESSKEY:
	case VK_PACKET:
		return FALSE;
	}
	return TRUE;
}

static BOOL Has(BOOL bPad, int action)
{
	return bPad ? action >= KEYS_JUMP : action <= KEYS_PAUSE;
}

static int GetPlace(BOOL bPad, int action)
{
	return bPad ? SET_PAD + action - KEYS_JUMP : SET_KEY + action;
}

int KeysGet(BOOL bPad, int action)
{
	int		key;

	if (!Has(bPad, action)) return bPad ? 0 : g_usual[action];
	key = GetSetting(GetPlace(bPad, action));
	if (bPad) return (key >= 0 && key <= PADBUTTONS) ? key : g_usualPad[action];
	return KeysIsAllowed(key) ? key : g_usual[action];
}

BOOL KeysIsUsual(BOOL bPad, int action)
{
	return KeysGet(bPad, action) == (bPad ? g_usualPad[action] : (int)g_usual[action]);
}

// If another action has this key, the two change places: so there is always a key for everything.

int KeysSet(BOOL bPad, int action, int key)
{
	int		old = KeysGet(bPad, action);
	int		i, other = -1;

	if (old == key) return -1;
	for (i = 0; i < KEYS_MAX; i++)
	{
		if (i == action || !Has(bPad, i) || KeysGet(bPad, i) != key) continue;
		SetSetting(GetPlace(bPad, i), old);
		other = i;
	}
	SetSetting(GetPlace(bPad, action), key);
	return other;
}

void KeysUsual(BOOL bPad)
{
	int		i;

	for (i = 0; i < KEYS_MAX; i++)
	{
		if (Has(bPad, i)) SetSetting(GetPlace(bPad, i), NOSETTING);
	}
}

/////////////////////////////////////////////////////////////////////////////

static BOOL IsUsual(UINT key)
{
	int		i;

	for (i = 0; i <= KEYS_PAUSE; i++)
	{
		if (g_usual[i] == key) return TRUE;
	}
	return key == VK_SPACE;
}

// A usual key does nothing any more if the player has chosen another one. The space bar is a second key for the action, like
// in the original, as long as it isn't there for something else.

static UINT Translate(UINT key)
{
	int		i;

	for (i = 0; i <= KEYS_PAUSE; i++)
	{
		if (KeysGet(FALSE, i) == (int)key) return g_usual[i];
	}
	return (key != VK_SPACE && IsUsual(key)) ? 0 : key;
}

BOOL KeysSpaceIsFire()
{
	return Translate(VK_SPACE) == VK_SPACE;
}

// The key can go up in another phase than it has come down, or the player has chosen another one meanwhile. So what it does
// is decided when it comes down.

UINT KeysDown(UINT key, BOOL bRepeat, BOOL bLevel)
{
	UINT	usual = key;

	g_real = g_bPress ? 0 : key;
	if (g_bPress || key >= 256) return key;

	if (bRepeat && g_down[key] != 0 && (g_down[key] != key + 1 || IsUsual(key)))
	{
		return bLevel ? g_down[key] - 1 : key;
	}
	if (bLevel) usual = Translate(key);
	g_down[key] = usual + 1;
	return usual;
}

UINT KeysUp(UINT key)
{
	UINT	usual = key;

	if (g_bPress || key >= 256) return key;
	if (g_down[key] != 0) usual = g_down[key] - 1;
	g_down[key] = 0;
	return usual;
}

UINT KeysReal()
{
	return g_real;
}

BOOL KeysIsMove(UINT key)
{
	int		i;

	for (i = KEYS_LEFT; i <= KEYS_FIRE; i++)
	{
		if (g_usual[i] == key) return TRUE;
	}
	return FALSE;
}

void KeysPress(UINT key, BOOL bDown)
{
	g_bPress = TRUE;
	g_pEvent->TreatEventBase(bDown ? WM_KEYDOWN : WM_KEYUP, key, 0);
	g_bPress = FALSE;
}

void KeysUsePad(BOOL bPad)
{
	g_bPad = bPad;
}

BOOL PadIsDown(DWORD buttons, int action)
{
	int		button = KeysGet(TRUE, action);

	return button != 0 && (buttons >> (button - 1) & 1);
}

/////////////////////////////////////////////////////////////////////////////
// Names

static void GetKeyName(int key, char* pName)
{
	static const struct { int key; const char* pName; } name[] =
	{
		{ VK_LEFT,		"Left arrow" },
		{ VK_RIGHT,		"Right arrow" },
		{ VK_UP,		"Up arrow" },
		{ VK_DOWN,		"Down arrow" },
		{ VK_CONTROL,	"Ctrl" },
		{ VK_SHIFT,		"Shift" },
		{ VK_TAB,		"Tab" },
		{ VK_ESCAPE,	"Esc" },
		{ VK_PAUSE,		"Pause" },
		{ VK_SPACE,		"Space" },
		{ VK_RETURN,	"Enter" },
		{ VK_BACK,		"Backspace" },
		{ VK_CAPITAL,	"Caps Lock" },
		{ VK_SCROLL,	"Scroll Lock" },
		{ VK_INSERT,	"Insert" },
		{ VK_DELETE,	"Delete" },
		{ VK_HOME,		"Home" },
		{ VK_END,		"End" },
		{ VK_PRIOR,		"Page Up" },
		{ VK_NEXT,		"Page Down" },
		{ VK_CLEAR,		"Num 5" },		// without Num Lock
		{ VK_MULTIPLY,	"Num *" },
		{ VK_DIVIDE,	"Num /" },
		{ VK_DECIMAL,	"Num ." }
	};
	int		i;
	UINT	c;

	for (i = 0; i < sizeof(name) / sizeof(name[0]); i++)
	{
		if (name[i].key != key) continue;
		strcpy(pName, name[i].pName);
		return;
	}
	if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9)
	{
		sprintf(pName, "Num %d", key - VK_NUMPAD0);
		return;
	}
	c = MapVirtualKeyA(key, 2) & 0xFF; // MAPVK_VK_TO_CHAR: the letter or sign on this keyboard
	if (c > ' ' && c != 127) sprintf(pName, "%c", c);
	else sprintf(pName, "Key %d", key);
}

void KeysGetName(BOOL bPad, int action, char* pName)
{
	int		key = KeysGet(bPad, action);

	if (key == 0) strcpy(pName, "none");
	else if (bPad) sprintf(pName, "button %d", key);
	else GetKeyName(key, pName);
}

BOOL KeysIsPad()
{
	return g_bPad;
}

BOOL KeysGetHint(int action, char* pName)
{
	BOOL	bPad = g_bPad && KeysGet(TRUE, action) != 0;

	KeysGetName(bPad, action, pName);
	return bPad || !KeysIsUsual(FALSE, action);
}

// W, A, S and D together are "WASD".

static BOOL GetMoves(char* pName)
{
	static const int	order[4] = { KEYS_UP, KEYS_LEFT, KEYS_DOWN, KEYS_RIGHT };
	char	name[4][40];
	BOOL	bOwn = FALSE, bLetters = TRUE;
	int		i;

	if (g_bPad)
	{
		strcpy(pName, "Stick");
		return TRUE;
	}
	for (i = 0; i < 4; i++)
	{
		KeysGetName(FALSE, order[i], name[i]);
		if (!KeysIsUsual(FALSE, order[i])) bOwn = TRUE;
		if (name[i][1] != 0) bLetters = FALSE;
	}
	if (bLetters) sprintf(pName, "%s%s%s%s", name[0], name[1], name[2], name[3]);
	else strcpy(pName, bOwn ? "Own keys" : "Arrows");
	return bOwn;
}

// The texts of the original and of the hints name the usual keys. In the second part, %L and the others are the chosen ones.
// Nothing is changed as long as they are the usual ones. The controller has its own texts in the original, with the letters
// of its first buttons: they are changed if other buttons do this now.

typedef struct
{
	const char*	pFrom;
	const char*	pTo;
}
Word;

static const Word	g_word[] =
{
	{ "the Right arrow",	"%R" },
	{ "the Up arrow",		"%U" },
	{ "the Down arrow",		"%D" },
	{ "the Up key",			"%U" },
	{ "Up and Right arrows",	"%U and %R" },
	{ "press Right and",	"press %R and" },
	{ "Left, Right:",		"%L, %R:" },
	{ "Left or Right",		"%L or %R" },
	{ "Arrows",				"%M" },
	{ "Space:",				"%F:" },
	{ "Ctrl",				"%J" },
	{ "Press I ",			"Press %I " },
	{ "hold V,",			"hold %V," },
	{ "go of V:",			"go of %V:" },
	{ NULL }
};

static const Word	g_wordPad[] =
{
	{ "press A ",			"press %J " },
	{ "pressing A,",		"pressing %J," },
	{ "Press B ",			"Press %H " },
	{ "pressing B.",		"pressing %H." },
	{ "the B button",		"%H" },
	{ "the C button",		"%S" },
	{ "Arrows",				"%M" },
	{ "Space:",				"%F:" },
	{ "Press I ",			"Press %I " },
	{ "hold V,",			"hold %V," },
	{ "go of V:",			"go of %V:" },
	{ NULL }
};

static BOOL IsOwn(char letter, char* pName)
{
	static const char	letters[] = "LRUDJF?V?I??HS"; // in the order of the actions
	int		action;

	if (letter == 'M') return GetMoves(pName);
	action = strchr(letters, letter) - letters;
	if (KeysGetHint(action, pName))
	{
		if (action == KEYS_JUMP || action == KEYS_HIGH || action == KEYS_SMALL) return !KeysIsUsual(g_bPad, action);
		return TRUE;
	}
	return letter == 'F' && !KeysSpaceIsFire();
}

void KeysFix(char* pText)
{
	char	text[100], res[400], name[40];
	char*	pOut = res;
	const char*	pIn = pText;
	const char*	pTo;
	const Word*	pWord;
	BOOL	bOwn;
	int		len;

	while (*pIn != 0 && pOut < res + 250)
	{
		for (pWord = g_bPad ? g_wordPad : g_word; pWord->pFrom != NULL; pWord++)
		{
			if (strncmp(pIn, pWord->pFrom, strlen(pWord->pFrom)) == 0) break;
		}
		bOwn = FALSE;
		len = 0;
		for (pTo = pWord->pFrom != NULL ? pWord->pTo : ""; *pTo != 0; pTo++)
		{
			if (*pTo != '%')
			{
				text[len++] = *pTo;
				continue;
			}
			if (IsOwn(*++pTo, name)) bOwn = TRUE;
			strcpy(text + len, name);
			len += strlen(name);
		}
		if (!bOwn)
		{
			*pOut++ = *pIn++;
			continue;
		}
		text[len] = 0;
		strcpy(pOut, text);
		pOut += len;
		pIn += strlen(pWord->pFrom);
	}
	*pOut = 0;
	res[99] = 0;
	strcpy(pText, res);
}
