// EvLevels.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "folders.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "text.h"

// Not in the original: the page with small pictures of all levels that the player has made in this save (WM_PHASE_LEVELS).
// It comes before the page of one level (WM_PHASE_INFO). The one under the mouse becomes larger.
//
// At first there are the folders (folders.cpp), then the levels that are in none, and a place for a new one. When a folder
// is open, only its levels are there. With Ctrl or Shift, the player selects several levels: he can delete them, or take
// them with the mouse to another place in the list, or into a folder. The levels are always in the order of their numbers, so
// they get other ones then.
//
// When the player types something, the page only has the levels with it in their title, in the name of who made them, or at
// the beginning of their number, from all folders, and the folders with such a name. Esc brings all of them back.

#define COLUMNS		5
#define ROWS		4
#define PERPAGE		(COLUMNS * ROWS)
#define GRIDX		52
#define GRIDY		69
#define STEPX		108
#define STEPY		77
#define TILEDX		82			// the small picture
#define TILEDY		62
#define BIGDX		206			// the large one: this is how CDecor::DrawMap makes them
#define BIGDY		158
#define BIGTEXT		38			// below it
#define BIGTIME		120			// so long, it becomes larger, in milliseconds
#define STEPTIME	12			// so long, pictures are made before the page is drawn again
#define LOOKTIME	3			// and so long, it looks at other files
#define MAXPICTURE	(6 * PERPAGE)	// so many stay in memory

typedef struct
{
	FILETIME	time;
	DWORD		size;
	BOOL		bThere;
}
FileState;

typedef struct
{
	int			gamer, number;
	FILETIME	time;			// of its file
	DWORD		size;
	DWORD		used;			// when it was needed the last time
	BOOL		bGood;			// it isn't damaged
	BOOL		bBattle;
	char		title[100];
	char		maker[COOP_NAME + 1];	// or empty
	DWORD		tile[TILEDX * TILEDY];
	DWORD		big[BIGDX * BIGDY];
}
LevelPicture;

enum
{
	ENTRY_BACK,			// out of the folder
	ENTRY_FOLDER,		// number: which one
	ENTRY_LEVEL,		// number: that of the level
	ENTRY_NEW			// number: the one that a new level gets
};

typedef struct
{
	int		kind, number;
}
Entry;

enum
{
	PANEL_NONE,
	PANEL_DELETE,		// really?
	PANEL_NEW,			// the name of a new folder
	PANEL_NAME,			// another name for one of them
	PANEL_HUB			// the name of a new hub
};

typedef struct			// where it goes when the player lets it go here
{
	BOOL	bOK;
	int		index;		// of the entry
	BOOL	bInto;		// into this folder, or out of the one that is open
	BOOL	bRight;		// behind this entry
}
Drop;

static FileState		g_file[NBCUSTOM + 1];
static int				g_nbFile = 0;		// the highest number with a file
static LevelPicture*	g_picture[MAXPICTURE];
static DWORD			g_used = 0;
static Entry			g_entry[MAXFOLDER + NBCUSTOM + 2];
static int				g_nbEntry = 0;
static int				g_folder = 0;		// the one that is open, or 0
static int				g_nbPage = 1;
static int				g_page = 0;
static int				g_large = -1;		// the entry that is larger, or -1
static DWORD			g_largeTime = 0;	// since when
static BOOL				g_bKeys = FALSE;	// he has chosen it with the keys
static POINT			g_mouse;

static BOOL				g_bSelected[NBCUSTOM + 1];
static BOOL				g_bFolderSelected[MAXFOLDER + 1];
static int				g_anchor = -1;		// the entry where the range of Shift begins
static int				g_press = -1;		// the entry where he has pressed the button
static BOOL				g_bPressCtrl, g_bPressShift;
static POINT			g_pressPos;
static BOOL				g_bDrag = FALSE;	// it goes with the mouse
static DWORD			g_turnTime = 0;		// since when is the mouse on one of the arrows then?
static int				g_turn = 0;
static BOOL				g_bBar = FALSE;		// the mouse moves the bar of the pages
static int				g_panel = PANEL_NONE;
static int				g_panelFolder;		// for PANEL_NAME
static BOOL				g_bHubGame = FALSE;	// the new hub also becomes one of the games of this save

#define DRAGMOVE	6				// so far, it's still a click
#define BARPAGES	4				// with so many pages, there is a bar to go through them
#define BARX		(GRIDX + 4)
#define BARDX		(COLUMNS * STEPX - 8)
#define BARY		388
#define BARDY		10
#define TURNTIME	600
#define PANELX		150
#define PANELY		150
#define PANELDX		340
#define PANELDY		112
#define PANELMORE	34			// that for a new hub is higher: it says which doors it gets

#define MAXFIND		30				// letters
#define FINDX		140				// the field for them, where the title of the page is
#define FINDY		32
#define FINDDX		360
#define FINDDY		24
#define FINDTEXT	230				// so wide can they become
#define FINDICON	478				// the button that opens and closes it
#define FINDTIME	60				// so long, it looks for levels at once. The others come while the page is there

static BOOL				g_bFind = FALSE;	// the field is there
static char				g_find[MAXFIND + 1];	// nothing: the page is as usual
static int				g_findNext;			// the number of the level to look at next
static int				g_lookNext;			// the same for LookAtMore
static int				g_nbFound;			// so many levels
static int				g_findPage = -1;	// where he was before. -1: he has opened a level since then

// Which numbers are used?

static int GetNewNumber(int last)
{
	int		i;

	for (i = last + 1; i <= NBCUSTOM; i++)
	{
		if (ISCUSTOM(i) && !g_file[i].bThere) return i;
	}
	for (i = 1; i <= last; i++)
	{
		if (ISCUSTOM(i) && !g_file[i].bThere) return i;
	}
	return 0;
}

static void AddEntry(int kind, int number)
{
	g_entry[g_nbEntry].kind = kind;
	g_entry[g_nbEntry].number = number;
	g_nbEntry++;
}

static void CountPages()
{
	g_nbPage = max((g_nbEntry - 1) / PERPAGE + 1, 1);
}

static BOOL IsFinding()
{
	return g_find[0] != 0;
}

// Without its accent, and small.

static char SimpleLetter(char c)
{
	static const char	letter[] = "aaaaaaaceeeeiiiidnoooooxouuuuyts";	// from the letter 0xC0 on

	if ((BYTE)c == 0xFF) return 'y';
	if ((BYTE)c >= 0xC0) return letter[c & 31];
	return (c >= 'A' && c <= 'Z') ? c + 'a' - 'A' : c;
}

// Is this word in the text? bBegin: only at its beginning.

static BOOL HasWord(const char* pText, const char* pWord, int lg, BOOL bBegin)
{
	int		i;

	for (; *pText != 0; pText++)
	{
		for (i = 0; i < lg && pText[i] != 0 && SimpleLetter(pText[i]) == SimpleLetter(pWord[i]); i++);
		if (i == lg) return TRUE;
		if (bBegin) break;
	}
	return FALSE;
}

// Each word must be in one of these texts. "#12" is only for the number.

static BOOL IsWanted(const char* pTitle, const char* pMaker, const char* pNumber)
{
	const char*	p = g_find;
	int			lg;

	while (TRUE)
	{
		while (*p == ' ') p++;
		if (*p == 0) return TRUE;
		for (lg = 0; p[lg] != 0 && p[lg] != ' '; lg++);
		if (!HasWord(pTitle, p, lg, FALSE) && !HasWord(pMaker, p, lg, FALSE) && !HasWord(pNumber, p, lg, TRUE) &&
			!(p[0] == '#' && HasWord(pNumber, p + 1, lg - 1, TRUE))) return FALSE;
		p += lg;
	}
}

// Looks at more levels, for so many milliseconds. With thousands of them, the first time takes a while.

static void FindMore(int gamer, DWORD time)
{
	const char*	pTitle;
	const char*	pMaker;
	LevelFile	file;
	DWORD		start = GetTickCount();
	char		number[20];

	while (g_findNext <= g_nbFile && GetTickCount() - start < time)
	{
		file.number = g_findNext++;
		if (!g_file[file.number].bThere) continue;
		file.size = g_file[file.number].size;
		file.time = g_file[file.number].time;
		LevelGetNames(gamer, &file, &pTitle, &pMaker);
		sprintf(number, "%d", file.number);
		if (!IsWanted(pTitle, pMaker, number)) continue;
		AddEntry(ENTRY_LEVEL, file.number);
		g_nbFound++;
	}
	CountPages();
}

