// Notice.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "colors.h"
#include "coop.h"
#include "def.h"
#include "misc.h"
#include "notice.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// They have the real time, not that of the level: so they also go away during a pause.

static double GetClock()		// ms
{
	static LARGE_INTEGER	frequency = { 0 };
	LARGE_INTEGER			counter;

	if (frequency.QuadPart == 0) QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&counter);
	return counter.QuadPart * 1000.0 / frequency.QuadPart;
}

// From 0 to 1 during the time dim, fast at first.

static double GetPart(double time, double dim)
{
	double	part = 1 - max(0.0, min(1.0, time / dim));

	return 1 - part * part;
}

// How much is still to be seen of something that ends in this time: 0..256.

static int GetFade(double time, double dim)
{
	return (int)(256 * max(0.0, min(1.0, time / dim)));
}

/////////////////////////////////////////////////////////////////////////////
// Chests and keys

// The newest line is at the bottom and moves the older ones up. So the oldest one is always at the top,
// and nothing has to move when it goes away.

#define MAXCHEST	5			// lines
#define CHESTTIME	4500		// ms
#define CHESTFADE	800			// the last part of it
#define CHESTMOVE	200
#define CHESTX		630			// right end and top of the newest line, above the counters
#define CHESTY		398

typedef struct
{
	char	name[COOP_NAME + 1];
	int		what;				// a NOTICE
	double	time;
}
Chest;

static Chest	g_chest[MAXCHEST + 1];	// the newest first. The last one is on its way out
static int		g_nbChest = 0;
static int		g_step[MAXCOOP][NOTICE_MAX];	// when each player has taken the last one

void NoticeTake(int player, int what, int step)
{
	if (player < 0 || player >= MAXCOOP || what < 0 || what >= NOTICE_MAX) return;
	if (g_step[player][what] == step) return;	// a cheat takes all at once
	g_step[player][what] = step;

	memmove(&g_chest[1], &g_chest[0], MAXCHEST * sizeof(Chest));
	g_nbChest = min(g_nbChest + 1, MAXCHEST + 1);
	strcpy(g_chest[0].name, CoopGetName(player));
	g_chest[0].what = what;
	g_chest[0].time = GetClock();
}

// The text is divided at the name, which has another color.

static int DrawChest(CPixmap* pPixmap, POINT pos, Chest* pChest, int part)
{
	static const int	texts[NOTICE_MAX] = { TX_COOPCHEST, TX_COOPKEYRED, TX_COOPKEYGREEN, TX_COOPKEYBLUE, TX_COOPKEYPURPLE, TX_COOPKEYPINK, TX_COOPKEYWHITE };
	char*	pName = pChest->name;
	char	res[100];
	char*	pRest;
	int		width;

	LoadString(texts[pChest->what], res, 100);
	pRest = strstr(res, "%s");
	if (pRest == NULL) return 0;
	*pRest = 0;
	pRest += 2;

	width = GetTextWidth(res) + GetTextWidth(pName) + GetTextWidth(pRest);
	if (pPixmap == NULL) return width;
	pos.x -= width;
	pPixmap->SetInk(part);
	DrawText(pPixmap, pos, res, FONTWHITE);
	pos.x += GetTextWidth(res);
	DrawText(pPixmap, pos, pName, FONTGOLD);
	pos.x += GetTextWidth(pName);
	DrawText(pPixmap, pos, pRest, FONTWHITE);
	pPixmap->SetInk(256);
	return width;
}

void NoticeDraw(CPixmap* pPixmap)
{
	double	now = GetClock(), up = 0, move;
	POINT	pos;
	int		i, part;

	while (g_nbChest > 0 && now - g_chest[g_nbChest - 1].time >= CHESTTIME) g_nbChest--;

	for (i = 0; i < g_nbChest; i++)
	{
		move = GetPart(now - g_chest[i].time, CHESTMOVE);
		part = min(GetFade(CHESTTIME - (now - g_chest[i].time), CHESTFADE), (int)(256 * move));
		if (i == MAXCHEST) part = min(part, 256 - (int)(256 * GetPart(now - g_chest[0].time, CHESTMOVE)));

		pos = HudPos(CHESTX, CHESTY);
		pos.y += (int)floor(DIMTEXTY * (1 - move) - up + 0.5);
		up += DIMTEXTY * move;
		if (part > 0) DrawChest(pPixmap, pos, &g_chest[i], part);
	}
}

