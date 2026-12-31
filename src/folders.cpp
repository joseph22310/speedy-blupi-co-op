// Folders.cpp
//

#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "def.h"
#include "coop.h"
#include "folders.h"
#include "hubcopy.h"
#include "levels.h"
#include "misc.h"

BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew);	// evcopy.cpp

// Not in the original: folders for the levels that the player has made or imported. They are only there to keep the page
// with all levels tidy (evlevels.cpp): each level still has its number and its file, data\u001-023.blp. Everything else in
// the game goes by the number, so the levels of a folder are in the order of their numbers too. When the player moves
// some, they get other numbers (LevelsRename).
//
// data\folders001.blp belongs to the save 1. It has a line for each folder: its name, a tab, and the numbers of its
// levels ("4-20,33"). If it isn't there, there are no folders.

static char		g_name[MAXFOLDER + 1][MAXFOLDERNAME + 1];
static int		g_nbFolder = 0;
static BYTE		g_folder[NBCUSTOM + 1];
static int		g_gamer = 0;		// whose are they?

static void GetFoldersPath(char* pPath)
{
	sprintf(pPath, "data\\folders%.3d.blp", g_gamer);
	AddUserPath(pPath);
}

void LevelGetPath(int gamer, int level, char* pPath)
{
	sprintf(pPath, "data\\u%.3d-%.3d.blp", gamer, level);	// as in CDecor::GetMissionPath
	AddUserPath(pPath);
}

BOOL LevelIsThere(int gamer, int level)
{
	char	path[MAX_PATH];

	LevelGetPath(gamer, level, path);
	return GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES;
}

static int CompareNumbers(const void* pA, const void* pB)
{
	return *(const int*)pA - *(const int*)pB;		// LevelFile begins with it too
}

// "u001-023.blp". From the level 1000 on, it has more digits.

static BOOL IsLevelFile(const char* pName, int gamer, const char* pEnd, int* pLevel)
{
	int		save, lg = 0;

	if (sscanf(pName + 1, "%d-%d%n", &save, pLevel, &lg) != 2 || save != gamer) return FALSE;
	return ISCUSTOM(*pLevel) && _stricmp(pName + 1 + lg, pEnd) == 0;
}

// Most of the numbers are not used, so it looks at the files that are there.

int LevelsFind(int gamer, LevelFile** ppList)
{
	WIN32_FIND_DATA	data;
	HANDLE		hFind;
	LevelFile*	pList = NULL;
	LevelFile*	pNew;
	char		path[MAX_PATH];
	int			nb = 0, max = 0, level;

	*ppList = NULL;
	sprintf(path, "data\\u%.3d-*.blp", gamer);
	AddUserPath(path);
	hFind = FindFirstFile(path, &data);
	if (hFind == INVALID_HANDLE_VALUE) return 0;
	do
	{
		if (!IsLevelFile(data.cFileName, gamer, ".blp", &level)) continue;
		if (nb == max)
		{
			max = 2 * max + 100;
			pNew = (LevelFile*)realloc(pList, max * sizeof(LevelFile));
			if (pNew == NULL) break;
			pList = pNew;
		}
		pList[nb].number = level;
		pList[nb].size = data.nFileSizeLow;
		pList[nb++].time = data.ftLastWriteTime;
	}
	while (FindNextFile(hFind, &data));
	FindClose(hFind);
	if (nb > 1) qsort(pList, nb, sizeof(LevelFile), CompareNumbers);
	*ppList = pList;
	return nb;
}

int LevelsFindNext(int gamer, int number)
{
	for (; number <= NBCUSTOM; number++)
	{
		if (ISCUSTOM(number) && !LevelIsThere(gamer, number) && !HubCopyIsTaken(gamer, number)) return number;
	}
	return 0;
}

static void TakeName(char* pName, const char* pText)
{
	int		i, lg = 0;

	for (i = 0; pText[i] != 0 && lg < MAXFOLDERNAME; i++)
	{
		if ((BYTE)pText[i] >= ' ' && (pText[i] != ' ' || lg > 0)) pName[lg++] = pText[i];
	}
	while (lg > 0 && pName[lg - 1] == ' ') lg--;
	pName[lg] = 0;
}

static void ReadNumbers(const char* pText, int folder)
{
	int		first, last, lg;

	while (sscanf(pText, "%d%n", &first, &lg) == 1)
	{
		pText += lg;
		last = first;
		if (*pText == '-' && sscanf(pText + 1, "%d%n", &last, &lg) == 1) pText += lg + 1;
		for (first = max(first, 1); first <= last && first <= NBCUSTOM; first++) g_folder[first] = folder;
		if (*pText != ',') return;
		pText++;
	}
}

