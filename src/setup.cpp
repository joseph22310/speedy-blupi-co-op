// Setup.cpp
//
// Not in the original. The files of the two games are not part of this program: without them, this
// window asks for the discs (or the folders of the installed games) and copies the files into the
// folder of the game. With both disc images in this folder there is nothing to choose.
// Both games are needed, because in co-op everybody must have the levels which the host opens.

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <stdio.h>
#include "setup.h"
#include "gamefile.h"
#include "resource.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#define WM_COPYDONE		(WM_APP + 1)
#define TIMER_PROGRESS	1
#define TIMER_DOWNLOAD	2

static const WCHAR* const	g_names[SETUP_GAMES] = { L"Speedy Blupi", L"Speedy Blupi 2" };
static const WCHAR* const	g_links[SETUP_GAMES] =
{
	L"https://blupi.org/download/img/SpeedyBlupi-en.en_US.fr.de.iso.7z",
	L"https://blupi.org/download/img/SpeedyBlupi-2-en.en_US.fr.de.iso.7z",
};
static const int			g_idPath[SETUP_GAMES] = { IDC_SETUP_PATH1, IDC_SETUP_PATH2 };

static CGameSource*		g_pSource[SETUP_GAMES];
static BOOL				g_bNeed[SETUP_GAMES];
static BOOL				g_bWait[SETUP_GAMES];	// for the download
static SetupProgress	g_progress;
static HANDLE			g_hCopy = NULL;		// thread, while it copies
static volatile LONG	g_copyGame;
static int				g_copyError;
static DWORD			g_copyCode;

static void Message(HWND hDlg, const WCHAR *pText, UINT icon = MB_ICONINFORMATION)
{
	MessageBoxW(hDlg, pText, L"Speedy Blupi Co-op", MB_OK | icon);
}

static void CheckNeed()
{
	for (int i = 0; i < SETUP_GAMES; i++)  g_bNeed[i] = (GameFilesMissing(i) != 0);
}

static BOOL IsReady()
{
	for (int i = 0; i < SETUP_GAMES; i++)  if (g_bNeed[i] && g_pSource[i] == NULL)  return FALSE;
	return TRUE;
}

// Shows what is chosen.

static void UpdateChoice(HWND hDlg)
{
	WCHAR	text[MAX_PATH * 2 + 40];

	for (int i = 0; i < SETUP_GAMES; i++)
	{
		int		nb = GameFilesMissing(i);
		if (!g_bNeed[i])  wcscpy(text, L"The files are already here.");
		else if (g_pSource[i] != NULL)  swprintf(text, sizeof(text) / sizeof(text[0]), L"%s", g_pSource[i]->GetPath());
		else if (nb < GameFilesTotal(i))  swprintf(text, sizeof(text) / sizeof(text[0]), L"Not complete: %d of the %d files are missing.", nb, GameFilesTotal(i));
		else  wcscpy(text, L"Not chosen yet.");
		SetDlgItemTextW(hDlg, g_idPath[i], text);

		BOOL	bEnable = g_bNeed[i] && g_hCopy == NULL;
		EnableWindow(GetDlgItem(hDlg, IDC_SETUP_LINK1 + i), bEnable);
		EnableWindow(GetDlgItem(hDlg, IDC_SETUP_IMAGE1 + i), bEnable);
		EnableWindow(GetDlgItem(hDlg, IDC_SETUP_FOLDER1 + i), bEnable);
	}
	EnableWindow(GetDlgItem(hDlg, IDOK), IsReady() && g_hCopy == NULL);
	ShowWindow(GetDlgItem(hDlg, IDC_SETUP_PROGRESS), g_hCopy != NULL ? SW_SHOW : SW_HIDE);
	if (g_hCopy == NULL)
	{
		SetDlgItemTextW(hDlg, IDC_SETUP_STATE, IsReady() ? L"Everything is ready." :
			(g_bWait[0] || g_bWait[1]) ? L"Waiting for the download..." : L"");
		if (IsReady())  SendMessageW(hDlg, DM_SETDEFID, IDOK, 0);
	}
}

// Takes the download from the Downloads folder of Windows, if all of it is there.

static BOOL TakeDownload(HWND hDlg, int game)
{
	WCHAR			path[MAX_PATH * 2];
	WCHAR*			pFolder = NULL;
	char			missing[100];
	CGameSource*	p;

	if (FAILED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, NULL, &pFolder)))  return FALSE;
	path[0] = 0;
	if (wcslen(pFolder) < MAX_PATH)  swprintf(path, MAX_PATH * 2, L"%s%s", pFolder, wcsrchr(g_links[game], L'/'));
	CoTaskMemFree(pFolder);
	for (WCHAR* c = path; *c != 0; c++)  if (*c == L'/')  *c = L'\\';
	if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)  return FALSE;

	p = new CGameSource;
	if (p->Open(path) != SETUP_OK || p->Look(game, missing) != 0)
	{
		delete p;
		return FALSE;
	}
	delete g_pSource[game];
	g_pSource[game] = p;
	g_bWait[game] = FALSE;
	UpdateChoice(hDlg);
	return TRUE;
}

