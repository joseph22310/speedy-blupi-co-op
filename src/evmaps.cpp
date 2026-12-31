// EvMaps.cpp
//

#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "folders.h"
#include "game.h"
#include "levels.h"
#include "mapfile.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"

void FitText(char* pText, int width);	// evcoop.cpp

// Not in the original: the page that saves levels as pictures (WM_PHASE_MAPS): the one of the page he comes from, those that
// are selected there, all of this save, or all of one of the games. They go to the folder Maps in the folder User, see
// mapfile.cpp. It goes on between the pictures of the page, so that he can stop it.

#define MAXSET			6
#define MAXGAMELEVEL	400
#define MAXMAP			(NBCUSTOM + 1)
#define MAPTIMESTEP		40			// ms for each picture of the page

enum
{
	SET_THIS,			// the level whose page was open
	SET_CHOSEN,			// those that are selected on the page of all levels
	SET_FOLDER,			// the folder that is open there
	SET_OWN,			// all of this save
	SET_SECOND,			// the levels of the second game
	SET_FIRST
};

typedef struct
{
	int		kind;
	int		nb;
}
MapSet;

static MapSet	g_set[MAXSET];
static int		g_nbSet = 0;
static int		g_choice = 0;
static UINT		g_from;				// the page he comes from
static int		g_folder;			// for SET_FOLDER

static int		g_list[MAXMAP];		// the levels that are being saved
static int		g_nbList = 0;
static int		g_done = -1;		// so many are finished, or -1: it has not begun
static int		g_nbBad;
static BOOL		g_bRun = FALSE;
static BOOL		g_bOpen;			// the level g_list[g_done] is being drawn

// The levels of one of them. pList can be NULL.

static int GetLevels(CDecor* pDecor, int gamer, int number, int kind, int* pList)
{
	int		i, nb = 0, last, old = GetGame();
	char	path[MAX_PATH];
	LevelFile*	pFile;

	if (kind == SET_THIS)
	{
		if (pList != NULL) pList[0] = number;
		return 1;
	}
	if (kind == SET_CHOSEN) return LevelsGetChosen(pList);
	if (kind == SET_OWN || kind == SET_FOLDER)
	{
		last = LevelsFind(gamer, &pFile);
		for (i = 0; i < last; i++)
		{
			if (kind == SET_FOLDER && FoldersGet(pFile[i].number) != g_folder) continue;
			if (pList != NULL) pList[nb] = pFile[i].number;
			nb++;
		}
		free(pFile);
		return nb;
	}
	SetGame((kind == SET_FIRST) ? GAME_FIRST : GAME_SECOND);
	last = (kind == SET_FIRST) ? 100 + NBBATTLE_FIRST : 320;
	for (i = 1; i <= last; i++)
	{
		if (kind == SET_FIRST && GetWorldGame(i) != GAME_FIRST) continue;
		pDecor->GetMissionReadPath(path, gamer, i, FALSE);
		if (!IsFile(path)) continue;
		if (pList != NULL) pList[nb] = i;
		nb++;
	}
	SetGame(old);
	return nb;
}

static void AddSet(CDecor* pDecor, int gamer, int number, int kind)
{
	int		nb = GetLevels(pDecor, gamer, number, kind, NULL);

	if (nb == 0 || g_nbSet == MAXSET) return;
	g_set[g_nbSet].kind = kind;
	g_set[g_nbSet].nb = nb;
	g_nbSet++;
}

// from: the page he comes from.

void CEvent::MapsInit(UINT from)
{
	g_from = (from == WM_PHASE_INFO) ? WM_PHASE_INFO : WM_PHASE_LEVELS;
	g_nbSet = g_choice = 0;
	g_bRun = FALSE;
	g_done = -1;
	FoldersNeed(m_gamer);
	g_folder = LevelsGetFolder();
	if (g_from == WM_PHASE_INFO) AddSet(m_pDecor, m_gamer, GetWorld(), SET_THIS);
	else
	{
		AddSet(m_pDecor, m_gamer, 0, SET_CHOSEN);
		if (g_folder != 0) AddSet(m_pDecor, m_gamer, 0, SET_FOLDER);
	}
	AddSet(m_pDecor, m_gamer, 0, SET_OWN);
	AddSet(m_pDecor, m_gamer, 0, SET_SECOND);
	if (HasFirstGame()) AddSet(m_pDecor, m_gamer, 0, SET_FIRST);
	MapsShow();
}