// Opens the files that nobody has opened yet, a few before each picture. For a new file, that takes much longer than later (Windows
// looks for viruses in it), and all of them are needed when levels are moved (HubRenumber) or when he looks for one.

static void LookAtMore(int gamer)
{
	const char*	pTitle;
	const char*	pMaker;
	LevelFile	file;
	LARGE_INTEGER	start, now, second;

	QueryPerformanceFrequency(&second);
	QueryPerformanceCounter(&start);
	for (now = start; g_lookNext <= g_nbFile && (now.QuadPart - start.QuadPart) * 1000 < LOOKTIME * second.QuadPart; QueryPerformanceCounter(&now))
	{
		file.number = g_lookNext++;
		if (!g_file[file.number].bThere) continue;
		file.size = g_file[file.number].size;
		file.time = g_file[file.number].time;
		LevelGetNames(gamer, &file, &pTitle, &pMaker);
	}
}

static void MakeEntries(int gamer)
{
	int		i, last = 0;

	g_nbEntry = 0;
	if (IsFinding())
	{
		for (i = 1; i <= FoldersGetNb(); i++)
		{
			if (IsWanted(FoldersGetName(i), "", "")) AddEntry(ENTRY_FOLDER, i);
		}
		g_findNext = 1;
		g_nbFound = 0;
		FindMore(gamer, FINDTIME);
		return;
	}
	if (g_folder != 0) AddEntry(ENTRY_BACK, 0);
	for (i = 1; i <= FoldersGetNb() && g_folder == 0; i++) AddEntry(ENTRY_FOLDER, i);
	for (i = 1; i <= g_nbFile; i++)
	{
		if (!g_file[i].bThere || FoldersGet(i) != g_folder) continue;
		AddEntry(ENTRY_LEVEL, i);
		last = i;
	}
	i = GetNewNumber(last);
	if (i != 0) AddEntry(ENTRY_NEW, i);
	CountPages();
}

static void FindFiles(int gamer)
{
	LevelFile*	pList;
	int			i, nb = LevelsFind(gamer, &pList);

	ZeroMemory(g_file, sizeof(g_file));
	g_nbFile = 0;
	g_lookNext = 1;
	for (i = 0; i < nb; i++)
	{
		g_nbFile = pList[i].number;
		g_file[g_nbFile].time = pList[i].time;
		g_file[g_nbFile].size = pList[i].size;
		g_file[g_nbFile].bThere = TRUE;
	}
	free(pList);
}

static LevelPicture* FindPicture(int gamer, int number)
{
	LevelPicture*	p;
	int				i;

	for (i = 0; i < MAXPICTURE; i++)
	{
		p = g_picture[i];
		if (p == NULL || p->gamer != gamer || p->number != number) continue;
		if (p->size != g_file[number].size || CompareFileTime(&p->time, &g_file[number].time) != 0) continue;
		p->used = ++g_used;
		return p;
	}
	return NULL;
}

// A place for a new one: that of an older one of the same level, or of the one that nobody has needed for the longest time.

static LevelPicture* NewPicture(int gamer, int number)
{
	int		i, best = 0;

	for (i = 0; i < MAXPICTURE; i++)
	{
		if (g_picture[i] == NULL)
		{
			g_picture[i] = (LevelPicture*)malloc(sizeof(LevelPicture));
			if (g_picture[i] == NULL) break;
			best = i;
			break;
		}
		if (g_picture[i]->gamer == gamer && g_picture[i]->number == number)
		{
			best = i;
			break;
		}
		if (g_picture[i]->used < g_picture[best]->used) best = i;
	}
	return g_picture[best];
}

static int GetFirst()
{
	return g_page * PERPAGE;
}

static int GetLast()
{
	return min(GetFirst() + PERPAGE, g_nbEntry) - 1;
}

static POINT GetTile(int index)
{
	int		i = index - GetFirst();

	return POINT(GRIDX + i % COLUMNS * STEPX + (STEPX - TILEDX) / 2, GRIDY + i / COLUMNS * STEPY);
}

static BOOL IsInGrid(POINT pos)
{
	return pos.x >= GRIDX && pos.y >= GRIDY && pos.x < GRIDX + COLUMNS * STEPX && pos.y < GRIDY + ROWS * STEPY;
}

// Which one is there, with its name? Returns -1 if there is none.

static int GetAt(POINT pos)
{
	int		index;

	if (!IsInGrid(pos)) return -1;
	index = GetFirst() + (pos.y - GRIDY) / STEPY * COLUMNS + (pos.x - GRIDX) / STEPX;
	return (index <= GetLast()) ? index : -1;
}

static int FindEntry(int kind, int number)
{
	int		i;

	for (i = 0; i < g_nbEntry; i++)
	{
		if (g_entry[i].kind == kind && (number == 0 || g_entry[i].number == number)) return i;
	}
	return -1;
}

// The page with this level.

static int FindPage(int number)
{
	int		index = FindEntry(ENTRY_LEVEL, number);

	if (index == -1) index = FindEntry(ENTRY_NEW, 0);
	return max(index, 0) / PERPAGE;
}

static void SetLarge(int index)
{
	if (index == g_large) return;
	g_large = index;
	g_largeTime = GetTickCount();
}

static void FitWidth(char* pText, int width, int font)
{
	int		lg = strlen(pText);

	while (lg > 2 && GetTextWidth(pText, font) > width) strcpy(pText + --lg - 2, "..");
}

static void DrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font)
{
	DrawText(pPixmap, POINT(x - GetTextWidth(pText, font) / 2, y), pText, font);
}

/////////////////////////////////////////////////////////////////////////////
// What is selected

static BOOL IsSelected(int index)
{
	if (index < 0 || index >= g_nbEntry) return FALSE;
	if (g_entry[index].kind == ENTRY_LEVEL) return g_bSelected[g_entry[index].number];
	return g_entry[index].kind == ENTRY_FOLDER && g_bFolderSelected[g_entry[index].number];
}

static void Select(int index, BOOL bSelect)
{
	if (index < 0 || index >= g_nbEntry) return;
	if (g_entry[index].kind == ENTRY_LEVEL) g_bSelected[g_entry[index].number] = bSelect;
	if (g_entry[index].kind == ENTRY_FOLDER) g_bFolderSelected[g_entry[index].number] = bSelect;
}

static void SelectNone()
{
	ZeroMemory(g_bSelected, sizeof(g_bSelected));
	ZeroMemory(g_bFolderSelected, sizeof(g_bFolderSelected));
}

static int CountSelected()
{
	int		i, nb = 0;

	for (i = 0; i < g_nbEntry; i++) nb += IsSelected(i);
	return nb;
}

// The levels that are selected, in their order. bAll: also those in the folders that are selected.

static int GetSelected(int* pList, BOOL bAll)
{
	int		i, nb = 0;

	for (i = 1; i <= g_nbFile; i++)
	{
		if (g_file[i].bThere && (g_bSelected[i] || (bAll && g_bFolderSelected[FoldersGet(i)]))) pList[nb++] = i;
	}
	return nb;
}

// For the pictures of levels, see evmaps.cpp.

int LevelsGetChosen(int* pList)
{
	static int	list[NBCUSTOM];

	return GetSelected((pList != NULL) ? pList : list, TRUE);
}

int LevelsGetFolder()
{
	return IsFinding() ? 0 : g_folder;
}

/////////////////////////////////////////////////////////////////////////////

BOOL CEvent::LevelsAreMine()
{
	return m_bPrivate && (!m_bBuildOfficialMissions || HubGameIsOn()) && !CoopIsOn();
}

// from: the page he comes from. What he has looked for is still there when he comes back from one of these levels.

void CEvent::LevelsInit(UINT from)
{
	if (from != WM_PHASE_INFO && from != WM_PHASE_MAPS)
	{
		g_bFind = FALSE;
		g_find[0] = 0;
	}
	g_findPage = -1;
	LevelsRepair(m_gamer);
	FindFiles(m_gamer);
	if (!ISCUSTOM(m_private)) m_private = 1;
	FoldersNeed(m_gamer);
	g_folder = FoldersGet(m_private);		// also if it has not been made
	FoldersRead(m_gamer);
	if (g_folder > FoldersGetNb()) g_folder = 0;
	MakeEntries(m_gamer);
	SelectNone();
	g_anchor = g_press = -1;
	g_bDrag = FALSE;
	g_panel = PANEL_NONE;
	g_page = FindPage(m_private);
	g_large = -1;
	g_bKeys = FALSE;
	g_mouse = m_oldMousePos;
	LevelsPage(0);
}

// Something is different now.

