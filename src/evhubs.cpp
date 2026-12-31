// EvHubs.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "folders.h"
#include "game.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "sound.h"
#include "text.h"

// Not in the original: the page with the games of a saved game (WM_PHASE_HUBS). There are the two games, and the hubs that the player
// has added to it. It comes in the place of WM_PHASE_GAME as soon as there is a hub, and it has two more lists: all hubs that can be
// added, from every saved game, and all levels of a hub.

#define COLUMNS		5				// the two lists: like the page of all levels
#define ROWS		4
#define GRIDX		52
#define GRIDY		69
#define STEPX		108
#define STEPY		77
#define TILEDX		82
#define TILEDY		62
#define GAMECOLUMNS	4				// the games are larger
#define GAMEROWS	2
#define GAMEX		49
#define GAMEY		76
#define GAMESTEPX	136
#define GAMESTEPY	154
#define GAMEDX		120
#define GAMEDY		90
#define BIGDX		206				// this is how CDecor::DrawMap makes them
#define BIGDY		158
#define BIGTIME		120				// so long, a level becomes larger, in milliseconds
#define STEPTIME	12				// so long, pictures are made before the page is drawn again
#define MAXPICTURE	40				// so many stay in memory
#define MARK		18				// the small buttons in the corners of a hub

enum { LIST_GAMES, LIST_ADD, LIST_LEVELS };
enum { TILE_FIRST, TILE_SECOND, TILE_HUB, TILE_ADD, TILE_LEVEL, TILE_NEW };
enum { PART_NONE, PART_TILE, PART_REMOVE, PART_LEVELS };

struct HubTile
{
	int			kind;
	int			owner, level;
	int			done, all;			// of a hub
	BOOL		bInner;				// another hub leads to it
	int			entry;				// of g_level
};

struct HubPicture
{
	int			owner, number;
	FILETIME	time;				// of its file
	DWORD		size;
	DWORD		used;				// when it was needed the last time
	BOOL		bGood;
	char		title[100];
	DWORD		tile[TILEDX*TILEDY];
	DWORD		game[GAMEDX*GAMEDY];
	DWORD		big[BIGDX*BIGDY];
};

static int						g_list = LIST_GAMES;
static int						g_owner, g_root;		// for LIST_LEVELS
static std::vector<HubTile>		g_tile;
static std::vector<HubTarget>	g_level;
static HubPicture*				g_picture[MAXPICTURE];
static DWORD					g_used = 0;
static int						g_page = 0;
static int						g_large = -1;			// the tile that is chosen
static DWORD					g_largeTime;
static BOOL						g_bKeys;				// with the keys
static POINT					g_mouse;
static int						g_press = -1, g_pressPart;

static int						g_findSave;				// for LIST_ADD: these levels are looked at next
static LevelFile*				g_pFind = NULL;
static int						g_nbFind, g_findNext;

/////////////////////////////////////////////////////////////////////////////
// The tiles

static int PerPage()
{
	return (g_list == LIST_GAMES) ? GAMECOLUMNS*GAMEROWS : COLUMNS*ROWS;
}

static int GetNbPage()
{
	return max(((int)g_tile.size()-1)/PerPage()+1, 1);
}

static int GetFirst()
{
	return g_page*PerPage();
}

static int GetLast()
{
	return min(GetFirst()+PerPage(), (int)g_tile.size())-1;
}

static RECT GetTile(int index)
{
	int		i = index-GetFirst();
	POINT	pos;

	if ( g_list == LIST_GAMES )
	{
		pos = POINT(GAMEX+i%GAMECOLUMNS*GAMESTEPX+(GAMESTEPX-GAMEDX)/2, GAMEY+i/GAMECOLUMNS*GAMESTEPY);
		return RECT(pos.x, pos.y, pos.x+GAMEDX, pos.y+GAMEDY);
	}
	pos = POINT(GRIDX+i%COLUMNS*STEPX+(STEPX-TILEDX)/2, GRIDY+i/COLUMNS*STEPY);
	return RECT(pos.x, pos.y, pos.x+TILEDX, pos.y+TILEDY);
}