void CEvent::MapsShow()
{
	int		i;

	for (i = 0; i < IMPORTROWS; i++)
	{
		SetHide(WM_BUTTON1 + i, i >= g_nbSet);
		SetState(WM_BUTTON1 + i, i == g_choice);
		SetEnable(WM_BUTTON1 + i, !g_bRun || i == g_choice);
	}
	SetHide(WM_BUTTON12, g_nbSet == 0 || g_done != -1);
	SetHide(WM_BUTTON13, !g_bRun);
	SetHide(WM_BUTTON14, g_bRun || g_done <= 0);
	m_textToolTips[0] = 0;		// another button is there now
}

void CEvent::MapsChoose(int choice)
{
	if (choice < 0 || choice >= g_nbSet || g_bRun) return;
	if (choice != g_choice) g_done = -1;
	g_choice = choice;
	MapsShow();
}

// It ends before all are there. Those that are finished stay.

void CEvent::MapsStop()
{
	m_pDecor->MapEnd();
	g_bRun = g_bOpen = FALSE;
}

void CEvent::MapsLeave()
{
	MapsStop();
	ChangePhase(g_from);
}

/////////////////////////////////////////////////////////////////////////////
// The files

// A name that Windows allows for a file or a folder.

static void AddName(WCHAR* pPath, const char* pName)
{
	WCHAR	name[200];
	int		i, lg;

	ZeroMemory(name, sizeof(name));
	MultiByteToWideChar(CP_ACP, 0, pName, -1, name, 199);
	for (i = 0; name[i] != 0; i++)
	{
		if (name[i] < ' ' || wcschr(L"<>:\"/\\|?*", name[i]) != NULL) name[i] = '_';
	}
	for (lg = i; lg > 0 && (name[lg - 1] == ' ' || name[lg - 1] == '.'); lg--) name[lg - 1] = 0;
	if (lg == 0) wcscpy(name, L"_");
	wcscat(pPath, name);
}

void FileAddName(WCHAR* pPath, const char* pName)
{
	AddName(pPath, pName);
}

// The folder for the pictures of this set, and of this level in it. It is made if it isn't there.

