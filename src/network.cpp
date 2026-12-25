// Network.cpp
//

#include <stdio.h>
#include <windows.h>
#include "misc.h"
#include "network.h"
#include "def.h"
#include "resource.h"
#include "settings.h"

// What a host tells about its game to those who search one.

typedef struct
{
	BYTE	kind;
	BYTE	nbPlayer;
	BYTE	maxPlayer;
	BYTE	bRunning;		// are they in a level?
	char	name[41];
}
GameInfo;

// The first message of a host to a new computer: the kind of its game.

#define WELCOME		0xEE

BOOL NetSendWelcome(CLink* pLink, int peer, int kind)
{
	BYTE	data[2] = { WELCOME, (BYTE)kind };

	return pLink->Send(peer, data, sizeof(data), TRUE);
}

int NetGetPort()
{
	int		port = GetSetting(SET_HOSTPORT);

	return (port < 1 || port > 0xFFFF) ? LINK_PORT : port;
}

CNetwork::CNetwork()
{
	m_dpid = 0;
	m_kind = NETKIND_COOP;
	m_bJoin = FALSE;
	m_error = LINKEND_NONE;
	m_name[0] = 0;
	ZeroMemory(m_players, sizeof(m_players));
}

CNetwork::~CNetwork()
{
}

// The connections of the original are the two kinds of games here.

BOOL CNetwork::EnumProviders()
{
	return TRUE;
}

int CNetwork::GetNbProviders()
{
	return NETKIND_MAX;
}

char* CNetwork::GetProviderName(int index)
{
	static char		text[100];

	if (index < 0 || index >= NETKIND_MAX) return NULL;
	LoadString((index == NETKIND_COOP) ? TX_NETCOOP : TX_NETBATTLE, text, 100);
	return text;
}

BOOL CNetwork::CreateProvider(int index)
{
	if (index < 0 || index >= NETKIND_MAX) return FALSE;
	m_kind = index;
	m_error = LINKEND_NONE;
	return TRUE;
}

void CNetwork::FreeProviderList()
{
}

// Begins to search. The list of the games changes by itself from now on.

BOOL CNetwork::EnumSessions()
{
	m_link.SearchStart(LINK_PORT);
	return TRUE;
}

// Returns the place in the list of the search of a game of the chosen kind. With -1, how many there are.

int CNetwork::GetSession(int index)
{
	LinkFound	found;
	int			i, nb = 0;

	for (i = 0; i < m_link.GetNbFound(); i++)
	{
		if (!m_link.GetFound(i, &found) || found.infoSize != sizeof(GameInfo)) continue;
		if (((GameInfo*)found.info)->kind != m_kind) continue;
		if (nb == index) return i;
		nb++;
	}
	return (index == -1) ? nb : -1;
}

int CNetwork::GetNbSessions()
{
	return GetSession(-1);
}

char* CNetwork::GetSessionName(int index)
{
	static char		text[100];
	LinkFound		found;
	GameInfo		info;

	text[0] = 0;
	index = (index < 0) ? -1 : GetSession(index);
	if (index < 0 || !m_link.GetFound(index, &found)) return text;

	memcpy(&info, found.info, sizeof(info));
	info.name[sizeof(info.name) - 1] = 0;
	sprintf(text, "%s  (%d/%d)", info.name, info.nbPlayer, info.maxPlayer);
	return text;
}

BOOL CNetwork::IsSessionRunning(int index)
{
	LinkFound	found;

	index = (index < 0) ? -1 : GetSession(index);
	return index >= 0 && m_link.GetFound(index, &found) && ((GameInfo*)found.info)->bRunning != 0;
}

// Joining takes some time: see JoinStep.

BOOL CNetwork::JoinSession(int index, char* pPlayerName)
{
	LinkFound	found;

	index = (index < 0) ? -1 : GetSession(index);
	if (index < 0 || !m_link.GetFound(index, &found)) return FALSE;
	return JoinAddress(found.address);
}

BOOL CNetwork::JoinAddress(const char* pAddress)
{
	Close();
	m_error = LINKEND_NONE;
	if (!m_link.Join(pAddress))
	{
		m_error = m_link.GetEnd();
		return FALSE;
	}
	m_bJoin = TRUE;
	return TRUE;
}