static BOOL IsIn(RECT rect, POINT pos)
{
	return pos.x >= rect.left && pos.x < rect.right && pos.y >= rect.top && pos.y < rect.bottom;
}

static RECT GetPart(int index, int part)
{
	RECT	rect = GetTile(index);

	if ( part == PART_REMOVE )  return RECT(rect.right-MARK, rect.top, rect.right, rect.top+MARK);
	if ( part == PART_LEVELS )  return RECT(rect.right-MARK, rect.bottom-MARK, rect.right, rect.bottom);
	return RECT(rect.left-6, rect.top, rect.right+6, rect.bottom+((g_list == LIST_GAMES) ? 34 : 13));	// with the text below it
}

static int GetAt(POINT pos, int* pPart)
{
	int		i, part;

	*pPart = PART_NONE;
	for ( i=GetFirst() ; i<=GetLast() ; i++ )
	{
		if ( !IsIn(GetPart(i, PART_TILE), pos) )  continue;
		*pPart = PART_TILE;
		for ( part=PART_REMOVE ; part<=PART_LEVELS && g_tile[i].kind == TILE_HUB && g_list == LIST_GAMES ; part++ )
		{
			if ( IsIn(GetPart(i, part), pos) )  *pPart = part;
		}
		return i;
	}
	return -1;
}

static void AddTile(int kind, int owner = 0, int level = 0)
{
	HubTile	tile;

	ZeroMemory(&tile, sizeof(tile));
	tile.kind  = kind;
	tile.owner = owner;
	tile.level = level;
	g_tile.push_back(tile);
}

static void SetLarge(int index)
{
	if ( index == g_large )  return;
	g_large     = index;
	g_largeTime = GetTickCount();
}

static void ForgetOld();

/////////////////////////////////////////////////////////////////////////////
// The lists

int HubsGetChosen(int gamer)
{
	int		i, nb = 0;

	for ( i=0 ; i<HubsGetNb(gamer) ; i++ )  nb += (HubsGet(gamer, i)->bChosen && HubIsLevel(HubsGet(gamer, i)->owner, HubsGet(gamer, i)->root));
	return nb;
}

// Has he made one? It would be useless to ask him which game he wants if there is only one.

BOOL HubsHasAny(int gamer)
{
	LevelFile*	pList;
	int			i, nb = LevelsFind(gamer, &pList);

	for ( i=0 ; i<nb && !LevelIsHub(gamer, &pList[i]) ; i++ );
	free(pList);
	return i < nb;
}

static void FindStop()
{
	free(g_pFind);
	g_pFind    = NULL;
	g_nbFind   = 0;
	g_findNext = 0;
	g_findSave = MAXGAMER+1;
}

void CEvent::HubsShow(int list)
{
	HubSave*	pSave;
	int			i;

	FindStop();
	g_list  = list;
	g_page  = 0;
	g_press = -1;
	g_large = -1;
	g_bKeys = FALSE;
	g_tile.clear();
	g_level.clear();
	if ( list == LIST_GAMES )
	{
		if ( HasFirstGame() )  AddTile(TILE_FIRST);
		AddTile(TILE_SECOND);
		for ( i=0 ; i<HubsGetNb(m_gamer) ; i++ )
		{
			pSave = HubsGet(m_gamer, i);
			if ( !pSave->bChosen || !HubIsLevel(pSave->owner, pSave->root) )  continue;
			AddTile(TILE_HUB, pSave->owner, pSave->root);
			HubCount(pSave->owner, pSave->root, pSave, &g_tile.back().done, &g_tile.back().all);
		}
		AddTile(TILE_ADD);
	}
	if ( list == LIST_ADD )
	{
		g_findSave = 0;
		if ( !m_bBuildOfficialMissions )  AddTile(TILE_NEW);		// else, the editor has the levels of the games
	}
	if ( list == LIST_LEVELS )
	{
		HubList(m_gamer, g_owner, g_root, &g_level);
		for ( i=0 ; i<(int)g_level.size() ; i++ )
		{
			AddTile(TILE_LEVEL, g_owner, g_level[i].level);
			g_tile.back().entry = i;
		}
	}
	HubsPage(0);
}

