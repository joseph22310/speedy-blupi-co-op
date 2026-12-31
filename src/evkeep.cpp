// EvKeep.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "folders.h"
#include "game.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "settings.h"
#include "text.h"

// Not in the original: a level that somebody has made with the editor becomes one of the player's own ones (data\u*.blp).
//
// - The others in a game can keep the levels of the host, unless he has switched it off (SET_COOPKEEP). They have a button
//   for it in the lobby, on the small picture of the level, and in the pause menu.
// - It is also in the recording of a game (WM_PHASE_RECORDS). There, a player gets a level back that he has deleted or
//   changed. If he was not the host, it is only possible if the host has allowed it then.

enum { TAKE_NEW, TAKE_HAVE, TAKE_FULL, TAKE_FAIL };

static char		g_text[200] = "";		// what has happened, for the pause menu

// The level goes to the first free place of this save. If it is already there, nothing is written.

int CEvent::TakeLevel(BYTE* pLevel, int size, int* pNumber)
{
	char		path[MAX_PATH];
	LevelFile*	pList;
	const LevelInfo*	pInfo;
	ULONGLONG	mark;
	int			i, nb, place = 1, have = 0;

	if (pLevel == NULL || !CoopCheckLevel(pLevel, size)) return TAKE_FAIL;
	LevelSetNumber(pLevel, 0); // it is another level now, see buildsave.cpp
	mark = LevelGetMark(pLevel, size);
	nb = LevelsFind(m_gamer, &pList);
	for (i = 0; i < nb && have == 0; i++)
	{
		if (pList[i].number == place && ++place == TESTCUSTOM) place++;
		pInfo = LevelGetInfo(m_pDecor, m_gamer, &pList[i]);
		if (pInfo->bGood && pInfo->mark == mark && strcmp(pInfo->title, ((DescFile*)pLevel)->name) == 0) have = pList[i].number;
	}
	free(pList);
	if (have != 0)
	{
		*pNumber = have;
		return TAKE_HAVE;
	}
	if (place > NBCUSTOM) return TAKE_FULL;

	m_pDecor->GetMissionPath(path, m_gamer, place, TRUE);
	if (!LevelWriteFile(path, pLevel, size)) return TAKE_FAIL;
	*pNumber = place;
	return TAKE_NEW;
}

void CEvent::TakeText(int result, int number, char* pText)
{
	static const int	text[] = { TX_TAKENEW, TX_TAKEHAVE, TX_TAKEFULL, TX_TAKEFAIL };
	char	res[200];

	LoadString(text[result], res, sizeof(res));
	if (result == TAKE_NEW || result == TAKE_HAVE) sprintf(pText, res, number, m_name);
	else if (result == TAKE_FULL) sprintf(pText, res, NBCUSTOM);
	else strcpy(pText, res);
}

// A player who isn't the host. The level is there since the lobby has shown it. Of a hub he gets everything (hubcopy.h), unless he
// doesn't want it.

BOOL CEvent::TakeIsShown()
{
	const DescFile*	pLevel;
	int		size;

	if (!CoopIsOn() || CoopIsHost() || !CoopMayKeep() || CoopGetMission() <= COOP_CUSTOM) return FALSE;
	pLevel = (const DescFile*)CoopGetPreview(CoopGetMission(), &size);
	return pLevel != NULL && (pLevel->LEVELHUB == 0 || CoopIsBattle() || GetSetting(SET_COOPCOPY) == 0);
}

void CEvent::TakeMenu()
{
	g_text[0] = 0;
	SetHide(WM_BUTTON30, !TakeIsShown());
}

void CEvent::TakeButton()
{
	const void*	pLevel;
	BYTE*	pCopy;
	int		size, result, number;
	char	maker[COOP_NAME + 1];

	if (!TakeIsShown()) return;
	pLevel = CoopGetPreview(CoopGetMission(), &size);
	pCopy = (BYTE*)malloc(size);
	if (pCopy != NULL) memcpy(pCopy, pLevel, size);
	if (pCopy != NULL) HubForget(pCopy, size, TRUE);
	if (pCopy != NULL && !LevelGetMaker(pCopy, maker)) LevelSetMaker(pCopy, CoopGetName(0));
	result = TakeLevel(pCopy, size, &number);
	free(pCopy);
	TakeText(result, number, g_text);
	if (m_phase != WM_PHASE_STOP) CoopPushChat(g_text);
}

void CEvent::TakeMenuDraw()
{
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(g_text) / 2, 404), g_text, FONTGOLD);
}

// All levels of the editor in a recording, or what is the reason if there is none.

BOOL CEvent::TakeIsRecorded(int index)
{
	int		i;
	BOOL	bFound = FALSE;

	if (index < 0 || RecordGetHead(index) == NULL || !RecordOpen(index)) return FALSE;
	for (i = 0; i < RecordGetNbPart(); i++)
	{
		if (RecordGetPart(i)->mission > COOP_CUSTOM) bFound = TRUE;
	}
	RecordShut();
	return bFound;
}

void CEvent::TakeRecorded(int index, char* pText)
{
	char	res[200], maker[COOP_NAME + 1];
	const RecordHead*	pHead = RecordGetHead(index);
	BYTE*	pLevel;
	BOOL	bMayKeep, bRefused = FALSE;
	int		i, size, result, now, number, last = 0, nbNew = 0;

	result = TAKE_FAIL;
	if (RecordOpen(index))
	{
		for (i = 0; i < RecordGetNbPart(); i++)
		{
			if (RecordGetPart(i)->mission <= COOP_CUSTOM) continue;
			pLevel = RecordGetLevel(i, &size, &bMayKeep);
			if (!bMayKeep) bRefused = TRUE;
			else
			{
				if (pLevel != NULL && CoopCheckLevel(pLevel, size)) HubForget(pLevel, size, pHead->kind != RECORD_SOLO && pHead->self != 0);
				if (pLevel != NULL && size >= (int)sizeof(DescFile) && pHead->kind != RECORD_SOLO && pHead->self != 0 && !LevelGetMaker(pLevel, maker)) LevelSetMaker(pLevel, pHead->name[0]);
				now = TakeLevel(pLevel, size, &number);
				if (now == TAKE_NEW) nbNew++;
				if (now < result || (now == TAKE_NEW && nbNew > 0)) last = number;
				result = min(result, now);
			}
			free(pLevel);
		}
		RecordShut();
	}
	if (nbNew > 1)
	{
		LoadString(TX_TAKEMANY, res, sizeof(res));
		sprintf(pText, res, nbNew, m_name);
	}
	else if (result == TAKE_FAIL && bRefused) LoadString(TX_TAKENOT, pText, 200);
	else TakeText(result, last, pText);
}
