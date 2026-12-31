// BuildNpc.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "build.h"
#include "buildbox.h"
#include "buildnpc.h"
#include "buildside.h"
#include "buildtour.h"
#include "colors.h"
#include "def.h"
#include "emote.h"
#include "event.h"
#include "misc.h"
#include "npc.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "sound.h"
#include "text.h"
#include "view.h"

// See buildnpc.h. At the left, there are all texts as boxes, with a line from each one to what comes after it. At the right,
// there is what belongs to Blupi himself, and below it the chosen text with the answers.
//
// The window works with a copy (g_npc). It goes into the level when the player has stopped for a moment, and all of it is one
// step for undo there. In here, undo has its own steps.

#define NPCEDGE			8			// around everything
#define NPCMAXDX		900
#define NPCMAXDY		580
#define SIDEWIDTH		216			// at the right
#define HEADDY			18
#define FOOTDY			26
#define FIELDDY			15
#define ANSWERDY		27			// two lines
#define TEXTLINES		7
#define EMOTEDIM		22
#define STEPDIM			15
#define PICTUREDIM		46

#define NODEDX			140			// a box of the diagram
#define NODEHEAD		17
#define NODELINES		2
#define NODEROW			14
#define NODEGAPX		46
#define NODEGAPY		16
#define NODEEDGE		20			// from the edge of the diagram
#define PORTNEAR		9			// so near is on it
#define NBTREEZOOM		4

#define TILEDIM			38			// to choose an emote
#define TILESROW		6

#define APPLYTIME		700			// ms
#define CLICKMOVE		3
#define MAXSTEP			80
#define MAXSPOT			60
#define THENPORT		7			// a port is box*8+answer

#define INKLIGHT		RGB(244, 240, 226)
#define INKDARK			RGB(24, 20, 16)
#define INKHINT			RGB(168, 158, 136)
#define PAPER			RGB(255, 255, 250)
#define COLORLINE		RGB(206, 176, 92)

enum { SPOT_NONE, SPOT_WINDOW, SPOT_TREE, SPOT_BOX, SPOT_PORT, SPOT_FIELD, SPOT_LESS, SPOT_MORE, SPOT_EMOTE, SPOT_TILE, SPOT_TILES, SPOT_ADDANSWER,
	   SPOT_DELANSWER, SPOT_NEWBOX, SPOT_ARRANGE, SPOT_UNDO, SPOT_REDO, SPOT_DONE, SPOT_CANCEL, SPOT_DELBOX, SPOT_PICTURE };
enum { FIELD_NAME, FIELD_TEXT, FIELD_ANSWER };				// and the other answers
enum { EMOTE_COME, EMOTE_GO, EMOTE_BOX };
enum { MOVE_NONE, MOVE_BOX, MOVE_PORT, MOVE_VIEW };

struct Spot
{
	int		what;
	int		value;
	RECT	rect;
};

static const double	table_zoom[NBTREEZOOM] = { 0.4, 0.55, 0.75, 1 };

static BOOL		g_bOpen = FALSE;
static BoxItem	g_item;
static DWORD	g_paint;			// his color
static Npc		g_npc;
static DWORD64	g_first;			// his key when it was opened, for "Cancel"
static BOOL		g_bApplied;			// something has gone into the level
static DWORD	g_change = 0;		// 0, or since when it hasn't
static Npc*		g_step[MAXSTEP];	// for undo
static int		g_nbStep = 0, g_now = 0;
static BOOL		g_bTyping;			// the next letter belongs to the same step

static int		g_chosen;				// the chosen one
static int		g_field, g_caret;
static POINT	g_view;				// the left upper corner of the diagram
static int		g_zoom;
static int		g_pick = -1;		// an emote is chosen for this
static int		g_move = MOVE_NONE, g_moveValue;
static BOOL		g_bMoved;
static POINT	g_moveFrom, g_moveLast;
static POINT	g_mouse;
static Spot		g_spot[MAXSPOT];
static int		g_nbSpot = 0;
static Spot		g_over;
static RECT		g_window, g_tree, g_side;
static int		g_note = 0;			// instead of the hint
static DWORD	g_noteTime;
static int		g_wheelRest = 0;

static int		g_show = 0;			// this emote is played, to see and hear it
static DWORD	g_showTime;
static int		g_showStep, g_showSound = -1;

// All that can be seen of it. As long as this is the same, its last picture is shown again: to draw all these texts takes much
// longer than the whole level behind it.

struct Drawn
{
	Npc		npc;
	int		chosen, field, caret, zoom, pick, move, moveValue, overWhat, overValue, note, show, showStep, now, nbStep, tick;
	POINT	view, mouse;
	RECT	window;
	DWORD	paint;
};

static Drawn	g_drawn, g_next;
static BOOL		g_bDrawn = FALSE;	// there is a picture of g_drawn
static RECT		g_caretRect;		// where the caret blinks: it isn't in this picture

BOOL NpcEditIsOpen()
{
	return g_bOpen;
}

/////////////////////////////////////////////////////////////////////////////
// The steps

static void PushStep()
{
	int		i;

	while ( g_nbStep > g_now+1 )  free(g_step[--g_nbStep]);
	if ( g_nbStep == MAXSTEP )
	{
		free(g_step[0]);
		for ( i=1 ; i<g_nbStep ; i++ )  g_step[i-1] = g_step[i];
		g_nbStep --;
	}
	g_step[g_nbStep] = (Npc*)malloc(sizeof(Npc));
	if ( g_step[g_nbStep] == NULL )  return;
	*g_step[g_nbStep] = g_npc;
	g_now = g_nbStep++;
}

static void Changed(BOOL bTyping = FALSE)
{
	if ( bTyping && g_bTyping && g_now > 0 && g_now == g_nbStep-1 )  *g_step[g_now] = g_npc;
	else  PushStep();
	g_bTyping = bTyping;
	g_change  = GetTickCount() | 1;
}

static void ClearSteps()
{
	while ( g_nbStep > 0 )  free(g_step[--g_nbStep]);
	g_now = 0;
}

static void Note(int text)
{
	g_note     = text;
	g_noteTime = GetTickCount();
}

/////////////////////////////////////////////////////////////////////////////
// The fields

static int GetNbField()
{
	return FIELD_ANSWER+g_npc.box[g_chosen].nbAnswer;
}

static char* GetField(int field, int* pMax)
{
	if ( field == FIELD_NAME )
	{
		*pMax = NPCNAME;
		return g_npc.name;
	}
	if ( field == FIELD_TEXT )
	{
		*pMax = NPCTEXT;
		return g_npc.box[g_chosen].text;
	}
	*pMax = NPCANSWER;
	return g_npc.box[g_chosen].answer[field-FIELD_ANSWER].text;
}

static void SetField(int field)
{
	int		max;

	g_field   = min(max(field, 0), GetNbField()-1);
	g_caret   = strlen(GetField(g_field, &max));
	g_bTyping = FALSE;
}

static void SelectBox(int box)
{
	g_chosen = min(max(box, 0), g_npc.nbBox-1);
	SetField(FIELD_TEXT);
}