void FoldersRead(int gamer)
{
	static char	line[NBCUSTOM * 6 + 100];
	static BOOL	bThere[NBCUSTOM + 1];
	char	path[MAX_PATH];
	char*	pNumber;
	FILE*	file;
	LevelFile*	pList;
	int		i;
	BOOL	bGone = FALSE;

	g_gamer = gamer;
	g_nbFolder = 0;
	ZeroMemory(g_folder, sizeof(g_folder));
	GetFoldersPath(path);
	file = fopen(path, "rb");
	if (file == NULL) return;
	while (g_nbFolder < MAXFOLDER && fgets(line, sizeof(line), file) != NULL)
	{
		pNumber = strchr(line, '\t');
		if (pNumber == NULL) continue;
		*pNumber++ = 0;
		TakeName(g_name[g_nbFolder + 1], line);
		if (g_name[g_nbFolder + 1][0] == 0) continue;
		ReadNumbers(pNumber, ++g_nbFolder);
	}
	fclose(file);
	ZeroMemory(bThere, sizeof(bThere));
	for (i = LevelsFind(gamer, &pList) - 1; i >= 0; i--) bThere[pList[i].number] = TRUE;
	free(pList);
	for (i = 1; i <= NBCUSTOM; i++)		// a new level with this number doesn't belong to the folder
	{
		if (g_folder[i] == 0 || bThere[i]) continue;
		g_folder[i] = 0;
		bGone = TRUE;
	}
	if (bGone) FoldersWrite();
}

void FoldersNeed(int gamer)
{
	if (gamer != g_gamer) FoldersRead(gamer);
}

void FoldersForget()
{
	g_gamer = 0;
	g_nbFolder = 0;
	ZeroMemory(g_folder, sizeof(g_folder));
}

BOOL FoldersWrite()
{
	static char	text[MAXFOLDER * (MAXFOLDERNAME + 10) + NBCUSTOM * 6];
	char	path[MAX_PATH];
	int		folder, i, last, lg = 0;
	BOOL	bFirst;

	GetFoldersPath(path);
	if (g_nbFolder == 0 && GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES) return TRUE;
	for (folder = 1; folder <= g_nbFolder; folder++)
	{
		lg += sprintf(text + lg, "%s\t", g_name[folder]);
		bFirst = TRUE;
		for (i = 1; i <= NBCUSTOM; i++)
		{
			if (g_folder[i] != folder) continue;
			for (last = i; last < NBCUSTOM && g_folder[last + 1] == folder; last++);
			lg += sprintf(text + lg, (last > i) ? "%s%d-%d" : "%s%d", bFirst ? "" : ",", i, last);
			bFirst = FALSE;
			i = last;
		}
		lg += sprintf(text + lg, "\r\n");
	}
	return WriteWhole(path, text, lg, FALSE);
}

int FoldersGetNb()
{
	return g_nbFolder;
}

const char* FoldersGetName(int folder)
{
	return (folder >= 1 && folder <= g_nbFolder) ? g_name[folder] : "";
}

void FoldersSetName(int folder, const char* pName)
{
	char	name[MAXFOLDERNAME + 1];

	TakeName(name, pName);
	if (folder >= 1 && folder <= g_nbFolder && name[0] != 0) strcpy(g_name[folder], name);
}

int FoldersFind(const char* pName)
{
	char	name[MAXFOLDERNAME + 1];
	int		i;

	TakeName(name, pName);
	for (i = 1; i <= g_nbFolder; i++)
	{
		if (_stricmp(g_name[i], name) == 0) return i;
	}
	return 0;
}

int FoldersAdd(const char* pName)
{
	char	name[MAXFOLDERNAME + 1];

	TakeName(name, pName);
	if (g_nbFolder == MAXFOLDER || name[0] == 0) return 0;
	strcpy(g_name[++g_nbFolder], name);
	return g_nbFolder;
}

void FoldersRemove(int folder)
{
	int		i;

	if (folder < 1 || folder > g_nbFolder) return;
	for (i = folder; i < g_nbFolder; i++) strcpy(g_name[i], g_name[i + 1]);
	g_nbFolder--;
	for (i = 1; i <= NBCUSTOM; i++)
	{
		if (g_folder[i] == folder) g_folder[i] = 0;
		else if (g_folder[i] > folder) g_folder[i]--;
	}
}

void FoldersMove(int from, int to)
{
	char	name[MAXFOLDERNAME + 1];
	int		i, step = (to > from) ? 1 : -1;

	if (from < 1 || to < 1 || from > g_nbFolder || to > g_nbFolder || from == to) return;
	strcpy(name, g_name[from]);
	for (i = from; i != to; i += step) strcpy(g_name[i], g_name[i + step]);
	strcpy(g_name[to], name);
	for (i = 1; i <= NBCUSTOM; i++)
	{
		if (g_folder[i] == from) g_folder[i] = to;
		else if (step > 0 && g_folder[i] > from && g_folder[i] <= to) g_folder[i]--;
		else if (step < 0 && g_folder[i] >= to && g_folder[i] < from) g_folder[i]++;
	}
}

int FoldersGet(int level)
{
	return (level >= 1 && level <= NBCUSTOM) ? g_folder[level] : 0;
}

void FoldersPut(int level, int folder)
{
	if (level >= 1 && level <= NBCUSTOM && folder >= 0 && folder <= g_nbFolder) g_folder[level] = folder;
}

