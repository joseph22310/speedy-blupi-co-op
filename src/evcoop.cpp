// EvCoop.cpp
//

#include <windows.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "cheats.h"
#include "colors.h"
#include "coop.h"
#include "coopsave.h"
#include "keys.h"
#include "deccustom.h"
#include "decor.h"
#include "emote.h"
#include "event.h"
#include "folders.h"
#include "game.h"
#include "hub.h"
#include "hubgame.h"
#include "joint.h"
#include "levels.h"
#include "misc.h"
#include "network.h"
#include "notice.h"
#include "pixmap.h"
#include "replay.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: the screens for several players in the levels for one player, see coop.h. The battles
// have the screens of the original, and use the same functions for everything else.

void FitText(char* pText, int width);

static BOOL		g_bProgress = FALSE;	// the doors and lives in memory are not those of the player
static BOOL		g_bNewGame = FALSE;		// the lobby appears for the first time
static BOOL		g_bColor = FALSE;		// the player has asked for another color
static int		g_map = 0;				// the level that the lobby shows
static BYTE		g_doors[200];			// host: the doors in his save, for the game that they play
static char		g_save[2][150] = { "", "" };	// host: the name of his save, and how many doors are open in it
static BOOL		g_bOptions = FALSE;				// he comes back from its settings, or from the page of the players
static BOOL		g_bSecret = TRUE;		// host: the code and the addresses of his game can't be seen on the screen
static char		g_address[41] = "";		// what stands in the line for the code of a game
static BOOL		g_bTalk = FALSE;		// he is typing a message in a level
static int		g_internet = -1;		// what the lobby has told about it: a ROUTER, or -1
static char		g_code[16];
static char		g_title[100] = "";		// of the level from the editor that the lobby shows

// In a game with others, the levels change the doors of nobody: they are read again from the file of the
// player when he goes back to his own game. Until then, WriteInfo must not write anything.

void CoopSetProgress(BOOL bProgress)
{
	g_bProgress = bProgress;
}

BOOL CoopGetProgress()
{
	return g_bProgress;
}

// Goes on in the level while the player is in one of the menus, because the others don't wait for him.

static BOOL IsLevelPhase(UINT phase)
{
	return phase == WM_PHASE_PLAY ||
		phase == WM_PHASE_STOP ||
		phase == WM_PHASE_SETUPp ||
		phase == WM_PHASE_KEYSp ||
		phase == WM_PHASE_HELP ||
		phase == WM_PHASE_CHEAT ||
		phase == WM_PHASE_PLAYERS ||
		phase == WM_PHASE_GAMEWRITE || // the host saves it, see coopsave.h
		phase == WM_PHASE_GAMEREADp;
}

BOOL CEvent::IsLevelRunning()
{
	return CoopIsPlaying() && IsLevelPhase(m_phase);
}

// For CDecor::ChangePhase.

UINT CEvent::GetLevelPhase()
{
	return IsLevelRunning() ? WM_PHASE_PLAY : m_phase;
}

// Everything that has to do with the network, for each picture.

void CEvent::NetStep()
{
	static BOOL	bStep = FALSE;
	CoopEvent	event;

	if (bStep) return;
	bStep = TRUE;

	m_pNetwork->Update();
	CoopUpdate();
	if (m_phase == WM_PHASE_SESSION) SessionStep();
	while (!m_bRunMovie && CoopGetEvent(&event)) TreatCoop(&event); // the winner of a battle sees his film first
	CoopInternetStep();
	CustomStep();
	JointStep();
	CopyHubStep();
	BuildSaveStep();
	CoopLogTraffic();
	m_pNetwork->Update(); // what is new goes out at once

	bStep = FALSE;
}

// Only what comes from a recording.

void CEvent::ReplayStep()
{
	CoopEvent	event;

	CoopUpdate();
	while (CoopGetEvent(&event)) TreatCoop(&event);
}

/////////////////////////////////////////////////////////////////////////////
// Name of the player

// The name that the others see has a file of its own. It has nothing to do with the names of the saves: the player
// types it once, before his first game with others, and can change it later (WM_PHASE_NETNAME).

#define NETNAMEFILE		"data\\netname.def"

static char		g_netName[COOP_NAME + 1] = "";
static BOOL		g_bNetName = FALSE;		// has the file been read?
static BOOL		g_bNetNameExport;		// he types it to export a level, not to play with others

// "Player #1" would be the same for everybody.

BOOL IsRealName(const char* pName)
{
	char	res[100], text[110];
	int		i;

	for (i = 0; pName[i] == ' '; i++);
	if (pName[i] == 0) return FALSE;

	LoadString(TX_READINFO, res, 100);
	for (i = 0; i < 100; i++)
	{
		sprintf(text, res, i);
		if (_stricmp(pName, text) == 0) return FALSE;
	}
	return TRUE;
}

// Without the spaces around it, and not longer than what the others get.

static void TakeNetName(const char* pName)
{
	int		lg;

	while (*pName == ' ') pName++;
	for (lg = 0; lg < COOP_NAME && (BYTE)pName[lg] >= ' '; lg++) g_netName[lg] = pName[lg];
	while (lg > 0 && g_netName[lg - 1] == ' ') lg--;
	g_netName[lg] = 0;
}

// Returns NULL if the player has never typed one.

char* CEvent::GetNetName()
{
	FILE*	file;
	char	line[100];

	if (!g_bNetName)
	{
		g_bNetName = TRUE;
		file = fopen(NETNAMEFILE, "rb");
		if (file != NULL)
		{
			if (fgets(line, sizeof(line), file) != NULL) TakeNetName(line);
			fclose(file);
		}
	}
	return IsRealName(g_netName) ? g_netName : NULL;
}

// The player has typed his name. If there is no place for the file, the game knows it until it ends.

BOOL CEvent::SetNetName()
{
	FILE*	file;

	if (!IsRealName(m_textInput)) return FALSE;
	g_bNetName = TRUE;
	TakeNetName(m_textInput);
	file = fopen(NETNAMEFILE, "wb");
	if (file != NULL)
	{
		fprintf(file, "%s\r\n", g_netName);
		fclose(file);
	}
	return TRUE;
}

// What stands there when he has to type it: the present name. The first time it is that of his save, or the first one
// of his other saves. A copy of the save of a host has not his own name, see evcopy.cpp.

void CEvent::NetNameSetExport(BOOL bExport)
{
	g_bNetNameExport = bExport;
}

BOOL CEvent::NetNameIsExport()
{
	return g_bNetNameExport;
}

void CEvent::NetNameInit()
{
	char	name[100];
	char*	pName = GetNetName();
	int		i;

	SetHide(WM_PHASE_SERVICE, pName == NULL && !g_bNetNameExport); // without a name, he can't go on
	if (pName == NULL && IsRealName(m_name) && !IsCopy(m_gamer)) pName = m_name;
	for (i = 1; i <= MAXGAMER && pName == NULL; i++)
	{
		if (ReadName(i, name) && IsRealName(name) && !IsCopy(i)) pName = name;
	}
	m_textInput[0] = 0;
	if (pName != NULL) strncat(m_textInput, pName, COOP_NAME);
}

void CEvent::NetNameDraw()
{
	DrawTextCenter(TX_NETNAME, LXIMAGE / 2, 102, FONTGOLD);
	DrawTextCenter(g_bNetNameExport ? TX_MAKERTYPE : TX_NETNAMETYPE, LXIMAGE / 2, 190, FONTWHITE);
	PutTextInputBox(POINT(LXIMAGE / 2, 232));
	SetEnable(WM_PHASE_DONETNAME, IsRealName(m_textInput));
}

// The page that exports a level tells whose name is in it. It is his own one, and he can change it there, unless somebody else
// has made the level.

BOOL CEvent::MakerIsMine()
{
	return !m_bBuildOfficialMissions && m_pDecor->GetMaker()[0] == 0;
}

void CEvent::MakerDraw()
{
	char	res[100], text[150];
	const char*	pName = MakerIsMine() ? GetNetName() : m_pDecor->GetMaker();

	if (m_bBuildOfficialMissions || pName == NULL || pName[0] == 0) return;
	LoadString(TX_MAKER, res, 100);
	sprintf(text, res, pName);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 358), text, FONTGOLD);
}

// Next to the button that changes it, in the list of the games.

void CEvent::NetNameDrawMenu()
{
	char	text[100];
	char*	pName = GetNetName();
	POINT	pos = GetButtonPos(GetButtonIndex(WM_PHASE_NETNAME));

	if (pName == NULL) return;
	pos.x += DIMBUTTONX + 10;
	pos.y += 12;
	LoadString(TX_NETNAMEIS, text, 100);
	DrawTextLeft(m_pPixmap, pos, text, FONTWHITE);
	DrawTextLeft(m_pPixmap, POINT(pos.x + GetTextWidth(text) + 8, pos.y), pName, FONTGOLD);
}

/////////////////////////////////////////////////////////////////////////////
// List of the games

// The button for several players leads here at once. The page has all games in the player's own network, co-op and battles,
// and a line for the code of a game that is somewhere else. The original has a page before it to choose the kind of
// connection, and another one for the name of a new game.

#define SESSIONROWS		3
#define SESSIONNAME		170		// the texts of a game
#define SESSIONKIND		346
#define SESSIONRUNNING	408
#define SESSIONSTATUS	226
#define CODEX			120		// the line for the code
#define CODEY			262
#define CODEWIDTH		362
#define CODEHEIGHT		32

static BOOL		g_bCodeTyped = FALSE;	// the player has typed something after he has chosen a game in the list

static int CountOnPage(int nb, int offset)
{
	return min(max(nb - offset, 0), SESSIONROWS);
}

void CEvent::SessionInit()
{
	strcpy(m_textInput, g_address);
	m_textHiliStart = 0;
	m_textHiliEnd = strlen(m_textInput);
	m_textCursorIndex = 0;
	g_bCodeTyped = FALSE;
	m_fileIndex = m_filePageOffset = 0;
	NetEnumSessions();
	SessionShow();
}

// The games come and go in the list while the player looks at it.

void CEvent::SessionStep()
{
	int		step = m_pNetwork->JoinStep();
	BOOL	bBattle = (m_pNetwork->GetKind() == NETKIND_BATTLE);

	if (step == NETJOIN_READY)
	{
		m_pNetwork->FreeSessionList();
		if (CoopJoin(m_pNetwork->GetLink(), GetNetName(), max(GetSetting(SET_COOPCOLOR), 0), HasFirstGame(), bBattle))
		{
			g_bNewGame = TRUE;
			ChangePhase(GetLobbyPhase());
			return;
		}
		CoopClose();
		m_pNetwork->Close();
		m_pNetwork->SetError(LINKEND_LOST);
	}
	SessionShow();
}

void CEvent::SessionShow()
{
	int		i, icon;
	BOOL	bWait = m_pNetwork->IsJoining();

	if (strcmp(g_address, m_textInput) != 0)
	{
		strncpy(g_address, m_textInput, sizeof(g_address) - 1);
		g_bCodeTyped = TRUE;
	}

	m_nbFiles = m_pNetwork->GetNbSessions();
	if (m_fileIndex >= m_nbFiles) m_fileIndex = max(m_nbFiles - 1, 0);
	if (m_filePageOffset >= m_nbFiles) m_filePageOffset = max(m_nbFiles - 1, 0) / SESSIONROWS * SESSIONROWS;
	SetHide(WM_BUTTON10, m_filePageOffset == 0);
	SetHide(WM_BUTTON11, m_filePageOffset + SESSIONROWS >= m_nbFiles);
	for (i = 0; i < SESSIONROWS; i++)
	{
		SetHide(WM_BUTTON1 + i, i >= CountOnPage(m_nbFiles, m_filePageOffset));
		if (GetState(WM_BUTTON1 + i) != (m_filePageOffset + i == m_fileIndex)) SetState(WM_BUTTON1 + i, m_filePageOffset + i == m_fileIndex);
		icon = (m_pNetwork->GetSessionKind(m_filePageOffset + i) == NETKIND_BATTLE) ? IC_BT_BATTLE : IC_BT_TOGETHER;
		SetIconMenu(WM_BUTTON1 + i, &icon, 1);
	}
	SetEnable(WM_PHASE_DP_JOIN, m_nbFiles != 0 && !bWait);
	SetEnable(WM_PHASE_DOADDRESS, m_textInput[0] != 0 && !bWait);
	SetEnable(WM_PHASE_DP_CREATELOBBY, !bWait);
	SetEnable(WM_PHASE_NETNAME, !bWait);
	SetEnable(WM_PHASE_PORT, !bWait);
}

void CEvent::SessionButton(int message)
{
	if (message >= WM_BUTTON1 && message < WM_BUTTON1 + SESSIONROWS)
	{
		m_fileIndex = message - WM_BUTTON1 + m_filePageOffset;
		g_bCodeTyped = FALSE;
	}
	if (message == WM_BUTTON10) m_filePageOffset = max(m_filePageOffset - SESSIONROWS, 0);
	if (message == WM_BUTTON11 && m_filePageOffset + SESSIONROWS < m_nbFiles) m_filePageOffset += SESSIONROWS;
	SessionShow();
}

// Return joins the game that the player has dealt with last: the one with the code that he has typed, or the one that he has
// chosen in the list.

BOOL CEvent::SessionEnter()
{
	SessionShow();
	if (m_pNetwork->IsJoining()) return TRUE;
	if (m_textInput[0] != 0 && (g_bCodeTyped || m_nbFiles == 0)) return AddressJoin();
	if (m_nbFiles != 0) ChangePhase(WM_PHASE_DP_JOIN);
	return TRUE;
}

// SessionStep shows how it goes on.

BOOL CEvent::AddressJoin()
{
	if (m_textInput[0] == 0) return FALSE;
	m_pNetwork->JoinAddress(m_textInput);
	return TRUE;
}

void CEvent::SessionDraw()
{
	char	text[200], nb[100];
	char*	pNb;
	POINT	pos;
	RECT	rect;
	int		i, id = 0;

	LoadString(0xF3, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 31), text, FONTGOLD);
	LoadString(0xF4, text, 100);
	DrawTextLeft(m_pPixmap, POINT(CODEX, 79), text, FONTWHITE);

	for (i = 0; i < CountOnPage(m_nbFiles, m_filePageOffset); i++)
	{
		pos = POINT(SESSIONNAME, GetButtonPos(GetButtonIndex(WM_BUTTON1 + i)).y + 12);
		strncpy(text, m_pNetwork->GetSessionName(m_filePageOffset + i), 99);
		text[99] = 0;
		pNb = strrchr(text, ' '); // behind it, there is how many players it has
		strcpy(nb, (pNb == NULL) ? "" : pNb);
		if (pNb != NULL) *pNb = 0;
		FitText(text, SESSIONKIND - SESSIONNAME - 8 - GetTextWidth(nb));
		strcat(text, nb);
		DrawTextLeft(m_pPixmap, pos, text, m_filePageOffset + i == m_fileIndex ? FONTSELECTED : FONTWHITE);
		LoadString((m_pNetwork->GetSessionKind(m_filePageOffset + i) == NETKIND_BATTLE) ? TX_MODEBATTLE : TX_MODECOOP, text, 100);
		DrawTextLeft(m_pPixmap, POINT(SESSIONKIND, pos.y), text, FONTGOLD);
		if (!m_pNetwork->IsSessionRunning(m_filePageOffset + i)) continue;
		LoadString(TX_LISTPROGRESS, text, 100); // they play already. Joining is still possible
		DrawTextLeft(m_pPixmap, POINT(SESSIONRUNNING, pos.y), text, FONTWHITE);
	}
	if (m_nbFiles == 0)
	{
		LoadString(TX_NETSEARCH, text, 100);
		DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 160), text, FONTWHITE);
	}

	// What happens at the moment, or why it hasn't worked.
	if (m_pNetwork->IsJoining()) id = TX_NETJOIN;
	else if (m_pNetwork->GetError() != LINKEND_NONE) id = TX_NETEND_1 + m_pNetwork->GetError() - LINKEND_SOCKET;
	if (id != 0)
	{
		LoadString(id, text, 100);
		DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, SESSIONSTATUS), text, FONTGOLD);
	}

	LoadString(TX_LISTCODE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(CODEX, CODEY - 18), text, FONTWHITE);
	SetRect(&rect, CODEX, CODEY, CODEX + CODEWIDTH, CODEY + CODEHEIGHT);
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 224);
	if (m_textInput[0] == 0)
	{
		LoadString(TX_LISTCODEHINT, text, 100);
		m_pPixmap->SetInk(256, RGB(200, 200, 200));
		DrawText(m_pPixmap, POINT(CODEX + 14, CODEY + 11), text, FONTLITTLE);
		m_pPixmap->SetInk(256);
	}
	PutTextInputBox(POINT((m_textInput[0] == 0) ? CODEX + 8 : CODEX + CODEWIDTH / 2, CODEY + 8));

	NetNameDrawMenu();

	LoadString(TX_LISTJOIN, text, 100);
	pos = GetButtonPos(GetButtonIndex(WM_PHASE_DP_JOIN));
	DrawTextLeft(m_pPixmap, POINT(pos.x + DIMBUTTONX + 6, pos.y + 12), text, FONTWHITE);
	LoadString(TX_LISTNEW, text, 100);
	pos = GetButtonPos(GetButtonIndex(WM_PHASE_DP_CREATELOBBY));
	DrawTextLeft(m_pPixmap, POINT(pos.x + DIMBUTTONX + 6, pos.y + 12), text, FONTWHITE);

	LoadString(TX_RECORDS, text, sizeof(text));
	DrawTextLeft(m_pPixmap, POINT(388 - GetTextWidth(text) / 2, 425), text, FONTWHITE);
}

// The port of the games that this player makes. Without a number, it is the usual one again.

static int GetTypedPort(const char* pText)
{
	int		port = atoi(pText);

	if (pText[0] == 0) return LINK_PORT;
	return (port < 1 || port > 0xFFFF) ? 0 : port;
}

void CEvent::PortInit()
{
	sprintf(m_textInput, "%d", NetGetPort());
	m_textHiliStart = 0;
	m_textHiliEnd = strlen(m_textInput);
	m_textCursorIndex = 0;
}

void CEvent::PortDraw()
{
	char	res[100], text[100];

	LoadString(TX_BUTTON_PORT, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 103), text, FONTGOLD);
	LoadString(TX_NETPORT, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 190), text, FONTWHITE);
	PutTextInputBox(POINT(LXIMAGE / 2, 232));
	LoadString(TX_NETPORTHINT, res, 100);
	sprintf(text, res, LINK_PORT);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 262), text, FONTLITTLE);
	SetEnable(WM_PHASE_DOPORT, GetTypedPort(m_textInput) != 0);
}

BOOL CEvent::PortSet()
{
	int		port = GetTypedPort(m_textInput);

	if (port == 0) return FALSE;
	SetSetting(SET_HOSTPORT, (port == LINK_PORT) ? NOSETTING : port);
	return ChangePhase(WM_PHASE_SESSION);
}

