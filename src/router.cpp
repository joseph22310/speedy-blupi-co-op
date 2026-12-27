// Router.cpp
//

#include <windows.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "router.h"

// How it goes with UPnP: a question to all devices in the network (SSDP) finds the router, which answers with
// the address of a description. This one contains the address of the service that opens the ports, and all
// orders to it are small XML texts over HTTP. NAT-PMP only needs a few bytes, but fewer routers know it.
//
// Nothing that arrives is trusted: only the device that answers may be asked for its description, all texts
// have a largest size, and every step ends after some time.

#define SSDP_ADDRESS	0xEFFFFFFA		// 239.255.255.250, all devices with UPnP
#define SSDP_PORT		1900
#define PMP_PORT		5351
#define NOBODY			0xC0000201		// 192.0.2.1 belongs to nobody. Is only used to find the way to the internet

#define MYNAME			"Speedy Blupi"	// what the router shows in its list of open ports

// Times in milliseconds.

#define TIMESEARCH		2500			// for the answers of the devices
#define TIMEHTTP		4000
#define TIMECLOSE		2000			// to close a port, also when the game ends
#define TIMERENEW		(20*60*1000)
#define TIMERETRY		(60*1000)
#define MAXRETRY		40				// after this, the router has closed the port
#define TIMELEASE		3600			// seconds: the router closes the port then, if we don't ask again

#define NBPORT			8				// ports to try, if other computers already have the first ones
#define MAXHTTP			200000
#define MAXPATH			300
#define MAXSERVICE		4
#define MAXDEVICE		8

enum
{
	DOOR_NONE,
	DOOR_UPNP,
	DOOR_PMP
};

typedef struct							// a port that is open in the router
{
	int		kind;
	DWORD	router;						// all addresses are in the order of the network
	DWORD	own;						// this computer, as the router sees it
	int		port;						// here
	int		outPort;					// the same port on the other side of the router
	int		httpPort;
	char	path[MAXPATH];
	char	service[100];
}
Door;

struct RouterData
{
	CRITICAL_SECTION	lock;
	HANDLE			hThread;
	HANDLE			hChange;			// the game wants something else

	int				port;				// that must be open, or 0
	BOOL			bEnd;
	volatile LONG	order;				// is a new number each time that the game wants something else
	volatile LONG	job;				// what the thread works on. 0: nothing can stop this

	int				state;
	DWORD			address;
	int				outPort;
};

/////////////////////////////////////////////////////////////////////////////

// Is the thread working on something that the game doesn't want any more?

static BOOL IsOver(RouterData* p)
{
	return p->job != 0 && p->job != p->order;
}

// Waits until the socket is ready. limit is a time of GetTickCount.

static BOOL WaitSocket(RouterData* p, SOCKET s, BOOL bWrite, DWORD limit)
{
	fd_set	set, error;
	TIMEVAL	time;
	int		left, nb;

	while ( !IsOver(p) )
	{
		left = (int)(limit - GetTickCount());
		if ( left <= 0 )  break;

		FD_ZERO(&set);
		FD_SET(s, &set);
		FD_ZERO(&error);
		FD_SET(s, &error);
		time.tv_sec = 0;
		time.tv_usec = min(left, 50) * 1000;
		nb = select(0, bWrite ? NULL : &set, bWrite ? &set : NULL, &error, &time);
		if ( nb == SOCKET_ERROR || FD_ISSET(s, &error) )  break;
		if ( nb > 0 )  return TRUE;
	}
	return FALSE;
}

static void SetAddress(SOCKADDR_IN* pAddress, DWORD ip, int port)
{
	ZeroMemory(pAddress, sizeof(SOCKADDR_IN));
	pAddress->sin_family = AF_INET;
	pAddress->sin_addr.s_addr = ip;
	pAddress->sin_port = htons((u_short)port);
}

static SOCKET OpenSocket(int type)
{
	SOCKET	s = socket(AF_INET, type, 0);
	u_long	bNoWait = 1;

	if ( s != INVALID_SOCKET )  ioctlsocket(s, FIONBIO, &bNoWait);
	return s;
}

// Returns the address of this computer that is used to go to this one, or 0. Nothing is sent for this.

static DWORD GetOwnAddress(DWORD ip)
{
	SOCKADDR_IN	address;
	SOCKET		s = OpenSocket(SOCK_DGRAM);
	int			size = sizeof(address);
	DWORD		own = 0;

	if ( s == INVALID_SOCKET )  return 0;
	SetAddress(&address, ip, 9);
	if ( connect(s, (const SOCKADDR*)&address, sizeof(address)) == 0 &&
		 getsockname(s, (SOCKADDR*)&address, &size) == 0 )  own = address.sin_addr.s_addr;
	closesocket(s);
	return own;
}

