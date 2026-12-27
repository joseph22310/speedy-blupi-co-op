// Network.h

#ifndef NETWORK_H
#define NETWORK_H

#include <windows.h>
#include "def.h"
#include "link.h"
#include "router.h"
#include "outside.h"

/////////////////////////////////////////////////////////////////////////////

// Not like the original: it uses DirectPlay, which is not a part of Windows any more. Here, CNetwork is
// for the menus, and the connection itself is in link.h. There are two kinds of games: the levels for one
// player with several of them, and the battles of the original. What happens in them is in coop.h.

typedef DWORD DPID;		// original: from DirectPlay. The number of the computer (see link.h) + 1

enum
{
	NETKIND_COOP,
	NETKIND_BATTLE,
	NETKIND_MAX
};

enum // CNetwork::JoinStep
{
	NETJOIN_NONE,
	NETJOIN_WAIT,
	NETJOIN_READY,		// see GetKind for the kind of game
	NETJOIN_ERROR		// see GetError
};

typedef struct
{
	char  bIsPresent;
	char  ready;
	char  unk_2;
	char  unk_3;
	DPID  dpid;
	short team;
	char  name[22];
}
NetPlayer;

class CNetwork
{
public:
	CNetwork();
	~CNetwork();

	BOOL EnumSessions();
	int GetNbSessions();
	char* GetSessionName(int index);
	BOOL IsSessionRunning(int index);	// not in the original: are they in a level at the moment?
	int GetSessionKind(int index);		// not in the original
	BOOL JoinSession(int index, char* pPlayerName);
	void FreeSessionList();
	BOOL CreateSession(char* pSessionName, char* pPlayerName);
	BOOL Close();
	BOOL IsHost();

	// not in the original
	void Update();
	BOOL IsOpen();
	CLink* GetLink();
	int GetKind();
	void SetKind(int kind);
	void UpdateInfo(int nbPlayer, BOOL bRunning);
	void SetInternet(BOOL bOpen);
	int GetInternet(char* pCode);
	BOOL GetInternetAddress(char* pText);
	BOOL JoinAddress(const char* pAddress);
	int JoinStep();
	BOOL IsJoining();
	int GetError();
	void SetError(int error);

	NetPlayer		m_players[LINK_MAXPEER];	// of a battle, for the lobby: see CEvent::BattleChange
	DPID			m_dpid;

protected:
	int GetSession(int index);
	int GetInternetState(DWORD* pAddress, int* pPort);

	CLink			m_link;
	CRouter			m_router;		// lets the others in, if they are not in the same network
	COutside		m_outside;		// finds out whether they really get in
	int				m_kind;
	BOOL			m_bJoin;		// waits for the host
	int				m_error;		// a LINKEND
	char			m_name[41];		// of the game
};

// For the first message of a host.

extern BOOL NetSendWelcome(CLink* pLink, int peer, int kind);

// The UDP port of the games that are made on this computer. The player can choose another one, for example
// if his VPN only lets the others in at a certain port.

extern int NetGetPort();

#endif
