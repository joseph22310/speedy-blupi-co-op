// NewVersion.cpp
//

#include <windows.h>
#include <process.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <winhttp.h>
#include "newversion.h"

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "winhttp.lib")

// GitHub sends everybody who asks for the newest release on to the page of that release. The address of this page ends
// with the version, so nothing has to be downloaded.

#define PAGEHOST		L"github.com"
#define PAGEPORT		INTERNET_DEFAULT_HTTPS_PORT
#define PAGEFLAGS		WINHTTP_FLAG_SECURE
#define PAGEPATH		L"/joseph22310/speedy-blupi-co-op/releases/latest"
#define PAGETAG			L"/releases/tag/"

#define DISCORDPAGE		L"https://discord.com/invite/xtbcbeQteF"

#define TIMEANSWER		10000			// ms, for each part of the question
#define TIMERETRY		60000			// ms after a question without an answer, for example without internet
#define MAXURL			500
#define NBNUMBER		3				// a version has up to 3 numbers

enum
{
	STATE_NONE,
	STATE_ASKING,						// only the thread uses g_new now
	STATE_FAILED,
	STATE_KNOWN
};

static volatile LONG	g_state = STATE_NONE;
static DWORD			g_time;			// when it has asked
static char				g_new[40];		// empty: there is no newer version

// Is this second number of a version newer? 3 is newer than 21, see VERSION.

static BOOL IsNewerPart(int other, int own)
{
	int		i, a = other, b = own;

	if (other == 0 || own == 0) return other > own;
	for (i = 10; i <= 1000; i *= 10)
	{
		if (other < i) a *= 10;
		if (own < i) b *= 10;
	}
	return a > b;
}

// Reads "1.2" or "v1.2.3". The numbers that are not there are 0.

static BOOL GetNumbers(const WCHAR* pText, int* pNumber)
{
	int		i;

	for (i = 0; i < NBNUMBER; i++) pNumber[i] = 0;
	if (*pText == L'v' || *pText == L'V') pText++;
	for (i = 0; i < NBNUMBER; i++)
	{
		if (*pText < L'0' || *pText > L'9') return i > 0;
		while (*pText >= L'0' && *pText <= L'9')
		{
			pNumber[i] = pNumber[i] * 10 + (*pText++ - L'0');
			if (pNumber[i] > 9999) return FALSE;
		}
		if (*pText++ != L'.') return TRUE;
	}
	return TRUE;
}

// Gets the address of the page with the newest release.

static BOOL AskPage(WCHAR* pUrl, DWORD size)
{
	HINTERNET	hSession, hConnect = NULL, hRequest = NULL;
	DWORD		protocols, status = 0, length = sizeof(status);
	BOOL		bOK = FALSE;

	hSession = WinHttpOpen(L"Speedy Blupi Co-op", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (hSession == NULL) // before Windows 8.1
	{
		hSession = WinHttpOpen(L"Speedy Blupi Co-op", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	}
	if (hSession == NULL) return FALSE;

	WinHttpSetTimeouts(hSession, TIMEANSWER, TIMEANSWER, TIMEANSWER, TIMEANSWER);
	protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
	if (!WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols)))
	{
		protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2; // before Windows 11
		WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
	}

	hConnect = WinHttpConnect(hSession, PAGEHOST, PAGEPORT, 0);
	if (hConnect != NULL) hRequest = WinHttpOpenRequest(hConnect, L"HEAD", PAGEPATH, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, PAGEFLAGS);
	if (hRequest != NULL &&
		WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
		WinHttpReceiveResponse(hRequest, NULL) &&
		WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &length, WINHTTP_NO_HEADER_INDEX) &&
		status == HTTP_STATUS_OK)
	{
		bOK = WinHttpQueryOption(hRequest, WINHTTP_OPTION_URL, pUrl, &size); // where it has been sent on to
	}

	if (hRequest != NULL) WinHttpCloseHandle(hRequest);
	if (hConnect != NULL) WinHttpCloseHandle(hConnect);
	WinHttpCloseHandle(hSession);
	return bOK;
}

static unsigned __stdcall CheckThread(void*)
{
	WCHAR	url[MAXURL];
	WCHAR*	pTag;
	int		own[NBNUMBER], other[NBNUMBER], i;

	if (!AskPage(url, sizeof(url)))
	{
		InterlockedExchange(&g_state, STATE_FAILED);
		return 0;
	}

	// Only the numbers are taken from the answer. Without them (no release, or another name), there is nothing newer.
	g_new[0] = 0;
	pTag = wcsstr(url, PAGETAG);
	if (pTag != NULL && GetNumbers(pTag + wcslen(PAGETAG), other) && GetNumbers(L"" VERSION, own))
	{
		for (i = 0; i < NBNUMBER - 1 && other[i] == own[i]; i++);
		if ((i == 1) ? IsNewerPart(other[1], own[1]) : (other[i] > own[i]))
		{
			sprintf(g_new, "%d.%d", other[0], other[1]);
			if (other[2] != 0) sprintf(g_new + strlen(g_new), ".%d", other[2]);
		}
	}
	InterlockedExchange(&g_state, STATE_KNOWN);
	return 0;
}

void NewVersionCheck()
{
	HANDLE		hThread;
	unsigned	id;

	if (g_state == STATE_ASKING || g_state == STATE_KNOWN) return;
	if (g_state == STATE_FAILED && GetTickCount() - g_time < TIMERETRY) return;

	g_time = GetTickCount();
	g_state = STATE_ASKING;
	hThread = (HANDLE)_beginthreadex(NULL, 0, CheckThread, NULL, 0, &id);
	if (hThread == NULL)
	{
		g_state = STATE_FAILED;
		return;
	}
	CloseHandle(hThread); // nobody waits for it, also not at the end of the game
}

const char* NewVersionGet()
{
	return (g_state == STATE_KNOWN && g_new[0] != 0) ? g_new : NULL;
}

static void OpenPage(HWND hWnd, const WCHAR* pAddress, const WCHAR* pError)
{
	if ((INT_PTR)ShellExecuteW(hWnd, L"open", pAddress, NULL, NULL, SW_SHOWNORMAL) > 32) return;
	MessageBoxW(hWnd, pError, L"Speedy Blupi Co-op", MB_OK | MB_ICONWARNING);
}

void NewVersionOpen(HWND hWnd)
{
	OpenPage(hWnd, L"https://" PAGEHOST PAGEPATH, L"Your browser can't be opened. The newest version is here:\n\nhttps://" PAGEHOST PAGEPATH);
}

void DiscordOpen(HWND hWnd)
{
	OpenPage(hWnd, DISCORDPAGE, L"Your browser can't be opened. The Discord server is here:\n\n" DISCORDPAGE);
}
