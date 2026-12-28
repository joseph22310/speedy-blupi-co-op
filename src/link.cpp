// Link.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "link.h"

// The packets. All of them begin with a check number (4 bytes) and the kind (1 byte), numbers have
// their low byte first. "host" and "guest" are the random numbers that the two sides have chosen
// for this connection: a packet without them is from an old connection, or from a stranger.
//
// QUERY	version (2), search (4), time (2), zeros until it's as long as the longest answer
// ANSWER	version (2), search (4), time (2), game (4), size (1), description of the game
// JOIN		version (2), guest (4), cookie (8): zero until the host has given one
// COOKIE	guest (4), cookie (8)
// WELCOME	guest (4), host (4), number of the new peer (1)
// REFUSE	guest (4), reason (1)
// BYE		host (4), guest (4), reason (1)
// DATA		host (4), guest (4), number of the packet (4), is there an echo? (1), time (2),
//			echo: the time in the newest packet of the other side (2), how long it was here (2),
//			next part that is missing (4), size (1), a bit for each part after it, and then the messages:
//			fast:	type (1), size (2), message
//			sure:	type (1), number of the part (4), size (2), part of a message
//
// JOIN and REFUSE must stay like this for ever, so that an old and a new game understand each other
// well enough to say that they can't play together.

enum
{
	KIND_QUERY = 1,
	KIND_ANSWER,
	KIND_JOIN,
	KIND_COOKIE,
	KIND_WELCOME,
	KIND_REFUSE,
	KIND_BYE,
	KIND_DATA
};

#define TYPE_FAST		0x10
#define TYPE_PART		0x20				// with the two bits below
#define PART_FIRST		0x01				// followed by the size of the message (4), if it isn't also the last
#define PART_LAST		0x02

#define MAXPACKET		1200				// goes through every network in one piece
#define MAXOUTSIDE		12
#define MAXOUTSIZE		600
#define MAXPART			1100				// fits in a packet with the longest beginning
#define QUERYSIZE		(18+LINK_MAXINFO)	// so nobody can use the host to make more traffic than he sends
#define WINDOW			512					// parts that are on their way (a power of two)

// All numbers begin a bit before the largest one, so an error with it would be seen at once.

#ifndef FIRSTNUMBER
#define FIRSTNUMBER		0xFFFFFF00
#endif

// Times in milliseconds.

#define TIMESTOP		250					// more between two Updates: the game was stopped...
#define TIMESTOPPED		100					// ...and only this time counts
#define TIMELOST		15000				// silence until a peer is lost
#define TIMEJOIN		8000
#define TIMERETRY		250
#define TIMECOOKIE		10000				// a cookie is good for one to two times this
#define TIMEALIVE		500
#define TIMEBEGIN		2000				// in the beginning there are more packets, to know the ping soon
#define TIMEALIVEBEGIN	100
#define TIMEACK			20
#define TIMEOLD			1000				// after this, the line may not be the same any more
#define TIMEQUERY		1000
#define TIMEOTHER		2500				// a game that is silent here may take its other address...
#define TIMEFOUND		3500				// ...and without one it's taken off the list

// Sizes in bytes.

#define FIRSTWINDOW		(10*MAXPACKET)		// may be on its way before anything is known about the line
#define MINWINDOW		(8*MAXPACKET)		// also with many losses, which a radio network can have
#define MAXWINDOW		100000
#define MAXBACKLOG		10000000			// sure messages that a peer hasn't got yet
#define MAXQUEUE		10000000			// messages of a peer that the game hasn't taken yet
#define EVENTCOST		64					// also counts for an empty message
#define SOCKETSIZE		1000000				// what arrives while the game is stopped

#define MAXFASTQUEUE	256					// fast messages of a peer that the game hasn't taken yet
#define MAXFASTOUT		64
#define MAXREAD			4000				// packets in one Update: a flood must not stop the game
#define MAXDELAYED		10000
#define MAXGONE			32
#define MAXBAN			32
#define MAXCARD			8					// network cards of this computer
#define NBBYE			3

typedef struct
{
	BYTE	data[MAXPACKET];
	int		size;
}
LinkPacket;

typedef struct
{
	const BYTE*	pData;
	int			left;						// negative: the packet was too short
}
LinkReader;

typedef struct LinkEvent					// something for the game
{
	struct LinkEvent*	pNext;
	int		type;
	int		peer;
	int		size;
	BYTE	data[1];
}
LinkEvent;

typedef struct LinkPart						// a sure message is cut into parts, that have consecutive numbers
{
	struct LinkPart*	pNext;
	DWORD	number;
	DWORD	time;							// when it was sent the last time
	BOOL	bWay;							// on its way, as far as we know
	BOOL	bAgain;							// sent more than once
	BYTE	type;
	int		size;
	BYTE	data[1];
}
LinkPart;

#define NBLOST	5							// seconds

typedef struct								// see GetTraffic
{
	LinkTraffic	last;						// the last whole second
	LinkTraffic	now;
	int			got[NBLOST];				// packets of a peer that have arrived in each of the last seconds...
	int			all[NBLOST];				// ...and that he has sent
	int			nbGot;
	DWORD		number;						// number of the newest packet at the beginning of the second
}
LinkCount;

typedef struct
{
	BOOL		bUsed;
	SOCKADDR_IN	address;
	DWORD		idHost;
	DWORD		idGuest;
	DWORD		timeBegin;
	DWORD		timeHeard;
	DWORD		timeSent;

	// The time that a packet needs, there and back.
	BOOL		bPing;
	double		ping;						// mean value
	double		spread;						// how far the values are from it
	double		pingMin;
	double		pingLast;
	BOOL		bStamp;						// time of the other side, for the echo in the next packet
	WORD		stamp;
	DWORD		timeStamp;

	// Sent.
	DWORD		outPacket;
	LinkPart*	pFast;						// fast messages for the next Update
	int			nbFast;
	LinkPart*	pPart;						// all parts that have not arrived yet, or were not sent yet
	LinkPart*	pPartLast;
	DWORD		outPart;					// number of the next new part
	DWORD		outSent;					// the first number that was never sent
	int			backlog;					// bytes in the list
	int			way;						// bytes on their way
	int			window;						// no more than this may be on its way
	int			limit;						// the window grows slowly from here on
	BOOL		bFull;						// the window has stopped us
	int			backoff;
	DWORD		timeArrived;				// when the newest packet that has arrived there was sent
	DWORD		timeWay;					// when we have heard of this
	DWORD		timeCut;					// when the window was made smaller
	DWORD		timePart;					// when the last part was sent

	// Received.
	DWORD		inPacket;					// newest packet
	DWORD		inFast;						// newest packet with fast messages
	DWORD		inPart;						// next part that is missing
	DWORD		inHigh;						// after the last part that is here
	LinkPart*	pIn[WINDOW];				// parts that came too early
	LinkEvent*	pBuild;						// message that isn't complete
	int			filled;
	int			queued;						// bytes that wait for the game
	int			nbFastQueued;
	int			nbAck;						// parts that the other side doesn't know about yet
	BOOL		bAckNow;
	DWORD		timeAck;

	LinkCount	count;
}
LinkPeer;

typedef struct
{
	DWORD	idHost;
	DWORD	idGuest;
	int		reason;
}
LinkGone;

typedef struct
{
	LinkFound	found;
	SOCKADDR_IN	address;
	DWORD		idGame;
	DWORD		time;						// of the last answer from this address
}
LinkGame;

typedef struct LinkDelayed					// SetTrouble: a packet that takes its time
{
	struct LinkDelayed*	pNext;
	DWORD		time;
	SOCKET		socket;
	SOCKADDR_IN	address;
	int			size;
	BYTE		data[1];
}
LinkDelayed;

typedef struct
{
	SOCKADDR_IN	from;
	int			size;
	BYTE		data[MAXOUTSIZE];
}
LinkOutside;

struct LinkData
{
	BOOL		bWinsock;
	int			state;
	int			end;
	int			self;
	SOCKET		socket;
	SOCKET		query;						// host: only for those who search, if his port is not the usual one
	LinkPeer	peer[LINK_MAXPEER];
	LinkEvent*	pEvent;
	LinkEvent*	pEventLast;

	// The time of the connection stands (almost) still while the game is stopped.
	DWORD		clock;						// real time of the last Update
	DWORD		now;
	BOOL		bStop;						// the game was stopped before this Update
	DWORD		timeStop;

	LinkCount	count;						// all packets, also those that don't belong to a peer
	DWORD		timeCount;

	// For the host.
	int			maxPeer;
	BOOL		bOpen;
	BYTE		info[LINK_MAXINFO];
	int			infoSize;
	DWORD		idGame;						// for a search that hears us in several ways
	ULONGLONG	secret[2];
	DWORD		own[MAXCARD];				// addresses of this computer
	int			nbOwn;
	LinkGone	gone[MAXGONE];				// the last connections that have ended
	int			nextGone;
	LinkOutside	outside[MAXOUTSIDE];		// answers of the servers that COutside has asked, the first one first
	int			nbOutside;
	DWORD		ban[MAXBAN];				// addresses that may not come in any more, the last one first
	int			nbBan;

	// For the others.
	SOCKADDR_IN	host;
	DWORD		idGuest;
	DWORD		cookie[2];
	DWORD		timeJoin;
	DWORD		timeTry;

	SOCKET		search[1+MAXCARD];			// one for all, and one for each network card
	int			nbSearch;
	int			searchPort;
	BOOL		bSearchLocal;
	DWORD		idSearch;
	DWORD		timeQuery;
	LinkGame	game[LINK_MAXFOUND];
	int			nbGame;

	int			delay, jitter, loss, twice;
	LinkDelayed*	pDelayed;				// the next one first
	int			nbDelayed;
};

/////////////////////////////////////////////////////////////////////////////

// Returns the time in milliseconds. A test can have its own time.

#ifdef LINK_TESTCLOCK
DWORD LINK_TESTCLOCK();
#endif

static DWORD GetTime()
{
#ifdef LINK_TESTCLOCK
	return LINK_TESTCLOCK();
#else
	static LARGE_INTEGER	frequency = { 0 };
	LARGE_INTEGER			counter;

	if ( frequency.QuadPart == 0 )  QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&counter);
	return (DWORD)(counter.QuadPart * 1000 / frequency.QuadPart);
#endif
}

static ULONGLONG Rotate(ULONGLONG value, int nb)
{
	return (value << nb) | (value >> (64 - nb));
}

