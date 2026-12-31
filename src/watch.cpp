// Watch.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include "cheats.h"
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "dectables.h"
#include "misc.h"
#include "record.h"
#include "replay.h"
#include "resource.h"
#include "share.h"
#include "solo.h"
#include "step.h"
#include "text.h"
#include "view.h"
#include "watch.h"
#include "keys.h"

// Not in the original, see watch.h.

/////////////////////////////////////////////////////////////////////////////
// Lives

static int		g_lives = -1;		// what this player has in this game, also between two levels. -1: not yet known
static int		g_livesChosen = 0;	// what the host had chosen then

BOOL LivesAreCounted()
{
	return CoopIsTogether() && CoopGetLives() != 0;
}

void LivesReset()
{
	g_lives = -1;
}

// After a level that is finished or lost, everybody has at least what the host has chosen. If they only go through a
// door, they keep what they have, but nobody begins without a life: who was out has one again.

int LivesBegin()
{
	int		lives = CoopGetLives();

	if (!LivesAreCounted())
	{
		g_lives = -1;
		return COOP_LIVES;
	}
	if (g_lives == -1 || lives != g_livesChosen) g_lives = lives;
	else g_lives = max(g_lives, CoopGetRefill() ? lives : 1);
	g_livesChosen = lives;
	return g_lives;
}

void LivesKeep(int nb)
{
	g_lives = max(nb, 0);
}

// After an accident: can Blupi come back? For a player with others, the life that he has just lost is still counted.

BOOL CDecor::LivesLeft()
{
	if (!CoopIsTogether()) return m_nbVies > 0;
	if (!LivesAreCounted()) return TRUE;
	if (m_voyageIcon == 21 && m_voyageChannel == CHELEMENT) // an egg that still flies to the counter
	{
		m_voyagePhase = m_voyageTotal;
		VoyageStep();
	}
	return m_nbVies > 1;
}

// All players are in the corner where the original has the lives, this one first: in two lines, with their names if
// there are not too many. The small Blupi is the one of the original.

#define ICONDYNAMITE	252
#define LIVESX			4
#define LIVESDX			164		// up to the first gauge
#define LIVESDY			22
#define LIVESBOTTOM		479
#define LIVESNAMES		4		// more players than this don't have their names there
#define OUTINK			110		// who has no life left is only half visible

static int GetLivesList(int* pList)
{
	int		i, nb = 0;

	if (!CoopIsReplay()) pList[nb++] = CoopGetSelf();
	for (i = 0; i < MAXCOOP; i++)
	{
		if (i != CoopGetSelf() && (CoopIsFighting(i) || CoopIsIdle(i) || CoopGetPlayerLives(i) == 0)) pList[nb++] = i;
	}
	return nb;
}

// The small letters are only one pixel wide: with a dark edge, they can also be read in front of a bright wall.

static void DrawLittle(CPixmap* pPixmap, POINT pos, char* pText, int ink = 256)
{
	static const POINT	edge[4] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
	int		i;

	pPixmap->SetInk(ink, RGB(0, 0, 0));
	for (i = 0; i < 4; i++) DrawText(pPixmap, POINT(pos.x + edge[i].x, pos.y + edge[i].y), pText, FONTLITTLE);
	pPixmap->SetInk(ink);
	DrawText(pPixmap, pos, pText, FONTLITTLE);
	pPixmap->SetInk(256);
}

static int GetLivesWidth(int nb)
{
	return LIVESDX / ((nb <= 2) ? 1 : (nb <= LIVESNAMES) ? 2 : 4);
}

static POINT GetLivesPos(int rank, int nb)
{
	return POINT(LIVESX + rank / 2 * GetLivesWidth(nb), LIVESBOTTOM - (min(nb, 2) - rank % 2) * LIVESDY);
}

int LivesGetTop()
{
	int		list[MAXCOOP];

	return LivesAreCounted() ? GetLivesPos(0, GetLivesList(list)).y : LYIMAGE;
}

// Where the icon of the next life begins its way, and an egg ends it.

