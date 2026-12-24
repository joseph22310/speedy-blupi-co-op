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
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "text.h"

// Not in the original: the screens for several players in the levels for one player, see coop.h.

static BOOL		g_bProgress = FALSE;	// the doors and lives in memory are not those of the player
static BOOL		g_bNewGame = FALSE;		// the lobby appears for the first time
static BOOL		g_bColor = FALSE;		// the player has asked for another color
static int		g_map = 0;				// the level that the lobby shows
static char		g_address[41] = "";		// the last one that was typed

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
	while (CoopGetEvent(&event)) TreatCoop(&event);
	m_pNetwork->Update(); // what is new goes out at once

	bStep = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// List of the games

// The games come and go in the list while the player looks at it.

void CEvent::SessionStep()
{
	int		i, step = m_pNetwork->JoinStep();
	BOOL	bWait = (step == NETJOIN_WAIT);

	if (step == NETJOIN_READY)
	{
		m_pNetwork->FreeSessionList();
		if (m_pNetwork->GetKind() == NETKIND_BATTLE)
		{
			ChangePhase(WM_PHASE_MULTI);
			return;
		}
		if (CoopJoin(m_pNetwork->GetLink(), m_name, max(GetSetting(SET_COOPCOLOR), 0), HasFirstGame()))
		{
			g_bNewGame = TRUE;
			ChangePhase(WM_PHASE_COOP);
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
	SetEnable(WM_PHASE_DOADDRESS, m_textInput[0] != '\0');
}

BOOL CEvent::AddressJoin()
{
	if (m_textInput[0] == '\0') return FALSE;
	strncpy(g_address, m_textInput, sizeof(g_address) - 1);
	m_pNetwork->JoinAddress(g_address);
	return ChangePhase(WM_PHASE_SESSION); // it shows how it goes on
}

/////////////////////////////////////////////////////////////////////////////
// Lobby

// The player makes a new game.

BOOL CEvent::CoopCreate()
{
	int		color = GetSetting(SET_COOPCOLOR);

	if (color == NOSETTING) color = max(GetSetting(SET_BLUPICOLOR), 0);

	if (!m_pNetwork->CreateSession(m_name, m_name)) return ChangePhase(WM_PHASE_SESSION); // it shows why

	m_pNetwork->FreeSessionList();
	CoopHost(m_pNetwork->GetLink(), m_name, color, HasFirstGame());
	CoopSetMission(GAME_SECOND, 10);
	CoopSetOption(COOPOPTION_WARP, GetSetting(SET_COOPWARP) == 1);
	CoopSetOption(COOPOPTION_CHEAT, GetSetting(SET_COOPCHEAT) == 1);
	g_bNewGame = TRUE;
	return ChangePhase(WM_PHASE_COOP);
}

// The cheats that stay on for longer than a level are only for the player's own games: all begin a game with
// the others without them, and find them again afterwards.

void CEvent::CoopKeepCheats(BOOL bBegin)
{
	static BOOL	keep[7], bKeep = FALSE;

	if (bBegin == bKeep) return;
	bKeep = bBegin;
	if (bBegin)
	{
		keep[0] = m_bAllMissions;
		keep[1] = m_bBuildOfficialMissions;
		keep[2] = m_pDecor->GetSuperBlupi();
		keep[3] = m_pDecor->GetDrawSecret();
		keep[4] = m_pDecor->GetNetPacked();
		keep[5] = m_pDecor->GetNetMovePredict();
		keep[6] = m_pDecor->GetNetDebug();
	}
	m_bAllMissions = bBegin ? FALSE : keep[0];
	m_bBuildOfficialMissions = bBegin ? FALSE : keep[1];
	m_pDecor->SetAllMissions(m_bAllMissions);
	m_pDecor->SetBuildOfficialMissions(m_bBuildOfficialMissions);
	m_pDecor->SetSuperBlupi(bBegin ? FALSE : keep[2]);
	m_pDecor->SetDrawSecret(bBegin ? FALSE : keep[3]);
	if (!bBegin)
	{
		m_pDecor->SetNetPacked(keep[4]);
		m_pDecor->SetNetMovePredict(keep[5]);
		m_pDecor->SetNetDebug(keep[6]);
	}
}

// Adds a message to the chat. A long one gets several lines, if possible where there is a space.

#define CHATWIDTH	312

void CEvent::CoopPushChat(const char* pText)
{
	char	line[100];
	int		len, space;

	while (*pText != 0)
	{
		for (len = 0, space = 0; pText[len] != 0 && len < sizeof(line) - 1; len++)
		{
			line[len] = pText[len];
			line[len + 1] = 0;
			if (len > 0 && GetTextWidth(line, FONTLITTLE) > CHATWIDTH) break;
			if (pText[len] == ' ') space = len;
		}
		if (pText[len] != 0 && space > len / 2) len = space;
		line[len] = 0;
		ChatPush(line);
		pText += len;
		while (*pText == ' ') pText++;
	}
}

// The lobby appears: at the beginning of a game, or after a level.

void CEvent::CoopInit()
{
	char	(*pList)[32], text[100], res[100];
	int		nb;

	if (g_bNewGame)
	{
		g_bNewGame = FALSE;
		g_bColor = FALSE;
		CoopKeepCheats(TRUE);
		ChatFlush();
		if (CoopIsHost())
		{
			pList = (char(*)[32])malloc(4 * 32);
			nb = (pList == NULL) ? 0 : m_pNetwork->GetLink()->GetAddresses(pList, 4);
			if (nb > 0)
			{
				LoadString(TX_COOPADDRESS, res, 100);
				sprintf(text, res, pList[0]);
				ChatPush(text);
			}
			free(pList);
		}
	}
	CoopSetProgress(TRUE);
	m_bPrivate = FALSE;
	m_pDecor->SetBuildOfficialMissions(FALSE);

	m_textInput[0] = 0;
	m_textHiliStart = m_textHiliEnd = 0;
	m_textCursorIndex = 0;
	g_map = 0;
	CoopChange();
}

// Something is different in the lobby.

void CEvent::CoopChange()
{
	static int	tips[2];
	int			i, map, icon;
	BOOL		bHost = CoopIsHost();

	if (g_bColor)
	{
		g_bColor = FALSE;
		SetSetting(SET_COOPCOLOR, CoopGetOwnColor());
	}
	if (bHost) m_pNetwork->UpdateInfo(CoopGetNbPlayer(), !CoopIsPlaying());
	if (m_phase != WM_PHASE_COOP) return;

	map = CoopGetMission() + CoopGetGame() * 1000;
	if (map != g_map && CoopGetMission() != 0)
	{
		g_map = map;
		SetGame(CoopGetGame());
		m_mission = CoopGetMission();
		m_bDrawMap = m_pDecor->Read(m_gamer, m_mission, FALSE);
		if (m_bDrawMap) m_pDecor->DrawMap(TRUE, -1);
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
	SetHide(WM_PHASE_COOPSTART, !bHost);
	SetEnable(WM_PHASE_COOPSTART, CoopGetNbPlayer() > 1);
}

// Returns the next level that can be played together, or 0: those that only have doors to other levels
// are not useful as long as each level is chosen here.

int CEvent::CoopFindLevel(int step)
{
	int		mission = CoopGetMission(), last = GetLastWorld();

	if (!CoopIsHost() || mission == 0) return 0;
	do
	{
		mission += (step < 0) ? -1 : 1;
		if (mission < 2 || mission > last) return 0;
		if (step < 0) step++;
		else if (step > 0) step--;
	}
	while (step != 0 || !m_pDecor->CoopIsLevel(m_gamer, mission));
	return mission;
}

void CEvent::CoopDrawLobby()
{
	char	res[100], text[100];
	POINT	pos;
	int		i, ping, lg;

	LoadString(TX_COOPTITLE, text, 100);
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
		LoadString((CoopGetGame() == GAME_FIRST) ? TX_COOPFIRST : TX_COOPSECOND, res, 100);
		sprintf(text, res, CoopGetMission());
		DrawTextLeft(m_pPixmap, POINT(479 - GetTextWidth(text) / 2, 217), text, FONTWHITE);
	}

	// The others only see what the host has chosen.
	if (!CoopIsHost())
	{
		static const int	lines[3] = { TX_COOPCHOOSES, TX_COOPWARPON, TX_COOPCHEATON };

		pos.y = 252;
		for (i = 0; i < 3; i++)
		{
			if (i == 1 && !CoopGetOption(COOPOPTION_WARP)) continue;
			if (i == 2 && !CoopGetOption(COOPOPTION_CHEAT)) continue;
			LoadString(lines[i], text, 100);
			pos.x = 479 - GetTextWidth(text, FONTLITTLE) / 2;
			DrawText(m_pPixmap, pos, text, FONTLITTLE);
			pos.y += DIMLITTLEY + 2;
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
	int		mission, step, option, setting;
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
			CoopSetMission((CoopGetGame() == GAME_FIRST) ? GAME_SECOND : GAME_FIRST, 10);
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
	if (message == WM_BUTTON16 || message == WM_BUTTON17)
	{
		option = (message == WM_BUTTON16) ? COOPOPTION_WARP : COOPOPTION_CHEAT;
		setting = (message == WM_BUTTON16) ? SET_COOPWARP : SET_COOPCHEAT;
		bOn = !CoopGetOption(option);
		SetSetting(setting, bOn);
		CoopSetOption(option, bOn);
	}
	if (message == WM_BUTTON20)
	{
		CoopSendChat();
	}
}

/////////////////////////////////////////////////////////////////////////////
// Level

// The host has pressed the button to begin.

BOOL CEvent::CoopBegin()
{
	BYTE	doors[200];
	BYTE*	pLevel;
	int		size;
	BOOL	bOriginal, bOK = FALSE;

	if (!CoopIsHost() || CoopGetNbPlayer() < 2) return FALSE;

	SetGame(CoopGetGame());
	pLevel = m_pDecor->CoopReadLevel(m_gamer, CoopGetMission(), &size, &bOriginal);
	if (pLevel == NULL) return FALSE;

	m_pDecor->GetDoors(doors);
	if (CoopCheckLevel(pLevel, size)) bOK = CoopStart(pLevel, size, bOriginal, doors);
	free(pLevel);
	return bOK; // COOPEVENT_LEVEL comes next, for the host like for the others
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

// Something has arrived from the others.

void CEvent::TreatCoop(CoopEvent* pEvent)
{
	char	res[100], text[200];
	int		mission;

	text[0] = 0;
	switch (pEvent->event)
	{
	case COOPEVENT_LOBBY:
		CoopChange();
		break;

	case COOPEVENT_CHAT:
		sprintf(text, "<%s> %s", CoopGetName(pEvent->player), pEvent->text);
		text[99] = 0;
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

	case COOPEVENT_LEVEL:
		if (!CoopIsPlaying()) return; // it is already over
		SetGame(CoopGetGame());
		m_bPrivate = FALSE;
		m_mission = CoopGetMission();
		m_pDecor->SetDoors((BYTE*)CoopGetDoors());
		m_phase = WM_PHASE_COOP; // not one of the menus of a level: it begins again
		ChangePhase(WM_PHASE_PLAY);
		if (m_phase == WM_PHASE_PLAY) CoopReady();
		else CoopLeave();
		return;

	case COOPEVENT_END:
		if (pEvent->value == COOPEND_WIN && CoopIsHost())
		{
			// Usually, they want to play the next one now.
			mission = CoopFindLevel(1);
			if (mission != 0) CoopSetMission(CoopGetGame(), mission);
		}
		FlushInput();
		ChangePhase(WM_PHASE_COOP);
		if (pEvent->value == COOPEND_WIN)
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