static void HashRound(ULONGLONG* v)
{
	v[0] += v[1];  v[1] = Rotate(v[1], 13) ^ v[0];  v[0] = Rotate(v[0], 32);
	v[2] += v[3];  v[3] = Rotate(v[3], 16) ^ v[2];
	v[0] += v[3];  v[3] = Rotate(v[3], 21) ^ v[0];
	v[2] += v[1];  v[1] = Rotate(v[1], 17) ^ v[2];  v[2] = Rotate(v[2], 32);
}

// SipHash-2-4 of 16 bytes: who doesn't know the key can't find the result.

static ULONGLONG Hash(const ULONGLONG* pKey, ULONGLONG data1, ULONGLONG data2)
{
	ULONGLONG	v[4], data[3];
	int			i;

	data[0] = data1;
	data[1] = data2;
	data[2] = (ULONGLONG)16 << 56;	// the size

	v[0] = pKey[0] ^ 0x736F6D6570736575;
	v[1] = pKey[1] ^ 0x646F72616E646F6D;
	v[2] = pKey[0] ^ 0x6C7967656E657261;
	v[3] = pKey[1] ^ 0x7465646279746573;
	for ( i=0 ; i<3 ; i++ )
	{
		v[3] ^= data[i];
		HashRound(v);
		HashRound(v);
		v[0] ^= data[i];
	}
	v[2] ^= 0xFF;
	for ( i=0 ; i<4 ; i++ )  HashRound(v);
	return v[0] ^ v[1] ^ v[2] ^ v[3];
}

// Gives random numbers that nobody can guess. The game's own rand() must not be disturbed.

static void GetRandom(void* pData, int size)
{
	typedef BOOLEAN (APIENTRY* GENRANDOM)(void*, ULONG);

	static GENRANDOM	pRandom = NULL;
	static ULONGLONG	state[2] = { 0, 0 };
	HMODULE				hLib;
	LARGE_INTEGER		counter;
	int					i;

	if ( pRandom == NULL )
	{
		hLib = LoadLibrary("advapi32.dll");
		if ( hLib != NULL )  pRandom = (GENRANDOM)GetProcAddress(hLib, "SystemFunction036");
	}
	if ( pRandom != NULL && pRandom(pData, size) )  return;

	for ( i=0 ; i<size ; i++ )	// better than nothing
	{
		QueryPerformanceCounter(&counter);
		state[0] = Hash(state, counter.QuadPart, GetCurrentProcessId());
		state[1] ++;
		((BYTE*)pData)[i] = (BYTE)state[0];
	}
}

static DWORD GetRandomId()
{
	DWORD	id;

	do  GetRandom(&id, sizeof(id));
	while ( id == 0 );
	return id;
}

/////////////////////////////////////////////////////////////////////////////

static void Put(LinkPacket* pPacket, DWORD value, int size)
{
	while ( size -- > 0 )
	{
		pPacket->data[pPacket->size++] = (BYTE)value;
		value >>= 8;
	}
}

static void PutData(LinkPacket* pPacket, const void* pData, int size)
{
	memcpy(pPacket->data + pPacket->size, pData, size);
	pPacket->size += size;
}

static void Begin(LinkPacket* pPacket, int kind)
{
	pPacket->size = 0;
	Put(pPacket, 0, 4);		// the check number comes at the end
	Put(pPacket, kind, 1);
}

// These two never read more than there is. The caller looks at left before he uses the values.

static DWORD Get(LinkReader* pReader, int size)
{
	DWORD	value = 0;
	int		i;

	pReader->left -= size;
	if ( pReader->left < 0 )  return 0;
	for ( i=0 ; i<size ; i++ )  value |= (DWORD)(*pReader->pData++) << (i*8);
	return value;
}

static const BYTE* GetData(LinkReader* pReader, int size)
{
	const BYTE*	pData = pReader->pData;

	pReader->left -= size;
	if ( pReader->left < 0 )  return NULL;
	pReader->pData += size;
	return pData;
}

// The check number finds damaged packets, and those of other programs. It isn't a secret.

static DWORD GetCheck(const BYTE* pData, int size)
{
	DWORD	check = 0x4C324253;		// "SB2L"

	while ( size -- > 0 )  check = (check ^ *pData++) * 16777619;
	return check;
}

static void PutCheck(LinkPacket* pPacket)
{
	int		size = pPacket->size;

	pPacket->size = 0;
	Put(pPacket, GetCheck(pPacket->data+4, size-4), 4);
	pPacket->size = size;
}

/////////////////////////////////////////////////////////////////////////////

// The traffic, as the line sees it.

#define HEADSIZE	28						// what comes before each packet: IP and UDP

static void CountSent(LinkCount* pCount, int size)
{
	pCount->now.sentPackets ++;
	pCount->now.sentBytes += size + HEADSIZE;
}

static void CountGot(LinkCount* pCount, int size)
{
	pCount->now.gotPackets ++;
	pCount->now.gotBytes += size + HEADSIZE;
}

// Another second is over, time is how long it was in milliseconds. inPacket: number of the newest packet.

static void CountSecond(LinkCount* pCount, DWORD time, DWORD inPacket)
{
	int*	pNow = (int*)&pCount->now;
	int*	pLast = (int*)&pCount->last;
	int		got = 0, all = 0;
	int		i;

	for ( i=0 ; i<4 ; i++ )  pLast[i] = (int)((double)pNow[i]*1000/time + 0.5);

	memmove(&pCount->got[1], &pCount->got[0], (NBLOST-1)*sizeof(int));
	memmove(&pCount->all[1], &pCount->all[0], (NBLOST-1)*sizeof(int));
	pCount->got[0] = pCount->nbGot;
	pCount->all[0] = (int)(inPacket - pCount->number);
	pCount->number = inPacket;
	pCount->nbGot = 0;
	for ( i=0 ; i<NBLOST ; i++ )
	{
		got += pCount->got[i];
		all += pCount->all[i];
	}
	pCount->last.lost = (all > got) ? (int)((double)(all-got)*100/all + 0.5) : 0;	// some arrive two times
	ZeroMemory(&pCount->now, sizeof(pCount->now));
}

// What can't be sent is lost, like on the way.

static void SendNow(SOCKET s, const SOCKADDR_IN* pAddress, const BYTE* pData, int size)
{
	if ( s == INVALID_SOCKET )  return;
	sendto(s, (const char*)pData, size, 0, (const SOCKADDR*)pAddress, sizeof(SOCKADDR_IN));
}

// For SetTrouble, which needs no good random numbers. It's better if a test is always the same.

static int GetTrouble(int max)
{
	static DWORD	state = 2463534242;

	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return (int)(state % max);
}

static void SendPacket(LinkData* p, SOCKET s, const SOCKADDR_IN* pAddress, LinkPacket* pPacket)
{
	LinkDelayed*	pDelayed;
	LinkDelayed**	ppNext;
	int				nb = 1;

	PutCheck(pPacket);
	CountSent(&p->count, pPacket->size);

	if ( p->loss > 0 && GetTrouble(100) < p->loss )  return;
	if ( p->twice > 0 && GetTrouble(100) < p->twice )  nb = 2;

	while ( nb -- > 0 )
	{
		if ( p->delay == 0 && p->jitter == 0 )
		{
			SendNow(s, pAddress, pPacket->data, pPacket->size);
			continue;
		}
		if ( p->nbDelayed >= MAXDELAYED )  return;
		pDelayed = (LinkDelayed*)malloc(sizeof(LinkDelayed) + pPacket->size);
		if ( pDelayed == NULL )  return;
		pDelayed->time = GetTime() + p->delay + GetTrouble(p->jitter+1);
		pDelayed->socket = s;
		pDelayed->address = *pAddress;
		pDelayed->size = pPacket->size;
		memcpy(pDelayed->data, pPacket->data, pPacket->size);

		ppNext = &p->pDelayed;
		while ( *ppNext != NULL && (LONG)((*ppNext)->time - pDelayed->time) <= 0 )  ppNext = &(*ppNext)->pNext;
		pDelayed->pNext = *ppNext;
		*ppNext = pDelayed;
		p->nbDelayed ++;
	}
}

static void SendDelayed(LinkData* p)
{
	LinkDelayed*	pDelayed;
	DWORD			time = GetTime();

	while ( (pDelayed = p->pDelayed) != NULL && (LONG)(pDelayed->time - time) <= 0 )
	{
		SendNow(pDelayed->socket, &pDelayed->address, pDelayed->data, pDelayed->size);
		p->pDelayed = pDelayed->pNext;
		p->nbDelayed --;
		free(pDelayed);
	}
}

/////////////////////////////////////////////////////////////////////////////

// Port 0: Windows chooses one. The address is in the order of the network.

static SOCKET OpenSocket(DWORD ip, int port, BOOL bBroadcast)
{
	SOCKET		s;
	SOCKADDR_IN	address;
	u_long		bNoWait = 1;
	int			size = SOCKETSIZE;
	BOOL		bYes = TRUE;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if ( s == INVALID_SOCKET )  return s;

	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = ip;
	address.sin_port = htons((u_short)port);

	setsockopt(s, SOL_SOCKET, SO_RCVBUF, (const char*)&size, sizeof(size));
	setsockopt(s, SOL_SOCKET, SO_SNDBUF, (const char*)&size, sizeof(size));
	if ( bBroadcast )  setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&bYes, sizeof(bYes));

	if ( ioctlsocket(s, FIONBIO, &bNoWait) != 0 ||
		 bind(s, (const SOCKADDR*)&address, sizeof(address)) != 0 )
	{
		closesocket(s);
		return INVALID_SOCKET;
	}
	return s;
}

static DWORD GetBindAddress(BOOL bLocal)
{
	return htonl(bLocal ? INADDR_LOOPBACK : INADDR_ANY);
}

// The packets that are still delayed go out now, there is no other chance.

static void CloseSocket(LinkData* p, SOCKET* pSocket)
{
	LinkDelayed**	ppNext = &p->pDelayed;
	LinkDelayed*	pDelayed;

	if ( *pSocket == INVALID_SOCKET )  return;
	while ( (pDelayed = *ppNext) != NULL )
	{
		if ( pDelayed->socket != *pSocket )
		{
			ppNext = &pDelayed->pNext;
			continue;
		}
		SendNow(pDelayed->socket, &pDelayed->address, pDelayed->data, pDelayed->size);
		*ppNext = pDelayed->pNext;
		p->nbDelayed --;
		free(pDelayed);
	}
	closesocket(*pSocket);
	*pSocket = INVALID_SOCKET;
}

void LinkRandom(void* pData, int size)
{
	GetRandom(pData, size);
}

// Keeps an answer of a STUN server. All of them have the same number in the second four bytes.