void CEvent::LevelsAgain()
{
	FindFiles(m_gamer);
	MakeEntries(m_gamer);
	g_anchor = g_press = g_large = -1;
	LevelsPage(0);
}

void CEvent::LevelsPage(int step)
{
	int		page = min(max(g_page + step, 0), g_nbPage - 1);

	if (page != g_page) g_large = -1;
	g_page = page;
	SetHide(WM_BUTTON1, g_nbPage == 1);
	SetHide(WM_BUTTON2, g_nbPage == 1);
	SetEnable(WM_BUTTON1, g_page > 0);
	SetEnable(WM_BUTTON2, g_page < g_nbPage - 1);
	SetHide(WM_BUTTON3, LevelsGetFolder() != 0);
	SetHide(WM_BUTTON4, LevelsGetFolder() == 0);
	SetEnable(WM_BUTTON3, FoldersGetNb() < MAXFOLDER);
	SetEnable(WM_BUTTON5, CountSelected() > 0);
	SetHide(WM_BUTTON10, g_panel == PANEL_NONE);
	SetHide(WM_BUTTON11, g_panel == PANEL_NONE);
	SetTip(WM_PHASE_GAMER, (g_folder != 0 || g_bFind) ? TX_LEVELSBACK : 111);
}

// Opens a folder, or closes it.

void CEvent::LevelsFolder(int folder)
{
	int		last = g_folder;

	g_bFind = FALSE;
	g_find[0] = 0;
	g_folder = folder;
	SelectNone();
	g_panel = PANEL_NONE;
	LevelsAgain();
	g_page = (folder == 0) ? max(FindEntry(ENTRY_FOLDER, last), 0) / PERPAGE : 0;
	m_textToolTips[0] = 0;
	LevelsPage(0);
}

// Only shows the levels with this. NULL: there is no field for it any more.

void CEvent::LevelsLookFor(const char* pText)
{
	BOOL	bBefore = IsFinding();

	if (!bBefore) g_findPage = g_page;
	g_bFind = (pText != NULL);
	strcpy(g_find, (pText != NULL) ? pText : "");
	if (bBefore || IsFinding())
	{
		SelectNone();			// some of them are not there any more
		g_anchor = g_press = g_large = -1;
		g_bKeys = TRUE;			// nothing becomes larger until he moves the mouse
		g_mouse = m_oldMousePos;
		MakeEntries(m_gamer);
		g_page = IsFinding() ? 0 : (g_findPage != -1) ? g_findPage : FindPage(m_private);
	}
	m_textToolTips[0] = 0;
	LevelsPage(0);
}

// The button to leave the page. Returns TRUE if there is something else to leave first.

BOOL CEvent::LevelsBack()
{
	if (g_panel != PANEL_NONE)
	{
		g_panel = PANEL_NONE;
		LevelsPage(0);
		return TRUE;
	}
	if (g_bFind)
	{
		LevelsLookFor(NULL);
		return TRUE;
	}
	if (g_folder == 0) return FALSE;
	LevelsFolder(0);
	return TRUE;
}

void CEvent::LevelsPanel(int panel, int folder)
{
	g_panel = panel;
	g_panelFolder = folder;
	g_bDrag = FALSE;
	g_press = -1;
	if (panel == PANEL_NEW) LoadString(TX_FOLDERDEFAULT, m_textInput, MAXFOLDERNAME);
	if (panel == PANEL_NAME) strcpy(m_textInput, FoldersGetName(folder));
	if (panel == PANEL_HUB) LoadString(TX_HUBDEFAULT, m_textInput, MAXFOLDERNAME);
	if (panel == PANEL_HUB && LevelsGetFolder() != 0) strcpy(m_textInput, FoldersGetName(g_folder));
	if (panel != PANEL_HUB) g_bHubGame = FALSE;
	m_textHiliStart = m_textCursorIndex = 0;
	m_textHiliEnd = strlen(m_textInput);
	LevelsPage(0);
}

void CEvent::LevelsPanelDone()
{
	static int	list[NBCUSTOM];
	int		panel = g_panel, folder, i, nb;

	g_panel = PANEL_NONE;
	if (panel == PANEL_DELETE) LevelsDelete();
	if (panel == PANEL_HUB)
	{
		if (LevelsMakeHub()) return;
		m_pSound->PlayImage(SOUND_JUMPEND, POINT(LXIMAGE / 2, LYIMAGE / 2));
	}
	if (panel == PANEL_NAME)
	{
		FoldersSetName(g_panelFolder, m_textInput);
		FoldersWrite();
		if (IsFinding()) LevelsAgain();
	}
	if (panel == PANEL_NEW)
	{
		folder = FoldersAdd(m_textInput);
		if (folder == 0)
		{
			LoadString(TX_FOLDERDEFAULT, m_textInput, MAXFOLDERNAME);
			folder = FoldersAdd(m_textInput);
		}
		nb = GetSelected(list, FALSE);
		if (nb == 0 || folder == 0) FoldersWrite();
		else LevelsMove(list, nb, folder, 0);
		if (IsFinding()) LevelsFolder(0);	// where the new one is
		SelectNone();
		LevelsAgain();
		i = FindEntry(ENTRY_FOLDER, folder);
		if (i != -1) LevelsPage(i / PERPAGE - g_page);
	}
	m_textToolTips[0] = 0;
	LevelsPage(0);
}

// Which levels get a door in a new hub: those that are selected, or else all of the folder that is open.

static int GetHubLevels(int* pList)
{
	int		nb = GetSelected(pList, TRUE), i;

	if (nb > 0 || LevelsGetFolder() == 0) return min(nb, HubBuildMost());
	for (i = 1; i <= g_nbFile && nb < HubBuildMost(); i++)
	{
		if (g_file[i].bThere && FoldersGet(i) == g_folder) pList[nb++] = i;
	}
	return nb;
}

// From the page with the hubs: this one shall be there.

void CEvent::LevelsNewHub()
{
	if (g_folder != 0) LevelsFolder(0);
	g_bHubGame = TRUE;
	LevelsPanel(PANEL_HUB, 0);
}

// The player goes on with it in the editor.

BOOL CEvent::LevelsMakeHub()
{
	static int	list[NBCUSTOM];
	static BYTE	bHub[NBCUSTOM];
	const char*	pTitle;
	const char*	pMaker;
	LevelFile	file;
	HubSave*	pSave;
	char		name[MAXFOLDERNAME + 1];
	int			nb = GetHubLevels(list), i, nbGood = 0, last = 0, number;
	BOOL		bGame = g_bHubGame, bOK;

	for (i = 1; i <= g_nbFile; i++)
	{
		if (g_file[i].bThere && FoldersGet(i) == LevelsGetFolder()) last = i;
	}
	number = GetNewNumber(last);
	if (number == 0) return FALSE;
	WaitMouse(TRUE);
	for (i = 0; i < nb; i++)
	{
		file.number = list[i];
		file.size = g_file[list[i]].size;
		file.time = g_file[list[i]].time;
		if (!LevelGetNames(m_gamer, &file, &pTitle, &pMaker)) continue;	// a damaged one
		bHub[nbGood] = LevelIsHub(m_gamer, &file);
		list[nbGood++] = list[i];
	}
	for (; nb == 0 && nbGood < HUBSTART; nbGood++) list[nbGood] = bHub[nbGood] = 0;
	strcpy(name, m_textInput);
	for (i = strlen(name); i > 0 && name[i - 1] == ' '; ) name[--i] = 0;
	if (name[0] == 0) LoadString(TX_HUBDEFAULT, name, MAXFOLDERNAME);
	bOK = nbGood > 0;
	if (bOK)
	{
		m_pDecor->HubBuild(name, list, bHub, nbGood);
		m_pDecor->UndoForget();
		bOK = m_pDecor->Write(m_gamer, number, TRUE);
	}
	WaitMouse(FALSE);
	if (!bOK) return FALSE;
	FoldersPut(number, LevelsGetFolder());
	FoldersWrite();
	pSave = bGame ? HubsFind(m_gamer, m_gamer, number, TRUE) : NULL;
	if (pSave != NULL)
	{
		pSave->bChosen = TRUE;
		HubsWrite();
	}
	SelectNone();
	m_private = number;
	ChangePhase(WM_PHASE_INFO);
	ChangePhase(WM_PHASE_BUILD);
	HubShowList();
	return TRUE;
}