static BOOL PutLetter(char letter)
{
	int		max;
	char*	pText = GetField(g_field, &max);
	int		lg = strlen(pText);

	if ( lg >= max )  return FALSE;
	memmove(pText+g_caret+1, pText+g_caret, lg-g_caret+1);
	pText[g_caret++] = letter;
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The diagram

static int GetNodeDy(int box)
{
	return NODEHEAD+NODELINES*DIMLITTLEY+5+max(g_npc.box[box].nbAnswer, 1)*NODEROW+4;
}

static int* GetNext(int port)
{
	NpcBox*	pBox = &g_npc.box[port/8];

	return (port%8 == THENPORT) ? &pBox->next : &pBox->answer[port%8].next;
}

static POINT GetPort(int port)
{
	int		row = (port%8 == THENPORT) ? 0 : port%8;

	return POINT(g_npc.box[port/8].x+NODEDX, g_npc.box[port/8].y+NODEHEAD+NODELINES*DIMLITTLEY+5+row*NODEROW+NODEROW/2);
}

static POINT GetEntry(int box)
{
	return POINT(g_npc.box[box].x, g_npc.box[box].y+NODEHEAD/2);
}

static double GetTreeZoom()
{
	return table_zoom[g_zoom];
}

// From the diagram to the picture of the diagram, and back

static POINT ToTree(POINT pos)
{
	return POINT((int)floor((pos.x-g_view.x)*GetTreeZoom()), (int)floor((pos.y-g_view.y)*GetTreeZoom()));
}

static POINT FromTools(POINT pos)
{
	return POINT((int)floor((pos.x-g_tree.left)/GetTreeZoom())+g_view.x, (int)floor((pos.y-g_tree.top)/GetTreeZoom())+g_view.y);
}

static BOOL IsFree(int box, int x, int y)
{
	int		i;

	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		if ( i != box && abs(g_npc.box[i].x-x) < NODEDX+NODEGAPX/2 && y < g_npc.box[i].y+GetNodeDy(i)+NODEGAPY/2 && g_npc.box[i].y < y+GetNodeDy(box)+NODEGAPY/2 )  return FALSE;
	}
	return TRUE;
}

static void PlaceBox(int box, int x, int y)
{
	g_npc.box[box].x = min(max(x, NODEEDGE), NPCFAR);
	g_npc.box[box].y = min(max(y, NODEEDGE), NPCFAR);
}

// One column after the other: how many texts are before it?

static void Arrange()
{
	int		column[MAXNPCBOX], list[MAXNPCBOX], bottom[MAXNPCBOX+1];
	int		i, k, nb = 0, last = 0, next;

	for ( i=0 ; i<g_npc.nbBox ; i++ )  column[i] = -1;
	for ( i=0 ; i<=MAXNPCBOX ; i++ )   bottom[i] = NODEEDGE;
	for ( i=0 ; i<g_npc.nbBox ; i++ )			// also those that nothing leads to
	{
		if ( column[i] != -1 )  continue;
		column[i] = 0;
		for ( k=nb, list[nb++]=i ; k<nb ; k++ )
		{
			for ( next=0 ; next<max(g_npc.box[list[k]].nbAnswer, 1) ; next++ )
			{
				last = *GetNext(list[k]*8+((g_npc.box[list[k]].nbAnswer == 0) ? THENPORT : next));
				if ( last == NPC_END || column[last] != -1 )  continue;
				column[last] = column[list[k]]+1;
				list[nb++]   = last;
			}
		}
	}
	for ( i=0 ; i<nb ; i++ )
	{
		k = list[i];
		PlaceBox(k, NODEEDGE+column[k]*(NODEDX+NODEGAPX), bottom[column[k]]);
		bottom[column[k]] += GetNodeDy(k)+NODEGAPY;
	}
}

static RECT GetAll()
{
	RECT	all = { NPCFAR, NPCFAR, 0, 0 };
	int		i;

	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		all.left   = min(all.left, g_npc.box[i].x);
		all.top    = min(all.top, g_npc.box[i].y);
		all.right  = max(all.right, g_npc.box[i].x+NODEDX);
		all.bottom = max(all.bottom, g_npc.box[i].y+GetNodeDy(i));
	}
	return all;
}

// So that all of it can be seen, if that is possible

static void FitView()
{
	RECT	all = GetAll();
	int		dx = g_tree.right-g_tree.left, dy = g_tree.bottom-g_tree.top;

	for ( g_zoom=NBTREEZOOM-1 ; g_zoom>0 && ((all.right-all.left+2*NODEEDGE)*GetTreeZoom() > dx || (all.bottom-all.top+2*NODEEDGE)*GetTreeZoom() > dy) ; g_zoom-- );
	g_view = POINT(all.left-NODEEDGE, all.top-NODEEDGE);
}

static void ShowBox(int box)
{
	int		dx = (int)((g_tree.right-g_tree.left)/GetTreeZoom()), dy = (int)((g_tree.bottom-g_tree.top)/GetTreeZoom());

	g_view.x = max(min(g_view.x, g_npc.box[box].x-NODEEDGE), g_npc.box[box].x+NODEDX+NODEEDGE-dx);
	g_view.y = max(min(g_view.y, g_npc.box[box].y-NODEEDGE), g_npc.box[box].y+GetNodeDy(box)+NODEEDGE-dy);
}

// Returns -1 if there is no room for more.

static int NewBox(int x, int y)
{
	int		box = g_npc.nbBox;

	if ( box == MAXNPCBOX )
	{
		Note(TX_NPCFULL);
		return -1;
	}
	NpcClear(&g_npc.box[box]);
	g_npc.nbBox ++;
	PlaceBox(box, x, y);
	return box;
}

static void DeleteBox(int box)
{
	int		i, k, *pNext;

	if ( box == 0 )
	{
		Note(TX_NPCHINTSTART);
		return;
	}
	for ( i=box ; i<g_npc.nbBox-1 ; i++ )  g_npc.box[i] = g_npc.box[i+1];
	NpcClear(&g_npc.box[--g_npc.nbBox]);
	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		for ( k=-1 ; k<g_npc.box[i].nbAnswer ; k++ )
		{
			pNext = GetNext(i*8+((k == -1) ? THENPORT : k));
			if ( *pNext == box )      *pNext = NPC_END;
			else if ( *pNext > box )  (*pNext) --;
		}
	}
	SelectBox((g_chosen > box) ? g_chosen-1 : min(g_chosen, g_npc.nbBox-1));
	Changed();
}

static void AddAnswer()
{
	NpcBox*	pBox = &g_npc.box[g_chosen];

	if ( pBox->nbAnswer == MAXNPCANSWER )  return;
	pBox->answer[pBox->nbAnswer].text[0] = 0;
	pBox->answer[pBox->nbAnswer].next    = (pBox->nbAnswer == 0) ? pBox->next : NPC_END;
	pBox->next = NPC_END;
	pBox->nbAnswer ++;
	SetField(FIELD_ANSWER+pBox->nbAnswer-1);
	Changed();
}

static void DeleteAnswer(int answer)
{
	NpcBox*	pBox = &g_npc.box[g_chosen];
	int		i;

	if ( pBox->nbAnswer == 1 )  pBox->next = pBox->answer[0].next;
	for ( i=answer ; i<pBox->nbAnswer-1 ; i++ )  pBox->answer[i] = pBox->answer[i+1];
	pBox->nbAnswer --;
	pBox->answer[pBox->nbAnswer].text[0] = 0;
	pBox->answer[pBox->nbAnswer].next    = NPC_END;
	SetField(min(g_field, GetNbField()-1));
	Changed();
}

// The button: a text that comes after the chosen one, if nothing else does.

static void AddBox()
{
	NpcBox*	pBox = &g_npc.box[g_chosen];
	int		box, k, port = -1, x = pBox->x+NODEDX+NODEGAPX, y = pBox->y;

	if ( pBox->nbAnswer == 0 && pBox->next == NPC_END )  port = g_chosen*8+THENPORT;
	for ( k=pBox->nbAnswer-1 ; k>=0 ; k-- )
	{
		if ( pBox->answer[k].next == NPC_END )  port = g_chosen*8+k;
	}
	box = NewBox(x, y);
	if ( box == -1 )  return;
	while ( !IsFree(box, x, y) && y < NPCFAR )  y += NODEGAPY/2;
	PlaceBox(box, x, y);
	if ( port != -1 )  *GetNext(port) = box;
	SelectBox(box);
	ShowBox(box);
	Changed();
}

/////////////////////////////////////////////////////////////////////////////
// Opening and closing

BOOL CDecor::NpcSet(const BoxItem* pItem, DWORD64 key, BOOL bNew)
{
	int		rank = BoxFind(pItem);

	if ( rank == -1 || m_moveObject[rank].type != TYPE_NPC )  return FALSE;
	if ( key == 0 || key == NpcGetKey(&m_moveObject[rank]) )  return TRUE;
	if ( bNew )  UndoStroke();
	UndoBefore();
	NpcSetKey(&m_moveObject[rank], key);
	UndoAfter(FALSE);
	return TRUE;
}

