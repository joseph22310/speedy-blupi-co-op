// EvHub.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "coop.h"
#include "def.h"
#include "event.h"
#include "folders.h"
#include "hub.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"
#include "text.h"
#include "record.h"
#include "resource.h"

// Not in the original: a hub of the player as a game (hubgame.h). It is like the games themselves: from the main hub through its doors
// into the levels, and back again.

static int	g_tell = 0;			// a text for the level that comes next

/////////////////////////////////////////////////////////////////////////////
// The pages

// While he plays, only these pages are there. With any other one it is over.

static BOOL IsInGame(UINT phase)
{
	static const UINT	table_phase[] = { WM_PHASE_PLAY, WM_PHASE_STOP, WM_PHASE_HELP, WM_PHASE_SETUPp, WM_PHASE_KEYSp, WM_PHASE_KEYS, WM_PHASE_CHEAT, WM_PHASE_GAMEREADp, WM_PHASE_GAMEWRITE,
		WM_PHASE_QUITPLAY, WM_PHASE_LOST, WM_PHASE_WINMOVIE, WM_PHASE_WIN, WM_PHASE_INSERT };
	int		i;

	for ( i=0 ; i<sizeof(table_phase)/sizeof(table_phase[0]) && table_phase[i] != phase ; i++ );
	return i < sizeof(table_phase)/sizeof(table_phase[0]);
}

UINT CEvent::HubGetPage()
{
	return g_hubGame.bPage ? WM_PHASE_GAMER : WM_PHASE_INFO;
}

/////////////////////////////////////////////////////////////////////////////
// The page that exports a level. A hub leaves the game with all its levels: hubzip.cpp.

BOOL CEvent::HubIsExport()
{
	return !m_bBuildOfficialMissions && HubIsLevel(m_gamer, GetWorld());
}

static int	g_badRoot = 0;		// it wasn't possible to export this hub...
static int	g_badLevel;			// ...because of this level
static DWORD	g_exportTime = 0;	// the page was there at this moment

BOOL CEvent::HubDoExport()
{
	char	path[MAX_PATH+30];
	int		lg;
	BOOL	bOK;

	AddUserExportPath(path, m_textInput);
	lg = strlen(path)-4;						// ".xch"
	path[lg] = 0;
	if ( lg < 4 || _stricmp(path+lg-4, ".zip") != 0 )  strcat(path, ".zip");
	bOK = HubExport(path, m_gamer, GetWorld(), GetNetName(), &g_badLevel);
	g_badRoot = bOK ? 0 : GetWorld();
	g_exportTime = GetTickCount();		// this can take a while
	return bOK;
}

void CEvent::HubDrawExport()
{
	static int	nb, root = 0;
	std::vector<int>	level;
	char	res[100], text[150];

	if ( !HubIsExport() )  return;
	if ( root != GetWorld() || GetTickCount()-g_exportTime > 1000 )
	{
		nb = HubGetAll(m_gamer, GetWorld(), &level);
		g_badRoot = 0;				// the page comes again
	}
	root = GetWorld();
	g_exportTime = GetTickCount();
	LoadString((g_badRoot != root) ? TX_HUBEXPORT : (g_badLevel != 0) ? TX_HUBBADLEVEL : TX_HUBBADFILE, res, 100);
	sprintf(text, res, (g_badRoot == root) ? g_badLevel : nb-1);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE/2 - GetTextWidth(text)/2, 372), text, FONTWHITE);
}

// Another page comes. This can be another one than the player has chosen.

void CEvent::HubPhase(UINT* pPhase)
{
	if ( CoopIsOn() || RecIsShown() || IsDemo() )  return;
	if ( !HubGameIsOn() )
	{
		// The page of a level that is a hub: he plays all of it.
		if ( *pPhase == WM_PHASE_PLAY && (m_phase == WM_PHASE_INFO || m_phase == WM_PHASE_PLAYMOVIE) && LevelsAreMine() )  HubGameBegin(m_gamer, m_gamer, m_private, FALSE);
		return;
	}
	if ( m_phase == WM_PHASE_LOST && *pPhase == WM_PHASE_INFO )  *pPhase = WM_PHASE_PLAY;		// the key Esc: like the button
	if ( m_phase == WM_PHASE_WIN && *pPhase == WM_PHASE_GAMER )  *pPhase = HubGetPage();
	if ( *pPhase == WM_PHASE_QUITPLAY )
	{
		if ( HubGameBack() )
		{
			m_phase = WM_PHASE_PLAY;		// another level: it is read
			*pPhase = WM_PHASE_PLAY;
		}
		else  *pPhase = HubGetPage();
	}
	if ( !IsInGame(*pPhase) )  HubGameEnd();
}

// The level that comes next. If it isn't there any more, back to the hub before it. FALSE: there is no hub either.

BOOL CEvent::HubRead()
{
	while ( !m_pDecor->Read(g_hubGame.owner, g_hubGame.level, TRUE) )
	{
		g_tell = TX_HUBMISSING;
		if ( !HubGameBack() )  return FALSE;
	}
	m_pDecor->HubPrepare();
	if ( HasAllMissions() )  m_pDecor->HubOpenAll();
	return TRUE;
}

void CEvent::HubTell()
{
	char	text[100];

	if ( g_tell == 0 )  return;
	LoadString(g_tell, text, 100);
	m_pDecor->NotifPush(text);
	g_tell = 0;
}

// CDecor::IsTerminated isn't 0 any more.

void CEvent::HubTerm(int term)
{
	int		lives = m_pDecor->GetNbVies();

	if ( term == -1 )
	{
		HubGameLost(TRUE);
		ChangePhase(WM_PHASE_LOST);
		return;
	}
	HubGameSetLives(lives);
	if ( term >= HUBTERM )
	{
		if ( HubGameDoor(term-HUBTERM) )  ChangePhase(WM_PHASE_PLAY);
		else                              ChangePhase(HubGetPage());
		return;
	}
	ChangePhase(HubGameWin(m_pDecor->HasFoundKey()) ? WM_PHASE_WINMOVIE : WM_PHASE_PLAY);
}
