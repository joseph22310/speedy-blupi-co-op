// BuildHub.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "coop.h"
#include "custom.h"
#include "def.h"
#include "electric.h"
#include "event.h"
#include "folders.h"
#include "hub.h"
#include "joint.h"
#include "levels.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: doors to other own levels, in the editor (see hub.h). They make a level a hub.
//
// The window at the right side has the other levels of this saved game. The player drags one of them into the level: onto a door,
// or to a free place, where it gets a door. All numbers can also be typed, in the box above a door. Whoever builds together with a
// host only sees numbers, because the levels are those of the host.
//
// A door can have the picture of any item. The box has a button for that: then the menus of the items are open, and the next click
// in them is for the door.

#define ROWDY			20
#define SWITCHDY		20
#define FOOTLINES		3
#define NOTEDX			260			// so much of the title is in the text at the top
#define DRAGFAR			4			// so many pixels, then it is no click any more
#define LISTTIME		2000		// ms: the list is made again
#define LISTFAST		4			// if it takes longer, only when it is opened

struct HubLevel
{
	LevelFile	file;
	int			door;				// the number of its door in this level, or 0
};

static std::vector<HubLevel>	g_level;
static int		g_gamer = 0;		// they are of this saved game
static DWORD	g_time = 0;
static int		g_fast = 0;
static int		g_change = -1;		// CDecor::UndoGetChange

static int		g_next = 0;			// the next door leads to this level
static int		g_channel = CHOBJECT;	// and has this picture
static int		g_icon = HUBPICTURE;

static int		g_drag = 0;			// this level is on the mouse
static BOOL		g_bMoved;
static POINT	g_from;

static BOOL		g_bPick = FALSE;	// the menus are open for the picture of this door
static BoxItem	g_pickItem;

/////////////////////////////////////////////////////////////////////////////
// The doors in the level

// The smallest number that no door has

int CDecor::HubGetFree()
{
	static BYTE	bUsed[HUBNUMBERMOST+1];
	HubDoor		door;
	int			i;

	ZeroMemory(bUsed, sizeof(bUsed));
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		if ( !door.bBack )  bUsed[door.number] = TRUE;
	}
	for ( i=1 ; i<HUBNUMBERMOST && bUsed[i] ; i++ );
	return i;
}

// The door that leads there, or any door for 0. The way back only counts for -1. Returns -1 if there is none.

int CDecor::HubFind(int level)
{
	HubDoor	door;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		if ( level == -1 || (!door.bBack && (level == 0 || door.level == level)) )  return i;
	}
	return -1;
}

BOOL CDecor::HubIs()
{
	return HubFind(0) != -1;
}

// Do the doors stay open when all lives are lost? All of them have the same answer.

BOOL CDecor::HubGetKeep()
{
	HubDoor	door;
	int		i = HubFind(0);

	if ( i == -1 )  return FALSE;
	HubGetDoor(&m_moveObject[i], &door);
	return door.bKeep;
}

void CDecor::HubSetKeep(BOOL bKeep)
{
	HubDoor	door;
	int		i;

	UndoStroke();
	UndoBefore();
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		door.bKeep = bKeep;
		HubSetDoor(&m_moveObject[i], &door);
	}
	UndoAfter(FALSE);
}

// An item of the menu is placed. One of another kind that is there becomes this one, with the same number and the same level.
// Returns its rank, or -1.

int CDecor::HubPlace(POINT cel, int index)
{
	HubDoor	door;
	int		rank = CustomFind(cel, TYPE_HUBDOOR);

	ZeroMemory(&door, sizeof(door));
	if ( rank != -1 )
	{
		HubGetDoor(&m_moveObject[rank], &door);
		if ( HubGetItem(&door) == index )  return rank;
	}
	else
	{
		door.number = HubGetFree();
		door.bKeep  = HubGetKeep();
		if ( index != CUSTOM_HUBBACK )
		{
			door.level = g_next;
			g_next = 0;
		}
	}
	door.bBack   = (index == CUSTOM_HUBBACK);
	door.channel = (index == CUSTOM_HUBWORLD) ? g_channel : NOPICTURE;
	door.icon    = (index == CUSTOM_HUBWORLD) ? g_icon : 0;
	if ( rank == -1 )  rank = CustomPlace(cel, TYPE_HUBDOOR, ICON_HUBBACK);
	if ( rank == -1 )  return -1;
	HubSetDoor(&m_moveObject[rank], &door);
	return rank;
}

