// HubPlay.cpp
//

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "coop.h"
#include "decor.h"
#include "def.h"
#include "event.h"
#include "hub.h"
#include "hubgame.h"
#include "misc.h"
#include "resource.h"
#include "solo.h"
#include "sound.h"
#include "step.h"

// Not in the original, see hub.h: the rules of the doors while a hub is played.
//
// Blupi goes through a door that is open as soon as he stands still in front of it for a moment. So he can walk past the doors, and
// one level can have a lot of them in a row. The door where he comes out only works again after he has gone away from it.

extern CEvent*	g_pEvent;

#define HUBSTAND		8			// steps
#define HUBOPEN			12			// a door that opens now is closed for so many steps

struct HubRules						// they belong to the state of a level, see CDecor::StateList
{
	int		bOn;					// the doors lead somewhere
	int		bHub;					// the level is a hub. FALSE: it only has a way back
	int		time;
	int		x, y;					// in front of this door (its cell), or -1
	int		bBlock;					// he has to go away first
	int		bIn;					// he has stood still in front of it. With several players he waits there, and can move a bit
	int		stand;					// so long he hasn't moved
	POINT	pos;
};

static HubRules	g_rules;

BOOL HubIsOn()
{
	return g_rules.bOn;
}

BOOL HubIsHere()
{
	return g_rules.bOn && g_rules.bHub;
}

void HubState(StateMove move)
{
	move(&g_rules, sizeof(g_rules), 4, FALSE);
}

// Is there a door that leads there? Several players: somebody says that he has gone through it.

BOOL CDecor::HubHasDoor(int to)
{
	HubDoor	door;
	int		i;

	for ( i=0 ; i<g_nbPlace && g_rules.bOn ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		if ( (door.bBack ? HUBBACK : door.level) == to && to != 0 && !(door.state & HUB_SHUT) )  return TRUE;
	}
	return FALSE;
}

// The door in front of which he is, like CDecor::IsWorld, or -1

int CDecor::HubGetRank(POINT pos)
{
	int		x = (pos.x+30)/DIMOBJX, y = (pos.y+30)/DIMOBJY, i;

	if ( pos.x < -30 || pos.y < -30 )  return -1;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == TYPE_HUBDOOR && m_moveObject[i].posStart.x/DIMOBJX == x && m_moveObject[i].posStart.y/DIMOBJY == y )  return i;
	}
	return -1;
}

static void KeepPlace(MoveObject* pDoor)
{
	int		x = (pDoor == NULL) ? -1 : pDoor->posStart.x/DIMOBJX, y = (pDoor == NULL) ? -1 : pDoor->posStart.y/DIMOBJY;

	if ( x == g_rules.x && y == g_rules.y )  return;
	g_rules.x = x;
	g_rules.y = y;
	g_rules.stand  = 0;
	g_rules.bBlock = FALSE;
	g_rules.bIn    = FALSE;
}

// Where does this door lead (a level, or HUBBACK)? -1: nowhere, or he doesn't go in.

int CDecor::HubAt(POINT pos)
{
	HubDoor	door;
	int		rank = HubGetRank(pos), to;

	if ( rank == -1 )  return -1;
	HubGetDoor(&m_moveObject[rank], &door);
	to = door.bBack ? HUBBACK : door.level;
	if ( to == 0 || (door.state & HUB_SHUT) )  return -1;
	if ( m_blupiAction == ACTION_BYE )  return to;
	if ( m_moveObject[rank].posStart.x/DIMOBJX != g_rules.x || m_moveObject[rank].posStart.y/DIMOBJY != g_rules.y )  return -1;	// he has only just come here
	return (g_rules.bBlock || !g_rules.bIn) ? -1 : to;
}

/////////////////////////////////////////////////////////////////////////////
// The level begins

// The doors are as open as the player has got them. bSaved: the level was saved with several players

