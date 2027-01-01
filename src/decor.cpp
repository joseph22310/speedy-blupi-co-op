// Decor.cpp
//

//#include <windows.h>
//#include <stdlib.h>
//#include <stdio.h>
//#include <math.h>
#include "chestdoor.h"
#include "paint.h"
#include "def.h"
#include "resource.h"
#include "pixmap.h"
#include "sound.h"
#include "teleport.h"
#include "decor.h"
#include "chest.h"
#include "electric.h"
#include "gravity.h"
#include "hubgame.h"
#include "coop.h"
#include "deccustom.h"
#include "lightning.h"
#include "joint.h"
#include "build.h"
#include "buildview.h"
#include "keys.h"
#include "cheats.h"
#include "text.h"
#include "tune.h"
#include "mapfile.h"
#include "misc.h"
#include "event.h"
#include "dectables.h"
#include "emote.h"
#include "jauge.h"
#include "view.h"
#include "farview.h"
#include "watch.h"
#include "record.h"
#include "solo.h"
#include "submarine.h"
#include "game.h"
//#include "network.h"
#include "colors.h"
#include "settings.h"

///////////////////////////////////////////////////////////////////////////////

// Constructor

CDecor::CDecor()
{
	int i;

	// FUN_2bd90(m_jauges, sizeof(CJauge), 2, CJauge::CJauge);
	m_hWnd = NULL;
	m_pSound = NULL;
	m_pPixmap = NULL;

	for (i = 0; i < 200; i++)
	{
		m_lastDecorIndexes[i] = 0;
	}
	m_lastRegion = -1;
	m_iconLift = 0;
	m_time = 0;
	PictureReset();
	m_bCheatDoors = FALSE;
	m_bSuperBlupi = FALSE;
	m_bDrawSecret = FALSE;
	m_bBuildOfficialMissions = FALSE;
	m_bBuildBattle = FALSE;
	m_bBattleLevel = FALSE;
	m_bNetPacked = FALSE;
	m_bNetMovePredict = TRUE; // these two and the next numbers are not used any more
	m_bNetDebug = FALSE;
	m_bMulti = FALSE;
	m_team = 0;
	m_netPacketsSent = 0;
	m_netPacketsSent2 = 0;
	m_netPacketsReceived = 0;
	m_netPacketsReceived2 = 0;
}

CDecor::~CDecor()
{
	// FUN_2be30(m_jauges, sizeof(CJauge), 2, OutputDebug);
	MapEnd(); // not in the original
}

void CDecor::Create(HWND hWnd, CSound* pSound, CPixmap* pPixmap, CNetwork* pNetwork)
{
	POINT pos;

	m_hWnd = hWnd;
	m_pSound = pSound;
	m_pPixmap = pPixmap;
	m_pNetwork = pNetwork;
	m_keyPress = 0;
	m_lastKeyPress = 0;
	m_bJoystick = FALSE;
	m_bHelicoMarch = FALSE;
	m_bHelicoStop = FALSE;
	m_bJeepMarch = FALSE;
	m_bJeepStop = FALSE;
	InitDecor();

	m_jauges[JAUGE_AIR].Create(m_hWnd, m_pPixmap, m_pSound, POINT( 169, 450 ), 1, FALSE);
	m_jauges[JAUGE_AIR].SetHide(TRUE);
	m_jauges[JAUGE_POWER].Create(m_hWnd, m_pPixmap, m_pSound, POINT( 295, 450 ), 3, FALSE); // original: 0x40358b
	m_jauges[JAUGE_POWER].SetHide(TRUE);
	NotifFlush();
}

BOOL CDecor::LoadImages()
{
	if (m_lastRegion == m_region) return TRUE;
	m_lastRegion = m_region;

	return m_pPixmap->CacheDecor(m_region);
}

void CDecor::InitGamer()
{
	m_nbVies = 3;
	FillMemory(m_doors, sizeof(m_doors), 1);
}

// Not in the original: how large the tables of the blocks are. What is in them is lost.

int		g_celX = OLDCELX, g_celY = OLDCELY;

void CDecor::SetCells(POINT dim)
{
	g_celX = min(max(dim.x, OLDCELX), MAXCELX);
	g_celY = min(max(dim.y, OLDCELY), MAXCELY);
	g_placeDim = POINT(g_celX, g_celY);
	m_decor.SetDim(g_celX, g_celY);
	m_bigDecor.SetDim(g_celX, g_celY);
	m_ghost.SetDim(g_celX, g_celY);
	CellClear(&m_decor[g_celX][0], 2 * g_celY); // the original sometimes looks to the right of the level
	CellClear(&m_bigDecor[g_celX][0], 2 * g_celY);
	memset(m_ghost.cell, -1, m_ghost.GetSize());
	FlushBalleTraj();
	FlushMoveTraj();
}

void CDecor::InitDecor()
{
	int i;
	m_posDecor = POINT( 0, 0 );
	m_dimDecor = POINT( OLDCELX, OLDCELY );
	SetCells(m_dimDecor); // not in the original
	m_music = 1;
	m_tune = 0; // not in the original, like the next one
	m_levelNumber = 0;
	m_maker[0] = 0;
	m_region = 2;
	m_missionTitle[0] = '\0';
	m_decorAction = 0;
	m_bBattleLevel = FALSE; // not in the original
	CellClear(m_decor.cell, m_decor.GetNb());
	CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
	m_decor[3][4].icon = 40;
	m_decor[4][4].icon = 38;
	m_decor[5][4].icon = 39;
	SetPlaces(OLDOBJECT); // not in the original
	for (int k = 0; k < g_nbPlace; k++) // original: 0x4036e8, entries 0..199
	{
		m_moveObject[k].type = 0;
	}
	FlushBalleTraj();
	FlushMoveTraj();
	m_moveObject[0].type = TYPE_TRESOR;
	m_moveObject[0].stepAdvance = 1;
	m_moveObject[0].stepRecede = 1;
	m_moveObject[0].timeStopStart = 0;
	m_moveObject[0].timeStopEnd = 0;
	m_moveObject[0].posStart = POINT( 258, 196 );
	m_moveObject[0].posEnd = m_moveObject[0].posStart;
	m_moveObject[0].posCurrent = m_moveObject[0].posStart;
	m_moveObject[0].phase = 0;
	m_moveObject[0].step = STEP_STOPSTART;
	m_moveObject[0].time = 0;
	m_moveObject[0].channel = CHELEMENT;
	m_moveObject[0].icon = 0;

	m_moveObject[1].type = TYPE_GOAL;
	m_moveObject[1].stepAdvance = 1;
	m_moveObject[1].stepRecede = 1; // original: 0x4037a9
	m_moveObject[1].timeStopStart = 0;
	m_moveObject[1].timeStopEnd = 0;
	m_moveObject[1].posStart = POINT( 322, 196 );
	m_moveObject[1].posEnd = m_moveObject[1].posStart;
	m_moveObject[1].posCurrent = m_moveObject[1].posStart;
	m_moveObject[1].phase = 0;
	m_moveObject[1].step = STEP_STOPSTART;
	m_moveObject[1].time = 0;
	m_moveObject[1].channel = CHELEMENT;
	m_moveObject[1].icon = 29;
	// original: 0x403660 does not touch m_blupiFifoPos
	for (i = 0; i < NBTEAM; i++) // original: MAXNETPLAYER
	{
		m_blupiStartPos[i] = POINT( 194, 192 + BLUPIOFFY );
		m_blupiStartDir[i] = DIR_RIGHT;
	}
	m_startTeams = m_startCoop = 0;
	m_blupiAction = ACTION_STOP;
	m_blupiPhase = 0;
	m_blupiIcon = 0;
	m_blupiChannel = CHBLUPI;
	m_blupiFocus = TRUE;
	m_blupiAir = FALSE;
	m_blupiHelico = FALSE;
	m_blupiOver = FALSE;
	m_blupiJeep = FALSE;
	m_blupiTank = FALSE;
	m_blupiSkate = FALSE;
	m_blupiNage = FALSE;
	m_blupiSurf = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiShield = FALSE;
	m_blupiPower = FALSE;
	m_blupiCloud = FALSE;
	m_blupiHide = FALSE;
	m_blupiInvert = FALSE;
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	m_blupiPosHelico.x = -1;
	m_blupiActionOuf = 0;
	m_blupiTimeNoAsc = 0;
	m_blupiTimeMockery = 0;
	m_blupiVitesse = POINT( 0, 0 );
	m_blupiValidPos = m_blupiStartPos[0];
	m_blupiEnergyUnused = 100;
	m_blupiFront = FALSE;
	m_blupiBullet = 0;
	m_blupiCle = 0;
	m_blupiPerso = 0;
	m_blupiDynamite = 0;
	CustomInit(); // not in the original
	m_nbTresor = 0;
	m_totalTresor = 1;
	m_goalPhase = 0;
	m_scrollPoint = m_blupiStartPos[0];
	m_scrollAdd.x = 0;
	m_scrollAdd.y = 0;
	m_term = 0;
	m_liftEnd = -1;
}

void CDecor::SetTime(int time)
{
	m_time = time;
}

int CDecor::GetTime()
{
	return m_time;
}

void CDecor::PlayPrepare(BOOL bTest)
{
	if (bTest) m_nbVies = 3;

	if (m_bMulti)
	{
		int team[MAXCOOP];

		m_nbVies = 10;
		for (int i = 0; i < MAXCOOP; i++) team[i] = CoopGetStartTeam(i);
		BattlePrepare(team);
		if (!BattleGetStart(CoopGetSelf(), &m_blupiPos, &m_blupiDir)) // original: always the place of the team
		{
			m_blupiPos = m_blupiStartPos[m_team % MAXTEAM];
			m_blupiDir = m_blupiStartDir[m_team % MAXTEAM];
		}
	}
	else
	{
		m_blupiPos = m_blupiStartPos[GetStart()]; // original: 0
		m_blupiDir = m_blupiStartDir[GetStart()];
	}

	if (m_blupiDir == DIR_LEFT)
	{
		m_blupiIcon = 4;
	}
	else
	{
		m_blupiIcon = 0;
	}

	m_blupiAction = ACTION_STOP;
	m_blupiPhase = 0;
	m_blupiFocus = TRUE;
	m_blupiAir = FALSE;
	m_blupiHelico = FALSE;
	m_blupiOver = FALSE;
	m_blupiJeep = FALSE;
	m_blupiTank = FALSE;
	// original: 0x403a66, m_blupiSkate is not reset here
	m_blupiNage = FALSE;
	m_blupiSurf = FALSE;
	m_blupiSuspend = FALSE;
	m_blupiJumpAie = FALSE;
	m_blupiShield = FALSE;
	m_blupiPower = FALSE;
	m_blupiCloud = FALSE;
	m_blupiHide = FALSE;
	m_blupiInvert = FALSE;
	m_blupiBalloon = FALSE;
	m_blupiEcrase = FALSE;
	m_blupiActionOuf = 0;
	m_blupiTimeNoAsc = 0;
	m_blupiTimeMockery = 0;
	m_blupiValidPos = m_blupiPos;
	m_blupiEnergyUnused = 100;
	m_blupiBullet = 0;
	m_blupiCle = 0;
	m_blupiPerso = 0;
	m_blupiDynamite = 0;
	m_nbTresor = 0;
	m_totalTresor = 0;
	m_totalTresor = ChestCount(); // original: each one, in the next loop
	for (int i = 0; i < g_nbPlace; i++) // original: 0x403b06, entries 0..199
	{
		m_moveObject[i].posCurrent = m_moveObject[i].posStart;
		m_moveObject[i].step = STEP_STOPSTART;
		m_moveObject[i].phase = 0;
		m_moveObject[i].time = 0;

		if (m_moveObject[i].type == TYPE_TRESOR ||
			m_moveObject[i].type == TYPE_EGG ||
			m_moveObject[i].type == TYPE_SHIELD ||
			m_moveObject[i].type == TYPE_POWER ||
			m_moveObject[i].type == TYPE_INVERT ||
			m_moveObject[i].type == TYPE_BOMBEDOWN ||
			m_moveObject[i].type == TYPE_BOMBEUP ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW1 ||
			m_moveObject[i].type == TYPE_BOMBEFOLLOW2)
		{
			m_moveObject[i].phase = Chance() % 23;
		}

		if (m_moveObject[i].type == TYPE_BALLE)
		{
			m_moveObject[i].type = 0;
		}

		if (m_bMulti &&
			(m_moveObject[i].type == TYPE_CAISSE ||
			m_moveObject[i].type == TYPE_GOAL ||
			m_moveObject[i].type == TYPE_CLE ||
			m_moveObject[i].type == TYPE_BLUPIHELICO ||
			m_moveObject[i].type == TYPE_BLUPITANK))
		{
			m_moveObject[i].type = 0;
		}
	}
	m_goalPhase = 0;
	GhostHide(); // not in the original, like the next one
	CustomPrepare();
	MoveObjectSort();
	UpdateCaisse();
	m_scrollPoint = m_blupiPos;
	m_scrollAdd = POINT( 0, 0 );
	m_blupiPosHelico.x = -1;
	m_nbLinkCaisse = 0;
	m_bHelicoMarch = FALSE;
	m_bHelicoStop = FALSE;
	m_bJeepMarch = FALSE;
	m_bJeepStop = FALSE;
	m_blupiFront = FALSE;
	m_blupiNoBarre = 0;
	m_blupiValidPos = m_blupiPos;
	m_blupiFifoNb = 0;
	m_blupiTimeFire = 0;
	NetDataFlush();
	NotifFlush();
	m_voyageIcon = -1;
	m_jauges[JAUGE_AIR].SetHide(TRUE);
	m_jauges[JAUGE_POWER].SetHide(TRUE);
	m_bFoundCle = FALSE;
	m_term = 0;
	m_time = 0;
	PictureReset();
	m_bPause = FALSE;
	ShareInit(); // not in the original, like the next ones
	EmoteReset();
	CheatInit();
	if (bTest) BuildTestBegin();
}

void CDecor::BuildPrepare()
{
	GhostShow(); // not in the original
	if (JointIsHere() && !JointIsLarge()) SetPlaces(OLDOBJECT); // not in the original, see MorePlaces
	for (int i = 0; i < g_nbPlace; i++)
	{
		m_moveObject[i].posCurrent = m_moveObject[i].posStart;
		m_moveObject[i].step = STEP_STOPSTART;
		m_moveObject[i].time = 0;
		m_moveObject[i].phase = 0;
		if (m_moveObject[i].type == TYPE_BALLE)
		{
			m_moveObject[i].type = 0;
		}
	}
	m_voyageIcon = -1;
	m_posCelHili.x = -1;
	m_liftEnd = -1;
	m_time = 0;
	PictureReset();
	m_bPause = FALSE;
	NetDataFlush();
}

int CDecor::IsTerminated()
{
	return m_term;
}