// Ctrl+V: a code from a friend is often in a message.

void CEvent::PasteText()
{
	HANDLE	hData;
	char*	pData;
	char	text[41];
	int		i, nb = 0;

	if (!OpenClipboard(m_hWnd)) return;
	hData = GetClipboardData(CF_TEXT);
	pData = (hData == NULL) ? NULL : (char*)GlobalLock(hData);
	if (pData != NULL)
	{
		while (*pData != 0 && (BYTE)*pData <= ' ') pData++;
		while (nb < 40 && (BYTE)pData[nb] >= ' ')
		{
			text[nb] = pData[nb];
			nb++;
		}
		GlobalUnlock(hData);
	}
	CloseClipboard();
	if (nb > 0) // it is a whole code, address or port: it takes the place of what was there
	{
		m_textHiliStart = 0;
		m_textHiliEnd = strlen(m_textInput);
	}
	for (i = 0; i < nb; i++) TreatTextInput(WM_CHAR, (BYTE)text[i], 0);
}

/////////////////////////////////////////////////////////////////////////////
// Internet

// The lobby tells the host how the others can join, as soon as the router has answered, and again if this changes.
// First for friends over the internet: the code is the title of the lobby. The address of this computer in its own
// network comes last, because nobody else can use it.

void CEvent::CoopInternetStep()
{
	char	list[1][32] = { "" };
	char	code[16], address[32], own[40], res[250], text[300];
	int		state, old, help;

	if ((!IsCoopLobby() && m_phase != WM_PHASE_MULTI) || !CoopIsHost()) return; // from the page of the players, he comes back
	state = m_pNetwork->GetInternet(code);
	if (state == g_internet && strcmp(code, g_code) == 0) return;
	old = g_internet;
	g_internet = state;
	strcpy(g_code, code);
	CoopChange();
	if (state == ROUTER_WAIT) return;

	m_pNetwork->GetInternetAddress(address);
	if (m_pNetwork->GetLink()->GetAddresses(list, 1) == 0)
	{
		LoadString(TX_NETHELP_NONE, text, sizeof(text));
		CoopPushChat(text);
		return;
	}
	strcpy(own, list[0]);
	if (NetGetPort() != LINK_PORT) sprintf(own + strlen(own), ":%d", NetGetPort());

	if (state == ROUTER_OPEN)
	{
		LoadString((old == ROUTER_CLOSED || old == ROUTER_BLOCKED || old == ROUTER_UNSURE || old == ROUTER_SHARED) ? TX_NETHELP_NOWOPEN : TX_NETHELP_OPEN, res, sizeof(res));
		sprintf(text, res, address);
		CoopPushChat(text);
	}
	if (state == ROUTER_CLOSED || state == ROUTER_BLOCKED || state == ROUTER_UNSURE)
	{
		help = (state == ROUTER_CLOSED) ? TX_NETHELP_CLOSED : (state == ROUTER_BLOCKED) ? TX_NETHELP_BLOCKED : TX_NETHELP_UNSURE;
		LoadString(help, res, sizeof(res));
		sprintf(text, res, NetGetPort(), list[0]);
		CoopPushChat(text);
		LoadString((address[0] != 0) ? TX_NETHELP_CODE : (NetGetPort() == LINK_PORT) ? TX_NETHELP_ADDRESS : TX_NETHELP_ADDRPORT, res, sizeof(res));
		if (address[0] != 0) sprintf(text, res, address);
		else sprintf(text, res, NetGetPort());
		CoopPushChat(text);
	}
	if (state == ROUTER_SHARED)
	{
		LoadString(TX_NETHELP_SHARED, text, sizeof(text));
		CoopPushChat(text);
	}
	if (strncmp(address, list[0], strlen(list[0])) != 0 || address[strlen(list[0])] != ':') // there can be no router
	{
		LoadString(TX_COOPADDRESS, res, sizeof(res));
		sprintf(text, res, own);
		CoopPushChat(text);
	}
	if (state == ROUTER_OFF)
	{
		LoadString(CoopIsBattle() ? TX_NETHELP_OFF : TX_NETHELP_OFFSET, text, sizeof(text));
		CoopPushChat(text);
	}
}

// The title of the lobby. For the host, it is the code of his game.

// The code and the addresses are hidden until the host presses the button with the eye, so that nobody finds them in a
// picture or a film of his screen. Only what is drawn changes: the code can be copied all the time.

#define SECRETTEXT	"********"

// Copies a line of the chat. Every address in it is hidden, also one that somebody has typed: four numbers, and
// perhaps the port.

void CEvent::GetChatLine(int line, char* pText)
{
	const char*	pChat = m_chatZone[line];
	const char*	pStart = pChat;
	int			part[4], lg;

	while (*pChat != 0)
	{
		if (CoopIsHost() && g_bSecret && isdigit((BYTE)*pChat) && (pChat == pStart || !isdigit((BYTE)pChat[-1])))
		{
			lg = 0;
			sscanf(pChat, "%3d.%3d.%3d.%3d%n", &part[0], &part[1], &part[2], &part[3], &lg);
			if (lg > 0)
			{
				pChat += lg;
				while (isdigit((BYTE)*pChat)) pChat++;
				if (*pChat == ':' && isdigit((BYTE)pChat[1]))
				{
					for (pChat++; isdigit((BYTE)*pChat); pChat++);
				}
				strcpy(pText, SECRETTEXT);
				pText += strlen(pText);
				continue;
			}
		}
		*pText++ = *pChat++;
	}
	*pText = 0;
}

void CEvent::SecretButton()
{
	g_bSecret = !g_bSecret;
	CoopChange();
}

void CEvent::GetLobbyTitle(char* pText)
{
	char	code[16], res[100];
	int		state = CoopIsHost() ? m_pNetwork->GetInternet(code) : ROUTER_OFF;

	if (state == ROUTER_OFF) LoadString(CoopIsBattle() ? TX_BATTLETITLE : TX_COOPTITLE, pText, 100);
	else if (state == ROUTER_WAIT) LoadString(TX_NETASKS, pText, 100);
	else if (code[0] == 0) LoadString(TX_NETCLOSED, pText, 100);
	else
	{
		LoadString((state == ROUTER_OPEN) ? TX_NETCODE : (state == ROUTER_UNSURE) ? TX_NETCODEUNSURE : TX_NETCODECLOSED, res, 100);
		sprintf(pText, res, g_bSecret ? SECRETTEXT : code);
	}
}

// Puts the code on the clipboard.

void CEvent::CoopCopyCode()
{
	char	code[16], text[100];
	HGLOBAL	hData;
	BOOL	bOK = FALSE;

	if (!CoopIsHost()) return;
	m_pNetwork->GetInternet(code);
	if (code[0] == 0) return;

	hData = GlobalAlloc(GMEM_MOVEABLE, strlen(code) + 1);
	if (hData == NULL) return;
	strcpy((char*)GlobalLock(hData), code);
	GlobalUnlock(hData);
	if (OpenClipboard(m_hWnd))
	{
		EmptyClipboard();
		bOK = (SetClipboardData(CF_TEXT, hData) != NULL);
		CloseClipboard();
	}
	if (!bOK)
	{
		GlobalFree(hData);
		return;
	}
	LoadString(TX_NETCOPIED, text, 100);
	CoopPushChat(text);
}

/////////////////////////////////////////////////////////////////////////////
// Traffic

// The cheat ZNETDEBUG shows in a game with others what goes over the network, for each second. The first line
// is for all together. The next ones are for each connection: the host has one to every player, and the others
// only have one to the host. Returns FALSE if there is no such line.

BOOL CEvent::CoopGetTraffic(int line, char* pText)
{
	CLink*		pLink = m_pNetwork->GetLink();
	LinkTraffic	traffic;
	char		name[COOP_NAME + 1];
	int			i, ping;

	if (!m_pDecor->GetNetDebug() || !CoopIsOn()) return FALSE;

	if (line == 0)
	{
		if (!pLink->GetTraffic(-1, &traffic)) return FALSE;
		sprintf(pText, "snd=%d (%.1f KB) rcv=%d (%.1f KB) per second", traffic.sentPackets, traffic.sentBytes / 1024.0, traffic.gotPackets, traffic.gotBytes / 1024.0);
		return TRUE;
	}
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsPlayer(i) || !pLink->GetTraffic(i, &traffic) || --line > 0) continue;
		strncpy(name, CoopGetName(i), COOP_NAME);
		name[COOP_NAME] = 0;
		ping = max(pLink->GetPing(i), 0);
		sprintf(pText, "%s: snd=%d (%.1f KB) rcv=%d (%.1f KB) ping=%d ms lost=%d%%", name, traffic.sentPackets, traffic.sentBytes / 1024.0, traffic.gotPackets, traffic.gotBytes / 1024.0, ping, traffic.lost);
		return TRUE;
	}
	return FALSE;
}

// The same lines go to the file debug.txt, where the original writes about the battles.

void CEvent::CoopLogTraffic()
{
	static DWORD	last = 0;
	SYSTEMTIME		time;
	char			text[100], out[130];
	int				i;

	if (!m_pDecor->GetNetDebug() || !CoopIsOn() || GetTickCount() - last < 1000) return;
	last = GetTickCount();
	GetLocalTime(&time);
	for (i = 0; CoopGetTraffic(i, text); i++)
	{
		if (i == 0) sprintf(out, "%02d:%02d:%02d %s\r\n", time.wHour, time.wMinute, time.wSecond, text);
		else sprintf(out, "  %s\r\n", text);
		OutputNetDebug(out);
	}
}

/////////////////////////////////////////////////////////////////////////////
// Lobby

#define LEVELFIRST	1000	// for SET_COOPLEVEL
#define LEVELHUBS	1000000	// a hub of the host: this * the saved game that has it + its number

static int		g_hubOwner = 0;		// host: the hub that is chosen in the lobby
static int		g_hubRoot = 0;
static int		g_lastOwner = 0;	// the last one of these: see ListButton
static int		g_lastRoot = 0;
static int		g_hubDone[2] = { 0 };	// so many of its levels are done, and all of them
static BOOL		g_bOwnHub = FALSE;	// the level that the lobby shows is one

struct HubEntry
{
	int		owner;
	int		root;
};

static BOOL IsHubList()
{
	return !CoopIsBattle() && g_hubRoot != 0 && CoopGetMission() == COOP_CUSTOM + g_hubRoot;
}

// Those that the player has added to this saved game, and then all others that are made in it.

static void FindHubs(int gamer, std::vector<HubEntry>* pList)
{
	HubEntry	entry;
	LevelFile*	pFile;
	int			i, j, nb;

	pList->clear();
	for (i = 0; i < HubsGetNb(gamer); i++)
	{
		entry.owner = HubsGet(gamer, i)->owner;
		entry.root = HubsGet(gamer, i)->root;
		if (HubsGet(gamer, i)->bChosen && HubIsLevel(entry.owner, entry.root)) pList->push_back(entry);
	}
	nb = LevelsFind(gamer, &pFile);
	for (i = 0; i < nb; i++)
	{
		if (!LevelIsHub(gamer, &pFile[i])) continue;
		entry.owner = gamer;
		entry.root = pFile[i].number;
		for (j = 0; j < (int)pList->size() && ((*pList)[j].owner != gamer || (*pList)[j].root != entry.root); j++);
		if (j == (int)pList->size()) pList->push_back(entry);
	}
	free(pFile);
}

static int FindHub(const std::vector<HubEntry>* pList, int owner, int root)
{
	int		i;

	for (i = 0; i < (int)pList->size(); i++)
	{
		if ((*pList)[i].owner == owner && (*pList)[i].root == root) return i;
	}
	return -1;
}

// The host has chosen a level of the games: it will also be the one in his next lobby.

static void KeepLevel()
{
	int		mission = CoopGetMission();

	if (IsHubList()) SetSetting(SET_COOPLEVEL, LEVELHUBS * g_hubOwner + g_hubRoot);
	if (mission > 0 && mission < COOP_CUSTOM) SetSetting(SET_COOPLEVEL, (CoopGetGame() == GAME_FIRST) ? LEVELFIRST + mission : mission);
}

static void MoveHub(int* pSave, int* pRoot, int owner, const int* pLevel, const int* pNewSave)
{
	if (*pSave < 1 || *pSave > MAXGAMER || *pRoot < 1 || *pRoot > NBCUSTOM) return;
	if (pLevel != NULL && *pSave == owner) *pRoot = pLevel[*pRoot];
	if (pNewSave != NULL) *pSave = pNewSave[*pSave];
}

// The levels of this saved game have other numbers, or the saved games.

void HubKeptMoves(int owner, const int* pLevel, const int* pSave)
{
	int		level = GetSetting(SET_COOPLEVEL), save = level / LEVELHUBS, root = level % LEVELHUBS;

	MoveHub(&g_lastOwner, &g_lastRoot, owner, pLevel, pSave);
	if (level < LEVELHUBS) return;
	MoveHub(&save, &root, owner, pLevel, pSave);
	if (save == 0 || root == 0) level = COOP_HUB;
	else level = LEVELHUBS * save + root;
	if (level != GetSetting(SET_COOPLEVEL)) SetSetting(SET_COOPLEVEL, level);
}

// The player makes a new game. It begins with the lobby where he was the last time: he can switch there (LobbyMode).

BOOL CEvent::GameCreate()
{
	int		color;
	BOOL	bBattle;

	RefreshSettings(SET_COOPWARP, SET_MAX - 1); // everything is as in the last lobby
	bBattle = (GetSetting(SET_HOSTBATTLE) == 1);
	color = GetSetting(SET_COOPCOLOR);
	if (color == NOSETTING) color = max(GetSetting(SET_BLUPICOLOR), 0);

	m_pNetwork->SetKind(bBattle ? NETKIND_BATTLE : NETKIND_COOP);
	if (!m_pNetwork->CreateSession(GetNetName(), GetNetName())) return TRUE; // SessionDraw shows why

	m_pNetwork->FreeSessionList();
	m_pNetwork->SetInternet(GetSetting(SET_COOPNET) != 0);
	CoopHost(m_pNetwork->GetLink(), GetNetName(), color, HasFirstGame(), bBattle);
	if (bBattle) BattleRestore();
	else CoopRestore();
	CoopSetKeep(GetSetting(SET_COOPKEEP) != 0);
	g_bNewGame = TRUE;
	return ChangePhase(GetLobbyPhase());
}

// The level and the settings of the host's last game in co-op. Without one, it is what is best for most players.

#define USUALLIVES	5

void CEvent::CoopRestore()
{
	int		level, doors, lives, hub = 0;
	std::vector<HubEntry>	list;

	SaveInit();
	level = max(GetSetting(SET_COOPLEVEL), COOP_HUB);
	if (level >= LEVELHUBS)
	{
		hub = level;
		level = COOP_HUB;
	}
	CoopSetMission((level > LEVELFIRST && CoopHasFirstGame()) ? GAME_FIRST : GAME_SECOND, COOP_HUB);
	SetGame(CoopGetGame());
	if ((level > LEVELFIRST) == (CoopGetGame() == GAME_FIRST) && m_pDecor->CoopIsLevel(m_gamer, level % LEVELFIRST))
	{
		CoopSetMission(CoopGetGame(), level % LEVELFIRST);
	}
	if (hub != 0)
	{
		FindHubs(m_gamer, &list);
		if (FindHub(&list, hub / LEVELHUBS, hub % LEVELHUBS) != -1) HubChoose(hub / LEVELHUBS, hub % LEVELHUBS);
	}
	doors = GetSetting(SET_COOPDOORS);
	lives = GetSetting(SET_COOPLIVES);
	CoopSetOption(COOPOPTION_WARP, GetSetting(SET_COOPWARP) != 0);
	CoopSetOption(COOPOPTION_CHEAT, GetSetting(SET_COOPCHEAT) == 1);
	CoopSetOption(COOPOPTION_GOAL, GetSetting(SET_COOPGOAL) != 0);
	CoopSetOption(COOPOPTION_ONCE, TRUE);
	CoopSetOption(COOPOPTION_IDLE, TRUE);
	CoopSetDoorChoice((doors >= 1 && doors <= MAXCOOP) ? doors : MAXCOOP);
	CoopSetLives((lives >= 0 && lives <= COOP_MAXLIVES) ? lives : USUALLIVES);
}

// Co-op and battles have a lobby of their own. The host can switch between them, with all who are there.

UINT CEvent::GetLobbyPhase()
{
	return CoopIsBattle() ? WM_PHASE_MULTI : WM_PHASE_COOP;
}

void CEvent::LobbySwitch()
{
	char	res[100], text[200];
	int		player;
	BOOL	bBattle = !CoopIsBattle();

	if (!CoopIsHost() || CoopGetState() != COOP_LOBBY) return;
	player = CoopFindOldMode();
	if (player != -1)
	{
		LoadString(TX_MODEOLD, res, 100);
		sprintf(text, res, CoopGetName(player));
		CoopPushChat(text);
		return;
	}
	RefreshSettings(SET_COOPWARP, SET_MAX - 1);
	SetSetting(SET_HOSTBATTLE, bBattle);
	if (!CoopSetBattle(bBattle)) return; // COOPEVENT_MODE comes next, for the host like for the others
	if (bBattle) BattleRestore();
	else CoopRestore();
}

// The host can allow the others to cheat at any time, also in a level. Everybody reads it there, as soon as no menu is in
// front of it.

static BOOL	g_bCheatRight;		// what this player has got
static BOOL	g_bCheatTold;		// and what he has read

void CEvent::CheatRight()
{
	BOOL	bAll = CoopGetOption(COOPOPTION_CHEAT);

	if (!IsLevelRunning() || !CoopIsTogether()) return;
	if (CoopCanCheat() != g_bCheatRight)
	{
		g_bCheatRight = CoopCanCheat();
		if (!g_bCheatRight) m_pDecor->GivenKeep();
		if (m_phase == WM_PHASE_CHEAT && !g_bCheatRight) ChangePhase(WM_PHASE_STOP);
		if (m_phase == WM_PHASE_STOP) SetEnable(WM_PHASE_CHEAT, g_bCheatRight);
	}
	if (m_phase != WM_PHASE_PLAY || bAll == g_bCheatTold) return;
	g_bCheatTold = bAll;
	m_pDecor->CoopTell(bAll ? TX_CHEATSON : TX_CHEATSOFF);
}

// It's the other one now, see COOPEVENT_MODE.

void CEvent::LobbyMode()
{
	m_pNetwork->SetKind(CoopIsBattle() ? NETKIND_BATTLE : NETKIND_COOP);
	NoticeCloseResult();
	CoopKeepCheats(!CoopIsBattle());
	g_map = 0;
	m_bDrawMap = FALSE;
	if (!IsCoopLobby() && m_phase != WM_PHASE_MULTI) return; // he is still looking at the end of a level
	g_bOptions = TRUE; // everything goes on, also what he is typing
	ChangePhase(GetLobbyPhase());
}