RECT NoticeGetRect()
{
	RECT	rect = { 0, 0, 0, 0 };
	POINT	pos = HudPos(CHESTX, CHESTY);
	int		i, width = 0;

	if (g_nbChest == 0) return rect;
	for (i = 0; i < g_nbChest; i++) width = max(width, DrawChest(NULL, pos, &g_chest[i], 0));
	SetRect(&rect, pos.x - width, pos.y - (min(g_nbChest, MAXCHEST) - 1) * DIMTEXTY, pos.x, pos.y + DIMTEXTY);
	return rect;
}

/////////////////////////////////////////////////////////////////////////////
// Bubbles

#define MAXBUBBLE		8		// lines
#define BUBBLEWIDTH		144		// longest line
#define BUBBLEX			6		// from the edge to the text
#define BUBBLEY			3
#define BUBBLETIME		3500	// ms, and some more for each letter
#define BUBBLELETTER	50
#define BUBBLEFADE		500
#define BUBBLEBEGIN		120
#define BUBBLEMOVE		50

typedef struct
{
	char	line[MAXBUBBLE][100];
	int		nb;					// 0: nothing
	POINT	dim;
	double	time;
	double	life;
	double	shift;				// see NoticeMoveBubble
	double	last;				// 0: not yet drawn
}
Bubble;

static Bubble	g_bubble[MAXCOOP];

void NoticeSay(int player, const char* pText)
{
	Bubble*	pBubble;

	if (player < 0 || player >= MAXCOOP) return;
	pBubble = &g_bubble[player];
	pBubble->nb = 0;
	pBubble->dim = POINT(0, 0);
	pBubble->time = GetClock();
	pBubble->life = BUBBLETIME + strlen(pText) * BUBBLELETTER;
	pBubble->last = 0;
	while (*pText == ' ') pText++;
	while (*pText != 0 && pBubble->nb < MAXBUBBLE)
	{
		pText = GetTextLine(pText, pBubble->line[pBubble->nb], BUBBLEWIDTH, FONTLITTLE);
		pBubble->dim.x = max(pBubble->dim.x, GetTextWidth(pBubble->line[pBubble->nb], FONTLITTLE));
		pBubble->nb++;
	}
	pBubble->dim.x += 2 * BUBBLEX;
	pBubble->dim.y = pBubble->nb * DIMLITTLEY + 2 * BUBBLEY;
}

BOOL NoticeGetBubble(int player, POINT* pDim)
{
	Bubble*	pBubble = &g_bubble[player];

	if (pBubble->nb != 0 && GetClock() - pBubble->time >= pBubble->life) pBubble->nb = 0;
	*pDim = pBubble->dim;
	return pBubble->nb != 0;
}

// A bubble that has to leave its place for another one does not jump.

int NoticeMoveBubble(int player, int shift)
{
	Bubble*	pBubble = &g_bubble[player];
	double	now = GetClock();

	if (pBubble->last == 0) pBubble->shift = shift;
	else pBubble->shift = shift + (pBubble->shift - shift) * exp((pBubble->last - now) / BUBBLEMOVE);
	pBubble->last = now;
	return (int)floor(pBubble->shift + 0.5);
}

void NoticeDrawBubble(CPixmap* pPixmap, int player, RECT rect, POINT tip)
{
	Bubble*	pBubble = &g_bubble[player];
	double	time = GetClock() - pBubble->time;
	POINT	pos;
	int		i, part;

	part = min(GetFade(time, BUBBLEBEGIN), GetFade(pBubble->life - time, BUBBLEFADE));
	if (part <= 0) return;

	pPixmap->DrawBubble(rect, tip, GetBlupiColor(CoopGetLook(player)), part);
	pPixmap->SetInk(part, RGB(24, 20, 16));
	for (i = 0; i < pBubble->nb; i++)
	{
		pos.x = (rect.left + rect.right - GetTextWidth(pBubble->line[i], FONTLITTLE) + 1) / 2;
		pos.y = rect.top + BUBBLEY + i * DIMLITTLEY;
		DrawText(pPixmap, pos, pBubble->line[i], FONTLITTLE);
	}
	pPixmap->SetInk(256);
}