BOOL g_bQuiet = FALSE;	// not in the original: a step without sounds (see MoveStepDemo)

void CDecor::MoveStep()
{
	ShareStepBegin(); // not in the original, like all the others of share.h
	MoveObjectStep();
	if (g_bStepEnd) CustomStep();
	ShareLate();
	ShareScan();

	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST) {
		int keys = m_keyPress;
		IdleStep(); // not in the original
		g_bShareMine = TRUE;
		if (ShareIsWatching()) m_keyPress = 0;
		CoopFillNet();
		GiftStep(); // not in the original
		if (CoopIsWatching()) WatchStep(); // not in the original
		else
		{
			// not in the original: BringStep, FreeIsOn, GoalBegin, GoalMove, EmoteStep
			BringStep();
			if (FreeIsOn()) m_keyPress = 0; // they are for the camera
			GoalBegin();
			BlupiStep();
			GoalMove();
			EmoteStep();
			if (g_bStepEnd) TraceStep();
			if (CheatIsOn(CHEAT_FREECAM)) m_keyPress = keys;
		}
		if (g_bStepEnd) TeamStep(); // not in the original
		ShareScan();
		g_bShareMine = FALSE;
		ShareShift();
		ShareWatch();
		if (g_bStepEnd) ShareStepEnd();
		if (g_bStepEnd) CheatStep(); // not in the original, like the next one
		if (g_bStepEnd) HubStep();
		if (g_bStepEnd) NotifStep();
		if (g_bStepEnd && CoopIsPlaying()) CoopStep(); // not in the original, like the next one
		if (g_bStepEnd && CoopIsPlaying()) JoinStep();
		if (g_bStepEnd && CoopIsPlaying()) CoopSaveStep();
		if (CoopIsWatching()) WatchMove();
		if (FreeIsOn()) FreeMove();
	}

	if (m_phase == WM_PHASE_BUILD)
	{
		int way = BuildGetWay((m_keyPress & KEY_FIRE) ? 150 : 50); // not in the original: with Shift, it is faster
		if (m_keyPress & KEY_RIGHT)
		{
			ScrollView(StepPart(way), 0);
			m_posCelHili.x = -1;
		}
		if (m_keyPress & KEY_LEFT)
		{
			ScrollView(StepPart(-way), 0);
			m_posCelHili.x = -1;
		}
		if (m_keyPress & KEY_DOWN)
		{
			ScrollView(0, StepPart(way));
			m_posCelHili.x = -1;
		}
		if (m_keyPress & KEY_UP)
		{
			ScrollView(0, StepPart(-way));
			m_posCelHili.x = -1;
		}
	}
}

// Not in the original: a part of a step of a demo. A demo only has the keys that were pressed in whole
// steps, and must go exactly the same way as when it was recorded. So the whole step is made first, with
// its sounds, and is kept until the end of the step. Up to then, the parts show the way there.

extern BOOL g_bBalloonEnd; // in decblupi.cpp

// Copies everything up to m_decor, and what is in use of it. A step doesn't change m_bigDecor, which comes last.

static void CopyDecor(void* pDest, const void* pSource, int cells)
{
	memcpy(pDest, pSource, cells);
	((Grid<Cellule>*)((BYTE*)pDest + cells))->Copy(*(const Grid<Cellule>*)((const BYTE*)pSource + cells));
}

void CDecor::MoveStepDemo()
{
	static char		start[sizeof(CDecor)], whole[sizeof(CDecor)];
	static BOOL		bBalloonEnd, bWhole = FALSE;
	DWORD			random;

	if (g_bStepBegin) bWhole = !g_bStepEnd;
	if (!bWhole)
	{
		MoveStep();
		return;
	}

	if (g_bStepBegin)
	{
		int to = g_stepTo;
		BOOL bBalloonStart = g_bBalloonEnd;

		CopyDecor(start, this, (BYTE*)&m_decor - (BYTE*)this);
		random = ChanceGet();

		StepSet(0, STEPONE);
		MoveStep();

		CopyDecor(whole, this, (BYTE*)&m_decor - (BYTE*)this);
		bBalloonEnd = g_bBalloonEnd;

		CopyDecor(this, start, (BYTE*)&m_decor - (BYTE*)this);
		g_bBalloonEnd = bBalloonStart;
		ChanceSet(random); // the same chance for the parts
		StepSet(0, to);
	}

	g_bQuiet = TRUE;
	MoveStep();
	g_bQuiet = FALSE;

	if (g_bStepEnd)
	{
		int keyPress = m_keyPress;
		CopyDecor(this, whole, (BYTE*)&m_decor - (BYTE*)this);
		g_bBalloonEnd = bBalloonEnd;
		m_keyPress = keyPress;
	}
}

// Not in the original: what is shown on the screen is kept apart from the rules of the game.
// m_posDecor always is the camera of the original 640x480 screen: the time that an object needs
// to fly to its counter depends on it. The part of the level that is drawn has the size
// g_viewDim and is around the same point. With the original size, it is exactly m_posDecor.

POINT	g_viewDim = { LXIMAGE, LYIMAGE };

static int ViewLimit(int pos, int dimDecor, int dimWorld, int dimView)
{
	if (pos > dimWorld - dimView) pos = dimWorld - dimView;
	if (pos < 0 || dimDecor == 0) pos = 0;
	return pos;
}

// Returns the position in the level of the upper left corner of the view.

POINT CDecor::GetPosView()
{
	return GetPosView(m_posDecor);
}

// The same for any position of the camera.

POINT CDecor::GetPosView(POINT pos)
{
	int shrink = GetViewShrink();

	pos = GetPosExact(pos);
	if (shrink == 1) return pos;

	// In the editor, all of a level can be smaller than the view: it is in the middle then. The view always begins with a whole
	// pixel of the picture.
	if (m_dimDecor.x != 0 && g_celX * DIMOBJX < g_viewDim.x) pos.x = (g_celX * DIMOBJX - g_viewDim.x) / 2;
	if (m_dimDecor.y != 0 && g_celY * DIMOBJY < g_viewDim.y) pos.y = (g_celY * DIMOBJY - g_viewDim.y) / 2;
	return POINT(FarDiv(pos.x, shrink) * shrink, FarDiv(pos.y, shrink) * shrink);
}

// The same, but not only whole pixels of the picture.

POINT CDecor::GetPosExact(POINT pos)
{
	if (g_viewDim.x != LXIMAGE)
	{
		pos.x = ViewLimit(pos.x + LXIMAGE / 2 - g_viewDim.x / 2, m_dimDecor.x, g_celX * DIMOBJX, g_viewDim.x);
	}
	if (g_viewDim.y != LYIMAGE)
	{
		pos.y = ViewLimit(pos.y + LYIMAGE / 2 - g_viewDim.y / 2, m_dimDecor.y, g_celY * DIMOBJY, g_viewDim.y);
	}
	return pos;
}

// Is this place of the view in the level?

BOOL CDecor::ViewHasPos(POINT pos)
{
	if (pos.x < 0 || pos.y < 0 || pos.x >= g_viewDim.x || pos.y >= g_viewDim.y) return FALSE;
	pos = pos + GetPosView();
	return pos.x >= 0 && pos.y >= 0 && pos.x < g_celX * DIMOBJX && pos.y < g_celY * DIMOBJY;
}

// The nearest one that is.

POINT CDecor::ViewLimitPos(POINT pos)
{
	POINT view = GetPosView();

	pos.x = min(max(pos.x, max(0, -view.x)), min(g_viewDim.x, g_celX * DIMOBJX - view.x) - 1);
	pos.y = min(max(pos.y, max(0, -view.y)), min(g_viewDim.y, g_celY * DIMOBJY - view.y) - 1);
	return pos;
}

// There is nothing around a level that is smaller than the view.

void CDecor::ViewDrawEdges(POINT posDecor)
{
	RECT level = RECT(-posDecor.x, -posDecor.y, g_celX * DIMOBJX - posDecor.x, g_celY * DIMOBJY - posDecor.y);

	if (level.left > 0) m_pPixmap->FillPart(RECT(0, 0, level.left, g_viewDim.y), RGB(0, 0, 0));
	if (level.right < g_viewDim.x) m_pPixmap->FillPart(RECT(level.right, 0, g_viewDim.x, g_viewDim.y), RGB(0, 0, 0));
	if (level.top > 0) m_pPixmap->FillPart(RECT(0, 0, g_viewDim.x, level.top), RGB(0, 0, 0));
	if (level.bottom < g_viewDim.y) m_pPixmap->FillPart(RECT(0, level.bottom, g_viewDim.x, g_viewDim.y), RGB(0, 0, 0));
}

// Moves the view in the editor.

void CDecor::ScrollView(int x, int y)
{
	POINT pos = GetPosExact(m_posDecor);
	int limitX = (m_dimDecor.x != 0) ? (g_celX * DIMOBJX - g_viewDim.x) : 0;
	int limitY = (m_dimDecor.y > 0) ? (g_celY * DIMOBJY - g_viewDim.y) : 0;

	if (limitX < 0) x = 0; // all of it can be seen
	if (limitY < 0) y = 0;

	pos.x += x;
	pos.y += y;
	if (x > 0 && pos.x > limitX) pos.x = limitX;
	if (x < 0 && pos.x < 0) pos.x = 0;
	if (y > 0 && pos.y > limitY) pos.y = limitY;
	if (y < 0 && pos.y < 0) pos.y = 0;

	// Keeps the camera of the original screen around the same point.
	if (x != 0 && g_viewDim.x != LXIMAGE)
	{
		pos.x = ViewLimit(pos.x + g_viewDim.x / 2 - LXIMAGE / 2, m_dimDecor.x, g_celX * DIMOBJX, LXIMAGE);
	}
	if (y != 0 && g_viewDim.y != LYIMAGE)
	{
		pos.y = ViewLimit(pos.y + g_viewDim.y / 2 - LYIMAGE / 2, m_dimDecor.y, g_celY * DIMOBJY, LYIMAGE);
	}
	if (x != 0) m_posDecor.x = pos.x;
	if (y != 0) m_posDecor.y = pos.y;
}

// Scrolls so that this place of the level is at pos in the view, as well as this is possible.

void CDecor::ViewKeep(POINT place, POINT pos)
{
	POINT	view = GetPosExact(m_posDecor), half = POINT(GetViewShrink() / 2, GetViewShrink() / 2);

	pos = place - pos + half - view; // GetPosView leaves out the rest of a pixel
	ScrollView(pos.x, pos.y);
}

// Converts a position in the level for the sounds. They are placed on a screen of
// LXIMAGE x LYIMAGE, whatever the size of the view.

POINT CDecor::GetPosSound(POINT pos)
{
	pos = pos - GetPosView();
	if (g_viewDim.x != LXIMAGE) pos.x = pos.x * LXIMAGE / g_viewDim.x;
	if (g_viewDim.y != LYIMAGE) pos.y = pos.y * LYIMAGE / g_viewDim.y;
	return pos;
}

// Not in the original: the color of Blupi with only one player, or in the levels for one player with
// others (see coop.h). 0 is the usual one, and also for the battles, which have their own colors.
int CDecor::GetIconColor()
{
	int color = GetSetting(SET_BLUPICOLOR);

	if (RecIsSolo()) return min(RecGetLook(), MAXCOLOR - 1);
	if (m_bMulti || m_bDemoPlay) return 0;
	if (CoopIsTogether()) return CoopGetOwnColor();
	return (color < 1 || color >= MAXCOLOR) ? 0 : color;
}

// Not in the original: the picture of the personal bomb in the color of Blupi.
void CDecor::GetIconPerso(int* pChannel, int* pIcon)
{
	int color = m_bMulti ? m_team : GetIconColor();

	*pChannel = (color < MAXTEAM) ? CHBUTTON : CHCOLOR;
	*pIcon = (color < MAXTEAM) ? 108 + color : ICON_COLORPERSO + color;
}

// In CHBUTTON. More than MAXTEAM teams are not in the original: then it is only the number of this bomb while it flies
// to the counter, and the other GetIconPerso has the picture.

int CDecor::GetIconPerso()
{
	if (m_bMulti) {
		return m_team + 108;
	}
	else {
		return 108;
	}
}

// Not in the original: the pictures are independent of the steps. What the original does while it draws
// the picture of a step, and that has an effect on the game, is done once per step by PictureEnd: with
// the picture if the step is finished, otherwise before the next step begins.

static BOOL g_bPictureWait = FALSE;		// PictureEnd is still to do for the last step
static BOOL g_bPictureNew = TRUE;		// there was no picture since the last step has begun
static BOOL g_bPictureDraw = FALSE;		// Build is drawing

void PictureState(StateMove move)
{
	move(&g_bPictureWait, sizeof(g_bPictureWait), 4, FALSE);
}

void CDecor::PictureNext()
{
	BOOL bSolo = SoloPicture(TRUE);

	PictureBegin();
	if (bSolo) SoloPictureDone();
}

void CDecor::PictureBegin()
{
	if (g_bPictureWait)
	{
		int to = g_stepTo;
		StepSet(0, STEPONE); // it belongs to the last step
		PictureEnd();
		StepSet(0, to);
	}
	g_bPictureWait = g_bPictureNew = TRUE;
}

// The time for what lasts so many steps, or happens in every second, third... one. In the original this is m_time, which
// counts the pictures: with x2, both steps of a picture have the same. With x1.5, every second picture has one step more,
// so the time of a shield would depend on where these are. There, the steps themselves are counted.

int CDecor::GetRuleTime()
{
	return (g_levelSpeed % SPEEDONE == 0) ? m_time : g_levelStep;
}

void CDecor::PictureEnd()
{
	g_bPictureWait = FALSE;
	DecorEndAction();
	VoyageSmoke();
	AngelSmoke();
	m_time++;
	if (m_time > 0x7fff) m_time = 0; // original: 0x40527b
}

// A level begins, or comes back from a file.

void CDecor::PictureReset()
{
	g_bPictureWait = FALSE;
	g_bPictureNew = TRUE;
	StepReset();
}

// For a player who comes in: m_time after PictureEnd.

int CDecor::PictureTime()
{
	return g_bPictureWait ? (m_time + 1) % 0x8000 : m_time;
}

// A sound that is asked for by every part of a step, or every picture, must only be heard once per step.

BOOL StepSound()
{
	return g_bPictureDraw ? g_bPictureNew || !g_bPictureWait : g_bStepEnd;
}

// Not in the original: a block has its own color, ice depends on what is next to it, a teleporter can show how many chests it
// needs, and in the editor, one sees which ones nobody touches.

#define GHOSTPART	140		// of 256