// A level has been dropped there. It gets a door, or the one that is there leads to it now. Returns FALSE if there is no place.

BOOL CDecor::HubDrop(POINT pos, int level, int index)
{
	HubDoor	door;
	POINT	cel = ScreenPosToCelPos(pos);
	int		part, rank = BuildFindAt(pos, &part);

	if ( rank != -1 && m_moveObject[rank].type != TYPE_HUBDOOR )  rank = -1;
	if ( rank == -1 && !IsValidCel(cel) )  return FALSE;
	UndoStroke();
	UndoBefore();
	if ( rank == -1 )  rank = CustomFind(cel, TYPE_HUBDOOR);
	if ( rank == -1 )
	{
		rank = HubPlace(cel, index);
		if ( rank != -1 )  PaintPlaced(cel, MENUCUSTOM, index, m_decor[cel.x][cel.y].icon, m_bigDecor[cel.x][cel.y].icon);
	}
	if ( rank != -1 )
	{
		HubGetDoor(&m_moveObject[rank], &door);
		if ( door.bBack )  door.number = HubGetFree();		// it leads there now
		door.bBack = FALSE;
		door.level = level;
		HubSetDoor(&m_moveObject[rank], &door);
	}
	else  g_build.bFull = TRUE;
	UndoAfter(FALSE);
	return rank != -1;
}

BOOL CDecor::HubSetPicture(const BoxItem* pItem, int channel, int icon, DWORD paint)
{
	HubDoor	door;
	int		rank = BoxFind(pItem);

	if ( rank == -1 || m_moveObject[rank].type != TYPE_HUBDOOR )  return FALSE;
	UndoStroke();
	UndoBefore();
	HubGetDoor(&m_moveObject[rank], &door);
	door.bBack   = FALSE;
	door.channel = channel;
	door.icon    = icon;
	HubSetDoor(&m_moveObject[rank], &door);
	ObjectSetPaint(&m_moveObject[rank], paint);
	UndoAfter(FALSE);
	return TRUE;
}

int CDecor::HubGetValue(int rank, int row)
{
	HubDoor	door;

	HubGetDoor(&m_moveObject[rank], &door);
	return (row == ROW_HUBNUMBER) ? door.number : (row == ROW_HUBLEVEL) ? door.level : door.bFree;
}

void CDecor::HubSetValue(int rank, int row, int value)
{
	HubDoor	door;

	HubGetDoor(&m_moveObject[rank], &door);
	if ( row == ROW_HUBNUMBER )  door.number = value;
	if ( row == ROW_HUBLEVEL )   door.level = value;
	if ( row == ROW_HUBFREE )    door.bFree = value;
	HubSetDoor(&m_moveObject[rank], &door);
}

// The pipette has taken one: the next ones have this picture.

void HubTakeNext(DWORD64 key)
{
	HubDoor	door;

	HubUnpack(key, &door);
	if ( door.channel == NOPICTURE )  return;
	g_channel = door.channel;
	g_icon    = door.icon;
}

DWORD64 HubGetNext(int index)
{
	HubDoor	door;

	ZeroMemory(&door, sizeof(door));
	door.number  = 1;
	door.bBack   = (index == CUSTOM_HUBBACK);
	door.channel = (index == CUSTOM_HUBWORLD) ? g_channel : NOPICTURE;
	door.icon    = (index == CUSTOM_HUBWORLD) ? g_icon : 0;
	return HubPack(&door);
}

/////////////////////////////////////////////////////////////////////////////
// The levels

void HubForget()
{
	g_gamer = 0;
}