// The host sees both at the top, with the one that it is now pressed.

#define MODEGAP		4		// from a button to its name
#define MODEMIDDLE	366		// of the title then

void CEvent::LobbyDrawTitle()
{
	char	text[100];
	POINT	pos;
	int		i, middle = LXIMAGE / 2;

	for (i = 0; i < 2 && CoopIsHost(); i++)
	{
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON37 + i));
		pos.x += DIMBUTTONX + MODEGAP;
		pos.y += 18;
		LoadString(TX_MODECOOP + i, text, 100);
		DrawTextLeft(m_pPixmap, pos, text, (CoopIsBattle() == i) ? FONTGOLD : FONTWHITE);
		middle = MODEMIDDLE;
	}
	GetLobbyTitle(text);
	DrawTextLeft(m_pPixmap, POINT(middle - GetTextWidth(text) / 2, 32), text, FONTGOLD);
}

// The cheats that stay on for longer than a level are only for the player's own games: all begin a game with
// the others without them, and find them again afterwards.

void CEvent::CoopKeepCheats(BOOL bBegin)
{
	static BOOL	keep[5], bKeep = FALSE;

	if (bBegin == bKeep) return;
	bKeep = bBegin;
	CheatsKeep(bBegin);
	if (bBegin)
	{
		keep[0] = m_bAllMissions;
		keep[1] = m_bBuildOfficialMissions;
		keep[2] = m_pDecor->GetSuperBlupi();
		keep[3] = m_pDecor->GetDrawSecret();
		keep[4] = m_pDecor->GetNetDebug();
	}
	m_bAllMissions = bBegin ? FALSE : keep[0];
	m_bBuildOfficialMissions = bBegin ? FALSE : keep[1];
	m_pDecor->SetAllMissions(m_bAllMissions);
	m_pDecor->SetBuildOfficialMissions(m_bBuildOfficialMissions);
	m_pDecor->SetSuperBlupi(bBegin ? FALSE : keep[2]);
	m_pDecor->SetDrawSecret(bBegin ? FALSE : keep[3]);
	if (!bBegin && m_pDecor->GetNetDebug() != keep[4]) m_pDecor->SetNetDebug(keep[4]);
}

// The cheat that opens all doors. With others, one of them can have used it for everybody.

BOOL CEvent::HasAllMissions()
{
	return (CoopIsOn() && !CoopIsBattle()) ? m_pDecor->CoopGetAllDoors() : m_bAllMissions;
}

// Adds a message to the chat.

#define CHATWIDTH	278

void CEvent::CoopPushChat(const char* pText)
{
	char	line[100];

	while (*pText != 0)
	{
		pText = GetTextLine(pText, line, CHATWIDTH, FONTLITTLE);
		ChatPush(line);
	}
}

// The lobby appears, also that of a battle: at the beginning of a game, or after a level.

void CEvent::LobbyInit()
{
	if (g_bNewGame)
	{
		g_bNewGame = FALSE;
		g_bColor = FALSE;
		g_internet = -1; // CoopInternetStep tells the address
		g_bSecret = TRUE;
		LivesReset();
		if (!CoopIsBattle()) CoopKeepCheats(TRUE);
		CopyBegin();
		ChatFlush();
	}
	CoopSetProgress(TRUE);
	m_bPrivate = FALSE;
	if (!g_bTalk) // what he was typing in the level is not lost
	{
		m_textInput[0] = 0;
		m_textHiliStart = m_textHiliEnd = 0;
		m_textCursorIndex = 0;
	}
	g_bTalk = FALSE;
	g_map = 0;
}

void CEvent::CoopInit()
{
	BOOL	bBack = g_bOptions && !g_bNewGame;

	g_bOptions = FALSE;
	if (!bBack) // else everything goes on, also what he was typing
	{
		LobbyInit();
		m_pDecor->SetBuildOfficialMissions(FALSE);
	}
	CoopChange();
}

// The lobby has a second page: there, the host sees all settings and changes them.

BOOL CEvent::IsCoopLobby()
{
	return m_phase == WM_PHASE_COOP || m_phase == WM_PHASE_COOPSET;
}

void CEvent::SetTip(int button, int tip)
{
	int		index = GetButtonIndex(button);

	if (index >= 0) m_buttons[index].SetToolTips(&tip, 1);
}

// The host can open his game for the internet, copy the code, and see it. He can also switch between co-op and battle.

void CEvent::LobbyInternet()
{
	int			i, icon;
	char		code[16];
	int			net = m_pNetwork->GetInternet(code);
	BOOL		bHost = CoopIsHost();

	SetHide(WM_BUTTON19, !bHost);
	SetState(WM_BUTTON19, net != ROUTER_OFF);
	SetTip(WM_BUTTON19, (net != ROUTER_OFF) ? TX_BUTTON_NETON : TX_BUTTON_NETOFF);
	SetHide(WM_BUTTON21, !bHost);
	SetEnable(WM_BUTTON21, code[0] != 0);
	SetHide(WM_BUTTON27, !bHost);
	SetState(WM_BUTTON27, !g_bSecret);
	icon = g_bSecret ? IC_BT_HIDE : IC_BT_SHOW;
	SetIconMenu(WM_BUTTON27, &icon, 1);
	SetTip(WM_BUTTON27, g_bSecret ? TX_BUTTON_CODESHOW : TX_BUTTON_CODEHIDE);

	// The levels that he has made: see evkeep.cpp. With co-op, his button is on the page with the settings.
	SetHide(WM_BUTTON29, !bHost || (m_phase == WM_PHASE_MULTI && CoopGetMission() <= COOP_CUSTOM));
	SetState(WM_BUTTON29, CoopMayKeep());
	SetTip(WM_BUTTON29, CoopMayKeep() ? TX_BUTTON_KEEPON : TX_BUTTON_KEEPOFF);
	SetHide(WM_BUTTON30, !TakeIsShown());
	if (m_phase != WM_PHASE_COOPSET) JointLobby();

	for (i = 0; i < 2; i++)
	{
		SetHide(WM_BUTTON37 + i, !bHost);
		SetState(WM_BUTTON37 + i, CoopIsBattle() == i);
		SetEnable(WM_BUTTON37 + i, CoopGetState() == COOP_LOBBY);
	}
}

// Something is different in the lobby.

void CEvent::CoopChange()
{
	int			i;
	BOOL		bHost = CoopIsHost();

	if (CoopIsBattle())
	{
		BattleChange();
		return;
	}

	if (g_bColor)
	{
		g_bColor = FALSE;
		SetSetting(SET_COOPCOLOR, CoopGetOwnColor());
	}
	if (bHost) m_pNetwork->UpdateInfo(CoopGetNbPlayer(), CoopIsRunning());
	if (m_phase == WM_PHASE_PLAYERS) PlayersChange();
	if (!IsCoopLobby()) return;

	CoopShowMap();
	CustomLobby();
	LobbyInternet();
	SetHide(WM_PREV, !bHost);
	SetHide(WM_NEXT, !bHost);
	SetEnable(WM_PREV, CoopFindLevel(-1) != 0);
	SetEnable(WM_NEXT, CoopFindLevel(1) != 0);
	if (m_phase == WM_PHASE_COOPSET)
	{
		CoopSetChange();
		LobbyTip();
		return;
	}

	for (i = 0; i < MAXCOOP; i++)
	{
		SetHide(WM_BUTTON1 + i, !CoopIsPlayer(i));
		SetEnable(WM_BUTTON1 + i, i == CoopGetSelf());
	}
	LobbyTicks();
	SetHide(WM_PHASE_COOPSET, !bHost);
	SetHide(WM_PHASE_PLAYERS, !bHost);
	SetHide(WM_PHASE_COOPREAD, !bHost || !CoopSaveIsThere(m_gamer));
	CopyLobby();
	EnterLobby();
	SetHide(WM_PHASE_COOPSTART, !bHost);
	SetEnable(WM_PHASE_COOPSTART, CoopGetNbPlayer() > 1);
	LobbyTip();
}

#define LOBBYNAME	60		// width of a name, also in a battle

// Who is ready? Like in a battle, everybody says it for himself. Somebody with an older version can't: he has no button then.

static BOOL HasTick(int player)
{
	if (!CoopIsPlayer(player) || CoopGetState() != COOP_LOBBY || !CoopKnowsNewest(0)) return FALSE;
	return !CoopIsHost() || CoopKnowsNewest(player);
}

void CEvent::LobbyTicks()
{
	int		i, icon, button, nb = 0, nbTick = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		button = BattleGetButton(i, TRUE);
		icon = CoopIsTicked(i) ? IC_BT_READY : IC_BT_NOTREADY;
		SetIconMenu(button, &icon, 1);
		SetHide(button, !HasTick(i));
		SetEnable(button, i == CoopGetSelf());
		if (i == 0 || !CoopIsPlayer(i)) continue;
		nb++;
		if (CoopIsTicked(i)) nbTick++;
	}
	SetTip(WM_PHASE_COOPSTART, (nb > 0 && nbTick < nb) ? TX_COOPSTARTWAIT : TX_BUTTON_COOPSTART);
}

// Makes the small picture, if it is another level now.

void CEvent::CoopShowMap()
{
	int		map = CoopGetMission() + CoopGetGame() * 1000;

	if (map == g_map || CoopGetMission() == 0) return;
	if (CoopGetMission() > COOP_CUSTOM)
	{
		if (CustomShow()) g_map = map;
	}
	else
	{
		g_map = map;
		SetGame(CoopGetGame());
		m_mission = CoopGetMission();
		m_bDrawMap = m_pDecor->Read(m_gamer, m_mission, FALSE);
		if (m_bDrawMap && m_mission == COOP_HUB) m_pDecor->CoopLookAtStart();
		if (m_bDrawMap) m_pDecor->DrawMap(TRUE, -1);
	}
	SaveShow();
}

// The save that the host plays with only matters for the hub, and for the levels that he has made himself.

static BOOL IsSaveShown()
{
	return CoopIsHost() && (CoopGetMission() == COOP_HUB || CoopGetMission() > COOP_CUSTOM);
}

// Returns the next one that can be chosen, or 0: the hub, or a level with a goal. The areas only have doors, they
// come after the hub. The levels that the host has made are a list of their own, with all that he has.

int CEvent::CoopFindLevel(int step)
{
	int		mission = CoopGetMission(), first = COOP_HUB, last = GetLastWorld(), found = 0;
	int		dir = (step < 0) ? -1 : 1, i, nb;
	LevelFile*	pList;

	if (!CoopIsHost() || mission == 0) return 0;
	if (IsHubList())
	{
		std::vector<HubEntry>	list;

		FindHubs(m_gamer, &list);
		i = FindHub(&list, g_hubOwner, g_hubRoot);
		nb = min(max(i + step, 0), (int)list.size() - 1);
		return (list.empty() || nb == i) ? 0 : nb + 1; // see CoopStepLevel
	}
	if (mission > COOP_CUSTOM)
	{
		nb = LevelsFind(m_gamer, &pList);
		for (i = (dir > 0) ? 0 : nb - 1, step = abs(step); i >= 0 && i < nb; i += dir)
		{
			if ((pList[i].number - (mission - COOP_CUSTOM)) * dir <= 0) continue;
			if (step > 0) step--;
			if (LevelGetKind(m_gamer, &pList[i]) == LEVEL_BATTLE || LevelIsHub(m_gamer, &pList[i])) continue; // the hubs are a list of their own
			found = COOP_CUSTOM + pList[i].number;
			if (step == 0) break;
		}
		free(pList);
		return found;
	}
	for (step = abs(step), mission += dir; mission >= first && mission <= last; mission += dir)
	{
		if (step > 0) step--;
		if (mission != COOP_HUB && !m_pDecor->CoopIsLevel(m_gamer, mission)) continue;
		found = mission;
		if (step == 0) break;
	}
	return found; // with a big step, the last one that there is in this direction
}

void CEvent::CoopStepLevel(int step)
{
	std::vector<HubEntry>	list;
	int		level = CoopFindLevel(step);

	if (level == 0) return;
	if (IsHubList())
	{
		FindHubs(m_gamer, &list);
		if (level <= (int)list.size()) HubChoose(list[level - 1].owner, list[level - 1].root);
		return;
	}
	CoopChoose(CoopGetGame(), level);
}

// How many players a door needs, like "3/4".

static const char* GetDoorText()
{
	static char	text[100];
	char		res[100];
	int			nb = CoopGetNbPlayer(), need = CoopGetDoorChoice();

	if (need >= max(nb, 2))
	{
		LoadString(TX_COOPNEEDALL, text, 100);
		return text;
	}
	LoadString(TX_COOPNEED, res, 100);
	sprintf(text, res, need, nb);
	return text;
}

// Cuts the end of a text that is too long.

void FitText(char* pText, int width)
{
	int		lg = strlen(pText);

	while (lg > 2 && GetTextWidth(pText) > width) strcpy(pText + --lg - 2, "..");
}

// The level, on its small picture. The host can go to the next one, his two buttons are drawn again: the picture lies on
// them. In the hub, he also sees which save it is.

#define MAPX		479		// middle