void CDecor::DrawBlock(int x, int y, int icon, POINT pos)
{
	DWORD	paint = CellGetPaint(&m_decor[x][y]);
	BOOL	bGhost = (paint & PAINT_GHOST) && m_phase == WM_PHASE_BUILD && !g_bMap;
	int		shape = (icon >= ICON_ICE && icon < ICON_ICE + NBICE) ? IceGetShape(x, y) : (paint & PAINT_GHOST) ? 0 : TeleGetNeed(&m_decor[x][y]);

	if (TeleHasNeed(icon) && shape <= m_nbTresor && m_phase != WM_PHASE_BUILD) shape = 0; // it works
	if (bGhost) m_pPixmap->SetPart(GHOSTPART);
	m_pPixmap->PaintIcon(CHOBJECT, icon, pos, paint, shape);
	if (bGhost) m_pPixmap->SetPart(256);
}

void CDecor::Build(RECT rect)
{
	int num = 1;
	int i, j;
	POINT tinyPoint;
	tinyPoint.x = 0;
	RECT lastClip;

	lastClip = m_pPixmap->GetClipping();
	m_pPixmap->SetClipping(rect);
	g_bPictureDraw = TRUE;

	POINT posDecor = DecorNextAction();
	POINT pos = { posDecor.x * 2 / 3 % DIMDECORX, posDecor.y * 2 / 3 % DIMDECORY };
	if (g_bMap) pos = POINT(posDecor.x % DIMDECORX, posDecor.y % DIMDECORY); // not in the original, see mapfile.cpp

	if (g_mapBack != -1) // not in the original, like the next one: a picture without the background
	{
		m_pPixmap->FillPart(RECT(0, 0, g_viewDim.x, g_viewDim.y), g_mapBack);
	}
	else if (GetViewShrink() != 1) // always the whole picture, so that it is made smaller only once
	{
		pos.x = FarDiv(((pos.x + DIMDECORX) % DIMDECORX), GetViewShrink()) * GetViewShrink();
		pos.y = FarDiv(((pos.y + DIMDECORY) % DIMDECORY), GetViewShrink()) * GetViewShrink();
		for (i = 0; i < (g_viewDim.x - 1) / DIMDECORX + 2; i++)
		{
			for (j = 0; j < (g_viewDim.y - 1) / DIMDECORY + 2; j++)
			{
				m_pPixmap->DrawPart(-1, CHDECOR, POINT(i * DIMDECORX - pos.x, j * DIMDECORY - pos.y), RECT(0, 0, DIMDECORX, DIMDECORY), 1, FALSE);
			}
		}
	}
	else
	for (i = 0; i < (g_viewDim.x - 1) / DIMDECORX + 2; i++)
	{
		tinyPoint.y = 0;
		rect.top = pos.y;
		for (j = 0; j < (g_viewDim.y - 1) / DIMDECORY + 2; j++)
		{
			rect.left = i ? 0 : pos.x;
			rect.right = DIMDECORX;
			rect.bottom = DIMDECORY;
			m_pPixmap->DrawPart(-1, CHDECOR, tinyPoint, rect, 1, FALSE);
			tinyPoint.y = DIMDECORY * (j + 1) - pos.y;
			rect.top = 0;
		}
		tinyPoint.x = DIMDECORX * (i + 1) - pos.x;

	}

	tinyPoint.x = -posDecor.x % DIMOBJX - DIMOBJX;
	for (i = posDecor.x / DIMOBJX - 1; i < posDecor.x / DIMOBJX + g_viewDim.x / DIMOBJX + 3; i++) {
		tinyPoint.y = -posDecor.y % DIMOBJY + 2 - DIMOBJY;
		for (j = posDecor.y / DIMOBJY - 1; j < posDecor.y / DIMOBJY + g_viewDim.y / DIMOBJY + 2; j++)
		{
			if (i >= 0 && i < g_celX && j >= 0 && j < g_celY)
			{
				int num2 = m_bigDecor[i][j].icon;
				int channel = 9;
				if (num2 != -1 && !LayerHides(LAYER_BACK)) // original: only the first condition
				{
					pos = tinyPoint;
					if (num2 == 203)
					{
						num2 = table_marine[m_time / 3 % 11];
						channel = 1;
					}
					if (num2 >= 66 && num2 <= 68)
					{
						pos.y -= 13;
					}
					if (num2 >= 87 && num2 <= 89)
					{
						pos.y -= 2;
					}
					m_pPixmap->PaintIcon(channel, num2, pos, CellGetPaint(&m_bigDecor[i][j])); // original: QuickIcon
				}
			}
			tinyPoint.y += DIMOBJY;
		}
		tinyPoint.x += DIMOBJX;
	}

	tinyPoint.x = -posDecor.x % DIMOBJX;
	for (i = posDecor.x / DIMOBJX; i < posDecor.x / DIMOBJX + g_viewDim.x / DIMOBJX + 2; i++)
	{
		tinyPoint.y = -posDecor.y % DIMOBJY;
		for (j = posDecor.y / DIMOBJY; j < posDecor.y / DIMOBJY + g_viewDim.y / DIMOBJY + 2; j++)
		{
			if (i >= 0 && i < g_celX && j >= 0 && j < g_celY && GetShownCell(i, j) != -1)
			{
				int num2 = GetShownCell(i, j); // original: m_decor
				if (num2 >= ICON_TEAMSWITCH && num2 < ICON_TEAMSWITCH + NBCUSTOMCOLOR) // not in the original
				{
					DrawBlock(i, j, TeamIsHeld(POINT(i, j)) ? num2 + ICON_TEAMHELD - ICON_TEAMSWITCH : num2, tinyPoint);
				}
				if (num2 == 384 || num2 == 385)
				{
					DrawBlock(i, j, num2, tinyPoint);
				}
			}
			tinyPoint.y += DIMOBJY;
		}
		tinyPoint.x += DIMOBJX;
	}
	CustomDrawBack(posDecor); // not in the original

	if (m_phase == WM_PHASE_BUILD && !LayerHides(LAYER_OBJECTS)) // original: only the first condition
	{
		DrawStarts(posDecor); // not in the original
		for (int i = 3; i >= 0; i--)
		{
			int channel = i > 0 ? CHBLUPI1 - 1 + i : CHBLUPI;
			int icon = m_blupiStartDir[i] == DIR_RIGHT ? 0 : 4;
			POINT startIconPos = m_blupiStartPos[i] - posDecor; // original: 0x404376
			if (g_build.drag == DRAG_OBJECT && g_build.bMoved && i == g_build.start) continue; // not in the original
			m_pPixmap->QuickIcon(channel, icon, startIconPos);
			if (m_bBuildOfficialMissions || m_bBuildBattle) // original: only m_bBuildOfficialMissions
				// original: 0x40439e, x = pos.x + 10 + (i * 8 - 12)
				m_pPixmap->QuickIcon(CHBUTTON, i + 120, POINT(startIconPos.x + 10 + i * 8 - 12, startIconPos.y - 20));
		}
	}

	GravityDraw(posDecor); // not in the original, like the next one
	CoopFillNet();
	if (m_bMulti && m_phase != WM_PHASE_BUILD)
	{
		for (int i = 0; i < MAXCOOP; i++) // original: MAXNETPLAYER, and m_netBlupiPos... in place of g_netBlupi
		{
			NetBlupi* pNet = &g_netBlupi[i];
			if (pNet->icon != -1 && (pNet->icon < 276 || pNet->icon > 284) && pNet->sec != SEC_HIDE)
			{
				POINT blupiIconPos = EmotePos(i, pNet->pos - posDecor); // original: 0x404448, without EmotePos
				GravityFlip(m_pPixmap, pNet->turn, blupiIconPos); // not in the original
				if (pNet->sec == SEC_SHIELDFIRST || (pNet->sec == SEC_SHIELD && HasFirstLook()))
				{
					m_pPixmap->QuickIcon(CHELEMENT, ICON_SHIELDFIRST - 144 + table_first_shield_blupi[m_time / 2 % 4], blupiIconPos + POINT(0, 2));
				}
				else if (pNet->sec == SEC_SHIELD)
				{
					m_pPixmap->QuickIcon(CHELEMENT, table_shield_blupi[m_time / 2 % 16], blupiIconPos - POINT(0, 2));
					m_pPixmap->QuickIcon(CHELEMENT, table_shieldloop[m_time / 2 % 5], blupiIconPos);
				}
				if (pNet->sec == SEC_POWER)
				{
					m_pPixmap->QuickIcon(CHELEMENT, table_magicloop[m_time / 2 % 5], blupiIconPos);
				}
				if (pNet->sec == SEC_CLOUD)
				{
					for (int j = 0; j < 3; j++)
					{
						m_pPixmap->QuickIcon(CHEXPLO, (m_time + i + j) % 6 + 48, blupiIconPos - POINT(34, 34));
					}
				}
				int team = m_pNetwork->m_players[i].team;
				// original: 0x40452b, channel sent by the player (0xd498), recoloured for teams 1..3
				int blupiChannel = pNet->channel;
				if (blupiChannel == CHBLUPI) blupiChannel = GetBlupiChannel(team);
				if (pNet->bSub) SubDraw(m_pPixmap, -1, blupiChannel, pNet->icon, blupiIconPos); // not in the original
				else m_pPixmap->SlimeIcon(blupiChannel, pNet->icon, blupiIconPos, SlimeGetOn(i, blupiChannel, pNet->icon)); // original: QuickIcon
				m_pPixmap->SetFlip(FLIP_NONE); // not in the original, like the next one
				EmoteEffect(i, blupiIconPos);
				if (team < MAXTEAM) m_pPixmap->QuickIcon(CHBUTTON, team + 120, blupiIconPos + POINT(10, -20));
				else m_pPixmap->QuickIcon(CHCOLOR, ICON_COLORMARK + team, blupiIconPos + POINT(10, -20));
			}
		}
	}

	for (i = NBTEAM - 1; i >= (g_bMapEdit ? 0 : 1) && g_bMap; i--) // not in the original
	{
		if (MapHasStart(i)) m_pPixmap->QuickIcon(GetBlupiChannel(i), (m_blupiStartDir[i] == DIR_RIGHT) ? 0 : 4, m_blupiStartPos[i] - posDecor);
	}
	if (m_phase == WM_PHASE_PLAY && !g_bQuiet) CoopDraw(posDecor, FALSE); // not in the original, like the next one. Not in the picture of another level
	if (m_phase == WM_PHASE_PLAY && !g_bMapEdit) GhostDraw(posDecor, FALSE);

	if (m_phase != WM_PHASE_BUILD) m_blupiSec = 0; // original: 0x4045a2
	if (!BlupiIsFront() && m_phase != WM_PHASE_BUILD && !g_bMapEdit) // original: without g_bMapEdit
	{
		BOOL bDrawBlupi = TRUE;
		// original: 0x4045ca, no offset for the jeep
		tinyPoint.x = m_blupiPos.x - posDecor.x;
		tinyPoint.y = m_blupiPos.y - posDecor.y;
		tinyPoint = EmotePos(-1, tinyPoint); // not in the original
		SizeBegin(-1, tinyPoint, m_blupiChannel, m_blupiIcon);
		if (m_blupiShield)
		{
			m_blupiSec = SEC_SHIELD;
			if (HasFirstLook() || (m_blupiShield & SHIELD_FIRST))
			{
				if (m_blupiTimeShield > 25 || m_time % 4 < 2)
				{
					m_pPixmap->QuickIcon(CHELEMENT, ICON_SHIELDFIRST - 144 + table_first_shield_blupi[m_time / 2 % 4], POINT(tinyPoint.x, tinyPoint.y + 2));
				}
			}
			else if (m_blupiTimeShield > 25 || m_time % 4 < 2)
			{
				int num2 = table_shield_blupi[m_time / 2 % 16];
				tinyPoint.y -= 2;
				m_pPixmap->QuickIcon(CHELEMENT, num2, tinyPoint);
				tinyPoint.y += 2;
				num2 = table_shieldloop[m_time / 2 % 5];
				m_pPixmap->QuickIcon(CHELEMENT, num2, tinyPoint);
			}
		}
		else if (m_blupiPower)
		{
			m_blupiSec = SEC_POWER;
			if (m_blupiTimeShield > 25 || m_time % 4 < 2)
			{
				int num2 = table_magicloop[m_time / 2 % 5];
				m_pPixmap->QuickIcon(CHELEMENT, num2, tinyPoint);
			}
		}
		else if (m_blupiCloud)
		{
			m_blupiSec = SEC_CLOUD;
			if (m_blupiTimeShield > 25 || m_time % 4 < 2)
			{
				for (int k = 0; k < 3; k++)
				{
					int num2 = 48 + (m_time + k) % 6;
					pos.x = tinyPoint.x - 34;
					pos.y = tinyPoint.y - 34;
					m_pPixmap->QuickIcon(CHEXPLO, num2, pos);
				}
			}
		}
		else if (m_blupiHide)
		{
			m_blupiSec = SEC_HIDE;
			if (m_blupiTimeShield > 25 || m_time % 4 < 2)
			{
				// original: 0x4052de
				m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xF5, POINT( 0, 0 ), 0, TRUE);
				m_pPixmap->DrawIcon(CHTEMP, GetBlupiChannelActual(), m_blupiIcon, POINT( 0, 0 ), 1, FALSE);
				m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xED, POINT( 0, 0 ), 0, TRUE);
				m_pPixmap->QuickIcon(CHTEMP, 0, tinyPoint);
				bDrawBlupi = FALSE;
			}
		}
		if (bDrawBlupi && m_blupiHelico == VEHICLE_SUB && SubIsIcon(m_blupiIcon)) SubDraw(m_pPixmap, -1, GetBlupiChannelActual(), m_blupiIcon, tinyPoint); // not in the original
		else if (bDrawBlupi) m_pPixmap->SlimeIcon(GetBlupiChannelActual(), m_blupiIcon, tinyPoint, SlimeGetOn(-1, GetBlupiChannelActual(), m_blupiIcon)); // original: 0x404771, QuickIcon
		m_pPixmap->SetFlip(FLIP_NONE); // not in the original, like the next one
		EmoteEffect(-1, tinyPoint);
		SizeEnd();
	}

	int depth = 0; // not in the original: the ones behind the others come first, see buildfree.cpp
	for (i = 0; i < g_nbPlace; i++) if (m_moveObject[i].type != 0) depth = max(depth, ObjectGetDepth(&m_moveObject[i]));
	for (; depth >= 0; depth--)
	{
		for (i = g_nbPlace - 1; i >= 0; i--) // original: 0x404781, from the last entry to the first
		{
			if (ObjectGetDepth(&m_moveObject[i]) != depth || BuildDragHides(i)) continue; // not in the original
			if (m_moveObject[i].type != 0 && m_moveObject[i].posCurrent.x >= posDecor.x - 64 && m_moveObject[i].posCurrent.y >= posDecor.y - 64 && m_moveObject[i].posCurrent.x <= posDecor.x + g_viewDim.x && m_moveObject[i].posCurrent.y <= posDecor.y + g_viewDim.y && (m_moveObject[i].type < 8 || m_moveObject[i].type > 11) && (m_moveObject[i].type < 90 || m_moveObject[i].type > 95) && (m_moveObject[i].type < 98 || m_moveObject[i].type > 100) && m_moveObject[i].type != 53 && m_moveObject[i].type != 1 && m_moveObject[i].type != 47 && m_moveObject[i].type != 48 && !CustomIsBack(m_moveObject[i].type) && !SubIs(&m_moveObject[i]))
			{
				tinyPoint.x = m_moveObject[i].posCurrent.x - posDecor.x;
				tinyPoint.y = m_moveObject[i].posCurrent.y - posDecor.y;
				if (m_moveObject[i].type == TYPE_BULLDOZER || m_moveObject[i].type == TYPE_BLUPIHELICO || m_moveObject[i].type == TYPE_BLUPITANK)
				{
					tinyPoint.x += 2;
					tinyPoint.y += BLUPIOFFY;
				}
				if (m_moveObject[i].type == TYPE_CREATURE)
				{
					tinyPoint.y += BLUPIOFFY;
				}
				// get the winphone opacity stuff out of here
				int channel = m_moveObject[i].channel;
				// not in the original: his own bombs have the color of Blupi (in the editor, they are those of the teams)
				if (m_phase != WM_PHASE_BUILD && IsBombePerso(m_moveObject[i].type) && !m_bMulti) channel = ShareIsForeign(i) ? GetBlupiChannel(ShareGetColor(i)) : GetChannelColor(channel);
				if (m_moveObject[i].type >= TYPE_BOMBEDUO1 && m_moveObject[i].type <= TYPE_BOMBEDUO4) BattleDrawBomb(i, tinyPoint);
				else CustomDraw(i, channel, tinyPoint); // original: QuickIcon
				// original: 0x404876, nothing more is drawn here for TYPE_DRINK
				// original: 0x404885, the marker is also drawn outside the play phase
				if ((m_bDrawSecret || m_phase != WM_PHASE_PLAY) && m_moveObject[i].type == TYPE_CAISSE && m_moveObject[i].icon != 32 && m_moveObject[i].icon != 33 && m_moveObject[i].icon != 34 && m_moveObject[i].icon != ICON_HEAVY)
				{
					m_pPixmap->QuickIcon(1, 214, tinyPoint);
				}
			}
		}
	}
	tinyPoint.x = -posDecor.x % 64;
	for (i = posDecor.x / 64; i < posDecor.x / 64 + g_viewDim.x / 64 + 2; i++)
	{
		tinyPoint.y = 0 - posDecor.y % 64;
		for (j = posDecor.y / 64; j < posDecor.y / 64 + g_viewDim.y / 64 + 2; j++)
		{
			if (i >= 0 && i < g_celX && j >= 0 && j < g_celY && GetShownCell(i, j) != -1)
			{
				int num2 = GetShownCell(i, j); // original: m_decor
				pos.x = tinyPoint.x;
				pos.y = tinyPoint.y;
				if ((num2 >= 107 && num2 <= 109) || num2 == 157)
				{
					pos.y -= 7;
				}
				if (num2 == 211)
				{
					num2 = table_ressort[(m_time / 2 + i * 7) % 8];
				}
				if (num2 == 214 && !m_bDrawSecret && m_phase == WM_PHASE_PLAY) // original: 0x4049c4
				{
					num2 = -1;
				}
				if (num2 == 364)
				{
					pos.y -= 2;
				}
				if (WaterGetColor(num2) != -1) num2 = 91; // not in the original, like the next one: this water comes later too
				if (num2 >= ICON_TEAMSWITCH && num2 < ICON_TEAMSWITCH + NBCUSTOMCOLOR) num2 = 384;	// and these are already there
				if (GravityIsMachine(num2) && num2 == m_decor[i][j].icon && !(CellGetPaint(&m_decor[i][j]) & PAINT_GHOST) && !g_bMap) num2 = GravityGetPicture(num2, m_time); // not in the original, like the next one
				if (num2 >= ICON_SPRINGDOWN && num2 <= ICON_SPRINGSIDE + 1 && (m_time / 2 + i * 7) % 4 != 2) num2 = ICON_SPRINGMOVE + (num2 - ICON_SPRINGDOWN) * 2 + ((m_time / 2 + i * 7) % 4 == 0);
				if (num2 >= ICON_ONEWAY && num2 < ICON_ONEWAY + NBONEWAY && num2 == m_decor[i][j].icon) num2 = OneWayGetPicture(num2, i, j);
				switch (num2)
				{
				default:
					DrawBlock(i, j, num2, pos);
					break;
				case 68:
				case CEL_LAVAFIRST:
				case 91:
				case 92:
				case 110:
				case 111:
				case 112:
				case 113:
				case 114:
				case 115:
				case 116:
				case 117:
				case 118:
				case 119:
				case 120:
				case 121:
				case 122:
				case 123:
				case 124:
				case 125:
				case 126:
				case 127:
				case 128:
				case 129:
				case 130:
				case 131:
				case 132:
				case 133:
				case 134:
				case 135:
				case 136:
				case 137:
				case 305:
				case ICON_LIGHTNINGMORE + 1: // not in the original, like the next two
				case ICON_LIGHTNINGMORE + 3:
				case ICON_LIGHTNINGMORE + 5:
				case 317:
				case 324:
				case ICON_FIELD: // not in the original, like the next one
				case ICON_FIELDOFF:
				case 373:
				case 378:
				case 384:
				case 385:
				case 404:
				case 410:
					break;
				}
			}
			tinyPoint.y += DIMOBJY;
		}
		tinyPoint.x += DIMOBJX;
	}
	if (m_phase == WM_PHASE_BUILD && !LayerHides(LAYER_OBJECTS)) BuildDrawPaths(posDecor); // not in the original
	for (int num3 = 0; num3 < g_nbPlace; num3++)
	{
		if ((m_moveObject[num3].type == TYPE_ASCENSEUR ||
			m_moveObject[num3].type == TYPE_ASCENSEURs ||
			m_moveObject[num3].type == TYPE_ASCENSEURsi) &&
			!BuildDragHides(num3) && // not in the original
			m_moveObject[num3].posCurrent.x >= posDecor.x - DIMOBJX &&
			m_moveObject[num3].posCurrent.y >= posDecor.y - DIMOBJY &&
			m_moveObject[num3].posCurrent.x <= posDecor.x + g_viewDim.x &&
			m_moveObject[num3].posCurrent.y <= posDecor.y + g_viewDim.y)
		{
			tinyPoint.x = 0 + m_moveObject[num3].posCurrent.x - posDecor.x;
			tinyPoint.y = 0 + m_moveObject[num3].posCurrent.y - posDecor.y;
			m_pPixmap->PaintIcon(ObjectGetChannel(&m_moveObject[num3]), ObjectGetIcon(&m_moveObject[num3]), tinyPoint, ObjectGetPaint(&m_moveObject[num3])); // original: QuickIcon
		}
		// original: 0x404afc, end (31) and start (30) markers of moving objects in the editor
		// original: the types are here, now see IsMovingType. Now other ones can also have a way.
		if (m_phase == WM_PHASE_BUILD && m_moveObject[num3].type != 0 && ObjectIsMoving(&m_moveObject[num3]) && !LayerHides(LAYER_OBJECTS))
		{
			POINT start, end; // original: posStart and posEnd
			BuildGetEnds(num3, &start, &end);
			if (end.x >= posDecor.x - DIMOBJX &&
				end.y >= posDecor.y - DIMOBJY &&
				end.x <= posDecor.x + g_viewDim.x &&
				end.y <= posDecor.y + g_viewDim.y)
			{
				m_pPixmap->QuickIcon(CHOBJECT, 31, end - posDecor);
			}
			if (start.x >= posDecor.x - DIMOBJX &&
				start.y >= posDecor.y - DIMOBJY &&
				start.x <= posDecor.x + g_viewDim.x &&
				start.y <= posDecor.y + g_viewDim.y)
			{
				m_pPixmap->QuickIcon(CHOBJECT, 30, start - posDecor);
			}
		}
	}
	tinyPoint.x = 0 - posDecor.x % DIMOBJX;
	for (i = posDecor.x / DIMOBJX; i < posDecor.x / DIMOBJX + g_viewDim.x / DIMOBJX + 2; i++)
	{
		tinyPoint.y = 0 - posDecor.y % DIMOBJY;
		for (j = posDecor.y / DIMOBJY; j < posDecor.y / DIMOBJY + g_viewDim.y / DIMOBJY + 2; j++)
		{
			if (i >= 0 && i < g_celX && j >= 0 && j < g_celY && GetShownCell(i, j) != -1)
			{
				int num2 = GetShownCell(i, j); // original: m_decor
				pos = tinyPoint;
				if (num2 == CEL_LAVAFIRST && HasFirstGame()) // not in the original
				{
					num2 = ICON_LAVAFIRST + (i * 13 + j * 7 + m_time / 3) % 5;
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 68 || num2 == CEL_LAVAFIRST)
				{
					num2 = HasFirstLook() ? table_first_decor_lave[(i * 13 + j * 7 + m_time / 3) % 5] : table_decor_lave[(i * 13 + j * 7 + m_time / 3) % 8]; // original: 0x404cd9
					DrawBlock(i, j, num2, pos);
				}
				if (FieldIs(num2)) FieldDraw(i, j, pos); // not in the original
				if (num2 == 373)
				{
					num2 = ((!m_blupiFocus) ? table_decor_piege2[(i * 13 + j * 7 + m_time / 2) % 4] : table_decor_piege1[(i * 13 + j * 7 + m_time / 4) % 16]);
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 404 || num2 == 410)
				{
					num2 = g_bMap ? 404 : table_decor_goutte[(i * 13 + j * 7 + m_time / 2) % 48]; // original: without g_bMap
					pos.y -= 9;
					DrawBlock(i, j, num2, pos);
					if (m_decor[i][j].icon == -1) {} // not in the original: nobody touches it
					else if (num2 >= 404 && num2 <= 407)
					{
						m_decor[i][j].icon = 404;
					}
					else
					{
						m_decor[i][j].icon = 410;
					}
				}
				if (num2 == 317)
				{
					num2 = table_decor_ecraseur[m_time / 3 % 10];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 378)
				{
					num2 = table_decor_scie[(i * 13 + j * 7 + m_time / 1) % 6];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 324)
				{
					num2 = table_decor_temp[m_time / 4 % 20];
					DrawBlock(i, j, num2, pos);
				}
				if (WaterGetColor(num2) != -1) // not in the original
				{
					DrawBlock(i, j, WaterGetPicture(num2, i * 13 + j * 7 + m_time / 3), pos);
				}
				if (num2 == 92)
				{
					num2 = table_decor_eau1[(i * 13 + j * 7 + m_time / 3) % 4]; // original: 0x404eaf
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 91)
				{
					num2 = table_decor_eau2[(i * 13 + j * 7 + m_time / 3) % 4]; // original: 0x404ef6
					DrawBlock(i, j, num2, pos);
				}
				if (LightningIs(num2) && (g_bMap || BlitzActif(POINT( i, j )))) // original: 305, without g_bMap
				{
					num2 = LightningGetPicture(num2, (m_time + i * 13 + j * 7) % 50); // original: 0x404f55
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 110)
				{
					num2 = table_decor_ventg[m_time / 1 % 4];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 114)
				{
					num2 = table_decor_ventd[m_time / 1 % 4];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 118)
				{
					num2 = table_decor_venth[m_time / 1 % 4];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 122)
				{
					num2 = table_decor_ventb[m_time / 1 % 4];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 126)
				{
					num2 = table_decor_ventillog[m_time / 2 % 3];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 129)
				{
					num2 = table_decor_ventillod[m_time / 2 % 3];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 132)
				{
					num2 = table_decor_ventilloh[m_time / 2 % 3];
					DrawBlock(i, j, num2, pos);
				}
				if (num2 == 135)
				{
					num2 = table_decor_ventillob[m_time / 2 % 3];
					DrawBlock(i, j, num2, pos);
				}
			}
			tinyPoint.y += DIMOBJY;
		}
		tinyPoint.x += DIMOBJX;
	}
	GhostDrawFrames(posDecor); // not in the original, like the next ones
	if (!LayerHides(LAYER_OBJECTS)) FishDrawEyes(posDecor);
	if (!LayerHides(LAYER_OBJECTS)) AirDraw(posDecor);
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type != 0 &&
			!LayerHides(LAYER_OBJECTS) && // not in the original
			m_moveObject[i].posCurrent.x >= posDecor.x - DIMOBJX &&
			m_moveObject[i].posCurrent.y >= posDecor.y - DIMOBJY &&
			m_moveObject[i].posCurrent.x <= posDecor.x + g_viewDim.x &&
			m_moveObject[i].posCurrent.y <= posDecor.y + g_viewDim.y &&
			((m_moveObject[i].type >= TYPE_EXPLO1 && m_moveObject[i].type <= TYPE_EXPLO4) || // original: 0x403fa0, types 8..11
			(m_moveObject[i].type >= TYPE_EXPLO5 && m_moveObject[i].type <= TYPE_EXPLO10) ||
			(m_moveObject[i].type >= TYPE_SPLOUTCH1 && m_moveObject[i].type <= TYPE_SPLOUTCH3) ||
			m_moveObject[i].type == TYPE_TENTACULE))
		{
			tinyPoint = m_moveObject[i].posCurrent - posDecor;
			CustomDraw(i, m_moveObject[i].channel, tinyPoint); // original: QuickIcon
		}