void CEvent::HubMake()
{
	LevelFile*	pList;
	HubLevel	level;
	DWORD		begin = GetTickCount();
	int			i, nb;

	nb = LevelsFind(m_gamer, &pList);
	g_level.clear();
	for ( i=0 ; i<nb ; i++ )
	{
		if ( !ISCUSTOM(pList[i].number) || pList[i].number == m_private )  continue;		// not this one itself
		level.file = pList[i];
		level.door = 0;
		g_level.push_back(level);
	}
	free(pList);
	g_gamer  = m_gamer;
	g_time   = GetTickCount();
	g_fast   = g_time-begin;
	g_change = -1;
}

// The levels of the one who has this window

BOOL CEvent::HubHasLevels()
{
	return !JointIsHere() || CoopIsHost();
}

static int FindLevel(int number)
{
	int		first = 0, last = (int)g_level.size()-1, middle;

	while ( first <= last )
	{
		middle = (first+last)/2;
		if ( g_level[middle].file.number == number )  return middle;
		if ( g_level[middle].file.number < number )   first = middle+1;
		else                                          last = middle-1;
	}
	return -1;
}

// "7: The castle". pText: HUBTEXT letters. Returns FALSE if the door doesn't lead anywhere.

BOOL CEvent::HubGetName(int level, char* pText)
{
	const char*	pTitle;
	const char*	pMaker;
	char		res[100];
	int			i;

	if ( level == 0 )
	{
		LoadString(TX_HUBNOLEVEL, pText, HUBTEXT);
		return FALSE;
	}
	sprintf(pText, "%d", level);
	if ( !HubHasLevels() )  return TRUE;
	if ( g_gamer != m_gamer || (g_fast < LISTFAST && GetTickCount()-g_time > LISTTIME) )  HubMake();
	i = FindLevel(level);
	if ( i == -1 )
	{
		LoadString((level == m_private) ? TX_HUBITSELF : TX_HUBGONE, res, sizeof(res));
		sprintf(pText, res, level);
		return FALSE;
	}
	if ( LevelGetNames(m_gamer, &g_level[i].file, &pTitle, &pMaker) && pTitle[0] != 0 )  sprintf(pText, "%d: %.90s", level, pTitle);
	return TRUE;
}

int CEvent::HubGetProblem(int level)
{
	if ( level == 0 )  return TX_CHECKHUBNONE;
	if ( !HubHasLevels() )  return 0;
	if ( g_gamer != m_gamer || GetTickCount()-g_time > LISTTIME )  HubMake();
	if ( FindLevel(level) != -1 )  return 0;
	return (level == m_private) ? TX_CHECKHUBSELF : TX_CHECKHUBGONE;
}

// All of them, for the AI helper. Returns 0 after the last one.

int CEvent::HubGetLevel(int rank)
{
	if ( !HubHasLevels() )  return 0;
	if ( g_gamer != m_gamer || rank == 0 )  HubMake();
	return (rank < (int)g_level.size()) ? g_level[rank].file.number : 0;
}

// The next level that is there, for the buttons of the box

int CEvent::HubStep(int level, int way)
{
	int		i, nb = (int)g_level.size(), best = 0;

	if ( !HubHasLevels() )  return min(max(level+way, 0), NBCUSTOM);
	if ( g_gamer != m_gamer )  HubMake();
	for ( i=0 ; i<nb ; i++ )
	{
		if ( way > 0 && g_level[i].file.number > level )  return g_level[i].file.number;
		if ( way < 0 && g_level[i].file.number < level )  best = g_level[i].file.number;
	}
	return (way > 0) ? level : best;
}

/////////////////////////////////////////////////////////////////////////////
// The window

BOOL CEvent::HubStepList(BOOL bOpen)
{
	HubDoor	door;
	int		i, rank, change = m_pDecor->UndoGetChange();

	if ( bOpen || g_gamer != m_gamer || (g_fast < LISTFAST && GetTickCount()-g_time > LISTTIME) )  HubMake();
	if ( change == g_change )  return FALSE;
	g_change = change;
	for ( i=0 ; i<(int)g_level.size() ; i++ )  g_level[i].door = 0;
	for ( rank=0 ; rank<g_nbPlace ; rank++ )
	{
		if ( !m_pDecor->HubGetAt(rank, &door) || door.bBack )  continue;
		i = FindLevel(door.level);
		if ( i != -1 && (g_level[i].door == 0 || door.number < g_level[i].door) )  g_level[i].door = door.number;
	}
	return TRUE;
}