/////////////////////////////////////////////////////////////////////////////
// Who has just come in

// The oldest line is at the top. When it goes away, the others move up.

#define MAXJOIN		(MAXCOOP - 1)
#define JOINTIME	4000	// ms
#define JOINBEGIN	250
#define JOINFADE	600
#define JOINMOVE	80
#define JOINY		174		// top of the first one: below the text for a pause, and above Blupi
#define JOINLINE	30
#define JOINEDGEX	14		// from the edge to the text
#define JOINEDGEY	6

typedef struct
{
	char		name[COOP_NAME + 1];
	COLORREF	color;
	int			text;
	double		time;		// 0: not yet drawn
	double		y;			// how far it is below the first place
}
Join;

static Join		g_join[MAXJOIN];
static int		g_nbJoin = 0;
static double	g_joinLast;

void NoticeJoin(int player, BOOL bWatch)
{
	Join*	pJoin;

	if (!CoopIsPlayer(player)) return;
	if (g_nbJoin == MAXJOIN) memmove(&g_join[0], &g_join[1], --g_nbJoin * sizeof(Join));
	pJoin = &g_join[g_nbJoin];
	strcpy(pJoin->name, CoopGetName(player));
	pJoin->color = GetBlupiColor(CoopGetLook(player));
	pJoin->text = bWatch ? TX_WATCHES : TX_JOINED;
	pJoin->time = 0;
	pJoin->y = g_nbJoin++ * JOINLINE;
}

// They wait until the level begins.

void NoticeDrawJoin(CPixmap* pPixmap)
{
	double	now = GetClock(), time, move;
	char	res[100];
	char*	pRest;
	Join*	pJoin;
	RECT	rect;
	POINT	pos;
	int		i, part, width;

	while (g_nbJoin > 0 && g_join[0].time != 0 && now - g_join[0].time >= JOINTIME) memmove(&g_join[0], &g_join[1], --g_nbJoin * sizeof(Join));
	move = exp((g_joinLast - now) / JOINMOVE);
	g_joinLast = now;

	for (i = 0; i < g_nbJoin; i++)
	{
		pJoin = &g_join[i];
		if (pJoin->time == 0) pJoin->time = now;
		time = now - pJoin->time;
		pJoin->y = i * JOINLINE + (pJoin->y - i * JOINLINE) * move;
		part = min(GetFade(time, JOINBEGIN), GetFade(JOINTIME - time, JOINFADE));
		if (part <= 0) continue;

		LoadString(pJoin->text, res, 100);
		pRest = strstr(res, "%s");
		if (pRest == NULL) continue;
		*pRest = 0;
		pRest += 2;
		width = GetTextWidth(res) + GetTextWidth(pJoin->name) + GetTextWidth(pRest);
		pos = HudPos(LXIMAGE / 2, JOINY);
		pos.x -= width / 2;
		pos.y += JOINEDGEY + (int)floor(pJoin->y - 12 * (1 - GetPart(time, JOINBEGIN)) + 0.5);
		SetRect(&rect, pos.x - JOINEDGEX, pos.y - JOINEDGEY, pos.x + width + JOINEDGEX, pos.y + DIMTEXTY + JOINEDGEY);
		pPixmap->DrawPanel(rect, pJoin->color, part * 7 / 8);

		pPixmap->SetInk(part);
		DrawText(pPixmap, pos, res, FONTWHITE);
		pos.x += GetTextWidth(res);
		pPixmap->SetTint(part, pJoin->color);
		DrawText(pPixmap, pos, pJoin->name, FONTWHITE);
		pos.x += GetTextWidth(pJoin->name);
		pPixmap->SetInk(part);
		DrawText(pPixmap, pos, pRest, FONTWHITE);
		pPixmap->SetInk(256);
	}
}

/////////////////////////////////////////////////////////////////////////////
// How the last level was

// In the lobby, it is above everything until the player clicks on it, or for a while. With the hub, everybody is in the
// next level at once: there it goes away soon.

