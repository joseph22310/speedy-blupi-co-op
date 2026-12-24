// Network.h

#ifndef NETWORK_H
#define NETWORK_H

#include <windows.h>
#include "def.h"
#include "link.h"
#include "router.h"

/////////////////////////////////////////////////////////////////////////////

// Not like the original: it uses DirectPlay, which is not a part of Windows any more. Here, CNetwork is
// for the menus and the battles, and the connection itself is in link.h. There are two kinds of games:
// the levels for one player with several of them (see coop.h), and the battles of the original.

typedef DWORD DPID;		// original: from DirectPlay. The number of the computer (see link.h) + 1

#define DPSEND_GUARANTEED	1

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

	BOOL EnumProviders();
	int GetNbProviders();
	char* GetProviderName(int index);
	BOOL CreateProvider(int index);
	void FreeProviderList();
	BOOL EnumSessions();
	int GetNbSessions();
	char* GetSessionName(int index);
	BOOL JoinSession(int index, char* pPlayerName);
	void FreeSessionList();
	BOOL CreateSession(char* pSessionName, char* pPlayerName);
	BOOL Send(LPVOID lpData, DWORD dwDataSize, DWORD dwFlags);
	BOOL Receive(LPVOID pDest, DWORD dwDataSize, LPDWORD lpdwPlayer);
	BOOL Close();
	BOOL IsHost();

	// not in the original
	void Update();
	BOOL IsOpen();
	CLink* GetLink();
	int GetKind();
	void SetPlaying(BOOL bPlaying);
	void UpdateInfo(int nbPlayer, BOOL bOpen);
	void SetInternet(BOOL bOpen);
	int GetInternet(char* pCode);
	BOOL JoinAddress(const char* pAddress);
	int JoinStep();
	BOOL IsJoining();
	int GetError();
	void SetError(int error);

	NetPlayer		m_players[MAXNETPLAYER];
	DPID			m_dpid;

protected:
	int GetSession(int index);

	CLink			m_link;
	CRouter			m_router;		// lets the others in, if they are not in the same network
	int				m_kind;
	BOOL			m_bBattle;		// has a battle begun, or its lobby?
	BOOL			m_bPlaying;
	BOOL			m_bJoin;		// waits for the host
	int				m_error;		// a LINKEND
	char			m_name[41];		// of the game
	BYTE			m_buffer[600];	// a message of a battle, with the number of its computer before it
	int				m_lost;			// for each computer that is gone and must be announced, a bit
};

// For the first message of a host.

extern BOOL NetSendWelcome(CLink* pLink, int peer, int kind);

#endif