void CEvent::CoopDrawMap()
{
	char	res[100], text[3][300];
	int		i;
	static const int	y[3] = { 177, 199, 215 };

	if (CoopGetMission() == 0) return;
	if (m_bDrawMap) m_pPixmap->DrawIcon(-1, CHMAP, 0, POINT(377, 75));
	m_buttons[GetButtonIndex(WM_PREV)].Draw();
	m_buttons[GetButtonIndex(WM_NEXT)].Draw();
	m_buttons[GetButtonIndex(WM_BUTTON30)].Draw();
	m_buttons[GetButtonIndex(WM_BUTTON39)].Draw();
	m_buttons[GetButtonIndex(WM_PHASE_COOPREAD)].Draw();

	text[0][0] = text[1][0] = text[2][0] = 0;
	if (CoopGetMission() > COOP_CUSTOM)
	{
		strcpy(text[0], g_title);
		if (TakeIsShown()) FitText(text[0], 116); // the button is beside it
		LoadString(g_bOwnHub ? TX_OWNHUB : TX_CUSTOMLEVEL, res, 100);
		sprintf(text[CoopIsHost() ? 1 : 2], res, CoopGetMission() - COOP_CUSTOM);
		if (CoopIsHost())
		{
			LoadString(TX_SETSAVE, res, 100);
			sprintf(text[2], res, m_gamer);
			if (IsHubList())
			{
				LoadString(TX_HUBSSHORT, res, 100);
				sprintf(text[2], res, m_gamer, g_hubDone[0], g_hubDone[1]);
			}
		}
	}
	else
	{
		if (IsSaveShown())
		{
			LoadString(TX_COOPSAVE, res, 100);
			sprintf(text[0], res, m_gamer, g_save[0]);
			sprintf(res, ", %s", g_save[1]);
			FitText(text[0], 196 - GetTextWidth(res));
			strcat(text[0], res);
		}
		LoadString((CoopGetGame() == GAME_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, text[1], 100);
		LoadString((CoopGetMission() == COOP_HUB) ? TX_SETHUB : TX_SETLEVELNB, res, 100);
		sprintf(text[2], res, CoopGetMission());
	}
	for (i = 0; i < 3; i++)
	{
		if (i == 0) DrawTextLeft(m_pPixmap, POINT(MAPX - GetTextWidth(text[i]) / 2, y[i]), text[i], FONTGOLD);
		else DrawTextLeft(m_pPixmap, POINT(MAPX - GetTextWidth(text[i]) / 2, y[i]), text[i], FONTWHITE);
	}
}

// The settings of the game: what it is, and what the host has chosen. Returns FALSE if it isn't used now.

enum
{
	OPTION_LIVES,
	OPTION_DOORS,
	OPTION_GOAL,
	OPTION_WARP,
	OPTION_CHEAT,
	OPTION_COPY,		// only for the others: each of them chooses it for himself
	OPTION_KEEP,		// only for the host, like the next one
	OPTION_NET,
	OPTION_MAX
};

#define NBLISTOPTION	(OPTION_COPY + 1)	// those that the lobby shows

static const int g_optionName[OPTION_MAX] =
{
	TX_BUTTON_LIVES, TX_BUTTON_DOORS, TX_SETGOAL, TX_SETWARP, TX_SETCHEAT, TX_SETCOPY, TX_SETKEEP, TX_SETJOIN
};

BOOL CEvent::GetOption(int option, char* pName, char* pValue)
{
	char	code[16];
	int		text = 0, net;

	LoadString(g_optionName[option], pName, 100);
	switch (option)
	{
	case OPTION_LIVES:
		if (CoopGetLives() == 0) text = TX_SETLIVESOFF;
		else sprintf(pValue, "%d", CoopGetLives());
		break;
	case OPTION_DOORS:
		strcpy(pValue, GetDoorText());
		break;
	case OPTION_GOAL:
		text = CoopGetOption(COOPOPTION_GOAL) ? TX_SETALL : TX_SETONE;
		break;
	case OPTION_WARP:
		text = CoopGetOption(COOPOPTION_WARP) ? TX_SETON : TX_SETOFF;
		break;
	case OPTION_CHEAT:
		text = CoopGetOption(COOPOPTION_CHEAT) ? TX_SETALL : TX_SETHOST;
		break;
	case OPTION_COPY:
		text = (GetSetting(SET_COOPCOPY) != 0) ? TX_SETON : TX_SETOFF;
		break;
	case OPTION_KEEP:
		text = CoopMayKeep() ? TX_SETALL : TX_SETHOST;
		break;
	case OPTION_NET:
		net = m_pNetwork->GetInternet(code);
		text = (net == ROUTER_OFF) ? TX_SETOFF : (net == ROUTER_WAIT) ? TX_SETOPENING : (net == ROUTER_OPEN) ? TX_SETON : (net == ROUTER_UNSURE) ? TX_SETUNSURE : TX_SETNOTOPEN;
		break;
	}
	if (text != 0) LoadString(text, pValue, 100);
	if (option == OPTION_DOORS) return CoopGetMission() == COOP_HUB || (CoopGetMission() > COOP_CUSTOM && g_bOwnHub);
	if (option == OPTION_COPY) return IsCopyShown();
	return TRUE;
}

// All players see them in the lobby, below the small picture.

#define LISTX		388
#define LISTY		272		// middle

void CEvent::CoopDrawOptions()
{
	char	name[NBLISTOPTION][100], value[NBLISTOPTION][100];
	BOOL	bHint = FALSE;
	POINT	pos;
	int		i, nb = 0;

	if (CoopGetMission() == 0) return;
	for (i = 0; i < NBLISTOPTION; i++)
	{
		if (GetOption(i, name[nb], value[nb])) nb++;
	}
	if (!CoopIsHost() && !CoopIsAway() && CoopGetMission() != COOP_HUB && nb < NBLISTOPTION) bHint = TRUE;	// else there is no room for it

	pos = POINT(LISTX, LISTY - (nb + bHint) * DIMLITTLEY / 2);
	m_pPixmap->SetInk(256, RGB(255, 255, 255));
	if (bHint)
	{
		LoadString(TX_COOPCHOOSES, name[nb], 100);
		DrawText(m_pPixmap, pos, name[nb], FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	for (i = 0; i < nb; i++)
	{
		strcat(name[i], ": ");
		m_pPixmap->SetInk(256, RGB(255, 255, 255));
		DrawText(m_pPixmap, pos, name[i], FONTLITTLE);
		m_pPixmap->SetInk(256, RGB(255, 210, 60));
		DrawText(m_pPixmap, POINT(pos.x + GetTextWidth(name[i], FONTLITTLE), pos.y), value[i], FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	m_pPixmap->SetInk(256);
}

/////////////////////////////////////////////////////////////////////////////
// The settings of the host

// They are the second page of his lobby. The game goes on while he is here: others can come, and what they say is at the
// bottom, also what the program has to tell him. Everything that he changes is used at once and kept for the next time.

enum	// what he can choose from
{
	LIST_FIRST,
	LIST_SECOND,
	LIST_HUB,
	LIST_CUSTOM
};

#define SETLABELX	58		// the settings at the left
#define SETPLAYX	356		// what they play
#define SETWIDTH	152		// longest text next to the buttons
#define SETCHAT		4		// lines at the bottom

static const struct
{
	int		option;
	int		button;		// it is next to it
}
g_setRow[] =
{
	{ OPTION_LIVES,	WM_BUTTON23 },
	{ OPTION_DOORS,	WM_BUTTON18 },
	{ OPTION_GOAL,	WM_BUTTON28 },
	{ OPTION_WARP,	WM_BUTTON16 },
	{ OPTION_CHEAT,	WM_BUTTON17 },
	{ OPTION_KEEP,	WM_BUTTON29 },
	{ OPTION_NET,	WM_BUTTON19 }
};

void CEvent::CoopSetInit()
{
	g_bOptions = TRUE;
	g_map = 0;
	CoopChange();
}

int CEvent::ListGet()
{
	if (CoopGetMission() > COOP_CUSTOM) return IsHubList() ? LIST_HUB : LIST_CUSTOM;
	return (CoopGetGame() == GAME_FIRST) ? LIST_FIRST : LIST_SECOND;
}

// Something is different, see CoopChange.

void CEvent::CoopSetChange()
{
	int		nb = max(CoopGetNbPlayer(), 2);
	BOOL	bHide = !IsSaveShown();

	SetEnable(WM_BUTTON33, CoopGetLives() > 0);
	SetEnable(WM_BUTTON23, CoopGetLives() < COOP_MAXLIVES);
	SetEnable(WM_BUTTON34, CoopGetDoorChoice() > 1);
	SetEnable(WM_BUTTON18, CoopGetDoorChoice() < nb);
	SetState(WM_BUTTON28, CoopGetOption(COOPOPTION_GOAL));
	SetState(WM_BUTTON16, CoopGetOption(COOPOPTION_WARP));
	SetState(WM_BUTTON17, CoopGetOption(COOPOPTION_CHEAT));
	SetTip(WM_BUTTON28, CoopGetOption(COOPOPTION_GOAL) ? TX_BUTTON_GOALALL : TX_BUTTON_GOALONE);
	SetTip(WM_BUTTON16, CoopGetOption(COOPOPTION_WARP) ? TX_BUTTON_WARPON : TX_BUTTON_WARPOFF);
	SetTip(WM_BUTTON17, CoopGetOption(COOPOPTION_CHEAT) ? TX_BUTTON_CHEATON : TX_BUTTON_CHEATOFF);

	SetEnable(WM_BUTTON35, ListGet() > (HasFirstGame() ? LIST_FIRST : LIST_SECOND));
	SetEnable(WM_BUTTON36, ListGet() < LIST_CUSTOM);
	SetHide(WM_BUTTON25, bHide);
	SetHide(WM_BUTTON26, bHide);
	SetEnable(WM_BUTTON25, SaveFind(-1) != 0);
	SetEnable(WM_BUTTON26, SaveFind(1) != 0);
}

static void DrawSetting(CPixmap* pPixmap, POINT pos, char* pName, char* pValue)
{
	FitText(pName, SETWIDTH);
	FitText(pValue, SETWIDTH);
	DrawTextLeft(pPixmap, POINT(pos.x, pos.y + 4), pName, FONTWHITE);
	DrawTextLeft(pPixmap, POINT(pos.x, pos.y + 20), pValue, FONTGOLD);
}

void CEvent::CoopSetDraw()
{
	char	name[300], value[300], res[100], line[100];
	int		i;

	LoadString(TX_BUTTON_COOPSET, name, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(name) / 2, 36), name, FONTGOLD);
	LoadString(TX_SETRULES, name, 100);
	DrawTextLeft(m_pPixmap, POINT(SETLABELX, 74), name, FONTGOLD);
	LoadString(TX_SETPLAY, name, 100);
	DrawTextLeft(m_pPixmap, POINT(SETPLAYX, 74), name, FONTGOLD);

	for (i = 0; i < sizeof(g_setRow) / sizeof(g_setRow[0]); i++)
	{
		if (!GetOption(g_setRow[i].option, name, value) && g_setRow[i].option == OPTION_DOORS)
		{
			LoadString(TX_SETONLYHUB, res, 100);
			strcpy(line, value);
			sprintf(value, res, line);
		}
		DrawSetting(m_pPixmap, POINT(SETLABELX, GetButtonPos(GetButtonIndex(g_setRow[i].button)).y), name, value);
	}

	if (CoopGetMission() != 0)
	{
		LoadString(TX_SETLIST, name, 100);
		LoadString((ListGet() == LIST_HUB) ? TX_SETHUBS : (ListGet() == LIST_CUSTOM) ? TX_SETCUSTOM : (ListGet() == LIST_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, value, 100);
		DrawSetting(m_pPixmap, POINT(SETPLAYX, GetButtonPos(GetButtonIndex(WM_BUTTON36)).y), name, value);

		LoadString(TX_SETLEVEL, name, 100);
		sprintf(value, "%d", CoopGetMission());
		if (CoopGetMission() == COOP_HUB) LoadString(TX_SETHUB, value, 100);
		if (ListGet() == LIST_CUSTOM || ListGet() == LIST_HUB)
		{
			LoadString((ListGet() == LIST_HUB) ? TX_OWNHUB : TX_CUSTOMLEVEL, res, 100);
			sprintf(name, res, CoopGetMission() - COOP_CUSTOM);
			strcpy(value, g_title);
		}
		DrawSetting(m_pPixmap, POINT(SETPLAYX, GetButtonPos(GetButtonIndex(WM_NEXT)).y), name, value);

		if (IsSaveShown())
		{
			LoadString(TX_SETSAVE, res, 100);
			sprintf(name, res, m_gamer);
			if (g_save[1][0] != 0) sprintf(name + strlen(name), ": %s", g_save[1]);
			strcpy(value, g_save[0]);
			DrawSetting(m_pPixmap, POINT(SETPLAYX, GetButtonPos(GetButtonIndex(WM_BUTTON26)).y), name, value);
		}
		if (m_bDrawMap) m_pPixmap->DrawIcon(-1, CHMAP, 0, POINT(368, 222));
	}
	CoopDrawChat();
}

// These pages don't have the panel for the chat. The last lines of it are at the bottom.

void CEvent::CoopDrawChat()
{
	char	line[CHATLINE];
	int		i, nb, y;
	RECT	rect;

	for (nb = 0; nb < MAXCHAT && m_chatZone[nb][0] != 0; nb++);
	i = max(nb - SETCHAT, 0);
	if (nb == 0) return;
	y = 399 + (SETCHAT - (nb - i)) * DIMLITTLEY / 2;
	SetRect(&rect, 40, y, 486, y + (nb - i) * DIMLITTLEY + 12);
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 224);
	m_pPixmap->SetInk(256, RGB(255, 255, 255));
	for (y += 6; i < nb; i++, y += DIMLITTLEY)
	{
		GetChatLine(i, line);
		DrawText(m_pPixmap, POINT(52, y), line, FONTLITTLE);
	}
	m_pPixmap->SetInk(256);
}

// The host can remove a player who disturbs the others. The page for it can be opened in both lobbies, and in the menu of
// a level: there, the level goes on. The game asks before it does it.

#define PLAYERSX	50			// the list. Each player keeps his place in it, also when another one leaves
#define PLAYERSTEXT	236			// width at the right

static UINT		g_playersFrom = WM_PHASE_COOP;
static int		g_remove = -1;	// the player that the question is about

void CEvent::PlayersInit(UINT from)
{
	g_playersFrom = from;
	g_remove = -1;
	if (from != WM_PHASE_STOP)
	{
		g_bOptions = TRUE;
		g_map = 0;
	}
	PlayersChange();
}

// Something is different, see CoopChange.

void CEvent::PlayersChange()
{
	int		i;
	BOOL	bAsk = (g_remove != -1);

	for (i = 1; i < MAXCOOP; i++) SetHide(WM_BUTTON1 + i, !CoopIsPlayer(i) || bAsk);
	SetHide(WM_BUTTON11, !bAsk);
	SetHide(WM_BUTTON12, !bAsk);
	SetHide(WM_BUTTON13, bAsk || CoopGetNbRemoved() == 0);
	SetHide(WM_BUTTON14, bAsk);
	LobbyTip();
}

void CEvent::PlayersButton(int message)
{
	int		i = message - WM_BUTTON1;

	if (i > 0 && i < MAXCOOP && CoopIsPlayer(i)) g_remove = i;
	if (message == WM_BUTTON11 && g_remove != -1)
	{
		CoopRemove(g_remove); // the list changes with COOPEVENT_LEAVE
		g_remove = -1;
	}
	if (message == WM_BUTTON12) g_remove = -1;
	if (message == WM_BUTTON13) CoopLetBack();
	if (message == WM_BUTTON14)
	{
		ChangePhase((g_playersFrom == WM_PHASE_STOP) ? WM_PHASE_STOP : GetLobbyPhase());
		return;
	}
	PlayersChange();
}

// Return doesn't answer the question: nobody should be removed because of a key that was pressed too often.

BOOL CEvent::PlayersKey(BOOL bReturn)
{
	if (g_remove == -1) PlayersButton(WM_BUTTON14);
	else if (!bReturn) PlayersButton(WM_BUTTON12);
	return TRUE;
}

static int DrawLines(CPixmap* pPixmap, POINT pos, const char* pText, int width)
{
	char	line[100];

	while (*pText != 0)
	{
		pText = GetTextLine(pText, line, width, FONTWHITE);
		DrawTextLeft(pPixmap, pos, line, FONTWHITE);
		pos.y += DIMTEXTY;
	}
	return pos.y;
}

void CEvent::PlayersDraw()
{
	char	res[300], text[400];
	int		i, y, nb = 0;
	POINT	pos;

	LoadString(TX_BUTTON_PLAYERS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	LoadString(TX_PLAYERSHERE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(SETLABELX, 74), text, FONTGOLD);

	for (i = 1; i < MAXCOOP; i++)
	{
		if (!CoopIsPlayer(i)) continue;
		nb++;
		pos = POINT(PLAYERSX, GetButtonPos(GetButtonIndex(WM_BUTTON1 + i)).y);
		m_pPixmap->DrawIcon(-1, CHCOLOR, ICON_COLORHEAD + CoopGetLook(i), pos);
		strcpy(text, CoopGetName(i));
		FitText(text, 156);
		pos.x += DIMBUTTONX + 4;
		if (i == g_remove) DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 8), text, FONTGOLD);
		else DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 8), text, FONTWHITE);
		GetPlayerText(i, text);
		DrawText(m_pPixmap, POINT(pos.x, pos.y + 24), text, FONTLITTLE);
	}
	if (nb == 0)
	{
		LoadString(TX_PLAYERSNONE, text, 100);
		DrawTextLeft(m_pPixmap, POINT(SETLABELX, 102), text, FONTWHITE);
	}

	if (g_remove != -1)
	{
		LoadString(TX_REMOVEASK, res, 100);
		sprintf(text, res, CoopGetName(g_remove));
		FitText(text, PLAYERSTEXT);
		DrawTextLeft(m_pPixmap, POINT(SETPLAYX, 74), text, FONTGOLD);
		LoadString(TX_REMOVETEXT, text, 300);
		DrawLines(m_pPixmap, POINT(SETPLAYX, 102), text, PLAYERSTEXT);
		LoadString(TX_REMOVEYES, text, 100);
		DrawTextLeft(m_pPixmap, POINT(SETPLAYX + DIMBUTTONX + 8, GetButtonPos(GetButtonIndex(WM_BUTTON11)).y + 12), text, FONTWHITE);
		LoadString(175, text, 100);
		DrawTextLeft(m_pPixmap, POINT(SETPLAYX + DIMBUTTONX + 8, GetButtonPos(GetButtonIndex(WM_BUTTON12)).y + 12), text, FONTWHITE);
	}
	else
	{
		LoadString(TX_REMOVED, text, 100);
		DrawTextLeft(m_pPixmap, POINT(SETPLAYX, 74), text, FONTGOLD);
		LoadString((CoopGetNbRemoved() == 0) ? TX_REMOVEDNONE : TX_REMOVEDINFO, text, 300);
		y = DrawLines(m_pPixmap, POINT(SETPLAYX, 102), text, PLAYERSTEXT) + 10;
		for (i = 0; CoopGetRemoved(i) != NULL; i++)
		{
			strcpy(text, CoopGetRemoved(i));
			FitText(text, PLAYERSTEXT - 20);
			if (i == COOP_REMOVED - 1 && CoopGetNbRemoved() > COOP_REMOVED) strcat(text, " ..");
			DrawTextLeft(m_pPixmap, POINT(SETPLAYX, y), text, FONTGOLD);
			y += DIMTEXTY;
		}
		if (i > 0)
		{
			LoadString(TX_BUTTON_LETBACK, text, 100);
			DrawTextLeft(m_pPixmap, POINT(SETPLAYX + DIMBUTTONX + 8, GetButtonPos(GetButtonIndex(WM_BUTTON13)).y + 12), text, FONTWHITE);
		}
	}
	CoopDrawChat();
}

// The lobby

// What there is to say about a player, below his name.

void CEvent::GetPlayerText(int player, char* pText, BOOL bPing)
{
	char	res[100];
	int		ping = bPing ? CoopGetPing(player) : -1;

	pText[0] = 0;
	if (player == 0) LoadString(TX_COOPHOST, pText, 100);
	if (ping >= 0) sprintf(pText + strlen(pText), "%s%d ms", (player == 0) ? "  " : "", ping);
	if (CoopIsIdle(player))
	{
		LoadString(TX_LOBBYIDLE, res, 100);
		sprintf(pText + strlen(pText), "%s%s", (pText[0] != 0) ? "  " : "", res);
	}
}

void CEvent::CoopDrawLobby()
{
	char	res[100], text[100], line[CHATLINE];
	const char*	pName;
	POINT	pos;
	int		i, nb;

	LobbyDrawTitle();
	LoadString(TX_COOPPLAYERS, res, 100);
	sprintf(text, res, CoopGetNbPlayer(), MAXCOOP);
	DrawTextLeft(m_pPixmap, POINT(60, 78), text, FONTWHITE);

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsPlayer(i)) continue;
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON1 + i));
		m_pPixmap->DrawIcon(-1, CHCOLOR, ICON_COLORHEAD + CoopGetColor(i), pos);
		if (HasTick(i) && i != CoopGetSelf()) m_pPixmap->DrawIcon(-1, CHBUTTON, (CoopIsTicked(i) ? IC_BT_READY : IC_BT_NOTREADY) + 6, GetButtonPos(GetButtonIndex(BattleGetButton(i, TRUE))));

		// A name that is too long gets small letters, and then a second line.
		pos.x += DIMBUTTONX + 3;
		strcpy(text, CoopGetName(i));
		if (GetTextWidth(text) <= LOBBYNAME)
		{
			pos.y += 7;
			DrawText(m_pPixmap, pos, text, (i == CoopGetSelf()) ? FONTGOLD : FONTWHITE);
			pos.y += DIMTEXTY;
		}
		else
		{
			m_pPixmap->SetInk(256, RGB(24, 20, 16)); // like in a battle
			for (pName = CoopGetName(i), nb = 0; *pName != 0 && nb < 2; nb++)
			{
				pName = GetTextLine(pName, text, LOBBYNAME, FONTLITTLE);
				if (nb == 0) pos.y += (*pName != 0) ? 2 : 8;
				DrawText(m_pPixmap, pos, text, FONTLITTLE);
				pos.y += DIMLITTLEY;
			}
			m_pPixmap->SetInk(256);
		}

		GetPlayerText(i, text);
		if (GetTextWidth(text, FONTLITTLE) > LOBBYNAME) GetPlayerText(i, text, FALSE);
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
	}

	CoopDrawMap();
	CoopDrawOptions();

	LoadString(0x100, text, 100);
	DrawTextLeft(m_pPixmap, POINT(80, 301), text, FONTWHITE);
	pos = POINT(80, 323);
	for (i = 0; i < MAXCHAT; i++)
	{
		GetChatLine(i, line);
		if (line[0] != 0) DrawText(m_pPixmap, pos, line, FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	LobbyDrawInput();
	SetEnable(WM_BUTTON20, m_textInput[0] != '\0');
	CoopDrawKeys();
	EnterDraw();
	NoticeDrawResult(m_pPixmap, TRUE);
}

// Draws the keys for the level: only those that he needs, and that work in this game. Each text has two parts: the key,
// and what it does. With more than four players, there is no place next to them, and the keys are below everything.

static const struct
{
	int		text;
	int		option;		// only with it, or 0
	BOOL	bHost;		// only for the host
	int		key;		// the player can have chosen another one, see keys.h
}
g_key[] =
{
	{ TX_COOPKEY_MOVE,	0,					FALSE,	KEYS_LEFT },
	{ TX_COOPKEY_JUMP,	0,					FALSE,	KEYS_JUMP },
	{ TX_COOPKEY_FIRE,	0,					FALSE,	KEYS_FIRE },
	{ TX_COOPKEY_CHAT,	0,					FALSE,	KEYS_CHAT },
	{ TX_COOPKEY_EMOTE,	0,					FALSE,	KEYS_EMOTE },
	{ TX_COOPKEY_WARP,	COOPOPTION_WARP,	FALSE,	KEYS_WARP },
	{ TX_COOPKEY_IDLE,	COOPOPTION_IDLE,	FALSE,	KEYS_IDLE },
	{ TX_COOPKEY_MENU,	0,					FALSE,	KEYS_MENU },
	{ TX_COOPKEY_HELP,	0,					FALSE,	-1 },
	{ TX_COOPKEY_SETUP,	0,					FALSE,	-1 },
	{ TX_COOPKEY_PAUSE,	0,					TRUE,	KEYS_PAUSE },
	{ TX_COOPKEY_SPEED,	0,					TRUE,	-1 }
};

// Returns FALSE if it isn't there in this game.

static BOOL GetKeyLine(int i, char* pKey, char* pWhat)
{
	char*	pText;

	if (g_key[i].option != 0 && !CoopGetOption(g_key[i].option)) return FALSE;
	if (g_key[i].bHost && !CoopIsHost()) return FALSE;
	LoadString(g_key[i].text, pKey, 100);
	pText = strchr(pKey, '|');
	if (pText == NULL) return FALSE;
	strcpy(pWhat, pText + 1);
	*pText = 0;
	if (g_key[i].key == KEYS_LEFT) KeysFix(pKey);
	else if (g_key[i].key != -1) KeysGetHint(g_key[i].key, pKey);
	return TRUE;
}

#define KEYX		210
#define KEYWHAT		52		// from a key to what it does
#define KEYLINE		14
#define KEYRIGHT	600		// for those below everything

void CEvent::CoopDrawKeys()
{
	char	text[100], what[100], line[200];
	POINT	pos;
	BOOL	bList = TRUE;
	int		i, width, whatX = KEYWHAT;

	for (i = 4; i < MAXCOOP; i++)
	{
		if (CoopIsPlayer(i)) bList = FALSE;
	}

	pos = bList ? POINT(KEYX, 97) : POINT(48, 454);
	if (bList)
	{
		LoadString(TX_COOPKEYS, text, 100);
		DrawTextLeft(m_pPixmap, POINT(KEYX, 78), text, FONTWHITE);
	}
	for (i = 0; i < sizeof(g_key) / sizeof(g_key[0]); i++)
	{
		if (GetKeyLine(i, text, what)) whatX = max(whatX, GetTextWidth(text) + 6);
	}
	for (i = 0; i < sizeof(g_key) / sizeof(g_key[0]); i++)
	{
		if (!GetKeyLine(i, text, what)) continue;
		if (bList)
		{
			DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
			DrawTextLeft(m_pPixmap, POINT(pos.x + whatX, pos.y), what, FONTWHITE);
			pos.y += KEYLINE;
			continue;
		}
		sprintf(line, "%s: %s", text, what);
		width = GetTextWidth(line, FONTLITTLE);
		if (pos.x + width > KEYRIGHT) pos = POINT(48, pos.y + DIMLITTLEY);
		DrawText(m_pPixmap, pos, line, FONTLITTLE);
		pos.x += width + 14;
	}
}

// Being idle: there is a key for it, and a button in the menu of the level. See CDecor::IdleAsk.

static BOOL	g_bIdleMenu;	// what the button shows

BOOL CEvent::IdleKey(WPARAM wParam, LPARAM lParam)
{
	if (wParam != 'I' || m_phase != WM_PHASE_PLAY || !CoopIsTogether()) return FALSE;
	if (m_posCheat != 0 && IsCheatKey((char)KeysReal())) return FALSE; // it goes on with the word of a cheat
	m_posCheat = 0;
	if (!(lParam & 0x40000000)) m_pDecor->IdleAsk();
	return TRUE;
}

void CEvent::IdleMenu()
{
	int		icon;

	g_bIdleMenu = CoopIsIdle(CoopGetSelf());
	icon = g_bIdleMenu ? IC_BT_BLUPI : IC_BT_IDLE;
	SetIconMenu(WM_BUTTON1, &icon, 1);
	SetTip(WM_BUTTON1, g_bIdleMenu ? TX_BUTTON_IDLEBACK : TX_BUTTON_IDLE);
	SetHide(WM_BUTTON1, !CoopIsTogether() || (CoopIsWatching() && !g_bIdleMenu));
}

void CEvent::IdleButton()
{
	if (CoopIsIdle(CoopGetSelf()) == g_bIdleMenu) m_pDecor->IdleAsk();
	ChangePhase(WM_PHASE_PLAY);
}

void CEvent::CoopSendChat()
{
	if (m_textInput[0] == '\0') return;
	CoopChat(m_textInput);
	m_textInput[0] = 0;
	m_textHiliStart = m_textHiliEnd = 0;
	m_textCursorIndex = 0;
}

void CEvent::CoopButton(int message)
{
	int		mission, step, option, setting, nb, need;
	BOOL	bOn;
	char	text[100];

	if (m_phase == WM_PHASE_COOP && message > WM_BUTTON8 && BattleGetPlayer(message) != -1)	// on the page with the settings, these are other buttons
	{
		CoopTick();
		return;
	}
	if (message >= WM_BUTTON1 && message <= WM_BUTTON8)
	{
		g_bColor = TRUE;
		CoopNextColor();
	}
	if (message == WM_PREV || message == WM_NEXT)
	{
		step = (m_keyPress & KEY_JUMP) ? 10 : 1;
		CoopStepLevel((message == WM_PREV) ? -step : step);
		KeepLevel();
	}
	if (message == WM_BUTTON18 || message == WM_BUTTON34)
	{
		// From one player up to all of them. "All" stays so if others come.
		nb = max(CoopGetNbPlayer(), 2);
		need = min(CoopGetDoorChoice(), nb) + ((message == WM_BUTTON18) ? 1 : -1);
		need = (need >= nb) ? MAXCOOP : max(need, 1);
		CoopSetDoorChoice(need);
		SetSetting(SET_COOPDOORS, need);
	}
	if (message == WM_BUTTON16 || message == WM_BUTTON17)
	{
		option = (message == WM_BUTTON16) ? COOPOPTION_WARP : COOPOPTION_CHEAT;
		setting = (message == WM_BUTTON16) ? SET_COOPWARP : SET_COOPCHEAT;
		bOn = !CoopGetOption(option);
		SetSetting(setting, bOn);
		CoopSetOption(option, bOn);
	}
	if (message == WM_BUTTON28)
	{
		bOn = !CoopGetOption(COOPOPTION_GOAL);
		SetSetting(SET_COOPGOAL, bOn);
		CoopSetOption(COOPOPTION_GOAL, bOn);
	}
	if (message == WM_BUTTON19)
	{
		bOn = (m_pNetwork->GetInternet(text) == ROUTER_OFF);
		SetSetting(SET_COOPNET, bOn);
		m_pNetwork->SetInternet(bOn);
	}
	if (message == WM_BUTTON20)
	{
		CoopSendChat();
	}
	if (message == WM_BUTTON21)
	{
		CoopCopyCode();
	}
	if (message == WM_BUTTON23 || message == WM_BUTTON33)
	{
		nb = min(max(CoopGetLives() + ((message == WM_BUTTON23) ? 1 : -1), 0), COOP_MAXLIVES); // without any, they are not counted
		CoopSetLives(nb);
		SetSetting(SET_COOPLIVES, nb);
	}
	if (message == WM_BUTTON24) CopyButton();
	if (message == WM_BUTTON25) SaveButton(-1);
	if (message == WM_BUTTON26) SaveButton(1);
	if (message == WM_BUTTON27) SecretButton();
	if (message == WM_BUTTON29)
	{
		SetSetting(SET_COOPKEEP, !CoopMayKeep());
		CoopSetKeep(!CoopMayKeep());
	}
	if (message == WM_BUTTON30) TakeButton();
	if (message == WM_BUTTON39) JointButton();
	if (message == WM_BUTTON35) ListButton(-1);
	if (message == WM_BUTTON36) ListButton(1);
	if (message == (CoopIsBattle() ? WM_BUTTON37 : WM_BUTTON38)) LobbySwitch();
}

/////////////////////////////////////////////////////////////////////////////
// The levels that the host has made himself

// The number of the level that is chosen also tells which list the host looks at: from COOP_CUSTOM + 1 on, it is a
// level of the editor, in the save that he plays with (for the battles, see BattleSetOwn). It belongs to the game that it looks like. The others don't
// have these files. When the host stays at one of them for a moment, they all get it for the small picture
// (CoopSetPreview). To begin, nobody needs to wait for this, because each level is sent to all anyway.

#define CUSTOMREST	300		// ms

static int		g_lastMission[2] = { 0, 0 };	// where the host was in the levels of the first and the second game
static int		g_lastCustom = 0;				// and in his own ones

struct OwnLevel
{
	int		gamer;
	int		number;
};

static std::vector<OwnLevel>	g_own;			// his own ones for battles, those of all his saves
static int		g_nbOwn = 0;
static int		g_iOwn = 0;						// the one that is chosen

// Returns such a level, or NULL if its file is damaged. It must be freed with free.

int CEvent::CustomSave()
{
	if (HubGameIsCoop()) return g_hubGame.owner;
	if (IsHubList()) return g_hubOwner;
	return (CoopIsBattle() && g_iOwn < g_nbOwn) ? g_own[g_iOwn].gamer : m_gamer;
}

BYTE* CEvent::CustomRead(int mission, int* pSize)
{
	BYTE*	pLevel;
	BOOL	bOriginal;

	pLevel = m_pDecor->CoopReadLevel(CustomSave(), mission, pSize, &bOriginal);
	if (pLevel != NULL && CoopCheckLevel(pLevel, *pSize)) return pLevel;
	free(pLevel);
	return NULL;
}

// Returns the first one in this save, or 0.

int CEvent::CustomFirst(int gamer)
{
	LevelFile*	pList;
	int			i, first = 0, nb = LevelsFind(gamer, &pList);

	for (i = 0; i < nb && first == 0; i++)
	{
		if (LevelGetKind(gamer, &pList[i]) != LEVEL_BATTLE && !LevelIsHub(gamer, &pList[i])) first = COOP_CUSTOM + pList[i].number;
	}
	free(pList);
	return first;
}

// The host chooses a level.

void CEvent::HubChoose(int owner, int root)
{
	BYTE*	pLevel;
	int		size, game;
	BOOL	bOriginal;

	pLevel = m_pDecor->CoopReadLevel(owner, COOP_CUSTOM + root, &size, &bOriginal);
	game = (pLevel != NULL && size >= (int)sizeof(DescFile) && ((DescFile*)pLevel)->region >= REGION_FIRST) ? GAME_FIRST : GAME_SECOND;
	free(pLevel);
	g_hubOwner = owner;
	g_hubRoot = root;
	g_map = 0; // it can have the same number as the one before
	CoopSetMission(game, COOP_CUSTOM + root);
}

void CEvent::CoopChoose(int game, int mission)
{
	BYTE*	pLevel;
	int		size;

	g_hubRoot = 0;
	if (mission > COOP_CUSTOM)
	{
		if (!CoopIsBattle() && HubIsLevel(m_gamer, mission - COOP_CUSTOM))
		{
			HubChoose(m_gamer, mission - COOP_CUSTOM);
			return;
		}
		pLevel = CustomRead(mission, &size);
		game = (pLevel != NULL && ((DescFile*)pLevel)->region >= REGION_FIRST) ? GAME_FIRST : GAME_SECOND;
		free(pLevel);
	}
	CoopSetMission(game, mission);
}

// Something is different in the lobby: remembers where he is, see ListButton.

void CEvent::CustomLobby()
{
	if (!CoopIsHost()) return;
	if (IsHubList())
	{
		g_lastOwner = g_hubOwner;
		g_lastRoot = g_hubRoot;
	}
	else if (CoopGetMission() > COOP_CUSTOM)
	{
		g_lastCustom = CoopGetMission();
	}
	else if (CoopGetMission() != 0)
	{
		g_lastMission[CoopGetGame() != GAME_FIRST] = CoopGetMission();
	}
}

// Another list: he comes back to the place where he was in it. If he wasn't there yet, it begins like the other game: at
// the hub, or with a level.

void CEvent::ListButton(int step)
{
	char	res[250], text[300];
	int		list = ListGet() + step, mission = g_lastCustom, game;

	if (CoopGetState() != COOP_LOBBY || list < LIST_FIRST || list > LIST_CUSTOM) return;
	if (list == LIST_HUB)
	{
		std::vector<HubEntry>	hub;

		FindHubs(m_gamer, &hub);
		if (!hub.empty())
		{
			if (FindHub(&hub, g_lastOwner, g_lastRoot) != -1) HubChoose(g_lastOwner, g_lastRoot);
			else HubChoose(hub[0].owner, hub[0].root);
			KeepLevel();
			return;
		}
		list += step; // most players have none
	}
	if (list == LIST_CUSTOM)
	{
		if (!m_pDecor->CoopIsCustom(m_gamer, mission)) mission = CustomFirst(m_gamer);
		if (mission != 0)
		{
			CoopChoose(CoopGetGame(), mission);
			return;
		}
		LoadString(TX_CUSTOMNONE, res, sizeof(res));
		sprintf(text, res, m_gamer);
		CoopPushChat(text);
		return;
	}
	game = (list == LIST_FIRST) ? GAME_FIRST : GAME_SECOND;
	if (game == GAME_FIRST && !CoopHasFirstGame())
	{
		LoadString(TX_COOPNOFIRST, text, 100);
		CoopPushChat(text);
		return;
	}
	mission = g_lastMission[game != GAME_FIRST];
	if (mission == 0) mission = (g_lastMission[game == GAME_FIRST] > COOP_HUB) ? 10 : COOP_HUB;
	CoopChoose(game, mission);
	KeepLevel();
}

// The small picture and the title. Returns FALSE if the level has not arrived yet: until then, there is only the
// number.

BOOL CEvent::CustomShow()
{
	const void*	pLevel;
	BYTE*		pFile = NULL;
	int			i, size;
	char		res[100], maker[150] = "";

	SetGame(CoopGetGame());
	m_bDrawMap = g_bOwnHub = FALSE;
	g_title[0] = 0;
	if (CoopIsHost()) pLevel = pFile = CustomRead(CoopGetMission(), &size);
	else pLevel = CoopGetPreview(CoopGetMission(), &size);

	if (pLevel != NULL && m_pDecor->ReadLevel(pLevel, size))
	{
		m_bDrawMap = TRUE;
		g_bOwnHub = (!CoopIsBattle() && ((const DescFile*)pLevel)->LEVELHUB != 0);
		if (!CoopIsHost()) m_pDecor->HubOpenAll(TRUE);	// it can be the level of the last game, with shut doors
		m_pDecor->DrawMap(TRUE, -1);
		strcpy(g_title, m_pDecor->GetMissionTitle());
		if (g_title[0] == 0) LoadString(TX_NONAME, g_title, 100);
		for (i = 0; g_title[i] != 0; i++)
		{
			if ((BYTE)g_title[i] < ' ') g_title[i] = ' ';
		}
		LoadString(TX_MAKERSHORT, res, 100);
		sprintf(maker, res, (m_pDecor->GetMaker()[0] != 0) ? m_pDecor->GetMaker() : CoopGetName(0)); // if it doesn't tell, it is one of the host
		FitText(g_title, max(200 - GetTextWidth(maker), 60));
		if (strlen(g_title) + strlen(maker) < sizeof(g_title)) strcat(g_title, maker);
	}
	else if (CoopIsHost())
	{
		LoadString(TX_CUSTOMDAMAGED, g_title, 100);
	}
	free(pFile);
	return m_bDrawMap || CoopIsHost();
}

// The host wants to begin: tells him if this level can't be played.

BOOL CEvent::CustomCheck()
{
	BYTE*	pLevel;
	char	text[250];
	int		size, problem = 0;

	pLevel = CustomRead(CoopGetMission(), &size);
	if (pLevel == NULL) problem = TX_CUSTOMBAD;
	else if (!CoopIsBattle() && !m_pDecor->CoopIsLevel(CustomSave(), CoopGetMission())) problem = TX_CUSTOMNOGOAL;
	else if (CoopGetGame() == GAME_FIRST && !CoopHasFirstGame()) problem = TX_CUSTOMNOFIRST;
	free(pLevel);
	if (problem == 0) return TRUE;

	LoadString(problem, text, sizeof(text));
	CoopPushChat(text);
	return FALSE;
}

// For each picture: sends the level to the others, if the host doesn't go on to another one at once.

void CEvent::CustomStep()
{
	static int		last = 0, gamer;
	static DWORD	time;
	static BOOL		bDone;
	BYTE*			pLevel;
	int				size;

	if ((!IsCoopLobby() && m_phase != WM_PHASE_MULTI) || !CoopIsHost() || CoopGetMission() <= COOP_CUSTOM)
	{
		last = 0;
		return;
	}
	if (CoopGetMission() != last || CustomSave() != gamer)
	{
		last = CoopGetMission();
		gamer = CustomSave();
		time = GetTickCount();
		bDone = (CoopGetPreview(last, &size) != NULL); // it was played just now
	}
	if (bDone || GetTickCount() - time < CUSTOMREST || CoopIsSending()) return;
	bDone = TRUE;
	pLevel = CustomRead(last, &size);
	if (pLevel != NULL) CoopSetPreview(last, pLevel, size);
	free(pLevel);
}

/////////////////////////////////////////////////////////////////////////////
// The save of the host

// The doors in the hub and the levels that he has made himself are those of one of his saves. A new game takes the one
// that he has used last, and in the lobby he can go to another one, also to an empty one. All other levels are the same
// with each save, so there is nothing to choose then.

void CEvent::SaveInit()
{
	int		gamer = GetSetting(SET_LASTSAVE);

	if (gamer < 1 || gamer > MAXGAMER) gamer = m_gamer;
	if (!SaveIsShown(gamer)) gamer = 1;
	if (gamer != m_gamer)
	{
		KeepInfo();
		m_gamer = gamer;
		ReadInfo(m_gamer);
	}
	SetSetting(SET_LASTSAVE, m_gamer);
}

// Returns the next one, or 0 if there is no other. From the last one it goes on with the first. In the list of his own
// levels, only the saves that have some.

int CEvent::SaveFind(int step)
{
	int		i, gamer;
	std::vector<HubEntry>	hub;

	if (!IsSaveShown() || CoopGetState() != COOP_LOBBY) return 0;
	for (i = 1; i < MAXGAMER; i++)
	{
		gamer = (m_gamer - 1 + ((step < 0) ? MAXGAMER - i : i)) % MAXGAMER + 1;
		if (IsHubList())
		{
			FindHubs(gamer, &hub);
			if (!hub.empty()) return gamer;
			continue;
		}
		if ((CoopGetMission() == COOP_HUB) ? SaveIsShown(gamer) : CustomFirst(gamer) != 0) return gamer;
	}
	return 0;
}

void CEvent::SaveButton(int step)
{
	int		mission = CoopGetMission(), gamer = SaveFind(step);

	if (gamer == 0) return;
	m_gamer = gamer;
	SetSetting(SET_LASTSAVE, m_gamer);
	ReadInfo(m_gamer);
	CoopSetProgress(TRUE); // only CoopNext may write into it, like in CoopTakeSave
	m_bBuildOfficialMissions = FALSE;
	m_pDecor->SetBuildOfficialMissions(FALSE);

	CoopSetPreview(0, NULL, 0); // it was a level of the other save
	g_map = 0;
	if (IsHubList())
	{
		std::vector<HubEntry>	hub;

		FindHubs(m_gamer, &hub);
		if (!hub.empty() && FindHub(&hub, g_hubOwner, g_hubRoot) == -1) HubChoose(hub[0].owner, hub[0].root);
		KeepLevel();
	}
	else if (mission > COOP_CUSTOM)
	{
		if (!m_pDecor->CoopIsCustom(m_gamer, mission)) mission = CustomFirst(m_gamer);
		CoopChoose(CoopGetGame(), mission);
	}
	CoopChange();
}

// What the host sees about it: the name, and how many doors are open.

void CEvent::SaveShow()
{
	char	res[100];
	int		i, nb = 0;

	g_save[0][0] = g_save[1][0] = 0;
	if (!IsSaveShown()) return;

	if (!ReadName(m_gamer, g_save[0])) LoadString(TX_SAVEEMPTY, g_save[0], 100);
	if (IsHubList())
	{
		HubCount(g_hubOwner, g_hubRoot, HubsFind(m_gamer, g_hubOwner, g_hubRoot, FALSE), &g_hubDone[0], &g_hubDone[1]);
		LoadString(TX_HUBSDONE, res, 100);
		sprintf(g_save[1], res, g_hubDone[0], g_hubDone[1]);
		return;
	}
	if (CoopGetMission() != COOP_HUB) return;

	if (!ReadDoors(m_gamer, CoopGetGame(), g_doors)) memset(g_doors, 1, sizeof(g_doors)); // nothing is open in it yet
	for (i = 0; i < sizeof(g_doors); i++)
	{
		if (g_doors[i] == 0) nb++;
	}
	LoadString((nb == 0) ? TX_SAVENEW : (nb == 1) ? TX_SAVEDOOR : TX_SAVEDOORS, res, 100);
	sprintf(g_save[1], res, nb);
}

/////////////////////////////////////////////////////////////////////////////
// The others are already in a level

void CEvent::EnterLobby()
{
	SetHide(WM_PHASE_COOPENTER, !CoopCanEnter());
}

// On the map of the level: they play now, and who. Then what this player can do, in a battle below the map. An arrow shows the button for it.

#define ENTERX			479		// middle of the map
#define ENTERY			92
#define ENTERWIDTH		172		// longest line with names

void CEvent::EnterDraw()
{
	char		text[200], line[100];
	const char*	pNext;
	char		list[8][100];
	int			i, nb = 0, nbHelp, width, help[2] = { 0, 0 };
	BOOL		bBattle = CoopIsBattle();
	RECT		rect;
	POINT		pos;

	if (!CoopIsAway()) return;

	LoadString(TX_ENTERPLAYING, text, 100);
	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsInLevel(i)) continue;
		if (nb++ > 0) strcat(text, ", ");
		strcat(text, CoopGetName(i));
	}
	for (pNext = text, i = 0; *pNext != 0 && i < 8 && nb > 0; i++) pNext = GetTextLine(pNext, list[i], ENTERWIDTH, FONTLITTLE);
	nb = i;

	// The host waits until it is over.
	if (!CoopIsHost() && CoopCanEnter())
	{
		help[0] = bBattle ? TX_ENTERWATCH : TX_ENTERHELP;
		if (bBattle) help[1] = TX_ENTEROR;
	}
	else if (!CoopIsHost())
	{
		help[0] = (CoopGetGame() == GAME_FIRST && !HasFirstGame()) ? TX_ENTERNOFIRST : bBattle ? TX_ENTERNOHOST : 0;
		help[1] = bBattle ? TX_ENTERNEXT : TX_ENTERWAIT;
	}
	nbHelp = (help[0] != 0) + (help[1] != 0);

	LoadString(bBattle ? TX_BATTLEINPROGRESS : TX_INPROGRESS, line, 100);
	width = max(GetTextWidth(line), ENTERWIDTH) + 16;
	SetRect(&rect, ENTERX - width / 2, ENTERY, ENTERX + width / 2, ENTERY + 14 + DIMTEXTY + nb * DIMLITTLEY);
	pos.y = 256;
	if (!bBattle && nbHelp > 0) // below the picture, there are the settings
	{
		pos.y = rect.bottom - 1;
		rect.bottom += nbHelp * DIMLITTLEY + 4;
	}
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 224);
	DrawTextLeft(m_pPixmap, POINT(ENTERX - GetTextWidth(line) / 2, ENTERY + 6), line, FONTGOLD);
	m_pPixmap->SetInk(256, RGB(255, 255, 255));
	for (i = 0; i < nb; i++) DrawText(m_pPixmap, POINT(ENTERX - GetTextWidth(list[i], FONTLITTLE) / 2, ENTERY + 9 + DIMTEXTY + i * DIMLITTLEY), list[i], FONTLITTLE);

	for (i = 0; i < 2; i++)
	{
		if (help[i] == 0) continue;
		LoadString(help[i], line, 100);
		DrawText(m_pPixmap, POINT(ENTERX - GetTextWidth(line, FONTLITTLE) / 2, pos.y), line, FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	m_pPixmap->SetInk(256);

	if (CoopIsHost() || !CoopCanEnter()) return;
	pos = GetButtonPos(GetButtonIndex(WM_PHASE_COOPENTER));
	pos.x -= DIMARROW + 2 + (int)(3.5 * (1 + sin(GetTickCount() % 1000 * 2 * 3.14159265 / 1000)));
	pos.y += (DIMBUTTONY - DIMARROW) / 2;
	m_pPixmap->QuickIcon(CHARROW, GetArrowIcon(CoopGetLook(CoopGetSelf()), 1, 0), pos);
}

/////////////////////////////////////////////////////////////////////////////
// Battles

// The levels are in lists: those of each game, and those that the host has made with the level editor (CDecor::
// IsBattleLevel). These are from all of his saves together, because in a battle it doesn't matter which save he plays with.

static void OwnFind()
{
	LevelFile*	pList;
	OwnLevel	own;
	int			i, nb;

	g_own.clear();
	for (own.gamer = 1; own.gamer <= MAXGAMER; own.gamer++)
	{
		nb = LevelsFind(own.gamer, &pList);
		for (i = 0; i < nb; i++)
		{
			own.number = pList[i].number;
			if (LevelGetKind(own.gamer, &pList[i]) != LEVEL_USUAL) g_own.push_back(own);
		}
		free(pList);
	}
	g_nbOwn = g_own.size();
}

// The level of the host's last battle.

void CEvent::BattleRestore()
{
	int		i, battle = GetBattle(), game = GAME_SECOND;

	OwnFind();
	g_iOwn = 0;
	for (i = 0; i < g_nbOwn; i++)
	{
		if (battle != OWNBATTLE + OWNSAVE * g_own[i].gamer + g_own[i].number) continue;
		BattleSetOwn(i);
		return;
	}
	if (battle > 100 && battle < OWNBATTLE && CoopHasFirstGame())
	{
		game = GAME_FIRST;
		battle -= 100;
	}
	if (battle < 1 || battle > CoopGetNbBattle(game)) battle = min(max(m_multi, 1), CoopGetNbBattle(game));
	m_multi = battle;
	CoopSetMission(game, COOP_BATTLE + battle);
}

// Its lobby appears: at the beginning, or after a battle. For those who are out of it, the others can still be
// fighting then.

void CEvent::BattleInit()
{
	char	text[100];
	BOOL	bBack = g_bOptions && !g_bNewGame;

	g_bOptions = FALSE;
	if (!bBack)
	{
		LobbyInit();
		m_bDrawMap = FALSE;
	}
	CoopChange();
	if (!bBack && CoopIsRunning())
	{
		LoadString(TX_BATTLEGOES, text, 100);
		CoopPushChat(text);
	}
}

// Something is different in the lobby. The level needs m_players too.

void CEvent::BattleChange()
{
	NetPlayer*	pPlayer;
	int			i, map;
	BOOL		bOwn = (CoopGetMission() > COOP_CUSTOM);

	for (i = 0; i < MAXCOOP; i++)
	{
		pPlayer = &m_pNetwork->m_players[i];
		pPlayer->bIsPresent = CoopIsPlayer(i);
		pPlayer->ready = CoopIsTicked(i);
		pPlayer->dpid = i + 1;
		pPlayer->team = CoopGetTeam(i);
		strcpy(pPlayer->name, CoopGetName(i));
	}
	if (CoopIsHost()) m_pNetwork->UpdateInfo(CoopGetNbPlayer(), CoopIsRunning());
	if (m_phase == WM_PHASE_PLAYERS) PlayersChange();
	if (m_phase != WM_PHASE_MULTI) return;

	if (CoopGetMission() > COOP_BATTLE)
	{
		if (!bOwn) m_multi = CoopGetMission() - COOP_BATTLE;
		map = CoopGetMission() + CoopGetGame() * 1000;
		if (map != g_map && bOwn)
		{
			if (CustomShow()) g_map = map;
		}
		else if (map != g_map)
		{
			g_map = map;
			SetGame(CoopGetGame());
			m_bDrawMap = m_pDecor->Read(m_gamer, CoopGetMission(), FALSE);
		}
		if (m_bDrawMap) DrawMap();
	}
	NetAdjustLobbyButtons();
	LobbyInternet();
	SetHide(WM_PHASE_PLAYERS, !CoopIsHost());
	EnterLobby();
	LobbyTip();
}

// The players in the lobby of a battle. Up to MAXNETPLAYER, there is a row for each one, like in the original. With more
// of them, there are two of them in each row, with the name between his two buttons.

#define LOBBYROWS	4
#define LOBBYX		56		// the first column of two
#define LOBBYDX		149		// the next one
#define LOBBYTICK	104		// from the button for the team to the other one

// Returns whose button this is, or -1.

int CEvent::BattleGetPlayer(int button)
{
	if (button >= WM_BUTTON1 && button <= WM_BUTTON8) return button - WM_BUTTON1;
	if (button >= WM_BUTTON11 && button <= WM_BUTTON14) return button - WM_BUTTON11;
	if (button >= WM_BUTTON31 && button <= WM_BUTTON34) return button - WM_BUTTON31 + 4;
	return -1;
}

int CEvent::BattleGetButton(int player, BOOL bTick)
{
	if (!bTick) return WM_BUTTON1 + player;
	return (player < 4) ? WM_BUTTON11 + player : WM_BUTTON31 + player - 4;
}

BOOL CEvent::BattleIsFull()
{
	int		i, nb = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (m_pNetwork->m_players[i].bIsPresent) nb++;
	}
	return nb > LOBBYROWS;
}

