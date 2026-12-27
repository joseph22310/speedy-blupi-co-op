// Outside.cpp
//

#include <process.h>
#include <string.h>
#include <windows.h>
#include "link.h"
#include "outside.h"
#include "router.h"

/////////////////////////////////////////////////////////////////////////////

#define TIMEFIRST		700				// between the first questions
#define NBFIRST			10
#define TIMESHUT		8000			// while nothing gets in: somebody may just be opening the port
#define TIMEOPEN		20000			// also keeps the way through the router open
#define TIMELATE		30000			// after TIMELONG
#define TIMELONG		(30*60*1000)
#define TIMECOMPARE		400
#define NBCOMPARE		10
#define TIMEAGAIN		60000			// for the comparison, if a server hasn't shown what it can do
#define TIMENAME		30000			// to look for the address of a server again
#define TIMEWAIT		7000			// longest time without a result
#define TIMESILENT		3000			// if no server answers
#define NBSHUT			4				// so many answers must be missing
#define MAXDATA			600

#define COOKIE			0x2112A442		// in each packet

// The questions. The answer has the number of its question in it.

enum
{
	ASK_ADDRESS,		// from the port of the game
	ASK_CHANGE,			// the same, with an answer from the second address
	ASK_PORT,			// the same, but the answer goes to m_port
	ASK_OWN,			// from the port for the comparison
	ASK_REACH,			// from there to the second address
	ASK_OWNCHANGE,
	ASK_OWNPORT			// from the other port for the comparison, with an answer to the first one
};

static const char*	g_name[OUTSIDE_NB] =
{
	"stun.cloudflare.com",				// only tells the address
	"stun.voipgate.com",
	"stunserver2025.stunprotocol.org"
};

#define SERVERPORT		3478

/////////////////////////////////////////////////////////////////////////////
// Names

// Windows can take many seconds to find the address of a name, so this has its own threads. They only use this.

static volatile LONG	g_ip[OUTSIDE_NB];
static volatile LONG	g_bLooking[OUTSIDE_NB];

static unsigned __stdcall NameThread(void* pParam)
{
	int			i = (int)(INT_PTR)pParam;
	WSADATA		data;
	HOSTENT*	pHost;
	LONG		ip;

	if ( WSAStartup(MAKEWORD(1,1), &data) == 0 )
	{
		pHost = gethostbyname(g_name[i]);
		if ( pHost != NULL && pHost->h_addrtype == AF_INET && pHost->h_addr_list[0] != NULL )
		{
			memcpy(&ip, pHost->h_addr_list[0], 4);
			InterlockedExchange(&g_ip[i], ip);
		}
		WSACleanup();
	}
	InterlockedExchange(&g_bLooking[i], FALSE);
	return 0;
}

static void FindNames()
{
	HANDLE		hThread;
	unsigned	id;
	int			i;

	for ( i=0 ; i<OUTSIDE_NB ; i++ )
	{
		if ( g_ip[i] != 0 || InterlockedExchange(&g_bLooking[i], TRUE) )  continue;
		hThread = (HANDLE)_beginthreadex(NULL, 0, NameThread, (void*)(INT_PTR)i, 0, &id);
		if ( hThread != NULL )  CloseHandle(hThread);
		else                    InterlockedExchange(&g_bLooking[i], FALSE);
	}
}

/////////////////////////////////////////////////////////////////////////////

static SOCKET OpenOwn()
{
	SOCKET		s;
	SOCKADDR_IN	address;
	u_long		bNoWait = 1;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if ( s == INVALID_SOCKET )  return s;
	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_ANY);
	if ( ioctlsocket(s, FIONBIO, &bNoWait) != 0 || bind(s, (const SOCKADDR*)&address, sizeof(address)) != 0 )
	{
		closesocket(s);
		return INVALID_SOCKET;
	}
	return s;
}

static void SendOwn(SOCKET s, DWORD ip, int port, const BYTE* pData, int size)
{
	SOCKADDR_IN	address;

	if ( s == INVALID_SOCKET )  return;
	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = ip;
	address.sin_port = htons((u_short)port);
	sendto(s, (const char*)pData, size, 0, (const SOCKADDR*)&address, sizeof(address));
}

static void Put16(BYTE* pData, int value)
{
	pData[0] = (BYTE)(value >> 8);
	pData[1] = (BYTE)value;
}

