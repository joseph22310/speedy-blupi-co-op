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
#include "folders.h"
#include "game.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"
#include "pickfile.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "unzip.h"

void FitText(char* pText, int width);	// evcoop.cpp

// Not in the original: the page that imports all levels of a folder or of a zip file (WM_PHASE_IMPORT). These are in the
// folder User, like the levels that are imported one by one (WM_PHASE_READDESIGN), or the player picks them anywhere. Each
// level goes to the first number that is still free, so nothing is lost. Names can have all letters of Windows, so
// everything here works with WCHAR.

#define USERFOLDER		L"\\User"
#define MAXITEM			20000		// levels in one of them
#define MAXSOURCE		2000
#define MAXDEPTH		8			// folders in folders
#define MAXFILE			MAXLEVELFILE	// no level is larger
#define MAXTITLE		40			// letters, when it comes from the name of the file

enum
{
	SOURCE_PICKED,		// all that the player has picked: several of the next ones
	SOURCE_FILES,		// single levels that he has picked
	SOURCE_HERE,		// the levels that are directly in the folder User
	SOURCE_FOLDER,		// all in a folder, and in those that are in it
	SOURCE_ZIP
};

typedef struct ImportFrom
{
	int		kind;
	WCHAR	name[MAX_PATH];
	WCHAR	path[MAX_PATH];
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

typedef struct ImportMark
{
	ULONGLONG	level;			// without its title
	char		title[100];
	int			number;
}
Mark;

typedef struct					// a hub that seems to be there already
{
	BYTE*		pData;			// as it is in its file
	int			sizeData;
	BYTE*		pLevel;
	int			size;
	int			place;			// the number that it had
	int			rank;			// Mark: the one that it seems to be
	Mark		mark;
	BOOL		bTitle;
}
SameHub;

typedef struct ImportState		// while they are being imported
{
	BOOL	bUsed[NBCUSTOM + 1];
	Mark	mark[NBCUSTOM];
	int		nbMark;
	int		nbOld;			// so many of them were there before
	int		place;			// the numbers before this one are used
	int		first;			// the first new level
	char	temp[MAX_PATH];
}
State;

static Source*	g_source = NULL;
static int		g_nbSource = 0;
static Source*	g_pick = NULL;		// for SOURCE_PICKED: what the player has picked. The single levels are the first one of them
static int		g_nbPick = 0;
static WCHAR**	g_pickFile = NULL;	// the single levels
static int		g_nbPickFile = 0;
static int		g_nbPickBad = 0;	// the way to them is too long
static BOOL		g_bPickNew;			// the next one takes the place of the others
static int		g_choice = 0;
static Item**	g_item = NULL;
static int		g_nbItem = 0;
static BOOL		g_bDone = FALSE;	// what has happened, for the page
static int		g_nbNew, g_nbHave, g_nbSame, g_nbFull, g_nbBad;
static BOOL		g_bMusic = FALSE;	// he has dropped a MIDI file here

const WCHAR* GetUserFolder()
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

// Returns FALSE if it can't be read.

static BOOL FindItems(const Source* pSource)
{
	FILE*	file;
	BOOL	bOK = TRUE;
	int		i;

	FreeItems();
	if (pSource->kind == SOURCE_FILES)
	{
		for (i = 0; i < g_nbPickFile; i++) AddItem(g_pickFile[i], NULL);
	}
	else if (pSource->kind == SOURCE_ZIP)
	{
		file = _wfopen(pSource->path, L"rb");
		bOK = (file != NULL && ZipCount(file, UseEntry, NULL) >= 0);
		if (file != NULL) fclose(file);
	}
	else FindInFolder(pSource->path, (pSource->kind == SOURCE_HERE) ? 0 : MAXDEPTH);
	if (g_nbItem > 0) qsort(g_item, g_nbItem, sizeof(Item*), CompareItems);
	return bOK;
}

static void CountSource(Source* pSource)
{
	int		i;

	if (pSource->bCounted) return;
	pSource->bCounted = TRUE;
	if (pSource->kind == SOURCE_PICKED)
	{
		pSource->nb = (g_nbPick == 1) ? -1 : 0;
		for (i = 0; i < g_nbPick; i++)
		{
			CountSource(&g_pick[i]);
			if (g_pick[i].nb >= 0) pSource->nb = max(pSource->nb, 0) + g_pick[i].nb;
		}
		return;
	}
	pSource->nb = FindItems(pSource) ? g_nbItem : -1;
	FreeItems();
}

// A folder or a zip file in the folder User, or this folder itself.

static void AddSource(int kind, const WCHAR* pName)
{
	Source*	p;

	if (g_source == NULL) g_source = (Source*)malloc((MAXSOURCE + 1) * sizeof(Source));
	if (g_source == NULL || g_nbSource == MAXSOURCE) return;
	if (wcslen(GetUserFolder()) + 1 + wcslen(pName) + 1 > MAX_PATH) return;
	p = &g_source[g_nbSource++];
	ZeroMemory(p, sizeof(Source));
	p->kind = kind;
	wcscpy(p->name, pName);
	wcscpy(p->path, GetUserFolder());
	if (kind == SOURCE_HERE) return;
	wcscat(p->path, L"\\");
	wcscat(p->path, pName);
}

static void FreePick()
{
	int		i;

	for (i = 0; i < g_nbPickFile; i++) free(g_pickFile[i]);
	free(g_pickFile);
	free(g_pick);
	g_pickFile = NULL;
	g_pick = NULL;
	g_nbPickFile = g_nbPick = g_nbPickBad = 0;
}

// The player has picked this.

static void UsePick(const WCHAR* pPath, BOOL bFolder)
{
	Source*	p;
	int		lg = wcslen(pPath), kind = bFolder ? SOURCE_FOLDER : IsLevelName(pPath) ? SOURCE_FILES : SOURCE_ZIP;

	if (g_bPickNew) FreePick();
	g_bPickNew = FALSE;
	if (g_pick == NULL) g_pick = (Source*)malloc(MAXSOURCE * sizeof(Source));
	if (g_pickFile == NULL) g_pickFile = (WCHAR**)malloc(MAXITEM * sizeof(WCHAR*));
	if (g_pick == NULL || g_pickFile == NULL || lg >= MAX_PATH || g_nbPickFile == MAXITEM)
	{
		g_nbPickBad++;
		return;
	}
	if (kind == SOURCE_FILES)
	{
		g_pickFile[g_nbPickFile] = _wcsdup(pPath);
		if (g_pickFile[g_nbPickFile] == NULL) return;
		g_nbPickFile++;
		if (g_nbPickFile > 1) return;		// they are together
	}
	if (g_nbPick == MAXSOURCE)
	{
		g_nbPickBad++;
		return;
	}
	p = &g_pick[g_nbPick++];
	ZeroMemory(p, sizeof(Source));
	p->kind = kind;
	wcscpy(p->path, pPath);
	for (; lg > 0 && pPath[lg - 1] == '\\'; lg--) p->path[lg - 1] = 0;	// a whole drive: "D:\"
	wcscpy(p->name, GetFileName(p->path));
	if (wcslen(p->name) == 2 && p->name[1] == ':') p->name[1] = 0;
}

// It is above the others.

static void AddPick()
{
	Source*	p;

	if (g_nbPick == 0 || g_source == NULL) return;
	qsort(g_pick, g_nbPick, sizeof(Source), CompareSources);
	memmove(g_source + 1, g_source, g_nbSource * sizeof(Source));
	g_nbSource++;
	p = &g_source[0];
	ZeroMemory(p, sizeof(Source));
	p->kind = SOURCE_PICKED;
	if (g_nbPick == 1 && g_nbPickFile <= 1) wcscpy(p->name, g_pick[0].name);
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
	for (lg = 0; lg < g_nbSource; lg++)		// not the folder with the pictures of levels
	{
		if (g_source[lg].kind != SOURCE_FOLDER || _wcsicmp(g_source[lg].name, MAPSFOLDER) != 0) continue;
		CountSource(&g_source[lg]);
		if (g_source[lg].nb == 0) g_source[lg--] = g_source[--g_nbSource];
	}
	if (g_nbSource > 0) qsort(g_source, g_nbSource, sizeof(Source), CompareSources);
}

/////////////////////////////////////////////////////////////////////////////

// The same level with the same title doesn't need to be there twice. If one of them has no title, only the rest counts.

static void GetMark(const BYTE* pLevel, int size, Mark* pMark)
{
	pMark->number = 0;
	pMark->level = LevelGetMark(pLevel, size);
	strcpy(pMark->title, ((const DescFile*)pLevel)->name);	// CoopCheckLevel has looked for its end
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
	fseek(file, 0, SEEK_END);
	*pSize = ftell(file);
	fseek(file, 0, SEEK_SET);
	pData = (*pSize >= 0 && *pSize <= MAXFILE) ? (BYTE*)malloc(*pSize + 1) : NULL;
	if (pData != NULL) *pSize = fread(pData, 1, *pSize, file);
	fclose(file);
	return pData;
}

// Makes the level like the one that the player would get with the other page, but if it has no title, the name of its file is
// there instead. Returns FALSE if it isn't one.

BOOL CEvent::ImportPrepare(BYTE* pData, int size, const WCHAR* pName, BOOL* pbTitle)
{
	DescFile*	pDesc = (DescFile*)pData;

	*pbTitle = TRUE;
	if (size < (int)sizeof(DescFile)) return FALSE;
	if (pDesc->majRev == 1 && pDesc->minRev >= 3 && pDesc->name[0] == 0)
	{
		if (pDesc->LEVELPLACE == 0) GetTitle(pName, pDesc->name); // else it comes from a hub, and there this name has been made
		*pbTitle = FALSE;
	}
	pDesc->LEVELPLACE = 0;
	LevelSetNumber(pData, 0);
	m_pDecor->ImportLevel(pData, size);
	return TRUE;
}

static BOOL WriteItem(const char* pPath, const BYTE* pData, int size)
{
	FILE*	file = fopen(pPath, "wb");
	BOOL	bOK;

	if (file == NULL) return FALSE;
	bOK = (fwrite(pData, size, 1, file) == 1);
	if (fclose(file) != 0) bOK = FALSE;
	return bOK;
}

// The levels of a folder or a zip file get a folder of their own on the page of all levels. If there is one with this name
// already, they are added to it. Returns 0 for single levels: they are in none.

static int ImportFolder(const Source* pSource)
{
	char	name[MAX_PATH];
	int		folder, lg;

	if (pSource->kind == SOURCE_HERE || pSource->kind == SOURCE_FILES) return 0;
	ZeroMemory(name, sizeof(name));
	WideCharToMultiByte(CP_ACP, 0, pSource->name, -1, name, MAX_PATH - 1, NULL, NULL);
	lg = strlen(name);
	if (pSource->kind == SOURCE_ZIP && lg > 4 && _stricmp(name + lg - 4, ".zip") == 0) name[lg - 4] = 0;
	folder = FoldersFind(name);
	return (folder != 0) ? folder : FoldersAdd(name);
}

static BOOL IsMark(const Mark* pOld, const Mark* pNew, BOOL bTitle)
{
	return pOld->level == pNew->level && (!bTitle || pOld->title[0] == 0 || strcmp(pOld->title, pNew->title) == 0);
}

// Writes one of them. Returns its number, or 0.

int CEvent::ImportPut(const Source* pSource, State* p, const BYTE* pData, int size, const ImportMark* pMark, int* pFolder)
{
	char	file[MAX_PATH];

	for (; p->place <= NBCUSTOM && p->bUsed[p->place]; p->place++);
	if (p->place > NBCUSTOM)
	{
		g_nbFull++;
		return 0;
	}
	m_pDecor->GetMissionPath(file, m_gamer, p->place, TRUE);
	if (!WriteItem(p->temp, pData, size) || !MoveFile(p->temp, file))
	{
		g_nbBad++;
		return 0;
	}
	p->bUsed[p->place] = TRUE;
	p->mark[p->nbMark] = *pMark;		// there can't be more than numbers
	p->mark[p->nbMark++].number = p->place;
	if (p->first == 0) p->first = p->place;
	if (*pFolder == -1) *pFolder = ImportFolder(pSource);
	FoldersPut(p->place, *pFolder);
	g_nbNew++;
	return p->place;
}

void CEvent::ImportSource(const Source* pSource, State* p)
{
	static int	place[NBCUSTOM + 1];	// the levels of a hub: which numbers they have now
	std::vector<SameHub>	same;
	std::vector<int>		hub;
	SameHub	here;
	Mark	mark;
	char	file[MAX_PATH];
	FILE*	pZip = NULL;
	BYTE*	pData;
	BYTE*	pLevel;
	int		i, j, size, sizeData, old, number, folder = -1;
	BOOL	bTitle, bOK, bHub;

	bOK = FindItems(pSource);
	if (bOK && pSource->kind == SOURCE_ZIP)
	{
		pZip = _wfopen(pSource->path, L"rb");
		bOK = (pZip != NULL);
	}
	if (!bOK)
	{
		FreeItems();
		g_nbBad++;
		return;
	}
	ZeroMemory(place, sizeof(place));
	for (i = 0; i < g_nbItem; i++)
	{
		pData = ReadItem(g_item[i], pZip, &sizeData);
		old = (pData != NULL && sizeData >= (int)sizeof(DescFile) && ISCUSTOM(((DescFile*)pData)->LEVELPLACE)) ? ((DescFile*)pData)->LEVELPLACE : 0;
		bOK = (pData != NULL && ImportPrepare(pData, sizeData, g_item[i]->path, &bTitle));
		pLevel = bOK ? m_pDecor->ReadLevelData(pData, sizeData, &size) : NULL;
		if (pLevel == NULL || !CoopCheckLevel(pLevel, size))
		{
			free(pData);
			free(pLevel);
			g_nbBad++;
			continue;
		}
		GetMark(pLevel, size, &mark);
		bHub = (((DescFile*)pLevel)->LEVELHUB != 0);
		for (j = 0; j < p->nbMark; j++)
		{
			if (IsMark(&p->mark[j], &mark, bTitle)) break;
		}
		if (j < p->nbMark)
		{
			if (old != 0) place[old] = p->mark[j].number;
			if (j < p->nbOld && old != 0 && bHub)	// its levels can be other ones now: see below
			{
				here.pData    = pData;
				here.sizeData = sizeData;
				here.pLevel   = pLevel;
				here.size     = size;
				here.place    = old;
				here.rank     = j;
				here.mark     = mark;
				here.bTitle   = bTitle;
				same.push_back(here);
				continue;
			}
			if (j < p->nbOld) g_nbHave++;
			else g_nbSame++;		// several files have the same level: it is imported once
			free(pData);
			free(pLevel);
			continue;
		}
		free(pLevel);
		number = ImportPut(pSource, p, pData, sizeData, &mark, &folder);
		free(pData);
		if (number == 0) continue;
		if (old != 0) place[old] = number;
		if (bHub) hub.push_back(number);
	}

	// A hub that is there already, but one of its doors leads to another level than before: this is a new hub. Then it is also
	// another one for the door that leads to it.
	do
	{
		bOK = TRUE;
		for (i = (int)same.size() - 1; i >= 0; i--)	// those that are in another one come after it
		{
			if (same[i].pData == NULL) continue;
			for (j = same[i].rank; j < p->nbOld; j++)
			{
				if (!IsMark(&p->mark[j], &same[i].mark, same[i].bTitle)) continue;
				m_pDecor->GetMissionPath(file, m_gamer, p->mark[j].number, TRUE);
				if (HubSameDoors(file, same[i].pLevel, same[i].size, place)) break;
			}
			if (j == same[i].rank) continue;
			bOK = FALSE;
			if (j < p->nbOld)
			{
				same[i].rank = j;
				place[same[i].place] = p->mark[j].number;
				continue;
			}
			number = ImportPut(pSource, p, same[i].pData, same[i].sizeData, &same[i].mark, &folder);
			free(same[i].pData);
			free(same[i].pLevel);
			same[i].pData = NULL;
			place[same[i].place] = number;
			if (number != 0) hub.push_back(number);
		}
	}
	while (!bOK);
	for (i = 0; i < (int)same.size(); i++)
	{
		if (same[i].pData == NULL) continue;
		free(same[i].pData);
		free(same[i].pLevel);
		g_nbHave++;
	}
	for (i = 0; i < (int)hub.size(); i++)
	{
		m_pDecor->GetMissionPath(file, m_gamer, hub[i], TRUE);
		HubMapDoors(file, place);
	}
	if (pZip != NULL) fclose(pZip);
	FreeItems();
}

// bStay: in the editor. The level that is open there keeps its number, also if it has no file yet.

void CEvent::ImportAll(BOOL bStay)
{
	State*	p = (State*)calloc(1, sizeof(State));
	LevelFile*	pList;
	const LevelInfo*	pInfo;
	int		i, nb;

	if (p == NULL) return;
	g_nbNew = g_nbHave = g_nbSame = g_nbFull = g_nbBad = 0;
	WaitMouse(TRUE);

	// What is already there?
	nb = LevelsFind(m_gamer, &pList);
	for (i = 0; i < nb; i++)
	{
		p->bUsed[pList[i].number] = TRUE;
		pInfo = LevelGetInfo(m_pDecor, m_gamer, &pList[i]);
		if (!pInfo->bGood) continue;
		p->mark[p->nbMark].level = pInfo->mark;
		p->mark[p->nbMark].number = pList[i].number;
		strcpy(p->mark[p->nbMark++].title, pInfo->title);
	}
	free(pList);

	p->bUsed[TESTCUSTOM] = TRUE;
	p->nbOld = p->nbMark;
	if (bStay) p->bUsed[m_private] = TRUE;

	FoldersRead(m_gamer);
	strcpy(p->temp, "data\\import.tmp");
	AddUserPath(p->temp);
	p->place = 1;
	if (g_source[g_choice].kind == SOURCE_PICKED)
	{
		g_nbBad = g_nbPickBad;
		for (i = 0; i < g_nbPick; i++) ImportSource(&g_pick[i], p);
	}
	else ImportSource(&g_source[g_choice], p);
	remove(p->temp);
	if (p->first != 0)
	{
		FoldersWrite();
		if (!bStay) m_private = p->first;		// the page of all levels shows them
		WriteInfo(m_gamer);			// now he has levels in this save
	}
	free(p);
	WaitMouse(FALSE);
	g_bDone = TRUE;
}

// The player picks files or folders in a window of Windows. Then they are the first thing on the page.

void CEvent::ImportPick(BOOL bFolder)
{
	char	text[100];
	WCHAR	title[100];

	LoadString(bFolder ? TX_IMPORTFOLDERTIP : TX_IMPORTFILESTIP, text, 100);
	ZeroMemory(title, sizeof(title));
	MultiByteToWideChar(CP_ACP, 0, text, -1, title, 99);
	g_bPickNew = TRUE;
	if (!PickFiles(m_hWnd, bFolder ? PICK_FOLDERS : PICK_LEVELS, title, UsePick) || m_phase != WM_PHASE_IMPORT) return;
	g_bMusic = FALSE;
	WaitMouse(TRUE);
	FindSources();
	AddPick();
	g_choice = 0;
	g_bDone = FALSE;
	ImportShow();
	WaitMouse(FALSE);
}

// The same for what he drops on the window, and here all is imported at once. Returns the text that tells what has happened,
// and the number for it.

int CEvent::ImportDrop(WCHAR** ppPath, int nb, BOOL bStay, int* pValue)
{
	DWORD	attributes;
	int		i;

	*pValue = 0;
	g_bMusic = (nb == 0);
	if (nb == 0)
	{
		ImportShow();
		return 0;
	}
	WaitMouse(TRUE);
	FreePick();
	g_bPickNew = FALSE;
	for (i = 0; i < nb; i++)
	{
		attributes = GetFileAttributesW(ppPath[i]);
		if (attributes != INVALID_FILE_ATTRIBUTES) UsePick(ppPath[i], (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
	}
	FindSources();
	AddPick();
	g_choice = 0;
	g_bDone = FALSE;
	g_nbNew = g_nbHave = g_nbSame = g_nbFull = g_nbBad = 0;
	if (g_nbPick > 0 && g_nbSource > 0)
	{
		CountSource(&g_source[0]);
		if (g_source[0].nb > 0) ImportAll(bStay);
	}
	WaitMouse(FALSE);
	if (!bStay)
	{
		ImportShow();
		return 0;
	}
	*pValue = (g_nbNew > 0) ? g_nbNew : (g_nbFull > 0) ? g_nbFull : (g_nbHave > 0) ? g_nbHave : g_nbBad;
	if (g_nbNew > 0) return TX_IMPORTED;
	if (g_nbFull > 0) return TX_IMPORTFULL;
	if (g_nbHave > 0) return TX_IMPORTHAVE;
	if (g_nbBad > 0) return TX_IMPORTBAD;
	return (g_nbSource > 0 && g_source[0].nb < 0) ? TX_IMPORTBADZIP : TX_IMPORTZERO;
}

/////////////////////////////////////////////////////////////////////////////

void CEvent::ImportInit()
{
	FreePick();
	FindSources();
	g_choice = 0;
	g_bDone = g_bMusic = FALSE;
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
	SetHide(WM_BUTTON12, g_nbSource == 0 || g_source[g_choice].nb <= 0 || g_bDone || g_bMusic);
	m_textToolTips[0] = 0;		// this button can be gone
}

void CEvent::ImportChoose(int choice)
{
	if (choice < 0 || choice >= g_nbSource) return;
	if (choice != g_choice) g_bDone = FALSE;
	g_bMusic = FALSE;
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
		ImportShow();
	}
	if (message == WM_BUTTON13) ImportPick(FALSE);
	if (message == WM_BUTTON14) ImportPick(TRUE);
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

void GetFolderText(char* pText)
{
	WCHAR	path[MAX_PATH];

	ZeroMemory(pText, MAX_PATH);
	if (GetFullPathNameW(GetUserFolder(), MAX_PATH, path, NULL) == 0) wcscpy(path, GetUserFolder());
	WideCharToMultiByte(CP_ACP, 0, path, -1, pText, MAX_PATH - 1, NULL, NULL);
}

static void GetSourceName(const Source* pSource, char* pText)
{
	char	res[200], folder[MAX_PATH];

	if (pSource->kind == SOURCE_PICKED && pSource->name[0] == 0)
	{
		LoadString(TX_IMPORTPICKED, res, sizeof(res));
		sprintf(pText, res, g_nbPick + max(g_nbPickFile - 1, 0));
		return;
	}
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

// Where will they be on the page of all levels?

static void GetPlaceText(const Source* pSource, char* pText)
{
	int		kind = pSource->kind;

	pText[0] = 0;
	if (kind == SOURCE_PICKED && g_nbPick > 1)
	{
		LoadString(TX_IMPORTINTOALL, pText, 200);
		return;
	}
	if (kind == SOURCE_PICKED) kind = g_pick[0].kind;
	if (kind != SOURCE_HERE && kind != SOURCE_FILES) LoadString(TX_IMPORTINTO, pText, 200);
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
	static const int	result[5] = { TX_IMPORTED, TX_IMPORTSAME, TX_IMPORTHAVE, TX_IMPORTFULL, TX_IMPORTBAD };
	const Source*	p;
	char	text[600], res[300], folder[MAX_PATH];
	int		i, y, nb[5], first = g_choice / IMPORTROWS * IMPORTROWS;

	LoadString(TX_IMPORTALL, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	LoadString(TX_IMPORTFILES, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTDOX + DIMBUTTONX + 6, IMPORTFILESY + 12), text, FONTWHITE);
	LoadString(TX_IMPORTFOLDER, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTDOX + DIMBUTTONX + 6, IMPORTFOLDERY + 12), text, FONTWHITE);
	if (g_nbSource == 0 && g_bMusic)
	{
		LoadString(TX_DROPMUSIC, text, 100);
		DrawLines(m_pPixmap, POINT(58, 76), text, 236, FONTWHITE);
		return;
	}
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

	if (g_bMusic)
	{
		LoadString(TX_DROPMUSIC, text, 100);
		DrawLines(m_pPixmap, POINT(RIGHTX, 76), text, RIGHTDX, FONTGOLD);
		return;
	}
	p = &g_source[g_choice];
	GetSourceName(p, text);
	y = DrawLines(m_pPixmap, POINT(RIGHTX, 76), text, RIGHTDX, FONTGOLD) + 6;
	if (g_bDone)
	{
		nb[0] = g_nbNew;
		nb[1] = g_nbSame;
		nb[2] = g_nbHave;
		nb[3] = g_nbFull;
		nb[4] = g_nbBad;
		for (i = 0; i < 5; i++)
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
			LoadString(TX_IMPORTFREE, text, sizeof(text));
			y = DrawLines(m_pPixmap, POINT(RIGHTX, y), text, RIGHTDX, FONTWHITE) + 6;
			GetPlaceText(p, text);
			DrawLines(m_pPixmap, POINT(RIGHTX, y), text, RIGHTDX, FONTWHITE);
		}
	}
	if (g_bDone || p->nb <= 0) return;
	LoadString(TX_IMPORTDO, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTDOX + DIMBUTTONX + 6, IMPORTDOY + 12), text, FONTWHITE);
}