static void KeepOutside(LinkData* p, const SOCKADDR_IN* pFrom, const BYTE* pData, int size)
{
	static const BYTE	cookie[4] = { 0x21, 0x12, 0xA4, 0x42 };
	LinkOutside*		pOut;

	if ( size < 20 || size > MAXOUTSIZE || p->nbOutside >= MAXOUTSIDE )  return;
	if ( pData[0] != 1 || memcmp(pData+4, cookie, 4) != 0 )  return;
	pOut = &p->outside[p->nbOutside ++];
	pOut->from = *pFrom;
	pOut->size = size;
	memcpy(pOut->data, pData, size);
}

// Reads the next good packet. Returns FALSE if there is none. p: what isn't from a game may be for COutside.

static BOOL ReadPacket(LinkData* p, SOCKET s, SOCKADDR_IN* pFrom, BYTE* pBuffer, LinkReader* pReader, int* pNbRead)
{
	int		size, sizeFrom, error;

	while ( s != INVALID_SOCKET && (*pNbRead) ++ < MAXREAD )
	{
		sizeFrom = sizeof(SOCKADDR_IN);
		size = recvfrom(s, (char*)pBuffer, MAXPACKET, 0, (SOCKADDR*)pFrom, &sizeFrom);
		if ( size == SOCKET_ERROR )
		{
			// The first two tell that an earlier packet found nobody, the third that this one is too long.
			error = WSAGetLastError();
			if ( error == WSAECONNRESET || error == WSAENETRESET || error == WSAEMSGSIZE )  continue;
			return FALSE;
		}
		if ( size < 5 || pFrom->sin_family != AF_INET )  continue;

		pReader->pData = pBuffer;
		pReader->left = size;
		if ( Get(pReader, 4) == GetCheck(pBuffer+4, size-4) )  return TRUE;
		if ( p != NULL && p->state == LINK_HOSTING )  KeepOutside(p, pFrom, pBuffer, size);
	}
	return FALSE;
}

static BOOL IsSameAddress(const SOCKADDR_IN* pA, const SOCKADDR_IN* pB)
{
	return pA->sin_addr.s_addr == pB->sin_addr.s_addr && pA->sin_port == pB->sin_port;
}

// Is it an address that only this computer can use?

static BOOL IsLocal(DWORD ip)
{
	return (ntohl(ip) >> 24) == 127;
}

// Returns the address that this computer uses for the internet, 0 if there is none. Windows chooses it when
// a socket gets a destination, nothing is sent for this. 192.0.2.1 belongs to nobody.

static DWORD GetRouteAddress()
{
	SOCKET		s;
	SOCKADDR_IN	address;
	u_long		bNoWait = 1;
	int			size = sizeof(address);
	DWORD		ip = 0;

	s = socket(AF_INET, SOCK_DGRAM, 0);
	if ( s == INVALID_SOCKET )  return 0;
	ioctlsocket(s, FIONBIO, &bNoWait);

	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(0xC0000201);
	address.sin_port = htons(9);
	if ( connect(s, (const SOCKADDR*)&address, sizeof(address)) == 0 &&
		 getsockname(s, (SOCKADDR*)&address, &size) == 0 )  ip = address.sin_addr.s_addr;
	closesocket(s);
	return ip;
}

// Gives the addresses of this computer, in the order of the network. The one for the internet is the first,
// the others may be those of virtual network cards.

static int GetOwnAddresses(DWORD* pList, int max)
{
	char		name[256];
	HOSTENT*	pHost;
	DWORD		ip;
	int			nb = 0;
	int			i, j;

	if ( max <= 0 )  return 0;
	ip = GetRouteAddress();
	if ( ip != 0 && !IsLocal(ip) )  pList[nb++] = ip;

	if ( gethostname(name, sizeof(name)) != 0 )  return nb;
	pHost = gethostbyname(name);
	if ( pHost == NULL || pHost->h_addrtype != AF_INET )  return nb;
	for ( i=0 ; pHost->h_addr_list[i]!=NULL && nb<max ; i++ )
	{
		memcpy(&ip, pHost->h_addr_list[i], 4);
		for ( j=0 ; j<nb && pList[j]!=ip ; j++ );
		if ( j == nb && ip != 0 && !IsLocal(ip) )  pList[nb++] = ip;
	}
	return nb;
}

/////////////////////////////////////////////////////////////////////////////

static LinkEvent* NewEvent(int type, int peer, int size)
{
	LinkEvent*	pEvent;

	pEvent = (LinkEvent*)malloc(sizeof(LinkEvent) + size);
	if ( pEvent == NULL )  return NULL;
	pEvent->pNext = NULL;
	pEvent->type = type;
	pEvent->peer = peer;
	pEvent->size = size;
	return pEvent;
}

static void AddEvent(LinkData* p, LinkEvent* pEvent)
{
	if ( pEvent == NULL )  return;
	if ( p->pEvent == NULL )  p->pEvent = pEvent;
	else                      p->pEventLast->pNext = pEvent;
	p->pEventLast = pEvent;
}

static void FreeEvents(LinkData* p)
{
	LinkEvent*	pEvent;

	while ( (pEvent = p->pEvent) != NULL )
	{
		p->pEvent = pEvent->pNext;
		free(pEvent);
	}
	p->pEventLast = NULL;
}

static LinkPart* NewPart(BYTE type, DWORD number, int size)
{
	LinkPart*	pPart;

	pPart = (LinkPart*)malloc(sizeof(LinkPart) + size);
	if ( pPart == NULL )  return NULL;
	ZeroMemory(pPart, sizeof(LinkPart));
	pPart->type = type;
	pPart->number = number;
	pPart->size = size;
	return pPart;
}

static void FreeParts(LinkPart* pPart)
{
	LinkPart*	pNext;

	while ( pPart != NULL )
	{
		pNext = pPart->pNext;
		free(pPart);
		pPart = pNext;
	}
}

// Bytes that a part needs in a packet.

static int GetCost(const LinkPart* pPart)
{
	return pPart->size + 7;
}

/////////////////////////////////////////////////////////////////////////////

static void AddPeer(LinkData* p, int index, const SOCKADDR_IN* pAddress, DWORD idHost, DWORD idGuest)
{
	LinkPeer*	pPeer = &p->peer[index];

	ZeroMemory(pPeer, sizeof(LinkPeer));
	pPeer->bUsed = TRUE;
	pPeer->address = *pAddress;
	pPeer->idHost = idHost;
	pPeer->idGuest = idGuest;
	pPeer->timeBegin = p->now;
	pPeer->timeHeard = p->now;
	pPeer->timeSent = p->now - TIMEALIVE;	// the first packet goes out at once
	pPeer->outPacket = FIRSTNUMBER;
	pPeer->outPart = FIRSTNUMBER;
	pPeer->outSent = FIRSTNUMBER;
	pPeer->window = FIRSTWINDOW;
	pPeer->limit = MAXWINDOW;
	pPeer->timeWay = p->now;
	pPeer->timeArrived = p->now - 1;
	pPeer->timeCut = p->now;
	pPeer->inPacket = FIRSTNUMBER - 1;
	pPeer->inFast = FIRSTNUMBER - 1;
	pPeer->inPart = FIRSTNUMBER;
	pPeer->inHigh = FIRSTNUMBER;
	pPeer->count.number = FIRSTNUMBER - 1;
	AddEvent(p, NewEvent(LINKEVENT_JOIN, index, 0));
}

static void FreePeer(LinkPeer* pPeer)
{
	int		i;

	FreeParts(pPeer->pFast);
	FreeParts(pPeer->pPart);
	for ( i=0 ; i<WINDOW ; i++ )  free(pPeer->pIn[i]);
	free(pPeer->pBuild);
	ZeroMemory(pPeer, sizeof(LinkPeer));
}

// The host remembers why someone isn't here, for packets that come late.

static void AddGone(LinkData* p, DWORD idHost, DWORD idGuest, int reason)
{
	LinkGone*	pGone = &p->gone[p->nextGone];

	p->nextGone = (p->nextGone + 1) % MAXGONE;
	pGone->idHost = idHost;
	pGone->idGuest = idGuest;
	pGone->reason = reason;
}

// Without the host, there is nothing left for the others.

static void RemovePeer(LinkData* p, int index, int reason)
{
	LinkPeer*	pPeer = &p->peer[index];

	if ( p->state == LINK_HOSTING )
	{
		AddGone(p, pPeer->idHost, pPeer->idGuest, reason);
	}
	else
	{
		p->state = LINK_OFF;
		p->end = reason;
		CloseSocket(p, &p->socket);
	}
	FreePeer(pPeer);
	AddEvent(p, NewEvent(LINKEVENT_LEAVE, index, 0));
}

static void SendBye(LinkData* p, const SOCKADDR_IN* pAddress, DWORD idHost, DWORD idGuest, int reason, int nb)
{
	LinkPacket	packet;

	Begin(&packet, KIND_BYE);
	Put(&packet, idHost, 4);
	Put(&packet, idGuest, 4);
	Put(&packet, reason, 1);
	while ( nb -- > 0 )  SendPacket(p, p->socket, pAddress, &packet);
}

// Throws a peer out, and tells him why.

static void EndPeer(LinkData* p, int index, int reason)
{
	LinkPeer*	pPeer = &p->peer[index];

	SendBye(p, &pPeer->address, pPeer->idHost, pPeer->idGuest, reason, NBBYE);
	RemovePeer(p, index, reason);
}

/////////////////////////////////////////////////////////////////////////////

// How long to wait for an answer before all parts on their way are thought to be lost. The other side
// may need a picture to see them, and answers a bit later.

static DWORD GetPatience(const LinkPeer* pPeer)
{
	double	time = 500;

	if ( pPeer->bPing )  time = max(pPeer->ping + 4*pPeer->spread + 60, 120);
	return (DWORD)min(time * (1 << pPeer->backoff), 3000);
}

// Something that was sent at this time has arrived there.

static void SetArrived(LinkData* p, LinkPeer* pPeer, DWORD time)
{
	if ( (LONG)(time - pPeer->timeArrived) <= 0 )  return;
	pPeer->timeArrived = time;
	pPeer->timeWay = p->now;
	pPeer->backoff = 0;
}

// Our own time comes back, with the time that it has waited there.

