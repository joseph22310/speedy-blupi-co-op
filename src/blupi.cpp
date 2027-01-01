// blupi.cpp
//

#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <windowsx.h>
#include <WTypes.h>
#include <shellapi.h>
#include <stdlib.h>
#include <stdio.h>
#include <mmsystem.h>
#include <time.h>
#include <sys/timeb.h>
#include "def.h"
#include "resource.h"
#include "pixmap.h"
#include "screen.h"
#include "view.h"
#include "settings.h"
#include "sound.h"
#include "decor.h"
#include "movie.h"
#include "button.h"
#include "menu.h"
#include "event.h"
#include "aihelp.h"
#include "build.h"
#include "buildnpc.h"
#include "record.h"
#include "hubgame.h"
#include "solo.h"
#include "network.h"
#include "misc.h"
#include "setup.h"

// Define Globals

#define NAME        "Blupi"
#ifdef _EGAMES
#define TITLE       "Eggbert"
#else
#define TITLE		"Blupi"
#endif

// If FALSE, use the primitive SetTimer method for frame time (like Planet Blupi)
// If TRUE, use the more accurate (yet still deprecated) timeSetEvent method from Windows Multimedia.
// default: TRUE
#define MMTIMER     TRUE

// If TRUE, use an incomplete multithreading model
// I don't actually remember where this originates from. Oops!
// default: FALSE
#define THREAD		FALSE

// Variables Globals

HWND		g_hWnd;					// handle à la fenètre
CEvent*		g_pEvent = NULL;
CPixmap*	g_pPixmap = NULL;		// pixmap principal
CSound*		g_pSound = NULL;		// sound principal
CMovie*		g_pMovie = NULL;		// movie principal
CDecor*		g_pDecor = NULL;
CNetwork*   g_pNetwork = NULL;
char		g_CDPath[MAX_PATH];		// chemin d'accès au CD-Rom
BOOL		g_bFullScreen = FALSE;	// FALSE si mode de test
int			g_speedRate = 1;
int			g_timerInterval = 50;	// inverval = 50ms
int			g_mouseType = MOUSETYPEGRA;
int 		g_benchmark;
BOOL 		g_bBenchmarkSuccess;
BOOL 		g_bTrueColorBack;
BOOL 		g_bTrueColorDecor;
BOOL		g_bCDAudio = FALSE;
int			g_something;
MMRESULT    g_updateTimer;			// timer général
BOOL		g_bActive = TRUE;		// is application active ?
BOOL		g_bNetwork = FALSE;		// not in the original: with others, it goes on if it isn't active

// Not in the original: does the game go on? In the editor, it also does while another window is in front.

static BOOL IsRunning()
{
	return g_bActive || g_bNetwork || (g_pEvent != NULL && g_pEvent->GetPhase() == WM_PHASE_BUILD);
}
BOOL		g_bTermInit = FALSE;	// initialisation en cours
int			g_timer;

#if THREAD
HANDLE g_hScreenMutex;
HANDLE g_hRunMutex;
int g_threadNr;
DWORD g_threadID;
HANDLE g_hThread;
#endif // THREAD

UINT		g_lastPhase = 999;

// Lit un numéro décimal.

int GetNum(char *p)
{
	int     n = 0;

	while ( *p >= '0' && *p <= '9' )
	{
		n *= 10;
		n += (*p++)-'0';
	}

	return n;
}

BOOL ReadConfig(LPSTR lpCmdLine)
{
	FILE*       file = NULL;
	char        buffer[200];
	char*       pText;
	int         nb;
	int 		i;
	MEMORYSTATUS mem;
	file = fopen("data\\config.def", "rb");
	if (file == NULL)   return FALSE;
	nb = fread(buffer, sizeof(char), 200 - 1, file);
	buffer[nb] = 0;
	fclose(file);


#if REQUIRE_CD
	pText = strstr(buffer, "CD-Rom=");
	if (pText == NULL)
	{
#if _DEMO 
		GetCurrentDirectory(MAX_PATH, g_CDPath);
		i = strlen(g_CDPath);
		if (i > 0 && g_CDPath[i - 1] != '\\')
		{
			g_CDPath[i++] = '\\';
			g_CDPath[i] = 0;
		}
#else
		return FALSE;
#endif // _DEMO
	}
	else
	{
		pText += 7;
		i = 0;
		while (pText[i] != 0 && pText[i] != '\n' && pText[i] != '\r')
		{
			g_CDPath[i] = pText[i];
			i++;
		}
		if (i > 0 && g_CDPath[i - 1] != '\\')
		{
			g_CDPath[i++] = '\\';
		}
		g_CDPath[i] = 0;  // met le terminateur
	}

#if !_DEMO && !_EGAMES
	if (strstr(lpCmdLine, "-nocd") == NULL)
	{
		char		drive[10];

		drive[0] = g_CDPath[0];
		drive[1] = ':';
		drive[2] = '\\';
		drive[3] = 0;
		nb = GetDriveType(drive);
		if (nb != DRIVE_CDROM)  return FALSE;
	}
#endif // !_DEMO && !_EGAMES
#endif // _CD

	pText = strstr(buffer, "SpeedRate=");
	if (pText != NULL)
	{
		g_speedRate = GetNum(pText + 10);
		if (g_speedRate < 1)  g_speedRate = 1;
		if (g_speedRate > 2)  g_speedRate = 2;
	}

	pText = strstr(buffer, "Timer=");
	if (pText != NULL)
	{
		g_timerInterval = GetNum(pText + 6);
		if (g_timerInterval <   10)  g_timerInterval = 10;
		if (g_timerInterval > 1000)  g_timerInterval = 1000;
	}

	// Not like the original: "FullScreen=" is ignored. The game starts in full screen, or like the
	// last time (see ReadPlayerSettings).

	pText = strstr(buffer, "MouseType=");
	if (pText != NULL)
	{
		g_mouseType = GetNum(pText + 10);
		if (g_mouseType < 1)  g_mouseType = 1;
		if (g_mouseType > 9)  g_mouseType = 9;
	}

	pText = strstr(buffer, "Benchmark=");
	if (pText != NULL)
	{
		g_benchmark = GetNum(pText + 10);
		if (g_benchmark < 0) g_benchmark = 0;
		if (g_benchmark > 100000) g_benchmark = 100000;
		if (g_benchmark > 3099)
		{
			g_bBenchmarkSuccess = TRUE;
			g_bTrueColorBack = TRUE;
			g_bTrueColorDecor = TRUE;
		}
	}

	pText = strstr(buffer, "TrueColor=");
	if (pText != NULL)
	{
		i = GetNum(pText + 10);
		if (i == 8) g_bTrueColorBack = FALSE;
		if (i == 16) g_bTrueColorBack = TRUE;
		g_bTrueColorDecor = g_bTrueColorBack;
	}

	pText = strstr(buffer, "TrueColorBack=");
	if (pText != NULL)
	{
		i = GetNum(pText + 14);
		if (i == 8) g_bTrueColorBack = FALSE;
		if (i == 16) g_bTrueColorBack = TRUE;
	}

	pText = strstr(buffer, "TrueColorDecor=");
	if (pText != NULL)
	{
		i = GetNum(pText + 15);
		if (i == 8) g_bTrueColorDecor = FALSE;
		if (i == 16) g_bTrueColorDecor = TRUE;
	}

	pText = strstr(buffer, "CDAudio=");
	if (pText != NULL)
	{
		i = GetNum(pText + 8);
		g_bCDAudio = (i == TRUE);
	}

	mem.dwLength = sizeof(MEMORYSTATUS);
	GlobalMemoryStatus(&mem);

	if (mem.dwTotalPhys < 32000000) g_bBenchmarkSuccess = FALSE;

	if (!g_bBenchmarkSuccess)
	{
		g_bTrueColorBack = FALSE;
		g_bTrueColorDecor = FALSE;
	}

	return TRUE;
}

