// AiPipe.cpp
//

#include <windows.h>
#include <sddl.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aihelp.h"
#include "json.h"

#pragma comment(lib, "advapi32.lib")

// Not in the original: how the program for the AI app and the game talk to each other, see aihelp.h.
//
// The game makes a pipe as long as the player lets an AI help him. Only his own programs on this computer can open it: that is
// what the rights of the pipe say, and PIPE_REJECT_REMOTE_CLIENTS. Each question comes with a new connection. Both sides send
// the number of bytes, and then JSON.
//
// A thread waits for the questions. The game itself answers them between two pictures (AiPipeTake, AiPipeAnswer): nothing else
// may touch the level.

#define MAXMESSAGE		(16 * 1024 * 1024)
#define SENDTIME		10000	// for the other side to send or to take something (ms)
#define ASKTIME			100		// so often the game is asked
#define BUSYTIME		20000	// for the game to begin with it
#define ANSWERTIME		120000	// so long the other side waits
#define WORKTIME		4000	// so long the panel says that the AI does something

enum { STATE_NONE, STATE_ASKED, STATE_TAKEN, STATE_READY };

static HANDLE			g_hThread = NULL;
static HANDLE			g_hStop = NULL;			// the thread must end
static HANDLE			g_hReady = NULL;		// the game has answered
static HWND				g_hWndGame;
static CRITICAL_SECTION	g_lock;					// for all of these
static BOOL				g_bLock = FALSE;
static int				g_state = STATE_NONE;
static AiRequest		g_request;
static Json				g_argument;
static std::string		g_answer;
static BOOL				g_bOther = FALSE;
static char				g_client[60];
static DWORD			g_time = 0;				// of the last question, or 0

/////////////////////////////////////////////////////////////////////////////
// Its name has a number that comes from the folder of the program and from the user: so a copy of the game in another folder has
// another pipe.

static BOOL GetUser(char* pText, int size)
{
	HANDLE	hToken;
	BYTE	data[256];
	DWORD	nb;
	char*	pSid = NULL;
	BOOL	bOK;

	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) return FALSE;
	bOK = GetTokenInformation(hToken, TokenUser, data, sizeof(data), &nb) && ConvertSidToStringSidA(((TOKEN_USER*)data)->User.Sid, &pSid);
	CloseHandle(hToken);
	if (!bOK) return FALSE;
	bOK = (int)strlen(pSid) < size;
	if (bOK) strcpy(pText, pSid);
	LocalFree(pSid);
	return bOK;
}

static void AddSum(DWORD* pSum, const void* pData, int size)
{
	const BYTE*	p = (const BYTE*)pData;

	for (; size > 0; size--, p++) *pSum = (*pSum ^ *p) * 16777619;
}