void CEvent::HubsInit()
{
	m_pPixmap->CacheSmall(CHTITLE1, PICTURE_FIRST "init.blp", POINT( GAMEDX, GAMEDY ));
	m_pPixmap->CacheSmall(CHTITLE2, "init.blp", POINT( GAMEDX, GAMEDY ));
	ForgetOld();
	HubsShow(g_list);
}

// The page comes next: with this list.

void CEvent::HubsBegin(BOOL bAdd)
{
	g_list = bAdd ? LIST_ADD : LIST_GAMES;
}

void CEvent::HubsPage(int step)
{
	g_page = min(max(g_page+step, 0), GetNbPage()-1);
	if ( step != 0 )  SetLarge(-1);
	if ( m_phase != WM_PHASE_HUBS )  return;
	SetHide(WM_BUTTON1, GetNbPage() == 1);
	SetHide(WM_BUTTON2, GetNbPage() == 1);
	SetEnable(WM_BUTTON1, g_page > 0);
	SetEnable(WM_BUTTON2, g_page < GetNbPage()-1);
	SetTip(WM_PHASE_GAMER, (g_list == LIST_GAMES) ? TX_CHOOSEPLAYER : TX_HUBSBACK);
}

// Out of one of the two lists. FALSE: he leaves the page.

BOOL CEvent::HubsBack()
{
	if ( g_list == LIST_GAMES )  return FALSE;
	if ( HubsGetChosen(m_gamer) == 0 && HasFirstGame() )
	{
		g_list = LIST_GAMES;
		return ChangePhase(WM_PHASE_GAME);
	}
	HubsShow(LIST_GAMES);
	return TRUE;
}

// More hubs for LIST_ADD: at first those of this saved game, then the others. Those that no other hub leads to come before the others.

static BOOL IsInner(int owner, int level)
{
	std::vector<HubDoor>	door;
	int		i, j;

	for ( i=0 ; i<g_nbFind ; i++ )
	{
		if ( g_pFind[i].number == level || !LevelIsHub(owner, &g_pFind[i]) )  continue;
		HubReadDoors(owner, g_pFind[i].number, &door, NULL);
		for ( j=0 ; j<(int)door.size() ; j++ )
		{
			if ( !door[j].bBack && door[j].level == level )  return TRUE;
		}
	}
	return FALSE;
}