void CDecor::NpcOpen(const BoxItem* pItem)
{
	int		i, rank = BoxFind(pItem);
	BOOL	bPlaced = FALSE;

	if ( rank == -1 || m_moveObject[rank].type != TYPE_NPC )  return;
	g_item  = *pItem;
	g_paint = ObjectGetPaint(&m_moveObject[rank]);
	g_first = NpcGetKey(&m_moveObject[rank]);
	NpcRead(g_first, &g_npc);
	ClearSteps();
	g_bOpen    = TRUE;
	g_bApplied = g_bTyping = FALSE;
	g_change = 0;
	g_note   = 0;
	g_pick   = -1;
	g_move   = MOVE_NONE;
	g_show   = 0;
	g_over.what = SPOT_NONE;
	SetRectEmpty(&g_window);
	for ( i=0 ; i<g_npc.nbBox ; i++ )  bPlaced |= (g_npc.box[i].x != 0 || g_npc.box[i].y != 0);
	if ( !bPlaced )  Arrange();
	SelectBox(0);
	PushStep();
}

void CEvent::NpcEditOpen()
{
	m_pDecor->NpcOpen(&g_box.item);
	if ( !g_bOpen )  return;
	BoxClose();
	ShowNote(0);
	BuildClick();
}

void CEvent::NpcEditApply()
{
	g_change = 0;
	if ( m_pDecor->NpcSet(&g_item, NpcKeep(&g_npc), !g_bApplied) )
	{
		g_bApplied = TRUE;
		return;
	}
	NpcEditClose(FALSE);		// somebody else has taken him away
	ShowNote(TX_NPCGONE);
}

void CEvent::NpcEditClose(BOOL bKeep)
{
	if ( !g_bOpen )  return;
	g_bOpen = g_bDrawn = FALSE;
	m_pPixmap->KeepFree();
	if ( g_showSound != -1 )  m_pSound->StopSound(g_showSound);
	g_showSound = -1;
	m_pDecor->NpcSet(&g_item, bKeep ? NpcKeep(&g_npc) : g_first, !g_bApplied);
	m_pDecor->UndoStroke();
	ClearSteps();
}

// The level is left while it is open.

void CEvent::NpcEditLeave()
{
	NpcEditClose(TRUE);
}

void CEvent::NpcEditStepTo(int step)
{
	if ( step < 0 || step >= g_nbStep )  return;
	g_now     = step;
	g_npc     = *g_step[g_now];
	g_change  = GetTickCount() | 1;
	g_chosen     = min(g_chosen, g_npc.nbBox-1);
	g_pick    = -1;
	SetField(g_field);
}

/////////////////////////////////////////////////////////////////////////////
// What is where

static void AddSpot(int what, int value, RECT rect)
{
	if ( g_nbSpot == MAXSPOT )  return;
	g_spot[g_nbSpot].what  = what;
	g_spot[g_nbSpot].value = value;
	g_spot[g_nbSpot].rect  = rect;
	g_nbSpot ++;
}

static BOOL IsOver(int what, int value = 0)
{
	return g_over.what == what && g_over.value == value;
}

static Spot GetSpot(POINT pos)
{
	Spot	spot = { SPOT_NONE };
	POINT	place;
	int		i, k, port, near_ = (int)(PORTNEAR/GetTreeZoom());

	for ( i=g_nbSpot-1 ; i>=0 && !PtInRect(&g_spot[i].rect, pos) ; i-- );
	if ( i < 0 )  return spot;
	spot = g_spot[i];
	if ( spot.what != SPOT_TREE )  return spot;
	pos = FromTools(pos);
	for ( i=g_npc.nbBox-1 ; i>=0 ; i-- )
	{
		for ( k=0 ; k<max(g_npc.box[i].nbAnswer, 1) ; k++ )
		{
			port  = i*8+((g_npc.box[i].nbAnswer == 0) ? THENPORT : k);
			place = GetPort(port);
			if ( abs(pos.x-place.x) > near_ || abs(pos.y-place.y) > NODEROW/2 )  continue;
			spot.what  = SPOT_PORT;
			spot.value = port;
			return spot;
		}
		if ( pos.x < g_npc.box[i].x || pos.x >= g_npc.box[i].x+NODEDX || pos.y < g_npc.box[i].y || pos.y >= g_npc.box[i].y+GetNodeDy(i) )  continue;
		spot.what  = SPOT_BOX;
		spot.value = i;
		return spot;
	}
	return spot;
}

BOOL NpcEditGetSpot(int what, int value, POINT* pPos)
{
	POINT	pos;
	int		i;

	if ( !g_bOpen )  return FALSE;
	if ( what == SPOT_BOX || what == SPOT_PORT )
	{
		pos = (what == SPOT_PORT) ? GetPort(value) : POINT(g_npc.box[value].x+NODEDX/2, g_npc.box[value].y+NODEHEAD+8);
		pos = ToTree(pos)+POINT(g_tree.left, g_tree.top);
	}
	else
	{
		for ( i=g_nbSpot-1 ; i>=0 && (g_spot[i].what != what || g_spot[i].value != value) ; i-- );
		if ( i < 0 )  return FALSE;
		pos = POINT((g_spot[i].rect.left+g_spot[i].rect.right)/2, (g_spot[i].rect.top+g_spot[i].rect.bottom)/2);
	}
	*pPos = ViewToHud(ToolsToView(pos));
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Drawing

static void Text(CPixmap* pPixmap, int x, int y, const char* pText, COLORREF ink)
{
	pPixmap->SetInk(256, ink);
	DrawText(pPixmap, POINT(x, y), (char*)pText, FONTLITTLE);
	pPixmap->SetInk(256);
}

static void TextFit(CPixmap* pPixmap, int x, int y, const char* pText, int width, COLORREF ink)
{
	char	text[NPCTEXT+1];

	strcpy(text, pText);
	pPixmap->SetInk(256, ink);
	SideDrawFit(pPixmap, POINT(x, y), text, width, FONTLITTLE);
	pPixmap->SetInk(256);
}

static void Label(CPixmap* pPixmap, int x, int y, int id)
{
	char	text[100];

	LoadString(id, text, sizeof(text));
	Text(pPixmap, x, y, text, INKLIGHT);
}

static void PushButton(CPixmap* pPixmap, int what, int value, RECT rect, const char* pText, BOOL bOn = TRUE)
{
	BOOL	bOver = bOn && IsOver(what, value);

	if ( bOn )  AddSpot(what, value, rect);
	pPixmap->FillPart(rect, !bOn ? RGB(84, 78, 64) : bOver ? RGB(255, 255, 255) : COLOREDGE);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, bOver ? RGB(120, 106, 78) : RGB(40, 36, 30));
	Text(pPixmap, (rect.left+rect.right-GetTextWidth((char*)pText, FONTLITTLE)+1)/2, (rect.top+rect.bottom-DIMLITTLEY)/2, pText, bOn ? INKLIGHT : RGB(110, 102, 84));
}

static void PushButtonId(CPixmap* pPixmap, int what, RECT rect, int id)
{
	char	text[100];

	LoadString(id, text, sizeof(text));
	PushButton(pPixmap, what, 0, rect, text);
}

// Where is this letter? Returns the line, and *pX. first: the first letter of each line.

static int GetLines(const char* pText, int width, char line[][100], int* pFirst, int max)
{
	const char*	p = pText;
	int			nb = 0;

	do
	{
		pFirst[nb] = p-pText;
		p = GetTextLine(p, line[nb++], width, FONTLITTLE);
	}
	while ( *p != 0 && nb < max );
	return nb;
}

#define MAXFIELDLINE	24