// Opens the download in the browser, unless it is here already.

static void Download(HWND hDlg, int game)
{
	WCHAR	text[300];

	if (TakeDownload(hDlg, game))
	{
		SetDlgItemTextW(hDlg, IDC_SETUP_STATE, IsReady() ? L"It was in your Downloads folder already. Everything is ready." :
			L"It was in your Downloads folder already.");
		return;
	}
	if ((INT_PTR)ShellExecuteW(hDlg, L"open", g_links[game], NULL, NULL, SW_SHOWNORMAL) <= 32)
	{
		swprintf(text, 300, L"Your browser can't be opened. The address of the download is:\n\n%s", g_links[game]);
		Message(hDlg, text, MB_ICONWARNING);
		return;
	}
	g_bWait[game] = TRUE;
	SetTimer(hDlg, TIMER_DOWNLOAD, 1000, NULL);
	UpdateChoice(hDlg);
}

static void CheckDownload(HWND hDlg)
{
	for (int i = 0; i < SETUP_GAMES; i++)
	{
		if (!g_bNeed[i] || g_pSource[i] != NULL)  g_bWait[i] = FALSE;
		if (g_bWait[i])  TakeDownload(hDlg, i);
	}
	if (!g_bWait[0] && !g_bWait[1])  KillTimer(hDlg, TIMER_DOWNLOAD);
}

// Takes a disc image or a folder, for the game which is really in it.

static void Choose(HWND hDlg, const WCHAR *path, int wanted)
{
	CGameSource*	p;
	WCHAR			text[1000];
	char			missing[100];
	int				err, game, nb;
	DWORD			attr = GetFileAttributesW(path);
	BOOL			bFolder = (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY));

	SetCursor(LoadCursorA(NULL, (LPCSTR)MAKEINTRESOURCE(32514)));	// hourglass
	p = new CGameSource;
	err = p->Open(path);

	if (err == SETUP_NOGAME && bFolder)		// perhaps the folder with the discs
	{
		CGameSource*	pFound[SETUP_GAMES] = { NULL };
		BOOL			bFound = FALSE;

		FindGameSources(path, pFound, g_bNeed);
		for (int i = 0; i < SETUP_GAMES; i++)
		{
			if (pFound[i] == NULL)  continue;
			delete g_pSource[i];
			g_pSource[i] = pFound[i];
			bFound = TRUE;
		}
		if (bFound)
		{
			delete p;
			UpdateChoice(hDlg);
			return;
		}
	}

	if (err != SETUP_OK)
	{
		switch (err)
		{
		case SETUP_ARCHIVE:
			wcscpy(text, L"This archive is packed in another way than the downloads of blupi.org.\n\nPlease unpack it first, then choose the disc image (.iso) which was in it.");
			break;
		case SETUP_DAMAGED:
			wcscpy(text, L"This file is damaged or not complete.\n\nPlease download it again from blupi.org.");
			break;
		case SETUP_MEMORY:
			wcscpy(text, L"There is not enough memory to read this file.");
			break;
		case SETUP_NOREAD:
			wcscpy(text, L"This can't be opened. If it is still being downloaded, please wait until it is complete.");
			break;
		default:
			swprintf(text, 1000, bFolder ?
				L"%s is not in this folder.\n\nPlease choose the folder where it is installed (it has the folders \"data\", \"image08\" and \"image16\"), or use the disc image from blupi.org." :
				L"%s is not in this file.\n\nPlease choose the disc image from blupi.org.", g_names[wanted]);
		}
		Message(hDlg, text, MB_ICONWARNING);
		delete p;
		return;
	}

	// A folder can have both games: another folder of this program.
	game = p->GetGame();
	if (bFolder && p->Look(wanted, missing) == 0)  game = wanted;
	nb = p->Look(game, missing);
	if (nb != 0)
	{
		swprintf(text, 1000, L"This is %s, but %d of its files are missing, for example:\n%S\n\nPlease use the disc image from blupi.org.", g_names[game], nb, missing);
		Message(hDlg, text, MB_ICONWARNING);
		delete p;
		return;
	}
	if (game != wanted)
	{
		if (!g_bNeed[game])
		{
			swprintf(text, 1000, L"This is %s, and its files are already here.\n\nPlease choose %s.", g_names[game], g_names[wanted]);
			Message(hDlg, text);
			delete p;
			return;
		}
		swprintf(text, 1000, L"This is %s, so it is used for that game.%s", g_names[game],
			g_pSource[wanted] == NULL ? (wanted == 0 ? L"\n\nPlease choose Speedy Blupi (the first game) too." : L"\n\nPlease choose Speedy Blupi 2 too.") : L"");
		Message(hDlg, text);
	}
	delete g_pSource[game];
	g_pSource[game] = p;

	int		other = 1 - game;
	if (bFolder && g_bNeed[other] && g_pSource[other] == NULL)
	{
		p = new CGameSource;
		p->Open(path);
		if (p->Look(other, missing) == 0)  g_pSource[other] = p;
		else  delete p;
	}
	UpdateChoice(hDlg);
}