BOOL CDecor::HubGetAt(int rank, HubDoor* pDoor)
{
	if ( m_moveObject[rank].type != TYPE_HUBDOOR )  return FALSE;
	HubGetDoor(&m_moveObject[rank], pDoor);
	return TRUE;
}

void CEvent::HubListPlace(SideLook* pLook)
{
	pLook->name   = TX_HUBWINDOW;
	pLook->nbRow  = HubHasLevels() ? (int)g_level.size() : 0;
	pLook->dyRow  = ROWDY;
	pLook->dyFoot = 6+FOOTLINES*DIMLITTLEY+(m_pDecor->HubIs() ? 4+SWITCHDY : 0);
	pLook->empty  = HubHasLevels() ? TX_HUBEMPTY : TX_HUBGUEST;
}

void CEvent::HubListPress(int what, int value)
{
	if ( what == HIT_ROW && value < (int)g_level.size() )
	{
		g_drag   = g_level[value].file.number;
		g_from   = g_build.mouse;
		g_bMoved = FALSE;
	}
	if ( what == HIT_SWAP )
	{
		m_pDecor->HubSetKeep(!m_pDecor->HubGetKeep());
		BuildButtons();
		SideRefresh();
	}
}

void CEvent::HubListDrawRow(int row, RECT rect)
{
	HubLevel*	pLevel = &g_level[row];
	const char*	pTitle;
	const char*	pMaker;
	char		text[120];
	int			x = rect.right-6, width;
	BOOL		bHub = LevelIsHub(m_gamer, &pLevel->file);
	RECT		sign;
	HubDoor		door;

	SideDrawRow(m_pPixmap, row, rect, pLevel->file.number == g_next || pLevel->file.number == g_drag);
	sprintf(text, "%d", pLevel->file.number);
	DrawText(m_pPixmap, POINT(rect.left+6, rect.top+1), text, FONTGOLD);
	sprintf(text, "%d", g_level.back().file.number);		// all titles below each other
	width = GetTextWidth(text);
	if ( pLevel->door != 0 )		// the sign of its door
	{
		ZeroMemory(&door, sizeof(door));
		door.number  = pLevel->door;
		door.channel = NOPICTURE;
		sign = RECT(x-20, rect.top+1, x, rect.bottom-1);
		m_pPixmap->PaintSmall(CHOBJECT, HubFindSign(&door, 0), sign, 0, 0);
		x -= 24;
	}
	if ( bHub )
	{
		LoadString(TX_HUBMARK, text, sizeof(text));
		x -= GetTextWidth(text, FONTLITTLE);
		DrawText(m_pPixmap, POINT(x, rect.top+3), text, FONTLITTLE);
		x -= 6;
	}
	if ( !LevelGetNames(m_gamer, &pLevel->file, &pTitle, &pMaker) || pTitle[0] == 0 )  LoadString(TX_NONAME, text, sizeof(text));
	else  sprintf(text, "%.100s", pTitle);
	SideDrawFit(m_pPixmap, POINT(rect.left+6+width+8, rect.top+1), text, x-rect.left-width-18, FONTWHITE);
}

void CEvent::HubListDraw(RECT foot)
{
	char	text[300], name[HUBTEXT];
	RECT	rect;

	if ( HubHasLevels() )
	{
		if ( g_next != 0 )
		{
			HubGetName(g_next, name);
			LoadString(TX_HUBNEXT, text, sizeof(text));
			SideDrawLines(m_pPixmap, RECT(foot.left+2, foot.top+4, foot.right, foot.bottom), text, FONTLITTLE, 2);
			SideDrawFit(m_pPixmap, POINT(foot.left+2, foot.top+6+2*DIMLITTLEY), name, foot.right-foot.left-4, FONTGOLD);
		}
		else
		{
			LoadString(TX_HUBFOOT, text, sizeof(text));
			SideDrawLines(m_pPixmap, RECT(foot.left+2, foot.top+4, foot.right, foot.bottom), text, FONTLITTLE, FOOTLINES);
		}
	}
	if ( !m_pDecor->HubIs() )  return;
	rect = RECT(foot.left, foot.bottom-SWITCHDY, foot.right, foot.bottom);
	SideAddHit(HIT_SWAP, 0, rect);
	SideDrawButton(m_pPixmap, HIT_SWAP, 0, rect, m_pDecor->HubGetKeep());
	LoadString(m_pDecor->HubGetKeep() ? TX_HUBKEEP : TX_HUBCLOSE, text, sizeof(text));
	DrawText(m_pPixmap, POINT((rect.left+rect.right-GetTextWidth(text, FONTLITTLE))/2, rect.top+4), text, FONTLITTLE);
}