#ifdef _DEBUG // object index and type labels, debug builds only
		if (m_moveObject[i].posCurrent.x >= posDecor.x - 64 && m_moveObject[i].posCurrent.y >= posDecor.y - 64 && m_moveObject[i].posCurrent.x <= posDecor.x + g_viewDim.x && m_moveObject[i].posCurrent.y <= posDecor.y + g_viewDim.y)
		{
			char str[50];
			sprintf(str, "[%d]: %d", i, m_moveObject[i].type);
			DrawText(m_pPixmap, m_moveObject[i].posCurrent - posDecor, str, FONTLITTLE);
		}
#endif
	}
	if (m_phase == WM_PHASE_PLAY && !g_bQuiet) CoopDraw(posDecor, TRUE); // not in the original, like the next one
	if (m_phase == WM_PHASE_PLAY && !g_bMapEdit) GhostDraw(posDecor, TRUE);
	if (BlupiIsFront() && m_phase != WM_PHASE_BUILD && !g_bMapEdit) // original: 0x4051f3, without g_bMapEdit
	{
		tinyPoint = EmotePos(-1, m_blupiPos - posDecor);
		SizeBegin(-1, tinyPoint, m_blupiChannel, m_blupiIcon);
		m_pPixmap->SlimeIcon(GetBlupiChannelActual(), m_blupiIcon, tinyPoint, SlimeGetOn(-1, GetBlupiChannelActual(), m_blupiIcon));
		m_pPixmap->SetFlip(FLIP_NONE);
		EmoteEffect(-1, tinyPoint);
		SizeEnd();
	}
	if (GetViewShrink() != 1) ViewDrawEdges(posDecor); // not in the original
	if (!g_bMap) DrawInfo(); // original: always
	if (m_phase == WM_PHASE_PLAY) AngelDraw(posDecor); // not in the original
	VoyageDraw();
	m_pPixmap->SetClipping(lastClip); // original: 0x405244
	g_bPictureDraw = g_bPictureNew = FALSE;
	if (g_stepClock == 0 && (g_bPictureWait || !CoopIsPlaying()) && !RecIsSolo()) // with others, the level can stand still
	{
		BOOL bSolo = SoloPicture(FALSE);
		PictureEnd();
		if (bSolo) SoloPictureDone();
	}
}