static void GetMapFolder(int kind, int level, const char* pSave, WCHAR* pPath)
{
	char	text[100];

	wcscpy(pPath, GetUserFolder());
	CreateDirectoryW(pPath, NULL);
	wcscat(pPath, L"\\" MAPSFOLDER);
	CreateDirectoryW(pPath, NULL);
	wcscat(pPath, L"\\");
	if (kind == SET_SECOND || kind == SET_FIRST)
	{
		LoadString((kind == SET_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, text, 100);
		AddName(pPath, text);
	}
	else AddName(pPath, pSave);
	CreateDirectoryW(pPath, NULL);
	if (kind == SET_SECOND || kind == SET_FIRST || FoldersGet(level) == 0) return;
	wcscat(pPath, L"\\");
	AddName(pPath, FoldersGetName(FoldersGet(level)));
	CreateDirectoryW(pPath, NULL);
}

// The kind of these levels: the one whose page is open can also be one of a game, with xmission.

int CEvent::MapsGetKind()
{
	int		kind = g_set[g_choice].kind;

	if (kind == SET_THIS && m_bBuildOfficialMissions) return (GetGame() == GAME_FIRST) ? SET_FIRST : SET_SECOND;
	return kind;
}

BOOL CEvent::MapsBegin(int level)
{
	WCHAR	path[3 * MAX_PATH];
	char	name[200], file[MAX_PATH];
	int		kind = MapsGetKind(), size, i;
	BOOL	bGame = (kind == SET_SECOND || kind == SET_FIRST), bOK;
	BYTE*	pLevel;

	m_pDecor->GetMissionReadPath(file, m_gamer, level, !bGame);
	pLevel = LevelReadFile(file, MAXLEVELFILE, &size);
	bOK = (pLevel != NULL && CoopCheckLevel(pLevel, size));
	free(pLevel);
	if (!bOK || !m_pDecor->Read(m_gamer, level, !bGame)) return FALSE;
	GetMapFolder(kind, level, m_name, path);
	sprintf(name, "%.3d %.99s", level, m_pDecor->GetMissionTitle());
	for (i = 0; name[i] != 0; i++)
	{
		if ((BYTE)name[i] < ' ') name[i] = ' ';
	}
	wcscat(path, L"\\");
	AddName(path, name);
	wcscat(path, L".png");
	return m_pDecor->MapBegin(path);
}

// For the pictures of the editor, see buildpicture.cpp.

static int GetEditKind(BOOL bOfficial)
{
	return !bOfficial ? SET_THIS : (GetGame() == GAME_FIRST) ? SET_FIRST : SET_SECOND;
}

void CEvent::MapsGetFolder(WCHAR* pPath)
{
	GetMapFolder(GetEditKind(m_bBuildOfficialMissions), GetWorld(), m_name, pPath);
}

void CEvent::MapsAddFile(WCHAR* pPath, char* pName)
{
	int		i;

	for (i = 0; pName[i] != 0; i++)
	{
		if ((BYTE)pName[i] < ' ') pName[i] = ' ';
	}
	wcscat(pPath, L"\\");
	AddName(pPath, pName);
	wcscat(pPath, L".png");
}

void CEvent::MapsShowFolder(const WCHAR* path)
{
	ShellExecuteW(m_hWnd, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}

void CEvent::MapsOpenFolder()
{
	WCHAR	path[3 * MAX_PATH];

	MapsGetFolder(path);
	MapsShowFolder(path);
}

// Before the page is drawn, because a level is drawn at the same place.

void CEvent::MapsStep()
{
	DWORD	start = GetTickCount();
	int		kind, old = GetGame(), result;

	PictureStep();
	if (m_phase != WM_PHASE_MAPS || !g_bRun) return;
	kind = MapsGetKind();
	if (kind == SET_SECOND) SetGame(GAME_SECOND);
	if (kind == SET_FIRST) SetGame(GAME_FIRST);
	while (g_bRun && GetTickCount() - start < MAPTIMESTEP)
	{
		if (!g_bOpen) g_bOpen = MapsBegin(g_list[g_done]);
		result = g_bOpen ? m_pDecor->MapStep() : MAP_BAD;
		if (result == MAP_GOES) continue;
		if (result == MAP_BAD)
		{
			m_pDecor->MapEnd();
			g_nbBad++;
		}
		g_bOpen = FALSE;
		g_done++;
		if (g_done == g_nbList) g_bRun = FALSE;
	}
	SetGame(old);
	if (!g_bRun) MapsShow();
}

void CEvent::MapsButton(int message)
{
	WCHAR	path[3 * MAX_PATH];

	if (message >= WM_BUTTON1 && message < WM_BUTTON1 + IMPORTROWS) MapsChoose(message - WM_BUTTON1);
	if (message == WM_BUTTON12 && g_nbSet > 0 && g_done == -1)
	{
		g_nbList = GetLevels(m_pDecor, m_gamer, GetWorld(), g_set[g_choice].kind, g_list);
		g_done = g_nbBad = 0;
		g_bRun = (g_nbList > 0);
		g_bOpen = FALSE;
		MapsShow();
	}
	if (message == WM_BUTTON13 && g_bRun)
	{
		MapsStop();
		MapsShow();
	}
	if (message == WM_BUTTON14 && !g_bRun && g_done > 0)
	{
		GetMapFolder(MapsGetKind(), (g_nbList == 1 || g_set[g_choice].kind == SET_FOLDER) ? g_list[0] : 0, m_name, path);
		MapsShowFolder(path);
	}
	if (message == WM_BUTTON15) MapsLeave();
}

BOOL CEvent::MapsKey(WPARAM wParam)
{
	if (wParam == VK_UP) MapsChoose(g_choice - 1);
	else if (wParam == VK_DOWN) MapsChoose(g_choice + 1);
	else if (wParam == VK_RETURN) MapsButton((g_done == -1) ? WM_BUTTON12 : g_bRun ? 0 : WM_BUTTON15);
	else if (wParam == VK_ESCAPE) MapsButton(g_bRun ? WM_BUTTON13 : WM_BUTTON15);
	else return FALSE;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////

static void GetSetName(int kind, char* pText)
{
	static const int	name[] = { TX_MAPSTHIS, TX_MAPSCHOSEN, 0, TX_MAPSOWN, TX_GAMESECOND, TX_GAMEFIRST };

	if (kind == SET_FOLDER) strcpy(pText, FoldersGetName(g_folder));
	else LoadString(name[kind], pText, 100);
}

static void GetCountText(int nb, char* pText)
{
	char	res[100];

	LoadString((nb == 1) ? TX_IMPORTONE : TX_IMPORTNB, res, 100);
	sprintf(pText, res, nb);
}

static int DrawLines(CPixmap* pPixmap, POINT pos, const char* pText, int font)
{
	char	line[300];

	while (*pText != 0)
	{
		pText = GetTextLine(pText, line, 236, font);
		DrawTextLeft(pPixmap, pos, line, font);
		pos.y += 16;
	}
	return pos.y + 6;
}

void CEvent::MapsDraw()
{
	char	text[600], res[300], folder[MAX_PATH];
	int		i, y, percent;

	LoadString(TX_MAPS, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	for (i = 0; i < g_nbSet; i++)
	{
		y = IMPORTTOP + i * IMPORTSTEP;
		GetSetName(g_set[i].kind, text);
		FitText(text, 196);
		DrawTextLeft(m_pPixmap, POINT(102, y + 4), text, (i == g_choice) ? FONTGOLD : FONTWHITE);
		GetCountText(g_set[i].nb, text);
		DrawTextLeft(m_pPixmap, POINT(102, y + 20), text, FONTWHITE);
	}
	if (g_nbSet == 0) return;

	GetSetName(g_set[g_choice].kind, text);
	y = DrawLines(m_pPixmap, POINT(352, 76), text, FONTGOLD);
	if (g_done == -1)
	{
		LoadString(TX_MAPSTEXT, text, sizeof(text));
		y = DrawLines(m_pPixmap, POINT(352, y), text, FONTWHITE);
	}
	else
	{
		LoadString(TX_MAPSDONE, res, sizeof(res));
		sprintf(text, res, g_done - g_nbBad, g_nbList);
		y = DrawLines(m_pPixmap, POINT(352, y), text, FONTWHITE);
		if (g_nbBad > 0)
		{
			LoadString(TX_MAPSBAD, res, sizeof(res));
			sprintf(text, res, g_nbBad);
			y = DrawLines(m_pPixmap, POINT(352, y), text, FONTWHITE);
		}
	}
	GetFolderText(folder);
	LoadString(TX_MAPSFOLDER, res, sizeof(res));
	sprintf(text, res, folder);
	y = DrawLines(m_pPixmap, POINT(352, y), text, FONTWHITE);
	if (g_bRun)
	{
		percent = (g_done * 100 + (g_bOpen ? MapGetPercent() : 0)) / g_nbList;
		m_pPixmap->FillPart(RECT(352, 304, 592, 320), RGB(0, 0, 0));
		m_pPixmap->FillPart(RECT(354, 306, 354 + 236 * percent / 100, 318), RGB(255, 210, 0));
	}

	i = (g_done == -1) ? TX_MAPSDO : g_bRun ? TX_MAPSSTOP : (g_done > 0) ? TX_MAPSOPEN : 0;
	if (i == 0) return;
	LoadString(i, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTDOX + DIMBUTTONX + 6, IMPORTDOY + 12), text, FONTWHITE);
}
