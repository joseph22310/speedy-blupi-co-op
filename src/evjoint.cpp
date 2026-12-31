// EvJoint.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "build.h"
#include "game.h"
#include "joint.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: several players build a level together, see joint.h. This is what they see of it.
//
// - The host chooses one of his own levels in the lobby. The button on its small picture opens the editor, for all who are
//   there. Who leaves it is back in the lobby. As long as the host builds, the same button brings him to the others again.
// - They see the mice and the names of the others, and can write to them with the key T.
// - Each one can try the level out. The others don't see this, and go on.
// - If the host leaves the editor, it is over for all. The level is in his file then: data\u001-001.blp... How it was before
//   is next to it, with the ending .old.

#define EDGELEFT		80		// where the names and arrows can be, in the original pixels
#define EDGETOP			80
#define EDGERIGHT		60
#define EDGEBOTTOM		60
#define TIPDIST			9		// from the tip of the arrow to its middle

static POINT	g_view;					// where this player was before he has tried the level out
static BOOL		g_bView = FALSE;
static BOOL		g_bFirst = FALSE;		// can they use the blocks of the first game?
static BOOL		g_bEditor = FALSE;		// what is on the screen is this editor, not the one for one player
static BOOL		g_bBackup;				// the file from before is there
static BOOL		g_bFailed;				// the level could not be saved, and he knows it

// The items of the first game are only there if all have their pictures.

BOOL FirstItemsAreThere()
{
	return JointIsHere() ? g_bFirst : HasFirstGame();
}

BOOL CEvent::HasFirstItems()
{
	return FirstItemsAreThere();
}

void CEvent::JointTell(BOOL bLobby, int text, const char* pName)
{
	char	res[200], line[300];

	LoadString(text, res, sizeof(res));
	sprintf(line, res, pName);
	if (bLobby)
	{
		CoopPushChat(line);
		return;
	}
	line[99] = 0;
	TalkPush(line);
}

/////////////////////////////////////////////////////////////////////////////
// The lobby

void CEvent::JointLobby()
{
	BOOL	bOwn = (CoopGetMission() > COOP_CUSTOM && m_bDrawMap);

	SetHide(WM_BUTTON39, CoopIsHost() ? !bOwn : !JointIsOn());
	SetEnable(WM_BUTTON39, CoopGetState() == COOP_LOBBY);
	SetState(WM_BUTTON39, JointIsOn());
	SetTip(WM_BUTTON39, CoopIsHost() ? TX_BUTTON_JOINT : TX_BUTTON_JOINTIN);
}

void CEvent::JointButton()
{
	if (CoopIsHost()) JointBegin();
	else if (JointIsOn()) JointOpen();
}

// The host begins with it.