// Not in the original: the choices of the settings screens come back. CEvent::UseSettings has the
// others, which need the sound and the joysticks.

static void ReadPlayerSettings()
{
	ReadSettings();
	ReadView();
	g_bFullScreen = (GetSetting(SET_FULLSCREEN) != 0); // also when the player has never changed it

	if (g_bBenchmarkSuccess && GetSetting(SET_COLORBACK) != NOSETTING) g_bTrueColorBack = GetSetting(SET_COLORBACK);
	if (g_bBenchmarkSuccess && GetSetting(SET_COLORDECOR) != NOSETTING) g_bTrueColorDecor = GetSetting(SET_COLORDECOR);
}

// Mise à jour principale.

// Not in the original: makes the part of a step that StepSet has chosen (see step.h). Without StepSet, it
// is the whole step, like in the original.

static BOOL IsLevel(UINT phase);
static BOOL IsRunning(UINT phase);

void UpdateFrame(void)
{
	int phase, term, from, to, part, way, number, reset;

	g_pEvent->ReadInput();
	if (g_bStepBegin) g_bStepPicture = TRUE; // not in the original
	phase = g_pEvent->GetPhase();
	if (!g_bStepBegin && !IsRunning(phase)) return;

	if (phase == WM_PHASE_INTRO1 ||
		phase == WM_PHASE_INTRO2)
	{
		g_pEvent->IntroStep();
	}

	if (IsRunning(phase)) // original: WM_PHASE_PLAY, WM_PHASE_PLAYTEST, WM_PHASE_BUILD
	{
		if (g_bStepBegin && !RecIsSolo()) g_pDecor->PictureNext(); // not in the original
		if (!g_pDecor->GetPause())
		{
			// The level makes more than one step in the time of a step if the speed is higher. This time can
			// be in parts, so another speed only begins with the next one.
			g_levelClock = g_stepTo % STEPONE;
			if (g_bStepBegin)
			{
				g_levelBegin = g_moveClock;
				g_levelSpeed = RecIsSolo() ? SoloGetSpeed() : g_pEvent->GetSpeed() * (CoopIsPlaying() ? 1 : g_speedRate);
			}
			from = StepLevel(g_stepFrom);
			to = StepLevel(g_stepTo);
			g_moveClock = to % STEPONE;
			reset = g_nbReset;
			while (from < to)
			{
				part = min(to - from, STEPONE - from % STEPONE);
				StepSet(from % STEPONE, from % STEPONE + part);
				from += part;
				SoloBefore();
				if (g_bStepBegin && !RecIsSolo()) g_levelStep = (g_levelStep + 1) & 0x7fff;
				if (g_bStepBegin && RecIsShown() && !RecIsSolo()) g_pEvent->ReplayStep(); // it can be very fast

				if (RecIsSolo()) g_pDecor->MoveStepSolo();
				else if (g_pEvent->IsDemo() && !CoopIsOn()) g_pDecor->MoveStepDemo();
				else g_pDecor->MoveStep();
				SoloAfter();
				if (g_bStepEnd) g_pEvent->DemoStep();
				if (!IsRunning(g_pEvent->GetPhase())) return; // it has ended there
				if (g_nbReset != reset && RecIsShown()) return; // another level, or its end
				if (g_nbReset != reset && (g_stepTo != STEPONE || to % STEPONE != 0)) return; // the next demo has begun
			}
			if (g_pEvent->IsDemo() && !g_bStepEnd) return; // the end of a level only counts for the whole step
		}
	}

	if (phase == WM_PHASE_INIT)
	{
		g_pEvent->DemoStep();  // démarre év. démo automatique
	}

	if (phase == WM_PHASE_PLAYMOVIE ||
		phase == WM_PHASE_WINMOVIE ||
		phase == WM_PHASE_WINMOVIEDESIGN ||
		phase == WM_PHASE_WINMOVIEMULTI)
	{
		g_pEvent->MovieToStart();
	}

	if (phase == WM_PHASE_INSERT)
	{
		g_pEvent->TryInsert();
	}

	if (RecIsSolo()) return; // not in the original, like the next one: see RecNext

	if (CoopIsOn()) // not in the original: the level is over for everybody or for nobody, but not a battle
	{
		if (CoopIsPlaying() && !CoopIsWatching() && g_pDecor->IsTerminated() != 0)
		{
			if (g_pDecor->IsTerminated() == -1)
			{
				CoopOut(COOPOUT_LOST); // from now on, he looks at the others: see watch.h
				return;
			}
			if (CoopIsBattle())
			{
				g_pEvent->BattleEnd();
				return;
			}
			g_pDecor->CoopGetEnd(&way, &number);
			CoopFinish(way, number);
		}
		return;
	}

	if (phase == WM_PHASE_PLAY)
	{
		term = g_pDecor->IsTerminated();
		
		if (HubGameIsOn()) // not in the original
		{
			if (term != 0) g_pEvent->HubTerm(term);
		}
		else if (g_pEvent->IsPrivate())
		{
			if (term == -1)
			{
				g_pEvent->ChangePhase(WM_PHASE_LOSTDESIGN);
				return;
			}
			if (term != 0)
			{
				g_pEvent->ChangePhase(WM_PHASE_WINMOVIEDESIGN);
				return;
			}
		}
		else
		{
			// original: 0x401507 also has the end of a battle here, see CEvent::BattleEnd
			{
				if (term == -1)
				{
					g_pEvent->GetWorldGroup();
					g_pEvent->SetNbVies(g_pDecor->GetNbVies());
					g_pEvent->ChangePhase(WM_PHASE_LOST);
				}
				if (term == -2)
				{
					g_pEvent->SetNbVies(g_pDecor->GetNbVies());
					g_pEvent->ChangePhase(WM_PHASE_WINMOVIE);
				}
				if (term > 0)
				{
					g_pEvent->SetNbVies(g_pDecor->GetNbVies());
					g_pEvent->SetMission(term);
					g_pEvent->ChangePhase(WM_PHASE_PLAY);
				}
			}
		}
	}
}