POINT CDecor::LivesGetPos()
{
	int		list[MAXCOOP];
	POINT	pos = GetLivesPos(0, GetLivesList(list));

	return POINT(pos.x - ICONLIFEX, pos.y - ICONLIFEY);
}

void CDecor::LivesDraw()
{
	static const POINT	cross[9] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 }, { 0, 0 } };
	int		list[MAXCOOP], nb = GetLivesList(list), i, j, player, lives, lg, width;
	BOOL	bIdle;
	char	text[COOP_NAME + 3];
	POINT	pos;

	for (i = 0; i < nb; i++)
	{
		player = list[i];
		lives = CoopGetPlayerLives(player);
		bIdle = CoopIsIdle(player);
		if (player == CoopGetSelf()) lives = (CoopIsWatching() && !bIdle) ? 0 : max(m_nbVies, 0);
		pos = GetLivesPos(i, nb);
		pos = HudPos(pos.x, pos.y);

		if (lives == 0 || bIdle) m_pPixmap->SetInk(OUTINK);
		m_pPixmap->QuickIcon(GetBlupiChannel(CoopGetColor(player)), ICONLIFE, POINT(pos.x - ICONLIFEX, pos.y - ICONLIFEY));
		m_pPixmap->SetInk(256);
		if (lives == 0)
		{
			// A red cross. Each letter only has one line of pixels, and a dark one around it makes it clear.
			for (j = 0; j < 9; j++)
			{
				m_pPixmap->SetInk(256, (j < 8) ? RGB(24, 0, 0) : RGB(255, 40, 32));
				DrawText(m_pPixmap, POINT(pos.x + 5 + cross[j].x, pos.y + 8 + cross[j].y), (char*)"X", FONTLITTLE);
				DrawText(m_pPixmap, POINT(pos.x + 6 + cross[j].x, pos.y + 8 + cross[j].y), (char*)"X", FONTLITTLE);
			}
			m_pPixmap->SetInk(OUTINK);
		}
		if (bIdle)
		{
			DrawLittle(m_pPixmap, POINT(pos.x + 3, pos.y + 9), (char*)"z");
			DrawLittle(m_pPixmap, POINT(pos.x + 9, pos.y + 4), (char*)"Z");
			m_pPixmap->SetInk(OUTINK);
		}

		pos.x += DIMLIFEX + 2;
		pos.y += 7;
		text[0] = 0;
		if (lives != -1) sprintf(text, "%d", lives);
		DrawText(m_pPixmap, pos, text, (player == CoopGetSelf()) ? FONTGOLD : FONTWHITE);
		m_pPixmap->SetInk(256);
		if (nb > LIVESNAMES || VideoHidesNames()) continue;

		pos.x += GetTextWidth(text) + 4;
		pos.y += 2;
		width = GetLivesWidth(nb) - DIMLIFEX - 2 - GetTextWidth(text) - 4 - 3;
		strcpy(text, CoopGetName(player));
		lg = strlen(text);
		while (lg > 2 && GetTextWidth(text, FONTLITTLE) > width) strcpy(text + --lg - 2, "..");
		DrawLittle(m_pPixmap, pos, text, (lives == 0 || bIdle) ? 170 : 256);
	}
}

/////////////////////////////////////////////////////////////////////////////
// Looking at the others

// All these times are in steps at the usual speed, also if the level runs faster.

#define GLIDETIME		14		// until the camera is at another player
#define FOLLOWTIME		1.5		// how fast it follows him
#define FREEBEGIN		12		// pixels per step while a key is pressed
#define FREEFAST		60		// the same after a while
#define FREETIME		40
#define FREESMOOTH		1.5
#define GONETIME		40		// who comes back so soon is waited for
#define PLACEJUMP		(DIMOBJX * 3 / 2)	// he can't go so far in one step: he is somewhere else now