static void DrawField(CPixmap* pPixmap, int field, RECT rect, int hint)
{
	static char	line[MAXFIELDLINE][100];
	int		first[MAXFIELDLINE], max, i, nb, at = 0, top = 0, nbShown = (rect.bottom-rect.top-2)/DIMLITTLEY, x, width = rect.right-rect.left-8;
	char*	pText = GetField(field, &max);
	char	letter[100];
	BOOL	bNow = (field == g_field && g_pick == -1);

	AddSpot(SPOT_FIELD, field, rect);
	pPixmap->FillPart(rect, bNow ? RGB(255, 255, 255) : IsOver(SPOT_FIELD, field) ? COLOREDGE : RGB(110, 100, 80));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, bNow ? RGB(56, 50, 40) : RGB(28, 25, 20));
	if ( pText[0] == 0 && hint != 0 )
	{
		LoadString(hint, letter, sizeof(letter));
		Text(pPixmap, rect.left+3, rect.top+1, letter, RGB(130, 120, 98));
	}
	nb = GetLines(pText, width, line, first, MAXFIELDLINE);
	if ( bNow )
	{
		for ( at=nb-1 ; at>0 && first[at]>g_caret ; at-- );
		top = max(at-nbShown+1, 0);
	}
	for ( i=top ; i<nb && i<top+nbShown ; i++ )  Text(pPixmap, rect.left+3, rect.top+1+(i-top)*DIMLITTLEY, line[i], INKLIGHT);
	if ( !bNow )  return;
	strcpy(letter, line[at]);
	letter[min(g_caret-first[at], (int)strlen(letter))] = 0;
	x = rect.left+3+((letter[0] == 0) ? 0 : GetTextWidth(letter, FONTLITTLE));
	g_caretRect = RECT(x, rect.top+2+(at-top)*DIMLITTLEY, x+1, rect.top+(at-top+1)*DIMLITTLEY);
}

// The mouse is in a field: to this letter

static void PlaceCaret(int field, RECT rect, POINT pos)
{
	static char	line[MAXFIELDLINE][100];
	int		first[MAXFIELDLINE], max, nb, at, i, nbShown = (rect.bottom-rect.top-2)/DIMLITTLEY;
	char*	pText = GetField(field, &max);
	char	part[100];

	if ( field != g_field )
	{
		SetField(field);
		if ( (int)strlen(pText) > 0 )  nbShown = 1000;		// then its first lines are shown
	}
	nb = GetLines(pText, rect.right-rect.left-8, line, first, MAXFIELDLINE);
	for ( at=nb-1 ; at>0 && first[at]>g_caret ; at-- );
	at = min(max((pos.y-rect.top-2)/DIMLITTLEY+max(at-nbShown+1, 0), 0), nb-1);
	for ( i=0 ; line[at][i]!=0 ; i++ )
	{
		strcpy(part, line[at]);
		part[i+1] = 0;
		if ( rect.left+4+GetTextWidth(part, FONTLITTLE)-3 > pos.x )  break;
	}
	g_caret   = first[at]+i;
	g_bTyping = FALSE;
}

static void EmoteButton(CPixmap* pPixmap, int which, int emote, int right, int y)
{
	RECT	rect = RECT(right-EMOTEDIM, y, right, y+EMOTEDIM);
	int		channel, icon;

	AddSpot(SPOT_EMOTE, which, rect);
	pPixmap->FillPart(rect, (IsOver(SPOT_EMOTE, which) || g_pick == which) ? RGB(255, 255, 255) : COLOREDGE);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, IsOver(SPOT_EMOTE, which) ? RGB(120, 106, 78) : RGB(40, 36, 30));
	if ( emote == 0 )
	{
		pPixmap->FillPart(RECT(rect.left+6, (rect.top+rect.bottom)/2-1, rect.right-6, (rect.top+rect.bottom)/2+1), RGB(130, 120, 98));
		return;
	}
	icon = EmoteGetPicture(emote-1, &channel);
	pPixmap->PaintSmall(channel, icon, rect, (channel == CHBLUPI) ? g_paint : 0, 0);
}

// A line of the diagram, with its arrow. All of it is in the picture of the diagram.

static void Curve(CPixmap* pPixmap, POINT from, POINT to, COLORREF color, BOOL bArrow)
{
	double	zoom = GetTreeZoom(), far_ = max(min(abs(to.x-from.x)/2+abs(to.y-from.y)/4, 90), 26)*max(zoom, 0.55), t, u, x, y;
	int		i, nb = abs(to.x-from.x)+abs(to.y-from.y)+(int)(2*far_)+4, end = bArrow ? to.x-4 : to.x;

	for ( i=0 ; i<=nb ; i++ )
	{
		t = i/(double)nb;
		u = 1-t;
		x = u*u*u*from.x+3*u*u*t*(from.x+far_)+3*u*t*t*(end-far_)+t*t*t*end;
		y = u*u*u*from.y+3*u*u*t*from.y+3*u*t*t*to.y+t*t*t*to.y;
		pPixmap->FillPart(RECT((int)x-1, (int)y-1, (int)x+1, (int)y+1), color);
	}
	for ( i=0 ; i<6 && bArrow ; i++ )  pPixmap->FillPart(RECT(to.x-6+i, to.y-(5-i)-1, to.x-5+i, to.y+(5-i)), color);
}

// To a box that isn't further to the right: below the first box, and then to the other one from the left. Otherwise it would be
// behind both of them.

static void WayBack(CPixmap* pPixmap, POINT from, POINT to, int bottom, COLORREF color)
{
	double	zoom = GetTreeZoom();
	int		out = max((int)(13*zoom), 7), turn = max((int)(6*zoom), 3), i, k, lg, len, x, y;
	POINT	list[6] = { from, POINT(from.x+out, from.y), POINT(from.x+out, bottom), POINT(to.x-out-2, bottom), POINT(to.x-out-2, to.y), POINT(to.x-4, to.y) };
	POINT	way[5], a, b;
	double	t;

	for ( i=0 ; i<5 ; i++ )
	{
		a   = list[i+1]-list[i];
		len = abs(a.x)+abs(a.y);
		way[i] = POINT((a.x > 0)-(a.x < 0), (a.y > 0)-(a.y < 0));
		lg = min(turn, len/2);
		a  = (i == 0) ? list[i] : list[i]+POINT(way[i].x*lg, way[i].y*lg);
		b  = (i == 4) ? list[i+1] : list[i+1]-POINT(way[i].x*lg, way[i].y*lg);
		pPixmap->FillPart(RECT(min(a.x, b.x)-1, min(a.y, b.y)-1, max(a.x, b.x)+1, max(a.y, b.y)+1), color);
		if ( i == 0 )  continue;
		a = list[i]+POINT(way[i].x*lg, way[i].y*lg);
		b = list[i]-POINT(way[i-1].x*turn, way[i-1].y*turn);
		for ( k=0 ; k<=2*turn+2 ; k++ )			// around the corner
		{
			t = k/(double)(2*turn+2);
			x = (int)((1-t)*(1-t)*b.x+2*t*(1-t)*list[i].x+t*t*a.x);
			y = (int)((1-t)*(1-t)*b.y+2*t*(1-t)*list[i].y+t*t*a.y);
			pPixmap->FillPart(RECT(x-1, y-1, x+1, y+1), color);
		}
	}
	for ( i=0 ; i<6 ; i++ )  pPixmap->FillPart(RECT(to.x-6+i, to.y-(5-i)-1, to.x-5+i, to.y+(5-i)), color);
}

static COLORREF GetColor()
{
	return (g_paint & PAINT_ON) ? RGB(g_paint >> 16 & 0xFF, g_paint >> 8 & 0xFF, g_paint & 0xFF) : GetBlupiColor(0);
}

// A text, like his bubble in the game. It has its usual size here.