static void ReadEcho(LinkData* p, LinkPeer* pPeer, WORD echo, WORD wait)
{
	DWORD	time = (WORD)(p->now - echo);
	double	ping = (WORD)(time - wait);
	double	diff;

	SetArrived(p, pPeer, p->now - time);

	// The time that the game was stopped would be missing here.
	if ( ping > 10000 || time > p->now - p->timeStop )  return;

	pPeer->pingLast = ping;
	if ( !pPeer->bPing )
	{
		pPeer->bPing = TRUE;
		pPeer->ping = ping;
		pPeer->spread = ping / 2;
		pPeer->pingMin = ping;
		return;
	}
	diff = ping - pPeer->ping;
	pPeer->ping += diff / 8;
	pPeer->spread += ((diff < 0 ? -diff : diff) - pPeer->spread) / 4;
	if ( ping < pPeer->pingMin )  pPeer->pingMin = ping;
}

// The other side has everything before next, and the parts after it that have a bit.

static void ReadAcks(LinkData* p, LinkPeer* pPeer, DWORD next, const BYTE* pBits, int nbBytes)
{
	LinkPart*	pPart = pPeer->pPart;
	LinkPart*	pBefore = NULL;
	LinkPart*	pNext;
	DWORD		offset;
	int			bytes = 0;

	if ( (LONG)(next - pPeer->outSent) > 0 )  return;	// we have never sent that

	while ( pPart != NULL && (LONG)(pPart->number - pPeer->outSent) < 0 )
	{
		pNext = pPart->pNext;
		offset = pPart->number - next;
		if ( (LONG)offset < 0 ||
			 (offset > 0 && offset <= (DWORD)nbBytes*8 && (pBits[(offset-1)/8] & (1 << (offset-1)%8))) )
		{
			bytes += GetCost(pPart);
			pPeer->backlog -= GetCost(pPart);
			if ( pPart->bWay )  pPeer->way -= GetCost(pPart);

			// If it was sent again, this may be the answer to the first time.
			if ( !pPart->bAgain )  SetArrived(p, pPeer, pPart->time);

			if ( pBefore == NULL )  pPeer->pPart = pNext;
			else                    pBefore->pNext = pNext;
			if ( pNext == NULL )  pPeer->pPartLast = pBefore;
			free(pPart);
		}
		else
		{
			pBefore = pPart;
		}
		pPart = pNext;
	}
	if ( bytes == 0 )  return;

	pPeer->timeWay = p->now;
	pPeer->backoff = 0;

	// More may be on its way if the window was too small, and the packets don't already wait in a queue
	// somewhere: this would only make the fast messages slow.
	if ( pPeer->bFull && pPeer->pingLast <= pPeer->pingMin*3/2 + 80 )
	{
		pPeer->window += (pPeer->window < pPeer->limit) ? bytes : MAXPACKET * bytes / pPeer->window;
		pPeer->window = min(pPeer->window, MAXWINDOW);
	}
}

// Adds the next part to the message. Returns FALSE if the peer doesn't follow the rules.

static BOOL BuildMessage(LinkData* p, int index, const LinkPart* pPart)
{
	LinkPeer*	pPeer = &p->peer[index];
	const BYTE*	pData = pPart->data;
	int			size = pPart->size;
	DWORD		total = size;

	if ( pPart->type & PART_FIRST )
	{
		if ( pPeer->pBuild != NULL )  return FALSE;
		if ( !(pPart->type & PART_LAST) )
		{
			if ( size < 4 )  return FALSE;
			total = pData[0] | (pData[1] << 8) | (pData[2] << 16) | ((DWORD)pData[3] << 24);
			pData += 4;
			size -= 4;
			if ( total > LINK_MAXSURE )  return FALSE;
		}
		if ( pPeer->queued + (int)total + EVENTCOST > MAXQUEUE )  return FALSE;
		pPeer->pBuild = NewEvent(LINKEVENT_SURE, index, total);
		if ( pPeer->pBuild == NULL )  return FALSE;
		pPeer->queued += total + EVENTCOST;
		pPeer->filled = 0;
	}
	if ( pPeer->pBuild == NULL || size > pPeer->pBuild->size - pPeer->filled )  return FALSE;
	memcpy(pPeer->pBuild->data + pPeer->filled, pData, size);
	pPeer->filled += size;

	if ( pPart->type & PART_LAST )
	{
		if ( pPeer->filled != pPeer->pBuild->size )  return FALSE;
		AddEvent(p, pPeer->pBuild);
		pPeer->pBuild = NULL;
	}
	return TRUE;
}

static BOOL ReadPart(LinkData* p, int index, BYTE type, DWORD number, const BYTE* pData, int size)
{
	LinkPeer*	pPeer = &p->peer[index];
	LinkPart*	pPart;
	BOOL		bOK;

	if ( pPeer->nbAck ++ == 0 )  pPeer->timeAck = p->now;
	if ( number != pPeer->inPart )  pPeer->bAckNow = TRUE;		// something was lost: tell it at once

	if ( number - pPeer->inPart >= WINDOW )  return TRUE;		// an old one, or much too early
	if ( pPeer->pIn[number % WINDOW] != NULL )  return TRUE;	// already here

	pPart = NewPart(type, number, size);
	if ( pPart == NULL )  return TRUE;							// like lost
	memcpy(pPart->data, pData, size);
	pPeer->pIn[number % WINDOW] = pPart;
	if ( (LONG)(number + 1 - pPeer->inHigh) > 0 )  pPeer->inHigh = number + 1;

	while ( (pPart = pPeer->pIn[pPeer->inPart % WINDOW]) != NULL )
	{
		pPeer->pIn[pPeer->inPart % WINDOW] = NULL;
		pPeer->inPart ++;
		bOK = BuildMessage(p, index, pPart);
		free(pPart);
		if ( !bOK )  return FALSE;
	}
	return TRUE;
}

static void ReadFast(LinkData* p, int index, const BYTE* pData, int size)
{
	LinkPeer*	pPeer = &p->peer[index];
	LinkEvent*	pEvent;

	if ( pPeer->nbFastQueued >= MAXFASTQUEUE )  return;		// the game doesn't look at them
	pEvent = NewEvent(LINKEVENT_FAST, index, size);
	if ( pEvent == NULL )  return;
	memcpy(pEvent->data, pData, size);
	pPeer->nbFastQueued ++;
	AddEvent(p, pEvent);
}

// Reads a packet of a peer, after the two numbers of the connection. Returns FALSE if the peer doesn't
// follow the rules, and has to go.

