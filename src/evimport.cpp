// EvImport.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "game.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "unzip.h"

void FitText(char* pText, int width);	// evcoop.cpp

// Not in the original: the page that imports all levels of a folder or of a zip file (WM_PHASE_IMPORT). These are in the
// folder User, like the levels that are imported one by one (WM_PHASE_READDESIGN). Each level goes to the first number that
// is still free, so nothing is lost. Names can have all letters of Windows, so everything here works with WCHAR.

#define USERFOLDER		L"\\User"
#define MAXITEM			20000		// levels in one of them
#define MAXSOURCE		2000
#define MAXDEPTH		8			// folders in folders
#define MAXFILE			MAXLEVELFILE	// no level is larger
#define MAXTITLE		40			// letters, when it comes from the name of the file

enum
{
	SOURCE_HERE,		// the levels that are directly in the folder User
	SOURCE_FOLDER,		// all in a folder, and in those that are in it
	SOURCE_ZIP
};

typedef struct
{
	int		kind;
	WCHAR	name[MAX_PATH];
	int		nb;				// levels in it, or -1: the zip file is damaged
	BOOL	bCounted;
}
Source;

typedef struct
{
	WCHAR		path[MAX_PATH];		// from this folder on
	ZipEntry	entry;				// in a zip file, instead of it
}
Item;

typedef struct
{
	ULONGLONG	level;			// without its title
	char		title[100];
}
Mark;

static Source*	g_source = NULL;
static int		g_nbSource = 0;
static int		g_choice = 0;
static int		g_nbFree = 0;
static Item**	g_item = NULL;
static int		g_nbItem = 0;
static BOOL		g_bDone = FALSE;	// what has happened, for the page
static int		g_nbNew, g_nbHave, g_nbFull, g_nbBad;

static const WCHAR* GetUserFolder()
{
	return USERFOLDER;
}

static BOOL IsLevelName(const WCHAR* pName)
{
	int		lg = wcslen(pName);

	return lg > 4 && _wcsicmp(pName + lg - 4, L".xch") == 0;
}

static const WCHAR* GetFileName(const WCHAR* pPath)
{
	const WCHAR*	p;

	for (p = pPath + wcslen(pPath); p > pPath && p[-1] != '\\' && p[-1] != '/'; p--);
	return p;
}

// "Level 2" comes before "Level 10".

static int CompareNames(const WCHAR* a, const WCHAR* b)
{
	const WCHAR	*pA, *pB;
	int			lgA, lgB;

	while (*a != 0 && *b != 0)
	{
		if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9')
		{
			for (; *a == '0' && a[1] >= '0' && a[1] <= '9'; a++);
			for (; *b == '0' && b[1] >= '0' && b[1] <= '9'; b++);
			for (pA = a; *pA >= '0' && *pA <= '9'; pA++);
			for (pB = b; *pB >= '0' && *pB <= '9'; pB++);
			lgA = pA - a;
			lgB = pB - b;
			if (lgA != lgB) return lgA - lgB;
			for (; a < pA; a++, b++)
			{
				if (*a != *b) return *a - *b;
			}
			continue;
		}
		if (towlower(*a) != towlower(*b)) return towlower(*a) - towlower(*b);
		a++;
		b++;
	}
	return *a - *b;
}

static int CompareSources(const void* pA, const void* pB)
{
	const Source	*a = (const Source*)pA, *b = (const Source*)pB;

	return (a->kind != b->kind) ? a->kind - b->kind : CompareNames(a->name, b->name);
}

static int CompareItems(const void* pA, const void* pB)
{
	return CompareNames((*(Item**)pA)->path, (*(Item**)pB)->path);
}

/////////////////////////////////////////////////////////////////////////////
// The levels in one of them

static void FreeItems()
{
	int		i;

	for (i = 0; i < g_nbItem; i++) free(g_item[i]);
	free(g_item);
	g_item = NULL;
	g_nbItem = 0;
}

static BOOL AddItem(const WCHAR* pPath, const ZipEntry* pEntry)
{
	Item*	p;

	if (g_nbItem == MAXITEM) return FALSE;
	if (g_item == NULL) g_item = (Item**)malloc(MAXITEM * sizeof(Item*));
	p = (Item*)malloc(sizeof(Item));
	if (g_item == NULL || p == NULL)
	{
		free(p);
		return FALSE;
	}
	ZeroMemory(p, sizeof(Item));
	wcscpy(p->path, pPath);
	if (pEntry != NULL) p->entry = *pEntry;
	g_item[g_nbItem++] = p;
	return TRUE;
}