/////////////////////////////////////////////////////////////////////////////
// A level on the mouse

BOOL HubIsDrag()
{
	return g_drag != 0 && g_bMoved;
}

void CEvent::HubDragStop()
{
	g_drag = 0;
}

// Returns TRUE if nobody else gets it.

BOOL CEvent::HubMouse(UINT message, POINT pos, int fwKeys)
{
	char		name[HUBTEXT];
	int			level = g_drag, i;
	BOOL		bIn;

	if ( g_drag == 0 )  return FALSE;
	if ( m_phase != WM_PHASE_BUILD || g_build.panel != PANEL_NONE || SideGet() != SIDE_HUB || (message == WM_MOUSEMOVE && !(fwKeys & MK_LBUTTON)) )		// its release is lost
	{
		HubDragStop();
		return FALSE;
	}
	if ( message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_LBUTTONDOWN )
	{
		HubDragStop();
		BuildIgnore();
		return TRUE;
	}
	if ( message != WM_MOUSEMOVE && message != WM_LBUTTONUP )  return FALSE;
	g_build.mouse = pos;
	if ( abs(pos.x-g_from.x) > DRAGFAR || abs(pos.y-g_from.y) > DRAGFAR )  g_bMoved = TRUE;
	bIn = (g_bMoved && !SideHasMouse(pos) && !MouseOnButton(pos) && m_pDecor->ViewHasPos(pos));
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	BuildNoButton();
	m_pDecor->SetCelHiliFromScreenPos(bIn ? pos : POINT(-1, -1));
	if ( message == WM_MOUSEMOVE )  return TRUE;

	HubDragStop();
	if ( bIn )
	{
		i = FindLevel(level);
		if ( !m_pDecor->HubDrop(pos, level, (i != -1 && LevelIsHub(m_gamer, &g_level[i].file)) ? CUSTOM_HUBWORLD : CUSTOM_HUBLEVEL) )
		{
			ShowNote(TX_BUILDFULL);
			return FALSE;
		}
		HubGetName(level, name);
		for ( i=strlen(name) ; i>3 && GetTextWidth(name)>NOTEDX ; )  strcpy(name+(--i)-2, "..");
		ShowNoteName(TX_HUBDROPPED, name);
		BuildButtons();
		BuildClick();
		SideRefresh();
	}
	else if ( !g_bMoved )  g_next = (g_next == level) ? 0 : level;
	return FALSE;		// for BuildIgnore
}

// Its name at the mouse, in the layer of the buttons

void CEvent::HubDragDraw()
{
	char	name[HUBTEXT];
	POINT	pos = ViewToTools(g_build.mouse), dim = GetToolsDim();
	RECT	rect;
	int		width;

	if ( !HubIsDrag() )  return;
	HubGetName(g_drag, name);
	width = min(GetTextWidth(name), 180);
	rect  = RECT(pos.x+14, pos.y+10, pos.x+14+width+12, pos.y+10+19);
	OffsetRect(&rect, min(dim.x-2-rect.right, 0), min(dim.y-2-rect.bottom, 0));
	m_pPixmap->HudCut(rect);
	m_pPixmap->DrawPanel(rect, COLOREDGE, 230);
	SideDrawFit(m_pPixmap, POINT(rect.left+6, rect.top+2), name, width, FONTWHITE);
}

/////////////////////////////////////////////////////////////////////////////
// The picture of a door

BOOL HubIsPick()
{
	return g_bPick;
}

void HubPickEnd()
{
	g_bPick = FALSE;
}