void CEvent::LevelsButton(int message)
{
	int		i;

	if (message == WM_BUTTON10 && g_panel != PANEL_NONE)
	{
		LevelsPanelDone();
		return;
	}
	if (message == WM_BUTTON11 && g_panel != PANEL_NONE)
	{
		LevelsBack();
		return;
	}
	if (message == WM_BUTTON1) LevelsPage(-1);
	if (message == WM_BUTTON2) LevelsPage(1);
	if (g_panel != PANEL_NONE) return;
	if (message == WM_BUTTON3 && LevelsGetFolder() == 0) LevelsPanel(PANEL_NEW, 0);
	if (message == WM_BUTTON6)
	{
		g_bHubGame = FALSE;
		LevelsPanel(PANEL_HUB, 0);
	}
	if (message == WM_BUTTON4 && LevelsGetFolder() != 0) LevelsPanel(PANEL_NAME, g_folder);
	if (message == WM_BUTTON5)
	{
		for (i = 0; i < g_nbEntry && !IsSelected(i); i++);
		if (i < g_nbEntry) LevelsPanel(PANEL_DELETE, 0);
	}
}

// Is there something to click?

static BOOL IsInBar(POINT pos);

static BOOL IsOnFind(POINT pos)
{
	return pos.x >= FINDICON - 4 && pos.x < FINDX + FINDDX && pos.y >= FINDY && pos.y < FINDY + FINDDY;
}

BOOL CEvent::LevelsIsOn(POINT pos)
{
	return m_phase == WM_PHASE_LEVELS && g_panel == PANEL_NONE && (g_bDrag || GetAt(pos) != -1 || IsInBar(pos) || IsOnFind(pos));
}

void CEvent::LevelsOpen(int index)
{
	Entry	entry = g_entry[index];

	if (entry.kind == ENTRY_BACK || entry.kind == ENTRY_FOLDER)
	{
		LevelsFolder(entry.number);
		return;
	}
	if (entry.kind == ENTRY_NEW && FoldersGet(entry.number) != g_folder)
	{
		FoldersPut(entry.number, g_folder);	// if he really makes it, see FoldersRead
		FoldersWrite();
	}
	m_private = entry.number;
	ChangePhase(WM_PHASE_INFO);
}

// The selected levels go to the recycle bin, and the folders with all that is in them.

void CEvent::LevelsDelete()
{
	static int	list[NBCUSTOM], number[NBCUSTOM + 1];
	int		i, j, nb = GetSelected(list, TRUE);

	for (i = 0; i <= NBCUSTOM; i++) number[i] = i;

	WaitMouse(TRUE);
	if (LevelsRecycle(m_gamer, list, nb) < nb) m_pSound->PlayImage(SOUND_JUMPEND, POINT(LXIMAGE / 2, LYIMAGE / 2));
	WaitMouse(FALSE);
	m_pDecor->UndoForget();
	FindFiles(m_gamer);
	for (i = 0; i < nb; i++)
	{
		if (g_file[list[i]].bThere) continue;
		FoldersPut(list[i], 0);
		number[list[i]] = 0;
	}
	HubsRenumber(m_gamer, number); // another level that gets this number isn't done yet
	for (i = FoldersGetNb(); i > 0; i--)
	{
		if (!g_bFolderSelected[i]) continue;
		for (j = 1; j <= g_nbFile && FoldersGet(j) != i; j++);
		if (j > g_nbFile) FoldersRemove(i);
	}
	FoldersWrite();
	SelectNone();
	LevelsAgain();
}

// These levels go into a folder (0: out of them), before the level "before" (0: at the end). It is one that stays where it is.

void CEvent::LevelsMove(const int* pList, int nb, int folder, int before)
{
	static int	order[NBCUSTOM], number[NBCUSTOM + 1];
	static BOOL	bMoves[NBCUSTOM + 1], bSelected[NBCUSTOM + 1];
	int		i, j, nbOrder = 0, battle;

	ZeroMemory(bMoves, sizeof(bMoves));
	for (i = 0; i < nb; i++) bMoves[pList[i]] = TRUE;
	for (i = 1; i <= NBCUSTOM + 1; i++)
	{
		if (i == before || (i == NBCUSTOM + 1 && before == 0))
		{
			for (j = 0; j < nb; j++) order[nbOrder++] = pList[j];
		}
		if (i <= NBCUSTOM && g_file[i].bThere && !bMoves[i] && FoldersGet(i) == folder) order[nbOrder++] = i;
	}
	for (i = 0; i < nb; i++) FoldersPut(pList[i], folder);
	if (!LevelsRename(m_gamer, order, nbOrder, number)) m_pSound->PlayImage(SOUND_JUMPEND, POINT(LXIMAGE / 2, LYIMAGE / 2));
	FoldersChange(number);
	FoldersWrite();
	if (!HubRenumber(m_gamer, number)) m_pSound->PlayImage(SOUND_JUMPEND, POINT(LXIMAGE / 2, LYIMAGE / 2));

	// All that knows them by their number.
	memcpy(bSelected, g_bSelected, sizeof(bSelected));
	for (i = 1; i <= NBCUSTOM; i++) g_bSelected[number[i]] = bSelected[i];
	for (i = 0; i < MAXPICTURE; i++)
	{
		if (g_picture[i] != NULL && g_picture[i]->gamer == m_gamer) g_picture[i]->number = number[g_picture[i]->number];
	}
	if (m_private >= 1 && m_private <= NBCUSTOM && number[m_private] != m_private)
	{
		m_private = number[m_private];
		WriteInfo(m_gamer);
	}
	battle = GetBattle() - OWNBATTLE;
	if (battle >= 0 && battle / OWNSAVE == m_gamer && battle % OWNSAVE >= 1 && battle % OWNSAVE <= NBCUSTOM)
	{
		SetSetting(SET_BATTLE, OWNBATTLE + OWNSAVE * m_gamer + number[battle % OWNSAVE]);
	}
	m_pDecor->UndoForget();
	LevelsAgain();
}

// The number that comes next on the page of one level: only those of the same folder. In no folder, also the free ones.

int CEvent::LevelsNext(int step)
{
	int		number = m_private, i, folder, to;

	FoldersNeed(m_gamer);
	folder = FoldersGet(m_private);
	for (i = m_private; step != 0; )
	{
		i += (step > 0) ? 1 : -1;
		if (i < 1 || i > NBCUSTOM) break;
		to = FoldersGet(i);
		if (!ISCUSTOM(i) || to != folder || (to != 0 && !LevelIsThere(m_gamer, i))) continue;
		number = i;
		step += (step > 0) ? -1 : 1;
	}
	return number;
}

/////////////////////////////////////////////////////////////////////////////
// The mouse

// Where do they go if the player lets them go here?

static Drop GetDrop(POINT pos)
{
	Drop	drop;
	int		from = g_entry[g_press].kind, kind;

	ZeroMemory(&drop, sizeof(drop));
	drop.index = GetAt(pos);
	if (drop.index == -1)
	{
		if (!IsInGrid(pos) || g_page < g_nbPage - 1 || from != ENTRY_LEVEL) return drop;
		drop.index = GetLast();		// behind the last one
		drop.bRight = TRUE;
	}
	else drop.bRight = (pos.x >= GetTile(drop.index).x + TILEDX / 2);
	kind = g_entry[drop.index].kind;
	if (from == ENTRY_FOLDER)
	{
		drop.bOK = (kind == ENTRY_FOLDER);
		return drop;
	}
	drop.bInto = (kind == ENTRY_FOLDER || kind == ENTRY_BACK);
	drop.bOK = TRUE;
	if (kind == ENTRY_NEW)			// it stays the last one
	{
		drop.bRight = FALSE;
		if (drop.index > GetFirst() && g_entry[drop.index - 1].kind == ENTRY_LEVEL)
		{
			drop.index--;
			drop.bRight = TRUE;
		}
	}
	return drop;
}

void CEvent::LevelsDrop(POINT pos)
{
	static int	list[NBCUSTOM];
	Drop	drop = GetDrop(pos);
	Entry	entry = g_entry[max(drop.index, 0)];
	int		i, nb, to, before = 0;

	if (!drop.bOK) return;
	m_pSound->PlayImage(SOUND_CLICK, pos);
	if (g_entry[g_press].kind == ENTRY_FOLDER)
	{
		to = entry.number + drop.bRight;
		if (to > g_entry[g_press].number) to--;
		FoldersMove(g_entry[g_press].number, to);
		FoldersWrite();
		SelectNone();
		LevelsAgain();
		return;
	}
	nb = GetSelected(list, FALSE);
	if (nb == 0) return;
	if (drop.bInto)
	{
		SelectNone();
		LevelsMove(list, nb, entry.number, 0);
		return;
	}
	for (i = drop.index + drop.bRight; i < g_nbEntry; i++)
	{
		if (g_entry[i].kind != ENTRY_LEVEL || g_bSelected[g_entry[i].number]) continue;
		before = g_entry[i].number;
		break;
	}
	LevelsMove(list, nb, g_folder, before);
}