// Not in the original: the game goes on for a time, where STEPONE is the time of one step.

void UpdateTime(int time)
{
	int from, to;

	while (time > 0 && !SoloIsStopped())
	{
		if (IsRunning(g_pEvent->GetPhase()) && !g_pDecor->GetPause()) g_stepClock = g_levelClock;
		from = g_stepClock;
		to = min(from + time, STEPONE);
		time -= to - from;
		StepSet(from, to);
		g_stepClock = to % STEPONE; // before UpdateFrame, which can begin another level
		UpdateFrame();
		StepSet(0, STEPONE);
	}
}

static BOOL IsLevel(UINT phase)
{
	return phase == WM_PHASE_PLAY || phase == WM_PHASE_PLAYTEST || phase == WM_PHASE_BUILD;
}

// Not in the original: with others, a level also goes on behind the menus.

static BOOL IsRunning(UINT phase)
{
	return IsLevel(phase) || g_pEvent->IsLevelRunning();
}

// Not in the original: the time that the game goes on. With others, all levels stay together.

static int GetStepTime(int time, BOOL bWhole)
{
	if (SoloIsStopped()) return 0;
	return g_pEvent->IsLevelRunning() ? CoopStepTime(time, bWhole) : time;
}

static void NetStep()
{
	g_pEvent->NetStep();
	g_bNetwork = g_pNetwork->IsOpen();
}

// Not in the original: for a video, the time goes on as far as evvideo.cpp needs it.

void GameGoOn(int time)
{
	NetStep();
	UpdateTime(GetStepTime(time, FALSE));
	NetStep();
}

// Not in the original: gives the picture the size of the view for a level, and the original size
// for all other screens.

void UpdateView()
{
	VIEW view;
	POINT dim = g_pPixmap->GetDim();
	POINT dimHud = GetHudDim();
	POINT dimWindow = { 0, 0 };
	RECT client, rect;
	BOOL bChange, bStep;
	static RECT last = { 0, 0, 0, 0 };	// where the picture was the last time

	ZeroMemory(&view, sizeof(view));
	view.dim = POINT(LXIMAGE, LYIMAGE);
	view.shrink = 1;
	SetEditorView(g_pEvent->GetPhase() == WM_PHASE_BUILD);
	if (IsLevel(g_pEvent->GetPhase()))
	{
		if (!GetClientRect(g_hWnd, &client) || client.right <= 0 || client.bottom <= 0) return; // minimized
		dimWindow.x = client.right;
		dimWindow.y = client.bottom;
		GetView(dimWindow, g_pDecor->GetDim(), &view);
	}

	bStep = ZoomIsStep() && g_pEvent->GetPhase() == WM_PHASE_BUILD;
	if (bStep) g_pEvent->BuildZoomBegin();
	bChange = (dim.x != view.dim.x || dim.y != view.dim.y || g_pPixmap->GetShrink() != view.shrink || dimHud.x != view.dimHud.x || dimHud.y != view.dimHud.y);
	if (bChange && !g_pPixmap->SetDim(view.dim, view.dimHud, view.shrink)) return; // not enough memory
	SetPictureRect(dimWindow, view.rect, view.rectHud);
	SetView(&view);
	g_viewDim = view.dim;

	rect = GetPictureRect();
	if (IsRectEmpty(&last)) last = rect;
	if (!bChange && EqualRect(&rect, &last)) return; // nothing has changed for the mouse
	last = rect;
	g_pEvent->AdaptView();
	if (bStep) g_pEvent->BuildZoomEnd();
}

