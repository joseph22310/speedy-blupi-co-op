// EvCoop.cpp
//

#include <windows.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include "cheats.h"
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "emote.h"
#include "event.h"
#include "game.h"
#include "misc.h"
#include "network.h"
#include "notice.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: the screens for several players in the levels for one player, see coop.h. The battles
// have the screens of the original, and use the same functions for everything else.

static BOOL		g_bProgress = FALSE;	// the doors and lives in memory are not those of the player
static BOOL		g_bNewGame = FALSE;		// the lobby appears for the first time
static BOOL		g_bColor = FALSE;		// the player has asked for another color
static int		g_map = 0;				// the level that the lobby shows
static BYTE		g_doors[200];			// host: the doors in his save, for the game that they play
static char		g_save[2][150] = { "", "" };	// host: what the lobby tells about his save
static BOOL		g_bSecret = TRUE;		// host: the code and the addresses of his game can't be seen on the screen
static char		g_address[41] = "";		// the last one that was typed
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
		phase == WM_PHASE_HELP ||
		phase == WM_PHASE_CHEAT;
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
	CoopLogTraffic();
	m_pNetwork->Update(); // what is new goes out at once

	bStep = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// Name of the player

// The name that the others see has a file of its own. It has nothing to do with the names of the saves: the player
// types it once, before his first game with others, and can change it later (WM_PHASE_NETNAME).

#define NETNAMEFILE		"data\\netname.def"

static char		g_netName[COOP_NAME + 1] = "";
static BOOL		g_bNetName = FALSE;		// has the file been read?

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

void CEvent::NetNameInit()
{
	char	name[100];
	char*	pName = GetNetName();
	int		i;

	SetHide(WM_PHASE_SERVICE, pName == NULL); // without a name, he can't go on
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
	DrawTextCenter(TX_NETNAMETYPE, LXIMAGE / 2, 190, FONTWHITE);
	PutTextInputBox(POINT(LXIMAGE / 2, 232));
	SetEnable(WM_PHASE_DONETNAME, IsRealName(m_textInput));
}

// Next to the button that changes it, below the two kinds of games.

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

// The games come and go in the list while the player looks at it.

void CEvent::SessionStep()
{
	int		i, step = m_pNetwork->JoinStep();
	BOOL	bWait = (step == NETJOIN_WAIT);
	BOOL	bBattle = (m_pNetwork->GetKind() == NETKIND_BATTLE);

	if (step == NETJOIN_READY)
	{
		m_pNetwork->FreeSessionList();
		if (CoopJoin(m_pNetwork->GetLink(), GetNetName(), max(GetSetting(SET_COOPCOLOR), 0), HasFirstGame(), bBattle))
		{
			g_bNewGame = TRUE;
			ChangePhase(bBattle ? WM_PHASE_MULTI : WM_PHASE_COOP);
			return;
		}
		CoopClose();
		m_pNetwork->Close();
		m_pNetwork->SetError(LINKEND_LOST);
	}

	m_nbFiles = m_pNetwork->GetNbSessions();
	if (m_fileIndex >= m_nbFiles) m_fileIndex = max(m_nbFiles - 1, 0);
	if (m_filePageOffset >= m_nbFiles) m_filePageOffset = max(m_nbFiles - 1, 0) / 6 * 6;
	SetHide(WM_BUTTON10, m_filePageOffset == 0);
	SetHide(WM_BUTTON11, m_filePageOffset + 6 >= m_nbFiles);
	for (i = 0; i < 6; i++)
	{
		SetHide(WM_BUTTON1 + i, m_filePageOffset + i >= m_nbFiles);
		if (GetState(WM_BUTTON1 + i) != (m_filePageOffset + i == m_fileIndex)) SetState(WM_BUTTON1 + i, m_filePageOffset + i == m_fileIndex);
	}
	SetEnable(WM_PHASE_DP_JOIN, m_nbFiles != 0 && !bWait);
	SetEnable(WM_PHASE_DP_CREATELOBBY, !bWait);
	SetEnable(WM_PHASE_DP_REFRESH, !bWait);
	SetEnable(WM_PHASE_ADDRESS, !bWait);
	SetEnable(WM_PHASE_PORT, !bWait);
}

// Behind the name of a game in the list: they play already. Joining is still possible.

void CEvent::SessionDrawRunning(int index, POINT pos)
{
	char	text[100];

	if (!m_pNetwork->IsSessionRunning(index)) return;
	LoadString(TX_LISTPROGRESS, text, 100);
	DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
}

// What happens at the moment: below the list, or in it if there are no games.

void CEvent::SessionDraw()
{
	char	text[100];
	int		id = TX_NETSEARCH;

	if (m_pNetwork->IsJoining()) id = TX_NETJOIN;
	else if (m_pNetwork->GetError() != LINKEND_NONE) id = TX_NETEND_1 + m_pNetwork->GetError() - LINKEND_SOCKET;
	else if (m_nbFiles != 0) return;

	LoadString(id, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, (m_nbFiles < 6) ? 322 : 94), text, (id == TX_NETSEARCH) ? FONTWHITE : FONTGOLD);
}

/////////////////////////////////////////////////////////////////////////////
// Address of a game

void CEvent::AddressInit()
{
	strcpy(m_textInput, g_address);
	m_textHiliStart = 0;
	m_textHiliEnd = strlen(m_textInput);
	m_textCursorIndex = 0;
}

void CEvent::AddressDraw()
{
	char	res[100], text[100];

	LoadString(TX_BUTTON_ADDRESS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 103), text, FONTGOLD);
	LoadString(TX_NETADDRESS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 190), text, FONTWHITE);
	PutTextInputBox(POINT(LXIMAGE / 2, 232));
	LoadString(TX_NETADDRHINT, res, 100);
	sprintf(text, res, LINK_PORT);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 266), text, FONTLITTLE);
	LoadString(TX_NETADDRHINT2, text, 100);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 278), text, FONTLITTLE);
	LoadString(TX_NETPASTE, text, 100);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 290), text, FONTLITTLE);
	SetEnable(WM_PHASE_DOADDRESS, m_textInput[0] != '\0');
}

