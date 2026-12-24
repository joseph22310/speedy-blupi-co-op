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
#include "view.h"

// Not in the original: the screens for several players in the levels for one player, see coop.h.

static BOOL		g_bProgress = FALSE;	// the doors and lives in memory are not those of the player
static BOOL		g_bNewGame = FALSE;		// the lobby appears for the first time
static BOOL		g_bColor = FALSE;		// the player has asked for another color
static int		g_map = 0;				// the level that the lobby shows
static BYTE		g_doors[200];			// host: the doors in his save, for the game that they play
static char		g_save[150] = "";		// host: what the lobby tells about it
static char		g_address[41] = "";		// the last one that was typed
static BOOL		g_bTalk = FALSE;		// he is typing a message in a level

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

	if (step == NETJOIN_READY)
	{
		m_pNetwork->FreeSessionList();
		if (m_pNetwork->GetKind() == NETKIND_BATTLE)
		{
			ChangePhase(WM_PHASE_MULTI);
			return;
		}
		if (CoopJoin(m_pNetwork->GetLink(), GetNetName(), max(GetSetting(SET_COOPCOLOR), 0), HasFirstGame()))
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

	if (!m_pNetwork->CreateSession(GetNetName(), GetNetName())) return ChangePhase(WM_PHASE_SESSION); // it shows why

	m_pNetwork->FreeSessionList();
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

// The cheat that opens all doors. With others, one of them can have used it for everybody.

BOOL CEvent::HasAllMissions()
{
	return CoopIsOn() ? m_pDecor->CoopGetAllDoors() : m_bAllMissions;
}

// Takes the next line of a long message, if possible until a space. Returns what remains.

static const char* GetLine(const char* pText, char* pLine, int width, int font)
{
	int		len, space;

	for (len = 0, space = 0; pText[len] != 0 && len < 99; len++)
	{
		pLine[len] = pText[len];
		pLine[len + 1] = 0;
		if (len > 0 && GetTextWidth(pLine, font) > width) break;
		if (pText[len] == ' ') space = len;
	}
	if (pText[len] != 0 && space > len / 2) len = space;
	pLine[len] = 0;
	pText += len;
	while (*pText == ' ') pText++;
	return pText;
}

// Adds a message to the chat.

#define CHATWIDTH	312

void CEvent::CoopPushChat(const char* pText)
{
	char	line[100];

	while (*pText != 0)
	{
		pText = GetLine(pText, line, CHATWIDTH, FONTLITTLE);
		ChatPush(line);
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

	if (!g_bTalk) // what he was typing in the level is not lost
	{
		m_textInput[0] = 0;
		m_textHiliStart = m_textHiliEnd = 0;
		m_textCursorIndex = 0;
	}
	g_bTalk = FALSE;
	g_map = 0;
	CoopChange();
}

// Something is different in the lobby.

void CEvent::CoopChange()
{
	static int	tips[2];
	int			i, map, icon, nb, lg;
	char		res[100], name[100];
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
	SetHide(WM_BUTTON18, !bHost || CoopGetMission() != COOP_HUB);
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
	if (message == WM_BUTTON20)
	{
		CoopSendChat();
	}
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
	return CoopGo(CoopGetMission());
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

// Sends a level to everybody. COOPEVENT_LEVEL comes next, for the host like for the others.

BOOL CEvent::CoopGo(int mission)
{
	BYTE*	pLevel;
	int		size;
	BOOL	bOriginal, bOK = FALSE;

	SetGame(CoopGetGame());
	pLevel = m_pDecor->CoopReadLevel(m_gamer, mission, &size, &bOriginal);
	if (pLevel == NULL) return FALSE;

	if (CoopCheckLevel(pLevel, size)) bOK = CoopStart(mission, pLevel, size, bOriginal, g_doors, m_pDecor->CoopGetAllDoors());
	free(pLevel);
	return bOK;
}

// A player has left the level (COOPWAY): opens the doors in the save of the host, like CDecor::BlupiStep with one
// player, and goes on with the next level.

void CEvent::CoopNext(int way, int number)
{
	int		mission = CoopGetMission(), world = mission / 10, next;

	if (way == COOPWAY_DOOR)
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

	if (CoopGo(next)) return;
	TalkTell(TX_COOPNOLEVEL);
	if (!CoopGo(mission)) CoopStop();
}

// The host has pressed the button to leave the level: everybody goes back to the area, or from there to the hub.

void CEvent::CoopBack()
{
	int		mission = CoopGetMission();

	if (mission == GetLastWorld() || mission % 10 == 0 || !CoopGo(mission / 10 * 10))
	{
		if (!CoopGo(COOP_HUB)) CoopStop();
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
		sprintf(text, "<%s> %s", CoopGetName(pEvent->player), pEvent->text);
		text[99] = 0;
		for (pNext = text; *pNext != 0; )
		{
			pNext = GetLine(pNext, res, TALKWIDTH, FONTWHITE);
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

	case COOPEVENT_LEVEL:
		if (!CoopIsPlaying()) return; // it is already over
		bGoesOn = (m_phase != WM_PHASE_COOP && m_phase != WM_PHASE_WIN); // what is said and typed stays
		SetGame(CoopGetGame());
		m_bPrivate = FALSE;
		m_mission = CoopGetMission();
		m_pDecor->SetDoors((BYTE*)CoopGetDoors());
		m_pDecor->CoopSetAllDoors(CoopGetAllDoors());
		m_pSound->StopMusic(); // ChangePhase only does it if a level ends: the next one has its own music, or none
		m_phase = WM_PHASE_COOP; // not one of the menus of a level: it begins again
		if (!bGoesOn)
		{
			g_bTalk = FALSE;
			g_nbTalk = 0;
		}
		ChangePhase(WM_PHASE_PLAY);
		if (m_phase == WM_PHASE_PLAY) CoopReady();
		else CoopLeave();
		return;

	case COOPEVENT_NEXT:
		if (CoopIsHub()) CoopNext(pEvent->value, pEvent->number);
		return;

	case COOPEVENT_END:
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