void CDecor::DrawInfo()
{
	POINT pos;
	char text[100];
	int i, x, y, icon;

	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		// HudBegin, HudPos: not in the original, they change nothing with the original view
		m_pPixmap->HudBegin();
		CustomDrawInfo(); // not in the original, like the next ones
		if (m_phase == WM_PHASE_PLAY) CoopDrawNames();
		if (m_phase == WM_PHASE_PLAY) WatchDraw();
		FreeDraw();
		if (m_phase == WM_PHASE_PLAY) EmoteDraw();
		pos = HudPos(10, (CoopIsReplay() && m_bDemoPlay) ? 10 + DIMTEXTY : 10); // original: 10, where "Demo" is in a demo
		for (i = 0; i < MAXNOTIF; i++) {
			if (m_notifText[i][0] != '\0' && !VideoHidesNames()) {
				DrawText(m_pPixmap, pos, m_notifText[i], FONTWHITE);
			}
			pos.y += DIMTEXTY;
		}

		if (m_nbVies > 0 && !CoopIsTogether()) { // together, the lives are not counted
			for (int i = 0; i < m_nbVies; i++) {
				m_pPixmap->QuickIcon(GetChannelColor(GetBlupiChannelStandard()), 48, HudPos((HasFirstRules() ? -5 : -15) + i * 16, 417));
			}
		}

		if (m_blupiBullet > 0) {
			pos = HudPos(HasFirstRules() ? 420 : 398, 442);
			for (int i = 0; i < m_blupiBullet; i++) {
				m_pPixmap->SlimeIcon(CHELEMENT, 176, pos, SlimeGetShot()); // original: QuickIcon
				pos.x += HasFirstRules() ? 6 : 4;
			}
		}

		if (m_blupiPerso > 0) {
			pos = HudPos(HasFirstRules() ? 520 : 465, 438);
			GetIconPerso(&x, &icon);
			m_pPixmap->QuickIcon(x, icon, pos);
			sprintf(text, "= %d", m_blupiPerso);
			DrawText(m_pPixmap, POINT( pos.x + 32, pos.y + 14 ), text, FONTWHITE);
		}

		if (m_blupiDynamite > 0) {
			m_pPixmap->QuickIcon(CHELEMENT, 252, HudPos(505, 414));
		}

		if (m_blupiCle & CLE_RED) {
			m_pPixmap->QuickIcon(CHELEMENT, 215, HudPos(520, 418));
		}

		if (m_blupiCle & CLE_GREEN) {
			m_pPixmap->QuickIcon(CHELEMENT, 222, HudPos(530, 418));
		}

		if (m_blupiCle & CLE_BLUE) {
			m_pPixmap->QuickIcon(CHELEMENT, 229, HudPos(540, 418));
		}

		for (int i = NBKEYUSUAL; i < NBKEY; i++) { // not in the original
			if (!(m_blupiCle & 1 << i)) continue;
			icon = KeyGetIcon(i, &x);
			m_pPixmap->QuickIcon(x, icon, HudPos(KeyGetPlace(i).x, KeyGetPlace(i).y));
		}

		if (((m_mission != 1 && m_mission % 10 != 0) || m_bPrivate) && !(m_totalTresor == 0 && HubIsHere())) // not in the hubs of the player either
		{
			sprintf(text, "%d/%d", m_nbTresor, m_totalTresor);
			DrawText(m_pPixmap, HudPos(590, 452), text, FONTWHITE);
		}

		m_jauges[JAUGE_AIR].SetPos(POINT(HasFirstRules() ? 184 : 169, 450));
		m_jauges[JAUGE_POWER].SetPos(POINT(HasFirstRules() ? 312 : 295, 450));
		for (i = 0; i < 2; i++)
		{
			if (!m_jauges[i].GetHide()) m_jauges[i].Draw();
		}

		if (m_mission == 10 && m_phase == WM_PHASE_PLAY && !m_bPrivate && !CoopIsWatching())
		{
			if (m_nbTresor == 0 && m_blupiPos.x > 212) m_blupiPos.x = 212;
			if (m_nbTresor == 1 && m_blupiPos.x > 788) m_blupiPos.x = 788;
			
			POINT cel = { (m_blupiPos.x + DIMBLUPIX / 2) / DIMOBJX, (m_blupiPos.y + DIMBLUPIY / 2) / DIMOBJY };
			for (i = 0; table_tutorial[i * 6 + 0] != -1; i++)
			{
				if (cel.x >= table_tutorial[i * 6 + 0] &&
					cel.x <= table_tutorial[i * 6 + 1] &&
					cel.y >= table_tutorial[i * 6 + 2] &&
					cel.y <= table_tutorial[i * 6 + 3])
				{
					if (table_tutorial[i * 6 + 4] == -1 || table_tutorial[i * 6 + 4] == m_nbTresor)
					{
						if (m_bJoystick)
						{
							LoadString(table_tutorial[i * 6 + 5] + 100, text, 100);
						}
						else
						{
							LoadString(table_tutorial[i * 6 + 5], text, 100);
						}
						KeysFix(text); // not in the original
						DrawTextCenter(m_pPixmap, HudPos(360, 460), text);
						break;
					}
				}
			}
		}
		m_pPixmap->HudEnd();
	}
	POINT iPos;
	if (m_phase == WM_PHASE_BUILD)
	{
		if (PickIsOn()) PickSee(m_pPixmap); // not in the original, like CustomDrawInfo
		m_pPixmap->HudBegin();
		if (!LayerHides(LAYER_OBJECTS)) CustomDrawInfo();
		m_pPixmap->HudEnd();
		TraceDraw(); // not in the original
		if (!BuildDraw() && m_posCelHili.x != -1) // original: without BuildDraw
		{
			pos.x = POSDRAWX + m_posCelHili.x * DIMOBJX - GetPosView().x;
			pos.y = POSDRAWY + m_posCelHili.y * DIMOBJY - GetPosView().y;
			if (BuildHasSnap()) pos = BuildSnap(g_build.mouse, BuildGetGrid()) - GetPosView(); // not in the original
			icon = 0;
			if (m_liftEnd != -1) icon = 31;

			for (x = 0; x < m_dimCelHili.x; x++)
			{
				for (y = 0; y < m_dimCelHili.y; y++)
				{
					iPos.x = pos.x + x * DIMOBJX;
					iPos.y = pos.y + y * DIMOBJY;
					if (GetViewShrink() != 1) m_pPixmap->DrawFrame(RECT(iPos.x, iPos.y, iPos.x + DIMOBJX, iPos.y + DIMOBJY), RGB(255, 40, 40)); // not in the original: the lines of the icon would be too thin
					else m_pPixmap->QuickIcon(CHOBJECT, icon, iPos); // original: 0x405340
				}
			}
		}
		if (m_phase == WM_PHASE_BUILD && !StatusIsOn() && (!BuildIsMenu() || g_build.panel >= PANEL_TOOLS)) // again??? original: only the first condition
		{
			LoadString(0x66, text, 100);
			m_pPixmap->HudBegin();
			DrawText(m_pPixmap, HudPos(200, 460), text, FONTGOLD);
			char format[100]; // not in the original: how many objects there are
			pos = HudPos(200 + GetTextWidth(text) + 20, 460);
			LoadString(TX_BUILDCOUNT, format, 100);
			i = BuildCount();
			sprintf(text, format, i);
			if (JointIsHere() && !JointIsLarge()) sprintf(text + strlen(text), "/%d", OLDOBJECT);
			DrawText(m_pPixmap, pos, text, FONTWHITE);
			m_pPixmap->HudEnd();
		}
	}
	if (m_phase == WM_PHASE_PLAYTEST)
	{
		LoadString(0x67, text, 100);
		m_pPixmap->HudBegin();
		DrawText(m_pPixmap, HudPos(200, 460), text, FONTGOLD);
		m_pPixmap->HudEnd();
	}
}

// Not in the original: the sway after the sting of a wasp follows the speed of the game, so that it does
// not go on when the sting is over. Returns how far it has gone in table_decor_action since the beginning of this step
// (STEPONE for a place), clock is how much of its time is over. The other shakes always go to the next place, like
// everything in the original.

static int GetShakeWay(int action, int clock)
{
	return (action == DECOR_BALLOON) ? StepLevel(clock) : clock;
}

// Not in the original: returns where a shake has moved the picture. It goes from one place of table_decor_action
// (pTable, with total places) to the next one, and phase is where it was at the beginning of the step; the pictures
// between two steps show it on its way.

static POINT GetShake(int* pTable, int phase, int total, int way)
{
	POINT	place[2] = { { 0, 0 }, { 0, 0 } };
	int		i, n;

	// Counted from the place before the first one, where the picture has not moved yet.
	phase += way / STEPONE;
	way %= STEPONE;
	for (i = 0; i < 2; i++)
	{
		n = phase - 1 + i;
		if (n < 0 || n >= total) continue;
		place[i].x = 3 * pTable[n * 2];
		place[i].y = 3 * pTable[n * 2 + 1];
	}
	place[0].x += (place[1].x - place[0].x) * way / STEPONE;
	place[0].y += (place[1].y - place[0].y) * way / STEPONE;
	return place[0];
}

POINT CDecor::DecorNextAction()
{
	int num = 0;
	if (m_decorAction == 0 || m_bPause)
	{
		return GetPosView();
	}
	POINT posDecor = GetPosView();
	while (table_decor_action[num] != 0)
	{
		if (m_decorAction == table_decor_action[num])
		{
			// original: only m_decorPhase < table_decor_action[num + 1], and always 3 * the place of m_decorPhase
			if (m_decorPhase < table_decor_action[num + 1] ||
				(m_decorPhase == table_decor_action[num + 1] && g_levelClock != 0))
			{
				POINT shake = GetShake(&table_decor_action[num + 2], m_decorPhase, table_decor_action[num + 1], GetShakeWay(m_decorAction, g_levelClock == 0 ? STEPONE : g_levelClock)); // 0: the step is finished

				posDecor.x += shake.x;
				posDecor.y += shake.y;
				int num2;
				if (m_dimDecor.x == 0)
				{
					num2 = 0;
				}
				else
				{
					num2 = DIMOBJX * g_celX - g_viewDim.x;
				}
				if (posDecor.x < 0)
				{
					posDecor.x = 0;
				}
				if (posDecor.x > num2)
				{
					posDecor.x = num2;
				}
				if (m_dimDecor.y == 0)
				{
					num2 = 0;
				}
				else
				{
					num2 = DIMOBJY * g_celY - g_viewDim.y;
				}
				if (posDecor.y < 0)
				{
					posDecor.y = 0;
				}
				if (posDecor.y > num2)
				{
					posDecor.y = num2;
				}
				break;
			}
			break;
		}
		else
		{
			num += 2 + table_decor_action[num + 1] * 2;
		}
	}
	return posDecor;
}

// Not in the original: the part of DecorNextAction that is for the next step.

void CDecor::DecorEndAction()
{
	int num = 0;

	if (m_decorAction == 0 || m_bPause) return;
	if (m_decorAction == DECOR_BALLOON && !m_blupiBalloon)
	{
		m_decorAction = 0; // the sting is over, whatever has ended it
		return;
	}
	while (table_decor_action[num] != 0)
	{
		if (m_decorAction == table_decor_action[num])
		{
			if (m_decorPhase < table_decor_action[num + 1]) m_decorPhase += GetShakeWay(m_decorAction, STEPONE) / STEPONE;
			else m_decorAction = 0;
			return;
		}
		num += 2 + table_decor_action[num + 1] * 2;
	}
}

// Action lorsqu'une touche est pressée ou relâchée 

void CDecor::KeyChange(int keyPress)
{
	m_keyPress = keyPress;

	if (m_blupiInvert)
	{
		if (keyPress & KEY_LEFT)
		{
			m_keyPress &= ~KEY_LEFT;
			m_keyPress |= KEY_RIGHT;
		}
		if (keyPress & KEY_RIGHT)
		{
			m_keyPress &= ~KEY_RIGHT;
			m_keyPress |= KEY_LEFT;
		}
	}
}

void CDecor::SetJoystickEnable(BOOL bJoystick)
{
	m_bJoystick = bJoystick;
}

void CDecor::SetDemoPlay(BOOL param)
{
	m_bDemoPlay = param;
	CheatsDemo(param); // not in the original
}

void CDecor::PlaySound(int sound, POINT pos, BOOL bLocal)
{
	if (EmoteHush(sound)) return; // not in the original, like the next one
	pos = GravityPlace(pos);
	if (!bLocal) ShareSound(sound, pos); // original: NetPlaySound

	if (!g_bQuiet) m_pSound->PlayImage(sound, GetPosSound(pos), -1, bLocal); // original: 0x405b64, a local sound is played in a loop

	if (sound == SOUND_HELICOHIGH) m_bHelicoMarch = TRUE;
	if (sound == SOUND_HELICOLOW) m_bHelicoStop = TRUE;
	if (sound == SOUND_JEEPHIGH) m_bJeepMarch = TRUE;
	if (sound == SOUND_JEEPLOW) m_bJeepStop = TRUE;
}

void CDecor::PlaySound(int sound, POINT pos)
{
	PlaySound(sound, pos, FALSE);
}

void CDecor::StopSound(int sound)
{
	if (!g_bQuiet) m_pSound->StopSound(sound);
	ShareStopSound(sound); // not in the original

	switch (sound) {
	case SOUND_HELICOHIGH:
		m_bHelicoMarch = FALSE;
		break;
	case SOUND_HELICOLOW:
		m_bHelicoStop = FALSE;
		break;
	case SOUND_JEEPHIGH:
		m_bJeepMarch = FALSE;
		break;
	case SOUND_JEEPLOW:
		m_bJeepStop = FALSE;
		break;
	}
}