static BOOL		g_bWatch = FALSE;		// has it begun?
static int		g_watched = -1;			// the player that the camera follows, or -1
static BOOL		g_bFree = FALSE;		// the player moves the camera
static BOOL		g_bGlide = FALSE;		// it begins to go to another place
static BOOL		g_bPlace = FALSE;		// it is there at once: a demo begins with the players in the middle
static int		g_keyLast = 0;
static int		g_keyDone = 0;			// WatchKey has already treated these
static double	g_camX, g_camY;			// the middle of the picture
static double	g_placeX, g_placeY;		// where it should be for this player
static POINT	g_placePos;				// his own place
static double	g_glideX, g_glideY;		// from there to where it was when it has begun to glide
static double	g_glideTime;
static double	g_freeX, g_freeY;		// speed
static double	g_freeTime;				// how long a key has been pressed
static int		g_told = -1;			// whom the one who has made the recording has seen
static int		g_choice = -1;			// whom this player wants to see in it, or -1. He stays the same one in the next level
static int		g_goneTime = 0;			// for so many steps he hasn't been there

void WatchReset()
{
	g_bWatch = FALSE;
	g_watched = g_told = -1;
	g_goneTime = 0;
}

static BOOL CanWatch(int player)
{
	return player != CoopGetSelf() && CoopIsFighting(player);
}

// The next one, or with -1 the one before. Can be the same one again.

static int FindPlayer(int from, int step)
{
	int		i, player;

	for (i = 1; i <= MAXCOOP; i++)
	{
		player = (from + (step + MAXCOOP) * i) % MAXCOOP;
		if (CanWatch(player)) return player;
	}
	return -1;
}

static int CountPlayer()
{
	int		i, nb = 0;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (CanWatch(i)) nb++;
	}
	return nb;
}

// All the others are idle or have no life left: the camera stays where it is, and the arrows move it. As soon as
// somebody is there again, it goes to him.

static BOOL IsNobody()
{
	return g_watched == -1 && !CoopIsBattle() && !CoopIsReplay();
}

void WatchPlayer(int player)
{
	if (g_bFree || player != g_watched) g_bGlide = TRUE;
	g_bFree = FALSE;
	g_watched = player;
}

void WatchTold(int player)
{
	g_told = player;
	if (g_choice == -1 || g_watched == -1) WatchPlayer(player);
}

void WatchChoose(int player)
{
	g_choice = player;
	g_goneTime = 0;
	if (player == -1) player = g_told;
	if (player != -1 && player != g_watched) WatchPlayer(player);
}

BOOL WatchIsThere(int player)
{
	return CanWatch(player);
}

// The chosen one is out, or not there yet: then it is like the recording was, until he comes.

static void FindChoice()
{
	int		player = g_told;

	if (g_choice == -1) return;
	if (CanWatch(g_choice))
	{
		player = g_choice;
		g_goneTime = 0;
	}
	else if (g_goneTime < GONETIME)
	{
		if (g_bStepEnd) g_goneTime++;
		return;
	}
	if (player != -1 && player != g_watched) WatchPlayer(player);
}

// The battle is won: there is only one to look at.

static BOOL IsWon()
{
	return CoopIsBattle() && CoopGetNbFighter() == 1;
}

static void NextPlayer(int step)
{
	WatchPlayer(FindPlayer((g_watched == -1) ? CoopGetSelf() : g_watched, step));
}

static void Press(int key)
{
	if (ShareIsWatching() || IsWon() || IsNobody()) return;
	if (key & (KEY_FIRE | KEY_JUMP))
	{
		if (g_bFree) g_bGlide = TRUE;
		g_bFree = !g_bFree;
		g_freeX = g_freeY = g_freeTime = 0;
	}
	else if (!g_bFree && (key & (KEY_LEFT | KEY_RIGHT)))
	{
		NextPlayer((key & KEY_LEFT) ? -1 : 1);
	}
}

// A short press can begin and end between two steps, so the keys are treated as soon as they arrive. Returns TRUE if
// the key has no other meaning. What a joystick does only appears in m_keyPress: WatchStep.

