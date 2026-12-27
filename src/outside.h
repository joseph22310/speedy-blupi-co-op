// Outside.h
//

#ifndef OUTSIDE_H
#define OUTSIDE_H

#include <windows.h>

class CLink;

/////////////////////////////////////////////////////////////////////////////

// Not in the original: how a game on this computer looks from the internet. The router can't always tell this,
// and it doesn't tell when somebody has opened the port by hand.
//
// Servers that anybody may use answer two questions (STUN, RFC 5389 and RFC 5780):
//
// - Which address do my packets come from? This is the address that the others have to join.
// - Please answer me from your second address. Nothing here has ever sent anything to that one, so its answer only
//   gets in if everybody gets in. The questions come from the port of the game itself, so the answer has to pass all
//   that the packet of a player has to pass: the router, and the firewall of this computer.
//
// If nothing gets in, this may also be the fault of the server. So the same is tried with a port of its own that has
// written to the second address before. Only if the answer arrives there, "nothing gets in" is sure.
//
// The packets have nothing in them but the question. The servers see the address of this computer, like every page
// in the internet that somebody opens. Nothing is asked if the game isn't open for the internet.

enum // COutside::GetState
{
	OUTSIDE_OFF,
	OUTSIDE_WAIT,		// it isn't known yet
	OUTSIDE_OPEN,		// a packet from outside has got in
	OUTSIDE_SHUT,		// nothing gets in
	OUTSIDE_UNKNOWN		// it can't be found out. The address is 0 if even that isn't known
};

#define OUTSIDE_NB	3		// servers

typedef struct
{
	DWORD	ip;				// 0 = not known yet
	DWORD	other;			// its second address
	int		otherPort;
	DWORD	address;		// how it sees the port of the game
	int		port;
	int		ownPort;		// how it sees the port for the comparison
	BOOL	bReach;			// the second address answers
	BOOL	bChange;		// it can answer from there
	BOOL	bPort;			// it can answer from there, and to another port
	BOOL	bHeard;			// since the last question
	int		nbShut;			// answers in a row that didn't get in
	int		nbShutPort;
}
OutsideServer;

class COutside
{
public:
	COutside();
	~COutside();

	void	Start(int port);			// of this computer, for the others: see SetPort
	void	Stop();
	void	Update(CLink* pLink);		// must be called all the time
	void	SetPort(int port, BOOL bSure);	// where the others come in. !bSure: the router may still change it
	int		GetState(DWORD* pAddress, int* pPort);	// the address is in the order of the network

private:
	COutside(const COutside&);
	void operator=(const COutside&);

	void	Again();
	BOOL	IsHeard();
	void	Ask(CLink* pLink, int server, int kind);
	void	AskAll(CLink* pLink);
	void	Compare();
	void	Read(const BYTE* pData, int size, DWORD ip, int port, BOOL bGame);

	BOOL			m_bOn;
	BOOL			m_bSure;
	int				m_port;
	OutsideServer	m_server[OUTSIDE_NB];
	UINT_PTR		m_socket[2];		// for the comparison: a SOCKET, which not every file knows
	BYTE			m_id[8];
	DWORD			m_timeBegin;
	DWORD			m_timeStart;		// with this port
	DWORD			m_timeAsk;
	DWORD			m_timeCompare;
	int				m_nbAsk;
	int				m_nbCompare;
	int				m_openPort;			// 0 = nothing has got in
	int				m_nbMissed;			// questions since then
};

#endif