BOOL CEvent::AddressJoin()
{
	if (m_textInput[0] == '\0') return FALSE;
	strncpy(g_address, m_textInput, sizeof(g_address) - 1);
	m_pNetwork->JoinAddress(g_address);
	return ChangePhase(WM_PHASE_SESSION); // it shows how it goes on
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
	int		state;

	if ((m_phase != WM_PHASE_COOP && m_phase != WM_PHASE_MULTI) || !CoopIsHost()) return;
	state = m_pNetwork->GetInternet(code);
	if (state == g_internet && (state != ROUTER_OPEN || strcmp(code, g_code) == 0)) return;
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
		LoadString(TX_NETHELP_OPEN, res, sizeof(res));
		sprintf(text, res, address);
		CoopPushChat(text);
	}
	if (state == ROUTER_CLOSED)
	{
		LoadString(TX_NETHELP_CLOSED, res, sizeof(res));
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
		LoadString(TX_NETHELP_OFF, text, sizeof(text));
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

	if (state == ROUTER_OFF) LoadString(CoopIsBattle() ? 0xFD : TX_COOPTITLE, pText, 100);
	else if (state == ROUTER_WAIT) LoadString(TX_NETASKS, pText, 100);
	else if (code[0] == 0) LoadString(TX_NETCLOSED, pText, 100);
	else
	{
		LoadString((state == ROUTER_OPEN) ? TX_NETCODE : TX_NETCODECLOSED, res, 100);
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

// The host has chosen a level of the games: it will also be the one in his next lobby.

static void KeepLevel()
{
	int		mission = CoopGetMission();

	if (mission > 0 && mission < COOP_CUSTOM) SetSetting(SET_COOPLEVEL, (CoopGetGame() == GAME_FIRST) ? LEVELFIRST + mission : mission);
}

// The player makes a new game.

BOOL CEvent::CoopCreate()
{
	int		color, level;

	RefreshSettings(SET_COOPWARP, SET_MAX - 1); // everything is as in the last lobby
	color = GetSetting(SET_COOPCOLOR);
	if (color == NOSETTING) color = max(GetSetting(SET_BLUPICOLOR), 0);

	if (!m_pNetwork->CreateSession(GetNetName(), GetNetName())) return ChangePhase(WM_PHASE_SESSION); // it shows why

	SaveInit();
	m_pNetwork->FreeSessionList();
	m_pNetwork->SetInternet(GetSetting(SET_COOPNET) != 0);
	CoopHost(m_pNetwork->GetLink(), GetNetName(), color, HasFirstGame());
	level = max(GetSetting(SET_COOPLEVEL), COOP_HUB);
	CoopSetMission((level > LEVELFIRST && HasFirstGame()) ? GAME_FIRST : GAME_SECOND, COOP_HUB);
	SetGame(CoopGetGame());
	if ((level > LEVELFIRST) == (CoopGetGame() == GAME_FIRST) && m_pDecor->CoopIsLevel(m_gamer, level % LEVELFIRST))
	{
		CoopSetMission(CoopGetGame(), level % LEVELFIRST);
	}
	CoopSetOption(COOPOPTION_WARP, GetSetting(SET_COOPWARP) == 1);
	CoopSetOption(COOPOPTION_CHEAT, GetSetting(SET_COOPCHEAT) == 1);
	CoopSetOption(COOPOPTION_GOAL, GetSetting(SET_COOPGOAL) == 1);
	CoopSetDoorChoice(max(GetSetting(SET_COOPDOORS), 1));
	CoopSetLives(min(max(GetSetting(SET_COOPLIVES), 0), COOP_MAXLIVES));
	g_bNewGame = TRUE;
	return ChangePhase(WM_PHASE_COOP);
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
	LobbyInit();
	m_pDecor->SetBuildOfficialMissions(FALSE);
	CoopChange();
}

// The host can open his game for the internet, copy the code, and see it.

void CEvent::LobbyInternet()
{
	static int	tip, tipSecret, icon;
	char		code[16];
	int			net = m_pNetwork->GetInternet(code);
	BOOL		bHost = CoopIsHost();

	SetHide(WM_BUTTON19, !bHost);
	SetState(WM_BUTTON19, net != ROUTER_OFF);
	tip = (net != ROUTER_OFF) ? TX_BUTTON_NETON : TX_BUTTON_NETOFF;
	m_buttons[GetButtonIndex(WM_BUTTON19)].SetToolTips(&tip, 1);
	SetHide(WM_BUTTON21, !bHost);
	SetEnable(WM_BUTTON21, code[0] != 0);
	SetHide(WM_BUTTON27, !bHost);
	SetState(WM_BUTTON27, !g_bSecret);
	icon = g_bSecret ? IC_BT_HIDE : IC_BT_SHOW;
	SetIconMenu(WM_BUTTON27, &icon, 1);
	tipSecret = g_bSecret ? TX_BUTTON_CODESHOW : TX_BUTTON_CODEHIDE;
	m_buttons[GetButtonIndex(WM_BUTTON27)].SetToolTips(&tipSecret, 1);
}

// Something is different in the lobby.

void CEvent::CoopChange()
{
	static int	tips[3];
	int			i, map, icon;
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
	if (m_phase != WM_PHASE_COOP) return;

	map = CoopGetMission() + CoopGetGame() * 1000;
	if (map != g_map && CoopGetMission() > COOP_CUSTOM)
	{
		if (CustomShow()) g_map = map;
		SaveShow();
	}
	else if (map != g_map && CoopGetMission() != 0)
	{
		g_map = map;
		SetGame(CoopGetGame());
		m_mission = CoopGetMission();
		m_bDrawMap = m_pDecor->Read(m_gamer, m_mission, FALSE);
		if (m_bDrawMap && m_mission == COOP_HUB) m_pDecor->CoopLookAtStart();
		if (m_bDrawMap) m_pDecor->DrawMap(TRUE, -1);

		SaveShow();
	}

	for (i = 0; i < MAXCOOP; i++)
	{
		SetHide(WM_BUTTON1 + i, !CoopIsPlayer(i));
		SetEnable(WM_BUTTON1 + i, i == CoopGetSelf());
	}
	SetHide(WM_BUTTON15, !bHost || !HasFirstGame());
	icon = (CoopGetGame() == GAME_FIRST) ? IC_BT_TEAM1 : IC_BT_TEAM2; // "1" and "2"
	SetIconMenu(WM_BUTTON15, &icon, 1);
	SetHide(WM_PREV, !bHost);
	SetHide(WM_NEXT, !bHost);
	SetEnable(WM_PREV, CoopFindLevel(-1) != 0);
	SetEnable(WM_NEXT, CoopFindLevel(1) != 0);
	SetHide(WM_BUTTON16, !bHost);
	SetHide(WM_BUTTON17, !bHost);
	SetState(WM_BUTTON16, CoopGetOption(COOPOPTION_WARP));
	SetState(WM_BUTTON17, CoopGetOption(COOPOPTION_CHEAT));
	tips[0] = CoopGetOption(COOPOPTION_WARP) ? TX_BUTTON_WARPON : TX_BUTTON_WARPOFF;
	m_buttons[GetButtonIndex(WM_BUTTON16)].SetToolTips(&tips[0], 1);
	tips[1] = CoopGetOption(COOPOPTION_CHEAT) ? TX_BUTTON_CHEATON : TX_BUTTON_CHEATOFF;
	m_buttons[GetButtonIndex(WM_BUTTON17)].SetToolTips(&tips[1], 1);
	SetHide(WM_BUTTON28, !bHost);
	tips[2] = CoopGetOption(COOPOPTION_GOAL) ? TX_BUTTON_GOALALL : TX_BUTTON_GOALONE;
	m_buttons[GetButtonIndex(WM_BUTTON28)].SetToolTips(&tips[2], 1);
	LobbyInternet();
	SetHide(WM_BUTTON18, !bHost || CoopGetMission() != COOP_HUB);
	CustomLobby();
	SaveLobby();
	LivesLobby();
	CopyLobby();
	EnterLobby();
	SetHide(WM_PHASE_COOPSTART, !bHost);
	SetEnable(WM_PHASE_COOPSTART, CoopGetNbPlayer() > 1);
	LobbyTip();
}

// Returns the next one that can be chosen, or 0: the hub, or a level with a goal. The areas only have doors, they
// come after the hub. The levels that the host has made are a list of their own, with all that he has.

int CEvent::CoopFindLevel(int step)
{
	int		mission = CoopGetMission(), first = COOP_HUB, last = GetLastWorld(), found = 0;
	int		dir = (step < 0) ? -1 : 1;

	if (!CoopIsHost() || mission == 0) return 0;
	if (mission > COOP_CUSTOM)
	{
		first = COOP_CUSTOM + 1;
		last = COOP_CUSTOM + NBCUSTOM;
	}
	for (step = abs(step), mission += dir; mission >= first && mission <= last; mission += dir)
	{
		if (step > 0) step--;
		if (mission > COOP_CUSTOM && !m_pDecor->CoopIsCustom(m_gamer, mission)) continue;
		if (mission < COOP_CUSTOM && mission != COOP_HUB && !m_pDecor->CoopIsLevel(m_gamer, mission)) continue;
		found = mission;
		if (step == 0) break;
	}
	return found; // with a big step, the last one that there is in this direction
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

void CEvent::CoopDrawLobby()
{
	char	res[100], text[100], line[CHATLINE];
	POINT	pos;
	int		i, ping, lg, y;

	GetLobbyTitle(text);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 32), text, FONTGOLD);
	LoadString(TX_COOPPLAYERS, res, 100);
	sprintf(text, res, CoopGetNbPlayer(), MAXCOOP);
	DrawTextLeft(m_pPixmap, POINT(66, 78), text, FONTWHITE);

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!CoopIsPlayer(i)) continue;
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON1 + i));
		m_pPixmap->DrawIcon(-1, CHCOLOR, ICON_COLORHEAD + CoopGetColor(i), pos);

		strcpy(text, CoopGetName(i));
		lg = strlen(text);
		while (lg > 2 && GetTextWidth(text) > 100) strcpy(text + --lg - 2, "..");
		pos.x += DIMBUTTONX + 4;
		pos.y += 8;
		if (i == CoopGetSelf()) DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y), text, FONTGOLD);
		else DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y), text, FONTWHITE);

		text[0] = 0;
		ping = CoopGetPing(i);
		if (i == 0) LoadString(TX_COOPHOST, text, 100);
		if (ping >= 0) sprintf(text + strlen(text), "%s%d ms", (i == 0) ? "  " : "", ping);
		pos.y += 16;
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
	}

	if (CoopGetMission() != 0)
	{
		if (m_bDrawMap) m_pPixmap->DrawIcon(-1, CHMAP, 0, POINT(377, 75));
		y = SaveDraw();
		if (CoopGetMission() == COOP_HUB)
		{
			LoadString((CoopGetGame() == GAME_FIRST) ? TX_COOPFIRSTHUB : TX_COOPSECONDHUB, text, 100);
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(text) / 2, y), text, FONTWHITE);
		}
		else if (CoopGetMission() > COOP_CUSTOM)
		{
			LoadString(TX_CUSTOMLEVEL, res, 100);
			sprintf(text, res, CoopGetMission() - COOP_CUSTOM);
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(text) / 2, y - 16), text, FONTWHITE);
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(g_title) / 2, y), g_title, FONTGOLD);
		}
		else
		{
			LoadString((CoopGetGame() == GAME_FIRST) ? TX_COOPFIRST : TX_COOPSECOND, res, 100);
			sprintf(text, res, CoopGetMission());
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(text) / 2, 217), text, FONTWHITE);
		}
	}

	// How many players a door needs, on the button for it.
	if (CoopIsHost() && CoopGetMission() == COOP_HUB)
	{
		strcpy(text, GetDoorText());
		DrawTextLeft(m_pPixmap, POINT(571 - GetTextWidth(text) / 2, 261), text, FONTWHITE);
	}

	LivesDrawLobby();

	// Who has to be at the goal, on the button for it.
	if (CoopIsHost())
	{
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON28));
		m_pPixmap->SetZoom(0.5, pos);
		m_pPixmap->DrawIcon(-1, CHELEMENT, 29 + (GetTickCount() / 150) % 8, POINT(pos.x + 2, pos.y + 1));
		m_pPixmap->SetZoom(1, POINT(0, 0));
		if (CoopGetOption(COOPOPTION_GOAL)) LoadString(TX_COOPNEEDALL, text, 100);
		else strcpy(text, "1");
		DrawTextLeft(m_pPixmap, POINT(pos.x + 27 - GetTextWidth(text) / 2, pos.y + 21), text, FONTWHITE);
	}

	// The others only see what the host has chosen.
	if (!CoopIsHost())
	{
		static const int	lines[6] = { TX_COOPCHOOSES, TX_COOPWARPON, TX_COOPCHEATON, TX_COOPDOORS, TX_COOPLIVES, TX_COOPGOALALL };
		BOOL	bShow[6];
		int		nb = 0;

		bShow[0] = TRUE;
		bShow[1] = CoopGetOption(COOPOPTION_WARP);
		bShow[2] = CoopGetOption(COOPOPTION_CHEAT);
		bShow[3] = (CoopGetDoorNeed() != 1 && CoopGetMission() == COOP_HUB);
		bShow[4] = (CoopGetLives() != 0);
		bShow[5] = CoopGetOption(COOPOPTION_GOAL);
		for (i = 0; i < 6; i++) nb += (bShow[i] != FALSE);
		pos.y = (nb < 5) ? 246 : (nb == 5) ? 240 : 236;
		for (i = 0; i < 6; i++)
		{
			if (!bShow[i]) continue;
			if (i == 0 && CoopIsAway()) // see EnterDraw
			{
				pos.y += 10 + 2 * DIMLITTLEY;
				continue;
			}
			LoadString(lines[i], text, 100);
			if (i == 4)
			{
				strcpy(res, text);
				sprintf(text, res, CoopGetLives());
			}
			if (i == 3)
			{
				strcpy(res, text);
				sprintf(text, res, GetDoorText());
			}
			pos.x = 479 - GetTextWidth(text, FONTLITTLE) / 2;
			DrawText(m_pPixmap, pos, text, FONTLITTLE);
			pos.y += DIMLITTLEY;
		}
		CopyDraw();
	}

	LoadString(0x100, text, 100);
	DrawTextLeft(m_pPixmap, POINT(80, 301), text, FONTWHITE);
	pos = POINT(80, 323);
	for (i = 0; i < MAXCHAT; i++)
	{
		GetChatLine(i, line);
		if (line[0] != 0) DrawText(m_pPixmap, pos, line, FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	PutTextInputBox(POINT(221, 418));
	SetEnable(WM_BUTTON20, m_textInput[0] != '\0');
	CoopDrawKeys();
	EnterDraw();
}

// Draws the keys for the level. Each text has two parts: the key, and what it does. With more than four
// players, there is no place next to them, and the keys are in two lines below everything.

static const int g_keyText[] =
{
	TX_COOPKEY_MOVE, TX_COOPKEY_JUMP, TX_COOPKEY_FIRE, TX_COOPKEY_CHAT, TX_COOPKEY_EMOTE, TX_COOPKEY_WARP, TX_COOPKEY_MENU, TX_COOPKEY_HELP,
	TX_COOPKEY_PAUSE, TX_COOPKEY_SPEED, TX_COOPKEY_ZOOM, TX_COOPKEY_VIEW, TX_COOPKEY_FULL
};

void CEvent::CoopDrawKeys()
{
	char	text[100];
	char*	pWhat;
	POINT	pos;
	BOOL	bList = TRUE;
	int		i;

	for (i = 4; i < MAXCOOP; i++)
	{
		if (CoopIsPlayer(i)) bList = FALSE;
	}

	pos = bList ? POINT(204, 78) : POINT(48, 454);
	for (i = 0; i < (int)(sizeof(g_keyText) / sizeof(g_keyText[0])); i++)
	{
		if (g_keyText[i] == TX_COOPKEY_WARP && !CoopGetOption(COOPOPTION_WARP)) continue;
		LoadString(g_keyText[i], text, 100);
		pWhat = strchr(text, '|');
		if (pWhat == NULL) continue;
		*pWhat++ = 0;
		if (bList)
		{
			DrawTextLeft(m_pPixmap, pos, text, FONTGOLD);
			DrawTextLeft(m_pPixmap, POINT(pos.x + GetTextWidth(text) + 6, pos.y), pWhat, FONTWHITE);
			pos.y += DIMTEXTY - 1;
			continue;
		}
		pWhat[-1] = ':';
		memmove(pWhat + 1, pWhat, strlen(pWhat) + 1);
		*pWhat = ' ';
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
		pos.x += GetTextWidth(text, FONTLITTLE) + 14;
		if (g_keyText[i] == (CoopGetOption(COOPOPTION_WARP) ? TX_COOPKEY_MENU : TX_COOPKEY_HELP)) pos = POINT(48, pos.y + DIMLITTLEY);
	}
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

	if (message >= WM_BUTTON1 && message <= WM_BUTTON8)
	{
		g_bColor = TRUE;
		CoopNextColor();
	}
	if (message == WM_BUTTON15)
	{
		if (CoopHasFirstGame())
		{
			CoopSetMission((CoopGetGame() == GAME_FIRST) ? GAME_SECOND : GAME_FIRST, (CoopGetMission() == COOP_HUB) ? COOP_HUB : 10);
			KeepLevel();
		}
		else
		{
			LoadString(TX_COOPNOFIRST, text, 100);
			ChatPush(text);
		}
	}
	if (message == WM_PREV || message == WM_NEXT)
	{
		step = (m_keyPress & KEY_JUMP) ? 10 : 1;
		mission = CoopFindLevel((message == WM_PREV) ? -step : step);
		if (mission != 0) CoopChoose(CoopGetGame(), mission);
		KeepLevel();
	}
	if (message == WM_BUTTON18)
	{
		// Each time one more player, up to all of them. Then one is enough again.
		nb = max(CoopGetNbPlayer(), 2);
		need = min(CoopGetDoorChoice(), nb);
		if (need == nb) need = 1;
		else need = (need + 1 == nb) ? MAXCOOP : need + 1;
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
	if (message == WM_BUTTON22) CustomButton();
	if (message == WM_BUTTON23) LivesButton();
	if (message == WM_BUTTON24) CopyButton();
	if (message == WM_BUTTON25) SaveButton(-1);
	if (message == WM_BUTTON26) SaveButton(1);
	if (message == WM_BUTTON27) SecretButton();
}

/////////////////////////////////////////////////////////////////////////////
// The levels that the host has made himself

// The number of the level that is chosen also tells which list the host looks at: from COOP_CUSTOM + 1 on, it is a
// level of the editor, in the save that he plays with. It belongs to the game that it looks like. The others don't
// have these files. When the host stays at one of them for a moment, they all get it for the small picture
// (CoopSetPreview). To begin, nobody needs to wait for this, because each level is sent to all anyway.

#define CUSTOMREST	300		// ms

static int		g_lastGame = GAME_SECOND;	// where the host was in the levels of the games
static int		g_lastMission = COOP_HUB;
static int		g_lastCustom = 0;			// and in his own ones

// Returns such a level, or NULL if its file is damaged. It must be freed with free.

BYTE* CEvent::CustomRead(int mission, int* pSize)
{
	BYTE*	pLevel;
	BOOL	bOriginal;

	pLevel = m_pDecor->CoopReadLevel(m_gamer, mission, pSize, &bOriginal);
	if (pLevel != NULL && CoopCheckLevel(pLevel, *pSize)) return pLevel;
	free(pLevel);
	return NULL;
}

// Returns the first one in this save, or 0.

int CEvent::CustomFirst(int gamer)
{
	int		mission;

	for (mission = COOP_CUSTOM + 1; mission <= COOP_CUSTOM + NBCUSTOM; mission++)
	{
		if (m_pDecor->CoopIsCustom(gamer, mission)) return mission;
	}
	return 0;
}

// The host chooses a level.

void CEvent::CoopChoose(int game, int mission)
{
	BYTE*	pLevel;
	int		size;

	if (mission > COOP_CUSTOM)
	{
		pLevel = CustomRead(mission, &size);
		game = (pLevel != NULL && ((DescFile*)pLevel)->region >= REGION_FIRST) ? GAME_FIRST : GAME_SECOND;
		free(pLevel);
	}
	CoopSetMission(game, mission);
}

// Something is different in the lobby.

void CEvent::CustomLobby()
{
	static int	icon = IC_BT_DESIGN, tip;
	BOOL		bHost = CoopIsHost(), bCustom = (CoopGetMission() > COOP_CUSTOM);

	if (bHost && bCustom)
	{
		g_lastCustom = CoopGetMission();
	}
	else if (bHost && CoopGetMission() != 0)
	{
		g_lastGame = CoopGetGame();
		g_lastMission = CoopGetMission();
	}
	SetHide(WM_BUTTON22, !bHost);
	SetIconMenu(WM_BUTTON22, &icon, 1);
	SetState(WM_BUTTON22, bCustom);
	tip = bCustom ? TX_BUTTON_CUSTOMON : TX_BUTTON_CUSTOMOFF;
	m_buttons[GetButtonIndex(WM_BUTTON22)].SetToolTips(&tip, 1);
	if (bCustom) SetHide(WM_BUTTON15, TRUE); // they can be of both games
}

// From one list to the other, and back to the place where he was in it.

void CEvent::CustomButton()
{
	char	res[250], text[300];
	int		mission = g_lastCustom;

	if (CoopGetState() != COOP_LOBBY) return;
	if (CoopGetMission() > COOP_CUSTOM)
	{
		if (g_lastGame == GAME_FIRST && !CoopHasFirstGame()) // somebody has come since then
		{
			g_lastGame = GAME_SECOND;
			if (g_lastMission != COOP_HUB) g_lastMission = 10;
		}
		CoopChoose(g_lastGame, g_lastMission);
		return;
	}
	if (!m_pDecor->CoopIsCustom(m_gamer, mission)) mission = CustomFirst(m_gamer);
	if (mission != 0)
	{
		CoopChoose(CoopGetGame(), mission);
		return;
	}
	LoadString(TX_CUSTOMNONE, res, sizeof(res));
	sprintf(text, res, m_gamer);
	CoopPushChat(text);
}

// The small picture and the title. Returns FALSE if the level has not arrived yet: until then, there is only the
// number.

BOOL CEvent::CustomShow()
{
	const void*	pLevel;
	BYTE*		pFile = NULL;
	int			i, size;

	SetGame(CoopGetGame());
	m_bDrawMap = FALSE;
	g_title[0] = 0;
	if (CoopIsHost()) pLevel = pFile = CustomRead(CoopGetMission(), &size);
	else pLevel = CoopGetPreview(CoopGetMission(), &size);

	if (pLevel != NULL && m_pDecor->ReadLevel(pLevel, size))
	{
		m_bDrawMap = TRUE;
		m_pDecor->DrawMap(TRUE, -1);
		strcpy(g_title, m_pDecor->GetMissionTitle());
		if (g_title[0] == 0) LoadString(TX_NONAME, g_title, 100);
		for (i = 0; g_title[i] != 0; i++)
		{
			if ((BYTE)g_title[i] < ' ') g_title[i] = ' ';
		}
		while (i > 2 && GetTextWidth(g_title) > 200) strcpy(g_title + --i - 2, "..");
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
	else if (!m_pDecor->CoopIsLevel(m_gamer, CoopGetMission())) problem = TX_CUSTOMNOGOAL;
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

	if (m_phase != WM_PHASE_COOP || !CoopIsHost() || CoopGetMission() <= COOP_CUSTOM)
	{
		last = 0;
		return;
	}
	if (CoopGetMission() != last || m_gamer != gamer)
	{
		last = CoopGetMission();
		gamer = m_gamer;
		time = GetTickCount();
		bDone = (CoopGetPreview(last, &size) != NULL); // it was played just now
	}
	if (bDone || GetTickCount() - time < CUSTOMREST) return;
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

#define SAVEWIDTH	118		// between its two buttons

static BOOL IsSaveShown()
{
	return CoopIsHost() && (CoopGetMission() == COOP_HUB || CoopGetMission() > COOP_CUSTOM);
}

void CEvent::SaveInit()
{
	char	name[100];
	int		gamer = GetSetting(SET_LASTSAVE);

	if (gamer >= 1 && gamer <= MAXGAMER && gamer != m_gamer)
	{
		if (ReadName(m_gamer, name)) WriteInfo(m_gamer); // an empty one stays empty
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

	if (!IsSaveShown() || CoopGetState() != COOP_LOBBY) return 0;
	for (i = 1; i < MAXGAMER; i++)
	{
		gamer = (m_gamer - 1 + ((step < 0) ? MAXGAMER - i : i)) % MAXGAMER + 1;
		if (CoopGetMission() == COOP_HUB || CustomFirst(gamer) != 0) return gamer;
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
	if (mission > COOP_CUSTOM)
	{
		if (!m_pDecor->CoopIsCustom(m_gamer, mission)) mission = CustomFirst(m_gamer);
		CoopChoose(CoopGetGame(), mission);
	}
	CoopChange();
}

// Something is different in the lobby.

void CEvent::SaveLobby()
{
	BOOL	bHide = (SaveFind(1) == 0);

	SetHide(WM_BUTTON25, bHide);
	SetHide(WM_BUTTON26, bHide);
}

// The two lines about it: the number and the name, and how many doors are open.

void CEvent::SaveShow()
{
	char	res[100], name[100];
	int		i, nb = 0, lg;

	g_save[0][0] = g_save[1][0] = 0;
	if (!IsSaveShown()) return;

	if (!ReadName(m_gamer, name)) LoadString(TX_SAVEEMPTY, name, 100);
	LoadString(TX_COOPSAVE, res, 100);
	lg = strlen(name);
	sprintf(g_save[0], res, m_gamer, name);
	while (lg > 2 && GetTextWidth(g_save[0]) > SAVEWIDTH)
	{
		strcpy(name + --lg - 2, "..");
		sprintf(g_save[0], res, m_gamer, name);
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

// Returns where the last line about the level is, above them. The buttons are drawn again: the map lies on them.

int CEvent::SaveDraw()
{
	int		i, y = 217;

	m_buttons[GetButtonIndex(WM_BUTTON25)].Draw();
	m_buttons[GetButtonIndex(WM_BUTTON26)].Draw();
	for (i = 1; i >= 0; i--)
	{
		if (g_save[i][0] == 0) continue;
		DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(g_save[i]) / 2, y), g_save[i], FONTGOLD);
		y -= 16;
	}
	return y;
}

/////////////////////////////////////////////////////////////////////////////
// Lives

void CEvent::LivesLobby()
{
	SetHide(WM_BUTTON23, !CoopIsHost());
}

// Each time one more, up to the most that is possible. Then they are not counted again.

void CEvent::LivesButton()
{
	int		lives = (CoopGetLives() + 1) % (COOP_MAXLIVES + 1);

	if (!CoopIsHost() || CoopGetState() != COOP_LOBBY) return;
	CoopSetLives(lives);
	SetSetting(SET_COOPLIVES, lives);
}

// The number is on the button, next to the small Blupi that the level has for a life.

void CEvent::LivesDrawLobby()
{
	char	text[100];
	POINT	pos = GetButtonPos(GetButtonIndex(WM_BUTTON23));

	if (!CoopIsHost()) return;
	if (CoopGetLives() == 0) LoadString(TX_LIVESOFF, text, 100);
	else sprintf(text, "%d", CoopGetLives());
	m_pPixmap->DrawIcon(-1, GetBlupiChannel(CoopGetOwnColor()), 48, POINT(pos.x - 18, pos.y - 25));
	DrawTextLeft(m_pPixmap, POINT(pos.x + 29 - GetTextWidth(text) / 2, pos.y + 13), text, FONTWHITE);
}

/////////////////////////////////////////////////////////////////////////////
// The others are already in a level

void CEvent::EnterLobby()
{
	SetHide(WM_PHASE_COOPENTER, !CoopCanEnter());
}

// On the map of the level: they play now, and who. Below it: what this player can do. An arrow shows the button for it.

#define ENTERX			479		// middle of the map
#define ENTERY			92
#define ENTERWIDTH		172		// longest line with names

void CEvent::EnterDraw()
{
	char		text[200], line[100];
	const char*	pNext;
	char		list[8][100];
	int			i, nb = 0, width, help[2] = { 0, 0 };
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

	LoadString(bBattle ? TX_BATTLEINPROGRESS : TX_INPROGRESS, line, 100);
	width = max(GetTextWidth(line), ENTERWIDTH) + 16;
	SetRect(&rect, ENTERX - width / 2, ENTERY, ENTERX + width / 2, ENTERY + 14 + DIMTEXTY + nb * DIMLITTLEY);
	m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 224);
	DrawTextLeft(m_pPixmap, POINT(ENTERX - GetTextWidth(line) / 2, ENTERY + 6), line, FONTGOLD);
	m_pPixmap->SetInk(256, RGB(255, 255, 255));
	for (i = 0; i < nb; i++) DrawText(m_pPixmap, POINT(ENTERX - GetTextWidth(list[i], FONTLITTLE) / 2, ENTERY + 9 + DIMTEXTY + i * DIMLITTLEY), list[i], FONTLITTLE);
	m_pPixmap->SetInk(256);

	if (CoopIsHost()) return; // he waits until it is over
	if (CoopCanEnter())
	{
		help[0] = bBattle ? TX_ENTERWATCH : TX_ENTERHELP;
		if (bBattle) help[1] = TX_ENTEROR;
		pos = GetButtonPos(GetButtonIndex(WM_PHASE_COOPENTER));
		pos.x -= DIMARROW + 2 + (int)(3.5 * (1 + sin(GetTickCount() % 1000 * 2 * 3.14159265 / 1000)));
		pos.y += (DIMBUTTONY - DIMARROW) / 2;
		m_pPixmap->QuickIcon(CHARROW, GetArrowIcon(CoopGetLook(CoopGetSelf()), 1, 0), pos);
	}
	else
	{
		help[0] = (CoopGetGame() == GAME_FIRST && !HasFirstGame()) ? TX_ENTERNOFIRST : bBattle ? TX_ENTERNOHOST : 0;
		help[1] = bBattle ? TX_ENTERNEXT : TX_ENTERWAIT;
	}
	pos.y = 256;
	for (i = 0; i < 2; i++)
	{
		if (help[i] == 0) continue;
		LoadString(help[i], line, 100);
		m_pPixmap->SetInk(256, RGB(255, 255, 255));
		pos.x = ENTERX - GetTextWidth(line, FONTLITTLE) / 2;
		DrawText(m_pPixmap, pos, line, FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	m_pPixmap->SetInk(256);
}

/////////////////////////////////////////////////////////////////////////////
// Battles

// The player makes a new battle. m_textInput is its name.

BOOL CEvent::BattleCreate()
{
	int		game = GAME_SECOND, battle;

	RefreshSettings(SET_COOPWARP, SET_MAX - 1);
	battle = GetSetting(SET_BATTLE);
	if (battle > 100 && HasFirstGame())
	{
		game = GAME_FIRST;
		battle -= 100;
	}
	if (battle < 1 || battle > CoopGetNbBattle(game)) battle = min(max(m_multi, 1), CoopGetNbBattle(game));

	if (!m_pNetwork->CreateSession(m_textInput, GetNetName())) return ChangePhase(WM_PHASE_SESSION); // it shows why

	m_pNetwork->FreeSessionList();
	m_pNetwork->SetInternet(GetSetting(SET_COOPNET) != 0);
	CoopHost(m_pNetwork->GetLink(), GetNetName(), 0, HasFirstGame(), TRUE);
	CoopSetMission(game, COOP_BATTLE + battle);
	g_bNewGame = TRUE;
	return ChangePhase(WM_PHASE_MULTI);
}

// Its lobby appears: at the beginning, or after a battle. For those who are out of it, the others can still be
// fighting then.

void CEvent::BattleInit()
{
	char	text[100];

	LobbyInit();
	m_bDrawMap = FALSE;
	CoopChange();
	if (CoopIsRunning())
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
	if (m_phase != WM_PHASE_MULTI) return;

	if (CoopGetMission() > COOP_BATTLE)
	{
		m_multi = CoopGetMission() - COOP_BATTLE;
		map = CoopGetMission() + CoopGetGame() * 1000;
		if (map != g_map)
		{
			g_map = map;
			SetGame(CoopGetGame());
			m_bDrawMap = m_pDecor->Read(m_gamer, CoopGetMission(), FALSE);
		}
		if (m_bDrawMap) DrawMap();
	}
	NetAdjustLobbyButtons();
	LobbyInternet();
	EnterLobby();
	LobbyTip();
}

// The players in the lobby of a battle. Up to MAXNETPLAYER, there is a row for each one, like in the original. With more
// of them, there are two of them in each row, with the name between his two buttons.

#define LOBBYROWS	4
#define LOBBYX		56		// the first column of two
#define LOBBYDX		149		// the next one
#define LOBBYTICK	104		// from the button for the team to the other one
#define LOBBYNAME	60		// width of a name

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

// The levels of the other game, please. The number stays: 1 to 10 are nearly the same in both.

void CEvent::BattleNextGame()
{
	char	text[100];

	if (CoopHasFirstGame())
	{
		BattleSetLevel((CoopGetGame() == GAME_FIRST) ? GAME_SECOND : GAME_FIRST, m_multi);
		return;
	}
	LoadString(TX_COOPNOFIRST, text, 100);
	ChatPush(text);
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
// Chat in a level

// The key T opens a line below the picture to type a message. As long as it is there, the keys are for the
// text, also T, and not for Blupi. Enter sends the message, and Esc or Enter without a text only close the line.
// The messages of the others appear above it and vanish after a while, but while he types, he sees all again.

#define MAXTALK		6
#define TALKTIME	10000	// ms
#define TALKWIDTH	330

typedef struct
{
	char	text[100];
	DWORD	time;
}
Talk;

static Talk		g_talk[MAXTALK];
static int		g_nbTalk = 0;
static BOOL		g_bTalkKey = FALSE;		// the key T that has opened the line is still down: it is not a text

BOOL CEvent::IsTalking()
{
	return g_bTalk && m_phase == WM_PHASE_PLAY && CoopIsPlaying();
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

BOOL CEvent::TalkKey(WPARAM wParam, LPARAM lParam)
{
	BOOL	bRepeat = (lParam & 0x40000000) != 0;

	if (m_phase != WM_PHASE_PLAY || !CoopIsPlaying()) return FALSE;

	if (!g_bTalk)
	{
		if (wParam != 'T' || bRepeat) return FALSE;
		if (m_posCheat != 0 && IsCheatKey('T')) return FALSE; // it goes on with the word of a cheat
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
	g_talk[g_nbTalk++].time = GetTickCount();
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
	if (LivesAreCounted()) pos.y = LivesGetTop() - DIMTEXTY - 2 - ((CoopGetSpeed() > SPEEDONE) ? DIMTEXTY : 0);

	if (IsTalking())
	{
		LoadString(TX_COOPTALK, text, 100);
		DrawTextLeft(m_pPixmap, HudPos(pos.x, pos.y), text, FONTGOLD);
		PutTextInputBox(HudPos(pos.x + GetTextWidth(text) + 6 + GetTextWidth(m_textInput) / 2, pos.y));
	}
	for (i = g_nbTalk - 1; i >= 0; i--)
	{
		if (!IsTalking() && GetTickCount() - g_talk[i].time > TALKTIME) break;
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

	if (CoopGetMission() > COOP_CUSTOM)
	{
		if (!CustomCheck()) return FALSE;
		memset(g_doors, 1, sizeof(g_doors)); // no door leads out of it
	}
	else if (CoopGetMission() == COOP_HUB) CoopTakeSave();
	else if (!ReadDoors(m_gamer, CoopGetGame(), g_doors)) memset(g_doors, 1, sizeof(g_doors));
	return CoopGo(CoopGetMission(), TRUE);
}

// The game that begins at the hub goes on where the host is in his save (the one that is chosen in the
// lobby). After each level that they win, its doors are written: CoopNext.

void CEvent::CoopTakeSave()
{
	ReadInfo(m_gamer);
	ChooseGame(CoopGetGame());
	m_pDecor->GetDoors(g_doors);
	WriteInfo(m_gamer); // a new save has no file yet
	CoopSetSave(m_gamer);
	CoopSetProgress(TRUE);
	m_bBuildOfficialMissions = FALSE; // see CoopKeepCheats
	m_pDecor->SetBuildOfficialMissions(FALSE);
}

// Sends a level to everybody. COOPEVENT_LEVEL comes next, for the host like for the others. bRefill: the last one is
// finished or lost, so they all have their lives again.

BOOL CEvent::CoopGo(int mission, BOOL bRefill)
{
	BYTE*	pLevel;
	int		size;
	BOOL	bOriginal, bOK = FALSE;

	SetGame(CoopGetGame());
	pLevel = m_pDecor->CoopReadLevel(m_gamer, mission, &size, &bOriginal);
	if (pLevel == NULL) return FALSE;

	if (CoopCheckLevel(pLevel, size)) bOK = CoopStart(mission, pLevel, size, bOriginal, g_doors, m_pDecor->CoopGetAllDoors(), bRefill);
	free(pLevel);
	return bOK;
}

// A player has left the level (COOPWAY): opens the doors in the save of the host, like CDecor::BlupiStep with one
// player, and goes on with the next level.

void CEvent::CoopNext(int way, int number)
{
	int		mission = CoopGetMission(), world = mission / 10, next;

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

	if (mission == GetLastWorld() || mission % 10 == 0 || !CoopGo(mission / 10 * 10, FALSE))
	{
		if (!CoopGo(COOP_HUB, FALSE)) CoopStop();
	}
}

// Leaves the game. For the others, it is over if the host does it.

BOOL CEvent::CoopLeave()
{
	CoopClose();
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
		break;

	case COOPEVENT_CHAT:
		if (CoopIsPlaying()) NoticeSay(pEvent->player, pEvent->text);
		sprintf(text, "<%s> %s", CoopGetName(pEvent->player), pEvent->text);
		text[99] = 0;
		for (pNext = text; *pNext != 0; )
		{
			pNext = GetTextLine(pNext, res, TALKWIDTH, FONTWHITE);
			TalkPush(res);
		}
		break;

	case COOPEVENT_JOIN:
	case COOPEVENT_LEAVE:
		LoadString((pEvent->event == COOPEVENT_JOIN) ? TX_COOPJOIN : TX_COOPLEFT, res, 100);
		sprintf(text, res, (pEvent->event == COOPEVENT_JOIN) ? CoopGetName(pEvent->player) : pEvent->text);
		if (CoopIsPlaying())
		{
			m_pDecor->CoopTell((pEvent->event == COOPEVENT_JOIN) ? TX_COOPJOIN : TX_COOPLEFT, (pEvent->event == COOPEVENT_JOIN) ? CoopGetName(pEvent->player) : pEvent->text);
		}
		break;

	case COOPEVENT_OUT:
		if (pEvent->player == CoopGetSelf() && IsLevelPhase(m_phase) && !CoopIsPlaying())
		{
			FlushInput();
			ChangePhase(WM_PHASE_MULTI); // the host has left while this player was coming in
			return;
		}
		if (pEvent->player == CoopGetSelf() || pEvent->value == COOPOUT_WON) break; // see COOPEVENT_END for the winner
		id = !CoopIsBattle() ? TX_COOPNOLIFE : (pEvent->value == COOPOUT_LEFT) ? 257 : 258;
		LoadString(id, res, 100);
		sprintf(text, res, CoopGetName(pEvent->player));
		if (CoopIsPlaying()) m_pDecor->CoopTell(id, CoopGetName(pEvent->player));
		break;

	case COOPEVENT_LEVEL:
		if (!CoopIsPlaying())
		{
			CopySave(); // it is already over, but it had new doors
			return;
		}
		bGoesOn = (m_phase != WM_PHASE_COOP && m_phase != WM_PHASE_WIN && !CoopIsBattle()); // what is said and typed stays
		SetGame(CoopGetGame());
		m_bPrivate = (CoopGetMission() > COOP_CUSTOM);
		if (CoopIsBattle())
		{
			m_multi = CoopGetMission() - COOP_BATTLE;
			m_bMulti = TRUE;
			m_pDecor->SetMulti(TRUE);
			m_pDecor->SetTeam(CoopGetTeam(CoopGetSelf()));
		}
		else
		{
			if (m_bPrivate) m_private = CoopGetMission() - COOP_CUSTOM;
			else m_mission = CoopGetMission();
			m_pDecor->SetDoors((BYTE*)CoopGetDoors());
			m_pDecor->CoopSetAllDoors(CoopGetAllDoors());
			if (!CoopCanCheat()) // the host has changed his mind
			{
				CheatsClear();
				m_pDecor->SetSuperBlupi(FALSE);
				m_pDecor->SetDrawSecret(FALSE);
			}
		}
		m_pSound->StopMusic(); // ChangePhase only does it if a level ends: the next one has its own music, or none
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
		if (m_phase == WM_PHASE_PLAY)
		{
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
		m_pDecor->JoinAgain();
		return;

	case COOPEVENT_ENTER:
		CheatsEnter();
		ShareGoalEnter();
		if (CoopIsPlaying()) NoticeJoin(pEvent->player, CoopIsBattle()); // in a battle, he can only look at the others
		return;

	case COOPEVENT_PREVIEW:
		if (CoopGetMission() > COOP_CUSTOM) g_map = 0;
		CoopChange();
		return;

	case COOPEVENT_NEXT:
		if (CoopIsHub()) CoopNext(pEvent->value, pEvent->number);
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
			mission = CoopFindLevel(1);
			if (mission != 0) CoopChoose(CoopGetGame(), mission);
		}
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
		CopySave();
		CoopKeepCheats(FALSE);
		NetEnumSessions();
		m_pNetwork->SetError((pEvent->value == LINKEND_NONE) ? LINKEND_LOST : pEvent->value);
		ChangePhase(WM_PHASE_SESSION);
		return;
	}

	CoopPushChat(text);
}