BOOL CDecor::WatchKey(UINT key, BOOL bRepeat)
{
	int		press = 0;

	if (!g_bWatch) return FALSE;
	switch (key)
	{
	case VK_LEFT:    press = KEY_LEFT;  break;
	case VK_RIGHT:   press = KEY_RIGHT; break;
	case VK_SPACE:
	case VK_SHIFT:   press = KEY_FIRE;  break;
	case VK_CONTROL: press = KEY_JUMP;  break;
	case VK_TAB:
		if (!bRepeat) WatchClick(FALSE);
		return TRUE;
	}
	if (press != 0 && !bRepeat)
	{
		if ((m_keyPress & press) == 0) Press(press); // Shift and Space are the same one
		g_keyDone |= press;
	}
	return FALSE;
}

// The buttons of the mouse: the next one, or the one before.

void CDecor::WatchClick(BOOL bRight)
{
	if (!g_bWatch || ShareIsWatching() || IsWon() || IsNobody()) return;
	NextPlayer(bRight ? -1 : 1);
}

// Blupi is not in the level any more, and nothing in it can touch him.

void CDecor::WatchHide()
{
	StopVehicleSound();
	if (m_voyageIcon == ICONLIFE) m_voyageIcon = -1; // the life that would bring him back
	if (m_voyageIcon == GetIconPerso() && m_voyageChannel == CHBUTTON) m_voyageIcon = -1; // he can't use these any more
	if (m_voyageIcon == ICONDYNAMITE && m_voyageChannel == CHELEMENT) m_voyageIcon = -1;
	m_blupiAction = ACTION_HIDE;
	m_blupiPhase = 0;
	m_blupiIcon = -1;
	m_blupiFocus = FALSE;
	m_blupiFront = FALSE;
	m_blupiAir = FALSE;
	m_blupiHelico = FALSE;
	m_blupiOver = FALSE;
	m_blupiJeep = FALSE;
	m_blupiTank = FALSE;
	m_blupiSkate = FALSE;
	m_blupiNage = FALSE;
	m_blupiSurf = FALSE;
	m_blupiVent = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiShield = FALSE;
	m_blupiPower = FALSE;
	m_blupiCloud = FALSE;
	m_blupiHide = FALSE;
	m_blupiInvert = FALSE;
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	m_blupiTransport = -1;
	m_blupiFifoNb = 0;
	m_blupiVitesse = m_blupiVector = POINT(0, 0);
	m_blupiPos = m_blupiValidPos = POINT(-20 * DIMOBJX, -20 * DIMOBJY);
	m_blupiPerso = m_blupiDynamite = m_blupiBullet = 0;
	m_jauges[JAUGE_AIR].SetHide(TRUE);
	m_jauges[JAUGE_POWER].SetHide(TRUE);
}

// Takes the place of BlupiStep.

void CDecor::WatchStep()
{
	int		key;

	if (!g_bWatch)
	{
		g_bWatch = TRUE;
		g_bFree = FALSE;
		if (!CoopIsReplay()) g_watched = -1; // a recording may already have said it
		g_keyLast = m_keyPress; // what was for Blupi
		g_keyDone = 0;
		if (!CoopIsIdle(CoopGetSelf())) // IdleBegin has already done it
		{
			WatchHide();
			m_nbVies = 0;
		}
		WatchTakeView();
		g_bPlace = CoopIsReplay();
	}
	key = m_keyPress & ~g_keyLast & ~g_keyDone;
	if (key != 0) Press(key);
	g_keyLast = m_keyPress;
	g_keyDone = 0;

	if (g_bStepEnd) VoyageStep();
	m_lastKeyPress = m_keyPress;
}

// The camera was moved by something else: it goes on from there.

void CDecor::WatchTakeView()
{
	POINT	pos = GetPosView();

	g_camX = pos.x + g_viewDim.x / 2;
	g_camY = pos.y + g_viewDim.y / 2;
	g_bGlide = TRUE;
	g_freeX = g_freeY = g_freeTime = 0;
}

static double GetSpeed(double speed, BOOL bLess, BOOL bMore, double way, double time)
{
	double	wish = ((bMore != FALSE) - (bLess != FALSE)) * way;

	return wish + (speed - wish) * exp(-time / FREESMOOTH);
}