void FoldersChange(const int* pNew)
{
	static BYTE	old[NBCUSTOM + 1];
	int		i;

	memcpy(old, g_folder, sizeof(old));
	for (i = 1; i <= NBCUSTOM; i++) g_folder[pNew[i]] = old[i];
}

/////////////////////////////////////////////////////////////////////////////
// The files of the levels

int LevelsRecycle(int gamer, const int* pList, int nb)
{
	SHFILEOPSTRUCTW	op;
	WCHAR*			pFrom = (WCHAR*)calloc(nb + 1, MAX_PATH * sizeof(WCHAR));	// it needs two zeros at the end
	WCHAR			path[MAX_PATH];
	char			name[MAX_PATH];
	DWORD			lg, all = 0;
	int				i, gone = 0;

	if (pFrom == NULL || nb == 0)
	{
		free(pFrom);
		return 0;
	}
	for (i = 0; i < nb; i++)
	{
		LevelGetPath(gamer, pList[i], name);
		if (!LevelIsThere(gamer, pList[i]) || MultiByteToWideChar(CP_ACP, 0, name, -1, path, MAX_PATH) == 0) continue;
		lg = GetFullPathNameW(path, MAX_PATH, pFrom + all, NULL);
		if (lg == 0 || lg >= MAX_PATH)
		{
			pFrom[all] = 0;
			continue;
		}
		all += lg + 1;
	}
	if (all > 0)
	{
		ZeroMemory(&op, sizeof(op));
		op.wFunc = FO_DELETE;
		op.pFrom = pFrom;
		op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
		SHFileOperationW(&op);
	}
	free(pFrom);
	for (i = 0; i < nb; i++) gone += !LevelIsThere(gamer, pList[i]);
	return gone;
}

static void GetTempPath_(int gamer, int level, char* pPath)
{
	LevelGetPath(gamer, level, pPath);
	strcat(pPath, ".new");
}

// The levels of this list get the numbers that they have together, but in the order of the list. All of them, or none:
// returns FALSE if it isn't possible, for example because another program is reading one of the files. pNew has the new
// number for each one of NBCUSTOM + 1.
//
// In between, a file has a name with its new number. So if the computer stops just then, nothing is lost: LevelsRepair.

BOOL LevelsRename(int gamer, const int* pList, int nb, int* pNew)
{
	char	from[MAX_PATH], to[MAX_PATH];
	int*	pPlace = (int*)malloc(max(nb, 1) * sizeof(int));
	int		i, stop;

	for (i = 0; i <= NBCUSTOM; i++) pNew[i] = i;
	if (pPlace == NULL) return FALSE;
	memcpy(pPlace, pList, nb * sizeof(int));
	qsort(pPlace, nb, sizeof(int), CompareNumbers);

	for (stop = 0; stop < nb; stop++)
	{
		if (pList[stop] == pPlace[stop]) continue;
		LevelGetPath(gamer, pList[stop], from);
		GetTempPath_(gamer, pPlace[stop], to);
		if (!MoveFile(from, to)) break;
	}
	if (stop < nb)
	{
		for (i = stop - 1; i >= 0; i--)
		{
			if (pList[i] == pPlace[i]) continue;
			LevelGetPath(gamer, pList[i], from);
			GetTempPath_(gamer, pPlace[i], to);
			MoveFile(to, from);
		}
		free(pPlace);
		return FALSE;
	}
	for (i = 0; i < nb; i++)
	{
		if (pList[i] == pPlace[i]) continue;
		LevelGetPath(gamer, pPlace[i], to);
		GetTempPath_(gamer, pPlace[i], from);
		MoveFile(from, to);
		pNew[pList[i]] = pPlace[i];
	}
	free(pPlace);
	LevelsForget();
	return TRUE;
}

// The files that LevelsRename has not finished get their numbers, or a free one if it is taken.

void LevelsRepair(int gamer)
{
	WIN32_FIND_DATA	data;
	HANDLE	hFind;
	static int	found[NBCUSTOM];
	char	path[MAX_PATH], from[MAX_PATH], to[MAX_PATH];
	int		nb = 0, i, level;

	LevelGetPath(gamer, 1, path);
	strcpy(path + strlen(path) - 7, "*.blp.new");		// instead of "001.blp"
	hFind = FindFirstFile(path, &data);
	if (hFind == INVALID_HANDLE_VALUE) return;
	do
	{
		if (IsLevelFile(data.cFileName, gamer, ".blp.new", &level) && nb < NBCUSTOM) found[nb++] = level;
	}
	while (FindNextFile(hFind, &data));
	FindClose(hFind);
	for (i = 0; i < nb; i++)
	{
		GetTempPath_(gamer, found[i], from);
		level = found[i];
		if (LevelIsThere(gamer, level))
		{
			level = LevelsFindNext(gamer, 1);
			if (level == 0) return;
		}
		LevelGetPath(gamer, level, to);
		MoveFile(from, to);
	}
	LevelsForget();
}
