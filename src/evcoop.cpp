// EvCoop.cpp
//

#include <windows.h>
#include <stdio.h>
#include "colors.h"
#include "coop.h"
#include "decor.h"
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

// Not in the original: the screens for several players in the levels for one player, see coop.h. The battles
// have the screens of the original, and use the same functions for everything else.

static BOOL		g_bProgress = FALSE;	// the doors and lives in memory are not those of the player
static BOOL		g_bNewGame = FALSE;		// the lobby appears for the first time
static BOOL		g_bColor = FALSE;		// the player has asked for another color
static int		g_map = 0;				// the level that the lobby shows
static BYTE		g_doors[200];			// host: the doors in his save, for the game that they play
static char		g_save[150] = "";		// host: what the lobby tells about it
static char		g_address[41] = "";		// the last one that was typed
static BOOL		g_bTalk = FALSE;		// he is typing a message in a level
static int		g_internet = ROUTER_OFF;	// what the lobby has told about it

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

BOOL CEvent::IsLevelRunning()
{
	return CoopIsPlaying() && (
		m_phase == WM_PHASE_PLAY ||
		m_phase == WM_PHASE_STOP ||
		m_phase == WM_PHASE_SETUPp ||
		m_phase == WM_PHASE_HELP ||
		m_phase == WM_PHASE_CHEAT);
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
	CoopLogTraffic();
	m_pNetwork->Update(); // what is new goes out at once

	bStep = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// Name of the player

// The others see the name of the player's save. As long as nobody has typed one there, it is only
// "Player #1", which would be the same for everybody.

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

// Returns the name that the others see, or NULL if the player has never typed one: the name of his save, or
// the first one of his other saves.

char* CEvent::GetNetName()
{
	static char	name[100];
	int			i;

	if (IsRealName(m_name)) return m_name;
	for (i = 1; i <= 8; i++)
	{
		if (ReadName(i, name) && IsRealName(name)) return name;
	}
	return NULL;
}

// The player has typed his name. It is the name of his first save, the one that he plays with stays the same.

BOOL CEvent::SetNetName()
{
	int		gamer = m_gamer;

	if (!IsRealName(m_textInput)) return FALSE;
	if (gamer != 1)
	{
		WriteInfo(gamer);
		ReadInfo(1);
	}
	strcpy(m_name, m_textInput);
	WriteInfo(1);
	if (gamer != 1) ReadInfo(gamer);
	return TRUE;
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
	char	text[100];

	LoadString(TX_BUTTON_ADDRESS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 103), text, FONTGOLD);
	LoadString(TX_NETADDRESS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 190), text, FONTWHITE);
	PutTextInputBox(POINT(LXIMAGE / 2, 232));
	LoadString(TX_NETPASTE, text, 100);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 262), text, FONTLITTLE);
	LoadString(TX_NETADDRHINT, text, 100);
	DrawText(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text, FONTLITTLE) / 2, 276), text, FONTLITTLE);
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

// The router has answered, or not: the lobby tells what this means.

void CEvent::CoopInternetStep()
{
	char	code[16], res[250], text[300];
	char	(*pList)[32];
	int		state;

	if ((m_phase != WM_PHASE_COOP && m_phase != WM_PHASE_MULTI) || !CoopIsHost()) return;
	state = m_pNetwork->GetInternet(code);
	if (state == g_internet) return;
	g_internet = state;

	if (state == ROUTER_CLOSED)
	{
		pList = (char(*)[32])calloc(1, 32);
		if (pList != NULL)
		{
			m_pNetwork->GetLink()->GetAddresses(pList, 1);
			LoadString(TX_NETHELP_CLOSED, res, sizeof(res));
			sprintf(text, res, NetGetPort(), pList[0]);
			CoopPushChat(text);
			free(pList);
		}
		LoadString((code[0] != 0) ? TX_NETHELP_CODE : (NetGetPort() == LINK_PORT) ? TX_NETHELP_ADDRESS : TX_NETHELP_ADDRPORT, res, sizeof(res));
		sprintf(text, res, NetGetPort());
		CoopPushChat(text);
	}
	if (state == ROUTER_SHARED)
	{
		LoadString(TX_NETHELP_SHARED, text, sizeof(text));
		CoopPushChat(text);
	}
	CoopChange();
}

// The title of the lobby. For the host, it is the code of his game.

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
		sprintf(pText, res, code);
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

// The player makes a new game.