static double Limit(double pos, double* pSpeed, BOOL bScroll, int dimView, int dimWorld)
{
	double	limit;

	if (!bScroll) return dimView / 2;
	limit = min(max(pos, dimView / 2), dimWorld - dimView + dimView / 2);
	if (limit != pos) *pSpeed = 0;
	return limit;
}

// The player moves the camera.

static void MoveFree(int keys, double time)
{
	double	part;

	if (keys & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) g_freeTime = min(g_freeTime + time, FREETIME);
	else g_freeTime = 0;
	part = g_freeTime / FREETIME;
	part = FREEBEGIN + (FREEFAST - FREEBEGIN) * part * part;
	g_freeX = GetSpeed(g_freeX, keys & KEY_LEFT, keys & KEY_RIGHT, part, time);
	g_freeY = GetSpeed(g_freeY, keys & KEY_UP, keys & KEY_DOWN, part, time);
	g_camX += g_freeX * time;
	g_camY += g_freeY * time;
}

void CDecor::WatchSetView()
{
	g_camX = Limit(g_camX, &g_freeX, m_dimDecor.x != 0, g_viewDim.x, g_celX * DIMOBJX);
	g_camY = Limit(g_camY, &g_freeY, m_dimDecor.y != 0, g_viewDim.y, g_celY * DIMOBJY);
	m_posDecor.x = (int)floor(g_camX + 0.5) - LXIMAGE / 2;
	m_posDecor.y = (int)floor(g_camY + 0.5) - LYIMAGE / 2;
}

// At the end of each part of a step, when the clock is right for the places of the others.

void CDecor::WatchMove()
{
	WatchMoveTime((double)(g_stepTo - g_stepFrom) / STEPONE * SPEEDONE / g_levelSpeed);
}

// A recording stands still, but another player is to be seen.

void CDecor::WatchJump()
{
	g_bPlace = TRUE;
	WatchMoveTime(0);
}

void CDecor::WatchMoveTime(double time)
{
	CoopSample	sample;
	POINT		pos, view;
	double		part, x, y;

	if (!g_bWatch) return;
	if (ShareIsWatching()) // somebody has reached the goal: ShareWatch
	{
		WatchTakeView();
		return;
	}

	if (CoopIsReplay() && ReplayIsRecord()) FindChoice();

	// A recording tells whom he has looked at. This one can leave the level a bit before it ends: the camera stays there.
	if (!CanWatch(g_watched) && (g_watched == -1 || !CoopIsReplay() || !ReplayIsRecord()))
	{
		g_watched = FindPlayer((g_watched == -1) ? CoopGetSelf() : g_watched, 1);
		g_bGlide = TRUE;
	}
	if (IsWon() && g_bFree) WatchPlayer(g_watched);

	if (g_bFree || IsNobody())
	{
		MoveFree(m_keyPress, time);
	}
	else if (g_watched != -1 && CoopGetBlupi(g_watched, &pos, &sample, TRUE))
	{
		view = GetPosView(GetPosDecor(pos)); // like his own camera
		x = view.x + g_viewDim.x / 2;
		y = view.y + g_viewDim.y / 2;
		if (g_bPlace)
		{
			g_bPlace = FALSE;
			g_camX = x;
			g_camY = y;
		}
		if (g_bGlide || abs(pos.x - g_placePos.x) > PLACEJUMP || abs(pos.y - g_placePos.y) > PLACEJUMP)
		{
			g_bGlide = FALSE;
			g_glideTime = 0;
			g_placeX = x;
			g_placeY = y;
			g_glideX = g_camX - x;
			g_glideY = g_camY - y;
		}
		g_placePos = pos;
		part = exp(-time / FOLLOWTIME);
		g_placeX = x + (g_placeX - x) * part;
		g_placeY = y + (g_placeY - y) * part;

		g_glideTime += time;
		part = min(g_glideTime / GLIDETIME, 1);
		part = 1 - part * part * (3 - 2 * part);
		g_camX = g_placeX + g_glideX * part;
		g_camY = g_placeY + g_glideY * part;
	}
	WatchSetView();
}

int WatchGetPlayer()
{
	return CanWatch(g_watched) ? g_watched : -1;
}