static void DrawNode(CPixmap* pPixmap, int box)
{
	const NpcBox*	pBox = &g_npc.box[box];
	const char*		p = pBox->text;
	char	text[200], line[100];
	int		i, y, channel, icon, dy = GetNodeDy(box), number = GetTextWidth((char*)"4 ", FONTLITTLE);
	BOOL	bOver = (IsOver(SPOT_BOX, box) && g_move == MOVE_NONE) || (g_move == MOVE_PORT && g_over.what == SPOT_BOX && g_over.value == box);
	RECT	rect = RECT(0, 0, NODEDX, dy);

	pPixmap->FillPart(rect, (box == g_chosen) ? RGB(255, 255, 255) : RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, (box == g_chosen || bOver) ? RGB(255, 255, 255) : GetColor());
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, GetColor());
	pPixmap->FillPart(RECT(rect.left, NODEHEAD, rect.right, rect.bottom), (box == g_chosen) ? PAPER : RGB(238, 234, 220));
	sprintf(text, "%d", box+1);
	if ( box == 0 )
	{
		LoadString(TX_NPCBEGIN, line, sizeof(line));
		sprintf(text, "%d  %s", box+1, line);
	}
	Text(pPixmap, 6, 3, text, INKDARK);
	if ( pBox->emote != 0 )
	{
		icon = EmoteGetPicture(pBox->emote-1, &channel);
		pPixmap->FillPart(RECT(NODEDX-22, 2, NODEDX-4, NODEHEAD+1), RGB(56, 50, 40));
		pPixmap->PaintSmall(channel, icon, RECT(NODEDX-21, 2, NODEDX-5, NODEHEAD+1), (channel == CHBLUPI) ? g_paint : 0, 0);
	}
	for ( i=0 ; i<NODELINES && *p!=0 ; i++ )
	{
		p = GetTextLine(p, line, NODEDX-14-((i == NODELINES-1) ? 8 : 0), FONTLITTLE);
		if ( i == NODELINES-1 && *p != 0 )  strcat(line, "...");
		Text(pPixmap, 7, NODEHEAD+3+i*DIMLITTLEY, line, INKDARK);
	}
	if ( pBox->text[0] == 0 )  Text(pPixmap, 7, NODEHEAD+3, "...", INKHINT);
	y = NODEHEAD+NODELINES*DIMLITTLEY+5;
	pPixmap->FillPart(RECT(4, y-1, NODEDX-4, y), RGB(204, 196, 172));
	if ( pBox->nbAnswer == 0 )
	{
		LoadString((pBox->next == NPC_END) ? TX_NPCEND : TX_NPCTHEN, text, sizeof(text));
		Text(pPixmap, NODEDX-12-GetTextWidth(text, FONTLITTLE), y+1, text, INKHINT);
		return;
	}
	for ( i=0 ; i<pBox->nbAnswer ; i++, y+=NODEROW )
	{
		sprintf(text, "%d", i+1);
		Text(pPixmap, 7, y+1, text, INKHINT);
		TextFit(pPixmap, 7+number, y+1, (pBox->answer[i].text[0] == 0) ? "..." : pBox->answer[i].text, NODEDX-20-number, INKDARK);
	}
}

static void DrawTree(CPixmap* pPixmap)
{
	POINT	dim = POINT(g_tree.right-g_tree.left, g_tree.bottom-g_tree.top), from, to, pos;
	int		i, k, port, next, size;
	BOOL	bOver;

	pPixmap->FillPart(g_tree, RGB(92, 84, 68));
	if ( !pPixmap->LayerBegin(POINT(dim.x-2, dim.y-2)) )  return;
	pPixmap->FillPart(RECT(0, 0, dim.x, dim.y), RGB(30, 27, 22));
	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		for ( k=0 ; k<max(g_npc.box[i].nbAnswer, 1) ; k++ )
		{
			port = i*8+((g_npc.box[i].nbAnswer == 0) ? THENPORT : k);
			next = *GetNext(port);
			if ( next == NPC_END || (g_move == MOVE_PORT && g_moveValue == port) )  continue;
			bOver = IsOver(SPOT_PORT, port) || (g_over.what == SPOT_BOX && g_over.value == i);
			from  = ToTree(GetPort(port));
			to    = ToTree(GetEntry(next));
			if ( to.x > from.x )  Curve(pPixmap, from, to, bOver ? RGB(255, 255, 255) : COLORLINE, TRUE);
			else  WayBack(pPixmap, from, to, ToTree(POINT(0, g_npc.box[i].y+GetNodeDy(i)+NODEGAPY/2)).y, bOver ? RGB(255, 255, 255) : COLORLINE);
		}
	}
	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		pos = ToTree(POINT(g_npc.box[i].x, g_npc.box[i].y));
		if ( pos.x > dim.x || pos.y > dim.y || pos.x+NODEDX*GetTreeZoom() < 0 || pos.y+GetNodeDy(i)*GetTreeZoom() < 0 )  continue;
		if ( !pPixmap->LayerBegin(POINT(NODEDX, GetNodeDy(i))) )  continue;
		DrawNode(pPixmap, i);
		pPixmap->LayerEnd(pos, GetTreeZoom(), 256);
	}
	for ( i=0 ; i<g_npc.nbBox ; i++ )
	{
		for ( k=0 ; k<max(g_npc.box[i].nbAnswer, 1) ; k++ )
		{
			port  = i*8+((g_npc.box[i].nbAnswer == 0) ? THENPORT : k);
			from  = ToTree(GetPort(port));
			bOver = IsOver(SPOT_PORT, port) || (g_move == MOVE_PORT && g_moveValue == port);
			size  = bOver ? 5 : (GetTreeZoom() < 0.7) ? 3 : 4;
			pPixmap->FillPart(RECT(from.x-size, from.y-size+1, from.x+size, from.y+size-1), RGB(12, 10, 8));
			pPixmap->FillPart(RECT(from.x-size+1, from.y-size, from.x+size-1, from.y+size), RGB(12, 10, 8));
			size --;
			pPixmap->FillPart(RECT(from.x-size, from.y-size, from.x+size, from.y+size), bOver ? RGB(255, 255, 255) : COLOREDGE);
			if ( *GetNext(port) == NPC_END && !bOver )  pPixmap->FillPart(RECT(from.x-size+1, from.y-size+1, from.x+size-1, from.y+size-1), RGB(60, 52, 36));
		}
	}
	if ( g_move == MOVE_PORT )
	{
		to = (g_over.what == SPOT_BOX) ? ToTree(GetEntry(g_over.value)) : POINT(g_mouse.x-g_tree.left-1, g_mouse.y-g_tree.top-1);
		Curve(pPixmap, ToTree(GetPort(g_moveValue)), to, RGB(255, 255, 255), TRUE);
	}
	pPixmap->LayerEnd(POINT(g_tree.left+1, g_tree.top+1), 1, 256);
}

// All emotes, to choose one

static void DrawTiles(CPixmap* pPixmap)
{
	int		nb = EmoteGetNb()+1, i, channel, icon, over = -1, y = 0, now;
	RECT	rect, tile;
	char	text[100];

	for ( i=g_nbSpot-1 ; i>=0 && (g_spot[i].what != SPOT_EMOTE || g_spot[i].value != g_pick) ; i-- );
	if ( i >= 0 )  y = g_spot[i].rect.top;
	rect.right  = g_side.left-4;
	rect.left   = rect.right-TILESROW*TILEDIM-2*NPCEDGE;
	rect.bottom = min(y+((nb+TILESROW-1)/TILESROW)*TILEDIM+2*NPCEDGE+DIMLITTLEY+2, g_window.bottom-4);
	rect.top    = rect.bottom-((nb+TILESROW-1)/TILESROW)*TILEDIM-2*NPCEDGE-DIMLITTLEY-2;
	AddSpot(SPOT_TILES, 0, rect);
	pPixmap->FillPart(rect, RGB(12, 10, 8));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, COLOREDGE);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, RGB(44, 40, 36));
	now = (g_pick == EMOTE_COME) ? g_npc.come : (g_pick == EMOTE_GO) ? g_npc.go : g_npc.box[g_chosen].emote;
	for ( i=0 ; i<nb ; i++ )
	{
		tile.left   = rect.left+NPCEDGE-2+i%TILESROW*TILEDIM;
		tile.top    = rect.top+NPCEDGE-2+i/TILESROW*TILEDIM;
		tile.right  = tile.left+TILEDIM-2;
		tile.bottom = tile.top+TILEDIM-2;
		AddSpot(SPOT_TILE, i, tile);
		if ( IsOver(SPOT_TILE, i) )  over = i;
		pPixmap->FillPart(tile, IsOver(SPOT_TILE, i) ? RGB(255, 255, 255) : (i == now) ? COLOREDGE : RGB(92, 84, 68));
		InflateRect(&tile, -1, -1);
		pPixmap->FillPart(tile, (i == now) ? RGB(110, 80, 30) : RGB(28, 25, 20));
		if ( i == 0 )
		{
			pPixmap->FillPart(RECT(tile.left+11, (tile.top+tile.bottom)/2-1, tile.right-11, (tile.top+tile.bottom)/2+1), RGB(150, 140, 116));
			continue;
		}
		icon = EmoteGetPicture(i-1, &channel);
		if ( over == i )  icon = EmoteGetIcon(i-1, g_next.tick, FALSE, &channel);
		InflateRect(&tile, -1, -1);
		pPixmap->PaintSmall(channel, icon, tile, (channel == CHBLUPI) ? g_paint : 0, 0);
	}
	LoadString((over > 0) ? EmoteGetName(over-1) : TX_NPCNOTHING, text, sizeof(text));
	if ( over == -1 )  LoadString((now > 0) ? EmoteGetName(now-1) : TX_NPCNOTHING, text, sizeof(text));
	BoxDrawMiddle(pPixmap, (rect.left+rect.right)/2, rect.bottom-NPCEDGE-DIMLITTLEY+3, text, FONTLITTLE);
}