void CDecor::AdaptMotorVehicleSound(POINT pos)
{
	POINT blupiPos = GetPosSound(pos);

	// original: 0x405c00, only volume and pan are adapted, the sounds are not restarted
	if (m_bHelicoMarch && !g_bQuiet) m_pSound->PosImage(SOUND_HELICOHIGH, blupiPos);
	if (m_bHelicoStop && !g_bQuiet) m_pSound->PosImage(SOUND_HELICOLOW, blupiPos);
	if (m_bJeepMarch && !g_bQuiet) m_pSound->PosImage(SOUND_JEEPHIGH, blupiPos);
	if (m_bJeepStop && !g_bQuiet) m_pSound->PosImage(SOUND_JEEPLOW, blupiPos);
}

void CDecor::ChangePhase(int phase)
{
	m_phase = phase;

	if (phase == WM_PHASE_PLAY || phase == WM_PHASE_PLAYTEST) {
		int channel = -1;
		if (m_bHelicoMarch) channel = SOUND_HELICOHIGH;
		if (m_bHelicoStop) channel = SOUND_HELICOLOW;
		if (m_bJeepMarch) channel = SOUND_JEEPHIGH;
		if (m_bJeepStop) channel = SOUND_JEEPLOW;
		if (channel != -1 && !g_bQuiet) m_pSound->PlayImage(channel, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1, TRUE); // original: 0x405d38
	}
	else {
		if (m_bHelicoMarch && !g_bQuiet) m_pSound->StopSound(SOUND_HELICOHIGH);
		if (m_bHelicoStop && !g_bQuiet) m_pSound->StopSound(SOUND_HELICOLOW);
		if (m_bJeepMarch && !g_bQuiet) m_pSound->StopSound(SOUND_JEEPHIGH);
		if (m_bJeepStop && !g_bQuiet) m_pSound->StopSound(SOUND_JEEPLOW);
		m_pSound->StopAllOther(FALSE); // not in the original: the level is over
	}
}

int CDecor::GetRegion()
{
	return m_region;
}

void CDecor::SetRegion(int region)
{
	m_region = region;
}

int CDecor::GetMusic()
{
	return m_music;
}

void CDecor::SetMusic(int music)
{
	m_music = music;
	m_tune = 0; // not in the original
}

// Not in the original.

int CDecor::GetTune()
{
	return TuneIs(m_tune) ? m_tune : m_music;
}

void CDecor::SetTune(int tune)
{
	m_tune = tune;
}

DWORD CDecor::GetLevelNumber()
{
	return m_levelNumber;
}

void CDecor::SetLevelNumber(DWORD number)
{
	m_levelNumber = number;
}

const char* CDecor::GetMaker()
{
	return m_maker;
}

void CDecor::SetMaker(const char* pName)
{
	strncpy(m_maker, pName, sizeof(m_maker) - 1);
	m_maker[sizeof(m_maker) - 1] = 0;
}

// For what makes another level of it, but shows the same place of it afterwards.

POINT CDecor::GetCamera()
{
	return m_posDecor;
}

void CDecor::SetCamera(POINT pos)
{
	m_posDecor = pos;
}

POINT CDecor::GetDim()
{
	return m_dimDecor;
}

void CDecor::SetDim(POINT dim)
{
	m_dimDecor = dim;
}

int CDecor::GetNbVies()
{
	return m_nbVies;
}

void CDecor::SetNbVies(int nbVies)
{
	m_nbVies = min(nbVies, MAXLIVES); // original: nbVies
}

BOOL CDecor::GetPause()
{
	return m_bPause;
}

void CDecor::ChangePause(BOOL bPause)
{
	m_bPause = bPause;
}

void CDecor::GetDoors(BYTE* doors)
{
	for (int i = 0; i < 200; i++)
	{
		doors[i] = m_doors[i];
	}
}

void CDecor::SetDoors(BYTE* doors)
{
	for (int i = 0; i < 200; i++)
	{
		m_doors[i] = doors[i];
	}
}

void CDecor::SetAllMissions(BOOL bAllMissions)
{
	m_bCheatDoors = bAllMissions;
	if (bAllMissions && HubIsHere()) HubOpenAll(); // not in the original
	AdaptDoors(m_bPrivate, m_mission);
}

void CDecor::CheatAction(int cheat)
{
	MoveObject* mob;
	int i, sound;

	switch (cheat)
	{
	case 2: // cleanall
		for (i = 0; i < g_nbPlace; i++)
		{
			mob = &m_moveObject[i];
			switch (mob->type)
			{
			case TYPE_BOMBEDOWN:
			case TYPE_BOMBEUP:
			case TYPE_BOMBEFOLLOW1:
			case TYPE_BOMBEFOLLOW2:
			case TYPE_BULLDOZER:
			case TYPE_BOMBEMOVE:
			case TYPE_POISSON:
			case TYPE_OISEAU:
			case TYPE_GUEPE:
			case TYPE_CREATURE:
			case TYPE_BLUPIHELICO:
			case TYPE_BLUPITANK:
			case TYPE_BOMBELEFT: // not in the original, like the next ones
			case TYPE_BOMBERIGHT:
			case TYPE_SAWMOVE:
			case TYPE_NESTBIRD:
			case TYPE_NESTWASP:
			case TYPE_CANNON:
				sound = BombGetSound(BombGetKind(mob), FALSE); // not in the original
				m_decorAction = 1;
				m_decorPhase = 0;
				mob->type = TYPE_EXPLO1;
				mob->phase = 0;
				mob->posCurrent.x -= 34;
				mob->posCurrent.y -= 34;
				mob->posStart = mob->posCurrent;
				mob->posEnd = mob->posCurrent;
				MoveObjectStepIcon(i);
				PlaySound(sound, mob->posCurrent, FALSE); // original: SOUND_BOUM
			}
		}
		break;
	case 6: // funskate
		m_blupiAir = FALSE;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = TRUE;
		m_blupiNage = FALSE;
		m_blupiSurf = FALSE;
		m_blupiVent = FALSE;
		m_blupiSuspend = FALSE;
		StopVehicleSound();
		break;
	case 7: // givecopter
		m_slimeRide = 0; // not in the original
		m_blupiAir = FALSE;
		m_blupiHelico = TRUE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		m_blupiNage = FALSE;
		m_blupiSurf = FALSE;
		m_blupiVent = FALSE;
		m_blupiSuspend = FALSE;
		StopVehicleSound();
		PlaySound(SOUND_HELICOSTART, m_blupiPos, FALSE);
		PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
		break;
	case 8: // jeepdrive
		m_blupiAir = FALSE;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = TRUE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		m_blupiNage = FALSE;
		m_blupiSurf = FALSE;
		m_blupiVent = FALSE;
		m_blupiSuspend = FALSE;
		m_blupiCloud = FALSE; // original: 0x4095f0, cheat 8
		m_blupiHide = FALSE;
		StopVehicleSound();
		PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
		break;
	case 9: // alltreasure
		for (i = 0; i < g_nbPlace; i++)
		{
			if (m_moveObject[i].type == TYPE_TRESOR)
			{
				ChestTakeOthers(i); // not in the original
				m_moveObject[i].type = 0;
				m_nbTresor++;
				OpenDoorsTresor();
				PlaySound(SOUND_TRESOR, m_moveObject[i].posCurrent, FALSE);
			}
		}
		break;
	case 10: // endgoal
		for (i = 0; i < g_nbPlace; i++)
		{
			mob = &m_moveObject[i];
			if (mob->type == TYPE_GOAL || mob->type == TYPE_CLE)
			{
				m_blupiPos = mob->posCurrent;
				if (m_nbTresor >= m_totalTresor && ShareIsGoalForAll()) // not in the original
				{
					GoalWait(i, TRUE);
					break;
				}
				if (m_nbTresor >= m_totalTresor)
				{
					if (mob->type == TYPE_CLE)
					{
						m_bFoundCle = TRUE;
					}
					StopVehicleSound();
					PlaySound(SOUND_ENDOK, mob->posCurrent, FALSE);
					m_blupiAction = ACTION_WIN;
					m_blupiPhase = 0;
					m_blupiFocus = FALSE;
					m_blupiFront = TRUE;
					m_blupiAir = FALSE;
					m_blupiHelico = FALSE;
					m_blupiOver = FALSE;
					m_blupiJeep = FALSE; // original: 0x4095f0, cheat 10
					m_blupiTank = FALSE;
					m_blupiSkate = FALSE;
					m_blupiNage = FALSE;
					m_blupiSurf = FALSE;
					m_blupiVent = FALSE;
					m_blupiSuspend = FALSE;
					m_blupiShield = FALSE;
					m_blupiPower = FALSE;
					m_blupiCloud = FALSE;
					m_blupiHide = FALSE;
					m_blupiInvert = FALSE;
					m_blupiBalloon = FALSE;
					m_blupiEcrase = FALSE;
				}
				else
				{
					PlaySound(SOUND_ENDKO, mob->posCurrent, FALSE);
				}
				m_goalPhase = 50;
				break; // not in the original, where there was only one
			}
		}
		break;
	case 12: // roundshield
		PlaySound(SOUND_STARTSHIELD, m_blupiPos, FALSE);
		m_blupiShield = TRUE;
		m_blupiPower = FALSE;
		m_blupiCloud = FALSE;
		m_blupiHide = FALSE;
		m_blupiTimeShield = 100;
		m_blupiPosMagic = m_blupiPos;
		m_jauges[JAUGE_POWER].SetHide(FALSE);
		break;
	case 13: // quicklollipop
		m_blupiAction = ACTION_SUCETTE;
		m_blupiPhase = 0;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		m_blupiShield = FALSE;
		m_blupiPower = FALSE;
		m_blupiCloud = FALSE;
		m_blupiHide = FALSE;
		m_blupiFocus = FALSE;
		PlaySound(SOUND_SUCETTE, m_blupiPos, FALSE);
		break;
	case 14: // tenbombs
		m_blupiPerso = 10;
		PlaySound(SOUND_PERSOTAKE, m_blupiPos, FALSE);
		break;
	case 15: // birdlime
		m_slimeGun = 0; // not in the original
		m_blupiBullet = 10;
		break;
	case 16: // drivetank
		m_slimeRide = 0; // not in the original
		m_blupiAir = FALSE;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = TRUE;
		m_blupiSkate = FALSE;
		m_blupiNage = FALSE;
		m_blupiSurf = FALSE;
		m_blupiVent = FALSE;
		m_blupiSuspend = FALSE;
		m_blupiCloud = FALSE;
		m_blupiHide = FALSE;
		StopVehicleSound(); // original: 0x4095f0, cheat 16
		PlaySound(SOUND_JEEPLOW, m_blupiPos, TRUE);
		break;
	case 17: // powercharge
		m_blupiAction = ACTION_CHARGE;
		m_blupiPhase = 0;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE; // original: 0x4095f0, cheat 17
		m_blupiSkate = FALSE;
		m_blupiShield = FALSE;
		m_blupiPower = FALSE;
		m_blupiCloud = FALSE;
		m_blupiHide = FALSE;
		m_blupiJumpAie = FALSE;
		m_blupiFocus = FALSE;
		PlaySound(SOUND_CHARGE, m_blupiPos, FALSE);
		break;
	case 18: // hidedrink
		m_blupiAction = ACTION_DRINK;
		m_blupiPhase = 0;
		m_blupiHelico = FALSE;
		m_blupiOver = FALSE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		m_blupiShield = FALSE;
		m_blupiPower = FALSE;
		m_blupiCloud = FALSE;
		m_blupiHide = FALSE;
		m_blupiJumpAie = FALSE;
		m_blupiFocus = FALSE;
		PlaySound(SOUND_DRINK, m_blupiPos, FALSE);
		break;
	case 22: // iovercraft
		m_blupiAir = FALSE;
		m_blupiHelico = FALSE;
		m_blupiOver = TRUE;
		m_blupiJeep = FALSE;
		m_blupiTank = FALSE;
		m_blupiSkate = FALSE;
		m_blupiNage = FALSE;
		m_blupiSurf = FALSE;
		m_blupiVent = FALSE;
		m_blupiSuspend = FALSE;
		StopVehicleSound();
		PlaySound(SOUND_HELICOSTART, m_blupiPos, FALSE);
		PlaySound(SOUND_HELICOLOW, m_blupiPos, TRUE);
		break;
	case 23: // udynamite
		m_blupiDynamite = 1;
		PlaySound(SOUND_PERSOTAKE, m_blupiPos, FALSE);
		break;
	case 24: // wellkeys
		m_blupiCle |= KeyGetAll(); // original: CLE_RED | CLE_GREEN | CLE_BLUE
		break;
	}
	if (!m_blupiShield && !m_blupiHide && !m_blupiCloud && !m_blupiPower)
	{
		m_jauges[JAUGE_POWER].SetHide(TRUE);
	}
	if (!m_blupiHelico && !m_blupiOver)
	{
		StopSound(SOUND_HELICOHIGH);
		StopSound(SOUND_HELICOLOW);
	}
	if (!m_blupiJeep && !m_blupiTank && m_blupiHelico != VEHICLE_SUB) // original: 0x4095f0
	{
		StopSound(SOUND_JEEPHIGH);
		StopSound(SOUND_JEEPLOW);
	}
}

// Not in the original: for the buttons of the cheats. Returns 1 when Blupi already has what CheatAction
// gives him, 0 when he has not, and -1 when the cheat would not change anything.

int CDecor::GetCheatState(int cheat)
{
	int i;

	if (cheat >= CHEAT_FREECAM) return GetNewCheatState(cheat);
	switch (cheat)
	{
	case 2: // cleanall
	case 9: // alltreasure
	case 10: // endgoal
		for (i = 0; i < g_nbPlace; i++)
		{
			switch (m_moveObject[i].type)
			{
			case TYPE_BOMBEDOWN:
			case TYPE_BOMBEUP:
			case TYPE_BOMBEFOLLOW1:
			case TYPE_BOMBEFOLLOW2:
			case TYPE_BULLDOZER:
			case TYPE_BOMBEMOVE:
			case TYPE_POISSON:
			case TYPE_OISEAU:
			case TYPE_GUEPE:
			case TYPE_CREATURE:
			case TYPE_BLUPIHELICO:
			case TYPE_BLUPITANK:
			case TYPE_BOMBELEFT:
			case TYPE_BOMBERIGHT:
			case TYPE_SAWMOVE:
			case TYPE_NESTBIRD:
			case TYPE_NESTWASP:
			case TYPE_CANNON:
				if (cheat == 2) return 0;
				break;
			case TYPE_TRESOR:
				if (cheat == 9) return 0;
				break;
			case TYPE_GOAL:
			case TYPE_CLE:
				if (cheat == 10) return 0;
				break;
			}
		}
		return -1;
	case 4: // layegg
		return m_nbVies >= 10;
	case 5: // killegg
		return (m_nbVies > 0) ? 0 : -1;
	case 6: // funskate
		return m_blupiSkate != FALSE;
	case 7: // givecopter
		return m_blupiHelico == TRUE;
	case 8: // jeepdrive
		return m_blupiJeep != FALSE;
	case 12: // roundshield
		return m_blupiShield != FALSE;
	case 13: // quicklollipop
		return m_blupiPower || m_blupiAction == ACTION_SUCETTE;
	case 14: // tenbombs
		return m_blupiPerso >= 10;
	case 15: // birdlime
		return m_blupiBullet >= 10;
	case 16: // drivetank
		return m_blupiTank != FALSE;
	case 17: // powercharge
		return m_blupiCloud || m_blupiAction == ACTION_CHARGE;
	case 18: // hidedrink
		return m_blupiHide || m_blupiAction == ACTION_DRINK;
	case 22: // iovercraft
		return m_blupiOver != FALSE;
	case 23: // udynamite
		return m_blupiDynamite > 0;
	case 24: // wellkeys
		return (~m_blupiCle & KeyGetAll()) == 0;
	}
	return 0;
}