// The place of one of the buttons of a player.

POINT CEvent::BattleGetPos(int player, BOOL bTick)
{
	int		i, last = 0, row = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!m_pNetwork->m_players[i].bIsPresent) continue;
		last = i;
		if (i < player) row++;
	}
	if (last < LOBBYROWS) row = player; // like in the original, a row stays empty if somebody has left

	if (!BattleIsFull()) return POINT(bTick ? 288 : 80, 98 + row * 42);
	return POINT(LOBBYX + row / LOBBYROWS * LOBBYDX + (bTick ? LOBBYTICK : 0), 98 + row % LOBBYROWS * 42);
}

void CEvent::BattleDrawPlayers()
{
	NetPlayer*	pPlayer;
	const char*	pNext;
	char		text[100], line[3][100];
	POINT		pos;
	int			i, j, nb, dy, font;
	BOOL		bFit, bFull = BattleIsFull();

	LoadString(0xFE, text, 100);
	DrawTextLeft(m_pPixmap, POINT(bFull ? LOBBYX + 4 : 130, 82), text, FONTWHITE);
	LoadString(0x11E, text, 100);
	for (i = 0; i < (bFull ? 2 : 1); i++)
	{
		DrawTextLeft(m_pPixmap, POINT(bFull ? LOBBYX + i * LOBBYDX + LOBBYTICK + DIMBUTTONX - GetTextWidth(text) : 288, 82), text, FONTWHITE);
	}

	for (i = 0; i < MAXCOOP; i++)
	{
		pPlayer = &m_pNetwork->m_players[i];
		if (!pPlayer->bIsPresent) continue;

		pos = BattleGetPos(i, FALSE);
		if (pPlayer->team >= MAXTEAM && (bFull || (pPlayer->dpid == m_pNetwork->m_dpid && !pPlayer->ready)))
		{
			m_pPixmap->DrawIcon(-1, CHCOLOR, ICON_COLORDISC + pPlayer->team, pos);
		}
		if (!bFull)
		{
			DrawTextLeft(m_pPixmap, POINT(130, pos.y + 12), pPlayer->name, FONTWHITE);
			continue;
		}
		if (pPlayer->team < MAXTEAM) m_pPixmap->DrawIcon(-1, CHBUTTON, 108 + 6 + pPlayer->team, pos);
		m_pPixmap->DrawIcon(-1, CHBUTTON, (pPlayer->ready ? 91 : 90) + 6, BattleGetPos(i, TRUE));

		// A long name takes two lines, or small letters if a word does not fit.
		for (font = FONTWHITE; ; font = FONTLITTLE)
		{
			bFit = TRUE;
			for (pNext = pPlayer->name, nb = 0; *pNext != 0 && nb < 3; nb++)
			{
				pNext = GetTextLine(pNext, line[nb], LOBBYNAME, font);
				if (*pNext != 0 && pNext[-1] != ' ') bFit = FALSE;
			}
			if (font == FONTLITTLE || (bFit && nb < 3)) break;
		}
		dy = (font == FONTLITTLE) ? DIMLITTLEY : DIMTEXTY;
		if (font == FONTLITTLE) m_pPixmap->SetInk(256, RGB(24, 20, 16)); // yellow is hard to read here
		for (j = 0; j < nb; j++)
		{
			DrawText(m_pPixmap, POINT(pos.x + DIMBUTTONX + 3, pos.y + (DIMBUTTONY - nb * dy) / 2 + j * dy), line[j], font);
		}
		m_pPixmap->SetInk(256);
	}
}