static void FindMore(int gamer)
{
	DWORD		start = GetTickCount();
	HubSave*	pSave;
	int			i, first, owner = (g_findSave == 1) ? gamer : (g_findSave <= gamer) ? g_findSave-1 : g_findSave;

	while ( g_findSave <= MAXGAMER && GetTickCount()-start < STEPTIME )
	{
		if ( g_findNext == g_nbFind )
		{
			for ( first=(int)g_tile.size() ; first>0 && g_tile[first-1].owner == owner && g_pFind != NULL ; first-- );
			for ( i=first ; i<(int)g_tile.size() ; i++ )  g_tile[i].bInner = IsInner(owner, g_tile[i].level);
			for ( i=(int)g_tile.size()-1 ; i>first ; i-- )		// they only change their places
			{
				for ( int j=first ; j<i ; j++ )
				{
					if ( g_tile[j].bInner > g_tile[j+1].bInner )
					{
						HubTile	tile = g_tile[j];
						g_tile[j]   = g_tile[j+1];
						g_tile[j+1] = tile;
					}
				}
			}
			free(g_pFind);
			g_pFind    = NULL;
			g_nbFind   = 0;
			g_findNext = 0;
			if ( ++g_findSave > MAXGAMER )  break;
			owner = (g_findSave == 1) ? gamer : (g_findSave <= gamer) ? g_findSave-1 : g_findSave;
			g_nbFind = LevelsFind(owner, &g_pFind);
			continue;
		}
		if ( LevelIsHub(owner, &g_pFind[g_findNext++]) )
		{
			i = g_pFind[g_findNext-1].number;
			pSave = HubsFind(gamer, owner, i, FALSE);
			if ( pSave == NULL || !pSave->bChosen )  AddTile(TILE_HUB, owner, i);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// The pictures

static HubPicture* FindPicture(int owner, int number)
{
	int		i;

	for ( i=0 ; i<MAXPICTURE ; i++ )
	{
		if ( g_picture[i] == NULL || g_picture[i]->owner != owner || g_picture[i]->number != number )  continue;
		g_picture[i]->used = ++g_used;
		return g_picture[i];
	}
	return NULL;
}

static BOOL GetFileInfo(int owner, int number, WIN32_FILE_ATTRIBUTE_DATA* pData)
{
	char	path[MAX_PATH];

	LevelGetPath(owner, number, path);
	return GetFileAttributesEx(path, GetFileExInfoStandard, pData);
}

// They have changed? The page asks only once, when it opens.

static void ForgetOld()
{
	WIN32_FILE_ATTRIBUTE_DATA	data;
	int		i;

	for ( i=0 ; i<MAXPICTURE ; i++ )
	{
		if ( g_picture[i] == NULL )  continue;
		if ( GetFileInfo(g_picture[i]->owner, g_picture[i]->number, &data) && data.nFileSizeLow == g_picture[i]->size && CompareFileTime(&data.ftLastWriteTime, &g_picture[i]->time) == 0 )  continue;
		free(g_picture[i]);
		g_picture[i] = NULL;
	}
}

static HubPicture* NewPicture()
{
	int		i, best = 0;

	for ( i=0 ; i<MAXPICTURE ; i++ )
	{
		if ( g_picture[i] == NULL )
		{
			g_picture[i] = (HubPicture*)malloc(sizeof(HubPicture));
			return g_picture[i];
		}
		if ( g_picture[i]->used < g_picture[best]->used )  best = i;
	}
	return g_picture[best];
}

void CEvent::HubsStep()
{
	WIN32_FILE_ATTRIBUTE_DATA	data;
	HubPicture*	p;
	BYTE*		pLevel;
	DWORD		start = GetTickCount();
	int			i, j, size;
	BOOL		bOriginal;

	if ( m_phase != WM_PHASE_HUBS )
	{
		if ( g_findSave <= MAXGAMER )  FindStop();
		return;
	}
	if ( g_list == LIST_ADD && g_findSave <= MAXGAMER )
	{
		FindMore(m_gamer);
		HubsPage(0);
	}
	for ( i=GetFirst() ; i<=GetLast() ; i++ )
	{
		if ( (g_tile[i].kind != TILE_HUB && g_tile[i].kind != TILE_LEVEL) || FindPicture(g_tile[i].owner, g_tile[i].level) != NULL )  continue;
		p = NewPicture();
		if ( p == NULL )  return;
		ZeroMemory(p, sizeof(HubPicture));
		p->owner  = g_tile[i].owner;
		p->number = g_tile[i].level;
		p->used   = ++g_used;
		if ( GetFileInfo(p->owner, p->number, &data) )
		{
			p->time = data.ftLastWriteTime;
			p->size = data.nFileSizeLow;
		}
		pLevel = m_pDecor->CoopReadLevel(p->owner, COOP_CUSTOM+p->number, &size, &bOriginal);
		if ( pLevel != NULL && CoopCheckLevel(pLevel, size) && m_pDecor->ReadLevel(pLevel, size) )
		{
			strcpy(p->title, m_pDecor->GetMissionTitle());
			for ( j=0 ; p->title[j] != 0 ; j++ )
			{
				if ( (BYTE)p->title[j] < ' ' )  p->title[j] = ' ';
			}
			m_pDecor->DrawMap(TRUE, -1);
			p->bGood = m_pPixmap->GetPicture(CHMAP, p->big, POINT(BIGDX, BIGDY));
			if ( p->bGood )
			{
				CPixmap::ReducePicture(p->big, POINT(BIGDX, BIGDY), p->tile, POINT(TILEDX, TILEDY));
				CPixmap::ReducePicture(p->big, POINT(BIGDX, BIGDY), p->game, POINT(GAMEDX, GAMEDY));
			}
		}
		free(pLevel);
		if ( GetTickCount()-start >= STEPTIME )  return;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The mouse and the keys

BOOL CEvent::HubsIsOn(POINT pos)
{
	int		part;

	return m_phase == WM_PHASE_HUBS && GetAt(pos, &part) != -1;
}

// Can he go there? With the cheats, he can go everywhere.

BOOL CEvent::HubsIsShut(int index)
{
	const HubTile*	p = &g_tile[index];

	return p->kind == TILE_LEVEL && g_level[p->entry].bShut && !HasAllMissions() && !m_bBuildOfficialMissions;
}

void CEvent::HubsOpen(int index, int part)
{
	HubTile		tile = g_tile[index];
	HubPicture*	pPicture = (tile.kind == TILE_HUB || tile.kind == TILE_LEVEL) ? FindPicture(tile.owner, tile.level) : NULL;
	HubSave*	pSave;

	if ( pPicture != NULL && !pPicture->bGood && part != PART_REMOVE )  return;		// a damaged file
	switch ( tile.kind )
	{
	case TILE_FIRST:
	case TILE_SECOND:
		PostMessage(m_hWnd, (tile.kind == TILE_FIRST) ? WM_GAME1 : WM_GAME2, 0, 0);
		return;
	case TILE_ADD:
		HubsShow(LIST_ADD);
		return;
	case TILE_NEW:
		m_bPrivate = TRUE;
		if ( ChangePhase(WM_PHASE_LEVELS) && m_phase == WM_PHASE_LEVELS )  LevelsNewHub();
		return;
	case TILE_HUB:
		if ( g_list == LIST_ADD || part == PART_REMOVE )
		{
			pSave = HubsFind(m_gamer, tile.owner, tile.level, TRUE);
			if ( pSave == NULL )  return;
			pSave->bChosen = (part != PART_REMOVE);
			HubsWrite();
			if ( HubsGetChosen(m_gamer) == 0 )
			{
				g_list = LIST_GAMES;
				ChangePhase(HasFirstGame() ? WM_PHASE_GAME : WM_PHASE_HUBS);
				return;
			}
			index = g_page;
			HubsShow(LIST_GAMES);
			HubsPage((part == PART_REMOVE) ? index : GetNbPage());		// he sees the new one
			return;
		}
		if ( part == PART_LEVELS || (m_bPrivate && m_bBuildOfficialMissions) )		// xmission: the original also has a page with all levels then
		{
			g_owner = tile.owner;
			g_root  = tile.level;
			HubsShow(LIST_LEVELS);
			return;
		}
		if ( !HubGameBegin(m_gamer, tile.owner, tile.level, TRUE) )  return;
		m_bPrivate = TRUE;
		ChangePhase(WM_PHASE_PLAY);
		return;
	case TILE_LEVEL:
		if ( HubsIsShut(index) || !HubGameBegin(m_gamer, g_owner, g_root, TRUE) )  return;
		HubGameGo(&g_level[tile.entry]);
		m_bPrivate = TRUE;
		ChangePhase(WM_PHASE_PLAY);
		return;
	}
}

BOOL CEvent::HubsMouse(UINT message, POINT pos)
{
	int		index, part;

	if ( m_phase != WM_PHASE_HUBS )  return FALSE;
	index = GetAt(pos, &part);
	if ( message == WM_LBUTTONDOWN )
	{
		g_press     = index;
		g_pressPart = part;
		return FALSE;
	}
	if ( message != WM_LBUTTONUP )  return FALSE;
	if ( index == -1 || index != g_press || part != g_pressPart )  return FALSE;
	g_press = -1;
	m_pSound->PlayImage(SOUND_CLICK, pos);
	HubsOpen(index, part);
	return TRUE;
}

void CEvent::HubsButton(UINT message)
{
	if ( message == WM_BUTTON1 )  HubsPage(-1);
	if ( message == WM_BUTTON2 )  HubsPage(1);
}

BOOL CEvent::HubsKey(WPARAM key)
{
	int		index = g_large, columns = (g_list == LIST_GAMES) ? GAMECOLUMNS : COLUMNS;

	if ( key == VK_PRIOR || key == VK_NEXT )
	{
		HubsPage((key == VK_PRIOR) ? -1 : 1);
		return TRUE;
	}
	if ( g_tile.empty() )  return FALSE;
	if ( key == VK_RETURN )
	{
		if ( index != -1 )  HubsOpen(index, PART_TILE);
		return TRUE;
	}
	if ( key == VK_DELETE )
	{
		if ( index != -1 && g_list == LIST_GAMES && g_tile[index].kind == TILE_HUB )  HubsOpen(index, PART_REMOVE);
		return TRUE;
	}
	if ( key == VK_HOME )  index = 0;
	else if ( key == VK_END )  index = (int)g_tile.size()-1;
	else if ( key != VK_LEFT && key != VK_RIGHT && key != VK_UP && key != VK_DOWN )  return FALSE;
	else if ( index == -1 )  index = GetFirst();
	else  index += (key == VK_LEFT) ? -1 : (key == VK_RIGHT) ? 1 : (key == VK_UP) ? -columns : columns;
	if ( index < 0 || index >= (int)g_tile.size() )  return TRUE;
	HubsPage(index/PerPage()-g_page);
	g_bKeys = TRUE;
	g_mouse = m_oldMousePos;
	SetLarge(index);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The page

static void FitWidth(char* pText, int width, int font)
{
	int		lg = strlen(pText);

	while ( lg > 2 && GetTextWidth(pText, font) > width )  strcpy(pText+--lg-2, "..");
}

static void DrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font)
{
	DrawText(pPixmap, POINT(x-GetTextWidth(pText, font)/2, y), pText, font);
}

static void GetTitle(const HubPicture* p, char* pText)
{
	pText[0] = 0;
	if ( p == NULL )  return;
	strcpy(pText, p->title);
	if ( !p->bGood )  LoadString(TX_CUSTOMDAMAGED, pText, 100);
	else if ( pText[0] == 0 )  LoadString(TX_NONAME, pText, 100);
}

void CEvent::HubsDrawMark(int index, int part)
{
	RECT		rect = GetPart(index, part);
	COLORREF	color = IsIn(rect, m_oldMousePos) ? RGB(255, 210, 0) : RGB(255, 255, 255);
	int			i;

	m_pPixmap->FillPart(rect, RGB(0, 0, 0), 170);
	for ( i=0 ; i<8 && part == PART_REMOVE ; i++ )
	{
		m_pPixmap->FillPart(RECT(rect.left+5+i, rect.top+5+i, rect.left+7+i, rect.top+6+i), color);
		m_pPixmap->FillPart(RECT(rect.left+12-i, rect.top+5+i, rect.left+14-i, rect.top+6+i), color);
	}
	for ( i=0 ; i<9 && part == PART_LEVELS ; i++ )		// small tiles
	{
		POINT	pos = POINT(rect.left+3+i%3*4+i%3/2, rect.top+4+i/3*4);
		m_pPixmap->FillPart(RECT(pos.x, pos.y, pos.x+3, pos.y+2), color);
	}
}

void CEvent::HubsDrawTile(int index)
{
	HubTile		tile = g_tile[index];
	HubPicture*	p = (tile.kind == TILE_HUB || tile.kind == TILE_LEVEL) ? FindPicture(tile.owner, tile.level) : NULL;
	RECT		rect = GetTile(index);
	BOOL		bGames = (g_list == LIST_GAMES), bChosen = (bGames && index == g_large);
	char		text[200], res[100];
	int			i = bChosen ? 3 : 1, middle = (rect.left+rect.right)/2, lg;

	m_pPixmap->FillPart(RECT(rect.left-i, rect.top-i, rect.right+i, rect.bottom+i), RGB(0, 0, 0));
	if ( bChosen )  m_pPixmap->FillPart(RECT(rect.left-2, rect.top-2, rect.right+2, rect.bottom+2), RGB(255, 210, 0));
	text[0] = 0;
	switch ( tile.kind )
	{
	case TILE_FIRST:
	case TILE_SECOND:
		m_pPixmap->DrawIcon(-1, (tile.kind == TILE_FIRST) ? CHTITLE1 : CHTITLE2, 0, POINT(rect.left, rect.top), 1);
		LoadString((tile.kind == TILE_FIRST) ? TX_GAMEFIRST : TX_GAMESECOND, text, 100);
		break;
	case TILE_ADD:
		m_pPixmap->FillPart(rect, RGB(20, 60, 20));
		strcpy(text, "+");
		DrawMiddle(m_pPixmap, middle, (rect.top+rect.bottom)/2-7, text, FONTWHITE);
		LoadString(TX_HUBSADD, text, 100);
		break;
	case TILE_NEW:
		m_pPixmap->FillPart(rect, RGB(20, 60, 20));
		m_pPixmap->DrawIcon(-1, CHBUTTON, 6+IC_BT_HUB, POINT(middle-DIMBUTTONX/2, (rect.top+rect.bottom-DIMBUTTONY)/2));
		LoadString(TX_HUBNEW, text, 100);
		break;
	default:
		if ( p != NULL && p->bGood && bGames )  m_pPixmap->DrawPicture(p->game, POINT(GAMEDX, GAMEDY), rect);
		else if ( p != NULL && p->bGood )       m_pPixmap->DrawPicture(p->tile, POINT(TILEDX, TILEDY), rect);
		else  m_pPixmap->FillPart(rect, RGB(20, 60, 20));
		GetTitle(p, text);
	}

	if ( tile.kind == TILE_LEVEL )
	{
		const HubTarget*	pLevel = &g_level[tile.entry];

		if ( HubsIsShut(index) )  m_pPixmap->FillPart(rect, RGB(0, 0, 0), 150);
		strcpy(res, pLevel->label);
		m_pPixmap->FillPart(RECT(rect.left, rect.top, rect.left+GetTextWidth(res, FONTLITTLE)+6, rect.top+13), pLevel->bHub ? RGB(150, 70, 0) : RGB(0, 0, 0), pLevel->bHub ? 256 : 150);
		DrawText(m_pPixmap, POINT(rect.left+3, rect.top+1), res, FONTLITTLE);
		if ( pLevel->bDone )
		{
			m_pPixmap->FillPart(RECT(rect.right-20, rect.bottom-18, rect.right, rect.bottom), RGB(140, 230, 80));		// the tick is black
			m_pPixmap->PaintSmall(CHBUTTON, 6+IC_BT_ACCEPT, RECT(rect.right-22, rect.bottom-21, rect.right+2, rect.bottom+3), 0, 0);
		}
	}
	if ( bGames && tile.kind == TILE_HUB )
	{
		HubsDrawMark(index, PART_LEVELS);
		if ( bChosen )  HubsDrawMark(index, PART_REMOVE);
	}

	if ( bGames )
	{
		FitWidth(text, GAMESTEPX-4, FONTWHITE);
		DrawTextLeft(m_pPixmap, POINT(middle-GetTextWidth(text)/2, rect.bottom+6), text, FONTWHITE);
		text[0] = 0;
		if ( tile.kind == TILE_HUB && tile.all > 0 )
		{
			LoadString(TX_HUBSDONE, res, 100);
			sprintf(text, res, tile.done, tile.all);
		}
		if ( tile.kind == TILE_FIRST || tile.kind == TILE_SECOND )  GetDoorsText(tile.kind == TILE_FIRST, text);
		if ( text[0] != 0 )  DrawMiddle(m_pPixmap, middle, rect.bottom+23, text, FONTLITTLE);
		return;
	}
	if ( text[0] == 0 )  return;
	FitWidth(text, STEPX-8, FONTLITTLE);
	lg = GetTextWidth(text, FONTLITTLE);
	m_pPixmap->FillPart(RECT(middle-lg/2-3, rect.bottom+2, middle-lg/2+lg+3, rect.bottom+14), RGB(0, 0, 0), 130);
	DrawText(m_pPixmap, POINT(middle-lg/2, rect.bottom+2), text, FONTLITTLE);
}

// The level under the mouse becomes larger, with its whole name.

void CEvent::HubsDrawLarge()
{
	HubTile		tile = g_tile[g_large];
	HubPicture*	p = FindPicture(tile.owner, tile.level);
	RECT		rect = GetTile(g_large), big;
	double		part = min((double)(GetTickCount()-g_largeTime)/BIGTIME, 1);
	int			dx, dy, dyText, middle;
	char		text[300], res[100], name[100];

	if ( p == NULL || !p->bGood )  return;
	part = part*(2-part);			// slower at the end
	dx = TILEDX+(int)((BIGDX-TILEDX)*part);
	dy = TILEDY+(int)((BIGDY-TILEDY)*part);
	dyText = (int)(38*part);
	big.left   = min(max((rect.left+rect.right)/2-dx/2, 34), 610-dx);
	big.top    = min(max((rect.top+rect.bottom)/2-(dy+dyText)/2, 30), 392-dy-dyText);
	big.right  = big.left+dx;
	big.bottom = big.top+dy;
	middle     = big.left+dx/2;
	m_pPixmap->DrawPanel(RECT(big.left-5, big.top-5, big.right+4, big.bottom+dyText+4), RGB(255, 210, 0), 256);
	m_pPixmap->DrawPicture(p->big, POINT(BIGDX, BIGDY), big);
	if ( part < 1 )  return;
	GetTitle(p, text);
	FitWidth(text, BIGDX, FONTWHITE);
	DrawMiddle(m_pPixmap, middle, big.bottom+4, text, FONTWHITE);
	if ( g_list == LIST_ADD )		// where is it from?
	{
		if ( !ReadName(tile.owner, name) )  sprintf(name, "%d", tile.owner);
		if ( tile.owner == m_gamer )  strcpy(name, m_name);
		LoadString(TX_HUBSFROM, res, 100);
		sprintf(text, res, name);
	}
	else
	{
		LoadString(HubsIsShut(g_large) ? TX_HUBSSHUT : g_level[tile.entry].bDone ? TX_HUBSISDONE : TX_HUBSISOPEN, res, 100);
		sprintf(text, res, g_level[tile.entry].label);
	}
	FitWidth(text, BIGDX, FONTGOLD);
	DrawMiddle(m_pPixmap, middle, big.bottom+21, text, FONTGOLD);
}

void CEvent::HubsDraw()
{
	HubPicture*	p;
	char		text[200], res[100];
	int			index, part;

	text[0] = 0;
	if ( g_list == LIST_GAMES )  LoadString(TX_HUBSTITLE, text, 100);
	if ( g_list == LIST_ADD )    LoadString(TX_HUBSCHOOSE, text, 100);
	if ( g_list == LIST_LEVELS )
	{
		p = FindPicture(g_owner, g_root);
		if ( p != NULL )  GetTitle(p, text);
	}
	FitWidth(text, 340, FONTGOLD);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE/2-GetTextWidth(text)/2, 36), text, FONTGOLD);
	if ( GetNbPage() > 1 )
	{
		LoadString(TX_LEVELSPAGE, res, 100);
		sprintf(text, res, g_page+1, GetNbPage());
		DrawTextLeft(m_pPixmap, POINT(142, 421), text, FONTWHITE);
	}
	if ( g_list == LIST_ADD && g_findSave > MAXGAMER && (g_tile.empty() || (g_tile.size() == 1 && g_tile[0].kind == TILE_NEW)) )
	{
		LoadString(TX_HUBSNONE, text, 200);
		DrawMiddle(m_pPixmap, LXIMAGE/2, 200, text, FONTWHITE);
		LoadString(TX_HUBSNONE2, text, 200);
		DrawMiddle(m_pPixmap, LXIMAGE/2, 220, text, FONTWHITE);
	}
	if ( g_tile.empty() )  return;

	if ( m_oldMousePos.x != g_mouse.x || m_oldMousePos.y != g_mouse.y )  g_bKeys = FALSE;
	index = GetAt(m_oldMousePos, &part);
	if ( !g_bKeys )  SetLarge(index);
	if ( m_textToolTips[0] == 0 )
	{
		LoadString((index != -1 && g_tile[index].kind == TILE_NEW) ? TX_HUBNEWTIP : (g_list == LIST_ADD) ? TX_HUBSADDHELP : (g_list == LIST_LEVELS) ? TX_HUBSLEVELHELP : (part == PART_REMOVE) ? TX_HUBSREMOVE : (part == PART_LEVELS) ? TX_HUBSLEVELS : TX_HUBSHELP, text, 200);
		DrawText(m_pPixmap, POINT(LEVELSPREV, 456), text, FONTLITTLE);
	}
	for ( index=GetFirst() ; index<=GetLast() ; index++ )  HubsDrawTile(index);
	if ( g_large != -1 && g_list != LIST_GAMES )  HubsDrawLarge();
}