void CEvent::LevelsClick(int index)
{
	int		i;

	if (g_bPressShift)
	{
		if (g_anchor == -1) g_anchor = FindEntry(ENTRY_LEVEL, m_private);
		if (g_anchor == -1) g_anchor = index;
		if (!g_bPressCtrl) SelectNone();
		for (i = min(g_anchor, index); i <= max(g_anchor, index); i++) Select(i, TRUE);
	}
	else if (g_bPressCtrl)
	{
		Select(index, !IsSelected(index));
		g_anchor = index;
	}
	else
	{
		LevelsOpen(index);
		return;
	}
	LevelsPage(0);
}

// The bar below the levels, if there are many pages: which part of it is the present one?

static RECT GetBar()
{
	int		dx = max(BARDX / g_nbPage, 24), x = BARX + (BARDX - dx) * g_page / max(g_nbPage - 1, 1);

	return RECT(x, BARY, x + dx, BARY + BARDY);
}

static int GetBarPage(int x)
{
	RECT	rect = GetBar();
	int		dx = rect.right - rect.left, room = max(BARDX - dx, 1);

	x -= BARX + dx / 2;
	return min(max((x * (g_nbPage - 1) + room / 2) / room, 0), g_nbPage - 1);
}

static BOOL IsInBar(POINT pos)
{
	return g_nbPage >= BARPAGES && pos.x >= BARX && pos.x < BARX + BARDX && pos.y >= BARY - 4 && pos.y < BARY + BARDY + 4;
}

// Returns TRUE if the message is only for this.

