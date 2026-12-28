// Link.h
//

#ifndef LINK_H
#define LINK_H

#include <windows.h>

// Not in the original: the connection between the computers of a game for several players, over UDP.
// It takes the place of DirectPlay, and knows nothing about the game itself.
//
// All players are connected to the host, and only to the host. The host is peer 0, the others are
// peers 1 to LINK_MAXPEER - 1 for everybody. There are two ways to send a message:
//
// - sure: it arrives exactly once, in the order in which the messages were sent (of any size)
// - fast: it may get lost, but never holds up the next one; an older one never arrives after a newer one
//
// Nothing here ever waits: Update must be called for every picture, and does all of the work.

#define LINK_PORT		47620		// the UDP port of the host
#define LINK_VERSION	8			// must be the same for all players: it changes with the messages of the game
#define LINK_MAXPEER	8			// players in a game, with the host
#define LINK_MAXSURE	3000000		// longest message that is sure. The versions up to 1.41 only take 200000
#define LINK_MAXFAST	1100		// longest message that is fast
#define LINK_MAXINFO	200			// longest description of a game
#define LINK_MAXFOUND	32			// games in the list of a search

enum // CLink::GetState
{
	LINK_OFF,
	LINK_JOINING,		// waits for the answer of the host
	LINK_JOINED,
	LINK_HOSTING
};

enum // CLink::GetEnd, why the connection was refused or has ended
{
	LINKEND_NONE,
	LINKEND_SOCKET,		// Windows refuses to use the port (another game uses it?)
	LINKEND_ADDRESS,	// there is no such address
	LINKEND_NOANSWER,
	LINKEND_VERSION,	// the host has another version of the game
	LINKEND_FULL,
	LINKEND_CLOSED,		// the game doesn't take new players at the moment
	LINKEND_LEFT,		// the host has ended the game
	LINKEND_LOST,		// nothing has arrived from the host for too long
	LINKEND_KICKED
};

enum // CLink::Receive
{
	LINKEVENT_NONE,
	LINKEVENT_JOIN,		// host: a new peer is there. Others: the host has answered (peer 0)
	LINKEVENT_LEAVE,	// a peer is gone. For the host it has left or was lost, for the others it is always the host
	LINKEVENT_SURE,		// a message
	LINKEVENT_FAST
};

typedef struct
{
	char	address[32];			// "192.168.1.5:47620", can be given to Join
	BYTE	info[LINK_MAXINFO];		// what the host has given to SetInfo
	int		infoSize;
	int		ping;					// milliseconds
}
LinkFound;

typedef struct
{
	int		sentPackets, sentBytes;	// in the last second, with the 28 bytes that each packet needs for its address
	int		gotPackets, gotBytes;
	int		lost;					// how many of 100 packets from there didn't arrive in the last seconds
}
LinkTraffic;

// An address as a short code that can be told to a friend, like "ABCD-EFGH". With a port that isn't near
// LINK_PORT, it has 12 letters. pText needs room for 15. The address is in the order of the network.

#define LINK_NBPORT		8

extern void	LinkWriteCode(char* pText, DWORD ip, int port);
extern BOOL	LinkReadCode(const char* pText, DWORD* pIp, int* pPort);

extern void	LinkRandom(void* pData, int size);		// bytes that nobody can guess

struct LinkData;

class CLink
{
public:
	CLink();
	~CLink();

	// bLocal: only for this computer, so Windows doesn't ask whether the game may use the network (for tests).
	// searchPort: where the others in the local network look for games (SearchStart), if it is not the same port.
	BOOL	Host(int port, int maxPeer, BOOL bLocal = FALSE, int searchPort = 0);
	BOOL	Join(const char* pAddress, BOOL bLocal = FALSE);	// "address", "address:port" or a code
	void	Close();						// says goodbye to the others
	void	Update();

	int		GetState();
	int		GetEnd();
	int		GetSelf();						// number of this computer, 0 for the host, -1 while it's not connected
	BOOL	IsPeer(int peer);				// is there a direct connection to this one?
	int		GetPing(int peer);				// there and back, in milliseconds (a mean value), -1 if not known yet
	int		GetBacklog(int peer);			// bytes of sure messages that he hasn't got yet
	BOOL	GetTraffic(int peer, LinkTraffic* pTraffic);	// peer -1: of all together

	// peer -1: to all that are connected. For everybody but the host, 0 is the only one.
	BOOL	Send(int peer, const void* pData, int size, BOOL bSure);
	// Returns a LINKEVENT, LINKEVENT_NONE if there is nothing more. *pSize: in = room, out = size of the message.
	int		Receive(int* pPeer, void* pData, int* pSize);

	// For the host.
	void	SetOpen(BOOL bOpen);			// may new players come in?
	void	SetInfo(const void* pInfo, int size);
	void	Kick(int peer);					// he can come back
	void	Ban(int peer);					// he can't, and nobody else with his address, until Unban or the next Host
	void	Unban();						// all of them

	// For COutside, while this is the host: packets of a STUN server, from and to the port of the game. They have
	// nothing to do with the players. ReceiveOutside returns the size, 0 if there is nothing.
	void	SendOutside(DWORD ip, int port, const void* pData, int size);
	int		ReceiveOutside(DWORD* pIp, int* pPort, void* pData, int max);

	// Looks for games in the local network. Works next to everything else.
	BOOL	SearchStart(int port, BOOL bLocal = FALSE);
	void	SearchStop();
	int		GetNbFound();
	BOOL	GetFound(int index, LinkFound* pFound);

	// The addresses of this computer that others can use, as text ("192.168.1.5"). Returns how many.
	int		GetAddresses(char (*pList)[32], int max);

	// For tests: a bad connection. Everything that this computer sends takes delay to delay + jitter
	// milliseconds, loss and twice are the percentages that get lost and arrive two times.
	void	SetTrouble(int delay, int jitter, int loss, int twice);

private:
	CLink(const CLink&);
	void operator=(const CLink&);

	LinkData*	m_p;
};

#endif