#define RESULTWIDTH		330
#define RESULTY			92		// in the lobby
#define RESULTLEVELY	36		// in a level
#define RESULTEDGE		12
#define RESULTLINE		17
#define RESULTCHEST		216		// middle of the columns
#define RESULTDIED		284
#define RESULTBEGIN		250		// ms
#define RESULTFADE		700
#define RESULTTIME		10000
#define RESULTLOBBY		30000

enum
{
	RESULT_OFF,
	RESULT_NEW,					// the level where it comes from is still there
	RESULT_ON
};

static CoopResult	g_result;
static char			g_resultTitle[100];
static int			g_resultState = RESULT_OFF;
static double		g_resultTime;		// 0: not yet drawn
static RECT			g_resultRect = { 0, 0, 0, 0 };

void NoticeResult(const CoopResult* pResult, const char* pTitle)
{
	g_result = *pResult;
	strcpy(g_resultTitle, pTitle);
	g_resultState = RESULT_NEW;
	g_resultTime = 0;
	SetRectEmpty(&g_resultRect);
}

BOOL NoticeCloseResult()
{
	BOOL	bOn = !IsRectEmpty(&g_resultRect);

	g_resultState = RESULT_OFF;
	SetRectEmpty(&g_resultRect);
	return bOn;
}

BOOL NoticeIsOnResult(POINT pos)
{
	return PtInRect(&g_resultRect, pos);
}

static void DrawResultText(CPixmap* pPixmap, int x, int y, const char* pText, int font)
{
	DrawText(pPixmap, POINT( x - GetTextWidth((char*)pText, font) / 2, y ), (char*)pText, font);
}

void NoticeDrawResult(CPixmap* pPixmap, BOOL bLobby)
{
	double	now = GetClock(), time, life = bLobby ? RESULTLOBBY : RESULTTIME;
	char	res[100], text[100], line[200];
	RECT	rect;
	POINT	pos;
	int		i, part, bestChest = 1, bestDied = 1;

	if (g_resultState == RESULT_OFF || (g_resultState == RESULT_NEW && !bLobby)) return;
	g_resultState = RESULT_ON;
	if (g_resultTime == 0) g_resultTime = now;
	time = now - g_resultTime;
	part = min(GetFade(time, RESULTBEGIN), GetFade(life - time, RESULTFADE));
	if (time >= life)
	{
		NoticeCloseResult();
		return;
	}

	if (bLobby) pos = POINT(LXIMAGE / 2, RESULTY);
	else pos = HudPos(LXIMAGE / 2, RESULTLEVELY);
	pos.x -= RESULTWIDTH / 2;
	SetRect(&rect, pos.x, pos.y, pos.x + RESULTWIDTH, pos.y + 2 * RESULTEDGE + 2 * DIMTEXTY + 8 + DIMLITTLEY + 4 + g_result.nb * RESULTLINE + (bLobby ? DIMLITTLEY + 6 : 0));
	if (bLobby) g_resultRect = rect;
	pPixmap->DrawPanel(rect, RGB(255, 210, 60), bLobby ? part : part * 3 / 4);
	pPixmap->SetInk(part);

	pos.y += RESULTEDGE;
	DrawResultText(pPixmap, pos.x + RESULTWIDTH / 2, pos.y, g_resultTitle, FONTGOLD);
	pos.y += DIMTEXTY;
	if (g_result.time < 3600) sprintf(text, "%d:%02d", g_result.time / 60, g_result.time % 60);
	else sprintf(text, "%d:%02d:%02d", g_result.time / 3600, g_result.time / 60 % 60, g_result.time % 60);
	LoadString(TX_RESULTTIME, res, 100);
	sprintf(line, res, text);
	DrawResultText(pPixmap, pos.x + RESULTWIDTH / 2, pos.y, line, FONTWHITE);
	pos.y += DIMTEXTY + 8;

	LoadString(TX_RESULTCHEST, text, 100);
	DrawResultText(pPixmap, pos.x + RESULTCHEST, pos.y, text, FONTLITTLE);
	LoadString(TX_RESULTDIED, text, 100);
	DrawResultText(pPixmap, pos.x + RESULTDIED, pos.y, text, FONTLITTLE);
	pos.y += DIMLITTLEY + 4;

	for (i = 0; i < g_result.nb; i++)
	{
		bestChest = max(bestChest, g_result.player[i].nbChest);
		bestDied = max(bestDied, g_result.player[i].nbDied);
	}
	for (i = 0; i < g_result.nb; i++)
	{
		pPixmap->SetTint(part, GetBlupiColor(g_result.player[i].look));
		DrawText(pPixmap, POINT( pos.x + RESULTEDGE + 6, pos.y ), g_result.player[i].name, FONTWHITE);
		pPixmap->SetInk(part);
		sprintf(text, "%d", g_result.player[i].nbChest);
		DrawResultText(pPixmap, pos.x + RESULTCHEST, pos.y, text, (g_result.player[i].nbChest == bestChest) ? FONTGOLD : FONTWHITE);
		if (g_result.player[i].nbDied == -1) strcpy(text, "-");
		else sprintf(text, "%d", g_result.player[i].nbDied);
		if (g_result.player[i].nbDied == bestDied) pPixmap->SetTint(part, RGB(255, 100, 80));
		DrawResultText(pPixmap, pos.x + RESULTDIED, pos.y, text, FONTWHITE);
		pPixmap->SetInk(part);
		pos.y += RESULTLINE;
	}
	if (bLobby)
	{
		LoadString(TX_RESULTCLOSE, text, 100);
		DrawResultText(pPixmap, pos.x + RESULTWIDTH / 2, pos.y + 6, text, FONTLITTLE);
	}
	pPixmap->SetInk(256);
}