BOOL CDecor::GetSuperBlupi()
{
	return m_bSuperBlupi;
}

void CDecor::SetSuperBlupi(BOOL bSuper)
{
	m_bSuperBlupi = bSuper;
}

BOOL CDecor::GetDrawSecret()
{
	return m_bDrawSecret;
}

void CDecor::SetDrawSecret(BOOL bDrawSecret)
{
	m_bDrawSecret = bDrawSecret;
}

void CDecor::SetBuildOfficialMissions(BOOL bBuild)
{
	m_bBuildOfficialMissions = bBuild;
}

BOOL CDecor::GetNetDebug()
{
	return m_bNetDebug;
}

void CDecor::SetNetDebug(BOOL bNetDebug)
{
	m_bNetDebug = bNetDebug;
	if (bNetDebug) remove("debug.txt");
}

void CDecor::SetMulti(BOOL multi)
{
	m_bMulti = multi;
}

void CDecor::SetTeam(int team)
{
	m_team = team;
}

POINT CDecor::VoyageGetPosVie(int nbVies)
{
	if (LivesAreCounted()) return LivesGetPos(); // not in the original
	return POINT( nbVies * 20 - 5, 417 );
}

void CDecor::VoyageInit(POINT start, POINT end, int icon, int channel)
{
	if (m_voyageIcon != -1)
	{
		m_voyagePhase = m_voyageTotal;
		VoyageStep();
	}
	m_voyageStart = start;
	m_voyageEnd = end;
	m_voyageIcon = icon;
	m_voyageChannel = channel;
	int num = abs(end.x - start.x);
	int num2 = abs(end.y - start.y);
	m_voyagePhase = 0;
	m_voyageTotal = (num + num2) / 10;
	// Not in the original: right after Blupi has gone to another player, the picture is still on its way to him.
	if (CoopIsTogether()) m_voyageTotal = min(m_voyageTotal, (LXIMAGE + LYIMAGE) / 10);
	if (m_voyageIcon == 48 && m_voyageChannel == GetBlupiChannelStandard())
	{
		m_voyageTotal = 60;
		m_nbVies--;
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_NEW, end, -1);
		ShareSound(SOUND_NEW, m_blupiPos); // not in the original, like the next ones
	}
	if (m_voyageIcon == 21 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_EGG, start, -1);
		ShareSound(SOUND_EGG, m_blupiPos);
	}
	if (m_voyageIcon == 6 && m_voyageChannel == CHELEMENT)
	{
		if (m_nbTresor == m_totalTresor - 1)
		{
			if (!g_bQuiet) m_pSound->PlayImage(SOUND_LASTTRESOR, start, -1);
		}
		else
		{
			if (!g_bQuiet) m_pSound->PlayImage(SOUND_TRESOR, start, -1);
		}
	}
	if (m_voyageIcon == 215 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_TRESOR, start, -1);
	}
	if (m_voyageIcon == 222 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_TRESOR, start, -1);
	}
	if (m_voyageIcon == 229 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_TRESOR, start, -1);
	}
	if (m_voyageIcon == GetIconPerso() && m_voyageChannel == CHBUTTON) // original: 0x419d00 calls GetIconPerso (0x403e80)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_PERSOTAKE, start, -1);
		ShareSound(SOUND_PERSOTAKE, m_blupiPos);
	}
	if (m_voyageIcon == 252 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_PERSOTAKE, start, -1);
		ShareSound(SOUND_PERSOTAKE, m_blupiPos);
	}
	if (m_voyageIcon == 177 && m_voyageChannel == CHELEMENT)
	{
		if (!g_bQuiet) m_pSound->PlayImage(SOUND_TAKEGLU, start, -1);
		ShareSound(SOUND_TAKEGLU, m_blupiPos);
	}
	if (m_voyageIcon == 230 && m_voyageChannel == CHELEMENT)
	{
		m_voyageTotal = 100;
	}
	if (m_voyageIcon == 40 && m_voyageChannel == CHELEMENT)
	{
		m_voyageTotal = 70;
	}
}

// The lives, together with one that still flies to the counter. In the original, one could get an eleventh life then.

int CDecor::LivesComing()
{
	return m_nbVies + (m_voyageIcon == 21 && m_voyageChannel == CHELEMENT);
}

void CDecor::VoyageStep()
{
	int v3; // eax
	LONG y; // ecx
	LONG x; // eax
	LONG v7; // edx
	LONG v8; // eax
	LONG v9; // eax
	LONG v11; // edx
	POINT v12; // [esp-30h] [ebp-34h]
	POINT v13; // [esp-2Ch] [ebp-30h]
	POINT v14; // [esp-28h] [ebp-2Ch]
	POINT v15; // [esp-24h] [ebp-28h]
	POINT v16; // [esp-20h] [ebp-24h]
	POINT v17; // [esp-18h] [ebp-1Ch]
	if (m_voyageIcon != -1)
	{
		if (m_voyagePhase >= m_voyageTotal)
		{
			if (m_voyageIcon == 48 && m_voyageChannel == GetBlupiChannelStandard()) // original: 0x419e4c calls 0x403e60
			{
				m_blupiAction = ACTION_STOP;
				m_blupiPhase = 0;
				m_blupiFocus = 1;
				m_blupiEnergyUnused = 100;
			}
			if (m_voyageIcon == 21 && m_voyageChannel == 10)
			{
				y = m_voyageEnd.y;
				if (m_nbVies < MAXLIVES) ++m_nbVies; // original: always
				v17.y = y;
				v17.x = m_voyageEnd.x;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v17, -1);
			}
			if (m_voyageIcon == 6 && m_voyageChannel == 10)
			{
				++m_nbTresor;
				CDecor::OpenDoorsTresor();
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, m_voyageEnd, -1);
			}
			if (m_voyageIcon == 215 && m_voyageChannel == 10)
			{
				x = m_voyageEnd.x;
				m_pSound = m_pSound;
				m_blupiCle |= CLE_RED;
				v16.y = m_voyageEnd.y;
				v16.x = x;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v16, -1);
			}
			if (m_voyageIcon == 222 && m_voyageChannel == CHELEMENT)
			{
				v7 = m_voyageEnd.x;
				m_blupiCle |= CLE_GREEN;
				v15.y = m_voyageEnd.y;
				v15.x = v7;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v15, -1);
			}
			if (m_voyageIcon == 229 && m_voyageChannel == CHELEMENT)
			{
				v8 = m_voyageEnd.y;
				m_blupiCle |= CLE_BLUE;
				v14.y = v8;
				v14.x = m_voyageEnd.x;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v14, -1);
			}
			for (int i = NBKEYUSUAL; i < NBKEY; i++) // not in the original
			{
				int channel;
				if (m_voyageIcon != KeyGetIcon(i, &channel) || m_voyageChannel != channel) continue;
				m_blupiCle |= 1 << i;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, m_voyageEnd, -1);
			}
			if (m_voyageIcon == GetIconPerso() && m_voyageChannel == CHBUTTON)
			{
				v9 = m_voyageEnd.x;
				++m_blupiPerso;
				v13.y = m_voyageEnd.y;
				v13.x = v9;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v13, -1);
			}
			if (m_voyageIcon == 252 && m_voyageChannel == CHELEMENT)
			{
				v11 = m_voyageEnd.x;
				++m_blupiDynamite;
				v12.y = m_voyageEnd.y;
				v12.x = v11;
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, v12, -1);
			}
			if (m_voyageIcon == 177 && m_voyageChannel == CHELEMENT)
			{
				if (!g_bQuiet) m_pSound->PlayImage(SOUND_JUMPEND, m_voyageEnd, -1);
			}
			m_voyageIcon = -1;
		}
		else if (!(m_time % 2) && m_voyageIcon >= 230 && m_voyageIcon <= 241 && m_voyageChannel == CHELEMENT)
		{
			m_voyageIcon = m_voyageIcon + 1;
			if (m_voyageIcon > 241) // original: 0x419e11..0x419e1f compares the incremented icon with 241
			{
				v3 = m_voyagePhase + 1;
				m_voyageIcon = 230;
				m_voyagePhase = v3;
				return;
			}
		}
		++m_voyagePhase;
	}
}

// Not in the original: the bomb that flies to the counter has the color of Blupi, see GetChannelColor.

int CDecor::GetVoyageIcon()
{
	int channel, icon = m_voyageIcon;

	if (m_voyageChannel == CHBUTTON && m_voyageIcon == GetIconPerso()) GetIconPerso(&channel, &icon);
	return icon;
}

int CDecor::GetVoyageChannel()
{
	int channel = GetChannelColor(m_voyageChannel), icon;

	if (m_voyageChannel == CHBUTTON && m_voyageIcon == GetIconPerso()) GetIconPerso(&channel, &icon);
	return channel;
}

// Not in the original: what comes at the position of m_voyageIcon, see StepShown.

static int VoyagePos(int start, int end, int time, int total)
{
	return start + ((time < 0) ? 0 : StepShown(end - start, time, total));
}

// Not in the original: draws m_voyageIcon with a wide view. The start and the end of its way are
// positions on the original screen, because the time of the flight depends on them.

void CDecor::VoyageDrawView(int phase)
{
	POINT start, end;
	POINT posDecor = m_posDecor;
	BOOL bHudStart = FALSE;
	BOOL bHudEnd = TRUE; // most of them fly from the level to a counter
	double zoomStart, zoomEnd;

	if (m_voyageChannel == CHELEMENT)
	{
		if (m_voyageIcon == 214 || m_voyageIcon == 221 || m_voyageIcon == 228) // key to a door
		{
			bHudStart = TRUE;
			bHudEnd = FALSE;
		}
		if ((m_voyageIcon >= 230 && m_voyageIcon <= 241) || m_voyageIcon == 40) bHudEnd = FALSE; // Blupi goes up
	}
	if (m_voyageIcon == 48 && m_voyageChannel == GetBlupiChannelStandard()) // next life
	{
		bHudStart = TRUE;
		bHudEnd = FALSE;
		posDecor = GetPosDecor(m_blupiPos); // the camera goes there during the flight
	}

	posDecor = posDecor - GetPosView(posDecor);
	start = m_voyageStart;
	end = m_voyageEnd;
	if (!bHudStart) start = start + posDecor;
	if (!bHudEnd) end = end + posDecor;

	if (!bHudStart && !bHudEnd) // stays in the level
	{
		start.x = VoyagePos(start.x, end.x, phase, m_voyageTotal);
		start.y = VoyagePos(start.y, end.y, phase, m_voyageTotal);
		m_pPixmap->QuickIcon(GetVoyageChannel(), GetVoyageIcon(), start);
		return;
	}

	// The icon takes the size of the counters, which are larger than the level.
	start = bHudStart ? HudPos(start.x, start.y) : ViewToHud(start);
	end = bHudEnd ? HudPos(end.x, end.y) : ViewToHud(end);
	zoomStart = bHudStart ? 1 : GetHudZoom();
	zoomEnd = bHudEnd ? 1 : GetHudZoom();
	start.x = VoyagePos(start.x, end.x, phase, m_voyageTotal);
	start.y = VoyagePos(start.y, end.y, phase, m_voyageTotal);
	m_pPixmap->HudIconZoom(GetVoyageChannel(), GetVoyageIcon(), start, zoomStart + min(phase + (double)g_moveClock / STEPONE, m_voyageTotal) * (zoomEnd - zoomStart) / m_voyageTotal, (m_voyageIcon == 177) ? m_slimeGun : 0);
}

void CDecor::VoyageDraw()
{
	POINT pos;
	int phase; // original: 0x41a090, m_voyagePhase itself is not changed

	if (m_voyageIcon != -1 && m_voyageTotal > 0 && !ShareIsWatching()) // not in the original: the way can be too short to be seen
	{
		phase = m_voyagePhase;
		if (m_voyageIcon == 40 && m_voyageChannel == 10) phase -= 30;
		pos.x = VoyagePos(m_voyageStart.x, m_voyageEnd.x, phase, m_voyageTotal);
		pos.y = VoyagePos(m_voyageStart.y, m_voyageEnd.y, phase, m_voyageTotal);
		if (m_voyageIcon != 40 || m_voyageChannel != 10 || phase > 0)
		{
			if (IsHud()) VoyageDrawView(phase); // not in the original
			else m_pPixmap->SlimeIcon(GetVoyageChannel(), GetVoyageIcon(), pos, (m_voyageIcon == 177) ? m_slimeGun : 0);
		}
	}
}

// The smoke of the balloon, once per step. In the original, it is a part of VoyageDraw.

void CDecor::VoyageSmoke()
{
	int phase;
	POINT pos;

	if (m_voyageIcon != 40 || m_voyageChannel != 10) return;

	phase = max(m_voyagePhase - 30, 0);
	pos.x = m_posDecor.x + m_voyageStart.x + phase * (m_voyageEnd.x - m_voyageStart.x) / m_voyageTotal;
	pos.y = m_posDecor.y + m_voyageStart.y + phase * (m_voyageEnd.y - m_voyageStart.y) / m_voyageTotal;
	VoyageSmokeAt(pos, phase);
}

void CDecor::VoyageSmokeAt(POINT pos, int phase)
{
	const int speed[7] = {
		-8, -6, -4, 0, 4, 6, 8
	};
	int v9, v10;

	v9 = speed[Random(0, 6)];
	v10 = Random(-10, 10);
	if (!phase)
	{
		v9 /= 2;
		v10 *= 4;
	}
	pos.x -= 34;
	pos.y += v10;
	ObjectStart(pos, TYPE_EXPLO8, v9, TRUE);
}