// What makes no picture

BOOL HubCanPick(int menu, int index)
{
	return menu != MENUCUSTOM || (index != CUSTOM_GHOST && (index < CUSTOM_HUBLEVEL || index > CUSTOM_HUBBACK));
}

void CEvent::HubPickOpen()
{
	static int	menu = 2;

	g_pickItem = g_box.item;
	if ( ItemsGetMenu() > 0 )  menu = ItemsGetMenu();
	BoxClose();
	ItemsOpen(menu);
	g_bPick = TRUE;
}

// The look that is chosen in the menus at this moment. *pChannel is -1 if it has none.

void CEvent::HubGetPicture(int menu, int index, int* pChannel, int* pIcon, DWORD* pPaint)
{
	static BuildLook	look[MAXLOOKS];
	int		i, nb;
	DWORD	ink;

	*pChannel = CHOBJECT;
	*pPaint   = 0;
	if ( menu == MENUCUSTOM && index < CUSTOM_WATER+NBWATER )
	{
		*pIcon = ICON_WATER+2*(index-CUSTOM_WATER)+1;
		return;
	}
	if ( menu == MENUCUSTOM && (index == CUSTOM_AIR || index == CUSTOM_WALLBOMB) )
	{
		*pIcon = (index == CUSTOM_AIR) ? ICON_AIR : ICON_WALLBOMB;
		return;
	}
	if ( menu == MENUCUSTOM && index == CUSTOM_NPC )
	{
		*pChannel = CHBLUPI;
		*pIcon    = 0;
		*pPaint   = NextGetPaint(menu, index);
		return;
	}
	nb = m_pDecor->BuildGetLooks(menu, index, look);		// a lift looks like a block
	for ( i=0 ; i<nb && (!look[i].bNow || look[i].channel == -1 || look[i].number != 0) ; i++ );
	if ( i < nb )
	{
		*pChannel = look[i].channel;
		*pIcon    = (look[i].channel == CHOBJECT) ? GetShownIcon(look[i].icon) : look[i].icon;
		*pPaint   = look[i].item.paint;
		return;
	}
	ItemsGetPicture(menu, index, pChannel, pIcon, pPaint, &ink);
}

void CEvent::HubPickItem(int menu, int index)
{
	int		channel, icon;
	DWORD	paint;

	HubGetPicture(menu, index, &channel, &icon, &paint);
	HubPickTake(channel, icon, paint);
}

void CEvent::HubPickTake(int channel, int icon, DWORD paint)
{
	COLORREF	color;

	if ( channel == -1 || !HubHasPicture(channel, icon) )  return;
	if ( !HubHasPaint(channel, icon) || !BuildHasPaint() )  paint = 0;
	if ( paint != 0 && !(paint & PAINT_ON) )		// one of the colors of the slime. This number would be something else here
	{
		color = SlimeGetColor(paint);
		paint = PAINT_ON | GetRValue(color)<<16 | GetGValue(color)<<8 | GetBValue(color);
	}
	BuildPanel(PANEL_NONE);
	BuildClick();
	if ( !m_pDecor->HubSetPicture(&g_pickItem, channel, icon, paint) )  return;		// it isn't there any more
	g_channel = channel;
	g_icon    = icon;
	NextSetPaint(MENUCUSTOM, CUSTOM_HUBWORLD, paint);
	BuildButtons();
}

/////////////////////////////////////////////////////////////////////////////

// While the tutorial shows something, the player's own choice waits.

void HubTour(int what)
{
	static int	kept[3];

	if ( what == TOUR_KEEP )
	{
		kept[0] = g_next;
		kept[1] = g_channel;
		kept[2] = g_icon;
		return;
	}
	g_next    = (what == TOUR_BACK) ? kept[0] : 0;
	g_channel = (what == TOUR_BACK) ? kept[1] : CHOBJECT;
	g_icon    = (what == TOUR_BACK) ? kept[2] : HUBPICTURE;
	g_drag    = 0;
	g_bPick   = FALSE;
}

// Another level is open in the editor.

void HubBegin()
{
	g_next = 0;
	g_drag = 0;
	HubForget();
}