static BOOL UseEntry(const ZipEntry* pEntry, void* pData)
{
	const WCHAR*	pName = GetFileName(pEntry->name);

	if (!IsLevelName(pName) || wcsncmp(pName, L"._", 2) == 0) return TRUE; // a Mac puts such files into it
	return AddItem(pEntry->name, pEntry);
}

static void FindInFolder(const WCHAR* pFolder, int depth)
{
	WIN32_FIND_DATAW	data;
	HANDLE				hFind;
	WCHAR				path[MAX_PATH];

	if (wcslen(pFolder) + 3 > MAX_PATH) return;
	wcscpy(path, pFolder);
	wcscat(path, L"\\*");
	hFind = FindFirstFileW(path, &data);
	if (hFind == INVALID_HANDLE_VALUE) return;
	do
	{
		if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0) continue;
		if (wcslen(pFolder) + 1 + wcslen(data.cFileName) + 1 > MAX_PATH) continue;
		wcscpy(path, pFolder);
		wcscat(path, L"\\");
		wcscat(path, data.cFileName);
		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (depth > 0 && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) FindInFolder(path, depth - 1);
		}
		else if (IsLevelName(data.cFileName) && !AddItem(path, NULL)) break;
	}
	while (FindNextFileW(hFind, &data));
	FindClose(hFind);
}

static void GetSourcePath(const Source* pSource, WCHAR* pPath)
{
	wcscpy(pPath, GetUserFolder());
	if (pSource->kind == SOURCE_HERE) return;
	wcscat(pPath, L"\\");
	wcscat(pPath, pSource->name);
}

// Returns FALSE if it can't be read.

static BOOL FindItems(const Source* pSource)
{
	WCHAR	path[2 * MAX_PATH];
	FILE*	file;
	BOOL	bOK = TRUE;

	FreeItems();
	GetSourcePath(pSource, path);
	if (pSource->kind == SOURCE_ZIP)
	{
		file = _wfopen(path, L"rb");
		bOK = (file != NULL && ZipCount(file, UseEntry, NULL) >= 0);
		if (file != NULL) fclose(file);
	}
	else FindInFolder(path, (pSource->kind == SOURCE_HERE) ? 0 : MAXDEPTH);
	if (g_nbItem > 0) qsort(g_item, g_nbItem, sizeof(Item*), CompareItems);
	return bOK;
}

static void CountSource(Source* pSource)
{
	if (pSource->bCounted) return;
	pSource->nb = FindItems(pSource) ? g_nbItem : -1;
	pSource->bCounted = TRUE;
	FreeItems();
}

static void AddSource(int kind, const WCHAR* pName)
{
	Source*	p;

	if (g_source == NULL) g_source = (Source*)malloc(MAXSOURCE * sizeof(Source));
	if (g_source == NULL || g_nbSource == MAXSOURCE) return;
	p = &g_source[g_nbSource++];
	ZeroMemory(p, sizeof(Source));
	p->kind = kind;
	wcscpy(p->name, pName);
}

static void FindSources()
{
	WIN32_FIND_DATAW	data;
	HANDLE				hFind;
	WCHAR				path[MAX_PATH];
	int					lg;

	g_nbSource = 0;
	AddSource(SOURCE_HERE, L"");
	if (g_nbSource > 0)
	{
		CountSource(&g_source[0]);
		if (g_source[0].nb == 0) g_nbSource = 0;
	}

	wcscpy(path, GetUserFolder());
	wcscat(path, L"\\*");
	hFind = FindFirstFileW(path, &data);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			lg = wcslen(data.cFileName);
			if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (wcscmp(data.cFileName, L".") != 0 && wcscmp(data.cFileName, L"..") != 0) AddSource(SOURCE_FOLDER, data.cFileName);
			}
			else if (lg > 4 && _wcsicmp(data.cFileName + lg - 4, L".zip") == 0) AddSource(SOURCE_ZIP, data.cFileName);
		}
		while (FindNextFileW(hFind, &data));
		FindClose(hFind);
	}
	if (g_nbSource > 0) qsort(g_source, g_nbSource, sizeof(Source), CompareSources);
}

/////////////////////////////////////////////////////////////////////////////

// The same level with the same title doesn't need to be there twice. If one of them has no title, only the rest counts.

static void GetMark(const BYTE* pLevel, int size, Mark* pMark)
{
	const DescFile*	pDesc = (const DescFile*)pLevel;
	int		i, begin = (const BYTE*)pDesc->name - pLevel, end = begin + sizeof(pDesc->name);

	pMark->level = 14695981039346656037ULL;		// FNV-1a
	for (i = 0; i < size; i++)
	{
		if (i >= begin && i < end) continue;
		pMark->level = (pMark->level ^ pLevel[i]) * 1099511628211ULL;
	}
	strcpy(pMark->title, pDesc->name);	// CoopCheckLevel has looked for its end
}