// Returns the address of the router, or 0 if there is none on the way to the internet.

static DWORD GetRouter()
{
	typedef struct { DWORD dest, mask, policy, next, others[10]; } ROUTE;	// MIB_IPFORWARDROW
	typedef DWORD (WINAPI* GETBESTROUTE)(DWORD, DWORD, ROUTE*);

	char			name[MAX_PATH+20];
	HMODULE			hLib;
	GETBESTROUTE	pGetBestRoute;
	ROUTE			route;
	DWORD			router = 0;

	if ( GetSystemDirectory(name, MAX_PATH) == 0 )  return 0;
	strcat(name, "\\iphlpapi.dll");
	hLib = LoadLibrary(name);
	if ( hLib == NULL )  return 0;
	pGetBestRoute = (GETBESTROUTE)GetProcAddress(hLib, "GetBestRoute");
	if ( pGetBestRoute != NULL && pGetBestRoute(htonl(NOBODY), 0, &route) == 0 )  router = route.next;
	FreeLibrary(hLib);

	if ( router == htonl(NOBODY) || router == GetOwnAddress(htonl(NOBODY)) )  return 0;
	return router;
}

// Can this address be reached from everywhere? Many providers don't have enough of them: their customers
// share one, and get an address that is only good in the network of the provider.

static BOOL IsPublic(DWORD ip)
{
	ip = ntohl(ip);
	if ( (ip >> 24) ==   0 || (ip >> 24) == 10 || (ip >> 24) == 127 )  return FALSE;
	if ( (ip >> 20) == 0xAC1 )  return FALSE;	// 172.16.0.0/12
	if ( (ip >> 16) == 0xC0A8 )  return FALSE;	// 192.168.0.0/16
	if ( (ip >> 16) == 0xA9FE )  return FALSE;	// 169.254.0.0/16
	if ( (ip >> 22) == 0x191 )  return FALSE;	// 100.64.0.0/10
	return ip < 0xE0000000;
}

BOOL RouterIsPublic(DWORD ip)
{
	return IsPublic(ip);
}

/////////////////////////////////////////////////////////////////////////////
// Texts

// Finds a line of the head of an answer, like "Location: http://...".

static BOOL GetHead(const char* pText, const char* pName, char* pValue, int size)
{
	int		len = (int)strlen(pName), i;

	while ( (pText = strchr(pText, '\n')) != NULL )
	{
		pText ++;
		if ( *pText == '\r' || *pText == '\n' )  return FALSE;	// the end of the head
		if ( _strnicmp(pText, pName, len) != 0 || pText[len] != ':' )  continue;

		pText += len+1;
		while ( *pText == ' ' || *pText == '\t' )  pText ++;
		for ( i=0 ; (BYTE)pText[i]>=' ' ; i++ )
		{
			if ( i >= size-1 )  return FALSE;
			pValue[i] = pText[i];
		}
		while ( i > 0 && pValue[i-1] == ' ' )  i --;
		pValue[i] = 0;
		return TRUE;
	}
	return FALSE;
}

// Finds the text between <name> and </name>.

static BOOL GetTag(const char* pText, const char* pEnd, const char* pName, char* pValue, int size)
{
	const char*	pPrefix;
	int			len = (int)strlen(pName), i;

	while ( (pText = strchr(pText, '<')) != NULL && pText < pEnd )
	{
		pText ++;
		pPrefix = pText + strcspn(pText, ":/<> \t\r\n");
		if ( *pPrefix == ':' )  pText = pPrefix+1;
		if ( strncmp(pText, pName, len) != 0 )  continue;
		if ( pText[len] != '>' && (BYTE)pText[len] > ' ' )  continue;

		pText = strchr(pText, '>');
		if ( pText == NULL )  return FALSE;
		pText ++;
		while ( *pText != 0 && (BYTE)*pText <= ' ' )  pText ++;
		for ( i=0 ; pText<pEnd && *pText!=0 && *pText!='<' ; i++ )
		{
			if ( i >= size-1 )  return FALSE;
			pValue[i] = *pText++;
			if ( pValue[i] == '&' && strncmp(pText, "amp;", 4) == 0 )  pText += 4;
		}
		while ( i > 0 && (BYTE)pValue[i-1] <= ' ' )  i --;
		pValue[i] = 0;
		return TRUE;
	}
	return FALSE;
}

static BOOL GetNumber(const char* pText, int* pNumber)
{
	int		size = (int)strlen(pText);

	if ( size < 1 || size > 9 || (int)strspn(pText, "0123456789") != size )  return FALSE;
	*pNumber = atoi(pText);
	return TRUE;
}

// Reads "192.168.1.1".