BOOL CEvent::JointBegin()
{
	static BuildState	state;
	LevelTeams*	pTeams;
	DescFile	desc;
	BYTE*		pLevel;
	int			size, player;
	BOOL		bOK;

	if (CoopGetState() != COOP_LOBBY || CoopGetMission() <= COOP_CUSTOM) return FALSE;
	pLevel = CustomRead(CoopGetMission(), &size);
	if (pLevel == NULL)
	{
		JointTell(TRUE, TX_CUSTOMBAD);
		return FALSE;
	}
	if (CoopGetGame() == GAME_FIRST && !CoopHasFirstGame())
	{
		free(pLevel);
		JointTell(TRUE, TX_CUSTOMNOFIRST);
		return FALSE;
	}
	SetGame(CoopGetGame());
	pTeams = GetLevelTeams((DescFile*)pLevel);
	if (pTeams != NULL) pTeams->bUse = TRUE;
	bOK = m_pDecor->ReadLevel(pLevel, size);
	free(pLevel);
	if (!bOK) return FALSE;
	m_pDecor->FillDesc(&desc);
	m_pDecor->UndoKeep(&state);
	if (!JointHost(&desc, &state, CoopGetGame(), CoopGetMission(), m_pDecor->GetTune())) return FALSE;

	g_bBackup = g_bFailed = FALSE;
	if (!JointOpen()) return FALSE;
	player = CoopFindOldJoint();
	if (player != -1 && !JointIsOut(player)) JointTell(FALSE, TX_JOINTOLD, CoopGetName(player));
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The editor

// Takes the level as it is now.

BOOL CEvent::JointRead()
{
	BYTE*		pLevel;
	LevelTeams*	pTeams;
	int			size;
	BOOL		bOK;

	pLevel = JointGetFile(&size);
	if (pLevel == NULL) return FALSE;
	pTeams = GetLevelTeams((DescFile*)pLevel);
	if (pTeams != NULL) pTeams->bUse = TRUE; // see CDecor::Read
	if (g_bView) ((DescFile*)pLevel)->posDecor = g_view;
	g_bView = FALSE;
	bOK = m_pDecor->ReadLevel(pLevel, size);
	free(pLevel);
	return bOK;
}

BOOL CEvent::JointOpen()
{
	if (!JointIsOn()) return FALSE;
	CoopKeepCheats(TRUE);
	SetGame(JointGetGame());
	m_bPrivate = TRUE;
	m_private = JointGetMission() - COOP_CUSTOM;
	g_bView = FALSE;
	g_bFirst = CoopHasFirstGame();
	if (!JointRead())
	{
		m_bPrivate = FALSE;
		if (CoopIsHost()) JointEnd();
		return FALSE;
	}
	m_pDecor->UndoForget(); // the steps of the usual editor belong to another level
	g_bEditor = TRUE;
	TalkEnter();
	JointSetHere(JOINT_BUILDS);
	FlushInput();
	if (!ChangePhase(WM_PHASE_BUILD) || m_phase != WM_PHASE_BUILD) return FALSE;
	JointTell(FALSE, CoopIsHost() ? TX_JOINTHELLOHOST : TX_JOINTHELLO);
	return TRUE;
}

// For ChangePhase: this player wants to try the level out, comes back from it, or leaves the editor. Returns FALSE if it is
// the same as with one player.

BOOL CEvent::JointPhase(UINT* pPhase)
{
	DescFile	desc;

	if (!JointIsHere())
	{
		if (*pPhase == WM_PHASE_BUILD) g_bEditor = FALSE;
		if (!g_bEditor) return FALSE;
		if (*pPhase != WM_PHASE_PLAYTEST && *pPhase != WM_PHASE_QUITPLAYTEST && (*pPhase != WM_PHASE_INFO || m_phase != WM_PHASE_BUILD)) return FALSE;

		// It is over this moment. The level must not come into a file of this player.
		g_bEditor = FALSE;
		ChangePhase((CoopGetState() == COOP_LOBBY) ? GetLobbyPhase() : WM_PHASE_SESSION);
		return TRUE;
	}
	if (*pPhase == WM_PHASE_PLAYTEST)
	{
		m_pDecor->FillDesc(&desc);
		g_view = desc.posDecor;
		g_bView = TRUE;
		JointSetHere(JOINT_TESTS);
		return FALSE;
	}
	if (*pPhase == WM_PHASE_QUITPLAYTEST)
	{
		JointRead();
		JointSetHere(JOINT_BUILDS);
		*pPhase = WM_PHASE_BUILD;
		return FALSE;
	}
	if (m_phase != WM_PHASE_BUILD || *pPhase != WM_PHASE_INFO) return FALSE;
	JointQuit();
	return TRUE;
}

void CEvent::JointQuit()
{
	BYTE*	pLevel;
	int		size;
	BOOL	bOK;

	if (!CoopIsHost())
	{
		g_bEditor = FALSE;
		JointSetHere(JOINT_AWAY);
		ChangePhase(GetLobbyPhase());
		JointTell(TRUE, TX_JOINTON);
		return;
	}
	bOK = !JointMustSave(TRUE) || JointSave();
	if (!bOK && !g_bFailed) // he can make room for it, for example
	{
		g_bFailed = TRUE;
		JointTell(FALSE, TX_JOINTKEEP);
		return;
	}
	g_bEditor = FALSE;
	JointEnd();
	pLevel = CustomRead(CoopGetMission(), &size);
	if (pLevel != NULL) CoopSetPreview(CoopGetMission(), pLevel, size); // the others see it on the small picture, and can keep it
	free(pLevel);
	ChangePhase(GetLobbyPhase());
	if (!bOK) JointTell(TRUE, TX_JOINTFAIL);
}

// The program ends.

void CEvent::JointFlush()
{
	if (JointMustSave(TRUE)) JointSave();
}

// Writes the file of the host. If something goes wrong, the old one is still there.

BOOL CEvent::JointSave()
{
	char	path[MAX_PATH], temp[MAX_PATH], old[MAX_PATH];
	BYTE*	pLevel;
	BYTE*	pOld;
	int		size, sizeOld;
	DWORD	number = 0;
	BOOL	bOK;

	pLevel = JointGetFile(&size);
	if (pLevel == NULL)
	{
		JointSaveFailed();
		return FALSE;
	}
	m_pDecor->GetMissionPath(path, CustomSave(), JointGetMission() - COOP_CUSTOM, TRUE);
	pOld = LevelReadFile(path, MAXLEVELFILE, &sizeOld);
	if (pOld != NULL && sizeOld >= (int)sizeof(DescFile)) number = LevelGetNumber(pOld);
	free(pOld);
	LevelSetNumber(pLevel, (number != 0) ? number : LevelNewNumber());
	VersionKeep(LevelGetNumber(pLevel), path, pLevel, size, FALSE);
	strcpy(temp, path);
	strcpy(temp + strlen(temp) - 3, "new");
	bOK = LevelWriteFile(temp, pLevel, size);
	if (bOK)
	{
		if (!g_bBackup)
		{
			strcpy(old, path);
			strcpy(old + strlen(old) - 3, "old");
			SetFileAttributes(old, FILE_ATTRIBUTE_NORMAL);
			CopyFile(path, old, FALSE);
			SetFileAttributes(old, FILE_ATTRIBUTE_NORMAL);
			g_bBackup = TRUE;
		}
		bOK = MoveFileEx(temp, path, MOVEFILE_REPLACE_EXISTING);
		if (!bOK) remove(temp);
	}
	free(pLevel);
	if (bOK) g_bFailed = FALSE;
	else     JointSaveFailed();
	return bOK;
}

// For each picture.

void CEvent::JointStep()
{
	if (!JointIsOn()) return;
	if (JointMustSave(FALSE) && !JointSave() && m_phase == WM_PHASE_BUILD) JointTell(FALSE, TX_JOINTFAIL);
	if (!JointIsHere() || m_phase != WM_PHASE_BUILD) return;
	if (JointHasChanged())
	{
		m_pDecor->UndoTake(JointGetLevel());
		BuildButtons();
	}
	if (!BuildIsPanel() || BoxIsOpen()) JointSetMouse(m_pDecor->GetPosView() + m_pDecor->ViewLimitPos(BuildGetMouse()));
}

// See COOPEVENT_JOINT.

void CEvent::JointTreat(CoopEvent* pEvent)
{
	switch (pEvent->value)
	{
	case COOPJOINT_BEGIN:
		if ((IsCoopLobby() || m_phase == WM_PHASE_MULTI) && JointOpen()) return;
		CoopChange(); // he still looks at the end of a level, for example
		break;

	case COOPJOINT_END:
		CoopChange();
		break;

	case COOPJOINT_OUT:
		g_bEditor = FALSE;
		FlushInput();
		ChangePhase(GetLobbyPhase());
		JointTell(TRUE, TX_JOINTEND);
		break;

	case COOPJOINT_OLD:
		JointTell(FALSE, TX_JOINTOLD, CoopGetName(pEvent->player));
		break;

	case COOPJOINT_HERE:
	case COOPJOINT_AWAY:
		if (JointIsHere()) JointTell(FALSE, (pEvent->value == COOPJOINT_HERE) ? TX_JOINTHERE : TX_JOINTAWAY, CoopGetName(pEvent->player));
		break;
	}
}

/////////////////////////////////////////////////////////////////////////////
// Draws the mice of the others with their names. If one is outside of the picture, an arrow at the edge points to it.

void CEvent::JointDraw()
{
	POINT	pos, arrow, view = m_pDecor->GetPosView(), dim = IsHud() ? GetHudDim() : g_viewDim;
	RECT	name[MAXCOOP], rect, part;
	char	text[COOP_NAME + 1];
	double	dx, dy, zoom;
	int		i, j, width, nb = 0;
	BOOL	bInside;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (i == CoopGetSelf() || !JointGetMouse(i, &pos)) continue;
		strcpy(text, CoopGetName(i));
		width = GetTextWidth(text, FONTLITTLE);

		pos = pos - view;
		bInside = (pos.x >= 0 && pos.x < g_viewDim.x && pos.y >= 0 && pos.y < g_viewDim.y);
		if (IsHud()) pos = ViewToHud(pos);
		if (bInside)
		{
			dx = dy = -1;
			arrow = POINT(pos.x + TIPDIST, pos.y + TIPDIST);
		}
		else
		{
			// From the middle of the picture towards it, up to the edge.
			dx = pos.x - dim.x / 2;
			dy = pos.y - dim.y / 2;
			zoom = 1;
			if (dx < 0) zoom = min(zoom, (EDGELEFT - dim.x / 2) / dx);
			if (dx > 0) zoom = min(zoom, (dim.x - EDGERIGHT - dim.x / 2) / dx);
			if (dy < 0) zoom = min(zoom, (EDGETOP - dim.y / 2) / dy);
			if (dy > 0) zoom = min(zoom, (dim.y - EDGEBOTTOM - dim.y / 2) / dy);
			arrow = POINT(dim.x / 2 + (int)floor(dx * zoom + 0.5), dim.y / 2 + (int)floor(dy * zoom + 0.5));
		}
		m_pPixmap->QuickIcon(CHARROW, GetArrowIcon(CoopGetLook(i), dx, dy), POINT(arrow.x - DIMARROW / 2, arrow.y - DIMARROW / 2));

		pos.x = max(2, min(bInside ? arrow.x + DIMARROW / 2 - 4 : arrow.x - width / 2, dim.x - width - 2));
		pos.y = min(bInside ? arrow.y + 2 : arrow.y + DIMARROW / 2, dim.y - DIMLITTLEY - 2);
		for (j = 0; j < nb; j++) // several of them at the same place
		{
			rect = RECT(pos.x, pos.y, pos.x + width, pos.y + DIMLITTLEY);
			if (!IntersectRect(&part, &rect, &name[j])) continue;
			pos.y = name[j].top - DIMLITTLEY;
			j = -1;
		}
		name[nb++] = RECT(pos.x, pos.y, pos.x + width, pos.y + DIMLITTLEY);
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
	}
}