BOOL CEvent::CoopCreate()
{
	int		color = GetSetting(SET_COOPCOLOR);

	if (color == NOSETTING) color = max(GetSetting(SET_BLUPICOLOR), 0);

	if (!m_pNetwork->CreateSession(GetNetName(), GetNetName())) return ChangePhase(WM_PHASE_SESSION); // it shows why

	m_pNetwork->FreeSessionList();
	m_pNetwork->SetInternet(GetSetting(SET_COOPNET) != 0);
	CoopHost(m_pNetwork->GetLink(), GetNetName(), color, HasFirstGame());
	CoopSetMission(GAME_SECOND, COOP_HUB);
	CoopSetOption(COOPOPTION_WARP, GetSetting(SET_COOPWARP) == 1);
	CoopSetOption(COOPOPTION_CHEAT, GetSetting(SET_COOPCHEAT) == 1);
	CoopSetDoorChoice(max(GetSetting(SET_COOPDOORS), 1));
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
	char	(*pList)[32], text[100], res[100], address[40];
	int		nb;

	if (g_bNewGame)
	{
		g_bNewGame = FALSE;
		g_bColor = FALSE;
		g_internet = ROUTER_OFF;
		if (!CoopIsBattle()) CoopKeepCheats(TRUE);
		ChatFlush();
		if (CoopIsHost())
		{
			pList = (char(*)[32])malloc(4 * 32);
			nb = (pList == NULL) ? 0 : m_pNetwork->GetLink()->GetAddresses(pList, 4);
			if (nb > 0)
			{
				strcpy(address, pList[0]);
				if (NetGetPort() != LINK_PORT) sprintf(address + strlen(address), ":%d", NetGetPort());
				LoadString(TX_COOPADDRESS, res, 100);
				sprintf(text, res, address);
				CoopPushChat(text);
			}
			free(pList);
		}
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

// The host can open his game for the internet, and copy the code.

void CEvent::LobbyInternet()
{
	static int	tip;
	char		code[16];
	int			net = m_pNetwork->GetInternet(code);
	BOOL		bHost = CoopIsHost();

	SetHide(WM_BUTTON19, !bHost);
	SetState(WM_BUTTON19, net != ROUTER_OFF);
	tip = (net != ROUTER_OFF) ? TX_BUTTON_NETON : TX_BUTTON_NETOFF;
	m_buttons[GetButtonIndex(WM_BUTTON19)].SetToolTips(&tip, 1);
	SetHide(WM_BUTTON21, !bHost);
	SetEnable(WM_BUTTON21, code[0] != 0);
}

// Something is different in the lobby.

void CEvent::CoopChange()
{
	static int	tips[2];
	int			i, map, icon, nb, lg;
	char		res[100], name[100];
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
	if (map != g_map && CoopGetMission() != 0)
	{
		g_map = map;
		SetGame(CoopGetGame());
		m_mission = CoopGetMission();
		m_bDrawMap = m_pDecor->Read(m_gamer, m_mission, FALSE);
		if (m_bDrawMap && m_mission == COOP_HUB) m_pDecor->CoopLookAtStart();
		if (m_bDrawMap) m_pDecor->DrawMap(TRUE, -1);

		g_save[0] = 0;
		if (bHost && m_mission == COOP_HUB)
		{
			if (!ReadDoors(m_gamer, GetGame(), g_doors)) memset(g_doors, 1, sizeof(g_doors)); // a new save
			for (i = 0, nb = 0; i < sizeof(g_doors); i++)
			{
				if (g_doors[i] == 0) nb++;
			}
			LoadString(TX_COOPSAVE, res, 100);
			strcpy(name, m_name);
			lg = strlen(name);
			while (lg > 2 && GetTextWidth(name) > 80) strcpy(name + --lg - 2, "..");
			sprintf(g_save, res, m_gamer, name, nb);
		}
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
	LobbyInternet();
	SetHide(WM_BUTTON18, !bHost || CoopGetMission() != COOP_HUB);
	CustomLobby();
	LivesLobby();
	CopyLobby();
	EnterLobby();
	SetHide(WM_PHASE_COOPSTART, !bHost);
	SetEnable(WM_PHASE_COOPSTART, CoopGetNbPlayer() > 1);
}

// Returns the next one that can be chosen, or 0: the hub, or a level with a goal. The areas only have doors, they
// come after the hub.

int CEvent::CoopFindLevel(int step)
{
	int		mission = CoopGetMission(), last = GetLastWorld(), found = 0;
	int		dir = (step < 0) ? -1 : 1;

	if (!CoopIsHost() || mission == 0) return 0;
	for (step = abs(step), mission += dir; mission >= COOP_HUB && mission <= last; mission += dir)
	{
		if (step > 0) step--;
		if (mission != COOP_HUB && !m_pDecor->CoopIsLevel(m_gamer, mission)) continue;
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
	char	res[100], text[100];
	POINT	pos;
	int		i, ping, lg;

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
		if (CoopGetMission() == COOP_HUB)
		{
			LoadString((CoopGetGame() == GAME_FIRST) ? TX_COOPFIRSTHUB : TX_COOPSECONDHUB, text, 100);
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(text) / 2, (g_save[0] != 0) ? 201 : 217), text, FONTWHITE);
			DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(g_save) / 2, 217), g_save, FONTGOLD);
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

	// The others only see what the host has chosen.
	if (!CoopIsHost())
	{
		static const int	lines[4] = { TX_COOPCHOOSES, TX_COOPWARPON, TX_COOPCHEATON, TX_COOPDOORS };

		pos.y = 246;
		for (i = 0; i < 4; i++)
		{
			if (i == 1 && !CoopGetOption(COOPOPTION_WARP)) continue;
			if (i == 2 && !CoopGetOption(COOPOPTION_CHEAT)) continue;
			if (i == 3 && (CoopGetDoorNeed() == 1 || CoopGetMission() != COOP_HUB)) continue;
			LoadString(lines[i], text, 100);
			if (i == 3)
			{
				strcpy(res, text);
				sprintf(text, res, GetDoorText());
			}
			pos.x = 479 - GetTextWidth(text, FONTLITTLE) / 2;
			DrawText(m_pPixmap, pos, text, FONTLITTLE);
			pos.y += DIMLITTLEY;
		}
	}

	LoadString(0x100, text, 100);
	DrawTextLeft(m_pPixmap, POINT(80, 301), text, FONTWHITE);
	pos = POINT(80, 323);
	for (i = 0; i < MAXCHAT; i++)
	{
		if (m_chatZone[i][0] != '\0') DrawText(m_pPixmap, pos, m_chatZone[i], FONTLITTLE);
		pos.y += DIMLITTLEY;
	}
	PutTextInputBox(POINT(221, 418));
	SetEnable(WM_BUTTON20, m_textInput[0] != '\0');
	CoopDrawKeys();
}

// Draws the keys for the level. Each text has two parts: the key, and what it does. With more than four
// players, there is no place next to them, and the keys are in two lines below everything.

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
	for (i = TX_COOPKEY_MOVE; i <= TX_COOPKEY_FULL; i++)
	{
		if (i == TX_COOPKEY_WARP && !CoopGetOption(COOPOPTION_WARP)) continue;
		LoadString(i, text, 100);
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
		if (i == TX_COOPKEY_HELP) pos = POINT(48, pos.y + DIMLITTLEY);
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
		if (mission != 0) CoopSetMission(CoopGetGame(), mission);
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
}

/////////////////////////////////////////////////////////////////////////////
// The levels that the host has made himself

void CEvent::CustomLobby()
{
	SetHide(WM_BUTTON22, TRUE);
}

void CEvent::CustomButton()
{
}

/////////////////////////////////////////////////////////////////////////////
// Lives

void CEvent::LivesLobby()
{
	SetHide(WM_BUTTON23, TRUE);
}

void CEvent::LivesButton()
{
}

/////////////////////////////////////////////////////////////////////////////
// The others are already in a level

void CEvent::EnterLobby()
{
	SetHide(WM_PHASE_COOPENTER, !CoopCanEnter());
}

/////////////////////////////////////////////////////////////////////////////
// Battles

// The player makes a new battle. m_textInput is its name.

BOOL CEvent::BattleCreate()
{
	int		game = GAME_SECOND, battle = GetSetting(SET_BATTLE);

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

	for (i = 0; i < MAXNETPLAYER; i++)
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

// The battle is over for this player, but the others don't always know it yet.

void CEvent::BattleEnd(BOOL bWin)
{
	CoopOut(bWin ? COOPOUT_WON : COOPOUT_LOST);
	CoopOut(COOPOUT_LEFT);
	FlushInput();
	ChangePhase(bWin ? WM_PHASE_WINMOVIEMULTI : WM_PHASE_LOSTMULTI);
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
}

BOOL CEvent::TalkKey(WPARAM wParam, LPARAM lParam)
{
	BOOL	bRepeat = (lParam & 0x40000000) != 0;

	if (m_phase != WM_PHASE_PLAY || !CoopIsPlaying()) return FALSE;

	if (!g_bTalk)
	{
		if (wParam != 'T' || bRepeat) return FALSE;
		if (GetCheatLetter() == 'T') return FALSE;
		m_rankCheat = -1;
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

	if (CoopGetMission() == COOP_HUB) CoopTakeSave();
	else if (!ReadDoors(m_gamer, CoopGetGame(), g_doors)) memset(g_doors, 1, sizeof(g_doors));
	return CoopGo(CoopGetMission(), TRUE);
}

// The game that begins at the hub goes on where the host is in his save (the one that is chosen on the
// screen of the players). After each level that they win, its doors are written: CoopNext.

void CEvent::CoopTakeSave()
{
	ReadInfo(m_gamer);
	ChooseGame(CoopGetGame());
	m_pDecor->GetDoors(g_doors);
	WriteInfo(m_gamer); // a new save has no file yet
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
	if (CoopIsHost()) CoopSetSpeed(min(speed, 4));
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
	if (m_pDecor->JoinLoad((const BYTE*)pState, size)) CoopEntered();
	else CoopLeave();
}

// Something has arrived from the others.

void CEvent::TreatCoop(CoopEvent* pEvent)
{
	char	res[100], text[200];
	const char*	pNext;
	int		mission;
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
		if (pEvent->player == CoopGetSelf() || pEvent->value == COOPOUT_WON) break; // see COOPEVENT_END for the winner
		LoadString((pEvent->value == COOPOUT_LEFT) ? 257 : 258, res, 100);
		sprintf(text, res, CoopGetName(pEvent->player));
		if (CoopIsPlaying()) m_pDecor->CoopTell((pEvent->value == COOPOUT_LEFT) ? 257 : 258, CoopGetName(pEvent->player));
		break;

	case COOPEVENT_LEVEL:
		if (!CoopIsPlaying()) return; // it is already over
		bGoesOn = (m_phase != WM_PHASE_COOP && m_phase != WM_PHASE_WIN && !CoopIsBattle()); // what is said and typed stays
		SetGame(CoopGetGame());
		m_bPrivate = FALSE;
		if (CoopIsBattle())
		{
			m_multi = CoopGetMission() - COOP_BATTLE;
			m_bMulti = TRUE;
			m_pDecor->SetMulti(TRUE);
			m_pDecor->SetTeam(CoopGetTeam(CoopGetSelf()));
		}
		else
		{
			m_mission = CoopGetMission();
			m_pDecor->SetDoors((BYTE*)CoopGetDoors());
			m_pDecor->CoopSetAllDoors(CoopGetAllDoors());
		}
		m_pSound->StopMusic(); // ChangePhase only does it if a level ends: the next one has its own music, or none
		m_phase = WM_PHASE_COOP; // not one of the menus of a level: it begins again
		if (!bGoesOn)
		{
			g_bTalk = FALSE;
			g_nbTalk = 0;
		}
		NoticeReset(!bGoesOn);
		ChangePhase(WM_PHASE_PLAY);
		if (m_phase == WM_PHASE_PLAY) CoopReady();
		else CoopLeave();
		return;

	case COOPEVENT_STATE:
		EnterState();
		return;

	case COOPEVENT_ENTER:
		return;

	case COOPEVENT_PREVIEW:
		CoopChange();
		return;

	case COOPEVENT_NEXT:
		if (CoopIsHub()) CoopNext(pEvent->value, pEvent->number);
		return;

	case COOPEVENT_END:
		if (CoopIsBattle())
		{
			// All are out of the level now, but perhaps they still look at the picture that comes after it.
			if (m_bMulti)
			{
				FlushInput();
				ChangePhase(WM_PHASE_MULTI);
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
			if (mission != 0) CoopSetMission(CoopGetGame(), mission);
		}
		FlushInput();
		ChangePhase((pEvent->value == COOPEND_ALL) ? WM_PHASE_WIN : WM_PHASE_COOP);
		if (pEvent->value == COOPEND_ALL)
		{
			LoadString(TX_COOPALL, text, 100);
		}
		else if (pEvent->value == COOPEND_WIN)
		{
			LoadString((pEvent->player == CoopGetSelf()) ? TX_COOPWINSELF : TX_COOPWIN, res, 100);
			sprintf(text, res, CoopGetName(pEvent->player));
		}
		else if (!CoopIsHost())
		{
			LoadString(TX_COOPSTOP, text, 100);
		}
		break;

	case COOPEVENT_LOST:
		CoopKeepCheats(FALSE);
		NetEnumSessions();
		m_pNetwork->SetError((pEvent->value == LINKEND_NONE) ? LINKEND_LOST : pEvent->value);
		ChangePhase(WM_PHASE_SESSION);
		return;
	}

	CoopPushChat(text);
}