static BOOL GetAddress(const char* pText, DWORD* pIp)
{
	int		i, nbDots = 0;

	if ( pText[0] == 0 || pText[strspn(pText, "0123456789.")] != 0 )  return FALSE;
	for ( i=0 ; pText[i]!=0 ; i++ )  nbDots += (pText[i] == '.');
	if ( nbDots != 3 )  return FALSE;
	*pIp = inet_addr(pText);
	return *pIp != INADDR_NONE;
}

// A path becomes a part of a question: nothing in it may end the line.

static BOOL IsPath(const char* pPath)
{
	int		i;

	for ( i=0 ; pPath[i]!=0 ; i++ )
	{
		if ( (BYTE)pPath[i] <= ' ' || (BYTE)pPath[i] >= 0x7F )  return FALSE;
	}
	return pPath[0] == '/' && i < MAXPATH;
}

// Reads "http://192.168.1.1:5000/path". A name instead of the numbers isn't possible.

static BOOL ReadUrl(const char* pUrl, DWORD* pIp, int* pPort, char* pPath)
{
	char	text[32];
	char*	pNumber;
	int		len;

	if ( _strnicmp(pUrl, "http://", 7) != 0 )  return FALSE;
	pUrl += 7;
	len = (int)strcspn(pUrl, "/");
	if ( len >= sizeof(text) )  return FALSE;
	memcpy(text, pUrl, len);
	text[len] = 0;
	pUrl += len;

	*pPort = 80;
	pNumber = strchr(text, ':');
	if ( pNumber != NULL )
	{
		*pNumber++ = 0;
		if ( !GetNumber(pNumber, pPort) || *pPort < 1 || *pPort > 0xFFFF )  return FALSE;
	}
	if ( !GetAddress(text, pIp) )  return FALSE;

	if ( *pUrl == 0 )  pUrl = "/";
	if ( !IsPath(pUrl) )  return FALSE;
	strcpy(pPath, pUrl);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// HTTP

// Puts the pieces of an answer together that comes in several ones.

static void JoinChunks(char* pText)
{
	char*	pFrom = pText;
	char*	pNext;
	int		left = (int)strlen(pText);
	int		size;

	while ( TRUE )
	{
		size = (int)strtoul(pFrom, &pNext, 16);
		if ( pNext == pFrom || size <= 0 )  break;
		pNext = strchr(pNext, '\n');
		if ( pNext == NULL )  break;
		pNext ++;
		left -= (int)(pNext - pFrom);
		size = min(size, left);
		memmove(pText, pNext, size);
		pText += size;
		pFrom = pNext + size;
		left -= size;
		pFrom += strspn(pFrom, "\r\n");
		left = (int)strlen(pFrom);
	}
	*pText = 0;
}

// Is all here? If not, more comes until the router closes the connection.

static BOOL IsComplete(const char* pText, int size)
{
	const char*	pBody = strstr(pText, "\r\n\r\n");
	char		value[32];
	int			length;

	if ( pBody == NULL )  return FALSE;
	pBody += 4;
	if ( GetHead(pText, "Content-Length", value, sizeof(value)) && GetNumber(value, &length) )
	{
		return size - (int)(pBody - pText) >= length;
	}
	if ( GetHead(pText, "Transfer-Encoding", value, sizeof(value)) && _stricmp(value, "chunked") == 0 )
	{
		return size - (int)(pBody - pText) >= 5 && strcmp(pText+size-5, "0\r\n\r\n") == 0;
	}
	return FALSE;
}

// Sends a question and returns the text of the answer, that must be freed, or NULL. *pStatus = 200 if all is well.

static char* AskHttp(RouterData* p, DWORD ip, int port, const char* pQuestion, int time, int* pStatus)
{
	SOCKADDR_IN	address;
	SOCKET		s;
	DWORD		limit = GetTickCount() + time;
	char		value[32];
	char*		pText = NULL;
	char*		pNew;
	char*		pBody;
	int			sent = 0, size = 0, room = 0;
	int			toSend = (int)strlen(pQuestion);
	int			nb;

	*pStatus = 0;
	s = OpenSocket(SOCK_STREAM);
	if ( s == INVALID_SOCKET )  return NULL;
	SetAddress(&address, ip, port);
	if ( connect(s, (const SOCKADDR*)&address, sizeof(address)) != 0 &&
		 (WSAGetLastError() != WSAEWOULDBLOCK || !WaitSocket(p, s, TRUE, limit)) )
	{
		closesocket(s);
		return NULL;
	}

	while ( sent < toSend )
	{
		nb = send(s, pQuestion+sent, toSend-sent, 0);
		if ( nb > 0 )  sent += nb;
		else if ( WSAGetLastError() != WSAEWOULDBLOCK || !WaitSocket(p, s, TRUE, limit) )  break;
	}

	while ( sent == toSend && size < MAXHTTP )
	{
		if ( size+1 >= room )
		{
			room += 8000;
			pNew = (char*)realloc(pText, room);
			if ( pNew == NULL )  break;
			pText = pNew;
		}
		nb = recv(s, pText+size, room-size-1, 0);
		if ( nb == SOCKET_ERROR )
		{
			if ( WSAGetLastError() != WSAEWOULDBLOCK || !WaitSocket(p, s, FALSE, limit) )  break;
			continue;
		}
		if ( nb == 0 )  break;	// that was all
		size += nb;
		pText[size] = 0;
		if ( IsComplete(pText, size) )  break;
	}
	closesocket(s);

	// "HTTP/1.1 200 OK", the head, an empty line, and then the text.
	if ( pText == NULL || size < 12 || strncmp(pText, "HTTP/1.", 7) != 0 ||
		 (pBody = strstr(pText, "\r\n\r\n")) == NULL )
	{
		free(pText);
		return NULL;
	}
	*pStatus = atoi(pText+9);
	pBody += 4;
	if ( GetHead(pText, "Transfer-Encoding", value, sizeof(value)) && _stricmp(value, "chunked") == 0 )  JoinChunks(pBody);
	memmove(pText, pBody, strlen(pBody)+1);
	return pText;
}

/////////////////////////////////////////////////////////////////////////////
// UPnP

// Gives an order to the router. *pError: 0 = done, -1 = no answer, or the number of the error.
// Returns the text of the answer if it's done, that must be freed.

static char* AskService(RouterData* p, const Door* pDoor, const char* pAction, const char* pArgs, int time, int* pError)
{
	char	question[3000], body[2000], value[32];
	char*	pText;
	int		status;

	*pError = -1;
	if ( strlen(pArgs) > 1000 )  return NULL;
	sprintf(body,
		"<?xml version=\"1.0\"?>\r\n"
		"<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
		"s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
		"<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
		pAction, pDoor->service, pArgs, pAction);
	sprintf(question,
		"POST %s HTTP/1.1\r\n"
		"Host: %s:%d\r\n"
		"Content-Type: text/xml; charset=\"utf-8\"\r\n"
		"Content-Length: %d\r\n"
		"SOAPAction: \"%s#%s\"\r\n"
		"Connection: close\r\n\r\n%s",
		pDoor->path, inet_ntoa(*(IN_ADDR*)&pDoor->router), pDoor->httpPort, (int)strlen(body),
		pDoor->service, pAction, body);

	pText = AskHttp(p, pDoor->router, pDoor->httpPort, question, time, &status);
	if ( pText == NULL )  return NULL;
	if ( status == 200 )
	{
		*pError = 0;
		return pText;
	}
	*pError = status;
	if ( GetTag(pText, pText+strlen(pText), "errorCode", value, sizeof(value)) )  GetNumber(value, pError);
	if ( *pError == 0 )  *pError = -1;
	free(pText);
	return NULL;
}

// Returns the address of the router in the internet, 0 if it has none.

static DWORD GetOutAddress(RouterData* p, const Door* pDoor)
{
	char	value[32];
	char*	pText;
	DWORD	ip = 0;
	int		error;

	pText = AskService(p, pDoor, "GetExternalIPAddress", "", TIMEHTTP, &error);
	if ( pText == NULL )  return 0;
	if ( !GetTag(pText, pText+strlen(pText), "NewExternalIPAddress", value, sizeof(value)) ||
		 !GetAddress(value, &ip) )  ip = 0;
	free(pText);
	return ip;
}

enum
{
	ENTRY_FREE,
	ENTRY_OWN,
	ENTRY_OTHER
};

// Who has this port at the moment? Some routers would simply take it away from another computer.

static int GetEntry(RouterData* p, const Door* pDoor)
{
	char	args[300], value[64];
	char*	pText;
	char*	pEnd;
	DWORD	ip;
	int		error, port, entry = ENTRY_OTHER;

	sprintf(args, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>", pDoor->outPort);
	pText = AskService(p, pDoor, "GetSpecificPortMappingEntry", args, TIMEHTTP, &error);
	if ( pText == NULL )  return ENTRY_FREE;

	pEnd = pText+strlen(pText);
	if ( GetTag(pText, pEnd, "NewInternalClient", value, sizeof(value)) && GetAddress(value, &ip) && ip == pDoor->own &&
		 GetTag(pText, pEnd, "NewInternalPort", value, sizeof(value)) && GetNumber(value, &port) && port == pDoor->port )
	{
		entry = ENTRY_OWN;
	}
	free(pText);
	return entry;
}

static int AddEntry(RouterData* p, const Door* pDoor, int lease)
{
	char	args[800];
	int		error;

	sprintf(args,
		"<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>"
		"<NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>"
		"<NewPortMappingDescription>" MYNAME "</NewPortMappingDescription><NewLeaseDuration>%d</NewLeaseDuration>",
		pDoor->outPort, pDoor->port, inet_ntoa(*(IN_ADDR*)&pDoor->own), lease);
	free(AskService(p, pDoor, "AddPortMapping", args, TIMEHTTP, &error));
	return error;
}

static void DeleteEntry(RouterData* p, const Door* pDoor)
{
	char	args[300];
	int		error;

	sprintf(args, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>", pDoor->outPort);
	free(AskService(p, pDoor, "DeletePortMapping", args, TIMECLOSE, &error));
}

// Opens the port, or one of the next ones. pDoor->outPort is tried first.

static BOOL AddDoor(RouterData* p, Door* pDoor)
{
	int		first = pDoor->outPort;
	int		i, entry, error, nbError = 0;

	for ( i=-1 ; i<NBPORT && nbError<3 && !IsOver(p) ; i++ )
	{
		pDoor->outPort = (i == -1) ? first : pDoor->port+i;
		if ( i != -1 && pDoor->outPort == first )  continue;
		if ( pDoor->outPort > 0xFFFF )  break;

		entry = GetEntry(p, pDoor);
		if ( entry == ENTRY_OTHER )  continue;
		error = AddEntry(p, pDoor, TIMELEASE);
		if ( error == 718 && entry == ENTRY_OWN )
		{
			DeleteEntry(p, pDoor);
			error = AddEntry(p, pDoor, TIMELEASE);
		}
		if ( IsOver(p) )	// it may be open or not
		{
			p->job = 0;
			DeleteEntry(p, pDoor);
			return FALSE;
		}
		if ( error == -1 || error == 606 )  return FALSE;	// no answer, or the owner doesn't allow it
		if ( error != 0 && error != 718 )  error = AddEntry(p, pDoor, 0);	// some routers don't know a time
		if ( error == 0 )  return TRUE;
		if ( error != 718 )  nbError ++;	// 718: another computer has it
	}
	return FALSE;
}

// Looks in the description of a device for the service that opens ports. pDoor->router must be known.

static BOOL FindService(RouterData* p, Door* pDoor, const char* pLocation, DWORD* pAddress)
{
	char		question[MAXPATH+200], path[MAXPATH], base[MAXPATH], value[MAXPATH];
	Door		found[MAXSERVICE];
	DWORD		ip, best = 0;
	char*		pText;
	const char*	pService;
	const char*	pEnd;
	int			port, status, nb = 0, i;

	if ( !ReadUrl(pLocation, &ip, &port, path) || ip != pDoor->router )  return FALSE;
	sprintf(question, "GET %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\n\r\n", path, inet_ntoa(*(IN_ADDR*)&ip), port);
	pText = AskHttp(p, ip, port, question, TIMEHTTP, &status);
	if ( pText == NULL )  return FALSE;

	// All paths begin at this one, if there is one.
	strcpy(base, path);
	pDoor->httpPort = port;
	if ( GetTag(pText, pText+strlen(pText), "URLBase", value, sizeof(value)) &&
		 ReadUrl(value, &ip, &port, path) && ip == pDoor->router )
	{
		strcpy(base, path);
		pDoor->httpPort = port;
	}

	pService = pText;
	while ( status == 200 && nb < MAXSERVICE && (pService = strstr(pService, "<service>")) != NULL )
	{
		pEnd = strstr(pService, "</service>");
		if ( pEnd == NULL )  break;
		found[nb] = *pDoor;
		if ( GetTag(pService, pEnd, "serviceType", found[nb].service, sizeof(found[nb].service)) &&
			 (strncmp(found[nb].service, "urn:schemas-upnp-org:service:WANIPConnection:", 45) == 0 ||
			  strncmp(found[nb].service, "urn:schemas-upnp-org:service:WANPPPConnection:", 46) == 0) &&
			 strpbrk(found[nb].service, "\"<>&\r\n") == NULL &&
			 GetTag(pService, pEnd, "controlURL", value, sizeof(value)) )
		{
			if ( _strnicmp(value, "http://", 7) == 0 )
			{
				if ( ReadUrl(value, &ip, &found[nb].httpPort, found[nb].path) && ip == pDoor->router )  nb ++;
			}
			else
			{
				found[nb].path[0] = 0;
				if ( value[0] != '/' )
				{
					strcpy(found[nb].path, base);
					*(strrchr(found[nb].path, '/')+1) = 0;
				}
				if ( strlen(found[nb].path)+strlen(value) < MAXPATH )
				{
					strcat(found[nb].path, value);
					if ( IsPath(found[nb].path) )  nb ++;
				}
			}
		}
		pService = pEnd;
	}
	free(pText);

	// There can be several, of which only one is connected.
	for ( i=0 ; i<nb && !IsPublic(best) && !IsOver(p) ; i++ )
	{
		ip = GetOutAddress(p, &found[i]);
		if ( ip == 0 || (best != 0 && !IsPublic(ip)) )  continue;
		best = ip;
		*pDoor = found[i];
	}
	*pAddress = best;
	return best != 0;
}

static void SendSearch(SOCKET s, DWORD ip, const char* pWhat)
{
	SOCKADDR_IN	address;
	char		text[300];

	sprintf(text, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: %s\r\n\r\n", pWhat);
	SetAddress(&address, ip, SSDP_PORT);
	sendto(s, text, (int)strlen(text), 0, (const SOCKADDR*)&address, sizeof(address));
}

// Looks for a router with UPnP. The one on the way to the internet is the right one, all others are only
// tried if it doesn't answer. pDoor->own must be known.

static BOOL FindUpnp(RouterData* p, DWORD router, Door* pDoor, DWORD* pAddress)
{
	static const char* const	list[4] =
	{
		"urn:schemas-upnp-org:device:InternetGatewayDevice:1",
		"urn:schemas-upnp-org:device:InternetGatewayDevice:2",
		"urn:schemas-upnp-org:service:WANIPConnection:1",
		"upnp:rootdevice"				// only for the router, otherwise all televisions answer
	};
	static const int	times[4] = { 0, 300, 1000, TIMESEARCH };

	SOCKET		s;
	SOCKADDR_IN	address;
	IN_ADDR		card;
	char		text[2000], what[100];
	char		location[MAXDEVICE][MAXPATH];
	DWORD		device[MAXDEVICE];
	DWORD		begin;
	int			nbDevice = 0, nbTry = 0;
	int			size, sizeFrom, i;
	BOOL		bOK = FALSE;

	s = OpenSocket(SOCK_DGRAM);
	if ( s == INVALID_SOCKET )  return FALSE;
	SetAddress(&address, pDoor->own, 0);
	bind(s, (const SOCKADDR*)&address, sizeof(address));
	card.s_addr = pDoor->own;
	setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char*)&card, sizeof(card));

	begin = GetTickCount();
	while ( nbTry < 4 && !bOK && !IsOver(p) )
	{
		if ( GetTickCount()-begin >= (DWORD)times[nbTry] )
		{
			if ( ++nbTry == 4 )  break;
			for ( i=0 ; i<4 ; i++ )
			{
				if ( i < 3 )  SendSearch(s, htonl(SSDP_ADDRESS), list[i]);
				if ( router != 0 )  SendSearch(s, router, list[i]);
			}
		}
		if ( !WaitSocket(p, s, FALSE, begin+times[nbTry]) )  continue;

		sizeFrom = sizeof(address);
		size = recvfrom(s, text, sizeof(text)-1, 0, (SOCKADDR*)&address, &sizeFrom);
		if ( size <= 0 || nbDevice == MAXDEVICE )  continue;
		text[size] = 0;
		device[nbDevice] = address.sin_addr.s_addr;
		if ( !GetHead(text, "LOCATION", location[nbDevice], MAXPATH) )  continue;
		if ( device[nbDevice] != router &&
			 (!GetHead(text, "ST", what, sizeof(what)) || (strstr(what, ":InternetGatewayDevice:") == NULL && strstr(what, ":WANIPConnection:") == NULL)) )  continue;
		for ( i=0 ; i<nbDevice ; i++ )
		{
			if ( device[i] == device[nbDevice] && strcmp(location[i], location[nbDevice]) == 0 )  break;
		}
		if ( i < nbDevice )  continue;
		nbDevice ++;

		if ( device[i] == router )
		{
			pDoor->router = router;
			bOK = FindService(p, pDoor, location[i], pAddress);
		}
	}
	closesocket(s);

	for ( i=0 ; i<nbDevice && !bOK && !IsOver(p) ; i++ )
	{
		if ( device[i] == router )  continue;
		pDoor->router = device[i];
		bOK = FindService(p, pDoor, location[i], pAddress);
	}
	return bOK;
}

/////////////////////////////////////////////////////////////////////////////
// NAT-PMP

// Returns TRUE if the router answers and has done it. All numbers have their high byte first.

static BOOL AskPmp(RouterData* p, DWORD router, const BYTE* pQuestion, int size, BYTE* pAnswer, int sizeAnswer)
{
	SOCKADDR_IN	address;
	SOCKET		s;
	DWORD		limit;
	BYTE		buffer[100];
	int			i, nb;
	BOOL		bOK = FALSE;

	s = OpenSocket(SOCK_DGRAM);
	if ( s == INVALID_SOCKET )  return FALSE;
	SetAddress(&address, router, PMP_PORT);
	connect(s, (const SOCKADDR*)&address, sizeof(address));	// so nobody else can answer

	for ( i=0 ; i<3 && !bOK && !IsOver(p) ; i++ )
	{
		send(s, (const char*)pQuestion, size, 0);
		limit = GetTickCount() + (250 << i);
		while ( !bOK && WaitSocket(p, s, FALSE, limit) )
		{
			nb = recv(s, (char*)buffer, sizeof(buffer), 0);
			if ( nb == SOCKET_ERROR && WSAGetLastError() == WSAECONNRESET )	// nobody is there
			{
				closesocket(s);
				return FALSE;
			}
			if ( nb != sizeAnswer || buffer[0] != 0 || buffer[1] != (pQuestion[1] | 0x80) )  continue;
			memcpy(pAnswer, buffer, sizeAnswer);
			bOK = TRUE;
		}
	}
	closesocket(s);
	return bOK && pAnswer[2] == 0 && pAnswer[3] == 0;
}

static BOOL AskPmpPort(RouterData* p, const Door* pDoor, int outPort, int lease, int* pOutPort)
{
	BYTE	question[12], answer[16];

	ZeroMemory(question, sizeof(question));
	question[1] = 1;	// UDP
	question[4] = (BYTE)(pDoor->port >> 8);
	question[5] = (BYTE)pDoor->port;
	question[6] = (BYTE)(outPort >> 8);
	question[7] = (BYTE)outPort;
	question[10] = (BYTE)(lease >> 8);
	question[11] = (BYTE)lease;
	if ( !AskPmp(p, pDoor->router, question, sizeof(question), answer, sizeof(answer)) )  return FALSE;
	*pOutPort = (answer[10] << 8) | answer[11];
	return TRUE;
}

static DWORD GetPmpAddress(RouterData* p, DWORD router)
{
	static const BYTE	question[2] = { 0, 0 };
	BYTE		answer[12];
	DWORD		ip;

	if ( !AskPmp(p, router, question, sizeof(question), answer, sizeof(answer)) )  return 0;
	memcpy(&ip, answer+8, 4);
	return ip;
}

/////////////////////////////////////////////////////////////////////////////

static void CloseDoor(RouterData* p, Door* pDoor)
{
	int		port;

	if ( pDoor->kind == DOOR_UPNP )  DeleteEntry(p, pDoor);
	if ( pDoor->kind == DOOR_PMP  )  AskPmpPort(p, pDoor, 0, 0, &port);
	pDoor->kind = DOOR_NONE;
}

// Opens the port, or asks again if it's already open. Returns the new state.

static int OpenDoor(RouterData* p, int port, Door* pDoor, DWORD* pAddress)
{
	DWORD	router = GetRouter();
	DWORD	ip = 0;
	int		first = (pDoor->kind != DOOR_NONE && pDoor->port == port) ? pDoor->outPort : port;

	ZeroMemory(pDoor, sizeof(Door));
	pDoor->port = port;
	pDoor->outPort = first;
	*pAddress = 0;

	pDoor->own = GetOwnAddress(htonl(NOBODY));
	if ( pDoor->own == 0 )  return ROUTER_CLOSED;		// not connected to anything
	if ( IsPublic(pDoor->own) )							// without a router, everybody can come in
	{
		pDoor->outPort = port;
		*pAddress = pDoor->own;
		return ROUTER_OPEN;
	}

	if ( FindUpnp(p, router, pDoor, pAddress) )
	{
		if ( !IsPublic(*pAddress) )  return ROUTER_SHARED;
		pDoor->own = GetOwnAddress(pDoor->router);
		if ( AddDoor(p, pDoor) )
		{
			pDoor->kind = DOOR_UPNP;
			return ROUTER_OPEN;
		}
	}
	if ( router == 0 || IsOver(p) )  return ROUTER_CLOSED;

	ip = GetPmpAddress(p, router);
	if ( ip == 0 )  return ROUTER_CLOSED;
	*pAddress = ip;
	if ( !IsPublic(ip) )  return ROUTER_SHARED;
	pDoor->router = router;
	pDoor->kind = DOOR_PMP;
	if ( AskPmpPort(p, pDoor, first, TIMELEASE, &pDoor->outPort) && pDoor->outPort != 0 )  return ROUTER_OPEN;
	if ( IsOver(p) )
	{
		p->job = 0;
		CloseDoor(p, pDoor);
	}
	pDoor->kind = DOOR_NONE;
	return ROUTER_CLOSED;
}

static unsigned __stdcall RouterThread(void* pParam)
{
	RouterData*	p = (RouterData*)pParam;
	WSADATA		data;
	Door		door, next;
	DWORD		address = 0, time;
	LONG		order;
	int			port, state, nbRetry = 0;
	BOOL		bWinsock, bEnd;

	bWinsock = (WSAStartup(MAKEWORD(1,1), &data) == 0);
	ZeroMemory(&door, sizeof(door));

	while ( TRUE )
	{
		EnterCriticalSection(&p->lock);
		port = p->port;
		bEnd = p->bEnd;
		p->job = 0;
		LeaveCriticalSection(&p->lock);

		if ( door.kind != DOOR_NONE && door.port != port )  CloseDoor(p, &door);
		if ( bEnd )  break;

		EnterCriticalSection(&p->lock);
		port = p->port;		// it may be another one now
		order = p->order;
		p->job = order;
		LeaveCriticalSection(&p->lock);
		if ( door.kind != DOOR_NONE && door.port != port )  continue;

		time = INFINITE;
		if ( port != 0 )
		{
			next = door;
			state = bWinsock ? OpenDoor(p, port, &next, &address) : ROUTER_CLOSED;

			if ( state == ROUTER_OPEN )
			{
				// The old port isn't needed any more if the router has given another one.
				if ( door.kind != DOOR_NONE && door.outPort != next.outPort )
				{
					p->job = 0;
					CloseDoor(p, &door);
				}
				door = next;
				nbRetry = 0;
			}
			else if ( ++nbRetry >= MAXRETRY )
			{
				door.kind = DOOR_NONE;
			}
			time = (state == ROUTER_OPEN) ? TIMERENEW : TIMERETRY;

			// If the router doesn't answer this time, the port is still open.
			if ( state == ROUTER_OPEN || door.kind == DOOR_NONE )
			{
				EnterCriticalSection(&p->lock);
				if ( p->order == order )
				{
					p->state = state;
					p->address = address;
					p->outPort = next.outPort;
				}
				LeaveCriticalSection(&p->lock);
			}
		}
		// The event may also be from before the work has begun.
		while ( WaitForSingleObject(p->hChange, time) == WAIT_OBJECT_0 && p->order == order )  {}
	}

	if ( bWinsock )  WSACleanup();
	return 0;
}

/////////////////////////////////////////////////////////////////////////////

CRouter::CRouter()
{
	m_p = (RouterData*)calloc(1, sizeof(RouterData));
	if ( m_p == NULL )  return;
	InitializeCriticalSection(&m_p->lock);
	m_p->order = 1;
	m_p->hChange = CreateEvent(NULL, FALSE, FALSE, NULL);
}

// The port must be closed before the program ends, but a router that doesn't answer can't stop it.

CRouter::~CRouter()
{
	RouterData*	p = m_p;

	if ( p == NULL )  return;
	if ( p->hThread != NULL )
	{
		EnterCriticalSection(&p->lock);
		p->port = 0;
		p->bEnd = TRUE;
		p->order ++;
		LeaveCriticalSection(&p->lock);
		SetEvent(p->hChange);
		if ( WaitForSingleObject(p->hThread, TIMECLOSE+1000) != WAIT_OBJECT_0 )  return;	// it still uses the data
		CloseHandle(p->hThread);
	}
	if ( p->hChange != NULL )  CloseHandle(p->hChange);
	DeleteCriticalSection(&p->lock);
	free(p);
}

void CRouter::Open(int port)
{
	RouterData*	p = m_p;
	unsigned	id;

	if ( p == NULL || p->hChange == NULL )  return;
	if ( p->port == port )  return;

	EnterCriticalSection(&p->lock);
	p->port = port;
	p->state = (port == 0) ? ROUTER_OFF : ROUTER_WAIT;
	p->address = 0;
	p->order ++;
	LeaveCriticalSection(&p->lock);

	if ( p->hThread == NULL && port != 0 )
	{
		p->hThread = (HANDLE)_beginthreadex(NULL, 0, RouterThread, p, 0, &id);
		if ( p->hThread == NULL )  p->state = ROUTER_CLOSED;
	}
	SetEvent(p->hChange);
}

void CRouter::Close()
{
	Open(0);
}

int CRouter::GetState(DWORD* pAddress, int* pPort)
{
	RouterData*	p = m_p;
	int			state;

	*pAddress = 0;
	*pPort = 0;
	if ( p == NULL || p->hChange == NULL )  return ROUTER_CLOSED;

	EnterCriticalSection(&p->lock);
	state = p->state;
	if ( state == ROUTER_OPEN || state == ROUTER_CLOSED || state == ROUTER_SHARED )
	{
		*pAddress = p->address;
		*pPort = (state == ROUTER_OPEN) ? p->outPort : p->port;
	}
	LeaveCriticalSection(&p->lock);
	return state;
}