// Everything at the right

static void DrawSide(CPixmap* pPixmap)
{
	NpcBox*	pBox = &g_npc.box[g_chosen];
	int		x = g_side.left, right = g_side.right, y = g_side.top, i, icon = 0, channel = CHBLUPI;
	RECT	rect = RECT(x, y, x+PICTUREDIM, y+PICTUREDIM);
	char	text[100], res[100];

	AddSpot(SPOT_PICTURE, 0, rect);
	pPixmap->FillPart(rect, IsOver(SPOT_PICTURE) ? RGB(255, 255, 255) : RGB(92, 84, 68));
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, RGB(28, 25, 20));
	if ( g_show != 0 )  icon = EmoteGetIcon(g_show-1, g_showStep, FALSE, &channel);
	InflateRect(&rect, -2, -2);
	pPixmap->PaintSmall(channel, icon, rect, (channel == CHBLUPI) ? g_paint : 0, 0);

	Label(pPixmap, x+PICTUREDIM+7, y, TX_NPCNAME);
	DrawField(pPixmap, FIELD_NAME, RECT(x+PICTUREDIM+6, y+12, right, y+12+FIELDDY), TX_NPCNONAME);
	Label(pPixmap, x+PICTUREDIM+7, y+32, TX_NPCSIZE);
	PushButton(pPixmap, SPOT_LESS, 0, RECT(right-74, y+31, right-74+STEPDIM, y+31+STEPDIM), "-");
	PushButton(pPixmap, SPOT_MORE, 0, RECT(right-STEPDIM, y+31, right, y+31+STEPDIM), "+");
	sprintf(text, "%d %%", g_npc.size);
	Text(pPixmap, right-37-GetTextWidth(text, FONTLITTLE)/2, y+32, text, INKLIGHT);
	y += PICTUREDIM+5;
	Label(pPixmap, x+1, y+5, TX_NPCCOME);
	EmoteButton(pPixmap, EMOTE_COME, g_npc.come, right, y);
	y += EMOTEDIM+3;
	Label(pPixmap, x+1, y+5, TX_NPCGO);
	EmoteButton(pPixmap, EMOTE_GO, g_npc.go, right, y);
	y += EMOTEDIM+5;

	pPixmap->FillPart(RECT(x, y, right, y+1), RGB(110, 100, 80));
	y += 4;
	LoadString(TX_NPCBOX, res, sizeof(res));
	sprintf(text, res, g_chosen+1);
	DrawText(pPixmap, POINT(x, y), text, FONTGOLD);
	if ( g_chosen != 0 )
	{
		rect = RECT(right-STEPDIM, y+1, right, y+1+STEPDIM);
		AddSpot(SPOT_DELBOX, 0, rect);
		pPixmap->FillPart(rect, IsOver(SPOT_DELBOX) ? RGB(230, 60, 40) : RGB(120, 56, 46));
		pPixmap->DrawCross(rect);
	}
	y += 19;
	DrawField(pPixmap, FIELD_TEXT, RECT(x, y, right, y+TEXTLINES*DIMLITTLEY+4), TX_NPCEMPTY);
	y += TEXTLINES*DIMLITTLEY+7;
	Label(pPixmap, x+1, y+5, TX_NPCWITH);
	EmoteButton(pPixmap, EMOTE_BOX, pBox->emote, right, y);
	y += EMOTEDIM+5;
	Label(pPixmap, x+1, y+2, TX_NPCANSWERS);
	LoadString(TX_NPCADDANSWER, text, sizeof(text));
	PushButton(pPixmap, SPOT_ADDANSWER, 0, RECT(right-62, y, right, y+STEPDIM), text, pBox->nbAnswer < MAXNPCANSWER);
	y += STEPDIM+3;
	if ( pBox->nbAnswer == 0 )
	{
		LoadString(TX_NPCNOANSWER, text, sizeof(text));
		pPixmap->SetInk(256, INKHINT);
		SideDrawLines(pPixmap, RECT(x+1, y+1, right, y+40), text, FONTLITTLE, 3);
		pPixmap->SetInk(256);
	}
	for ( i=0 ; i<pBox->nbAnswer ; i++, y+=ANSWERDY+2 )
	{
		sprintf(text, "%d", i+1);
		Text(pPixmap, x+1, y+2, text, INKLIGHT);
		DrawField(pPixmap, FIELD_ANSWER+i, RECT(x+11, y, right-STEPDIM-3, y+ANSWERDY), 0);
		rect = RECT(right-STEPDIM, y+1, right, y+1+STEPDIM);
		AddSpot(SPOT_DELANSWER, i, rect);
		pPixmap->FillPart(rect, IsOver(SPOT_DELANSWER, i) ? RGB(230, 60, 40) : RGB(120, 56, 46));
		pPixmap->DrawCross(rect);
	}
}

static void DrawCaret(CPixmap* pPixmap)
{
	if ( (GetTickCount()/400)%2 == 0 && !IsRectEmpty(&g_caretRect) )  pPixmap->FillPart(g_caretRect, RGB(255, 255, 255));
}

static BOOL IsDrawn()
{
	g_next.npc       = g_npc;
	g_next.chosen    = g_chosen;
	g_next.field     = g_field;
	g_next.caret     = g_caret;
	g_next.zoom      = g_zoom;
	g_next.pick      = g_pick;
	g_next.move      = g_move;
	g_next.moveValue = g_moveValue;
	g_next.overWhat  = g_over.what;
	g_next.overValue = g_over.value;
	g_next.note      = g_note;
	g_next.show      = g_show;
	g_next.showStep  = g_showStep;
	g_next.now       = g_now;
	g_next.nbStep    = g_nbStep;
	g_next.tick      = (g_pick != -1 && g_over.what == SPOT_TILE) ? (GetTickCount()/50)%200 : 0;	// only this one moves
	g_next.view      = g_view;
	g_next.mouse     = (g_move == MOVE_PORT) ? g_mouse : POINT(0, 0);
	g_next.window    = g_window;
	g_next.paint     = g_paint;
	if ( g_bDrawn && memcmp(&g_next, &g_drawn, sizeof(Drawn)) == 0 )  return TRUE;
	g_drawn = g_next;
	return FALSE;
}