/////////////////////////////////////////////////////////////////////////////
// A newer version of the program

// The bubble stays as long as the title page. A click on it is like one on the button below.

#define UPDATERIGHT		626
#define UPDATEDISTANCE	19		// from the bubble to the button
#define UPDATEBEGIN		250
#define UPDATEEDGEX		12
#define UPDATEEDGEY		7

static RECT		g_update = { 0, 0, 0, 0 };	// empty: it isn't there

void NoticeDrawUpdate(CPixmap* pPixmap, const char* pVersion, POINT tip)
{
	static double	begin;
	char			res[100], text[140];
	int				width, part;

	if (pVersion == NULL)
	{
		SetRectEmpty(&g_update);
		return;
	}
	if (IsRectEmpty(&g_update)) begin = GetClock();
	part = GetFade(GetClock() - begin, UPDATEBEGIN);

	LoadString(TX_UPDATEVERSION, res, 100);
	sprintf(text, res, pVersion);
	LoadString(TX_UPDATE, res, 100);
	width = max(GetTextWidth(res), GetTextWidth(text, FONTLITTLE)) + 2 * UPDATEEDGEX;
	g_update.right = UPDATERIGHT;
	g_update.left = UPDATERIGHT - width;
	g_update.bottom = tip.y - UPDATEDISTANCE;
	g_update.top = g_update.bottom - DIMTEXTY - DIMLITTLEY - 2 * UPDATEEDGEY;

	pPixmap->DrawBubble(g_update, tip, RGB(255, 210, 60), part);
	pPixmap->SetTint(part, RGB(90, 235, 70));
	DrawText(pPixmap, POINT( g_update.left + (width - GetTextWidth(res)) / 2, g_update.top + UPDATEEDGEY ), res, FONTWHITE);
	pPixmap->SetInk(part, RGB(24, 20, 16));
	DrawText(pPixmap, POINT( g_update.left + (width - GetTextWidth(text, FONTLITTLE)) / 2, g_update.top + UPDATEEDGEY + DIMTEXTY ), text, FONTLITTLE);
	pPixmap->SetInk(256);
}

BOOL NoticeIsOnUpdate(POINT pos)
{
	return PtInRect(&g_update, pos);
}

void NoticeReset(BOOL bSaid)
{
	int		i, j;

	g_nbChest = 0;
	if (g_resultState == RESULT_NEW) g_resultState = RESULT_ON; // this is the next level
	else NoticeCloseResult();
	if (bSaid) g_nbJoin = 0;
	for (i = 0; i < MAXCOOP; i++)
	{
		for (j = 0; j < NOTICE_MAX; j++) g_step[i][j] = -1;
		if (bSaid) g_bubble[i].nb = 0;
	}
}