static BOOL GetPipeName(char* pName, char* pUser, int size)
{
	WCHAR	path[2 * MAX_PATH], full[2 * MAX_PATH];
	WCHAR*	pEnd;
	HANDLE	hFolder;
	DWORD	nb, sum = 2166136261;

	if (!GetUser(pUser, size)) return FALSE;
	nb = GetModuleFileNameW(NULL, path, sizeof(path) / sizeof(WCHAR));
	if (nb == 0 || nb >= sizeof(path) / sizeof(WCHAR)) return FALSE;
	pEnd = wcsrchr(path, '\\');
	if (pEnd == NULL) return FALSE;
	pEnd[1] = 0;

	// The same folder can be written in several ways.
	hFolder = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
	if (hFolder != INVALID_HANDLE_VALUE)
	{
		nb = GetFinalPathNameByHandleW(hFolder, full, sizeof(full) / sizeof(WCHAR), 0);
		if (nb > 0 && nb < sizeof(full) / sizeof(WCHAR)) wcscpy(path, full);
		CloseHandle(hFolder);
	}
	CharUpperBuffW(path, wcslen(path));
	AddSum(&sum, path, wcslen(path) * sizeof(WCHAR));
	AddSum(&sum, pUser, strlen(pUser));
	sprintf(pName, "\\\\.\\pipe\\SpeedyBlupiEditor-%08lX", sum);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Bytes. hStop: this ends it, too. It can be NULL.

static BOOL Finish(HANDLE hPipe, OVERLAPPED* pOver, BOOL bDone, DWORD* pNb, DWORD wait, HANDLE hStop)
{
	HANDLE	list[2] = { pOver->hEvent, hStop };

	if (!bDone)
	{
		if (GetLastError() != ERROR_IO_PENDING) return FALSE;
		if (WaitForMultipleObjects((hStop != NULL) ? 2 : 1, list, FALSE, wait) != WAIT_OBJECT_0)
		{
			CancelIo(hPipe);
			GetOverlappedResult(hPipe, pOver, pNb, TRUE);
			return FALSE;
		}
	}
	return GetOverlappedResult(hPipe, pOver, pNb, TRUE);
}

static BOOL Move(HANDLE hPipe, BOOL bSend, void* pData, DWORD size, DWORD wait, HANDLE hStop)
{
	OVERLAPPED	over = { 0 };
	BYTE*		p = (BYTE*)pData;
	DWORD		nb = 0;
	BOOL		bOK = TRUE;

	over.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (over.hEvent == NULL) return FALSE;
	while (size > 0 && bOK)
	{
		ResetEvent(over.hEvent);
		bOK = bSend ? WriteFile(hPipe, p, size, NULL, &over) : ReadFile(hPipe, p, size, NULL, &over);
		bOK = Finish(hPipe, &over, bOK, &nb, wait, hStop) && nb > 0;
		if (!bOK) break;
		p    += nb;
		size -= nb;
	}
	CloseHandle(over.hEvent);
	return bOK;
}

static BOOL SendText(HANDLE hPipe, const std::string& text, DWORD wait, HANDLE hStop)
{
	DWORD	size = text.size();

	return Move(hPipe, TRUE, &size, sizeof(size), wait, hStop) && (size == 0 || Move(hPipe, TRUE, (void*)text.data(), size, wait, hStop));
}

static BOOL ReceiveText(HANDLE hPipe, std::string* pText, DWORD wait, HANDLE hStop)
{
	DWORD	size;

	if (!Move(hPipe, FALSE, &size, sizeof(size), wait, hStop) || size > MAXMESSAGE) return FALSE;
	pText->resize(size);
	return size == 0 || Move(hPipe, FALSE, &(*pText)[0], size, SENDTIME, hStop);
}

/////////////////////////////////////////////////////////////////////////////
// The game

static std::string GetProblem(const char* pText)
{
	AiAnswer	answer;

	answer.text   = pText;
	answer.pKind  = NULL;
	answer.bError = TRUE;
	return AiWriteAnswer(answer);
}

// One question. As long as the player is just doing something, the game doesn't take it: then it is asked again.

static BOOL Serve(HANDLE hPipe)
{
	HANDLE		list[2] = { g_hReady, g_hStop };
	Json		json;
	std::string	text, answer;
	DWORD		begin = GetTickCount(), result;
	BYTE		rest;
	BOOL		bLate = FALSE;

	if (!ReceiveText(hPipe, &text, SENDTIME, g_hStop) || !JsonRead(text.data(), text.size(), &json) || !json.IsObject()) return FALSE;
	EnterCriticalSection(&g_lock);
	g_request.client = JsonAnsi(json.Get("client").text);
	g_request.tool   = json.Get("tool").text;
	g_argument       = json.Get("arguments");
	g_request.pArgument = &g_argument;
	strncpy(g_client, g_request.client.c_str(), sizeof(g_client) - 1);
	g_time = max(GetTickCount(), (DWORD)1);
	ResetEvent(g_hReady);
	g_state = g_request.tool.empty() ? STATE_NONE : STATE_ASKED;
	LeaveCriticalSection(&g_lock);

	PostMessage(g_hWndGame, WM_AIHELP, 0, 0);
	if (!g_request.tool.empty())
	{
		while (!bLate && (result = WaitForMultipleObjects(2, list, FALSE, ASKTIME)) != WAIT_OBJECT_0)
		{
			if (result != WAIT_TIMEOUT) return FALSE;
			EnterCriticalSection(&g_lock);
			if (g_state == STATE_ASKED)			// otherwise it does it at this moment
			{
				bLate = (GetTickCount() - begin > BUSYTIME);
				if (bLate) g_state = STATE_NONE;
				else PostMessage(g_hWndGame, WM_AIHELP, 0, 0);
			}
			LeaveCriticalSection(&g_lock);
		}
		EnterCriticalSection(&g_lock);
		answer  = (g_state == STATE_READY) ? g_answer : GetProblem("The game is busy: the player is doing something in it, or a window is open there. Nothing was changed. Try again in a moment.");
		g_state = STATE_NONE;
		LeaveCriticalSection(&g_lock);
	}
	if (!SendText(hPipe, answer, SENDTIME, g_hStop)) return FALSE;
	Move(hPipe, FALSE, &rest, 1, SENDTIME, g_hStop);	// until the other side has taken all of it, and closes the pipe
	return TRUE;
}

static unsigned WINAPI PipeThread(void*)
{
	SECURITY_ATTRIBUTES	rights = { sizeof(rights), NULL, FALSE };
	OVERLAPPED	over = { 0 };
	HANDLE		hPipe = INVALID_HANDLE_VALUE;
	char		name[100], user[200], text[300];
	DWORD		nb;
	BOOL		bOK;

	over.hEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	bOK = GetPipeName(name, user, sizeof(user)) && over.hEvent != NULL;
	if (bOK)
	{
		sprintf(text, "D:P(A;;GA;;;%s)", user);		// nobody else
		bOK = ConvertStringSecurityDescriptorToSecurityDescriptorA(text, SDDL_REVISION_1, &rights.lpSecurityDescriptor, NULL);
	}
	while (bOK && WaitForSingleObject(g_hStop, 0) != WAIT_OBJECT_0)
	{
		if (hPipe == INVALID_HANDLE_VALUE)
		{
			hPipe = CreateNamedPipeA(name, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS, 1, 65536, 65536, 0, &rights);
			g_bOther = (hPipe == INVALID_HANDLE_VALUE);
			if (g_bOther)				// another window of the game has it. Maybe it is closed later
			{
				WaitForSingleObject(g_hStop, 1000);
				continue;
			}
		}
		ResetEvent(over.hEvent);
		bOK = ConnectNamedPipe(hPipe, &over);
		if (!bOK && GetLastError() == ERROR_PIPE_CONNECTED) bOK = TRUE;
		else bOK = Finish(hPipe, &over, bOK, &nb, INFINITE, g_hStop);
		if (bOK) Serve(hPipe);
		else if (WaitForSingleObject(g_hStop, 0) != WAIT_OBJECT_0) Sleep(50);
		DisconnectNamedPipe(hPipe);
		bOK = TRUE;
	}
	if (hPipe != INVALID_HANDLE_VALUE) CloseHandle(hPipe);
	if (over.hEvent != NULL) CloseHandle(over.hEvent);
	if (rights.lpSecurityDescriptor != NULL) LocalFree(rights.lpSecurityDescriptor);
	return 0;
}

void AiPipeSwitch(BOOL bOn, HWND hWnd)
{
	if (bOn == (g_hThread != NULL)) return;
	if (!g_bLock) InitializeCriticalSection(&g_lock);
	g_bLock = TRUE;
	if (!bOn)
	{
		SetEvent(g_hStop);
		WaitForSingleObject(g_hThread, SENDTIME);
		CloseHandle(g_hThread);
		CloseHandle(g_hStop);
		CloseHandle(g_hReady);
		g_hThread = g_hStop = g_hReady = NULL;
		g_state = STATE_NONE;
		return;
	}
	g_hWndGame = hWnd;
	g_bOther = FALSE;
	g_time   = 0;
	g_client[0] = 0;
	g_hStop   = CreateEvent(NULL, TRUE, FALSE, NULL);
	g_hReady  = CreateEvent(NULL, TRUE, FALSE, NULL);
	g_hThread = (HANDLE)_beginthreadex(NULL, 0, PipeThread, NULL, 0, NULL);
}

int AiPipeGetState(char* pClient, int size)
{
	int		state;

	pClient[0] = 0;
	if (g_hThread == NULL) return AI_OFF;
	EnterCriticalSection(&g_lock);
	strncpy(pClient, g_client, size - 1);
	pClient[size - 1] = 0;
	state = g_bOther ? AI_OTHER : (g_time == 0) ? AI_WAITS : (g_state != STATE_NONE || (!g_request.tool.empty() && GetTickCount() - g_time < WORKTIME)) ? AI_WORKS : AI_THERE;
	LeaveCriticalSection(&g_lock);
	return state;
}

AiRequest* AiPipeTake()
{
	AiRequest*	pRequest = NULL;

	if (g_hThread == NULL) return NULL;
	EnterCriticalSection(&g_lock);
	if (g_state == STATE_ASKED)
	{
		g_state  = STATE_TAKEN;
		pRequest = &g_request;
	}
	LeaveCriticalSection(&g_lock);
	return pRequest;
}

void AiPipeAnswer(const std::string& answer)
{
	if (g_hThread == NULL) return;
	EnterCriticalSection(&g_lock);
	if (g_state == STATE_TAKEN)
	{
		g_state  = STATE_READY;
		g_answer = answer;
		SetEvent(g_hReady);
	}
	LeaveCriticalSection(&g_lock);
}

/////////////////////////////////////////////////////////////////////////////
// The program for the AI app. Returns FALSE if the game doesn't run, or the player hasn't switched it on.

BOOL AiPipeAsk(const std::string& request, std::string* pAnswer, DWORD wait)
{
	HANDLE	hPipe;
	char	name[100], user[200];
	DWORD	begin = GetTickCount();
	BOOL	bOK;

	if (!GetPipeName(name, user, sizeof(user))) return FALSE;
	while (TRUE)
	{
		hPipe = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
		if (hPipe != INVALID_HANDLE_VALUE) break;
		if (GetLastError() != ERROR_PIPE_BUSY && GetLastError() != ERROR_FILE_NOT_FOUND) return FALSE;
		if (GetTickCount() - begin > wait) return FALSE;
		if (GetLastError() == ERROR_PIPE_BUSY) WaitNamedPipeA(name, 100);	// for another AI app, or for the last question
		else Sleep(20);
	}
	bOK = SendText(hPipe, request, SENDTIME, NULL) && ReceiveText(hPipe, pAnswer, ANSWERTIME, NULL);
	CloseHandle(hPipe);
	return bOK;
}