// Asks for a file or a folder.

static BOOL AskPath(HWND hDlg, int game, BOOL bFolder, WCHAR *path, DWORD max)
{
	static const COMDLG_FILTERSPEC	filter[] =
	{
		{ L"Disc images (*.iso, *.iso.7z)", L"*.iso;*.7z;*.img;*.bin" },
		{ L"All files", L"*.*" },
	};
	IFileOpenDialog*	pDialog = NULL;
	IShellItem*			pItem = NULL;
	WCHAR*				pName = NULL;
	WCHAR				title[200];
	DWORD				options;
	BOOL				bOK = FALSE;

	if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pDialog))))  return FALSE;
	swprintf(title, 200, bFolder ? L"Folder where %s is installed" : L"Disc image of %s", g_names[game]);
	pDialog->SetTitle(title);
	pDialog->GetOptions(&options);
	pDialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (bFolder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
	if (!bFolder)  pDialog->SetFileTypes(sizeof(filter) / sizeof(filter[0]), filter);
	if (SUCCEEDED(pDialog->Show(hDlg)) && SUCCEEDED(pDialog->GetResult(&pItem)))
	{
		if (SUCCEEDED(pItem->GetDisplayName(SIGDN_FILESYSPATH, &pName)))
		{
			bOK = (wcslen(pName) < max);
			if (bOK)  wcscpy(path, pName);
			else  Message(hDlg, L"The name of this folder is too long.", MB_ICONWARNING);
			CoTaskMemFree(pName);
		}
		pItem->Release();
	}
	pDialog->Release();
	return bOK;
}

// Copies the files. The window stays alive.

static DWORD WINAPI CopyThread(LPVOID pParam)
{
	g_copyError = SETUP_OK;
	for (int i = 0; i < SETUP_GAMES && g_copyError == SETUP_OK; i++)
	{
		if (!g_bNeed[i])  continue;
		g_progress.done = 0;
		g_progress.total = 0;
		g_copyGame = i;
		g_copyError = g_pSource[i]->Copy(i, g_progress);
		if (g_copyError == SETUP_WRITE)  g_copyCode = GetLastError();
	}
	PostMessageW((HWND)pParam, WM_COPYDONE, 0, 0);
	return 0;
}

static void StartCopy(HWND hDlg)
{
	DWORD	id;

	if (g_hCopy != NULL || !IsReady())  return;
	memset((void*)&g_progress, 0, sizeof(g_progress));
	g_copyCode = 0;
	g_hCopy = CreateThread(NULL, 0, CopyThread, hDlg, 0, &id);
	if (g_hCopy == NULL)  return;
	SetTimer(hDlg, TIMER_PROGRESS, 50, NULL);
	UpdateChoice(hDlg);
	SendDlgItemMessageW(hDlg, IDC_SETUP_PROGRESS, PBM_SETPOS, 0, 0);
	SetFocus(GetDlgItem(hDlg, IDCANCEL));
}

static void EndCopy(HWND hDlg)
{
	WCHAR	text[MAX_PATH + 400], folder[MAX_PATH] = L"";

	if (g_hCopy == NULL)  return;
	KillTimer(hDlg, TIMER_PROGRESS);
	WaitForSingleObject(g_hCopy, INFINITE);
	CloseHandle(g_hCopy);
	g_hCopy = NULL;
	CheckNeed();
	if (g_copyError == SETUP_OK && !g_bNeed[0] && !g_bNeed[1])
	{
		EndDialog(hDlg, IDOK);
		return;
	}
	if (g_copyError == SETUP_CANCEL)
	{
		EndDialog(hDlg, IDCANCEL);
		return;
	}

	int		game = g_copyGame;
	GetCurrentDirectoryW(MAX_PATH, folder);
	switch (g_copyError)
	{
	case SETUP_SPACE:
		wcscpy(text, L"The disk is full. The files of both games need about 150 MB.");
		break;
	case SETUP_MEMORY:
		swprintf(text, sizeof(text) / sizeof(text[0]), L"There is not enough memory to unpack %s.\n\nPlease unpack the download first, then choose the disc image (.iso) which was in it.", g_names[game]);
		break;
	case SETUP_WRITE:
		if (g_copyCode == ERROR_ACCESS_DENIED || g_copyCode == ERROR_WRITE_PROTECT)
		{
			swprintf(text, sizeof(text) / sizeof(text[0]), L"Windows doesn't allow this program to write in its folder:\n%s\n\nPlease move the program with all its files to a folder of your own, for example in Documents, and start it again.", folder);
		}
		else
		{
			swprintf(text, sizeof(text) / sizeof(text[0]), L"The files can't be written (error %u) in the folder:\n%s", g_copyCode, folder);
		}
		break;
	default:
		swprintf(text, sizeof(text) / sizeof(text[0]), L"%s can't be read: the file or the folder is damaged or not complete.\n\nPlease choose another one, or download the disc image again from blupi.org.", g_names[game]);
		delete g_pSource[game];
		g_pSource[game] = NULL;
	}
	UpdateChoice(hDlg);
	Message(hDlg, text, MB_ICONWARNING);
}