// The host chooses another level.

void CEvent::BattleSetLevel(int game, int battle)
{
	if (CoopGetState() != COOP_LOBBY) return;
	battle = min(max(battle, 1), CoopGetNbBattle(game));
	SetSetting(SET_BATTLE, (game == GAME_FIRST) ? 100 + battle : battle);
	CoopSetMission(game, COOP_BATTLE + battle);
	m_multi = battle;
}

// One that he has made himself. Two of them can have the same number, in different saves.

void CEvent::BattleSetOwn(int index)
{
	if (CoopGetState() != COOP_LOBBY || index < 0 || index >= g_nbOwn) return;
	g_iOwn = index;
	g_map = 0;
	SetSetting(SET_BATTLE, OWNBATTLE + OWNSAVE * g_own[index].gamer + g_own[index].number);
	CoopSetPreview(0, NULL, 0);
	CoopChoose(CoopGetGame(), COOP_CUSTOM + g_own[index].number);
}

// Is there another level in this list, before or after the present one?

BOOL CEvent::BattleIsLevel(int step)
{
	int		index = (CoopGetMission() > COOP_CUSTOM) ? g_iOwn : m_multi - 1;

	return index + step >= 0 && index + step < ((CoopGetMission() > COOP_CUSTOM) ? g_nbOwn : CoopGetNbBattle(CoopGetGame()));
}

void CEvent::BattleStep(int step)
{
	if (CoopGetMission() > COOP_CUSTOM) BattleSetOwn(min(max(g_iOwn + step, 0), g_nbOwn - 1));
	else BattleSetLevel(CoopGetGame(), m_multi + step);
}

// The next list: the first game, the second one, and his own levels. Each one begins where he was in it. The number stays
// between the two games: 1 to 10 are nearly the same in both.

void CEvent::BattleNextList()
{
	char	text[250];

	if (CoopGetState() != COOP_LOBBY) return;
	if (CoopGetMission() < COOP_CUSTOM && CoopGetGame() != GAME_FIRST)
	{
		OwnFind();
		if (g_nbOwn != 0)
		{
			BattleSetOwn(min(g_iOwn, g_nbOwn - 1));
			return;
		}
		if (!HasFirstGame())		// there is no other list. Otherwise, the first game simply comes next
		{
			LoadString(TX_BATTLENOOWN, text, sizeof(text));
			CoopPushChat(text);
		}
	}
	if (CoopGetGame() == GAME_FIRST && CoopGetMission() < COOP_CUSTOM)
	{
		BattleSetLevel(GAME_SECOND, m_multi);
		return;
	}
	if (HasFirstGame() && !CoopHasFirstGame())
	{
		LoadString(TX_COOPNOFIRST, text, 100);
		CoopPushChat(text);
	}
	BattleSetLevel(CoopHasFirstGame() ? GAME_FIRST : GAME_SECOND, m_multi);
}

// The name of the level, on its small picture.

void CEvent::BattleDrawLevel()
{
	char	res[100], text[100];

	m_buttons[GetButtonIndex(WM_BUTTON39)].Draw(); // the picture lies on it
	if (CoopGetMission() > COOP_CUSTOM)
	{
		DrawTextLeft(m_pPixmap, POINT(MAPX - GetTextWidth(g_title) / 2, 199), g_title, FONTGOLD);
		LoadString(CoopIsHost() ? TX_CUSTOMBATTLESAVE : TX_CUSTOMBATTLE, res, 100);
		sprintf(text, res, CoopGetMission() - COOP_CUSTOM, CustomSave());
	}
	else
	{
		LoadString(!HasFirstGame() ? 0xFF : (CoopGetGame() == GAME_FIRST) ? TX_COOPFIRST : TX_COOPSECOND, res, 100);
		sprintf(text, res, m_multi);
	}
	DrawTextLeft(m_pPixmap, POINT(MAPX - GetTextWidth(text) / 2, 217), text, FONTWHITE);
}

// The host has pressed the button to begin.

BOOL CEvent::BattleBegin()
{
	int		i;

	if (!CoopIsHost() || CoopGetState() != COOP_LOBBY || CoopGetNbPlayer() < 2) return FALSE;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (CoopIsPlayer(i) && !CoopIsTicked(i)) return FALSE;
	}
	if (CoopGetMission() > COOP_CUSTOM && !CustomCheck()) return FALSE;
	memset(g_doors, 1, sizeof(g_doors));
	return CoopGo(CoopGetMission(), TRUE);
}

// This player has won the battle, but the others don't always know it yet. Those who have lost look at the others until
// then, and see the picture for it with COOPEVENT_END.

void CEvent::BattleEnd()
{
	CoopOut(COOPOUT_WON);
	CoopOut(COOPOUT_LEFT);
	FlushInput();
	ChangePhase(WM_PHASE_WINMOVIEMULTI);
}