static int Get16(const BYTE* pData)
{
	return (pData[0] << 8) | pData[1];
}

/////////////////////////////////////////////////////////////////////////////

COutside::COutside()
{
	ZeroMemory(m_server, sizeof(m_server));
	m_bOn = FALSE;
	m_socket[0] = INVALID_SOCKET;
	m_socket[1] = INVALID_SOCKET;
}

COutside::~COutside()
{
	Stop();
}

void COutside::Start(int port)
{
	if ( m_bOn && m_port == port )  return;
	Stop();
	ZeroMemory(m_server, sizeof(m_server));
	LinkRandom(m_id, sizeof(m_id));
	m_bOn = TRUE;
	m_bSure = FALSE;
	m_port = port;
	m_timeBegin = GetTickCount();
	m_timeStart = m_timeBegin;
	m_timeCompare = m_timeBegin - TIMECOMPARE;
	m_nbCompare = 0;
	m_socket[0] = OpenOwn();
	m_socket[1] = OpenOwn();
	Again();
	FindNames();
}

void COutside::Stop()
{
	int		i;

	for ( i=0 ; i<2 ; i++ )
	{
		if ( m_socket[i] != INVALID_SOCKET )  closesocket(m_socket[i]);
		m_socket[i] = INVALID_SOCKET;
	}
	m_bOn = FALSE;
}

// Forgets whether something gets in, and asks again at once.

void COutside::Again()
{
	int		i;

	for ( i=0 ; i<OUTSIDE_NB ; i++ )
	{
		m_server[i].nbShut = 0;
		m_server[i].nbShutPort = 0;
	}
	m_openPort = 0;
	m_nbMissed = 0;
	m_nbAsk = 0;
	m_timeAsk = GetTickCount() - TIMELATE;
}

void COutside::SetPort(int port, BOOL bSure)
{
	if ( !m_bOn || (m_port == port && m_bSure == bSure) )  return;
	if ( m_openPort != 0 && m_port == port )	// it is open already
	{
		m_bSure = bSure;
		return;
	}
	m_port = port;
	m_bSure = bSure;
	m_timeStart = GetTickCount();
	Again();
}

/////////////////////////////////////////////////////////////////////////////

BOOL COutside::IsHeard()
{
	int		i;

	for ( i=0 ; i<OUTSIDE_NB && !m_server[i].bHeard ; i++ );
	return i < OUTSIDE_NB;
}

void COutside::Ask(CLink* pLink, int server, int kind)
{
	OutsideServer*	p = &m_server[server];
	BYTE			data[40];
	int				size = 20;

	ZeroMemory(data, sizeof(data));
	data[1] = 1;									// "binding request"
	Put16(data+4, COOKIE >> 16);
	Put16(data+6, COOKIE & 0xFFFF);
	memcpy(data+8, m_id, sizeof(m_id));
	Put16(data+16, m_port);							// an answer to an older question tells nothing about this port
	data[18] = (BYTE)server;
	data[19] = (BYTE)kind;

	if ( kind == ASK_CHANGE || kind == ASK_PORT || kind == ASK_OWNCHANGE || kind == ASK_OWNPORT )
	{
		Put16(data+size, 0x0003);					// CHANGE-REQUEST
		Put16(data+size+2, 4);
		data[size+7] = 6;							// another address and another port
		size += 8;
	}
	if ( kind == ASK_PORT || kind == ASK_OWNPORT )
	{
		Put16(data+size, 0x0027);					// RESPONSE-PORT
		Put16(data+size+2, 4);
		Put16(data+size+4, (kind == ASK_PORT) ? m_port : p->ownPort);
		size += 8;
	}
	Put16(data+2, size-20);

	if ( kind <= ASK_PORT )        pLink->SendOutside(p->ip, SERVERPORT, data, size);
	else if ( kind == ASK_REACH )  SendOwn(m_socket[0], p->other, p->otherPort, data, size);
	else                           SendOwn(m_socket[(kind == ASK_OWNPORT) ? 1 : 0], p->ip, SERVERPORT, data, size);
}

// Asks all servers from the port of the game. It must never write to a second address, that would let the answers in.