POINT WatchGetPlace()
{
	if (!g_bFree && g_watched != -1) return g_placePos;
	return POINT((int)g_camX, (int)g_camY);
}

// Below the picture: why he can't play any more, whom he looks at, and the keys for it.

#define WATCHY			428

void CDecor::WatchDraw()
{
	CoopSample	sample;
	POINT		pos;
	char		res[100], text[100];
	int			id, channel = -1;
	BOOL		bWon = IsWon();

	if (LivesAreCounted()) LivesDraw();
	if (!CoopIsWatching() || !g_bWatch || ShareIsWatching() || CoopIsReplay()) return;

	id = CoopIsIdle(CoopGetSelf()) ? TX_WATCHIDLE : !CoopIsBattle() ? TX_WATCHNOLIFE : CoopIsLate() ? TX_WATCHLATE : TX_WATCHLOST;
	LoadString(id, text, 100);
	KeysFix(text);
	DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, WATCHY), text, FONTGOLD);

	if (g_bFree || g_watched == -1)
	{
		LoadString(IsNobody() ? TX_WATCHNOBODY : TX_WATCHFREE, text, 100);
	}
	else
	{
		LoadString(bWon ? TX_BATTLEWIN : TX_WATCHPLAYER, res, 100);
		sprintf(text, res, CoopGetName(g_watched));
		channel = GetBlupiChannel(CoopGetLook(g_watched));
	}
	pos = HudPos(LXIMAGE / 2, WATCHY + DIMTEXTY + 3);
	pos.x -= (GetTextWidth(text) + ((channel == -1) ? 0 : DIMLIFEX + 3)) / 2;
	if (channel != -1)
	{
		m_pPixmap->QuickIcon(channel, ICONLIFE, POINT(pos.x - ICONLIFEX, pos.y - ICONLIFEY - 7));
		pos.x += DIMLIFEX + 3;
	}
	DrawText(m_pPixmap, pos, text, FONTWHITE);
	if (bWon) return;

	LoadString(IsNobody() ? TX_WATCHKEYS3 : (g_bFree || g_watched == -1) ? TX_WATCHKEYS2 : (CountPlayer() > 1) ? TX_WATCHKEYS : TX_WATCHKEYS1, text, 100);
	KeysFix(text);
	pos = HudPos(LXIMAGE / 2, WATCHY + 2 * DIMTEXTY + 7);
	pos.x -= GetTextWidth(text, FONTLITTLE) / 2;
	DrawLittle(m_pPixmap, pos, text);
}

/////////////////////////////////////////////////////////////////////////////
// The cheat "freecam": the player moves the camera in the same way, and Blupi stands still. The level goes on.

void WatchState(StateMove move)
{
	move(&g_camX, sizeof(g_camX), 4, FALSE);
	move(&g_camY, sizeof(g_camY), 4, FALSE);
	move(&g_freeX, sizeof(g_freeX), 4, FALSE);
	move(&g_freeY, sizeof(g_freeY), 4, FALSE);
	move(&g_freeTime, sizeof(g_freeTime), 4, FALSE);
}

BOOL CDecor::FreeIsOn()
{
	return CheatIsOn(CHEAT_FREECAM) && !CoopIsWatching() && !ShareIsWatching() && m_blupiAction != ACTION_BYE && m_blupiAction != ACTION_WIN;
}

void CDecor::FreeMove()
{
	MoveFree(m_keyPress, (double)(g_stepTo - g_stepFrom) / STEPONE * SPEEDONE / g_levelSpeed);
	WatchSetView();
}

#define FREEY			416

void CDecor::FreeDraw()
{
	char	text[100];
	POINT	pos;

	if (!FreeIsOn()) return;
	LoadString(TX_WATCHFREE, text, 100);
	DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, FREEY), text, FONTGOLD);
	LoadString(TX_FREEKEYS, text, 100);
	KeysFix(text);
	pos = HudPos(LXIMAGE / 2, FREEY + DIMTEXTY + 2);
	pos.x -= GetTextWidth(text, FONTLITTLE) / 2;
	DrawLittle(m_pPixmap, pos, text);
}
