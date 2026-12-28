// EvLevels.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "sound.h"
#include "text.h"

// Not in the original: the page with small pictures of all levels that the player has made in this save (WM_PHASE_LEVELS).
// It comes before the page of one level (WM_PHASE_INFO). The one under the mouse becomes larger.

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
#define MAXPICTURE	(6 * PERPAGE)	// so many stay in memory

typedef struct
{
	FILETIME	time;
	DWORD		size;
	BOOL		bThere;
}
LevelFile;

typedef struct
{
	int			gamer, number;
	FILETIME	time;			// of its file
	DWORD		size;
	DWORD		used;			// when it was needed the last time
	BOOL		bGood;			// it isn't damaged
	BOOL		bBattle;
	char		title[100];
	DWORD		tile[TILEDX * TILEDY];
	DWORD		big[BIGDX * BIGDY];
}
LevelPicture;

static LevelFile		g_file[NBCUSTOM + 1];
static LevelPicture*	g_picture[MAXPICTURE];
static DWORD			g_used = 0;
static int				g_nbPage = 1;
static int				g_page = 0;
static int				g_large = 0;		// the number of the one that is larger, or 0
static DWORD			g_largeTime = 0;	// since when
static BOOL				g_bKeys = FALSE;	// he has chosen it with the keys
static POINT			g_mouse;

// Which numbers are used?

static void FindFiles(int gamer)
{
	WIN32_FIND_DATA	data;
	HANDLE			hFind;
	char			path[MAX_PATH];
	int				i, save, number, last = 0;

	ZeroMemory(g_file, sizeof(g_file));
	sprintf(path, "data\\u%.3d-*.blp", gamer);
	AddUserPath(path);
	hFind = FindFirstFile(path, &data);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (sscanf(data.cFileName + 1, "%3d-%3d", &save, &number) != 2 || save != gamer || number < 1 || number > NBCUSTOM) continue;
			g_file[number].time = data.ftLastWriteTime;
			g_file[number].size = data.nFileSizeLow;
			g_file[number].bThere = TRUE;
		}
		while (FindNextFile(hFind, &data));
		FindClose(hFind);
	}
	for (i = 1; i <= NBCUSTOM; i++)
	{
		if (g_file[i].bThere) last = i;
	}
	g_nbPage = min(last / PERPAGE + 1, NBCUSTOM / PERPAGE);		// there is always a free place at the end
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
	return g_page * PERPAGE + 1;
}

static POINT GetTile(int number)
{
	int		i = number - GetFirst();

	return POINT(GRIDX + i % COLUMNS * STEPX + (STEPX - TILEDX) / 2, GRIDY + i / COLUMNS * STEPY);
}

// Which one is there, with its name? Returns 0 if there is none.

static int GetAt(POINT pos)
{
	int		x = pos.x - GRIDX, y = pos.y - GRIDY;

	if (x < 0 || y < 0 || x >= COLUMNS * STEPX || y >= ROWS * STEPY) return 0;
	return GetFirst() + y / STEPY * COLUMNS + x / STEPX;
}