void CDecor::HubPrepare(BOOL bSaved)
{
	std::vector<HubDoor>	door;
	std::vector<int>		rank;
	std::vector<POINT>		cel;
	HubDoor	one;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &one);
		door.push_back(one);
		rank.push_back(i);
		cel.push_back(POINT(m_moveObject[i].posStart.x/DIMOBJX, m_moveObject[i].posStart.y/DIMOBJY));
	}
	if ( door.empty() )  return;
	if ( bSaved )  HubGameTake(&door[0], &cel[0], (int)door.size());
	HubGameFind(&door[0], (int)door.size());
	for ( i=0 ; i<(int)door.size() ; i++ )  HubSetDoor(&m_moveObject[rank[i]], &door[i]);
}

// The cheat. Not those that have no level. bAll: they get their first look again

void CDecor::HubOpenAll(BOOL bAll)
{
	HubDoor	door;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		if ( !bAll && (!(door.state & HUB_SHUT) || (door.state & HUB_DONE)) )  continue;
		door.state = 0;
		HubSetDoor(&m_moveObject[i], &door);
	}
}

// from: he comes out of the door that leads there. pPlace: several players, and the host has chosen it (HubGamePut)

void CDecor::HubEnter(BOOL bOn, int from, const BYTE* pPlace)
{
	std::vector<HubDoor>	all;
	std::vector<int>		rank;
	HubDoor	door;
	POINT	cel;
	int		i, start = -1;

	ZeroMemory(&g_rules, sizeof(g_rules));
	g_rules.x = g_rules.y = -1;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		all.push_back(door);
		rank.push_back(i);
		g_rules.bOn = bOn;
		if ( !door.bBack || !bOn )  g_rules.bHub = TRUE;
	}
	if ( bOn && pPlace != NULL )
	{
		if ( HubGetPlace(pPlace, &cel) )  start = HubGetRank(POINT( cel.x*DIMOBJX, cel.y*DIMOBJY ));
	}
	else if ( bOn )
	{
		start = HubFindStart(&all, from);
		if ( start != -1 )  start = rank[start];
	}
	if ( start != -1 )
	{
		m_startCoop = 0;
		for ( i=0 ; i<MAXTEAM ; i++ )
		{
			m_blupiStartPos[i].x = m_moveObject[start].posStart.x+2;
			m_blupiStartPos[i].y = m_moveObject[start].posStart.y+BLUPIOFFY;
		}
	}
	i = HubGetRank(m_blupiStartPos[0]);
	KeepPlace((i == -1) ? NULL : &m_moveObject[i]);
	g_rules.bBlock = TRUE;
	g_rules.pos = m_blupiStartPos[0];
}

// A saved game goes on: nothing opens now.

void CDecor::HubResume(BOOL bOn)
{
	int		i;

	ZeroMemory(&g_rules, sizeof(g_rules));
	g_rules.x = g_rules.y = -1;
	g_rules.bOn    = bOn && HubFind(-1) != -1;
	g_rules.bHub   = HubIs();
	g_rules.time   = HUBOPEN;
	i = HubGetRank(m_blupiPos);
	KeepPlace((i == -1) ? NULL : &m_moveObject[i]);
	g_rules.bBlock = TRUE;
}

// In the hubs of the games, a block is next to each door, and goes up when it is open. The player can build the same. It belongs to the
// door that is the nearest in this row, up to two cells away. If there are two, it's the one at its right side.

static BOOL IsGate(int icon)
{
	return icon == ICON_HUBGATE || icon == ICON_HUBGATE+1;
}

int CDecor::HubGetGateDoor(POINT cel)
{
	int		i, dx, best = -1, bestDx = 0;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR || m_moveObject[i].posStart.y/DIMOBJY != cel.y )  continue;
		dx = m_moveObject[i].posStart.x/DIMOBJX-cel.x;
		if ( abs(dx) > 2 || (best != -1 && (abs(dx) > abs(bestDx) || (abs(dx) == abs(bestDx) && dx < bestDx))) )  continue;
		best   = i;
		bestDx = dx;
	}
	return best;
}

// In the editor: when does this one open? Returns FALSE if there is none.