/////////////////////////////////////////////////////////////////////////////
// The message that he is typing

// It can have two lines (CHATTEXT). In the original, it has one with 40 letters.

#define MAXINPUTLINE	4		// one that comes from a level can have more than two in the lobby, or the other way round
#define TALKWIDTH		330
#define INPUTX			76		// in the lobby: the place there is as high as one line, or as two with small letters
#define INPUTY			412
#define INPUTDY			11
#define INPUTWIDTH		292
#define INPUTONELINE	285		// as long as it isn't wider, it looks like in the original

// Where each line begins.

static int GetInputLines(const char* pText, int width, int font, int* pStart = NULL)
{
	const char*	pNext = pText;
	char		line[100];
	int			nb = 0;

	do
	{
		if (pStart != NULL) pStart[nb] = pNext - pText;
		nb++;
		pNext = GetTextLine(pNext, line, width, font);
	}
	while (*pNext != 0 && nb < MAXINPUTLINE);
	return nb;
}

BOOL CEvent::IsChatInput()
{
	return m_phase == WM_PHASE_COOP || m_phase == WM_PHASE_MULTI || IsTalking();
}

BOOL CEvent::ChatHasPlace(char letter)
{
	char	text[sizeof(m_textInput) + 1];

	if (strlen(m_textInput) >= CHATTEXT) return FALSE;
	memcpy(text, m_textInput, m_textHiliStart);
	text[m_textHiliStart] = letter;
	strcpy(text + m_textHiliStart + 1, m_textInput + m_textHiliStart);

	if (IsTalking()) return GetInputLines(text, TALKWIDTH, FONTWHITE) <= 2;
	return GetTextWidth(text) <= INPUTONELINE || GetInputLines(text, INPUTWIDTH, FONTLITTLE) <= 2;
}

// Draws it with the place where he is typing. pos: the first line.

void CEvent::ChatDrawInput(POINT pos, int width, int font, int dy)
{
	int		start[MAXINPUTLINE], nb, i;
	char	line[100];

	nb = GetInputLines(m_textInput, width, font, start);
	for (i = 0; i < nb; i++, pos.y += dy)
	{
		GetTextLine(m_textInput + start[i], line, width, font);
		DrawText(m_pPixmap, pos, line, font);
		if (m_textCursorIndex % 16 >= 8 || m_textHiliEnd < start[i] || (i + 1 < nb && m_textHiliEnd >= start[i + 1])) continue;
		if (m_textHiliEnd - start[i] < (int)strlen(line)) line[m_textHiliEnd - start[i]] = 0;
		DrawText(m_pPixmap, POINT(pos.x + GetTextWidth(line, font), pos.y), (char*)"|", font);
	}
}

void CEvent::LobbyDrawInput()
{
	static const POINT	table[] = { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 0, 0 } };	// a shadow, and then the text
	int		y = INPUTY + (2 - GetInputLines(m_textInput, INPUTWIDTH, FONTLITTLE)) * INPUTDY / 2, i;

	if (GetTextWidth(m_textInput) <= INPUTONELINE)
	{
		PutTextInputBox(POINT(221, 418));
		return;
	}
	for (i = 0; i < 4; i++)
	{
		m_pPixmap->SetInk(256, (i < 3) ? RGB(16, 16, 16) : RGB(255, 255, 255));
		ChatDrawInput(POINT(INPUTX + table[i].x, y + table[i].y), INPUTWIDTH, FONTLITTLE, INPUTDY);
	}
	m_pPixmap->SetInk(256);
	if (g_bStepPicture) m_textCursorIndex++;
}

/////////////////////////////////////////////////////////////////////////////
// Chat in a level

// The key T opens a line below the picture to type a message. As long as it is there, the keys are for the
// text, also T, and not for Blupi. Enter sends the message, and Esc or Enter without a text only close the line.
// The messages of the others appear above it and vanish after a while, but while he types, he sees all again.

#define MAXTALK		6
#define TALKTIME	10000	// ms

typedef struct
{
	char	text[100];
	DWORD	time;
}
Talk;

static Talk		g_talk[MAXTALK];
static int		g_nbTalk = 0;
static BOOL		g_bTalkKey = FALSE;		// the key T that has opened the line is still down: it is not a text

BOOL CEvent::TalkIsPossible()
{
	return (m_phase == WM_PHASE_PLAY && CoopIsPlaying()) || (m_phase == WM_PHASE_BUILD && JointIsHere());
}

BOOL CEvent::IsTalking()
{
	return g_bTalk && TalkIsPossible();
}

void CEvent::TalkOpen(BOOL bOpen)
{
	g_bTalk = bOpen;
	g_bTalkKey = bOpen;
	m_textInput[0] = 0;
	m_textHiliStart = m_textHiliEnd = 0;
	m_textCursorIndex = 0;
	m_keyPress = 0;
	m_pDecor->KeyChange(0);
	EmoteClose();
}

// From the lobby to the editor: what he was typing is not lost.

void CEvent::TalkEnter()
{
	g_nbTalk = 0;
	g_bTalk = (m_textInput[0] != 0);
	g_bTalkKey = FALSE;
	m_keyPress = 0;
}

BOOL CEvent::TalkKey(WPARAM wParam, LPARAM lParam)
{
	BOOL	bRepeat = (lParam & 0x40000000) != 0;

	if (!TalkIsPossible()) return FALSE;

	if (!g_bTalk)
	{
		if (wParam != 'T' || bRepeat) return FALSE;
		if (m_phase == WM_PHASE_BUILD && ((m_keyPress & KEY_JUMP) || GetKeyState(VK_CONTROL) < 0)) return FALSE; // see BuildKey
		if (m_posCheat != 0 && IsCheatKey((char)KeysReal())) return FALSE; // it goes on with the word of a cheat
		m_posCheat = 0;
		TalkOpen(TRUE);
		return TRUE;
	}

	if (!bRepeat) g_bTalkKey = FALSE;
	if (wParam == VK_RETURN)
	{
		if (bRepeat) return TRUE;
		if (m_textInput[0] != 0) CoopChat(m_textInput);
		TalkOpen(FALSE);
		return TRUE;
	}
	if (wParam == VK_ESCAPE)
	{
		TalkOpen(FALSE);
		return TRUE;
	}
	if (wParam >= VK_F1 && wParam <= VK_F12) return FALSE;
	if (wParam == VK_PAUSE) return FALSE;
	TreatTextInput(WM_KEYDOWN, wParam, lParam);
	return TRUE;
}

BOOL CEvent::TalkChar(WPARAM wParam, LPARAM lParam)
{
	if (!IsTalking()) return FALSE;
	if (!g_bTalkKey) TreatTextInput(WM_CHAR, wParam, lParam);
	return TRUE;
}

void CEvent::TalkPush(const char* pText)
{
	if (g_nbTalk == MAXTALK)
	{
		memmove(&g_talk[0], &g_talk[1], (MAXTALK - 1) * sizeof(Talk));
		g_nbTalk--;
	}
	strcpy(g_talk[g_nbTalk].text, pText);
	g_talk[g_nbTalk++].time = (DWORD)(LONGLONG)GameClock();
}

void CEvent::TalkTell(int text)
{
	char	res[100];

	LoadString(text, res, 100);
	TalkPush(res);
}

void CEvent::TalkDraw()
{
	char	text[100];
	POINT	pos = POINT(10, 424);
	int		i;

	// The lives of all players are there.
	if (m_phase == WM_PHASE_BUILD) pos = POINT(64, 438);
	else if (LivesAreCounted()) pos.y = LivesGetTop() - DIMTEXTY - 2 - ((CoopGetSpeed() > SPEEDONE) ? DIMTEXTY : 0);

	if (IsTalking())
	{
		LoadString(TX_COOPTALK, text, 100);
		pos.y -= (GetInputLines(m_textInput, TALKWIDTH, FONTWHITE) - 1) * DIMTEXTY;
		DrawTextLeft(m_pPixmap, HudPos(pos.x, pos.y), text, FONTGOLD);
		ChatDrawInput(HudPos(pos.x + GetTextWidth(text) + 6, pos.y), TALKWIDTH, FONTWHITE, DIMTEXTY);
		if (g_bStepPicture) m_textCursorIndex++;
	}
	for (i = g_nbTalk - 1; i >= 0; i--)
	{
		if (!IsTalking() && (DWORD)(LONGLONG)GameClock() - g_talk[i].time > TALKTIME) break;
		pos.y -= DIMTEXTY;
		DrawTextLeft(m_pPixmap, HudPos(pos.x, pos.y), g_talk[i].text, FONTWHITE);
	}
}

/////////////////////////////////////////////////////////////////////////////
// Level

// The host has pressed the button to begin.

BOOL CEvent::CoopBegin()
{
	if (!CoopIsHost() || CoopGetNbPlayer() < 2) return FALSE;

	HubGameEnd();
	if (IsHubList()) return CustomCheck() && HubCoopBegin();
	if (CoopGetMission() > COOP_CUSTOM)
	{
		if (!CustomCheck()) return FALSE;
		memset(g_doors, 1, sizeof(g_doors)); // no door leads out of it
	}
	else if (CoopGetMission() == COOP_HUB) CoopTakeSave(CoopGetGame());
	else if (!ReadDoors(m_gamer, CoopGetGame(), g_doors)) memset(g_doors, 1, sizeof(g_doors));
	return CoopGo(CoopGetMission(), TRUE);
}

// The game that begins at the hub goes on where the host is in his save (the one that is chosen in the
// lobby). After each level that they win, its doors are written: CoopNext.

void CEvent::CoopTakeSave(int game)
{
	ReadInfo(m_gamer);
	ChooseGame(game);
	m_pDecor->GetDoors(g_doors);
	WriteInfo(m_gamer); // a new save has no file yet
	CoopSetSave(GetSaveNumber(m_gamer));
	CoopSetProgress(TRUE);
	m_bBuildOfficialMissions = FALSE; // see CoopKeepCheats
	m_pDecor->SetBuildOfficialMissions(FALSE);
}

// All players must begin at the same places: a level of the editor only has them for the teams 5 to 8 (LevelTeams) if
// nobody has an older version. Otherwise it is as if they weren't there. Those for co-op are always there: who has an older
// version begins at the usual place. The bombs of the teams 5 to 8 can be in any level: outside of a battle, they only have
// other colors.

static int	g_oldPlayer = -1;
static int	g_oldBomb = -1;

static BOOL HasTeamBomb(void* pLevel, int size, const LevelTeams* pTeams)
{
	int		i, type;

	for (i = 0; i < LevelGetNbObject(pLevel, size); i++)
	{
		type = LevelGetObject(pLevel, i)->type;
		if (i < OLDOBJECT && (pTeams->bomb[i / 8] & 1 << i % 8)) type += MAXTEAM; // see BattleReadBombs
		if (type >= TYPE_BOMBEPERSO1 + MAXTEAM && type <= TYPE_BOMBEPERSO8) return TRUE;
	}
	return FALSE;
}

static void ChooseTeams(void* pLevel, int size)
{
	LevelTeams*	pTeams = GetLevelTeams((DescFile*)pLevel);
	BOOL		bBomb;

	g_oldPlayer = g_oldBomb = -1;
	if (pTeams == NULL) return;
	if (CoopIsBattle())
	{
		pTeams->coop = 0;
		g_oldPlayer = CoopFindOld();
		pTeams->bUse = (g_oldPlayer == -1);
		if (!pTeams->bUse) ZeroMemory(pTeams, sizeof(LevelTeams));
		return;
	}
	bBomb = HasTeamBomb(pLevel, size, pTeams);
	if (bBomb) g_oldBomb = CoopFindOld();
	if (pTeams->coop != 0) g_oldPlayer = CoopFindOld();
	pTeams->starts = 0;
	pTeams->bUse = (bBomb && g_oldBomb == -1);
	if (!pTeams->bUse) ZeroMemory(pTeams->bomb, sizeof(pTeams->bomb));
	if (!pTeams->bUse && pTeams->coop == 0) ZeroMemory(pTeams, sizeof(LevelTeams));
}

// All must have the same objects: a level with more than OLDOBJECT only begins if nobody has an older version. If it doesn't
// have so many, then only the places that are free behind them are missing for everybody. The same for one with the items of
// custom.h.