static void GetTitle(const WCHAR* pPath, char* pTitle)
{
	WCHAR	name[MAX_PATH];
	int		i;

	wcscpy(name, GetFileName(pPath));
	name[wcslen(name) - 4] = 0;		// ".xch"
	name[MAXTITLE] = 0;
	ZeroMemory(pTitle, 100);
	WideCharToMultiByte(CP_ACP, 0, name, -1, pTitle, 99, NULL, NULL);
	pTitle[99] = 0;
	for (i = 0; pTitle[i] != 0; i++)
	{
		if ((BYTE)pTitle[i] < ' ') pTitle[i] = ' ';
	}
}

static BYTE* ReadItem(const Item* pItem, FILE* pZip, int* pSize)
{
	FILE*	file;
	BYTE*	pData;

	if (pZip != NULL)
	{
		*pSize = pItem->entry.size;
		return ZipRead(pZip, &pItem->entry, MAXFILE);
	}
	file = _wfopen(pItem->path, L"rb");
	if (file == NULL) return NULL;
	pData = (BYTE*)malloc(MAXFILE + 1);
	*pSize = (pData != NULL) ? fread(pData, 1, MAXFILE + 1, file) : 0;
	fclose(file);
	if (*pSize <= MAXFILE) return pData;
	free(pData);
	return NULL;
}

// Puts a level in this file. It is like the one that the player would get with the other page, but if it has no title, the
// name of its file is there instead. Returns FALSE if it isn't one.

BOOL CEvent::ImportFile(BYTE* pData, int size, const WCHAR* pName, char* pPath, BOOL* pbTitle)
{
	DescFile*	pDesc = (DescFile*)pData;
	FILE*		file;
	BOOL		bOK;

	*pbTitle = TRUE;
	if (size < (int)sizeof(DescFile)) return FALSE;
	if (pDesc->majRev == 1 && pDesc->minRev >= 3 && pDesc->name[0] == 0)
	{
		GetTitle(pName, pDesc->name);
		*pbTitle = FALSE;
	}
	file = fopen(pPath, "wb");
	if (file == NULL) return FALSE;
	bOK = (fwrite(pData, size, 1, file) == 1);
	if (fclose(file) != 0) bOK = FALSE;
	if (bOK) m_pDecor->ImportMission(pPath);
	return bOK;
}

void CEvent::ImportAll()
{
	static BOOL	bUsed[NBCUSTOM + 1];
	Source*	pSource = &g_source[g_choice];
	Mark*	pMark;
	Mark	mark;
	WCHAR	name[2 * MAX_PATH];
	char	temp[MAX_PATH], file[MAX_PATH];
	FILE*	pZip = NULL;
	BYTE*	pData;
	BYTE*	pLevel;
	int		i, j, size, nbMark = 0, place = 1, first = 0;
	BOOL	bOriginal, bTitle, bOK;

	g_nbNew = g_nbHave = g_nbFull = g_nbBad = 0;
	pMark = (Mark*)malloc(NBCUSTOM * sizeof(Mark));
	if (pMark == NULL) return;
	WaitMouse(TRUE);

	// What is already there?
	ZeroMemory(bUsed, sizeof(bUsed));
	for (i = 1; i <= NBCUSTOM; i++)
	{
		m_pDecor->GetMissionPath(file, m_gamer, i, TRUE);
		if (!IsFile(file)) continue;
		bUsed[i] = TRUE;
		pLevel = m_pDecor->CoopReadLevel(m_gamer, COOP_CUSTOM + i, &size, &bOriginal);
		if (pLevel != NULL && CoopCheckLevel(pLevel, size)) GetMark(pLevel, size, &pMark[nbMark++]);
		free(pLevel);
	}

	strcpy(temp, "data\\import.tmp");
	AddUserPath(temp);
	FindItems(pSource);
	if (pSource->kind == SOURCE_ZIP)
	{
		GetSourcePath(pSource, name);
		pZip = _wfopen(name, L"rb");
		if (pZip == NULL) FreeItems();
	}
	for (i = 0; i < g_nbItem; i++)
	{
		pData = ReadItem(g_item[i], pZip, &size);
		bOK = (pData != NULL && ImportFile(pData, size, g_item[i]->path, temp, &bTitle));
		free(pData);
		pLevel = bOK ? m_pDecor->ReadLevelFile(temp, &size) : NULL;
		if (pLevel == NULL || !CoopCheckLevel(pLevel, size))
		{
			free(pLevel);
			g_nbBad++;
			continue;
		}
		GetMark(pLevel, size, &mark);
		free(pLevel);
		for (j = 0; j < nbMark; j++)
		{
			if (pMark[j].level == mark.level && (!bTitle || pMark[j].title[0] == 0 || strcmp(pMark[j].title, mark.title) == 0)) break;
		}
		if (j < nbMark)
		{
			g_nbHave++;
			continue;
		}
		for (; place <= NBCUSTOM && bUsed[place]; place++);
		if (place > NBCUSTOM)
		{
			g_nbFull++;
			continue;
		}
		m_pDecor->GetMissionPath(file, m_gamer, place, TRUE);
		if (!MoveFile(temp, file))
		{
			g_nbBad++;
			continue;
		}
		bUsed[place] = TRUE;
		pMark[nbMark++] = mark;		// there can't be more than numbers
		if (first == 0) first = place;
		g_nbNew++;
	}
	remove(temp);
	if (pZip != NULL) fclose(pZip);
	FreeItems();
	free(pMark);
	if (first != 0)
	{
		m_private = first;			// the page of all levels shows them
		WriteInfo(m_gamer);			// now he has levels in this save
	}
	WaitMouse(FALSE);
	g_bDone = TRUE;
}