void COutside::AskAll(CLink* pLink)
{
	OutsideServer*	p;
	int				i;

	if ( m_openPort != 0 )
	{
		if ( m_nbMissed < NBSHUT )  m_nbMissed ++;
		else if ( IsHeard() )       Again();		// if no server answers at all, the internet is gone for a moment
	}

	for ( i=0 ; i<OUTSIDE_NB ; i++ )
	{
		p = &m_server[i];
		if ( p->ip == 0 )  continue;
		if ( p->bHeard && p->address != 0 )			// a server that doesn't answer has no part in this
		{
			if ( p->bChange && p->port == m_port )  p->nbShut ++;
			if ( p->bPort && p->port != m_port )    p->nbShutPort ++;
		}
		p->bHeard = FALSE;
		Ask(pLink, i, ASK_ADDRESS);
		if ( p->other == 0 )  continue;
		Ask(pLink, i, ASK_CHANGE);
		if ( p->bPort && p->port != m_port )  Ask(pLink, i, ASK_PORT);
	}
	m_nbAsk ++;
	m_timeAsk = GetTickCount();
}

// Finds out what the servers can do.

void COutside::Compare()
{
	OutsideServer*	p;
	int				i;

	for ( i=0 ; i<OUTSIDE_NB ; i++ )
	{
		p = &m_server[i];
		if ( p->ip == 0 || (p->bChange && p->bPort) )  continue;
		if ( p->ownPort == 0 )  Ask(NULL, i, ASK_OWN);
		if ( p->ownPort == 0 || p->other == 0 )  continue;
		Ask(NULL, i, ASK_REACH);
		if ( !p->bReach )  continue;
		if ( !p->bChange )  Ask(NULL, i, ASK_OWNCHANGE);
		if ( !p->bPort )    Ask(NULL, i, ASK_OWNPORT);
	}
	m_nbCompare ++;
	m_timeCompare = GetTickCount();
}

// Reads an answer. bGame: it has come to the port of the game.

void COutside::Read(const BYTE* pData, int size, DWORD ip, int port, BOOL bGame)
{
	OutsideServer*	p;
	DWORD			address = 0, other = 0, value;
	int				mapped = 0, otherPort = 0;
	int				pos, type, length, kind;
	BOOL			bOther;

	if ( size < 20 || Get16(pData) != 0x0101 || Get16(pData+4) != (COOKIE >> 16) || Get16(pData+6) != (COOKIE & 0xFFFF) )  return;
	if ( memcmp(pData+8, m_id, sizeof(m_id)) != 0 || pData[18] >= OUTSIDE_NB )  return;
	kind = pData[19];
	if ( bGame != (kind <= ASK_PORT) || Get16(pData+16) != m_port )  return;
	p = &m_server[pData[18]];
	size = min(size, 20+Get16(pData+2));

	for ( pos=20 ; pos+4<=size ; pos+=4+((length+3) & ~3) )
	{
		type = Get16(pData+pos);
		length = Get16(pData+pos+2);
		if ( pos+4+length > size )  break;
		if ( length < 8 || pData[pos+5] != 1 )  continue;		// only the addresses matter, and only the short ones
		memcpy(&value, pData+pos+8, 4);
		if ( type == 0x0020 || type == 0x8020 )					// XOR-MAPPED-ADDRESS
		{
			address = value ^ htonl(COOKIE);
			mapped = Get16(pData+pos+6) ^ (COOKIE >> 16);
		}
		if ( type == 0x0001 && address == 0 )					// MAPPED-ADDRESS
		{
			address = value;
			mapped = Get16(pData+pos+6);
		}
		if ( type == 0x802C || (type == 0x0005 && other == 0) )	// OTHER-ADDRESS, CHANGED-ADDRESS
		{
			other = value;
			otherPort = Get16(pData+pos+6);
		}
	}

	bOther = (p->other != 0 && ip == p->other);
	if ( !bOther && (ip != p->ip || port != SERVERPORT) )  return;

	if ( kind == ASK_ADDRESS || kind == ASK_OWN )
	{
		if ( bOther )  return;
		if ( RouterIsPublic(other) && other != p->ip && otherPort != 0 )
		{
			p->other = other;
			p->otherPort = otherPort;
		}
	}
	if ( kind == ASK_ADDRESS && RouterIsPublic(address) && mapped != 0 )
	{
		if ( p->address != address || p->port != mapped )
		{
			p->nbShut = 0;
			p->nbShutPort = 0;
		}
		if ( p->address == 0 )
		{
			m_nbCompare = 0;		// it is there now
			m_nbAsk = min(m_nbAsk, 1);
		}
		p->address = address;
		p->port = mapped;
		p->bHeard = TRUE;
	}
	if ( kind == ASK_OWN )  p->ownPort = mapped;
	if ( !bOther )  return;

	if ( kind == ASK_REACH )      p->bReach = TRUE;
	if ( kind == ASK_OWNCHANGE )  p->bChange = TRUE;
	if ( kind == ASK_OWNPORT )    p->bPort = TRUE;

	if ( kind == ASK_CHANGE && p->port != 0 && (m_openPort != m_port || p->port == m_port) )
	{
		m_openPort = p->port;
		m_nbMissed = 0;
		p->nbShut = 0;
	}
	// A server that doesn't know this question would answer to the port that has asked.
	if ( kind == ASK_PORT && p->bPort )
	{
		m_openPort = m_port;
		m_nbMissed = 0;
		p->nbShutPort = 0;
	}
}