void CEvent::NpcEditDraw()
{
	POINT	dim = IsHud() ? GetToolsDim() : POINT(LXIMAGE, LYIMAGE);
	RECT	old = g_window, rect;
	char	text[200];
	int		x, y, width, sound, total;
	BOOL	bEndless;

	if ( !g_bOpen )  return;
	if ( g_change != 0 && GetTickCount()-g_change > APPLYTIME )
	{
		NpcEditApply();
		if ( !g_bOpen )  return;
	}
	if ( g_show != 0 )			// what it looks and sounds like
	{
		total = EmoteGetSteps(g_show-1, &bEndless);
		for ( x=(int)(GetTickCount()-g_showTime)/50 ; g_showStep<x && g_showStep<total ; )
		{
			sound = EmoteGetCue(g_show-1, ++g_showStep);
			if ( sound == 0 )  continue;
			m_pSound->PlayImage(sound, POINT(LXIMAGE/2, LYIMAGE/2), -1);
			g_showSound = EmoteIsLong(sound) ? sound : -1;
		}
		if ( g_showStep >= total )  NpcEditShow(0);
	}

	dim.y = min((int)dim.y, (int)(TourGetRoom(g_viewDim.y, FALSE)/GetToolsZoom()));
	width = min((int)dim.x-8, NPCMAXDX);
	y     = min((int)dim.y-8, NPCMAXDY);
	g_window = RECT((dim.x-width)/2, (dim.y-y)/2, (dim.x-width)/2+width, (dim.y-y)/2+y);
	g_side   = RECT(g_window.right-NPCEDGE-SIDEWIDTH, g_window.top+NPCEDGE, g_window.right-NPCEDGE, g_window.bottom-NPCEDGE);
	g_tree   = RECT(g_window.left+NPCEDGE, g_window.top+NPCEDGE+HEADDY, g_side.left-NPCEDGE, g_window.bottom-NPCEDGE-FOOTDY);
	if ( !EqualRect(&old, &g_window) )
	{
		if ( IsRectEmpty(&old) )  FitView();
		else  ShowBox(g_chosen);
	}

	if ( g_note != 0 && GetTickCount()-g_noteTime > 4000 )  g_note = 0;
	m_pPixmap->ToolsBegin();
	m_pPixmap->HudCut(g_window);
	if ( IsDrawn() )
	{
		m_pPixmap->KeepShow();
		DrawCaret(m_pPixmap);
		m_pPixmap->ToolsEnd();
		return;
	}
	g_bDrawn = m_pPixmap->KeepBegin(g_window);
	SetRectEmpty(&g_caretRect);
	g_nbSpot = 0;
	AddSpot(SPOT_WINDOW, 0, g_window);
	AddSpot(SPOT_TREE, 0, g_tree);
	m_pPixmap->DrawPanel(g_window, COLOREDGE, 250);
	LoadString(TX_NPCEDIT, text, sizeof(text));
	DrawText(m_pPixmap, POINT(g_tree.left+2, g_window.top+NPCEDGE-1), text, FONTGOLD);
	PushButton(m_pPixmap, SPOT_REDO, 0, RECT(g_tree.right-20, g_tree.top-17, g_tree.right, g_tree.top-3), ">", g_now < g_nbStep-1);
	PushButton(m_pPixmap, SPOT_UNDO, 0, RECT(g_tree.right-43, g_tree.top-17, g_tree.right-23, g_tree.top-3), "<", g_now > 0);
	PushButtonId(m_pPixmap, SPOT_ARRANGE, RECT(g_tree.right-103, g_tree.top-17, g_tree.right-46, g_tree.top-3), TX_NPCARRANGE);
	PushButtonId(m_pPixmap, SPOT_NEWBOX, RECT(g_tree.right-153, g_tree.top-17, g_tree.right-106, g_tree.top-3), TX_NPCNEWBOX);
	DrawTree(m_pPixmap);
	DrawSide(m_pPixmap);

	y    = g_window.bottom-NPCEDGE-18;
	rect = RECT(g_side.right-70, y, g_side.right, y+18);
	PushButtonId(m_pPixmap, SPOT_DONE, rect, TX_NPCDONE);
	PushButtonId(m_pPixmap, SPOT_CANCEL, RECT(rect.left-64, y, rect.left-6, y+18), TX_NPCCANCEL);

	x = (g_note != 0) ? g_note : (g_over.what == SPOT_PORT || g_move == MOVE_PORT) ? TX_NPCHINTPORT : (g_over.what == SPOT_BOX && g_over.value == 0) ? TX_NPCHINTFIRST : (g_over.what == SPOT_BOX) ? TX_NPCHINTBOX : TX_NPCHINT;
	LoadString(x, text, sizeof(text));
	m_pPixmap->SetInk(256, (g_note != 0) ? RGB(255, 210, 60) : INKHINT);
	SideDrawLines(m_pPixmap, RECT(g_tree.left+1, g_tree.bottom+3, g_tree.right, g_window.bottom), text, FONTLITTLE, 2);
	m_pPixmap->SetInk(256);
	if ( g_pick != -1 )  DrawTiles(m_pPixmap);
	if ( g_bDrawn )
	{
		m_pPixmap->KeepEnd();
		m_pPixmap->KeepShow();
	}
	DrawCaret(m_pPixmap);
	m_pPixmap->ToolsEnd();
}

/////////////////////////////////////////////////////////////////////////////
// The mouse

void CEvent::NpcEditShow(int emote)
{
	if ( g_showSound != -1 )  m_pSound->StopSound(g_showSound);
	g_show      = emote;
	g_showTime  = GetTickCount();
	g_showStep  = -1;
	g_showSound = -1;
}

static void TreePress(const Spot& spot, BOOL bRight)
{
	if ( bRight )
	{
		if ( spot.what == SPOT_PORT && *GetNext(spot.value) != NPC_END )
		{
			*GetNext(spot.value) = NPC_END;
			Changed();
		}
		if ( spot.what == SPOT_BOX )  DeleteBox(spot.value);
		return;
	}
	g_move      = (spot.what == SPOT_PORT) ? MOVE_PORT : (spot.what == SPOT_BOX) ? MOVE_BOX : MOVE_VIEW;
	g_moveValue = spot.value;
	g_bMoved    = FALSE;
	g_moveFrom  = g_moveLast = g_mouse;
	if ( spot.what == SPOT_PORT )                                g_chosen = spot.value/8;
	if ( spot.what == SPOT_BOX || spot.what == SPOT_PORT )       SelectBox((spot.what == SPOT_BOX) ? spot.value : spot.value/8);
}

static void TreeDrop()
{
	POINT	pos = FromTools(g_mouse);
	int		box, move = g_move;

	g_move = MOVE_NONE;
	if ( !g_bMoved )  return;
	if ( move == MOVE_BOX )  Changed();
	if ( move != MOVE_PORT )  return;
	if ( g_over.what == SPOT_BOX )  box = g_over.value;
	else if ( g_over.what == SPOT_PORT )  box = g_over.value/8;
	else if ( g_over.what != SPOT_TREE )  return;
	else  box = NewBox(pos.x, pos.y-NODEHEAD/2);
	if ( box == -1 || (g_over.what == SPOT_PORT && g_over.value == g_moveValue) )  return;
	*GetNext(g_moveValue) = box;
	if ( g_over.what == SPOT_TREE )
	{
		SelectBox(box);
		ShowBox(box);
	}
	Changed();
}