void SetDecor()
{
	RECT rect;
	UINT phase;
	POINT posMouse;
	char  test[12];

	UpdateView();
	g_pEvent->LevelsStep(); // not in the original, like the next ones
	g_pEvent->HubsStep();
	g_pEvent->MapsStep();
	g_pEvent->TourStep();
	g_pPixmap->HudClear();
	g_pPixmap->MouseBackClear();
	posMouse = g_pEvent->GetLastMousePos();

	phase = g_pEvent->GetPhase();

	if (phase == WM_PHASE_PLAY || phase == WM_PHASE_PLAYTEST || phase == WM_PHASE_BUILD)
	{
		rect = RECT( 0, 0, g_viewDim.x, g_viewDim.y );
		g_pDecor->Build(rect);
	}
	else {
		rect = RECT( 0, 0, LXIMAGE, LYIMAGE );
		g_pPixmap->DrawImage(-1, 0, rect, 1);
	}

	g_pEvent->DrawButtons();
	g_bStepPicture = FALSE; // not in the original
	g_lastPhase = phase;
	g_pPixmap->SetMouseHud((phase == WM_PHASE_PLAY && RecIsShown()) || phase == WM_PHASE_BUILD, phase == WM_PHASE_BUILD); // not in the original: it is above the bar, or the panels of the editor
	g_pPixmap->MouseBackDraw();
}

// Not in the original: the main loop makes as many pictures per second as the player wants, and before
// each one the game goes on for the time since the last one.

static LONGLONG		g_timeGame;			// until when the game has gone on
static LONGLONG		g_timePicture;		// when the last picture was made
static LONGLONG		g_timeNext;			// when it's time for the next one

static LONGLONG GetCounter()
{
	LARGE_INTEGER counter;

	QueryPerformanceCounter(&counter);
	return counter.QuadPart;
}

static LONGLONG GetFrequency()
{
	static LARGE_INTEGER frequency = { 0 };

	if (frequency.QuadPart == 0) QueryPerformanceFrequency(&frequency);
	return frequency.QuadPart;
}

// Returns the time since a value of GetCounter, in milliseconds.

static double GetElapsed(LONGLONG start)
{
	return (GetCounter() - start) * 1000.0 / GetFrequency();
}

static BOOL IsFreeRate()
{
	return g_pEvent != NULL && IsRunning() && GetFrameRate() != RATE_ORIGINAL &&
		!g_pEvent->IsMovie() && !g_pEvent->IsMouseRelease();
}

static void NextPicture()
{
	LONGLONG step = GetFrequency() * g_timerInterval / 1000;	// time of one step
	LONGLONG now = GetCounter();
	LONGLONG time;

	if (g_pEvent->GetPhase() == WM_PHASE_VIDEO) // the level stands still behind this page
	{
		g_timeGame = g_timePicture = now;
		g_pEvent->RecVideoTimer();
		SetDecor();
		g_pPixmap->Display();
		return;
	}

	// If the computer is too slow, or the game was stopped, it doesn't try to catch up.
	if (now - g_timeGame > step * 2) g_timeGame = now - step;
	time = (now - g_timeGame) * STEPONE / step;
	if (SoloIsRecording()) time -= time % ((g_levelSpeed % SPEEDONE == 0) ? PARTUNIT : PARTUNIT * SPEEDONE); // the rest comes with the next picture
	g_timeGame += time * step / STEPONE;
	g_timePicture = now;

	NetStep();
	UpdateView(); // the sounds depend on the view
	UpdateTime(GetStepTime((int)time, FALSE));
	NetStep();
	SetDecor();
	g_pPixmap->Display();
}

// Waits until the next picture, or less if there is something else to do. Returns TRUE when it's time.
// It follows the screen as far as possible, because then every picture is shown for the same time.