static void SetLarge(int number)
{
	if (number == g_large) return;
	g_large = number;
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

BOOL CEvent::LevelsAreMine()
{
	return m_bPrivate && !m_bBuildOfficialMissions && !CoopIsOn();
}

void CEvent::LevelsInit()
{
	FindFiles(m_gamer);
	if (m_private < 1 || m_private > NBCUSTOM) m_private = 1;
	g_nbPage = max(g_nbPage, (m_private - 1) / PERPAGE + 1);
	g_page = (m_private - 1) / PERPAGE;
	g_large = 0;
	g_bKeys = FALSE;
	g_mouse = m_oldMousePos;
	LevelsPage(0);
}

void CEvent::LevelsPage(int step)
{
	int		page = min(max(g_page + step, 0), g_nbPage - 1);

	if (page != g_page) g_large = 0;
	g_page = page;
	SetHide(WM_BUTTON1, g_nbPage == 1);
	SetHide(WM_BUTTON2, g_nbPage == 1);
	SetEnable(WM_BUTTON1, g_page > 0);
	SetEnable(WM_BUTTON2, g_page < g_nbPage - 1);
}

void CEvent::LevelsButton(int message)
{
	if (message == WM_BUTTON1) LevelsPage(-1);
	if (message == WM_BUTTON2) LevelsPage(1);
}

BOOL CEvent::LevelsIsOn(POINT pos)
{
	return m_phase == WM_PHASE_LEVELS && GetAt(pos) != 0;
}

void CEvent::LevelsOpen(int number)
{
	m_private = number;
	ChangePhase(WM_PHASE_INFO);
}

BOOL CEvent::LevelsClick(POINT pos)
{
	if (!LevelsIsOn(pos)) return FALSE;
	m_pSound->PlayImage(SOUND_CLICK, pos);
	LevelsOpen(GetAt(pos));
	return TRUE;
}

// With the keys, the large one goes from level to level, and to the next page.

BOOL CEvent::LevelsKey(WPARAM wParam)
{
	int		number = (g_large != 0) ? g_large : 0, last = g_nbPage * PERPAGE;

	if (wParam == VK_PRIOR || wParam == VK_NEXT)
	{
		LevelsPage((wParam == VK_PRIOR) ? -1 : 1);
		return TRUE;
	}
	if (wParam == VK_RETURN)
	{
		LevelsOpen((number != 0) ? number : m_private);
		return TRUE;
	}
	if (wParam == VK_HOME) number = 1;
	else if (wParam == VK_END) number = last;
	else if (wParam != VK_LEFT && wParam != VK_RIGHT && wParam != VK_UP && wParam != VK_DOWN) return FALSE;
	else if (number == 0) number = (m_private >= GetFirst() && m_private < GetFirst() + PERPAGE) ? m_private : GetFirst();
	else
	{
		number += (wParam == VK_LEFT) ? -1 : (wParam == VK_RIGHT) ? 1 : (wParam == VK_UP) ? -COLUMNS : COLUMNS;
		if (number < 1 || number > last) return TRUE;
	}
	LevelsPage((number - 1) / PERPAGE - g_page);
	g_bKeys = TRUE;
	g_mouse = m_oldMousePos;
	SetLarge(number);
	return TRUE;
}

// Before the page is drawn, because a level is drawn in the same place: makes some of the pictures that are still missing.

void CEvent::LevelsStep()
{
	LevelPicture*	p;
	const DescFile*	pDesc;
	BYTE*			pLevel;
	DWORD			start = GetTickCount();
	int				i, number, size;
	BOOL			bOriginal;

	if (m_phase != WM_PHASE_LEVELS) return;
	for (number = GetFirst(); number < GetFirst() + PERPAGE; number++)
	{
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
}

void CEvent::LevelsDraw()
{
	LevelPicture*	p;
	char	text[200], res[100];
	POINT	pos;
	RECT	rect;
	int		number, i, lg;

	LoadString(TX_DESIGNMISSION, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);

	if (g_nbPage > 1)
	{
		LoadString(TX_LEVELSPAGE, res, 100);
		sprintf(text, res, g_page + 1, g_nbPage);
		DrawTextLeft(m_pPixmap, POINT(142, 421), text, FONTWHITE);
	}
	LoadString(TX_IMPORTALL, text, 100);
	DrawTextLeft(m_pPixmap, POINT(IMPORTX + DIMBUTTONX + 6, 421), text, FONTWHITE);

	if (m_oldMousePos.x != g_mouse.x || m_oldMousePos.y != g_mouse.y) g_bKeys = FALSE;
	if (!g_bKeys) SetLarge(GetAt(m_oldMousePos));

	for (number = GetFirst(); number < GetFirst() + PERPAGE; number++)
	{
		pos = GetTile(number);
		rect = RECT(pos.x, pos.y, pos.x + TILEDX, pos.y + TILEDY);
		i = (number == m_private) ? 3 : 1;
		m_pPixmap->FillPart(RECT(rect.left - i, rect.top - i, rect.right + i, rect.bottom + i), RGB(0, 0, 0), 256);
		if (number == m_private) m_pPixmap->FillPart(RECT(rect.left - 2, rect.top - 2, rect.right + 2, rect.bottom + 2), RGB(255, 210, 0), 256);

		p = g_file[number].bThere ? FindPicture(m_gamer, number) : NULL;
		if (p != NULL && p->bGood) m_pPixmap->DrawPicture(p->tile, POINT(TILEDX, TILEDY), rect);
		else m_pPixmap->FillPart(rect, RGB(20, 60, 20), 256);

		sprintf(text, "%d", number);
		m_pPixmap->FillPart(RECT(rect.left, rect.top, rect.left + GetTextWidth(text, FONTLITTLE) + 6, rect.top + 13), RGB(0, 0, 0), 150);
		DrawText(m_pPixmap, POINT(rect.left + 3, rect.top + 1), text, FONTLITTLE);

		if (!g_file[number].bThere)
		{
			strcpy(text, "+");
			DrawMiddle(m_pPixmap, pos.x + TILEDX / 2, pos.y + TILEDY / 2 - 7, text, FONTWHITE);
			continue;
		}
		if (p == NULL) continue;	// it comes soon
		strcpy(text, p->title);
		if (!p->bGood) LoadString(TX_CUSTOMDAMAGED, text, 100);
		else if (text[0] == 0) LoadString(TX_NONAME, text, 100);
		FitWidth(text, STEPX - 8, FONTLITTLE);
		lg = GetTextWidth(text, FONTLITTLE);
		pos = POINT(pos.x + TILEDX / 2 - lg / 2, pos.y + TILEDY + 2);
		m_pPixmap->FillPart(RECT(pos.x - 3, pos.y - (number == m_private), pos.x + lg + 3, pos.y + 12), RGB(0, 0, 0), 130);
		DrawText(m_pPixmap, POINT(pos.x, pos.y), text, FONTLITTLE);
	}
	if (g_large != 0) LevelsDrawLarge();
}

void CEvent::LevelsDrawLarge()
{
	LevelPicture*	p = g_file[g_large].bThere ? FindPicture(m_gamer, g_large) : NULL;
	char	text[200], res[100];
	POINT	pos = GetTile(g_large);
	RECT	rect;
	double	part = min((double)(GetTickCount() - g_largeTime) / BIGTIME, 1);
	int		dx, dy, dyText, middle, lg;

	part = part * (2 - part);		// slower at the end
	dx = TILEDX + (int)((BIGDX - TILEDX) * part);
	dy = TILEDY + (int)((BIGDY - TILEDY) * part);
	dyText = (int)(BIGTEXT * part);
	if (p == NULL || !p->bGood)		// there is nothing to see
	{
		dx = 230;
		dy = 0;
		dyText = 22;
		if (g_file[g_large].bThere && p == NULL) return;
	}
	rect.left = min(max(pos.x + TILEDX / 2 - dx / 2, 34), 610 - dx);
	rect.top = min(max(pos.y + TILEDY / 2 - (dy + dyText) / 2, 30), 392 - dy - dyText);
	rect.right = rect.left + dx;
	rect.bottom = rect.top + dy;
	middle = rect.left + dx / 2;

	m_pPixmap->DrawPanel(RECT(rect.left - 5, rect.top - 5, rect.right + 4, rect.bottom + dyText + 4), RGB(255, 210, 0), 256);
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
	sprintf(text, res, g_large);
	if (p->bBattle)
	{
		LoadString(TX_BATTLELEVEL, res, 100);
		lg = strlen(text);
		sprintf(text + lg, "  -  %s", res);
	}
	DrawMiddle(m_pPixmap, middle, rect.bottom + 21, text, FONTGOLD);
}
