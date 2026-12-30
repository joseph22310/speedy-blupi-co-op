// EvDrop.cpp
//

#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "joint.h"
#include "misc.h"
#include "pickfile.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "tune.h"
#include "view.h"

void FitText(char* pText, int width);	// evcoop.cpp

// Not in the original: files that the player drops on the window, and the own music of a level (tune.h).
//
// - Levels, zip files and folders are imported at once, like on the page for it (evimport.cpp). This page shows then what has
//   happened. Only in the editor, he stays where he is.
// - A MIDI file becomes the music of the level whose page or editor is open.
//
// While he plays, or is with others, nothing can be dropped. Then the pointer of Windows shows it.

static BOOL CanDropLevels(UINT phase)
{
	return phase == WM_PHASE_INIT || phase == WM_PHASE_GAMER || phase == WM_PHASE_LEVELS || phase == WM_PHASE_IMPORT ||
		phase == WM_PHASE_INFO || phase == WM_PHASE_READDESIGN || phase == WM_PHASE_BUILD;
}

static BOOL CanDropMusic(UINT phase)
{
	return phase == WM_PHASE_INFO || phase == WM_PHASE_MUSIC || phase == WM_PHASE_BUILD;
}

BOOL CEvent::DropIsPossible()
{
	if (CoopIsOn() || m_bDemoPlay || m_bBuildOfficialMissions) return FALSE;
	if (m_phase == WM_PHASE_INIT || m_phase == WM_PHASE_GAMER) return TRUE;
	return m_bPrivate && (CanDropLevels(m_phase) || CanDropMusic(m_phase));
}

// For ChangePhase.

void CEvent::DropAccept()
{
	DragAcceptFiles(m_hWnd, DropIsPossible());
}

void CEvent::DropFiles(void* hDrop)
{
	WCHAR**	ppPath;
	WCHAR*	pMusic = NULL;
	UINT	nb = DragQueryFileW((HDROP)hDrop, 0xFFFFFFFF, NULL, 0), i, lg;
	int		nbLevel = 0;

	if (!DropIsPossible() || nb == 0) return;
	ppPath = (WCHAR**)calloc(nb, sizeof(WCHAR*));
	if (ppPath == NULL) return;
	for (i = 0; i < nb; i++)
	{
		lg = DragQueryFileW((HDROP)hDrop, i, NULL, 0);
		ppPath[nbLevel] = (WCHAR*)calloc(lg + 1, sizeof(WCHAR));
		if (ppPath[nbLevel] == NULL) continue;
		DragQueryFileW((HDROP)hDrop, i, ppPath[nbLevel], lg + 1);
		if (!TuneIsFile(ppPath[nbLevel])) nbLevel++;
		else if (pMusic == NULL)
		{
			pMusic = ppPath[nbLevel];
			ppPath[nbLevel] = NULL;
		}
		else free(ppPath[nbLevel]);		// a level has only one
	}

	if (nbLevel > 0 && CanDropLevels(m_phase)) DropLevels(ppPath, nbLevel);
	else if (pMusic != NULL && CanDropMusic(m_phase))
	{
		if (m_phase == WM_PHASE_INFO) ChangePhase(WM_PHASE_MUSIC);
		TuneTake(pMusic);
	}
	else if (pMusic != NULL) DropLevels(NULL, 0);	// it tells him where to drop it

	for (i = 0; i < (UINT)nbLevel; i++) free(ppPath[i]);
	free(ppPath);
	free(pMusic);
}

void CEvent::DropLevels(WCHAR** ppPath, int nb)
{
	int		result, value;

	if (m_phase == WM_PHASE_BUILD)
	{
		result = ImportDrop(ppPath, nb, TRUE, &value);
		if (result != 0) ShowNote(result, value);
		return;
	}
	if (m_phase == WM_PHASE_INIT) ChangePhase(WM_PHASE_GAMER);	// it reads the save
	m_bPrivate = TRUE;
	if (m_phase == WM_PHASE_GAMER) ChangePhase(WM_PHASE_LEVELS);
	if (m_phase != WM_PHASE_IMPORT) ChangePhase(WM_PHASE_IMPORT);
	if (m_phase == WM_PHASE_IMPORT) ImportDrop(ppPath, nb, FALSE, &value);
}

/////////////////////////////////////////////////////////////////////////////
// The own music of a level

static int		g_problem = 0;			// a text for the page of the music
static WCHAR*	g_pPick = NULL;

static void UsePick(const WCHAR* pPath, BOOL bFolder)
{
	if (g_pPick == NULL) g_pPick = _wcsdup(pPath);
}

// Reads this file. The level has it now, and on its page he hears it.

void CEvent::TuneTake(const WCHAR* pPath)
{
	int		result, tune = TuneReadFile(pPath, &result);

	g_problem = (result == TUNE_OK) ? 0 : (result == TUNE_LARGE) ? TX_TUNELARGE : TX_TUNEBAD;
	if (tune != 0) m_pDecor->SetTune(tune);
	if (m_phase == WM_PHASE_MUSIC)
	{
		if (tune != 0) ChangePhase(m_phase);
		return;
	}
	if (tune != 0) BuildTouch();
	if (tune != 0) ShowNoteName(TX_TUNE, TuneGetName(tune));
	else           ShowNote(g_problem);
	g_problem = 0;
}

void CEvent::TunePick()
{
	char	text[100];
	WCHAR	title[100] = { 0 };

	LoadString(TX_TUNETIP, text, 100);
	MultiByteToWideChar(CP_ACP, 0, text, -1, title, 99);
	if (PickFiles(m_hWnd, PICK_MUSIC, title, UsePick) && g_pPick != NULL && m_phase == WM_PHASE_MUSIC) TuneTake(g_pPick);
	free(g_pPick);
	g_pPick = NULL;
}

void CEvent::TuneInit(UINT oldPhase)
{
	BOOL	bOwn = m_pDecor->GetTune() >= TUNE_FIRST;
	int		i;

	if (oldPhase != WM_PHASE_MUSIC) g_problem = 0;
	for (i = 0; i < 11; i++) SetState(WM_BUTTON1 + i, !bOwn && i == m_pDecor->GetMusic());
	SetState(WM_BUTTON12, bOwn);
	SetHide(WM_BUTTON12, m_bBuildOfficialMissions || !m_bPrivate);
}

void CEvent::TuneButton(UINT message)
{
	if (message == WM_BUTTON12)
	{
		TunePick();
		return;
	}
	if (message < WM_BUTTON1 || message > WM_BUTTON11) return;
	g_problem = 0;
	m_pDecor->SetMusic(message - WM_BUTTON1);
	ChangePhase(m_phase);
}

void CEvent::TuneDraw()
{
	char	res[100], text[300];
	int		tune = m_pDecor->GetTune();

	if (m_bBuildOfficialMissions || !m_bPrivate) return;
	LoadString((g_problem != 0) ? g_problem : (tune >= TUNE_FIRST) ? TX_TUNE : TX_TUNEHINT, res, 100);
	sprintf(text, res, TuneGetName(tune));
	FitText(text, 308);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 334), text, (g_problem != 0) ? FONTGOLD : FONTWHITE);
}