void CEvent::NpcEditPress(int what, int value, RECT rect)
{
	int		size;

	if ( what == SPOT_FIELD )
	{
		PlaceCaret(value, rect, g_mouse);
		return;
	}
	if ( what == SPOT_WINDOW || what == SPOT_NONE || what == SPOT_TILES )  return;
	BuildClick();
	switch ( what )
	{
		case SPOT_LESS:
		case SPOT_MORE:
			size = (what == SPOT_MORE) ? (g_npc.size/NPCSIZESTEP+1)*NPCSIZESTEP : (g_npc.size-1)/NPCSIZESTEP*NPCSIZESTEP;
			g_npc.size = min(max(size, NPCSIZEMIN), NPCSIZEMAX);
			Changed();
			break;
		case SPOT_EMOTE:
			g_pick = (g_pick == value) ? -1 : value;
			break;
		case SPOT_TILE:
			if ( g_pick == EMOTE_COME )     g_npc.come = value;
			else if ( g_pick == EMOTE_GO )  g_npc.go = value;
			else                            g_npc.box[g_chosen].emote = value;
			g_pick = -1;
			NpcEditShow(value);
			Changed();
			break;
		case SPOT_ADDANSWER:
			AddAnswer();
			break;
		case SPOT_DELANSWER:
			DeleteAnswer(value);
			break;
		case SPOT_NEWBOX:
			AddBox();
			break;
		case SPOT_ARRANGE:
			Arrange();
			FitView();
			Changed();
			break;
		case SPOT_UNDO:
			NpcEditStepTo(g_now-1);
			break;
		case SPOT_REDO:
			NpcEditStepTo(g_now+1);
			break;
		case SPOT_DELBOX:
			DeleteBox(g_chosen);
			break;
		case SPOT_PICTURE:
			NpcEditShow((g_npc.box[g_chosen].emote != 0) ? g_npc.box[g_chosen].emote : g_npc.come);
			break;
		case SPOT_DONE:
			NpcEditClose(TRUE);
			break;
		case SPOT_CANCEL:
			NpcEditClose(FALSE);
			break;
	}
}

// Returns TRUE as long as it is open: nothing else gets the mouse.

BOOL CEvent::NpcEditMouse(UINT message, POINT pos, int fwKeys)
{
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN);
	double	zoom = GetTreeZoom();
	POINT	way;
	Spot	spot;

	if ( !g_bOpen || m_phase != WM_PHASE_BUILD )  return FALSE;
	g_build.mouse = pos;
	g_mouse = ViewToTools(pos);
	g_over  = GetSpot(g_mouse);
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	m_pDecor->SetCelHiliFromScreenPos(POINT(-1, -1));
	BuildNoButton();

	if ( g_move != MOVE_NONE )
	{
		if ( abs(g_mouse.x-g_moveFrom.x) >= CLICKMOVE || abs(g_mouse.y-g_moveFrom.y) >= CLICKMOVE )  g_bMoved = TRUE;
		way = g_mouse-g_moveLast;
		if ( g_bMoved && g_move == MOVE_VIEW )
		{
			way = POINT((int)(way.x/zoom), (int)(way.y/zoom));
			g_view = g_view-way;
			g_moveLast = g_moveLast+POINT((int)(way.x*zoom), (int)(way.y*zoom));
		}
		if ( g_bMoved && g_move == MOVE_BOX )
		{
			way = POINT((int)(way.x/zoom), (int)(way.y/zoom));
			PlaceBox(g_moveValue, g_npc.box[g_moveValue].x+way.x, g_npc.box[g_moveValue].y+way.y);
			g_moveLast = g_moveLast+POINT((int)(way.x*zoom), (int)(way.y*zoom));
		}
		if ( bDown || message == WM_LBUTTONUP || message == WM_MBUTTONUP || (message == WM_MOUSEMOVE && !(fwKeys & (MK_LBUTTON|MK_MBUTTON))) )  TreeDrop();
		return TRUE;
	}
	if ( message == WM_LBUTTONUP || message == WM_RBUTTONUP )  BuildIgnore(FALSE);		// that was for the click which opened it
	if ( !bDown )  return TRUE;
	g_bTyping = FALSE;
	g_note    = 0;
	spot      = g_over;
	if ( g_pick != -1 && spot.what != SPOT_TILE && spot.what != SPOT_TILES && spot.what != SPOT_EMOTE )
	{
		g_pick = -1;
		return TRUE;
	}
	if ( message == WM_MBUTTONDOWN )
	{
		spot.what = SPOT_TREE;
		if ( PtInRect(&g_tree, g_mouse) )  TreePress(spot, FALSE);
		return TRUE;
	}
	if ( spot.what == SPOT_TREE || spot.what == SPOT_BOX || spot.what == SPOT_PORT )  TreePress(spot, message == WM_RBUTTONDOWN);
	else if ( message == WM_LBUTTONDOWN )  NpcEditPress(spot.what, spot.value, spot.rect);
	if ( !g_bOpen )  BuildIgnore();		// it isn't for the level when the button comes up
	return TRUE;
}

BOOL CEvent::NpcEditWheel(int turn)
{
	POINT	pos;
	int		way, zoom;

	if ( !g_bOpen || m_phase != WM_PHASE_BUILD )  return FALSE;
	g_wheelRest += turn;
	while ( abs(g_wheelRest) >= WHEEL_DELTA )
	{
		way = (g_wheelRest > 0) ? 1 : -1;
		g_wheelRest -= way*WHEEL_DELTA;
		if ( g_pick != -1 || !PtInRect(&g_tree, g_mouse) )  continue;
		zoom = min(max(g_zoom+way, 0), NBTREEZOOM-1);
		pos  = FromTools(g_mouse);			// it stays below the mouse
		g_zoom   = zoom;
		g_view   = g_view+pos-FromTools(g_mouse);
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The keys

void CEvent::NpcEditPaste()
{
	HANDLE	hData;
	char*	pData;
	int		i;

	if ( !OpenClipboard(m_hWnd) )  return;
	hData = GetClipboardData(CF_TEXT);
	pData = (hData == NULL) ? NULL : (char*)GlobalLock(hData);
	if ( pData != NULL )
	{
		for ( i=0 ; pData[i]!=0 && i<1000 ; i++ )
		{
			if ( (BYTE)pData[i] >= ' ' && pData[i] != 0x7F )  PutLetter(pData[i]);
			else if ( pData[i] == '\n' )                      PutLetter(' ');
		}
		GlobalUnlock(hData);
		Changed();
	}
	CloseClipboard();
}

BOOL CEvent::NpcEditKey(WPARAM key, LPARAM lParam)
{
	BOOL	bCtrl = (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0);
	int		max, lg;
	char*	pText;

	if ( !g_bOpen || m_phase != WM_PHASE_BUILD )  return FALSE;
	if ( key == VK_F9 || (key == VK_RETURN && GetKeyState(VK_MENU) < 0) )  return FALSE;		// the view, and the full screen
	pText = GetField(g_field, &max);
	lg    = strlen(pText);
	if ( g_pick != -1 )
	{
		if ( key == VK_ESCAPE )  g_pick = -1;
		return TRUE;
	}
	if ( bCtrl )
	{
		if ( key == 'Z' )       NpcEditStepTo(g_now-1);
		else if ( key == 'Y' )  NpcEditStepTo(g_now+1);
		else if ( key == 'V' )  NpcEditPaste();
		return TRUE;
	}
	switch ( key )
	{
		case VK_ESCAPE:
			NpcEditClose(TRUE);
			BuildClick();
			break;
		case VK_TAB:
		case VK_RETURN:
			SetField((g_field+((GetKeyState(VK_SHIFT) < 0) ? GetNbField()-1 : 1))%GetNbField());
			break;
		case VK_LEFT:
			g_caret = max(g_caret-1, 0);
			g_bTyping = FALSE;
			break;
		case VK_RIGHT:
			g_caret = min(g_caret+1, lg);
			g_bTyping = FALSE;
			break;
		case VK_HOME:
			g_caret = 0;
			break;
		case VK_END:
			g_caret = lg;
			break;
		case VK_BACK:
			if ( g_caret == 0 )  break;
			memmove(pText+g_caret-1, pText+g_caret, lg-g_caret+1);
			g_caret --;
			Changed(TRUE);
			break;
		case VK_DELETE:
			if ( g_caret == lg )  break;
			memmove(pText+g_caret, pText+g_caret+1, lg-g_caret);
			Changed(TRUE);
			break;
	}
	return TRUE;
}

BOOL CEvent::NpcEditChar(WPARAM letter)
{
	if ( !g_bOpen || m_phase != WM_PHASE_BUILD )  return FALSE;
	if ( letter < ' ' || letter > 0xFF || letter == 0x7F || g_pick != -1 )  return TRUE;
	if ( PutLetter((char)letter) )  Changed(TRUE);
	return TRUE;
}