static BOOL ReadData(LinkData* p, int index, LinkReader* pReader)
{
	LinkPeer*	pPeer = &p->peer[index];
	const BYTE*	pBits;
	const BYTE*	pData;
	DWORD		packet, next, number;
	WORD		stamp, echo, wait;
	BOOL		bEcho, bNew;
	BYTE		type;
	int			nbBytes, size;

	packet = Get(pReader, 4);
	bEcho = Get(pReader, 1);
	stamp = (WORD)Get(pReader, 2);
	echo = (WORD)Get(pReader, 2);
	wait = (WORD)Get(pReader, 2);
	next = Get(pReader, 4);
	nbBytes = Get(pReader, 1);
	pBits = GetData(pReader, nbBytes);
	if ( pReader->left < 0 )  return TRUE;

	pPeer->timeHeard = p->now;
	pPeer->count.nbGot ++;
	if ( (LONG)(packet - pPeer->inPacket) > 0 )
	{
		pPeer->inPacket = packet;
		if ( bEcho )  ReadEcho(p, pPeer, echo, wait);

		// Not after a stop: this packet may have waited for a long time too.
		if ( !p->bStop )
		{
			pPeer->bStamp = TRUE;
			pPeer->stamp = stamp;
			pPeer->timeStamp = p->now;
		}
	}
	ReadAcks(p, pPeer, next, pBits, nbBytes);

	bNew = (LONG)(packet - pPeer->inFast) > 0;
	while ( pReader->left > 0 )
	{
		type = (BYTE)Get(pReader, 1);
		if ( type == TYPE_FAST )
		{
			size = Get(pReader, 2);
			pData = GetData(pReader, size);
			if ( pReader->left < 0 || size > LINK_MAXFAST )  return TRUE;
			if ( !bNew )  continue;
			pPeer->inFast = packet;
			ReadFast(p, index, pData, size);
		}
		else if ( (type & ~(PART_FIRST|PART_LAST)) == TYPE_PART )
		{
			number = Get(pReader, 4);
			size = Get(pReader, 2);
			pData = GetData(pReader, size);
			if ( pReader->left < 0 || size > MAXPART )  return TRUE;
			if ( !ReadPart(p, index, type, number, pData, size) )  return FALSE;
		}
		else
		{
			return TRUE;
		}
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

// Finds out which parts have to be sent again.

static void FindLost(LinkData* p, LinkPeer* pPeer)
{
	LinkPart*	pPart;
	DWORD		time;
	BOOL		bCut = FALSE;

	if ( pPeer->way == 0 )  return;

	// Nothing comes back: it begins again with only a few packets, and waits longer each time.
	if ( p->now - pPeer->timeWay >= GetPatience(pPeer) )
	{
		for ( pPart=pPeer->pPart ; pPart!=NULL && (LONG)(pPart->number-pPeer->outSent)<0 ; pPart=pPart->pNext )
		{
			pPart->bWay = FALSE;
		}
		pPeer->way = 0;
		pPeer->limit = max(pPeer->window/2, MINWINDOW);
		pPeer->window = 2*MAXPACKET;
		pPeer->backoff = min(pPeer->backoff+1, 5);
		pPeer->timeWay = p->now;
		pPeer->timeCut = p->now;
		return;
	}
	if ( !pPeer->bPing )  return;

	// A part is lost if something that was sent later has arrived, and it had the time to do it too. What was
	// sent in the same Update says nothing, on a slow line one packet comes long after the other.
	time = (DWORD)(pPeer->ping + max(max(2*pPeer->spread, pPeer->ping/4), 10));
	for ( pPart=pPeer->pPart ; pPart!=NULL && (LONG)(pPart->number-pPeer->outSent)<0 ; pPart=pPart->pNext )
	{
		if ( !pPart->bWay || (LONG)(pPeer->timeArrived-pPart->time) <= 0 || p->now-pPart->time <= time )  continue;
		pPart->bWay = FALSE;
		pPeer->way -= GetCost(pPart);
		if ( (LONG)(pPart->time-pPeer->timeCut) >= 0 )  bCut = TRUE;
	}

	// The line may be too slow. What was sent before the last change says nothing about the new window.
	if ( bCut )
	{
		pPeer->window = max(pPeer->window*7/10, min(pPeer->window, MINWINDOW));
		pPeer->limit = pPeer->window;
		pPeer->timeCut = p->now;
	}
}

static void BeginData(LinkData* p, LinkPeer* pPeer, LinkPacket* pPacket)
{
	int		nbBytes, i;

	Begin(pPacket, KIND_DATA);
	Put(pPacket, pPeer->idHost, 4);
	Put(pPacket, pPeer->idGuest, 4);
	Put(pPacket, pPeer->outPacket++, 4);
	Put(pPacket, pPeer->bStamp, 1);
	Put(pPacket, p->now, 2);
	Put(pPacket, pPeer->stamp, 2);
	Put(pPacket, p->now - pPeer->timeStamp, 2);
	Put(pPacket, pPeer->inPart, 4);
	nbBytes = (int)(pPeer->inHigh - pPeer->inPart + 6) / 8;
	Put(pPacket, nbBytes, 1);
	ZeroMemory(pPacket->data + pPacket->size, nbBytes);
	for ( i=0 ; i<nbBytes*8 && i<WINDOW-1 ; i++ )
	{
		if ( pPeer->pIn[(pPeer->inPart+1+i) % WINDOW] != NULL )  pPacket->data[pPacket->size+i/8] |= 1 << (i%8);
	}
	pPacket->size += nbBytes;

	pPeer->bStamp = FALSE;
	pPeer->nbAck = 0;
	pPeer->bAckNow = FALSE;
	pPeer->timeSent = p->now;
}

// Makes sure that there is room for size bytes in the packet. If not, a new one is begun.

static void NeedRoom(LinkData* p, LinkPeer* pPeer, LinkPacket* pPacket, int size)
{
	if ( pPacket->size > 0 )
	{
		if ( pPacket->size + size <= MAXPACKET )  return;
		CountSent(&pPeer->count, pPacket->size);
		SendPacket(p, p->socket, &pPeer->address, pPacket);
	}
	BeginData(p, pPeer, pPacket);
}

static void SendPeer(LinkData* p, LinkPeer* pPeer)
{
	LinkPacket	packet;
	LinkPart*	pPart;
	DWORD		time;

	FindLost(p, pPeer);
	if ( p->now - pPeer->timePart > TIMEOLD )
	{
		pPeer->window = min(pPeer->window, FIRSTWINDOW);
	}

	packet.size = 0;
	while ( (pPart = pPeer->pFast) != NULL )
	{
		NeedRoom(p, pPeer, &packet, pPart->size+3);
		Put(&packet, TYPE_FAST, 1);
		Put(&packet, pPart->size, 2);
		PutData(&packet, pPart->data, pPart->size);
		pPeer->pFast = pPart->pNext;
		pPeer->nbFast --;
		free(pPart);
	}

	pPeer->bFull = FALSE;
	for ( pPart=pPeer->pPart ; pPart!=NULL && pPart->number-pPeer->pPart->number<WINDOW ; pPart=pPart->pNext )
	{
		if ( pPart->bWay )  continue;
		if ( pPeer->way + GetCost(pPart) > pPeer->window )
		{
			pPeer->bFull = TRUE;
			break;
		}
		NeedRoom(p, pPeer, &packet, GetCost(pPart));
		Put(&packet, pPart->type, 1);
		Put(&packet, pPart->number, 4);
		Put(&packet, pPart->size, 2);
		PutData(&packet, pPart->data, pPart->size);

		if ( pPeer->way == 0 )  pPeer->timeWay = p->now;
		pPeer->way += GetCost(pPart);
		if ( pPart->number == pPeer->outSent )  pPeer->outSent ++;
		else                                    pPart->bAgain = TRUE;
		pPart->bWay = TRUE;
		pPart->time = p->now;
		pPeer->timePart = p->now;
	}

	// An empty packet tells what has arrived, or that we are still there.
	time = (p->now - pPeer->timeBegin < TIMEBEGIN) ? TIMEALIVEBEGIN : TIMEALIVE;
	if ( pPeer->bAckNow || pPeer->nbAck >= 2 ||
		 (pPeer->nbAck > 0 && p->now - pPeer->timeAck >= TIMEACK) ||
		 p->now - pPeer->timeSent >= time )
	{
		NeedRoom(p, pPeer, &packet, 0);
	}
	if ( packet.size > 0 )
	{
		CountSent(&pPeer->count, packet.size);
		SendPacket(p, p->socket, &pPeer->address, &packet);
	}
}

static BOOL QueueSure(LinkPeer* pPeer, const BYTE* pData, int size)
{
	LinkPart*	pPart;
	BYTE		type = TYPE_PART | PART_FIRST;
	int			part, head;

	if ( pPeer->backlog + size > MAXBACKLOG )  return FALSE;

	do
	{
		head = 0;
		if ( (type & PART_FIRST) && size > MAXPART )  head = 4;
		part = min(size, MAXPART-head);
		if ( part == size )  type |= PART_LAST;

		pPart = NewPart(type, pPeer->outPart, head+part);
		if ( pPart == NULL )  return FALSE;
		if ( head != 0 )
		{
			pPart->data[0] = (BYTE)size;
			pPart->data[1] = (BYTE)(size >> 8);
			pPart->data[2] = (BYTE)(size >> 16);
			pPart->data[3] = (BYTE)(size >> 24);
		}
		if ( part > 0 )  memcpy(pPart->data+head, pData, part);
		pData += part;
		size -= part;
		type = TYPE_PART;

		if ( pPeer->pPart == NULL )  pPeer->pPart = pPart;
		else                         pPeer->pPartLast->pNext = pPart;
		pPeer->pPartLast = pPart;
		pPeer->outPart ++;
		pPeer->backlog += GetCost(pPart);
	}
	while ( size > 0 );
	return TRUE;
}

static BOOL QueueFast(LinkPeer* pPeer, const BYTE* pData, int size)
{
	LinkPart*	pPart;
	LinkPart**	ppNext = &pPeer->pFast;

	if ( pPeer->nbFast >= MAXFASTOUT )	// the oldest one is the least important
	{
		pPart = pPeer->pFast;
		pPeer->pFast = pPart->pNext;
		pPeer->nbFast --;
		free(pPart);
	}
	pPart = NewPart(TYPE_FAST, 0, size);
	if ( pPart == NULL )  return FALSE;
	if ( size > 0 )  memcpy(pPart->data, pData, size);
	while ( *ppNext != NULL )  ppNext = &(*ppNext)->pNext;
	*ppNext = pPart;
	pPeer->nbFast ++;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

// The cookie proves that a guest gets what is sent to his address, without having to remember him.
// Nothing is kept for someone who only writes a wrong address on his packets.

static void GetCookie(LinkData* p, const SOCKADDR_IN* pAddress, DWORD idGuest, DWORD time, DWORD* pCookie)
{
	ULONGLONG	hash;

	hash = Hash(p->secret, ((ULONGLONG)pAddress->sin_addr.s_addr << 32) | pAddress->sin_port,
				((ULONGLONG)idGuest << 32) | time);
	pCookie[0] = (DWORD)hash;
	pCookie[1] = (DWORD)(hash >> 32);
}

static BOOL IsCookie(LinkData* p, const SOCKADDR_IN* pAddress, DWORD idGuest, const DWORD* pCookie)
{
	DWORD	cookie[2];
	DWORD	i;

	for ( i=0 ; i<2 ; i++ )
	{
		GetCookie(p, pAddress, idGuest, p->now/TIMECOOKIE - i, cookie);
		if ( cookie[0] == pCookie[0] && cookie[1] == pCookie[1] )  return TRUE;
	}
	return FALSE;
}

static int FindPeer(LinkData* p, const SOCKADDR_IN* pAddress)
{
	int		i;

	for ( i=1 ; i<LINK_MAXPEER ; i++ )
	{
		if ( p->peer[i].bUsed && IsSameAddress(&p->peer[i].address, pAddress) )  return i;
	}
	return -1;
}

static void SendRefuse(LinkData* p, const SOCKADDR_IN* pAddress, DWORD idGuest, int reason)
{
	LinkPacket	packet;

	Begin(&packet, KIND_REFUSE);
	Put(&packet, idGuest, 4);
	Put(&packet, reason, 1);
	SendPacket(p, p->socket, pAddress, &packet);
}

static void SendWelcome(LinkData* p, int index)
{
	LinkPacket	packet;

	Begin(&packet, KIND_WELCOME);
	Put(&packet, p->peer[index].idGuest, 4);
	Put(&packet, p->peer[index].idHost, 4);
	Put(&packet, index, 1);
	SendPacket(p, p->socket, &p->peer[index].address, &packet);
}

// The host has removed somebody with this address. Without its port, because this is another one each time.

static BOOL IsBanned(LinkData* p, const SOCKADDR_IN* pAddress)
{
	int		i;

	for ( i=0 ; i<p->nbBan ; i++ )
	{
		if ( p->ban[i] == pAddress->sin_addr.s_addr )  return TRUE;
	}
	return FALSE;
}

// Someone wants to come in.

static void ReadJoin(LinkData* p, const SOCKADDR_IN* pFrom, LinkReader* pReader)
{
	LinkPacket	packet;
	LinkEvent*	pEvent;
	DWORD		version, idGuest, cookie[2];
	int			index, reason, i;

	version = Get(pReader, 2);
	idGuest = Get(pReader, 4);
	cookie[0] = Get(pReader, 4);
	cookie[1] = Get(pReader, 4);
	if ( pReader->left < 0 || idGuest == 0 )  return;

	if ( version != LINK_VERSION )
	{
		SendRefuse(p, pFrom, idGuest, LINKEND_VERSION);
		return;
	}

	index = FindPeer(p, pFrom);
	if ( index != -1 && p->peer[index].idGuest == idGuest )		// the welcome was lost
	{
		SendWelcome(p, index);
		return;
	}
	for ( i=0 ; i<MAXGONE ; i++ )
	{
		// A late packet doesn't bring anybody in. If he was refused, he may not know it yet.
		reason = p->gone[i].reason;
		if ( p->gone[i].idGuest != idGuest )  continue;
		if ( reason == LINKEND_FULL || reason == LINKEND_CLOSED )  SendRefuse(p, pFrom, idGuest, reason);
		if ( reason == LINKEND_KICKED && IsBanned(p, pFrom) )
		{
			// The older versions don't expect this reason. They ignore it and ask again: for them, there is another one.
			SendRefuse(p, pFrom, idGuest, LINKEND_KICKED);
			SendRefuse(p, pFrom, idGuest, LINKEND_CLOSED);
		}
		return;
	}

	if ( !IsCookie(p, pFrom, idGuest, cookie) )
	{
		GetCookie(p, pFrom, idGuest, p->now/TIMECOOKIE, cookie);
		Begin(&packet, KIND_COOKIE);
		Put(&packet, idGuest, 4);
		Put(&packet, cookie[0], 4);
		Put(&packet, cookie[1], 4);
		SendPacket(p, p->socket, pFrom, &packet);
		return;
	}

	if ( index == -1 && IsBanned(p, pFrom) )
	{
		AddGone(p, 0, idGuest, LINKEND_KICKED);
		SendRefuse(p, pFrom, idGuest, LINKEND_KICKED);
		return;
	}

	// The program there has begun again, without a goodbye.
	if ( index != -1 )  RemovePeer(p, index, LINKEND_LOST);

	reason = p->bOpen ? LINKEND_FULL : LINKEND_CLOSED;
	for ( i=1 ; i<p->maxPeer && p->bOpen ; i++ )
	{
		if ( p->peer[i].bUsed )  continue;
		reason = LINKEND_NONE;

		// The game must know that the last one with this number has left. The guest will ask again.
		for ( pEvent=p->pEvent ; pEvent!=NULL ; pEvent=pEvent->pNext )
		{
			if ( pEvent->type == LINKEVENT_LEAVE && pEvent->peer == i )  break;
		}
		if ( pEvent != NULL )  continue;

		AddPeer(p, i, pFrom, GetRandomId(), idGuest);
		SendWelcome(p, i);
		return;
	}
	if ( reason != LINKEND_NONE )
	{
		AddGone(p, 0, idGuest, reason);
		SendRefuse(p, pFrom, idGuest, reason);
	}
}

// Is this an address that is only used inside of a network, and never on the internet?

static BOOL IsInside(DWORD address)
{
	DWORD	ip = ntohl(address);

	if ( (ip >> 24) == 127 || (ip >> 24) == 10 )  return TRUE;
	if ( (ip >> 20) == 0xAC1 || (ip >> 16) == 0xC0A8 )  return TRUE;	// 172.16.0.0/12, 192.168.0.0/16
	return (ip >> 16) == 0xA9FE || (ip >> 22) == 0x191;					// 169.254.0.0/16, 100.64.0.0/10
}

// Is this address in the network of this computer? Programs that make one over the internet use addresses
// that don't look like it, but then this computer has a similar one.

static BOOL IsNear(LinkData* p, DWORD address)
{
	int		i;

	if ( IsInside(address) )  return TRUE;
	for ( i=0 ; i<p->nbOwn ; i++ )
	{
		if ( !IsInside(p->own[i]) && (ntohl(address) >> 24) == (ntohl(p->own[i]) >> 24) )  return TRUE;
	}
	return FALSE;
}

// The port may be open to the internet: a stranger who searches there gets no answer.

static void ReadQuery(LinkData* p, const SOCKADDR_IN* pFrom, LinkReader* pReader)
{
	LinkPacket	packet;
	DWORD		version, id, time;

	if ( !p->bOpen || pReader->left < QUERYSIZE-5 )  return;
	if ( !IsNear(p, pFrom->sin_addr.s_addr) )  return;
	version = Get(pReader, 2);
	id = Get(pReader, 4);
	time = Get(pReader, 2);
	if ( version != LINK_VERSION )  return;

	Begin(&packet, KIND_ANSWER);
	Put(&packet, version, 2);
	Put(&packet, id, 4);
	Put(&packet, time, 2);
	Put(&packet, p->idGame, 4);
	Put(&packet, p->infoSize, 1);
	PutData(&packet, p->info, p->infoSize);
	SendPacket(p, p->socket, pFrom, &packet);
}

static void HostRead(LinkData* p, const SOCKADDR_IN* pFrom, LinkReader* pReader)
{
	LinkPeer*	pPeer;
	LinkReader	next;
	DWORD		idHost, idGuest;
	int			size = pReader->left + 4;
	int			kind, index, i, reason;

	kind = Get(pReader, 1);
	if ( kind == KIND_QUERY )  ReadQuery(p, pFrom, pReader);
	if ( kind == KIND_JOIN  )  ReadJoin(p, pFrom, pReader);
	if ( kind != KIND_DATA && kind != KIND_BYE )  return;

	idHost = Get(pReader, 4);
	idGuest = Get(pReader, 4);
	if ( pReader->left < 0 )  return;

	// A guest is known by the two numbers. His address may change during the game: his router can give him
	// another port, or his computer goes to another network. Only a new packet shows where he is now.
	index = FindPeer(p, pFrom);
	for ( i=1 ; i<LINK_MAXPEER ; i++ )
	{
		pPeer = &p->peer[i];
		if ( !pPeer->bUsed || pPeer->idGuest != idGuest )  continue;
		if ( kind == KIND_BYE )
		{
			// A guest who gives up before the welcome doesn't know the number of the host.
			if ( i == index && (idHost == pPeer->idHost || idHost == 0) )  RemovePeer(p, i, LINKEND_LEFT);
			return;
		}
		if ( idHost != pPeer->idHost )  continue;
		next = *pReader;
		if ( i != index && (LONG)(Get(&next, 4) - pPeer->inPacket) > 0 && next.left >= 0 )  pPeer->address = *pFrom;
		CountGot(&pPeer->count, size);
		if ( !ReadData(p, i, pReader) )  EndPeer(p, i, LINKEND_LOST);
		return;
	}
	if ( kind == KIND_BYE )  return;

	// Somebody thinks that he's still connected: our goodbye was lost, or it was to the last game on this port.
	for ( i=1 ; i<LINK_MAXPEER ; i++ )
	{
		if ( p->peer[i].bUsed && p->peer[i].idHost == idHost )  return;
	}
	reason = LINKEND_LEFT;
	for ( i=0 ; i<MAXGONE ; i++ )
	{
		if ( p->gone[i].idHost == idHost && p->gone[i].idGuest == idGuest )  reason = p->gone[i].reason;
	}
	SendBye(p, pFrom, idHost, idGuest, reason, 1);
}

/////////////////////////////////////////////////////////////////////////////

static void SendJoin(LinkData* p)
{
	LinkPacket	packet;

	Begin(&packet, KIND_JOIN);
	Put(&packet, LINK_VERSION, 2);
	Put(&packet, p->idGuest, 4);
	Put(&packet, p->cookie[0], 4);
	Put(&packet, p->cookie[1], 4);
	SendPacket(p, p->socket, &p->host, &packet);
	p->timeTry = p->now;
}

// The host doesn't let us in, or isn't there.

static void EndJoin(LinkData* p, int reason)
{
	p->state = LINK_OFF;
	p->end = reason;
	CloseSocket(p, &p->socket);
}

static void GuestRead(LinkData* p, const SOCKADDR_IN* pFrom, LinkReader* pReader)
{
	LinkPeer*	pPeer = &p->peer[0];
	DWORD		idHost, idGuest, cookie[2];
	int			size = pReader->left + 4;
	int			kind, value;

	if ( !IsSameAddress(pFrom, &p->host) )  return;
	kind = Get(pReader, 1);

	if ( p->state == LINK_JOINED )
	{
		if ( kind != KIND_DATA && kind != KIND_BYE )  return;
		idHost = Get(pReader, 4);
		idGuest = Get(pReader, 4);
		if ( pReader->left < 0 || idHost != pPeer->idHost || idGuest != pPeer->idGuest )  return;
		if ( kind == KIND_DATA )
		{
			CountGot(&pPeer->count, size);
			if ( !ReadData(p, 0, pReader) )  EndPeer(p, 0, LINKEND_LOST);
			return;
		}
		value = Get(pReader, 1);
		if ( pReader->left < 0 )  return;
		if ( value != LINKEND_KICKED && value != LINKEND_LOST )  value = LINKEND_LEFT;
		RemovePeer(p, 0, value);
		return;
	}

	idGuest = Get(pReader, 4);
	if ( idGuest != p->idGuest )  return;

	if ( kind == KIND_COOKIE )
	{
		cookie[0] = Get(pReader, 4);
		cookie[1] = Get(pReader, 4);
		if ( pReader->left < 0 )  return;
		if ( cookie[0] == p->cookie[0] && cookie[1] == p->cookie[1] )  return;
		p->cookie[0] = cookie[0];
		p->cookie[1] = cookie[1];
		SendJoin(p);
	}
	if ( kind == KIND_WELCOME )
	{
		idHost = Get(pReader, 4);
		value = Get(pReader, 1);
		if ( pReader->left < 0 || value < 1 || value >= LINK_MAXPEER )  return;
		p->state = LINK_JOINED;
		p->self = value;
		AddPeer(p, 0, pFrom, idHost, idGuest);
	}
	if ( kind == KIND_REFUSE )
	{
		value = Get(pReader, 1);
		if ( pReader->left < 0 )  return;
		if ( value != LINKEND_VERSION && value != LINKEND_FULL && value != LINKEND_CLOSED && value != LINKEND_KICKED )  return;
		EndJoin(p, value);
	}
}

/////////////////////////////////////////////////////////////////////////////

// The same game can answer from several addresses: that of each network card, and 127.0.0.1 if it's on
// this computer. It keeps the one that is in the list as long as this one answers. Only 127.0.0.1 makes
// place for a better one, and never the other way round.

static void SearchRead(LinkData* p, const SOCKADDR_IN* pFrom, LinkReader* pReader)
{
	LinkGame*	pGame;
	const BYTE*	pInfo;
	DWORD		version, id, idGame;
	int			kind, ping, size, i;

	kind = Get(pReader, 1);
	version = Get(pReader, 2);
	id = Get(pReader, 4);
	ping = (WORD)(p->now - Get(pReader, 2));
	idGame = Get(pReader, 4);
	size = Get(pReader, 1);
	pInfo = GetData(pReader, size);
	if ( pReader->left < 0 || size > LINK_MAXINFO )  return;
	if ( kind != KIND_ANSWER || version != LINK_VERSION || id != p->idSearch || ping > TIMEFOUND )  return;

	for ( i=0 ; i<p->nbGame ; i++ )
	{
		if ( p->game[i].idGame == idGame )  break;
	}
	if ( i == p->nbGame )	// maybe a new game on the same computer, in the place of the old one
	{
		for ( i=0 ; i<p->nbGame ; i++ )
		{
			if ( IsSameAddress(&p->game[i].address, pFrom) )  break;
		}
	}
	if ( i == LINK_MAXFOUND )  return;
	pGame = &p->game[i];
	if ( i == p->nbGame )
	{
		p->nbGame ++;
		ZeroMemory(pGame, sizeof(LinkGame));
	}
	else if ( !IsSameAddress(&pGame->address, pFrom) )
	{
		if ( p->now - pGame->time <= TIMEOTHER &&
			 (!IsLocal(pGame->address.sin_addr.s_addr) || IsLocal(pFrom->sin_addr.s_addr)) )  return;
	}
	pGame->address = *pFrom;
	sprintf(pGame->found.address, "%s:%d", inet_ntoa(pFrom->sin_addr), ntohs(pFrom->sin_port));
	memcpy(pGame->found.info, pInfo, size);
	pGame->found.infoSize = size;
	pGame->found.ping = ping;
	pGame->idGame = idGame;
	pGame->time = p->now;
}

static void SendQuery(LinkData* p, SOCKET s, DWORD ip)
{
	LinkPacket	packet;
	SOCKADDR_IN	address;

	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(ip);
	address.sin_port = htons((u_short)p->searchPort);

	Begin(&packet, KIND_QUERY);
	Put(&packet, LINK_VERSION, 2);
	Put(&packet, p->idSearch, 4);
	Put(&packet, p->now, 2);
	while ( packet.size < QUERYSIZE )  Put(&packet, 0, 1);
	SendPacket(p, s, &address, &packet);
}

static void SearchUpdate(LinkData* p)
{
	int		i;

	if ( p->nbSearch == 0 )  return;

	for ( i=0 ; i<p->nbGame ; i++ )
	{
		if ( p->now - p->game[i].time <= TIMEFOUND )  continue;
		p->nbGame --;
		memmove(&p->game[i], &p->game[i+1], (p->nbGame-i) * sizeof(LinkGame));
		i --;
	}

	if ( p->now - p->timeQuery < TIMEQUERY )  return;
	p->timeQuery = p->now;

	// Another game on this computer.
	SendQuery(p, p->search[0], INADDR_LOOPBACK);
	if ( p->bSearchLocal )  return;

	// Without an address, Windows uses only one of the network cards, and not always the right one.
	for ( i=0 ; i<p->nbSearch ; i++ )  SendQuery(p, p->search[i], INADDR_BROADCAST);
}

/////////////////////////////////////////////////////////////////////////////

CLink::CLink()
{
	WSADATA	data;

	m_p = (LinkData*)calloc(1, sizeof(LinkData));
	if ( m_p == NULL )  return;
	m_p->bWinsock = (WSAStartup(MAKEWORD(1,1), &data) == 0);
	m_p->socket = INVALID_SOCKET;
	m_p->query = INVALID_SOCKET;
	m_p->bOpen = TRUE;
	m_p->clock = GetTime();
}

CLink::~CLink()
{
	if ( m_p == NULL )  return;
	Close();
	SearchStop();
	if ( m_p->bWinsock )  WSACleanup();
	free(m_p);
}

BOOL CLink::Host(int port, int maxPeer, BOOL bLocal, int searchPort)
{
	LinkData*	p = m_p;

	if ( p == NULL )  return FALSE;
	Close();
	p->end = LINKEND_NONE;
	if ( port > 0 && port <= 0xFFFF )  p->socket = OpenSocket(GetBindAddress(bLocal), port, FALSE);
	if ( p->socket == INVALID_SOCKET )
	{
		p->end = LINKEND_SOCKET;
		return FALSE;
	}
	// Another game on this computer can already have this one. Then the others must know the address.
	if ( searchPort > 0 && searchPort <= 0xFFFF && searchPort != port )  p->query = OpenSocket(GetBindAddress(bLocal), searchPort, FALSE);
	p->state = LINK_HOSTING;
	p->maxPeer = min(max(maxPeer, 1), LINK_MAXPEER);
	p->bOpen = TRUE;
	p->idGame = GetRandomId();
	p->nbOwn = bLocal ? 0 : GetOwnAddresses(p->own, MAXCARD);
	GetRandom(p->secret, sizeof(p->secret));
	ZeroMemory(p->gone, sizeof(p->gone));
	p->nbBan = 0;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

// The letters of a code: those that look like a number are missing.

static const char	table_code[33] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

// The last letter of a code is chosen so that this is 0 for all of them. With one wrong letter, or two that
// have changed places, it's never 0. The multiplication by 2 is one without carry (x^5 = x^2 + 1).

static int CodeCheck(const int* pCode, int nb)
{
	int		check = 0;

	while ( nb -- > 0 )
	{
		check <<= 1;
		if ( check & 32 )  check ^= 0x25;
		check ^= *pCode++;
	}
	return check;
}

void LinkWriteCode(char* pText, DWORD ip, int port)
{
	ULONGLONG	value = ntohl(ip);
	int			code[12];
	int			nb = 8;
	int			i;

	if ( port >= LINK_PORT && port < LINK_PORT+LINK_NBPORT )
	{
		value = (value << 3) | (port-LINK_PORT);
	}
	else
	{
		value = (value << 16) | (port & 0xFFFF);
		nb = 12;
	}
	for ( i=nb-2 ; i>=0 ; i-- )
	{
		code[i] = (int)(value & 31);
		value >>= 5;
	}
	code[nb-1] = 0;
	code[nb-1] = CodeCheck(code, nb);

	for ( i=0 ; i<nb ; i++ )
	{
		if ( i > 0 && i%4 == 0 )  *pText++ = '-';
		*pText++ = table_code[code[i]];
	}
	*pText = 0;
}

// Small letters are as good as large ones, and it doesn't matter where there are spaces and dashes.

BOOL LinkReadCode(const char* pText, DWORD* pIp, int* pPort)
{
	ULONGLONG	value = 0;
	const char*	pFound;
	int			code[12];
	int			nb = 0, i;
	char		c;

	while ( (c = *pText++) != 0 )
	{
		if ( c == ' ' || c == '-' )  continue;
		if ( c >= 'a' && c <= 'z' )  c -= 'a'-'A';
		if ( c == 'O' )  c = '0';
		if ( c == 'I' || c == 'L' )  c = '1';
		pFound = strchr(table_code, c);
		if ( pFound == NULL || nb == 12 )  return FALSE;
		code[nb++] = (int)(pFound - table_code);
	}
	if ( (nb != 8 && nb != 12) || CodeCheck(code, nb) != 0 )  return FALSE;

	for ( i=0 ; i<nb-1 ; i++ )  value = (value << 5) | code[i];
	if ( nb == 8 )
	{
		*pPort = LINK_PORT + (int)(value & 7);
		value >>= 3;
	}
	else
	{
		*pPort = (int)(value & 0xFFFF);
		value >>= 16;
		if ( *pPort == 0 || (value >> 32) != 0 )  return FALSE;
	}
	*pIp = htonl((DWORD)value);
	return TRUE;
}

// Finds the address for "address", "address:port" or a code.

static BOOL ReadAddress(const char* pText, SOCKADDR_IN* pAddress)
{
	char		text[256];
	char*		pPort;
	HOSTENT*	pHost;
	DWORD		address;
	int			port = LINK_PORT;
	int			size, nbDots, i;

	if ( pText == NULL )  return FALSE;
	while ( *pText == ' ' )  pText ++;
	size = (int)strlen(pText);
	while ( size > 0 && (BYTE)pText[size-1] <= ' ' )  size --;		// it may have been pasted
	if ( size >= sizeof(text) )  return FALSE;
	memcpy(text, pText, size);
	text[size] = 0;

	pPort = strchr(text, ':');
	if ( pPort != NULL )
	{
		*pPort++ = 0;
		size = (int)strlen(pPort);
		if ( size < 1 || size > 5 || (int)strspn(pPort, "0123456789") != size )  return FALSE;
		port = atoi(pPort);
		if ( port < 1 || port > 0xFFFF )  return FALSE;
	}
	if ( text[0] == 0 )  return FALSE;

	if ( pPort == NULL && LinkReadCode(text, &address, &port) )
	{
		// it is one
	}
	else if ( pPort == NULL && (size == 9 || (size == 14 && text[9] == '-')) && text[4] == '-' )
	{
		return FALSE;	// a code with a mistake: to look for a computer with this name would take a long time
	}
	else if ( text[strspn(text, "0123456789.")] == 0 )
	{
		for ( i=0, nbDots=0 ; text[i]!=0 ; i++ )  nbDots += (text[i] == '.');
		address = inet_addr(text);
		if ( nbDots != 3 || address == INADDR_NONE )  return FALSE;
	}
	else	// a name: this is the only thing that can take some time
	{
		pHost = gethostbyname(text);
		if ( pHost == NULL || pHost->h_addrtype != AF_INET || pHost->h_addr_list[0] == NULL )  return FALSE;
		memcpy(&address, pHost->h_addr_list[0], 4);
	}
	if ( address == 0 || ntohl(address) >= 0xE0000000 )  return FALSE;	// not one computer

	ZeroMemory(pAddress, sizeof(SOCKADDR_IN));
	pAddress->sin_family = AF_INET;
	pAddress->sin_addr.s_addr = address;
	pAddress->sin_port = htons((u_short)port);
	return TRUE;
}

BOOL CLink::Join(const char* pAddress, BOOL bLocal)
{
	LinkData*	p = m_p;

	if ( p == NULL )  return FALSE;
	Close();
	p->end = LINKEND_NONE;
	if ( !p->bWinsock )
	{
		p->end = LINKEND_SOCKET;
		return FALSE;
	}
	if ( !ReadAddress(pAddress, &p->host) || (bLocal && !IsLocal(p->host.sin_addr.s_addr)) )
	{
		p->end = LINKEND_ADDRESS;
		return FALSE;
	}
	p->socket = OpenSocket(GetBindAddress(bLocal), 0, FALSE);
	if ( p->socket == INVALID_SOCKET )
	{
		p->end = LINKEND_SOCKET;
		return FALSE;
	}
	p->state = LINK_JOINING;
	p->idGuest = GetRandomId();
	p->cookie[0] = p->cookie[1] = 0;
	p->timeJoin = p->now;
	p->timeTry = p->now - TIMERETRY;
	return TRUE;
}

// What was sent just before has one chance to arrive.

void CLink::Close()
{
	LinkData*	p = m_p;
	LinkPeer*	pPeer;
	int			i;

	if ( p == NULL )  return;
	for ( i=0 ; i<LINK_MAXPEER ; i++ )
	{
		pPeer = &p->peer[i];
		if ( !pPeer->bUsed )  continue;
		SendPeer(p, pPeer);
		SendBye(p, &pPeer->address, pPeer->idHost, pPeer->idGuest, LINKEND_LEFT, NBBYE);
		FreePeer(pPeer);
	}
	if ( p->state == LINK_JOINING && (p->cookie[0] | p->cookie[1]) != 0 )	// maybe we are already in
	{
		SendBye(p, &p->host, 0, p->idGuest, LINKEND_LEFT, NBBYE);
	}
	CloseSocket(p, &p->socket);
	CloseSocket(p, &p->query);
	FreeEvents(p);
	p->state = LINK_OFF;
}

void CLink::Update()
{
	LinkData*	p = m_p;
	SOCKADDR_IN	from;
	BYTE		buffer[MAXPACKET];
	LinkReader	reader;
	DWORD		time, gap;
	int			nb, i;

	if ( p == NULL )  return;

	time = GetTime();
	gap = time - p->clock;
	p->clock = time;
	p->bStop = (gap > TIMESTOP);
	p->now += p->bStop ? TIMESTOPPED : gap;
	if ( p->bStop )
	{
		p->timeStop = p->now;
		for ( i=0 ; i<LINK_MAXPEER ; i++ )  p->peer[i].bStamp = FALSE;	// we don't know how long they have waited here
	}

	SendDelayed(p);

	// First what has arrived, so nobody is thought to be lost because of our own stop.
	nb = 0;
	while ( ReadPacket(p, p->socket, &from, buffer, &reader, &nb) )
	{
		CountGot(&p->count, reader.left+4);
		if ( p->state == LINK_HOSTING )  HostRead(p, &from, &reader);
		else                             GuestRead(p, &from, &reader);
	}
	nb = 0;
	while ( ReadPacket(NULL, p->query, &from, buffer, &reader, &nb) )
	{
		CountGot(&p->count, reader.left+4);
		if ( Get(&reader, 1) == KIND_QUERY )  ReadQuery(p, &from, &reader);
	}
	nb = 0;
	for ( i=0 ; i<p->nbSearch ; i++ )
	{
		while ( ReadPacket(NULL, p->search[i], &from, buffer, &reader, &nb) )  SearchRead(p, &from, &reader);
	}
	SearchUpdate(p);

	if ( p->state == LINK_JOINING )
	{
		if ( p->now - p->timeJoin >= TIMEJOIN )        EndJoin(p, LINKEND_NOANSWER);
		else if ( p->now - p->timeTry >= TIMERETRY )   SendJoin(p);
	}

	time = p->now - p->timeCount;
	if ( time >= 1000 )
	{
		p->timeCount = p->now;
		CountSecond(&p->count, time, 0);
		for ( i=0 ; i<LINK_MAXPEER ; i++ )
		{
			if ( p->peer[i].bUsed )  CountSecond(&p->peer[i].count, time, p->peer[i].inPacket);
		}
	}

	for ( i=0 ; i<LINK_MAXPEER ; i++ )
	{
		if ( !p->peer[i].bUsed )  continue;
		if ( p->now - p->peer[i].timeHeard >= TIMELOST )  EndPeer(p, i, LINKEND_LOST);
		else                                              SendPeer(p, &p->peer[i]);
	}
}

/////////////////////////////////////////////////////////////////////////////

int CLink::GetState()
{
	return (m_p == NULL) ? LINK_OFF : m_p->state;
}

int CLink::GetEnd()
{
	return (m_p == NULL) ? LINKEND_SOCKET : m_p->end;
}

int CLink::GetSelf()
{
	if ( GetState() == LINK_HOSTING )  return 0;
	if ( GetState() == LINK_JOINED  )  return m_p->self;
	return -1;
}

BOOL CLink::IsPeer(int peer)
{
	return m_p != NULL && peer >= 0 && peer < LINK_MAXPEER && m_p->peer[peer].bUsed;
}

int CLink::GetBacklog(int peer)
{
	return (IsPeer(peer)) ? m_p->peer[peer].backlog : 0;
}

int CLink::GetPing(int peer)
{
	if ( !IsPeer(peer) || !m_p->peer[peer].bPing )  return -1;
	return (int)(m_p->peer[peer].ping + 0.5);
}

BOOL CLink::GetTraffic(int peer, LinkTraffic* pTraffic)
{
	ZeroMemory(pTraffic, sizeof(LinkTraffic));
	if ( m_p == NULL || (peer != -1 && !IsPeer(peer)) )  return FALSE;
	*pTraffic = (peer == -1) ? m_p->count.last : m_p->peer[peer].count.last;
	return TRUE;
}

BOOL CLink::Send(int peer, const void* pData, int size, BOOL bSure)
{
	int		i;
	BOOL	bOK = TRUE;

	if ( GetState() != LINK_HOSTING && GetState() != LINK_JOINED )  return FALSE;
	if ( peer != -1 && !IsPeer(peer) )  return FALSE;
	if ( size < 0 || size > (bSure ? LINK_MAXSURE : LINK_MAXFAST) || (size > 0 && pData == NULL) )  return FALSE;

	for ( i=0 ; i<LINK_MAXPEER ; i++ )
	{
		if ( !m_p->peer[i].bUsed || (peer != -1 && peer != i) )  continue;
		if ( !bSure )
		{
			if ( !QueueFast(&m_p->peer[i], (const BYTE*)pData, size) )  bOK = FALSE;
		}
		else if ( !QueueSure(&m_p->peer[i], (const BYTE*)pData, size) )
		{
			// Without this message, all others would be wrong.
			EndPeer(m_p, i, LINKEND_LOST);
			bOK = FALSE;
		}
	}
	return bOK;
}

int CLink::Receive(int* pPeer, void* pData, int* pSize)
{
	LinkEvent*	pEvent;
	int			room, type;

	room = (pSize == NULL || pData == NULL) ? 0 : max(*pSize, 0);
	if ( pSize != NULL )  *pSize = 0;
	if ( m_p == NULL || m_p->pEvent == NULL )  return LINKEVENT_NONE;

	pEvent = m_p->pEvent;
	m_p->pEvent = pEvent->pNext;
	if ( m_p->pEvent == NULL )  m_p->pEventLast = NULL;

	type = pEvent->type;
	if ( type == LINKEVENT_SURE )  m_p->peer[pEvent->peer].queued -= pEvent->size + EVENTCOST;
	if ( type == LINKEVENT_FAST )  m_p->peer[pEvent->peer].nbFastQueued --;

	// Never tells more than what was copied, so a message that is too long can't do any harm.
	room = min(room, pEvent->size);
	if ( room > 0 )  memcpy(pData, pEvent->data, room);
	if ( pSize != NULL )  *pSize = room;
	if ( pPeer != NULL )  *pPeer = pEvent->peer;
	free(pEvent);
	return type;
}

void CLink::SetOpen(BOOL bOpen)
{
	if ( m_p != NULL )  m_p->bOpen = bOpen;
}

void CLink::SetInfo(const void* pInfo, int size)
{
	if ( m_p == NULL )  return;
	m_p->infoSize = (pInfo == NULL) ? 0 : min(max(size, 0), LINK_MAXINFO);
	if ( m_p->infoSize > 0 )  memcpy(m_p->info, pInfo, m_p->infoSize);
}

void CLink::SendOutside(DWORD ip, int port, const void* pData, int size)
{
	SOCKADDR_IN	address;

	if ( GetState() != LINK_HOSTING )  return;
	ZeroMemory(&address, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = ip;
	address.sin_port = htons((u_short)port);
	SendNow(m_p->socket, &address, (const BYTE*)pData, size);
}

int CLink::ReceiveOutside(DWORD* pIp, int* pPort, void* pData, int max)
{
	LinkOutside*	pOut;
	int				size;

	if ( m_p == NULL || m_p->nbOutside == 0 )  return 0;
	pOut = &m_p->outside[0];
	*pIp = pOut->from.sin_addr.s_addr;
	*pPort = ntohs(pOut->from.sin_port);
	size = min(pOut->size, max);
	memcpy(pData, pOut->data, size);
	m_p->nbOutside --;
	memmove(pOut, pOut+1, m_p->nbOutside*sizeof(LinkOutside));
	return size;
}

void CLink::Kick(int peer)
{
	if ( GetState() == LINK_HOSTING && IsPeer(peer) )  EndPeer(m_p, peer, LINKEND_KICKED);
}

void CLink::Ban(int peer)
{
	LinkData*	p = m_p;

	if ( GetState() != LINK_HOSTING || !IsPeer(peer) )  return;
	if ( !IsBanned(p, &p->peer[peer].address) )
	{
		memmove(&p->ban[1], &p->ban[0], (MAXBAN-1) * sizeof(DWORD));
		p->ban[0] = p->peer[peer].address.sin_addr.s_addr;
		p->nbBan = min(p->nbBan+1, MAXBAN);
	}
	EndPeer(p, peer, LINKEND_KICKED);
}

void CLink::Unban()
{
	if ( m_p != NULL )  m_p->nbBan = 0;
}

/////////////////////////////////////////////////////////////////////////////

BOOL CLink::SearchStart(int port, BOOL bLocal)
{
	LinkData*	p = m_p;
	DWORD		card[MAXCARD];
	SOCKET		s;
	int			nb, i;

	if ( p == NULL || port <= 0 || port > 0xFFFF )  return FALSE;
	SearchStop();
	s = OpenSocket(GetBindAddress(bLocal), 0, !bLocal);
	if ( s == INVALID_SOCKET )  return FALSE;
	p->search[p->nbSearch++] = s;

	nb = bLocal ? 0 : GetOwnAddresses(card, MAXCARD);
	for ( i=0 ; i<nb ; i++ )
	{
		s = OpenSocket(card[i], 0, TRUE);
		if ( s != INVALID_SOCKET )  p->search[p->nbSearch++] = s;
	}

	p->searchPort = port;
	p->bSearchLocal = bLocal;
	p->idSearch = GetRandomId();
	p->timeQuery = p->now - TIMEQUERY;
	return TRUE;
}

void CLink::SearchStop()
{
	if ( m_p == NULL )  return;
	while ( m_p->nbSearch > 0 )  CloseSocket(m_p, &m_p->search[--m_p->nbSearch]);
	m_p->nbGame = 0;
}

int CLink::GetNbFound()
{
	return (m_p == NULL) ? 0 : m_p->nbGame;
}

BOOL CLink::GetFound(int index, LinkFound* pFound)
{
	if ( index < 0 || index >= GetNbFound() )  return FALSE;
	*pFound = m_p->game[index].found;
	return TRUE;
}

int CLink::GetAddresses(char (*pList)[32], int max)
{
	DWORD	list[LINK_MAXFOUND];
	IN_ADDR	address;
	int		nb, i;

	if ( m_p == NULL )  return 0;
	nb = GetOwnAddresses(list, min(max, LINK_MAXFOUND));
	for ( i=0 ; i<nb ; i++ )
	{
		address.s_addr = list[i];
		strcpy(pList[i], inet_ntoa(address));
	}
	return nb;
}

void CLink::SetTrouble(int delay, int jitter, int loss, int twice)
{
	if ( m_p == NULL )  return;
	m_p->delay = min(max(delay, 0), 60000);
	m_p->jitter = min(max(jitter, 0), 60000);
	m_p->loss = loss;
	m_p->twice = twice;
}