static BOOL ChooseLarge(int mission, const BYTE* pLevel, int* pSize, char* pText)
{
	char	res[100];
	int		player = CoopFindOldPaint();

	if (player != -1 && CustomIsNewFile(pLevel, *pSize))
	{
		LoadString(TX_COOPOLDCUSTOM, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	player = CoopFindOldLatest();
	if (player != -1 && CustomIsLatestFile(pLevel, *pSize))
	{
		LoadString(TX_COOPOLDCUSTOM, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	player = CoopFindOldTurned();
	if (player != -1 && CustomIsTurnedFile(pLevel, *pSize))
	{
		LoadString(TX_COOPOLDCUSTOM, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	player = CoopFindOldNewest();
	if (player != -1 && CoopFindOldLarge() == -1 && mission > COOP_CUSTOM + NEWCUSTOM)
	{
		LoadString(TX_COOPOLDNUMBER, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player), NEWCUSTOM);
		return FALSE;
	}
	if (player != -1 && CustomIsNewestFile(pLevel, *pSize))
	{
		LoadString((LevelGetNbObject(pLevel, *pSize) > FULLOBJECT && CoopFindOldLarge() == -1) ? TX_COOPOLDMANY : TX_COOPOLDCUSTOM, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	player = CoopFindOldLarge();
	if (player == -1) return TRUE;
	if (mission > COOP_CUSTOM + OLDCUSTOM)
	{
		LoadString(TX_COOPOLDNUMBER, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player), OLDCUSTOM);
		return FALSE;
	}
	if (CustomIsFile(pLevel, *pSize))
	{
		LoadString(TX_COOPOLDCUSTOM, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	if (LevelIsBig(pLevel))
	{
		LoadString(TX_COOPOLDBIG, res, sizeof(res));
		sprintf(pText, res, CoopGetName(player));
		return FALSE;
	}
	if (!LevelIsLarge(pLevel, *pSize)) return TRUE;
	if (LevelGetNbObject(pLevel, *pSize) == OLDOBJECT)
	{
		*pSize = LevelGetSize(pLevel, 0);
		return TRUE;
	}
	LoadString(TX_COOPOLDLARGE, res, sizeof(res));
	sprintf(pText, res, CoopGetName(player));
	return FALSE;
}

// Sends a level to everybody. COOPEVENT_LEVEL comes next, for the host like for the others. bRefill: the last one is
// finished or lost, so they all have their lives again.

BOOL CEvent::CoopGo(int mission, BOOL bRefill)
{
	BYTE*	pLevel;
	char	text[200] = "";
	int		size;
	BOOL	bOriginal, bOK = FALSE;

	SetGame(CoopGetGame());
	pLevel = m_pDecor->CoopReadLevel((mission > COOP_CUSTOM) ? CustomSave() : m_gamer, mission, &size, &bOriginal);
	if (pLevel == NULL) return FALSE;

	if (CoopCheckLevel(pLevel, size) && ChooseLarge(mission, pLevel, &size, text))
	{
		if (HubGameIsCoop()) HubGamePut(pLevel, size, m_pDecor->CoopGetAllDoors(), FALSE, g_doors);
		ChooseTeams(pLevel, size);
		bOK = CoopStart(mission, pLevel, size, bOriginal, g_doors, m_pDecor->CoopGetAllDoors(), bRefill);
	}
	if (text[0] != 0) CoopPushChat(text);
	free(pLevel);
	return bOK;
}

// The host can save a level in the middle, and go on with it later: coopsave.h. The pages for it are those for one player, and
// WM_PHASE_COOPREAD in the lobby.

BOOL CEvent::CoopCanSave()
{
	return CoopIsHost() && CoopIsTogether() && !CoopIsReplay();
}

// He goes on with this one: COOPEVENT_LEVEL comes next. If it isn't possible, he is told why where he comes from.

BOOL CEvent::CoopReadSaved(int rank)
{
	const CoopSaveHead*	pHead;
	BYTE*	pLevel = NULL;
	char	text[200] = "";
	int		size, game = GetGame(), hub = 0;
	BOOL	bOK = FALSE;
	HubGame	old = g_hubGame;

	pHead = CoopSaveOpen(m_gamer, rank);
	if (pHead != NULL && CoopIsHost() && !CoopIsBattle())
	{
		if (pHead->game == GAME_FIRST && !CoopHasFirstGame()) LoadString(TX_COOPREADFIRST, text, 100);
		else pLevel = CoopSaveGetLevel(FALSE, &size);
		if (pLevel != NULL && CoopCheckLevel(pLevel, size))
		{
			SetGame(pHead->game);
			if (ChooseLarge(pHead->mission, pLevel, &size, text))
			{
				ChooseTeams(pLevel, size);
				HubGameEnd();
				if (CoopSaveGetHub() != NULL)
				{
					HubGameRead(CoopSaveGetHub(), m_gamer);
					if (g_hubGame.bOn && g_hubGame.level == pHead->mission - COOP_CUSTOM) g_hubGame.bCoop = TRUE;
					else HubGameEnd(); // this hub isn't there any more
				}
				if (HubGameIsCoop())
				{
					hub = COOP_CUSTOM + g_hubGame.root;
					CoopSetProgress(TRUE);
					memset(g_doors, 1, sizeof(g_doors));
					HubGamePut(pLevel, size, pHead->bAllDoors, TRUE, g_doors);
				}
				else if (pHead->bHub && pHead->mission < COOP_CUSTOM)
				{
					hub = COOP_HUB;
					CoopTakeSave(pHead->game);
				}
				else if (pHead->mission > COOP_CUSTOM || !ReadDoors(m_gamer, pHead->game, g_doors)) memset(g_doors, 1, sizeof(g_doors));
				bOK = CoopStartSaved(pHead->game, pHead->mission, hub, pLevel, size, pHead->bOriginal, g_doors, pHead->bAllDoors);
				if (!bOK) g_hubGame = old;
				else if (HubGameIsCoop())
				{
					g_hubOwner = g_hubGame.owner;
					g_hubRoot = g_hubGame.root;
				}
			}
			if (!bOK) SetGame(game);
		}
		free(pLevel);
	}
	if (bOK) return TRUE;

	CoopSaveClose();
	if (text[0] == 0) LoadString(TX_COOPREADBAD, text, 100);
	if (CoopIsPlaying())
	{
		m_pDecor->NotifPush(text);
		ChangePhase(WM_PHASE_PLAY);
	}
	else
	{
		ChangePhase(WM_PHASE_COOP);
		CoopPushChat(text);
	}
	return FALSE;
}

// The level is loaded: now it is as it was then.

void CEvent::CoopTakeSaved()
{
	const CoopSaveHead*	pHead = CoopSaveGet();
	int		mission = CoopGetMission(), step = pHead->step, size;
	BYTE*	pState = NULL;
	char	text[100];

	if (m_pDecor->CoopSaveTake(mission == COOP_HUB || (mission < COOP_CUSTOM && mission % 10 == 0 && mission != 10))) pState = m_pDecor->JoinSave(CoopGetSelf(), &size);
	CoopSaveClose();
	if (pState != NULL)
	{
		CoopReadySaved(step, pState, size);
		free(pState);
		return;
	}
	CoopStop();
	LoadString(TX_COOPREADBAD, text, 100);
	CoopPushChat(text);
}

// The small picture of the one that is chosen, see CEvent::ReadAll. The level that is played is still there: the others don't
// wait.

BOOL CEvent::CoopReadAll()
{
	BOOL	bOK, bPlay = CoopIsPlaying();
	int		game = GetGame();

	if (bPlay) m_pDecor->StateHold();
	bOK = m_pDecor->CoopSaveDraw(m_gamer, m_fileIndex);
	SetGame(game);
	if (bPlay)
	{
		m_pDecor->Read(m_gamer, CoopGetMission(), FALSE);
		m_pDecor->StateRelease();
	}
	g_map = 0; // the lobby has another one
	return bOK;
}

// A player has left the level (COOPWAY): opens the doors in the save of the host, like CDecor::BlupiStep with one
// player, and goes on with the next level.

void CEvent::CoopNext(int way, int number)
{
	int		mission = CoopGetMission(), world = mission / 10, next;

	if (HubGameIsCoop())
	{
		HubCoopNext(way, number);
		return;
	}
	if (way == COOPWAY_LOST)
	{
		// Like with one player: back to the area. If it was there, they begin again at the same place.
		next = (mission == COOP_HUB || mission == GetLastWorld()) ? COOP_HUB : mission / 10 * 10;
	}
	else if (way == COOPWAY_DOOR)
	{
		if (mission == COOP_HUB) next = number * 10;
		else next = (number == 199) ? COOP_HUB : world * 10 + number;
	}
	else if (mission == COOP_HUB)
	{
		next = GetLastWorld();
	}
	else if (mission == GetLastWorld())
	{
		CoopStop(COOPEND_ALL);
		return;
	}
	else
	{
		next = (way == COOPWAY_KEY) ? COOP_HUB : world * 10;
		g_doors[(way == COOPWAY_KEY) ? 180 + world : mission + 1] = 0;
		WriteDoors(m_gamer, GetGame(), g_doors);
	}

	if (CoopGo(next, way != COOPWAY_DOOR)) return;
	TalkTell(TX_COOPNOLEVEL);
	if (!CoopGo(mission, FALSE)) CoopStop();
}

// The host has pressed the button to leave the level: everybody goes back to the area, or from there to the hub.

void CEvent::CoopBack()
{
	int		mission = CoopGetMission();

	if (HubGameIsCoop())
	{
		if (HubGameBack()) HubCoopGo(FALSE);
		else CoopStop();
		return;
	}
	if (mission == GetLastWorld() || mission % 10 == 0 || !CoopGo(mission / 10 * 10, FALSE))
	{
		if (!CoopGo(COOP_HUB, FALSE)) CoopStop();
	}
}

/////////////////////////////////////////////////////////////////////////////
// A hub of the host
//
// It is the same as the hubs of the games (hubgame.h), but only the host has the levels and knows what is done: that is kept in his
// saved game. The others get each level when it begins, with its doors as they are then (HubGamePut).

BOOL CEvent::HubCoopBegin()
{
	CoopSetProgress(TRUE);
	m_bBuildOfficialMissions = FALSE;
	m_pDecor->SetBuildOfficialMissions(FALSE);
	memset(g_doors, 1, sizeof(g_doors));
	if (!HubGameBegin(m_gamer, g_hubOwner, g_hubRoot, TRUE)) return FALSE;
	g_hubGame.bCoop = TRUE;
	if (CoopGo(CoopGetMission(), TRUE)) return TRUE;
	HubGameEnd();
	return FALSE;
}

// A level that isn't there any more: back to the hub before it.

void CEvent::HubCoopGo(BOOL bRefill)
{
	while (!CoopGo(COOP_CUSTOM + g_hubGame.level, bRefill))
	{
		TalkTell(TX_HUBMISSING);
		if (HubGameBack()) continue;
		CoopStop();
		return;
	}
}

void CEvent::HubCoopNext(int way, int number)
{
	if (way == COOPWAY_LOST)
	{
		HubGameLost(FALSE);
	}
	else if (way == COOPWAY_DOOR && (HubIsHere() || number == HUBBACK))
	{
		if (m_pDecor->HubHasDoor(number) && !HubGameDoor(number)) // out of the main hub
		{
			CoopStop();
			return;
		}
	}
	else if (HubGameWin(way == COOPWAY_KEY)) // also with one of the signs of the games
	{
		CoopStop(COOPEND_ALL);
		return;
	}
	HubCoopGo(way != COOPWAY_DOOR);
}

// Leaves the game. For the others, it is over if the host does it.

BOOL CEvent::CoopLeave()
{
	NoticeCloseResult();
	CoopClose();
	if (HubGameIsCoop()) HubGameEnd();
	CoopKeepCheats(FALSE);
	NetEnumSessions();
	return ChangePhase(WM_PHASE_SESSION);
}

// The key for another speed.

void CEvent::CoopSpeed(int speed)
{
	if (!CoopIsPlaying()) return;
	if (CoopIsHost()) CoopSetSpeed(min(speed, 3 * SPEEDONE));
	else m_pDecor->CoopTell(TX_COOPNOSPEED);
}

// The key for the pause.

void CEvent::CoopPause()
{
	if (m_phase != WM_PHASE_PLAY) return;
	if (CoopIsHost()) CoopSetPause(!CoopGetPause());
	else m_pDecor->CoopTell(TX_COOPNOPAUSE);
}

// This player comes into a level that is already running: now he knows how it is.

void CEvent::EnterState()
{
	const void*	pState;
	int			size;

	pState = CoopTakeState(&size);
	if (pState == NULL) return;
	if (m_pDecor->JoinLoad((const BYTE*)pState, size))
	{
		CoopEntered();
		m_pDecor->JoinAppear();
		return;
	}
	if (CoopIsReplay()) return; // see RecLevel
	CoopLeave();
	m_pNetwork->SetError(LINKEND_LOST);
}

// Something has arrived from the others.

void CEvent::TreatCoop(CoopEvent* pEvent)
{
	char	res[100], text[200];
	const char*	pNext;
	int		mission, id;
	BOOL	bGoesOn;

	text[0] = 0;
	switch (pEvent->event)
	{
	case COOPEVENT_LOBBY:
		CoopChange();
		CheatRight();
		break;

	case COOPEVENT_CHAT:
		if (CoopIsPlaying()) NoticeSay(pEvent->player, pEvent->text);
		sprintf(text, "<%s> %s", CoopGetName(pEvent->player), pEvent->text);
		for (pNext = text; *pNext != 0; )
		{
			pNext = GetTextLine(pNext, res, TALKWIDTH, FONTWHITE);
			TalkPush(res);
		}
		break;

	case COOPEVENT_JOIN:
	case COOPEVENT_LEAVE:
		id = (pEvent->event == COOPEVENT_JOIN) ? TX_COOPJOIN : pEvent->value ? TX_COOPREMOVED : TX_COOPLEFT;
		if (pEvent->event == COOPEVENT_LEAVE && pEvent->player == g_remove) g_remove = -1; // another one can have his place now
		LoadString(id, res, 100);
		sprintf(text, res, (pEvent->event == COOPEVENT_JOIN) ? CoopGetName(pEvent->player) : pEvent->text);
		if (CoopIsPlaying()) m_pDecor->CoopTell(id, (pEvent->event == COOPEVENT_JOIN) ? CoopGetName(pEvent->player) : pEvent->text);
		if (JointIsHere() && pEvent->event == COOPEVENT_LEAVE) TalkPush(text);
		if (m_phase == WM_PHASE_PLAYERS) PlayersChange();
		break;

	case COOPEVENT_JOINT:
		JointTreat(pEvent);
		return;

	case COOPEVENT_MODE:
		LobbyMode();
		if (CoopIsHost()) return;
		LoadString(CoopIsBattle() ? TX_NOWBATTLE : TX_NOWCOOP, text, 100);
		break;

	case COOPEVENT_OUT:
		if (pEvent->player == CoopGetSelf() && IsLevelPhase(m_phase) && !CoopIsPlaying())
		{
			FlushInput();
			ChangePhase(WM_PHASE_MULTI); // the host has left while this player was coming in
			return;
		}
		if (pEvent->player == CoopGetSelf() || pEvent->value == COOPOUT_WON) break; // see COOPEVENT_END for the winner
		if (pEvent->value == COOPOUT_IDLE)
		{
			if (CoopIsPlaying()) m_pDecor->CoopTell(TX_IDLE, CoopGetName(pEvent->player));
			return;
		}
		id = !CoopIsBattle() ? TX_COOPNOLIFE : (pEvent->value == COOPOUT_LEFT) ? 257 : 258;
		LoadString(id, res, 100);
		sprintf(text, res, CoopGetName(pEvent->player));
		if (CoopIsPlaying()) m_pDecor->CoopTell(id, CoopGetName(pEvent->player));
		break;

	case COOPEVENT_LEVEL:
		if (!CoopIsPlaying())
		{
			if (!CoopIsReplay()) CopySave(); // it is already over, but it had new doors
			return;
		}
		if (CoopIsReplay() && !ReplayIsRecord())
		{
			DemoCoopLevel();
			return;
		}
		bGoesOn = (!IsCoopLobby() && m_phase != WM_PHASE_COOPREAD && m_phase != WM_PHASE_WIN && !CoopIsBattle()); // what is said and typed stays
		SetGame(CoopGetGame());
		m_bPrivate = (CoopGetMission() > COOP_CUSTOM);
		if (m_bPrivate) m_private = CoopGetMission() - COOP_CUSTOM;
		if (CoopIsBattle())
		{
			if (!m_bPrivate) m_multi = CoopGetMission() - COOP_BATTLE;
			m_bMulti = TRUE;
			m_pDecor->SetMulti(TRUE);
			m_pDecor->SetTeam(CoopGetTeam(CoopGetSelf()));
		}
		else
		{
			if (!m_bPrivate) m_mission = CoopGetMission();
			m_pDecor->SetDoors((BYTE*)CoopGetDoors());
			m_pDecor->CoopSetAllDoors(CoopGetAllDoors());
			g_bCheatRight = CoopCanCheat();
			g_bCheatTold = CoopGetOption(COOPOPTION_CHEAT);
			if (!g_bCheatRight) m_pDecor->GivenKeep(); // the host has changed his mind
		}
		if (!CoopIsReplay()) m_pSound->StopMusic(); // ChangePhase only does it if a level ends: the next one has its own music, or none
		m_phase = WM_PHASE_COOP; // not one of the menus of a level: it begins again
		if (!bGoesOn)
		{
			g_bTalk = FALSE;
			g_nbTalk = 0;
		}
		NoticeReset(!bGoesOn);
		WatchReset();
		ChangePhase(WM_PHASE_PLAY);
		if (CoopIsLost()) m_pDecor->CoopTell(TX_COOPALLLOST);
		if (CoopIsHost() && g_oldPlayer != -1) m_pDecor->CoopTell(CoopIsBattle() ? TX_BATTLEOLDPLAYER : TX_COOPOLDPLAYER, CoopGetName(g_oldPlayer));
		if (CoopIsHost() && g_oldBomb != -1) m_pDecor->CoopTell(TX_COOPOLDBOMB, CoopGetName(g_oldBomb));
		g_oldPlayer = g_oldBomb = -1;
		if (CoopIsReplay()) // see RecLevel
		{
			if (m_phase == WM_PHASE_PLAY) CoopReady();
			return;
		}
		if (m_phase == WM_PHASE_PLAY)
		{
			if (CoopIsHost() && CoopSaveGet() != NULL)
			{
				CoopTakeSaved();
				return;
			}
			if (CoopIsIdle(CoopGetSelf())) m_pDecor->IdleBegin(FALSE);
			CoopReady();
			CopySave();
		}
		else CoopLeave();
		return;

	case COOPEVENT_STATE:
		EnterState();
		return;

	case COOPEVENT_REVIVE:
		if (!CoopIsPlaying()) return;
		m_pDecor->CoopTell(TX_REVIVED, CoopGetName(pEvent->player));
		if (!CoopIsReplay()) m_pDecor->JoinAgain();
		return;

	case COOPEVENT_BACK:
		if (CoopIsPlaying() && pEvent->player != CoopGetSelf()) m_pDecor->CoopTell(TX_IDLEBACK, CoopGetName(pEvent->player));
		return;

	case COOPEVENT_WAKE:
		m_pDecor->IdleWake();
		return;

	case COOPEVENT_OLD:
		if (CoopGetMission() > COOP_CUSTOM + (CoopKnowsLarge(pEvent->player) ? NEWCUSTOM : OLDCUSTOM))
		{
			LoadString(TX_COOPOLDNUMBER, res, 100);
			sprintf(text, res, CoopGetName(pEvent->player), CoopKnowsLarge(pEvent->player) ? NEWCUSTOM : OLDCUSTOM);
			CoopPushChat(text);
			return;
		}
		m_pDecor->CoopTell(CoopIsBattle() ? TX_BATTLEOLDWATCH : (g_nbPlace > OLDMOVEOBJECT) ? TX_COOPOLDMANY : (m_pDecor->CustomIsLevel() || CoopIsOwnHub()) ? TX_COOPOLDCUSTOM : TX_COOPOLDLARGE, CoopGetName(pEvent->player));
		return;
	case COOPEVENT_ENTER:
		CheatsEnter();
		ShareGoalEnter();
		if (CoopIsHost() && pEvent->player == CoopGetSelf()) // he goes on with a saved level
		{
			LoadString(TX_COOPREADGO, text, 100);
			m_pDecor->NotifPush(text);
			return;
		}
		if (CoopIsPlaying()) NoticeJoin(pEvent->player, CoopIsBattle()); // in a battle, he can only look at the others
		return;

	case COOPEVENT_PREVIEW:
		if (CoopGetMission() > COOP_CUSTOM) g_map = 0;
		CoopChange();
		return;

	case COOPEVENT_NEXT:
		if (CoopIsHub()) CoopNext(pEvent->value, pEvent->number);
		return;

	case COOPEVENT_RESULT:
		if (CoopIsReplay()) return;
		strcpy(text, (m_phase == WM_PHASE_COOP) ? "" : m_pDecor->GetMissionTitle()); // it is still the same level
		if (text[0] == 0 && CoopGetResult()->mission == COOP_HUB) LoadString(TX_SETHUB, text, 100);
		if (text[0] == 0)
		{
			LoadString((CoopGetResult()->mission > COOP_CUSTOM) ? TX_CUSTOMLEVEL : TX_SETLEVELNB, res, 100);
			sprintf(text, res, (CoopGetResult()->mission > COOP_CUSTOM) ? CoopGetResult()->mission - COOP_CUSTOM : CoopGetResult()->mission);
		}
		text[99] = 0;
		FitText(text, 290);
		NoticeResult(CoopGetResult(), text);
		return;

	case COOPEVENT_END:
		if (CoopIsBattle())
		{
			// Who has lost has looked at the others until now. Who has gone away is already in the lobby, and who has won
			// still looks at the pictures for it.
			if (m_bMulti)
			{
				FlushInput();
				ChangePhase(CoopIsLate() ? WM_PHASE_MULTI : WM_PHASE_LOSTMULTI);
			}
			CoopChange();
			LoadString((pEvent->value != COOPEND_WIN) ? TX_BATTLENONE : (pEvent->player == CoopGetSelf()) ? TX_BATTLEWINSELF : TX_BATTLEWIN, res, 100);
			sprintf(text, res, CoopGetName(pEvent->player));
			break;
		}
		if (pEvent->value == COOPEND_WIN && CoopIsHost())
		{
			// Usually, they want to play the next one now.
			CoopStepLevel(1);
		}
		if (HubGameIsCoop()) HubGameEnd();
		FlushInput();
		ChangePhase((pEvent->value == COOPEND_ALL) ? WM_PHASE_WIN : WM_PHASE_COOP);
		CopySave();
		if (pEvent->value == COOPEND_ALL)
		{
			LoadString(TX_COOPALL, text, 100);
		}
		else if (pEvent->value == COOPEND_WIN)
		{
			LoadString((pEvent->player == CoopGetSelf()) ? TX_COOPWINSELF : TX_COOPWIN, res, 100);
			sprintf(text, res, CoopGetName(pEvent->player));
		}
		else if (pEvent->value == COOPEND_LOST)
		{
			LoadString(TX_COOPALLLOST, text, 100);
		}
		else if (!CoopIsHost())
		{
			LoadString(TX_COOPSTOP, text, 100);
		}
		break;

	case COOPEVENT_LOST:
		if (HubGameIsCoop()) HubGameEnd();
		NoticeCloseResult();
		CopySave();
		CoopKeepCheats(FALSE);
		NetEnumSessions();
		m_pNetwork->SetError((pEvent->value == LINKEND_NONE) ? LINKEND_LOST : pEvent->value);
		ChangePhase(WM_PHASE_SESSION);
		return;
	}

	if (!CoopIsReplay()) CoopPushChat(text);
}

/////////////////////////////////////////////////////////////////////////////
// Demos with several players, see replay.h

// Begins the one for this level. Returns FALSE if there is none: then the demo of the original is played.

BOOL CEvent::DemoCoopStart(int mission)
{
	if (!ReplayOpen(mission)) return FALSE;

	CoopKeepCheats(TRUE);
	CoopReplay();
	NetStep(); // the players and the level: see DemoCoopLevel
	if (m_phase == WM_PHASE_PLAY && CoopIsPlaying())
	{
		NetStep(); // it begins
		if (CoopGetState() == COOP_PLAY) return TRUE;
	}
	DemoCoopStop();
	return FALSE;
}

// The level is there, with those who play from the beginning.

void CEvent::DemoCoopLevel()
{
	m_bPrivate = TRUE;
	m_private = ReplayGetMission();
	g_bTalk = FALSE;
	g_nbTalk = 0;
	NoticeReset(TRUE);
	WatchReset();
	LivesReset();
	ChangePhase(WM_PHASE_PLAY);
	if (m_phase == WM_PHASE_PLAY) CoopReady();
}

// Everything is like before it.

void CEvent::DemoCoopStop()
{
	if (!ReplayIsOn()) return;
	CoopClose();
	ReplayClose();
	CoopKeepCheats(FALSE);
	g_bTalk = FALSE;
	g_nbTalk = 0;
	NoticeReset(TRUE);
	WatchReset();
	LivesReset();
}

// Nothing of the chat is in the level any more.

void CEvent::TalkClear()
{
	g_bTalk = FALSE;
	g_nbTalk = 0;
}