/////////////////////////////////////////////////////////////////////////////

static int CountFree(CDecor* pDecor, int gamer)
{
	char	file[MAX_PATH];
	int		i, nb = 0;

	for (i = 1; i <= NBCUSTOM; i++)
	{
		pDecor->GetMissionPath(file, gamer, i, TRUE);
		if (!IsFile(file)) nb++;
	}
	return nb;
}

void CEvent::ImportInit()
{
	FindSources();
	g_choice = 0;
	g_bDone = FALSE;
	g_nbFree = CountFree(m_pDecor, m_gamer);
	ImportShow();
}

void CEvent::ImportShow()
{
	int		i, first = g_choice / IMPORTROWS * IMPORTROWS;

	for (i = 0; i < IMPORTROWS; i++)
	{
		SetHide(WM_BUTTON1 + i, first + i >= g_nbSource);
		SetState(WM_BUTTON1 + i, first + i == g_choice);
		if (first + i < g_nbSource) CountSource(&g_source[first + i]);
	}
	SetHide(WM_BUTTON10, g_nbSource <= IMPORTROWS);
	SetHide(WM_BUTTON11, g_nbSource <= IMPORTROWS);
	SetEnable(WM_BUTTON10, first > 0);
	SetEnable(WM_BUTTON11, first + IMPORTROWS < g_nbSource);
	SetHide(WM_BUTTON12, g_nbSource == 0 || g_source[g_choice].nb <= 0 || g_bDone);
}

void CEvent::ImportChoose(int choice)
{
	if (choice < 0 || choice >= g_nbSource) return;
	if (choice != g_choice) g_bDone = FALSE;
	g_choice = choice;
	ImportShow();
}

void CEvent::ImportPage(int step)
{
	int		first = g_choice / IMPORTROWS * IMPORTROWS + step * IMPORTROWS;

	if (first >= 0 && first < g_nbSource) ImportChoose(first);
}

void CEvent::ImportButton(int message)
{
	if (message >= WM_BUTTON1 && message < WM_BUTTON1 + IMPORTROWS) ImportChoose(g_choice / IMPORTROWS * IMPORTROWS + message - WM_BUTTON1);
	if (message == WM_BUTTON10) ImportPage(-1);
	if (message == WM_BUTTON11) ImportPage(1);
	if (message == WM_BUTTON12 && g_nbSource > 0 && !g_bDone && g_source[g_choice].nb > 0)
	{
		ImportAll();
		g_nbFree = CountFree(m_pDecor, m_gamer);
		ImportShow();
	}
}

BOOL CEvent::ImportKey(WPARAM wParam)
{
	if (wParam == VK_UP) ImportChoose(g_choice - 1);
	else if (wParam == VK_DOWN) ImportChoose(g_choice + 1);
	else if (wParam == VK_PRIOR) ImportPage(-1);
	else if (wParam == VK_NEXT) ImportPage(1);
	else if (wParam == VK_RETURN)
	{
		if (g_bDone || g_nbSource == 0 || g_source[g_choice].nb <= 0) ChangePhase(WM_PHASE_LEVELS);
		else ImportButton(WM_BUTTON12);
	}
	else return FALSE;
	return TRUE;
}