BOOL CDecor::DrawMap(BOOL bPlay, int team)
{
	POINT oldPosDecor = m_posDecor;
	UINT oldPhase = m_phase;
	POINT oldScrollPoint = m_scrollPoint;
	BOOL bOldMulti = m_bMulti;
	POINT oldViewDim = g_viewDim;
	int oldBlupiChannel = m_blupiChannel;
	int oldTeam = m_team;
	static int oldType[MAXMOVEOBJECT], oldChannel[MAXMOVEOBJECT];
	m_blupiChannel = CHBLUPI;
	m_team = 0;
	m_phase = WM_PHASE_PLAY;
	LoadImages();
	if (bPlay) PlayPrepare(TRUE);
	m_bMulti = FALSE;
	for (int i = 0; i < g_nbPlace; i++)
	{
		oldType[i] = m_moveObject[i].type;
		oldChannel[i] = m_moveObject[i].channel;
	}
	if (team >= 0 && team < MAXCOOP) // original: 0x41abc0
	{
		// not like the original: where they are when the battle begins like this, see BattlePrepare
		int teams[MAXCOOP], dir;
		POINT pos;
		for (int i = 0; i < MAXCOOP; i++) teams[i] = m_pNetwork->m_players[i].bIsPresent ? m_pNetwork->m_players[i].team : -1;
		BattlePrepare(teams);
		for (int i = 0; i < MAXCOOP; i++)
		{
			g_netBlupi[i].icon = -1;
			if (!BattleGetStart(i, &pos, &dir)) continue;
			int icon = (dir == DIR_LEFT) ? 4 : 0;
			if (team == i)
			{
				m_blupiPos = pos;
				m_blupiDir = dir;
				m_blupiIcon = icon;
				m_team = teams[i];
			}
			else
			{
				g_netBlupi[i].pos = pos;
				g_netBlupi[i].sec = 0;
				g_netBlupi[i].icon = icon;
				g_netBlupi[i].channel = CHBLUPI;
			}
		}
		m_scrollPoint = m_blupiPos;
		m_scrollAdd.x = 0;
		m_scrollAdd.y = 0;
		m_bMulti = TRUE;
	}
	m_posDecor.x = m_scrollPoint.x - LXIMAGE / 2 + DIMBLUPIX - 1;
	if (m_posDecor.x < 0) m_posDecor.x = 0;
	int limit = ((m_dimDecor.x != 0) ? g_celX * DIMOBJX - LXIMAGE : 0) + 118; // original: 0x41abc0
	if (m_posDecor.x > limit) m_posDecor.x = limit;

	m_posDecor.y = m_scrollPoint.y - 200;
	if (m_posDecor.y < 0) m_posDecor.y = 0;
	limit = ((m_dimDecor.y != 0) ? g_celY * DIMOBJY - LYIMAGE : 0) + 80; // original: 0x41abc0
	if (m_posDecor.y > limit) m_posDecor.y = limit;

	m_scrollPoint = m_posDecor;
	g_viewDim = POINT(LXIMAGE, LYIMAGE); // the small picture always shows the same part of the level
	EnableHud(FALSE);
	g_bQuiet = TRUE; // not in the original: a picture makes no sounds, see BlitzActif
	Build(RECT(0, 0, LXIMAGE, LYIMAGE));
	g_bQuiet = FALSE;
	m_pPixmap->DrawMap(CHMAP, RECT(0, 0, 522, 400), RECT(0, 0, 206, 158));
	g_viewDim = oldViewDim;
	EnableHud(TRUE);
	for (int i = 0; i < g_nbPlace; i++)
	{
		m_moveObject[i].type = oldType[i];
		m_moveObject[i].channel = oldChannel[i];
	}
	m_posDecor = oldPosDecor;
	m_scrollPoint = oldScrollPoint;
	m_phase = oldPhase;
	m_blupiChannel = oldBlupiChannel;
	m_team = oldTeam;
	m_bMulti = bOldMulti;
	if (bPlay) GhostShow(); // the pages with this picture also write the level, see PlayPrepare
	return TRUE;
}

BOOL CDecor::SearchWorld(int world, POINT *cel, POINT *newBlupiPos)
{
	for (int x = 0; x < g_celX; x++)
	{
		for (int y = 0; y < g_celY; y++)
		{
			int icon = m_decor[x][y].icon;
			if (icon >= Object::Level_1 && icon <= Object::Level_8)
			{
				if (world == icon - Object::Level_1 + 1)
				{
					if (x > 0 && m_decor[x - 1][y].icon == Object::DoorLevel) // original: 0x41c3f6
					{
						cel->x = x - 1;
						cel->y = y;
						newBlupiPos->x = (x - 2) * DIMOBJX + 2;
						newBlupiPos->y = y * DIMOBJY + 6;
						return TRUE;
					}
					if (x > 1 && m_decor[x - 2][y].icon == Object::DoorLevel) // original: 0x41c411
					{
						cel->x = x - 2;
						cel->y = y;
						newBlupiPos->x = (x - 3) * DIMOBJX + 2;
						newBlupiPos->y = y * DIMOBJY + 6;
						return TRUE;
					}
					if (x < g_celX - 1 && m_decor[x + 1][y].icon == Object::DoorLevel)
					{
						cel->x = x + 1;
						cel->y = y;
						newBlupiPos->x = (x + 2) * DIMOBJX + 2;
						newBlupiPos->y = y * DIMOBJY + 6;
						return TRUE;
					}
					if (x < g_celX - 2 && m_decor[x + 2][y].icon == Object::DoorLevel)
					{
						cel->x = x + 2;
						cel->y = y;
						newBlupiPos->x = (x + 3) * DIMOBJX + 2;
						newBlupiPos->y = y * DIMOBJY + 6;
						return TRUE;
					}
				}
			}
		}
	}
	return FALSE;
}

BOOL CDecor::SearchDoor(int n, POINT *cel)
{
	for (int y = g_celY - 1; y >= 0; y--)
	{
		for (int x = g_celX - 1; x >= 0; x--)
		{
			if (m_decor[x][y].icon == 183)
			{
				cel->x = x;
				cel->y = y;
				return TRUE;
			}
		}
	}
	return FALSE;
}

void CDecor::AdaptDoors(BOOL bPrivate, int mission)
{
	POINT cel;
	int index;
	int icon;
	POINT newPosBlupi;
	BOOL bFirstDoor = TRUE;

	// not in the original: a level keeps the place where the editor was when it was saved, and the camera is
	// still there. A door is heard from where the level begins, otherwise it can be too far away.
	POINT oldPosDecor = m_posDecor;
	m_posDecor = GetPosDecor(m_blupiStartPos[0]);

	m_bPrivate = bPrivate;
	m_mission = mission;
	if (bPrivate) HubGates(); // not in the original
	if (bPrivate == FALSE)
	{
		if (mission == 1)
		{
			for (int i = 0; i < 20; ++i)
			{
				if (SearchDoor(i, &cel))
				{
					if (!m_doors[180 + i] || m_bCheatDoors)
					{
						m_decor[cel.x][cel.y].icon = -1;
						index = MoveObjectFree();
						if (index == -1) // not in the original, see OpenDoor
						{
							PlaySound(SOUND_DOOR, POINT(cel.x * DIMOBJX, cel.y * DIMOBJY), FALSE);
							continue;
						}
						m_moveObject[index].type = TYPE_DOOR;
						m_moveObject[index].stepAdvance = 50;
						m_moveObject[index].stepRecede = 1;
						m_moveObject[index].timeStopStart = 0;
						m_moveObject[index].timeStopEnd = 0;
						m_moveObject[index].posStart.x = cel.x * DIMOBJX;
						m_moveObject[index].posStart.y = cel.y * DIMOBJY;
						m_moveObject[index].posEnd.x = cel.x * DIMOBJX;
						m_moveObject[index].posEnd.y = cel.y * DIMOBJY - DIMOBJY;
						m_moveObject[index].posCurrent.x = m_moveObject[index].posStart.x;
						m_moveObject[index].posCurrent.y = m_moveObject[index].posStart.y;
						m_moveObject[index].step = STEP_STOPSTART;
						m_moveObject[index].time = 0;
						m_moveObject[index].phase = 0;
						m_moveObject[index].channel = CHOBJECT;
						m_moveObject[index].icon = 0xb7;
						// not in the original: when Blupi comes here while the doors of another level can
						// still be heard, the sound begins again. The original goes on with the old one.
						if (bFirstDoor) m_pSound->StopSound(SOUND_DOOR);
						bFirstDoor = FALSE;
						PlaySound(SOUND_DOOR, m_moveObject[index].posStart, FALSE);
					}
				}
			}
			// original: 0x41c740, all 100 x 100 cells; the flags of the worlds are m_doors[181..194]
			for (int x = 0; x < g_celX; x++)
			{
				for (int y = 0; y < g_celY; y++)
				{
					int icon = m_decor[x][y].icon;
					if (icon >= Object::World_1 && icon <= Object::World_8 && (!m_doors[180 + icon - Object::World_1 + 1] || m_bCheatDoors))
					{
						m_decor[x][y].icon += 8;
					}
					if (icon == Object::World_9 && (!m_doors[189] || m_bCheatDoors))
					{
						m_decor[x][y].icon = Object::WorldDone_9;
					}
					// original: 0x41c793, icons 410..415, flag m_doors[icon - 221]
					if (icon >= 410 && icon <= Object::World_14 && (!m_doors[icon - 221] || m_bCheatDoors))
					{
						m_decor[x][y].icon += 5;
					}
				}
			}
		}
		else if (mission % 10 == 0)
		{
			for (int i = 0; i < 10; ++i)
			{
				if (SearchWorld(i, &cel, &newPosBlupi))
				{
					if (!m_doors[mission + i] || m_bCheatDoors)
					{
						if (bFirstDoor) m_pSound->StopSound(SOUND_DOOR); // not in the original, see above
						bFirstDoor = FALSE;
						OpenDoor(cel);
						for (int j = 0; j < MAXTEAM; j++)
						{
							m_startCoop = 0; // not in the original: all come out of this door
							m_blupiStartPos[j] = newPosBlupi;
							m_blupiStartDir[j] = (m_blupiStartPos[j].x < cel.x * DIMOBJX) ? DIR_RIGHT : DIR_LEFT;
						}
					}
				}
			}
		}
	}
	m_posDecor = oldPosDecor;
}

void CDecor::OpenDoorsTresor()
{
	for (int x = 0; x < g_celX; x++)
	{
		for (int y = 0; y < g_celY; y++)
		{
			// original: icon >= 421 && icon <= 421 + m_nbTresor - 1. With more than 20 chests, that are other blocks, too: those of custom.h
			int nb = ChestDoorGet(m_decor[x][y].icon);
			if (nb != 0 && nb <= m_nbTresor)
			{
				OpenDoor(POINT( x, y ));
			}
		}
	}
}

void CDecor::OpenDoor(POINT cel)
{
	int icon = m_decor[cel.x][cel.y].icon;
	BOOL bMine = g_bShareMine;
	ShareOpen(cel.x, cel.y, icon); // not in the original
	g_bShareMine = FALSE;
	m_decor[cel.x][cel.y].icon = -1;
	int num = MoveObjectFree();
	g_bShareMine = bMine;
	if (num == -1) // not in the original: the level is full, the door opens without its picture
	{
		g_bShareMine = FALSE;
		PlaySound(SOUND_DOOR, POINT(DIMOBJX * cel.x, DIMOBJY * cel.y), FALSE);
		g_bShareMine = bMine;
		return;
	}
	m_moveObject[num].type = TYPE_DOOR;
	m_moveObject[num].stepAdvance = 50;
	m_moveObject[num].stepRecede = 1;
	m_moveObject[num].timeStopStart = 0;
	m_moveObject[num].timeStopEnd = 0;
	m_moveObject[num].posStart.x = DIMOBJX * cel.x;
	m_moveObject[num].posStart.y = DIMOBJY * cel.y;
	m_moveObject[num].posEnd.x = DIMOBJX * cel.x;
	m_moveObject[num].posEnd.y = DIMOBJY * (cel.y - 1);
	m_moveObject[num].posCurrent = m_moveObject[num].posStart;
	m_moveObject[num].step = STEP_STOPSTART;
	m_moveObject[num].time = g_bStepEnd ? 0 : -1; // before the end of a step: it doesn't count this one
	m_moveObject[num].phase = 0;
	m_moveObject[num].channel = CHOBJECT;
	m_moveObject[num].icon = icon;
	g_bShareMine = FALSE;
	PlaySound(SOUND_DOOR, m_moveObject[num].posStart, FALSE);
	g_bShareMine = bMine;
}

void CDecor::OpenDoorsWin()
{
#ifndef LEGACY_CODE
	if (m_mission + 1 < 0 || m_mission + 1 >= sizeof(m_doors)) return;
#endif
	m_doors[m_mission + 1] = 0;
}

void CDecor::OpenGoldsWin()
{
#ifndef LEGACY_CODE
	if (180 + m_mission / 10 < 0 || 180 + m_mission / 10 >= sizeof(m_doors)) return;
#endif
	m_doors[180 + m_mission / 10] = 0;
}

void CDecor::DoorsLost()
{
	int mission = m_mission / 10;
	m_nbVies = 3;
	// Not in the original: the last level is in no world. The original closes m_doors[190..199] here,
	// and those are the golden doors of the worlds 10, 11 and 12.
	if (m_mission == GetLastWorld()) return;
	if (m_bMulti) return; // the level of a battle: this would be after the end of m_doors
	if (m_bPrivate) return; // not in the original (0x41c9f0): the number of an own level is not one of a world
	int index = mission * 10;
	if (mission < mission + 10) // underflow check? should these variables be unsigned?
	{
		memset(&m_doors[index], 1, 10);
	}
}



// Winphone functions, likely unnecessary
/*
BOOL CDecor::SearchGold(int n, POINT cel)
{
	for (int y = g_celY - 1; y >= 0; y--)
	{
		for (int x = g_celX - 1; x >= 0; x--)
		{
			if (m_decor[x][y].icon == 183)
			{
				cel.x = x;
				cel.y = y;
				return TRUE;
			}
		}
	}
	return FALSE;
}

BOOL CDecor::IsFloatingObject(int i)
{
	POINT posCurrent = m_moveObject[i].posCurrent;
	int celx = (posCurrent.x + DIMOBJX / 2) / DIMOBJX;
	int cely = posCurrent.y / DIMOBJY + 1;
	int icon = m_decor[celx][cely].icon;
	return IsPassIcon(icon);
}

BOOL CDecor::IsNormalJump(POINT pos)
{
	pos.x += DIMOBJX / 2;
	pos.y -= DIMOBJY / 2;
	if (m_blupiDir == 1)
	{
		pos.x -= 15;
	}
	else
	{
		pos.x += 15;
	}
	for (int i = 0; i < 2; i++)
	{
		int celx = pos.x / DIMOBJX;
		int cely = pos.y / DIMOBJY;
		if (cely < 0)
		{
			return FALSE;
		}
		int icon = m_decor[celx][cely].icon;
		if (!IsPassIcon(icon))
		{
			return FALSE;
		}
		pos.y -= DIMOBJY;
	}
	return TRUE;
}*/