void COutside::Update(CLink* pLink)
{
	SOCKADDR_IN	from;
	BYTE		data[MAXDATA];
	DWORD		ip, time, wait;
	int			port, size, sizeFrom, nb, i;
	BOOL		bAll = TRUE;

	if ( !m_bOn )  return;
	time = GetTickCount();

	while ( (size = pLink->ReceiveOutside(&ip, &port, data, sizeof(data))) > 0 )  Read(data, size, ip, port, TRUE);
	for ( nb=0 ; nb<20 && m_socket[0]!=INVALID_SOCKET ; nb++ )
	{
		sizeFrom = sizeof(from);
		size = recvfrom(m_socket[0], (char*)data, sizeof(data), 0, (SOCKADDR*)&from, &sizeFrom);
		if ( size == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK )  break;
		if ( size > 0 )  Read(data, size, from.sin_addr.s_addr, ntohs(from.sin_port), FALSE);
	}

	for ( i=0 ; i<OUTSIDE_NB ; i++ )
	{
		if ( m_server[i].ip == 0 && g_ip[i] != 0 )
		{
			m_server[i].ip = g_ip[i];
			m_nbCompare = 0;
			if ( m_nbAsk > 1 )  m_nbAsk = 1;
		}
		if ( m_server[i].ip == 0 )  bAll = FALSE;
	}
	if ( !bAll && (time - m_timeStart) % TIMENAME > TIMENAME-1000 )  FindNames();

	if ( time - m_timeCompare >= (DWORD)((m_nbCompare < NBCOMPARE) ? TIMECOMPARE : TIMEAGAIN) )  Compare();

	wait = (time - m_timeStart > TIMELONG) ? TIMELATE : TIMESHUT;
	if ( m_openPort != 0 )  wait = TIMEOPEN;
	if ( m_nbAsk < NBFIRST )  wait = TIMEFIRST;
	if ( m_nbMissed != 0 && (m_nbMissed < NBSHUT || IsHeard()) )  wait = TIMEFIRST;		// was it only lost?
	if ( time - m_timeAsk >= wait )  AskAll(pLink);
}

int COutside::GetState(DWORD* pAddress, int* pPort)
{
	int		i;
	BOOL	bShut = FALSE;

	*pAddress = 0;
	*pPort = m_port;
	if ( !m_bOn )  return OUTSIDE_OFF;

	for ( i=OUTSIDE_NB-1 ; i>=0 ; i-- )
	{
		if ( m_server[i].address != 0 )  *pAddress = m_server[i].address;
		if ( m_server[i].nbShut >= NBSHUT || m_server[i].nbShutPort >= NBSHUT )  bShut = TRUE;
	}
	if ( m_openPort != 0 )
	{
		*pPort = m_openPort;
		return OUTSIDE_OPEN;
	}
	if ( !m_bSure )  return OUTSIDE_WAIT;
	if ( bShut )  return OUTSIDE_SHUT;
	if ( *pAddress == 0 )  return (GetTickCount()-m_timeBegin < TIMESILENT) ? OUTSIDE_WAIT : OUTSIDE_UNKNOWN;
	return (GetTickCount()-m_timeStart < TIMEWAIT) ? OUTSIDE_WAIT : OUTSIDE_UNKNOWN;
}