static BOOL WaitPicture()
{
	static HANDLE hTimer = CreateWaitableTimerExW(NULL, NULL, 2, TIMER_ALL_ACCESS); // 2: high resolution
	double rate = (GetFrameRate() == RATE_SCREEN) ? 0 : GetFrameRate();
	double screen = GetScreenRate();
	double rest;
	LARGE_INTEGER due;

	// More pictures than the screen can show would only be work for the processor.
	if (rate == 0 || rate > screen - 1)
	{
		if (g_pPixmap->WaitTurn() || WaitScreen()) return TRUE;
		rate = 60;
	}

	rest = -GetElapsed(g_timeNext);
	if (rest > 750 / screen && WaitScreen()) rest = -GetElapsed(g_timeNext);
	if (rest < 0.25 || rest > 1000)
	{
		g_timeNext += (LONGLONG)(GetFrequency() / rate);
		if (GetElapsed(g_timeNext) > 0) g_timeNext = GetCounter() + (LONGLONG)(GetFrequency() / rate); // too slow
		return TRUE;
	}
	if (rest > 750 / screen) return FALSE;

	due.QuadPart = -(LONGLONG)(rest * 10000);
	if (hTimer != NULL && SetWaitableTimer(hTimer, &due, 0, NULL, NULL, FALSE)) MsgWaitForMultipleObjectsEx(1, &hTimer, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
	else MsgWaitForMultipleObjectsEx(0, NULL, (DWORD)rest + 1, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
	return FALSE;
}

// Restitue le jeu après une activation en mode fullScreen.

BOOL RestoreGame()
{
	if (g_pPixmap == NULL) return FALSE;

	g_pEvent->RestoreGame();
	return g_pPixmap->Restore();
}

// Libère le jeu avant une désactivation en mode fullScreen.

BOOL FlushGame()
{
	if (g_pPixmap == NULL) return FALSE;

	return g_pPixmap->Flush();
}

// Finished with all objects we use; release them.

static void FinishObjects(void)
{
	if (g_pEvent != NULL) g_pEvent->RecVideoStop(); // not in the original, like the next ones
	SoloLeave(TRUE); // the game that is still being recorded
	if (g_pEvent != NULL) g_pEvent->JointFlush();
	if (g_pEvent != NULL) g_pEvent->BuildSaveNow();
	RecordClose();

	if ( g_pMovie != NULL )
	{
		g_pEvent->StopMovie();

		delete g_pMovie;
		g_pMovie = NULL;
	}

	if ( g_pEvent != NULL )
	{
		delete g_pEvent;
		g_pEvent = NULL;
	}

	if ( g_pDecor != NULL )
	{
		delete g_pDecor;
		g_pDecor = NULL;
	}

	if (g_pSound != NULL )
	{
		g_pSound->StopMusic();

		delete g_pSound;
		g_pSound = NULL;
	}

	if (g_pNetwork != NULL )
	{
		delete g_pNetwork;
		g_pNetwork = NULL;
	}

	if ( g_pPixmap != NULL )
	{
		delete g_pPixmap;
		g_pPixmap = NULL;
	}
}

// Not in the original: goes to or from the full screen (Alt+Enter).

void ToggleFullScreen(HWND hWnd)
{
	g_bFullScreen = !g_bFullScreen;
	g_pEvent->SetFullScreen(g_bFullScreen);
	g_pPixmap->SetFullScreen(g_bFullScreen);
	SetWindowFullScreen(hWnd, g_bFullScreen);
	SetSetting(SET_FULLSCREEN, g_bFullScreen);
}

// Not in the original: the keys + and - change the zoom in a level, F9 shows the original view.

static BOOL TreatViewKey(UINT message, WPARAM key, LPARAM lParam)
{
	if (!IsLevel(g_pEvent->GetPhase()) || g_pEvent->IsMovie()) return FALSE;
	if (key != VK_ADD && key != VK_OEM_PLUS && key != VK_SUBTRACT && key != VK_OEM_MINUS && key != VK_F9) return FALSE;
	if ((g_pEvent->IsTalking() || BoxIsText() || NpcEditIsOpen()) && key != VK_F9) return FALSE; // he is typing them
	if (BoxIsMinus() && (key == VK_SUBTRACT || key == VK_OEM_MINUS)) return FALSE;

	if (message == WM_KEYDOWN)
	{
		if (key == VK_F9)
		{
			if (lParam & 0x40000000) return TRUE; // the key is held down
			SetOriginalView(!GetOriginalView());
		}
		else if (!GetOriginalView())
		{
			StepZoom((key == VK_ADD || key == VK_OEM_PLUS) ? 1 : -1);
		}
		ShowViewText();
	}
	return TRUE;
}

// Not in the original: messages about the window, which can now have any size.
// Returns TRUE if the message must not be handled further.

BOOL TreatWindow(HWND hWnd, UINT message, WPARAM wParam, LPARAM* pParam, LRESULT* pResult)
{
	static BOOL		bPressed[2] = { FALSE, FALSE };	// the left and the right button of the mouse, in this window
	PAINTSTRUCT		ps;
	MINMAXINFO*		pInfo;
	int				button;
	RECT			rect;
	POINT			pos;

	*pResult = 0;

	switch (message)
	{
	case WM_ENDSESSION: // Windows ends now, and perhaps the window is never closed
		if (wParam && g_pEvent != NULL)
		{
			g_pEvent->RecVideoStop();
			g_pEvent->JointFlush();
			g_pEvent->BuildSaveNow();
		}
		break;

	case WM_GETMINMAXINFO:
		pInfo = (MINMAXINFO*)*pParam;
		SetRect(&rect, 0, 0, LXIMAGE / 2, LYIMAGE / 2);
		AdjustWindowRect(&rect, GetWindowLong(hWnd, GWL_STYLE), FALSE);
		pInfo->ptMinTrackSize.x = rect.right - rect.left;
		pInfo->ptMinTrackSize.y = rect.bottom - rect.top;
		return TRUE;
	}

	if (g_pEvent == NULL) return FALSE;

	switch (message)
	{
	case WM_KEYDOWN:
	case WM_KEYUP:
		return TreatViewKey(message, wParam, *pParam);

	case WM_SYSKEYDOWN:
		if (wParam != VK_RETURN) break;
		if (!(*pParam & 0x40000000) && !g_pEvent->IsMouseRelease()) ToggleFullScreen(hWnd);
		return TRUE;

	case WM_SYSCHAR:
		return wParam == VK_RETURN; // no beep

	case WM_DISPLAYCHANGE:
		if (g_bFullScreen) SetWindowFullScreen(hWnd, TRUE); // takes the new size of the screen
		break;

	case WM_SIZE:
		if (wParam == SIZE_MINIMIZED) break;
		if (g_pEvent->IsMovie()) g_pMovie->Resize(hWnd);
		else g_pPixmap->Redisplay();
		break;

	case WM_ERASEBKGND:
		if (g_pEvent->IsMovie()) break;
		*pResult = 1; // the picture and the black bars cover everything
		return TRUE;

	case WM_PAINT:
		if (g_pEvent->IsMovie()) break;
		BeginPaint(hWnd, &ps);
		EndPaint(hWnd, &ps);
		g_pPixmap->Redisplay();
		return TRUE;

	case WM_SETCURSOR:
		// The arrows around the window are those of Windows.
		if (LOWORD(*pParam) != HTCLIENT || g_pEvent->IsMouseRelease())
		{
			*pResult = DefWindowProc(hWnd, message, wParam, *pParam);
			return TRUE;
		}
		if (g_mouseType == MOUSETYPEGRA) SetCursor(NULL); // the game draws its own pointer
		break;

	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
	case WM_MBUTTONDOWN:
	case WM_MBUTTONUP:
	case WM_LBUTTONDBLCLK:
	case WM_RBUTTONDBLCLK:
	case WM_MOUSEMOVE:
		pos.x = (short)LOWORD(*pParam);
		pos.y = (short)HIWORD(*pParam);
		// A window where the player picks files closes when he presses the button the second time. Only its release comes
		// here, and it would be a click on what is below: a button of the game doesn't look for more.
		if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) bPressed[0] = TRUE;
		if (message == WM_RBUTTONDOWN || message == WM_RBUTTONDBLCLK) bPressed[1] = TRUE;
		if (message == WM_LBUTTONUP || message == WM_RBUTTONUP)
		{
			button = (message == WM_RBUTTONUP);
			if (!bPressed[button]) return TRUE;
			bPressed[button] = FALSE;
		}
		if ((message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN) && !IsInPicture(pos)) return TRUE;
		pos = ClientToPicture(pos);
		*pParam = MAKELPARAM(pos.x, pos.y);
		break;
	}
	return FALSE;
}

LRESULT CALLBACK WindowProc(HWND hWnd, UINT message,
	WPARAM wParam, LPARAM lParam)
{
	static HINSTANCE   hInstance;
	POINT 			   mousePos, totalDim, iconDim;
	LRESULT			   result;
	static BOOL		   bGoesOn = FALSE;	// not in the original: the music has not been stopped

#if 0
	if (message != WM_TIMER)
	{
		char s[100];
		sprintf(s, "message=%d,%d\n", message, wParam);
		OutputDebug(s);
	}
#endif

	// La touche F10 envoie un autre message pour activer
	// le menu dans les applications Windows standard !
	if (message == WM_SYSKEYDOWN && wParam == VK_F10)
	{
		message = WM_KEYDOWN;
	}
	if (message == WM_SYSKEYUP && wParam == VK_F10)
	{
		message = WM_KEYUP;
	}

	if (g_pEvent != NULL && g_pEvent->RecVideoIsBusy()) // not in the original, like the next one
	{
		if (message == WM_SETCURSOR) return TRUE;
		if (message == WM_TIMER || message == WM_UPDATE || message == WM_ENDSESSION) return 0;
		if (message == WM_SIZE || message == WM_ACTIVATEAPP || message == WM_CLOSE || message == WM_SYSCOMMAND || message == WM_DROPFILES || message == WM_DISPLAYCHANGE ||
			(message >= WM_KEYFIRST && message <= WM_KEYLAST) || (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) || (message >= WM_USER && message < 0xC000))
		{
			PostMessage(hWnd, message, wParam, lParam);
			return 0;
		}
		return DefWindowProc(hWnd, message, wParam, lParam);
	}

	if (TreatWindow(hWnd, message, wParam, &lParam, &result)) return result;

	if (g_pEvent != NULL &&
		g_pEvent->TreatEvent(message, wParam, lParam)) return 0;

	switch (message)
	{
	case WM_TIMER:
	case WM_UPDATE:
		if (g_pEvent != NULL && !g_pEvent->IsMovie() && !g_pEvent->IsMouseRelease())  // pas de film en cours ?
		{
			g_pEvent->GetPhase(); // ?
			if (g_pEvent->GetPhase() == WM_PHASE_VIDEO) // not in the original, like the next one
			{
				if ((IsRunning() || g_pEvent->RecVideoIsRunning()) && GetElapsed(g_timePicture) > (g_pEvent->RecVideoIsRunning() ? 100 : 2 * g_timerInterval / 3)) NextPicture();
				if (g_timer > 0) g_timer--;
				break;
			}
			if (IsFreeRate())
			{
				// not in the original: the main loop makes the pictures, but not while the window is moved
				if (GetElapsed(g_timePicture) > 2 * g_timerInterval / 3) NextPicture();
				if (g_timer > 0) g_timer--;
				break;
			}
			NetStep(); // not in the original
			if (IsRunning()) // original: g_bActive
			{
				UpdateView(); // the sounds of this step depend on the view
				UpdateTime(GetStepTime(STEPONE - g_stepClock, TRUE)); // the original only has UpdateFrame here
				NetStep();
				SetDecor();
			}
			g_pPixmap->Display();
		}
		if (g_timer > 0) g_timer--;
		break;
	case WM_AIHELP: // not in the original: an AI app has asked for something
		if (g_pEvent != NULL && !g_pEvent->IsMovie()) g_pEvent->AiStep();
		break;
	case WM_DROPFILES: // not in the original: see evdrop.cpp
		SetForegroundWindow(hWnd);
		if (g_pEvent != NULL && !g_pEvent->IsMovie()) g_pEvent->DropFiles((HDROP)wParam);
		DragFinish((HDROP)wParam);
		if (g_pEvent == NULL || IsRunning() || g_pEvent->IsMovie()) return 0;
		SetDecor(); // the other window is still in front, but he sees what has happened
		g_pPixmap->Display();
		return 0;
	case WM_CREATE:
		hInstance = ((LPCREATESTRUCT)lParam)->hInstance;
		return 0;
		break;
	case WM_ACTIVATEAPP:
		g_bActive = (wParam != 0);
		if (g_pEvent != NULL)
		{
			g_pEvent->FlushInput();
			if (!g_bActive) g_pEvent->BuildLost(); // not in the original
		}
		if (g_bActive)
		{
			if (g_bFullScreen)
			{
				RestoreGame();
				g_lastPhase = 999;
			}
			if (!g_bFullScreen && g_bTermInit)
			{
				g_pPixmap->BackgroundCache(CHLITTLE, "little.blp", POINT( 256, 96 ), POINT( DIMLITTLEX , DIMLITTLEY ), TRUE);
				g_pPixmap->SetTransparent(CHLITTLE, RGB(0, 0, 255)); // bleu

				g_pPixmap->SavePalette();
				g_pPixmap->InitSysPalette();
			}
			SetWindowText(hWnd, "Blupi");
			if (g_pSound != NULL && !bGoesOn) g_pSound->RestartMusic(); // original: always
			bGoesOn = FALSE;
		}
		else // désactive ?
		{
			if (g_bFullScreen)
			{
				FlushGame();
			}
			bGoesOn = (g_pEvent != NULL && (g_pEvent->GetPhase() == WM_PHASE_BUILD || g_pEvent->GetPhase() == WM_PHASE_VIDEO)); // not in the original, see IsRunning
			if (bGoesOn) return 0;
			SetWindowText(hWnd, "Blupi -- stop");
			if (g_pSound != NULL) g_pSound->SuspendMusic();
		}
		return 0;

	case WM_SYSCOLORCHANGE:
		OutputDebug("Event WM_SYSCOLORCHANGE\n");
		break;

	case WM_QUERYNEWPALETTE:
		OutputDebug("Event WM_QUERYNEWPALETTE\n");
		break;

	case WM_PALETTECHANGED:
		OutputDebug("Event WM_PALLETECHANGED\n");
		break;

	case WM_DEVICECHANGE: // not in the original
		if (g_pEvent != NULL) g_pEvent->SetupJoysticks();
		break;

	case WM_DISPLAYCHANGE:
		OutputDebug("Event WM_DISPLAYCHANGE\n");
		break;

	case MM_MCINOTIFY:
		OutputDebug("Event MM_MCINOTIFY\n");
		if (g_pEvent->IsMovie()) // film en cours ?
		{
			if (wParam == MCI_NOTIFY_SUCCESSFUL)
			{
				g_pEvent->StopMovie();
			}
		}
		else
		{
			// if music finished, play it again. Otherwise assume that
			// it was aborted by the user or otherwise
			if (wParam == MCI_NOTIFY_SUCCESSFUL)
			{
				OutputDebug("Event MCI_NOTIFY_SUCCESSFUL\n");
				g_pSound->SuspendMusic();
				g_pSound->RestartMusic();
			}
			else
			{
				// The original calls SuspendMusic here too. But closing a music posts this message,
				// and it is only read once the next music has started: suspending now stops that one.
				g_pSound->SetSuspendSkip(0);
				char s[50];
				sprintf(s, "wParam=%d\n", wParam);
				OutputDebug(s);
			}
		}
		break;

	case WM_SETCURSOR:
		//			ChangeSprite();
		//			SetCursor(NULL); // pas de souris visible !
		return TRUE;

	case WM_LBUTTONDOWN:
		//?			Benchmark();
		GetCursorPos(&mousePos);
		ScreenToClient(hWnd, &mousePos);
		break;

	case WM_RBUTTONDOWN:
		break;

	case WM_MOUSEMOVE:
		break;

	case WM_KEYDOWN:
		switch (wParam)
		{
		case VK_F5:
			g_pEvent->SetSpeed(SPEEDONE);
			break;
		case VK_F6:
			g_pEvent->SetSpeed(SPEEDONE * 3 / 2); // original: 2, like the next ones
			break;
		case VK_F7:
			g_pEvent->SetSpeed(SPEEDONE * 2);
			break;
		case VK_F8:
			g_pEvent->SetSpeed(SPEEDONE * 3);
			break;
		}
		break;

	case WM_DESTROY:
#if MMTIMER
		timeKillEvent((UINT)g_updateTimer);
#else
		KillTimer(g_hWnd, 1);
#endif
		FinishObjects();
		PostQuitMessage(0);
		break;

	}

	return DefWindowProc(hWnd, message, wParam, lParam);
}

void CALLBACK TimerStep(UINT wTimerID, UINT msg,
	DWORD dwUser, DWORD dw1, DWORD dw2)
{
	if (IsRunning() && g_timer == 0) // original: g_bActive
	{
		g_timer = 1;
		PostMessage(g_hWnd, WM_UPDATE, 0, 0);
	}
}

// Erreur dans DoInit.

BOOL InitFail(const char *msg, BOOL bDirectX)
{
	char	buffer[100];

	if ( bDirectX ) strcpy(buffer, "DirectX Init FAILED\n(while ");
	else 			strcpy(buffer, "Error (");
	strcat(buffer, msg);
	strcat(buffer, ")");
	MessageBoxA(g_hWnd, buffer, TITLE, MB_OK);

	FinishObjects();
	DestroyWindow(g_hWnd);
	return FALSE;
}

int Benchmark()
{
	struct timeb tstruct;
	int        i, j, t1, t2, time;
	RECT    rect;
	POINT    dest;
	_MEMORYSTATUS mem;

	ftime(&tstruct);
	t1 = tstruct.millitm;

	for (j = 0; j < 10; j++)
	{
		UpdateFrame();
		SetDecor();
		g_pPixmap->Display();
	}

	ftime(&tstruct);
	t2 = tstruct.millitm;

	if (t1 > t2)  t2 += 1000;
	time = t2 - t1;

	mem.dwLength = 32;
	GlobalMemoryStatus(&mem);
	FILE* file = NULL;
	char        string[100];
	sprintf(string, "CheckTime = %d\r\nMemory = %d", time, mem.dwTotalPhys);  // original: 0x4351e0
	file = fopen("data\\time.blp", "wb");
	if (file == NULL)  return time;
	fwrite(string, strlen(string), 1, file);
	fclose(file);

	return time;
}

static BOOL DoInit(HINSTANCE hInstance, LPSTR lpCmdLine, int nCmdShow)
{
	WNDCLASSA 	   wc;
	POINT		   totalDim, iconDim;
	RECT		   rcRect;
	BOOL 		   bOK;

	bOK = ReadConfig(lpCmdLine);  // lit le fichier config.def
	ReadPlayerSettings();

	InitHInstance(hInstance);

	// Set up and register window class.
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WindowProc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = hInstance;
	//?	wc.hIcon         = LoadIcon(hInstance, IDI_APPLICATION);
	wc.hIcon = LoadIcon(hInstance, "IDR_MAINFRAME");
	wc.hCursor = LoadCursor(hInstance, "IDC_POINTER");
	wc.hbrBackground = GetStockBrush(BLACK_BRUSH);
	wc.lpszMenuName = NAME;
	wc.lpszClassName = NAME;
	RegisterClass(&wc);

	// Create a window.
	g_hWnd = CreateGameWindow(hInstance, NAME, TITLE);
	if (!g_hWnd) return FALSE;
	if (g_bFullScreen) SetWindowFullScreen(g_hWnd, TRUE);

	ShowWindow(g_hWnd, nCmdShow);
	UpdateWindow(g_hWnd);
	SetFocus(g_hWnd);

	ChangeSprite(SPRITE_WAIT);  // met le sablier maison

	if (!bOK)  // config.def pas correct ?
	{
		return InitFail("Game not correctly installed", FALSE);
	}

	// Crée le pixmap principal.
	g_pPixmap = new CPixmap;
	if (g_pPixmap == NULL) return InitFail("New pixmap", TRUE);

	// original: 0x40222a, DoInit never calls CPixmap::Create itself (CacheAll does), and the
	// palette is saved inside CacheAll
	g_pPixmap->SetBenchmarkSuccess(g_bBenchmarkSuccess);

	if (!g_pPixmap->CacheAll(TRUE, g_hWnd, g_bFullScreen, g_bTrueColorBack, g_bTrueColorDecor, g_mouseType, "init.blp", 0))
		return InitFail("CacheAll", TRUE);

	g_pSound = new CSound;
	if (g_pSound == NULL) return InitFail("New sound", TRUE);

	g_pSound->Create(g_hWnd);
	g_pSound->CacheAll();
	g_pSound->SetState(TRUE);
	g_pSound->SetCDAudio(g_bCDAudio);

	g_pNetwork = new CNetwork;
	if (g_pNetwork == NULL) return InitFail("New network", TRUE);

	// original: 0x40233c..0x402375 has no CreateProvider call here (CEvent::NetCreate does it)

	g_pMovie = new CMovie;
	if (g_pMovie == NULL) return InitFail("New movie", FALSE);

	g_pMovie->Create();

	g_pDecor = new CDecor;
	if (g_pDecor == NULL) return InitFail("New decor", FALSE);

	g_pDecor->Create(g_hWnd, g_pSound, g_pPixmap, g_pNetwork);

	g_pEvent = new CEvent;
	if (g_pEvent == NULL) return InitFail("New event", FALSE);

	g_pEvent->Create(hInstance, g_hWnd, g_pPixmap, g_pDecor, g_pSound, g_pNetwork, g_pMovie);
	g_pEvent->UseSettings();
	AiBegin(g_hWnd);
	g_pEvent->SetFullScreen(g_bFullScreen);
	g_pEvent->SetMouseType(g_mouseType);

#if _INTRO
	g_pEvent->ChangePhase(WM_PHASE_INTRO1);
#else
	g_pEvent->ChangePhase(WM_PHASE_INIT);
#endif

	g_bTermInit = TRUE;
	return TRUE;
}

#if THREAD
// Thread d'affichage.

static void ThreadDisplay(char* MyID)
{
	UINT    phase;

	do
	{
		phase = g_pEvent->GetPhase();
		if (phase == WM_PHASE_PLAY)
		{
			// Wait for display to be available, then lock it.
			WaitForSingleObject(g_hScreenMutex, INFINITE);

			SetDecor();
			g_pPixmap->Display();

			// Clear screen lock.
			ReleaseMutex(g_hScreenMutex);
		}
	}
	// Repeat while RunMutex is still taken.
	while (WaitForSingleObject(g_hRunMutex, 10L) == WAIT_TIMEOUT);
}
#endif

// Not in the original: the game opens data\, image08\, image16\ and sound\ relative to the
// current directory. When it is started from somewhere else, use the folder of the program.

static void SetGameDirectory()
{
	WCHAR	path[MAX_PATH];
	WCHAR*	pName;
	DWORD	lg;

	if ( GetFileAttributes("data\\config.def") != INVALID_FILE_ATTRIBUTES )  return;

	lg = GetModuleFileNameW(NULL, path, MAX_PATH);
	if ( lg == 0 || lg >= MAX_PATH )  return;

	pName = wcsrchr(path, '\\');
	if ( pName == NULL )  return;
	pName[1] = 0;
	SetCurrentDirectoryW(path);
}

int WINAPI WinMain (HINSTANCE hInstance, HINSTANCE hPrevInstance,
					LPSTR lpCmdLine, int nCmdShow)
{
	MSG		msg;
	LPTIMECALLBACK timeStep;

	if ( AiServerRun(lpCmdLine) )  return 0;			// not in the original: not the game, but its helper for an AI app

	SetGameDirectory();
	InitWindowDpi();

	if ( !SetupGameFiles(hInstance) )  return FALSE;	// not in the original

	if ( !DoInit(hInstance, lpCmdLine, nCmdShow) )
	{
		return FALSE;
	}

	Benchmark();
	
#if MMTIMER
	g_updateTimer = timeSetEvent(g_timerInterval, g_timerInterval / 4, TimerStep, NULL, TIME_PERIODIC);
#else
	SetTimer(g_hWnd, 1, g_timerInterval, NULL);
#endif

#if THREAD
	g_hScreenMutex = CreateMutex(NULL, FALSE, NULL);
	g_hRunMutex = CreateMutex(NULL, TRUE, NULL);
	g_threadNr = 0;

	g_hThread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)ThreadDisplay, 0, DETACHED_PROCESS, &g_threadID);
#endif

	while ( TRUE )
	{
		if ( PeekMessage(&msg, NULL, 0,0, PM_NOREMOVE) )
		{
			if ( !GetMessage(&msg, NULL, 0, 0) )
			{
				return msg.wParam;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		else if (g_pEvent != NULL && g_pEvent->RecVideoIsRunning()) // not in the original, like the next one
		{
			g_pEvent->RecVideoStep();
			g_pPixmap->DisplayMouse();
		}
		else if (IsFreeRate())
		{
			if (WaitPicture()) NextPicture();
		}
		else
		{
			// make sure we go to sleep if we have nothing else to do
			// (the original only does it when the game is not active)
			DWORD wait = (g_pPixmap != NULL) ? g_pPixmap->DisplayMouse() : INFINITE;
			if (g_bNetwork) // the others should not have to wait for the next step
			{
				NetStep();
				wait = min(wait, 5);
			}
			MsgWaitForMultipleObjectsEx(0, NULL, wait, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
		}
	}

	return msg.wParam;
}