// "C:\\User"

static void GetFolderText(char* pText)
{
	WCHAR	path[MAX_PATH];

	ZeroMemory(pText, MAX_PATH);
	if (GetFullPathNameW(GetUserFolder(), MAX_PATH, path, NULL) == 0) wcscpy(path, GetUserFolder());
	WideCharToMultiByte(CP_ACP, 0, path, -1, pText, MAX_PATH - 1, NULL, NULL);
}

static void GetSourceName(const Source* pSource, char* pText)
{
	char	res[200], folder[MAX_PATH];

	if (pSource->kind != SOURCE_HERE)
	{
		ZeroMemory(pText, MAX_PATH);
		WideCharToMultiByte(CP_ACP, 0, pSource->name, -1, pText, MAX_PATH - 1, NULL, NULL);
		return;
	}
	LoadString(TX_IMPORTHERE, res, sizeof(res));
	GetFolderText(folder);
	sprintf(pText, res, folder);
}

static void GetCountText(int nb, char* pText)
{
	char	res[100];

	LoadString((nb == 1) ? TX_IMPORTONE : TX_IMPORTNB, res, 100);
	sprintf(pText, res, nb);
}

// Draws a text in lines. Returns where the next one begins.

static int DrawLines(CPixmap* pPixmap, POINT pos, const char* pText, int width, int font)
{
	char	line[300];

	while (*pText != 0)
	{
		pText = GetTextLine(pText, line, width, font);
		DrawTextLeft(pPixmap, pos, line, font);
		pos.y += 16;
	}
	return pos.y;
}

#define LEFTX		102			// the names
#define LEFTDX		196
#define RIGHTX		352
#define RIGHTDX		240

void CEvent::ImportDraw()
{
	static const int	result[4] = { TX_IMPORTED, TX_IMPORTHAVE, TX_IMPORTFULL, TX_IMPORTBAD };
	const Source*	p;
	char	text[600], res[300], folder[MAX_PATH];
	int		i, y, nb[4], first = g_choice / IMPORTROWS * IMPORTROWS;

	LoadString(TX_IMPORTALL, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	if (g_nbSource == 0)
	{
		LoadString(TX_IMPORTNONE, res, sizeof(res));
		GetFolderText(folder);
		sprintf(text, res, folder);
		DrawLines(m_pPixmap, POINT(58, 76), text, 236, FONTWHITE);
		return;
	}
	for (i = first; i < g_nbSource && i < first + IMPORTROWS; i++)
	{
		y = IMPORTTOP + (i - first) * IMPORTSTEP;
		GetSourceName(&g_source[i], text);
		FitText(text, LEFTDX);
		DrawTextLeft(m_pPixmap, POINT(LEFTX, y + 4), text, (i == g_choice) ? FONTGOLD : FONTWHITE);
		if (g_source[i].nb >= 0)
		{
			GetCountText(g_source[i].nb, text);
			DrawTextLeft(m_pPixmap, POINT(LEFTX, y + 20), text, FONTWHITE);
		}
	}

	p = &g_source[g_choice];
	GetSourceName(p, text);
	y = DrawLines(m_pPixmap, POINT(RIGHTX, 76), text, RIGHTDX, FONTGOLD) + 6;
	if (g_bDone)
	{
		nb[0] = g_nbNew;
		nb[1] = g_nbHave;
		nb[2] = g_nbFull;
		nb[3] = g_nbBad;
		for (i = 0; i < 4; i++)
		{
			if (nb[i] == 0 && i > 0) continue;
			LoadString(result[i], res, sizeof(res));
			sprintf(text, res, nb[i], NBCUSTOM);
			y = DrawLines(m_pPixmap, POINT(RIGHTX, y), text, RIGHTDX, FONTWHITE) + 6;
		}
	}
	else
	{
		if (p->nb > 0) GetCountText(p->nb, text);
		else LoadString((p->nb == 0) ? TX_IMPORTZERO : TX_IMPORTBADZIP, text, sizeof(text));
		y = DrawLines(m_pPixmap, POINT(RIGHTX, y), text, RIGHTDX, FONTWHITE) + 6;
		if (p->nb > 0)
		{
			LoadString(TX_IMPORTFREE, res, sizeof(res));
			sprintf(text, res, g_nbFree);
			DrawLines(m_pPixmap, POINT(RIGHTX, y), text, RIGHTDX, FONTWHITE);
		}
	}
	if (g_bDone || p->nb <= 0) return;
	LoadString(TX_IMPORTDO, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTDOX + DIMBUTTONX + 6, IMPORTDOY + 12), text, FONTWHITE);
}
