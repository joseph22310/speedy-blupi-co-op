// Network.cpp
//

#include <stdio.h>
#include <windows.h>
#include "misc.h"
#include "network.h"
#include "def.h"
#include "resource.h"

// What a host tells about its game to those who search one.

typedef struct
{
	BYTE	kind;
	BYTE	nbPlayer;
	BYTE	maxPlayer;
	char	name[41];
}
GameInfo;

// The first message of a host to a new computer: the kind of its game.

#define WELCOME		0xEE

// A message of a battle begins with the number of its computer, and with this bit if it is from the battle
// itself and not from its lobby. The places of the others can arrive before the message that the battle
// begins, and the numbers of the messages are not different.

#define BUFPLAYING	0x80

BOOL NetSendWelcome(CLink* pLink, int peer, int kind)
{
	BYTE	data[2] = { WELCOME, (BYTE)kind };

	return pLink->Send(peer, data, sizeof(data), TRUE);
}

CNetwork::CNetwork()
{
	m_dpid = 0;
	m_kind = NETKIND_COOP;
	m_bBattle = FALSE;
	m_bPlaying = FALSE;
	m_bJoin = FALSE;
	m_error = LINKEND_NONE;
	m_name[0] = 0;
	m_lost = 0;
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
		m_bBattle = (m_kind == NETKIND_BATTLE);
		m_bPlaying = FALSE;
		m_lost = 0;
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
	if (!m_link.Host(LINK_PORT, (m_kind == NETKIND_BATTLE) ? MAXNETPLAYER : LINK_MAXPEER))
	{
		m_error = m_link.GetEnd();
		if (m_error == LINKEND_NONE) m_error = LINKEND_SOCKET;
		return FALSE;
	}
	strncpy(m_name, pSessionName, sizeof(m_name) - 1);
	m_name[sizeof(m_name) - 1] = 0;
	m_dpid = 1;
	m_bBattle = (m_kind == NETKIND_BATTLE);
	m_bPlaying = FALSE;
	m_lost = 0;
	UpdateInfo(1, TRUE);
	return TRUE;
}

// For the host: what the others see in their list.

void CNetwork::UpdateInfo(int nbPlayer, BOOL bOpen)
{
	GameInfo	info;

	ZeroMemory(&info, sizeof(info));
	info.kind = m_kind;
	info.nbPlayer = nbPlayer;
	info.maxPlayer = (m_kind == NETKIND_BATTLE) ? MAXNETPLAYER : LINK_MAXPEER;
	strcpy(info.name, m_name);
	m_link.SetInfo(&info, sizeof(info));
	m_link.SetOpen(bOpen);
}

// For the host: shall players from the internet be able to come in? The router needs a moment for it.

void CNetwork::SetInternet(BOOL bOpen)
{
	if (bOpen && IsHost()) m_router.Open(LINK_PORT);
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

// Sends a message of a battle to all the others. Those of the players go to the host, who gives them
// to the others.

BOOL CNetwork::Send(LPVOID lpData, DWORD dwDataSize, DWORD dwFlags)
{
	if (!m_bBattle || dwDataSize >= sizeof(m_buffer)) return FALSE;

	m_buffer[0] = (BYTE)(m_dpid - 1) | (m_bPlaying ? BUFPLAYING : 0);
	memcpy(m_buffer + 1, lpData, dwDataSize);
	return m_link.Send(-1, m_buffer, dwDataSize + 1, dwFlags != 0);
}

BOOL CNetwork::Receive(LPVOID pDest, DWORD dwDataSize, LPDWORD lpdwPlayer)
{
	int		event, peer, size, i;
	DPID	from = 0;

	*lpdwPlayer = -1;
	if (!m_bBattle) return FALSE;

	// A computer that is gone without a word: this is the message that it should have sent.
	for (i = 0; i < LINK_MAXPEER && from == 0; i++)
	{
		if (!(m_lost & (1 << i))) continue;
		m_lost &= ~(1 << i);
		from = i + 1;
		ZeroMemory(pDest, dwDataSize);
		if (m_bPlaying)
		{
			((char*)pDest)[0] = 4;
			((char*)pDest)[1] = PK_ABANDON;
		}
		else if (i == 0)
		{
			((char*)pDest)[0] = 2;
			((char*)pDest)[1] = MESS_CLOSE;
		}
		else
		{
			((char*)pDest)[0] = 12;
			((char*)pDest)[1] = MESS_LEAVE;
			*(DPID*)&((char*)pDest)[4] = from;
		}
	}

	while (from == 0)
	{
		size = sizeof(m_buffer);
		event = m_link.Receive(&peer, m_buffer, &size);
		if (event == LINKEVENT_NONE) return FALSE;
		if (event == LINKEVENT_JOIN && IsHost()) NetSendWelcome(&m_link, peer, NETKIND_BATTLE);
		if (event == LINKEVENT_LEAVE)
		{
			// Without the host, nobody is left.
			for (i = 0; i < MAXNETPLAYER; i++)
			{
				if (peer != 0) break;
				if (m_players[i].bIsPresent && m_players[i].dpid != m_dpid && m_bPlaying) m_lost |= 1 << ((m_players[i].dpid - 1) & 7);
			}
			m_lost |= 1 << (peer & 7);
			return Receive(pDest, dwDataSize, lpdwPlayer);
		}
		if (event != LINKEVENT_SURE && event != LINKEVENT_FAST) continue;
		if (size < 3) continue;
		if (!m_bPlaying && !(m_buffer[0] & BUFPLAYING))
		{
			// In the lobby, some things can only be said by the host, and others only by each player about himself.
			int		type = m_buffer[2], sender = IsHost() ? peer : m_buffer[0];

			if ((type == MESS_CLOSE || type == MESS_LOBBY || type == MESS_START) && sender != 0) continue;
			if (type == MESS_JOIN || type == MESS_LEAVE || type == MESS_TEAM || type == MESS_READY)
			{
				if (size < 9) continue;
				*(DPID*)&m_buffer[5] = sender + 1;
				if (type == MESS_LEAVE && sender != 0 && size > 9) m_buffer[9] = 0;
			}
		}
		if (IsHost())
		{
			m_buffer[0] = (BYTE)peer | (m_buffer[0] & BUFPLAYING);
			for (i = 1; i < LINK_MAXPEER; i++)
			{
				if (i != peer && m_link.IsPeer(i)) m_link.Send(i, m_buffer, size, event == LINKEVENT_SURE);
			}
		}
		if (((m_buffer[0] & BUFPLAYING) != 0) != (m_bPlaying != FALSE)) continue;
		from = (m_buffer[0] & ~BUFPLAYING) + 1;
		ZeroMemory(pDest, dwDataSize);
		memcpy(pDest, m_buffer + 1, min((DWORD)size - 1, dwDataSize));
	}

	for (i = 0; i < MAXNETPLAYER; i++)
	{
		if (m_players[i].bIsPresent && from == m_players[i].dpid)  // original: 0x4280ce
		{
			*lpdwPlayer = i;
			break;
		}
	}
	return TRUE;
}

BOOL CNetwork::Close()
{
	m_link.Close();
	m_bBattle = FALSE;
	m_bPlaying = FALSE;
	m_bJoin = FALSE;
	m_lost = 0;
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

// Has the battle begun? The messages are not the same then.

void CNetwork::SetPlaying(BOOL bPlaying)
{
	m_bPlaying = bPlaying;
	if (IsHost()) m_link.SetOpen(!bPlaying);
}