BOOL CDecor::HubGetGateText(POINT cel, char* pText)
{
	HubDoor	door, other;
	int		rank, before = 0, i;
	char	res[100];

	if ( !IsValidCel(cel) || !IsGate(m_decor[cel.x][cel.y].icon) )  return FALSE;
	rank = HubGetGateDoor(cel);
	if ( rank == -1 )
	{
		LoadString(TX_HUBGATENONE, pText, 100);
		return TRUE;
	}
	HubGetDoor(&m_moveObject[rank], &door);
	for ( i=0 ; i<g_nbPlace && !door.bBack && !door.bFree ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &other);
		if ( !other.bBack && other.number < door.number )  before = max(before, other.number);
	}
	LoadString((before == 0) ? TX_HUBGATEOPEN : TX_HUBGATEAFTER, res, 100);
	sprintf(pText, res, before);
	return TRUE;
}

void CDecor::HubGates()
{
	HubDoor	door;
	POINT	cel;
	int		i, dx;
	BOOL	bGate;

	if ( !g_rules.bOn )  return;
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
		HubGetDoor(&m_moveObject[i], &door);
		if ( (door.state & HUB_SHUT) && !(door.state & HUB_NEW) )  continue;
		for ( dx=-2, bGate=FALSE ; dx<=2 ; dx++ )
		{
			cel.x = m_moveObject[i].posStart.x/DIMOBJX+dx;
			cel.y = m_moveObject[i].posStart.y/DIMOBJY;
			if ( !IsValidCel(cel) || !IsGate(m_decor[cel.x][cel.y].icon) || HubGetGateDoor(cel) != i )  continue;
			OpenDoor(cel);
			bGate = TRUE;
		}
		if ( !bGate || door.state == 0 || door.state == HUB_DONE )  continue;
		door.state = 0;			// one sees it well enough
		HubSetDoor(&m_moveObject[i], &door);
	}
}

/////////////////////////////////////////////////////////////////////////////

void CDecor::HubStep()
{
	HubDoor	door;
	int		i;
	char	res[100], name[HUBTEXT], text[HUBTEXT+100];

	if ( !g_rules.bOn && !g_rules.bHub )  return;
	if ( g_rules.bOn && g_rules.time < HUBOPEN && ++g_rules.time == HUBOPEN )
	{
		for ( i=0 ; i<g_nbPlace ; i++ )
		{
			if ( m_moveObject[i].type != TYPE_HUBDOOR )  continue;
			HubGetDoor(&m_moveObject[i], &door);
			if ( !(door.state & HUB_NEW) )  continue;
			door.state = 0;
			HubSetDoor(&m_moveObject[i], &door);
			PlaySound(SOUND_DOOR, m_moveObject[i].posStart, FALSE);
		}
	}
	if ( CoopIsWatching() )  return;		// he has no Blupi here
	i = HubGetRank(m_blupiPos);
	KeepPlace((i == -1) ? NULL : &m_moveObject[i]);
	if ( m_blupiFocus && !m_blupiAir && m_blupiPos.x == g_rules.pos.x && m_blupiPos.y == g_rules.pos.y )  g_rules.stand = min(g_rules.stand+1, 1000);
	else  g_rules.stand = 0;
	g_rules.pos = m_blupiPos;
	if ( g_rules.stand >= HUBSTAND )  g_rules.bIn = TRUE;

	if ( g_rules.bOn || i == -1 || g_rules.bBlock || g_rules.stand != HUBSTAND || m_phase != WM_PHASE_PLAYTEST )  return;
	HubGetDoor(&m_moveObject[i], &door);		// in the editor he stays here, but the player wants to know if the door is right
	if ( door.bBack )  LoadString(TX_HUBTESTBACK, text, 100);
	else if ( !g_pEvent->HubGetName(door.level, name) )  strcpy(text, name);
	else
	{
		LoadString(TX_HUBTEST, res, 100);
		sprintf(text, res, name);
	}
	NotifPush(text);
}