static INT_PTR CALLBACK SetupProc(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
	WCHAR	path[MAX_PATH * 2];
	HICON	hIcon;
	int		id;

	switch (message)
	{
	case WM_INITDIALOG:
		hIcon = LoadIconA((HINSTANCE)lParam, "IDR_MAINFRAME");
		SendMessageW(hDlg, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
		SendMessageW(hDlg, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);
		SendDlgItemMessageW(hDlg, IDC_SETUP_PROGRESS, PBM_SETRANGE32, 0, 1000);
		UpdateChoice(hDlg);
		if (IsReady())  PostMessageW(hDlg, WM_COMMAND, IDOK, 0);	// nothing to ask
		return TRUE;

	case WM_TIMER:
		if (wParam == TIMER_DOWNLOAD)
		{
			if (g_hCopy == NULL)  CheckDownload(hDlg);
		}
		else if (g_hCopy != NULL && !g_progress.bCancel)
		{
			LONG	total = g_progress.total, done = min(g_progress.done, total);
			swprintf(path, MAX_PATH, L"Getting the files of %s...", g_names[g_copyGame]);
			GetDlgItemTextW(hDlg, IDC_SETUP_STATE, path + MAX_PATH, MAX_PATH);
			if (wcscmp(path, path + MAX_PATH) != 0)  SetDlgItemTextW(hDlg, IDC_SETUP_STATE, path);
			SendDlgItemMessageW(hDlg, IDC_SETUP_PROGRESS, PBM_SETPOS, total > 0 ? MulDiv(done, 1000, total) : 0, 0);
		}
		return TRUE;

	case WM_COPYDONE:
		EndCopy(hDlg);
		return TRUE;

	case WM_COMMAND:
		id = LOWORD(wParam);
		if (id == IDCANCEL)
		{
			if (g_hCopy == NULL)
			{
				EndDialog(hDlg, IDCANCEL);
			}
			else	// the window closes when the thread has stopped
			{
				InterlockedExchange(&g_progress.bCancel, TRUE);
				SetDlgItemTextW(hDlg, IDC_SETUP_STATE, L"Stopping...");
			}
			return TRUE;
		}
		if (g_hCopy != NULL)  return TRUE;
		if (id == IDOK)  StartCopy(hDlg);
		for (int i = 0; i < SETUP_GAMES; i++)
		{
			if (id == IDC_SETUP_LINK1 + i)  Download(hDlg, i);
			if (id != IDC_SETUP_IMAGE1 + i && id != IDC_SETUP_FOLDER1 + i)  continue;
			if (AskPath(hDlg, i, id == IDC_SETUP_FOLDER1 + i, path, MAX_PATH))  Choose(hDlg, path, i);
		}
		return TRUE;
	}
	return FALSE;
}

// Checks if all files are here, and gets them otherwise. The current directory is the folder of the game.

BOOL SetupGameFiles(HINSTANCE hInstance)
{
	INITCOMMONCONTROLSEX	init = { sizeof(init), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES };
	WCHAR					folder[MAX_PATH];
	DWORD					lg;
	INT_PTR					result;
	HRESULT					hr;

	CheckNeed();
	if (!g_bNeed[0] && !g_bNeed[1])  return TRUE;

	lg = GetCurrentDirectoryW(MAX_PATH, folder);
	if (lg != 0 && lg < MAX_PATH)  FindGameSources(folder, g_pSource, g_bNeed);

	hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	InitCommonControlsEx(&init);
	result = DialogBoxParamW(hInstance, MAKEINTRESOURCEW(IDD_SETUP), NULL, SetupProc, (LPARAM)hInstance);
	if (SUCCEEDED(hr))  CoUninitialize();

	for (int i = 0; i < SETUP_GAMES; i++)
	{
		delete g_pSource[i];
		g_pSource[i] = NULL;
	}
	return result == IDOK;
}
