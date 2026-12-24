// Router.h
//

#ifndef ROUTER_H
#define ROUTER_H

#include <windows.h>

/////////////////////////////////////////////////////////////////////////////

// Not in the original: makes a game on this computer reachable from the internet.
//
// A router only lets in what somebody behind it has asked for, so nobody outside could join a game here.
// But most routers open a port when a program asks them to. There are two ways to do this, UPnP and
// NAT-PMP, and CRouter tries both. It keeps the port open as long as the game needs it, and closes it
// again afterwards. If the program crashes, most routers close it by themselves within an hour.
//
// All this only goes to the router in the own network, no other computer is asked for anything. As a router
// can take seconds to answer, a thread does the work and all functions return at once.

enum // CRouter::GetState
{
	ROUTER_OFF,
	ROUTER_WAIT,		// it isn't known yet
	ROUTER_OPEN,		// others can come in at the address and port
	ROUTER_CLOSED,		// the router doesn't answer, or it refuses. The address is 0 if it's not known
	ROUTER_SHARED		// the router has no address of its own in the internet: nobody can come in
};

struct RouterData;

class CRouter
{
public:
	CRouter();
	~CRouter();

	void	Open(int port);			// a UDP port of this computer
	void	Close();
	int		GetState(DWORD* pAddress, int* pPort);	// the address is in the order of the network

private:
	CRouter(const CRouter&);
	void operator=(const CRouter&);

	RouterData*	m_p;
};

#endif