BOOL CEvent::LevelsMouse(UINT message, WPARAM wParam, POINT pos)
{
	int		index;

	if (m_phase != WM_PHASE_LEVELS || g_panel != PANEL_NONE)
	{
		g_bDrag = g_bBar = FALSE;
		return FALSE;
	}
	if (message == WM_LBUTTONDOWN && IsInBar(pos))
	{
		g_bBar = TRUE;
		g_press = -1;
		LevelsPage(GetBarPage(pos.x) - g_page);
		return TRUE;
	}
	if (message == WM_LBUTTONDOWN) g_bBar = FALSE;	// he let it go outside of the window
	if (message == WM_LBUTTONDOWN && IsOnFind(pos))
	{
		m_pSound->PlayImage(SOUND_CLICK, pos);
		LevelsLookFor(g_bFind ? NULL : "");
		g_press = -1;
		return TRUE;
	}
	if (g_bBar)
	{
		if (message == WM_LBUTTONUP || (message == WM_MOUSEMOVE && !(wParam & MK_LBUTTON))) g_bBar = FALSE;
		else if (message == WM_MOUSEMOVE) LevelsPage(GetBarPage(pos.x) - g_page);
		return TRUE;
	}
	if (message == WM_LBUTTONDOWN)
	{
		g_press = GetAt(pos);
		g_pressPos = pos;
		g_bPressCtrl = (wParam & MK_CONTROL) != 0;
		g_bPressShift = (wParam & MK_SHIFT) != 0;
		g_bDrag = FALSE;
		if (g_press != -1) g_large = -1;
		return FALSE;
	}
	if (message == WM_MOUSEMOVE)
	{
		if (g_press == -1) return FALSE;
		if (!(wParam & MK_LBUTTON))	// it was let go outside of the window
		{
			g_press = -1;
			g_bDrag = FALSE;
			return FALSE;
		}
		if (g_bDrag) return TRUE;
		if (abs(pos.x - g_pressPos.x) < DRAGMOVE && abs(pos.y - g_pressPos.y) < DRAGMOVE) return FALSE;
		if (g_entry[g_press].kind != ENTRY_LEVEL && g_entry[g_press].kind != ENTRY_FOLDER) return FALSE;
		if (IsFinding()) return FALSE;		// they are not next to each other
		if (!IsSelected(g_press) || g_entry[g_press].kind == ENTRY_FOLDER) SelectNone();
		Select(g_press, TRUE);
		g_bDrag = TRUE;
		g_turn = 0;
		m_textToolTips[0] = m_textToolTips2[0] = 0;
		m_posToolTips.x = -1;
		LevelsPage(0);
		return TRUE;
	}
	if (message != WM_LBUTTONUP) return FALSE;
	index = g_press;
	if (g_bDrag)
	{
		g_bDrag = FALSE;
		m_bMousePress = FALSE;
		LevelsDrop(pos);
		g_press = -1;
		return TRUE;
	}
	g_press = -1;
	if (index == -1)
	{
		if (IsInGrid(pos) && GetAt(pos) == -1) SelectNone();
		LevelsPage(0);
		return FALSE;
	}
	if (index != GetAt(pos)) return FALSE;
	m_pSound->PlayImage(SOUND_CLICK, pos);
	LevelsClick(index);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The keys

BOOL CEvent::LevelsChar(WPARAM wParam)
{
	char	text[MAXFIND + 2];
	int		lg;

	if (m_phase != WM_PHASE_LEVELS) return FALSE;
	if (g_panel == PANEL_DELETE || wParam < ' ' || wParam > 0xFF || wParam == 127) return TRUE;
	if (g_panel == PANEL_NONE)
	{
		lg = strlen(g_find);
		if (g_bDrag || g_bBar || lg >= MAXFIND || (wParam == ' ' && lg == 0)) return TRUE;
		strcpy(text, g_find);
		text[lg] = (char)wParam;
		text[lg + 1] = 0;
		if (GetTextWidth(text) <= FINDTEXT) LevelsLookFor(text);
		return TRUE;
	}
	if (m_textHiliStart == m_textHiliEnd && (GetTextWidth(m_textInput) > PANELDX - 50 || strlen(m_textInput) >= MAXFOLDERNAME - 1)) return TRUE;
	TreatTextInput(WM_CHAR, wParam, 0);
	return TRUE;
}

// Does it type something? Then it is not for a cheat.

static BOOL IsLetterKey(WPARAM key)
{
	return key == VK_SPACE || (key >= '0' && key <= '9') || (key >= 'A' && key <= 'Z') || (key >= VK_NUMPAD0 && key <= VK_DIVIDE) ||
		(key >= VK_OEM_1 && key <= VK_OEM_3) || (key >= VK_OEM_4 && key <= VK_OEM_8) || key == VK_OEM_102;
}

// With the keys, the large one goes from level to level, and to the next page.

BOOL CEvent::LevelsKey(WPARAM wParam)
{
	BOOL	bControl = (m_keyPress & KEY_JUMP) || GetKeyState(VK_CONTROL) < 0;
	char	text[MAXFIND + 1];
	int		index = g_large, i;

	if (g_panel != PANEL_NONE)
	{
		if (wParam == VK_RETURN) LevelsPanelDone();
		else if (wParam == VK_ESCAPE) LevelsBack();
		else if (g_panel != PANEL_DELETE) TreatTextInput(WM_KEYDOWN, wParam, 0);
		return TRUE;
	}
	if (wParam == VK_ESCAPE)
	{
		if (g_bDrag)
		{
			g_bDrag = FALSE;
			g_press = -1;
			return TRUE;
		}
		if (CountSelected() == 0) return LevelsBack();
		SelectNone();
		LevelsPage(0);
		return TRUE;
	}
	if (g_bDrag) return wParam != VK_CONTROL && wParam != VK_SHIFT;
	if (wParam == VK_DELETE)
	{
		if (CountSelected() == 0) Select(index, TRUE);
		LevelsButton(WM_BUTTON5);
		return TRUE;
	}
	if (wParam == VK_F2)
	{
		for (i = 0; i < g_nbEntry && !(IsSelected(i) && g_entry[i].kind == ENTRY_FOLDER); i++);
		if (LevelsGetFolder() != 0) LevelsButton(WM_BUTTON4);
		else if (i < g_nbEntry) LevelsPanel(PANEL_NAME, g_entry[i].number);
		return TRUE;
	}
	if (wParam == VK_BACK)
	{
		strcpy(text, g_find);
		text[bControl ? 0 : max((int)strlen(text) - 1, 0)] = 0;
		if (IsFinding()) LevelsLookFor(text);
		return TRUE;
	}
	if (wParam == 'F' && bControl)
	{
		if (!g_bFind) LevelsLookFor("");
		return TRUE;
	}
	if (wParam == 'A' && bControl)
	{
		for (i = 0; i < g_nbEntry; i++) Select(i, g_entry[i].kind == ENTRY_LEVEL);
		LevelsPage(0);
		return TRUE;
	}
	if (wParam == VK_PRIOR || wParam == VK_NEXT)
	{
		LevelsPage((wParam == VK_PRIOR) ? -1 : 1);
		return TRUE;
	}
	if (IsLetterKey(wParam)) return TRUE;	// see LevelsChar
	if (g_nbEntry == 0) return wParam == VK_RETURN;
	if (wParam == VK_RETURN)
	{
		if (index == -1 && IsFinding()) index = GetFirst();
		if (index == -1) index = FindEntry(ENTRY_LEVEL, m_private);
		if (index == -1) index = FindEntry(ENTRY_NEW, 0);
		if (index != -1) LevelsOpen(index);
		return TRUE;
	}
	if (wParam == VK_HOME) index = 0;
	else if (wParam == VK_END) index = g_nbEntry - 1;
	else if (wParam != VK_LEFT && wParam != VK_RIGHT && wParam != VK_UP && wParam != VK_DOWN) return FALSE;
	else if (index == -1)
	{
		index = FindEntry(ENTRY_LEVEL, m_private);
		if (index < GetFirst() || index > GetLast() || IsFinding()) index = GetFirst();
	}
	else
	{
		index += (wParam == VK_LEFT) ? -1 : (wParam == VK_RIGHT) ? 1 : (wParam == VK_UP) ? -COLUMNS : COLUMNS;
		if (index < 0 || index >= g_nbEntry) return TRUE;
	}
	LevelsPage(index / PERPAGE - g_page);
	g_bKeys = TRUE;
	g_mouse = m_oldMousePos;
	SetLarge(index);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The pictures

#define MINI	4				// so many levels are shown on a folder

static int GetFolderLevels(int folder, int* pList, int max)
{
	int		i, nb = 0;

	for (i = 1; i <= g_nbFile; i++)
	{
		if (!g_file[i].bThere || FoldersGet(i) != folder) continue;
		if (nb < max) pList[nb] = i;
		nb++;
	}
	return nb;
}

// The levels on this page.

static int GetShown(int* pList)
{
	int		i, nb = 0;

	for (i = GetFirst(); i <= GetLast(); i++)
	{
		if (g_entry[i].kind == ENTRY_LEVEL) pList[nb++] = g_entry[i].number;
		if (g_entry[i].kind == ENTRY_FOLDER) nb += min(GetFolderLevels(g_entry[i].number, pList + nb, MINI), MINI);
	}
	return nb;
}

// Before the page is drawn, because a level is drawn in the same place: makes some of the pictures that are still missing.

void CEvent::LevelsStep()
{
	LevelPicture*	p;
	const DescFile*	pDesc;
	BYTE*			pLevel;
	DWORD			start = GetTickCount();
	int				list[PERPAGE * MINI];
	int				i, k, nb, number, turn, size;
	BOOL			bOriginal;

	if (m_phase != WM_PHASE_LEVELS) return;
	if (IsFinding() && g_findNext <= g_nbFile)
	{
		FindMore(m_gamer, STEPTIME);
		LevelsPage(0);
	}
	if (g_bDrag)		// to another page: he waits with the mouse on one of the arrows
	{
		turn = 0;
		if (m_oldMousePos.y >= LEVELSY && m_oldMousePos.y < LEVELSY + DIMBUTTONY)
		{
			if (m_oldMousePos.x >= LEVELSPREV && m_oldMousePos.x < LEVELSPREV + DIMBUTTONX) turn = -1;
			if (m_oldMousePos.x >= LEVELSNEXT && m_oldMousePos.x < LEVELSNEXT + DIMBUTTONX) turn = 1;
		}
		if (turn != g_turn) g_turnTime = start;
		g_turn = turn;
		if (turn != 0 && start - g_turnTime >= TURNTIME)
		{
			LevelsPage(turn);
			g_turnTime = start;
		}
	}
	nb = GetShown(list);
	for (k = 0; k < nb; k++)
	{
		number = list[k];
		if (!g_file[number].bThere || FindPicture(m_gamer, number) != NULL) continue;
		p = NewPicture(m_gamer, number);
		if (p == NULL) return;
		ZeroMemory(p, sizeof(LevelPicture));
		p->gamer = m_gamer;
		p->number = number;
		p->time = g_file[number].time;
		p->size = g_file[number].size;
		p->used = ++g_used;

		pLevel = m_pDecor->CoopReadLevel(m_gamer, COOP_CUSTOM + number, &size, &bOriginal);
		if (pLevel != NULL && CoopCheckLevel(pLevel, size) && m_pDecor->ReadLevel(pLevel, size))
		{
			pDesc = (DescFile*)pLevel;
			p->bBattle = IsBattleFile((DescFile*)pDesc);
			strcpy(p->title, m_pDecor->GetMissionTitle());
			LevelGetMaker(pLevel, p->maker);
			for (i = 0; p->title[i] != 0; i++)
			{
				if ((BYTE)p->title[i] < ' ') p->title[i] = ' ';
			}
			m_pDecor->DrawMap(TRUE, -1);
			p->bGood = m_pPixmap->GetPicture(CHMAP, p->big, POINT(BIGDX, BIGDY));
			if (p->bGood) CPixmap::ReducePicture(p->big, POINT(BIGDX, BIGDY), p->tile, POINT(TILEDX, TILEDY));
		}
		free(pLevel);
		if (GetTickCount() - start >= STEPTIME) return;
	}
	LookAtMore(m_gamer);
}

// So many levels, and so many folders.

static void GetNumberText(int nb, int one, int many, char* pText)
{
	char	res[100];

	LoadString((nb == 1) ? one : many, res, 100);
	sprintf(pText, res, nb);
}

#define FOLDERCOLOR		RGB(240, 190, 70)
#define FOLDERDARK		RGB(176, 124, 24)
#define FOLDERINSIDE	RGB(208, 156, 44)

void CEvent::LevelsDrawFolder(int folder, RECT rect)
{
	LevelPicture*	p;
	int		list[MINI], i, nb = GetFolderLevels(folder, list, MINI);
	char	text[20];
	RECT	mini;

	m_pPixmap->FillPart(rect, RGB(20, 60, 20));
	m_pPixmap->FillPart(RECT(rect.left, rect.top, rect.left + 34, rect.top + 8), FOLDERDARK);
	m_pPixmap->FillPart(RECT(rect.left + 1, rect.top + 1, rect.left + 33, rect.top + 8), FOLDERCOLOR);
	m_pPixmap->FillPart(RECT(rect.left, rect.top + 7, rect.right, rect.bottom), FOLDERDARK);
	m_pPixmap->FillPart(RECT(rect.left + 1, rect.top + 8, rect.right - 1, rect.bottom - 1), FOLDERCOLOR);
	for (i = 0; i < MINI; i++)
	{
		mini.left = rect.left + 4 + i % 2 * 38;
		mini.top = rect.top + 11 + i / 2 * 25;
		mini.right = mini.left + 36;
		mini.bottom = mini.top + 23;
		p = (i < nb) ? FindPicture(m_gamer, list[i]) : NULL;
		if (p != NULL && p->bGood) m_pPixmap->DrawPicture(p->tile, POINT(TILEDX, TILEDY), mini);
		else m_pPixmap->FillPart(mini, FOLDERINSIDE);
	}
	sprintf(text, "%d", nb);
	i = GetTextWidth(text, FONTLITTLE) + 6;
	m_pPixmap->FillPart(RECT(rect.right - i, rect.bottom - 13, rect.right, rect.bottom), RGB(0, 0, 0), 150);
	DrawText(m_pPixmap, POINT(rect.right - i + 3, rect.bottom - 12), text, FONTLITTLE);
}

// The small picture, without its name. bFrame: with what shows whether it is selected.

void CEvent::LevelsDrawTile(int index, POINT pos, BOOL bFrame)
{
	LevelPicture*	p;
	Entry	entry = g_entry[index];
	RECT	rect = RECT(pos.x, pos.y, pos.x + TILEDX, pos.y + TILEDY);
	char	text[20];
	BOOL	bChosen = (bFrame && entry.kind != ENTRY_FOLDER && entry.kind != ENTRY_BACK && entry.number == m_private);
	int		i = bChosen ? 3 : 1;

	if (bFrame && IsSelected(index))
	{
		m_pPixmap->FillPart(RECT(rect.left - 6, rect.top - 5, rect.right + 6, rect.bottom + 5), RGB(255, 255, 255));
		m_pPixmap->FillPart(RECT(rect.left - 5, rect.top - 4, rect.right + 5, rect.bottom + 4), RGB(0, 110, 255));
	}
	m_pPixmap->FillPart(RECT(rect.left - i, rect.top - i, rect.right + i, rect.bottom + i), RGB(0, 0, 0));
	if (bChosen) m_pPixmap->FillPart(RECT(rect.left - 2, rect.top - 2, rect.right + 2, rect.bottom + 2), RGB(255, 210, 0));

	if (entry.kind == ENTRY_FOLDER) LevelsDrawFolder(entry.number, rect);
	else if (entry.kind == ENTRY_BACK)
	{
		m_pPixmap->FillPart(rect, RGB(20, 60, 20));
		m_pPixmap->DrawIcon(-1, CHBUTTON, 6 + IC_BT_ARROWLEFT, POINT(pos.x + (TILEDX - DIMBUTTONX) / 2, pos.y + (TILEDY - DIMBUTTONY) / 2));
	}
	else
	{
		p = (entry.kind == ENTRY_LEVEL) ? FindPicture(m_gamer, entry.number) : NULL;
		if (p != NULL && p->bGood) m_pPixmap->DrawPicture(p->tile, POINT(TILEDX, TILEDY), rect);
		else m_pPixmap->FillPart(rect, RGB(20, 60, 20));
		sprintf(text, "%d", entry.number);
		m_pPixmap->FillPart(RECT(rect.left, rect.top, rect.left + GetTextWidth(text, FONTLITTLE) + 6, rect.top + 13), RGB(0, 0, 0), 150);
		DrawText(m_pPixmap, POINT(rect.left + 3, rect.top + 1), text, FONTLITTLE);
		if (entry.kind == ENTRY_NEW)
		{
			strcpy(text, "+");
			DrawMiddle(m_pPixmap, pos.x + TILEDX / 2, pos.y + TILEDY / 2 - 7, text, FONTWHITE);
		}
	}
	if (bFrame && g_bDrag && IsSelected(index)) m_pPixmap->FillPart(rect, RGB(0, 0, 0), 150);
}

// Returns FALSE if it has none, or not yet.

BOOL CEvent::LevelsGetName(int index, char* pText)
{
	LevelPicture*	p;
	Entry	entry = g_entry[index];

	switch (entry.kind)
	{
	case ENTRY_BACK:
		LoadString(TX_LEVELSALL, pText, 100);
		return TRUE;
	case ENTRY_FOLDER:
		strcpy(pText, FoldersGetName(entry.number));
		return TRUE;
	case ENTRY_LEVEL:
		p = FindPicture(m_gamer, entry.number);
		if (p == NULL) return FALSE;
		strcpy(pText, p->title);
		if (!p->bGood) LoadString(TX_CUSTOMDAMAGED, pText, 100);
		else if (pText[0] == 0) LoadString(TX_NONAME, pText, 100);
		return TRUE;
	}
	return FALSE;
}

// Where the title of the page is: only the button to look for a level, or the field with what he is looking for.

void CEvent::LevelsDrawFind()
{
	char	text[200], res[100];
	RECT	rect = RECT(FINDX, FINDY, FINDX + FINDDX, FINDY + FINDDY);
	POINT	pos = POINT(FINDX + 8, FINDY + 4);

	if (g_bFind)
	{
		m_pPixmap->FillPart(rect, RGB(0, 0, 0));
		m_pPixmap->DrawFrame(rect, RGB(255, 210, 0));
		DrawTextLeft(m_pPixmap, pos, g_find, FONTWHITE);
		if (IsFinding())
		{
			GetNumberText(g_nbFound, TX_IMPORTONE, TX_IMPORTNB, text);
			if (g_findNext <= g_nbFile) strcat(text, "...");	// there can be more
			DrawTextLeft(m_pPixmap, POINT(FINDICON - 8 - GetTextWidth(text), pos.y), text, FONTGOLD);
			pos.x += GetTextWidth(g_find);
		}
		else
		{
			LoadString(TX_FINDWHAT, text, 100);
			DrawText(m_pPixmap, POINT(pos.x + 8, pos.y + 2), text, FONTLITTLE);
		}
		strcpy(text, "|");
		if (g_panel == PANEL_NONE && GetTickCount() % 800 < 400) DrawTextLeft(m_pPixmap, pos, text, FONTWHITE);
	}
	m_pPixmap->DrawIcon(-1, CHBUTTON, 6 + (g_bFind ? IC_BT_FINDOFF : IC_BT_FIND), POINT(FINDICON + 10 - DIMBUTTONX / 2, FINDY + FINDDY / 2 - DIMBUTTONY / 2));
	if (g_nbEntry > 0 || g_findNext <= g_nbFile) return;
	LoadString(TX_FINDNONE, res, 100);
	sprintf(text, res, g_find);
	DrawMiddle(m_pPixmap, LXIMAGE / 2, 200, text, FONTWHITE);
}

void CEvent::LevelsDraw()
{
	char	text[200], res[100];
	POINT	pos;
	Drop	drop;
	BOOL	bChosen;
	int		index, lg, nb;

	if (g_folder != 0) strcpy(text, FoldersGetName(g_folder));
	else LoadString(TX_DESIGNMISSION, text, 100);
	FitWidth(text, 310, FONTGOLD);
	if (!g_bFind) DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	LevelsDrawFind();

	if (g_nbPage > 1)
	{
		LoadString(TX_LEVELSPAGE, res, 100);
		sprintf(text, res, g_page + 1, g_nbPage);
		DrawTextLeft(m_pPixmap, POINT(142, 421), text, FONTWHITE);
	}
	if (g_nbPage >= BARPAGES)
	{
		m_pPixmap->FillPart(RECT(BARX - 1, BARY - 1, BARX + BARDX + 1, BARY + BARDY + 1), RGB(0, 0, 0), 150);
		m_pPixmap->FillPart(GetBar(), (g_bBar || IsInBar(m_oldMousePos)) ? RGB(255, 225, 90) : RGB(230, 180, 40));
	}
	nb = CountSelected();
	if (nb > 0)
	{
		LoadString(TX_LEVELSSELECTED, res, 100);
		sprintf(text, res, nb);
		DrawTextLeft(m_pPixmap, POINT(LEVELSDELETE + DIMBUTTONX + 4, 421), text, FONTWHITE);
	}

	if (m_textToolTips[0] == 0)
	{
		LoadString(IsOnFind(m_oldMousePos) ? (g_bFind ? TX_LEVELSBACK : TX_FINDTIP) : g_bFind ? TX_FINDHELP : TX_LEVELSHELP, text, 200);
		DrawText(m_pPixmap, POINT(LEVELSPREV, 456), text, FONTLITTLE);
	}

	if (m_oldMousePos.x != g_mouse.x || m_oldMousePos.y != g_mouse.y) g_bKeys = FALSE;
	if (g_bDrag || g_bBar || g_panel != PANEL_NONE || GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0) g_large = -1;
	else if (!g_bKeys) SetLarge(GetAt(m_oldMousePos));

	for (index = GetFirst(); index <= GetLast(); index++)
	{
		pos = GetTile(index);
		LevelsDrawTile(index, pos, TRUE);
		if (!LevelsGetName(index, text)) continue;
		bChosen = (g_entry[index].kind == ENTRY_LEVEL && g_entry[index].number == m_private) || IsSelected(index);
		FitWidth(text, STEPX - 8, FONTLITTLE);
		lg = GetTextWidth(text, FONTLITTLE);
		pos = POINT(pos.x + TILEDX / 2 - lg / 2, pos.y + TILEDY + 2);
		m_pPixmap->FillPart(RECT(pos.x - 3, pos.y - bChosen, pos.x + lg + 3, pos.y + 12), RGB(0, 0, 0), 130);
		DrawText(m_pPixmap, POINT(pos.x, pos.y), text, FONTLITTLE);
	}
	if (g_large != -1) LevelsDrawLarge();
	if (g_panel != PANEL_NONE) LevelsDrawPanel();
	if (!g_bDrag) return;

	drop = GetDrop(m_oldMousePos);
	if (drop.bOK)
	{
		pos = GetTile(drop.index);
		if (drop.bInto) m_pPixmap->DrawFrame(RECT(pos.x - 6, pos.y - 5, pos.x + TILEDX + 6, pos.y + TILEDY + 5), RGB(255, 255, 255));
		else
		{
			pos.x += drop.bRight ? TILEDX + (STEPX - TILEDX) / 2 : -(STEPX - TILEDX) / 2;
			m_pPixmap->FillPart(RECT(pos.x - 3, pos.y - 5, pos.x + 3, pos.y + TILEDY + 5), RGB(0, 0, 0));
			m_pPixmap->FillPart(RECT(pos.x - 2, pos.y - 4, pos.x + 2, pos.y + TILEDY + 4), RGB(255, 255, 255));
		}
	}
	if (g_entry[g_press].kind == ENTRY_LEVEL)	// not the folders that are selected too
	{
		for (index = 1, nb = 0; index <= g_nbFile; index++) nb += (g_file[index].bThere && g_bSelected[index]);
	}
	pos = POINT(m_oldMousePos.x + 14, m_oldMousePos.y + 10);
	if (nb > 1) m_pPixmap->FillPart(RECT(pos.x + 5, pos.y + 5, pos.x + TILEDX + 5, pos.y + TILEDY + 5), RGB(0, 0, 0));
	LevelsDrawTile(g_press, pos, FALSE);
	if (nb > 1)
	{
		sprintf(text, "%d", nb);
		lg = GetTextWidth(text) + 10;
		m_pPixmap->FillPart(RECT(pos.x + TILEDX - lg, pos.y + TILEDY - 20, pos.x + TILEDX, pos.y + TILEDY), RGB(0, 110, 255));
		DrawTextLeft(m_pPixmap, POINT(pos.x + TILEDX - lg + 5, pos.y + TILEDY - 18), text, FONTWHITE);
	}
}

// A question, or a place for a name.

void CEvent::LevelsDrawPanel()
{
	static int	list[NBCUSTOM];
	char	text[300], res[200], levels[100], folders[100];
	int		nb, nbFolder = 0, i, middle = PANELX + PANELDX / 2, more = (g_panel == PANEL_HUB) ? PANELMORE : 0;

	m_pPixmap->DrawPanel(RECT(PANELX, PANELY - more, PANELX + PANELDX, PANELY + PANELDY), RGB(255, 210, 0), 256);
	if (g_panel == PANEL_DELETE)
	{
		nb = GetSelected(list, TRUE);
		for (i = 1; i <= MAXFOLDER; i++) nbFolder += g_bFolderSelected[i];
		GetNumberText(nb, TX_IMPORTONE, TX_IMPORTNB, levels);
		GetNumberText(nbFolder, TX_FOLDERONE, TX_FOLDERNB, folders);
		LoadString((nbFolder == 0 || nb == 0) ? TX_LEVELSDEL : TX_LEVELSDEL2, res, 200);
		if (nbFolder == 0 || nb == 0) sprintf(text, res, (nb == 0) ? folders : levels);
		else sprintf(text, res, folders, levels);
		DrawTextLeft(m_pPixmap, POINT(middle - GetTextWidth(text) / 2, PANELY + 14), text, FONTWHITE);
		LoadString((nb == 0) ? TX_FOLDERISEMPTY : (nb == 1) ? TX_LEVELSBIN1 : TX_LEVELSBIN, text, 200);
		DrawTextLeft(m_pPixmap, POINT(middle - GetTextWidth(text) / 2, PANELY + 34), text, FONTWHITE);
	}
	else
	{
		LoadString((g_panel == PANEL_HUB) ? TX_HUBNEWNAME : TX_FOLDERNAME, text, 100);
		DrawTextLeft(m_pPixmap, POINT(middle - GetTextWidth(text) / 2, PANELY + 12 - more), text, FONTGOLD);
		if (g_panel == PANEL_HUB)
		{
			nb = GetHubLevels(list);
			i = GetSelected(list, TRUE);
			LoadString((nb == 0) ? TX_HUBNEWEMPTY : (i == 1) ? TX_HUBNEWONE : (i > 0) ? TX_HUBNEWSELECTED : TX_HUBNEWFOLDER, res, 200);
			sprintf(text, res, (nb == 0) ? HUBSTART : nb);
			DrawMiddle(m_pPixmap, middle, PANELY - 2, text, FONTLITTLE);
			LoadString((nb == 0) ? TX_HUBNEWEMPTY2 : TX_HUBNEWGATES, text, 200);
			DrawMiddle(m_pPixmap, middle, PANELY + 12, text, FONTLITTLE);
		}
		m_pPixmap->FillPart(RECT(PANELX + 14, PANELY + 32, PANELX + PANELDX - 14, PANELY + 54), RGB(0, 0, 0));
		PutTextInputBox(POINT(middle, PANELY + 36));
	}
	for (i = WM_BUTTON10; i <= WM_BUTTON11; i++) m_buttons[GetButtonIndex(i)].Draw();	// they are below it
}

void CEvent::LevelsDrawLarge()
{
	Entry			entry = g_entry[g_large];
	LevelPicture*	p = (entry.kind == ENTRY_LEVEL) ? FindPicture(m_gamer, entry.number) : NULL;
	char	text[200], res[100];
	POINT	pos = GetTile(g_large);
	RECT	rect;
	double	part = min((double)(GetTickCount() - g_largeTime) / BIGTIME, 1);
	int		dx, dy, dyText, middle, lg, list[MINI];
	int		folder = (IsFinding() && entry.kind == ENTRY_LEVEL) ? FoldersGet(entry.number) : 0;

	if (entry.kind == ENTRY_BACK || (entry.kind == ENTRY_LEVEL && p == NULL)) return;
	part = part * (2 - part);		// slower at the end
	dx = TILEDX + (int)((BIGDX - TILEDX) * part);
	dy = TILEDY + (int)((BIGDY - TILEDY) * part);
	dyText = (int)(BIGTEXT * part);
	if (p != NULL && p->maker[0] != 0) dyText += (int)(DIMTEXTY * part);
	if (p != NULL && folder != 0) dyText += (int)(DIMTEXTY * part);
	if (p == NULL || !p->bGood)		// there is nothing to see
	{
		dx = 230;
		dy = 0;
		dyText = (entry.kind == ENTRY_FOLDER) ? BIGTEXT : 22;
	}
	rect.left = min(max(pos.x + TILEDX / 2 - dx / 2, 34), 610 - dx);
	rect.top = min(max(pos.y + TILEDY / 2 - (dy + dyText) / 2, 30), 392 - dy - dyText);
	if (entry.kind == ENTRY_FOLDER) rect.top = pos.y + TILEDY + 2;	// what is in it stays visible
	rect.right = rect.left + dx;
	rect.bottom = rect.top + dy;
	middle = rect.left + dx / 2;

	m_pPixmap->DrawPanel(RECT(rect.left - 5, rect.top - 5, rect.right + 4, rect.bottom + dyText + 4), RGB(255, 210, 0), 256);
	if (entry.kind == ENTRY_FOLDER)
	{
		LevelsGetName(g_large, text);
		FitWidth(text, dx, FONTWHITE);
		DrawMiddle(m_pPixmap, middle, rect.top + 3, text, FONTWHITE);
		GetNumberText(GetFolderLevels(entry.number, list, 0), TX_IMPORTONE, TX_IMPORTNB, text);
		DrawMiddle(m_pPixmap, middle, rect.top + 20, text, FONTGOLD);
		return;
	}
	if (p == NULL || !p->bGood)
	{
		LoadString((p == NULL) ? TX_LEVELSEMPTY : TX_CUSTOMDAMAGED, text, 100);
		DrawMiddle(m_pPixmap, middle, rect.top + 4, text, FONTWHITE);
		return;
	}
	m_pPixmap->DrawPicture(p->big, POINT(BIGDX, BIGDY), rect);
	if (part < 1) return;

	strcpy(text, p->title);
	if (text[0] == 0) LoadString(TX_NONAME, text, 100);
	FitWidth(text, BIGDX, FONTWHITE);
	DrawMiddle(m_pPixmap, middle, rect.bottom + 4, text, FONTWHITE);
	LoadString(TX_MISSNUM, res, 100);
	sprintf(text, res, entry.number);
	if (p->bBattle)
	{
		LoadString(TX_BATTLELEVEL, res, 100);
		lg = strlen(text);
		sprintf(text + lg, "  -  %s", res);
	}
	DrawMiddle(m_pPixmap, middle, rect.bottom + 21, text, FONTGOLD);
	lg = rect.bottom + 21 + DIMTEXTY;
	if (p->maker[0] != 0)
	{
		LoadString(TX_MAKER, res, 100);
		sprintf(text, res, p->maker);
		DrawMiddle(m_pPixmap, middle, lg, text, FONTWHITE);
		lg += DIMTEXTY;
	}
	if (folder == 0) return;
	LoadString(TX_FINDFOLDER, res, 100);
	sprintf(text, res, FoldersGetName(folder));
	FitWidth(text, BIGDX, FONTWHITE);
	DrawMiddle(m_pPixmap, middle, lg, text, FONTWHITE);
}