int CNetwork::JoinStep()
{
	BYTE	data[2];
	int		event, peer, size;

	if (!m_bJoin) return (m_error != LINKEND_NONE) ? NETJOIN_ERROR : NETJOIN_NONE;

	// The message with the kind of game is the first one. The others stay where they are.
	while (m_bJoin)
	{
		size = sizeof(data);
		event = m_link.Receive(&peer, data, &size);
		if (event == LINKEVENT_NONE) break;
		if (event != LINKEVENT_SURE) continue;
		m_bJoin = FALSE;
		if (size != sizeof(data) || data[0] != WELCOME || data[1] >= NETKIND_MAX)
		{
			m_link.Close();
			m_error = LINKEND_VERSION;
			return NETJOIN_ERROR;
		}
		m_kind = data[1];
		m_dpid = m_link.GetSelf() + 1;
		return NETJOIN_READY;
	}
	if (m_link.GetState() == LINK_OFF)
	{
		m_bJoin = FALSE;
		m_error = m_link.GetEnd();
		if (m_error == LINKEND_NONE) m_error = LINKEND_NOANSWER;
		return NETJOIN_ERROR;
	}
	return NETJOIN_WAIT;
}

BOOL CNetwork::IsJoining()
{
	return m_bJoin;
}

int CNetwork::GetError()
{
	return m_error;
}

void CNetwork::SetError(int error)
{
	m_error = error;
}

void CNetwork::FreeSessionList()
{
	m_link.SearchStop();
}

BOOL CNetwork::CreateSession(char* pSessionName, char* pPlayerName)
{
	Close();
	m_error = LINKEND_NONE;
	if (!m_link.Host(NetGetPort(), LINK_MAXPEER, FALSE, LINK_PORT))
	{
		m_error = m_link.GetEnd();
		if (m_error == LINKEND_NONE) m_error = LINKEND_SOCKET;
		return FALSE;
	}
	strncpy(m_name, pSessionName, sizeof(m_name) - 1);
	m_name[sizeof(m_name) - 1] = 0;
	m_dpid = 1;
	UpdateInfo(1, FALSE);
	return TRUE;
}

// For the host: what the others see in their list.

void CNetwork::UpdateInfo(int nbPlayer, BOOL bRunning)
{
	GameInfo	info;

	ZeroMemory(&info, sizeof(info));
	info.kind = m_kind;
	info.nbPlayer = nbPlayer;
	info.maxPlayer = LINK_MAXPEER;
	info.bRunning = bRunning != FALSE;
	strcpy(info.name, m_name);
	m_link.SetInfo(&info, sizeof(info));
}

// For the host: shall players from the internet be able to come in? The router needs a moment for it.

void CNetwork::SetInternet(BOOL bOpen)
{
	if (bOpen && IsHost()) m_router.Open(NetGetPort());
	else m_router.Close();
}

// Returns a ROUTER, and the code of this game for the others (room for 15 letters), empty if it's not known.

int CNetwork::GetInternet(char* pCode)
{
	DWORD	address;
	int		state, port;

	state = m_router.GetState(&address, &port);
	pCode[0] = 0;
	if (address != 0 && state != ROUTER_SHARED) LinkWriteCode(pCode, address, port);
	return state;
}

// The same as "address:port" (room for 21 letters), empty if it's not known. This is only for the host himself.

BOOL CNetwork::GetInternetAddress(char* pText)
{
	DWORD	address;
	BYTE	part[4];
	int		state, port;

	state = m_router.GetState(&address, &port);
	pText[0] = 0;
	if (address == 0 || state == ROUTER_SHARED) return FALSE;
	memcpy(part, &address, 4);
	sprintf(pText, "%d.%d.%d.%d:%d", part[0], part[1], part[2], part[3], port);
	return TRUE;
}

BOOL CNetwork::Close()
{
	m_link.Close();
	m_bJoin = FALSE;
	return TRUE;
}

BOOL CNetwork::IsHost()
{
	return m_link.GetState() == LINK_HOSTING;
}

// Must be called all the time: this is where the messages go out and come in.

void CNetwork::Update()
{
	m_link.Update();
	if (!IsHost()) m_router.Close(); // whatever has ended the game
}

// Is there a connection, or is one being made?

BOOL CNetwork::IsOpen()
{
	return m_link.GetState() != LINK_OFF;
}

CLink* CNetwork::GetLink()
{
	return &m_link;
}

int CNetwork::GetKind()
{
	return m_kind;
}
