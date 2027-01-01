// DecBattle.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "chestdoor.h"
#include "custom.h"
#include "build.h"
#include "coop.h"
#include "colors.h"
#include "decor.h"
#include "dectables.h"
#include "game.h"

// Not in the original: battles for more than MAXNETPLAYER players, with NBTEAM teams.
//
// The levels have a start place for each of the first MAXTEAM teams, often a base full of bombs of its color. If all
// players are in different ones of these teams, everything is like in the original. Otherwise the other teams live at
// a place without a team, or together with one: team 5 with team 1, team 6 with team 2 and so on. The bombs around
// this place are theirs then, or those of both teams. A bomb of two teams (TYPE_BOMBEDUO1...) has two colors. Who
// takes it puts it down as a bomb of his own team.
//
// A level that has been changed with the editor can also have a start place and bombs for each of the teams 5 to 8
// (LevelTeams). A team with a place of its own lives there and shares nothing. The levels of the games have none.
//
// The other levels can have start places for co-op in the same way (StartChoose).
//
// Players who live at the same place begin next to each other: BattleFind looks for the nearest place where one can
// stand, that is not dangerous, and that has a way to the start place and back.
//
// All this only depends on the level and on the teams at the beginning (CoopGetStartTeam): it is the same for all.

static POINT	g_startPos[MAXCOOP];
static int		g_startDir[MAXCOOP];
static BOOL		g_bStart[MAXCOOP];

BOOL IsBombePerso(int type)
{
	return type >= TYPE_BOMBEPERSO1 && type <= TYPE_BOMBEDUO4;
}

// Is it a bomb of this team?

BOOL IsBombePersoOf(int type, int team)
{
	if ( type >= TYPE_BOMBEDUO1 && type <= TYPE_BOMBEDUO4 )  return type-TYPE_BOMBEDUO1 == team%MAXTEAM;
	return type == TYPE_BOMBEPERSO1+team;
}

int GetPersoChannel(int type)
{
	if ( type >= TYPE_BOMBEDUO1 && type <= TYPE_BOMBEDUO4 )  return GetBlupiChannel(type-TYPE_BOMBEDUO1);
	return GetBlupiChannel(type-TYPE_BOMBEPERSO1);
}

// A bomb of two teams: each half has one of their colors.

void CDecor::BattleDrawBomb(int rank, POINT pos)
{
	RECT	clip = m_pPixmap->GetClipping(), half;
	int		team = m_moveObject[rank].type-TYPE_BOMBEDUO1;
	int		middle = pos.x+DIMBLUPIX/2;

	half = clip;
	half.right = min(clip.right, middle);
	m_pPixmap->SetClipping(half);
	m_pPixmap->QuickIcon(GetBlupiChannel(team), m_moveObject[rank].icon, pos);

	half = clip;
	half.left = max(clip.left, middle);
	m_pPixmap->SetClipping(half);
	m_pPixmap->QuickIcon(GetBlupiChannel(team+MAXTEAM), m_moveObject[rank].icon, pos);

	m_pPixmap->SetClipping(clip);
}

/////////////////////////////////////////////////////////////////////////////
// The start places and bombs of the teams 5 to 8 in a level, and the start places for co-op

// Returns NULL if the level has none. All places in it are good after that.

LevelTeams* GetLevelTeams(DescFile* pDesc)
{
	LevelTeams*	pTeams = (LevelTeams*)pDesc->reserve3;
	POINT		dim = LevelGetDim(pDesc);
	int			i;

	static_assert(sizeof(LevelTeams) <= sizeof(pDesc->reserve3), "LevelTeams");
	if ( pTeams->magic != TEAMS_MAGIC )  return NULL;
	pTeams->starts &= (1<<NBTEAM)-(1<<MAXTEAM);
	pTeams->coop &= (1<<NBTEAM)-2;
	for ( i=0 ; i<NBTEAM-MAXTEAM ; i++ )
	{
		pTeams->blupiPos[i].x = min(max(pTeams->blupiPos[i].x, 0), dim.x*DIMOBJX-1);
		pTeams->blupiPos[i].y = min(max(pTeams->blupiPos[i].y, 0), dim.y*DIMOBJY-1);
		if ( pTeams->blupiDir[i] != DIR_LEFT )  pTeams->blupiDir[i] = DIR_RIGHT;
	}
	return pTeams;
}

void CDecor::BattleReadTeams(const LevelTeams* pTeams)
{
	int		i;

	m_startTeams = pTeams->starts;
	m_startCoop = pTeams->coop;
	for ( i=MAXTEAM ; i<NBTEAM ; i++ )
	{
		if ( !((m_startTeams|m_startCoop) & 1<<i) )  continue;
		m_blupiStartPos[i] = pTeams->blupiPos[i-MAXTEAM];
		m_blupiStartDir[i] = pTeams->blupiDir[i-MAXTEAM];
		m_blupiStartPos[i].x = min(max(m_blupiStartPos[i].x, 0), g_celX*DIMOBJX-1);	// a damaged file, like in Read
		m_blupiStartPos[i].y = min(max(m_blupiStartPos[i].y, 0), g_celY*DIMOBJY-1);
	}
}

void CDecor::BattleReadBombs(const LevelTeams* pTeams)
{
	int		i;

	for ( i=0 ; i<OLDOBJECT ; i++ )	// those behind them have their own type in the file
	{
		if ( !(pTeams->bomb[i/8] & 1<<i%8) )  continue;
		if ( m_moveObject[i].type < TYPE_BOMBEPERSO1 || m_moveObject[i].type >= TYPE_BOMBEPERSO1+MAXTEAM )  continue;
		m_moveObject[i].type += MAXTEAM;
		m_moveObject[i].channel = GetPersoChannel(m_moveObject[i].type);
	}
}

// The level comes from the host, and not all players know these teams: the same for the objects behind the usual ones.

void CDecor::BattleSameBombs()
{
	int		i;

	for ( i=OLDOBJECT ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type < TYPE_BOMBEPERSO1+MAXTEAM || m_moveObject[i].type > TYPE_BOMBEPERSO8 )  continue;
		m_moveObject[i].type -= MAXTEAM;
		m_moveObject[i].channel = GetPersoChannel(m_moveObject[i].type);
	}
}

// pObject: the objects as they will be in the file, see ObjectsPack. Without anything new in it, the file is like that of the original.

static void WriteTeams(DescFile* pDesc, MoveObject* pObject, int startTeams, int startCoop, const POINT* pPos, const int* pDir)
{
	LevelTeams*	pTeams = (LevelTeams*)pDesc->reserve3;
	int			i;

	if ( (startTeams|startCoop) != 0 )
	{
		pTeams->magic  = TEAMS_MAGIC;
		pTeams->starts = startTeams;
		pTeams->coop   = startCoop;
	}
	for ( i=MAXTEAM ; i<NBTEAM ; i++ )
	{
		if ( !((startTeams|startCoop) & 1<<i) )  continue;
		pTeams->blupiPos[i-MAXTEAM] = pPos[i];
		pTeams->blupiDir[i-MAXTEAM] = pDir[i];
	}
	for ( i=0 ; i<MAXMOVEOBJECT ; i++ )
	{
		if ( pObject[i].type < TYPE_BOMBEPERSO1+MAXTEAM || pObject[i].type > TYPE_BOMBEPERSO8 )  continue;
		pTeams->magic = TEAMS_MAGIC;
		if ( i >= OLDOBJECT )  continue;
		pTeams->bomb[i/8] |= 1<<i%8;
		pObject[i].type -= MAXTEAM;
		pObject[i].channel = GetPersoChannel(pObject[i].type);
	}
}

void CDecor::BattleWriteTeams(DescFile* pDesc, MoveObject* pObject)
{
	WriteTeams(pDesc, pObject, m_startTeams, m_startCoop, m_blupiStartPos, m_blupiStartDir);
}

// The same for a level that several players build together. Its file had other start places before.

void BuildWriteTeams(DescFile* pDesc, MoveObject* pObject, const BuildState* pState)
{
	int		i;

	for ( i=0 ; i<MAXTEAM ; i++ )
	{
		pDesc->blupiPos[i] = pState->blupiStartPos[i];
		pDesc->blupiDir[i] = pState->blupiStartDir[i];
	}
	ZeroMemory(pDesc->reserve3, sizeof(LevelTeams));
	WriteTeams(pDesc, pObject, pState->startTeams, pState->startCoop, pState->blupiStartPos, pState->blupiStartDir);
}

void CDecor::SetBuildBattle(BOOL bBattle)
{
	m_bBuildBattle = bBattle;
}

/////////////////////////////////////////////////////////////////////////////
// The levels for battles that the player makes
//
// The editor has a button for it: the level is one for battles then, and only there. It gets the start places of the teams,
// like the battles of the games with the cheat xmission.

// A file without FILE_BATTLE can also be one, if it comes from a battle of the games. Only there, the teams 2 to 4 begin
// at different places. In the other levels, these are start places for co-op.

BOOL IsBattleFile(DescFile* pDesc)
{
	LevelTeams*	pTeams = GetLevelTeams(pDesc);
	int			i;

	if ( pDesc->reserve2[1] == FILE_BATTLE )  return TRUE;
	if ( pTeams != NULL && pTeams->coop != 0 )  return FALSE;
	if ( pTeams != NULL && pTeams->starts != 0 )  return TRUE;
	for ( i=2 ; i<MAXTEAM ; i++ )
	{
		if ( pDesc->blupiPos[i].x != pDesc->blupiPos[1].x || pDesc->blupiPos[i].y != pDesc->blupiPos[1].y )  return TRUE;
	}
	return FALSE;
}

BOOL CDecor::IsBattleLevel()
{
	return m_bBattleLevel;
}

#define ARENALEFT	0		// the ground of a new level for battles
#define ARENARIGHT	8
#define ARENAY		4

static const int	table_arena[MAXTEAM] = { 1, 3, 5, 7 };	// where the teams begin

// A new one: ground for all, and nothing else. In a battle, there are no chests, and it's over when only one is left.

void CDecor::InitBattle()
{
	int		i, x;

	InitDecor();
	for ( x=3 ; x<=5 ; x++ )  m_decor[x][4].icon = -1;
	for ( x=ARENALEFT ; x<=ARENARIGHT ; x++ )
	{
		m_decor[x][ARENAY].icon = (x == ARENALEFT) ? 40 : (x == ARENARIGHT) ? 39 : 38;
	}
	m_moveObject[0].type = m_moveObject[1].type = 0;
	for ( i=0 ; i<MAXTEAM ; i++ )
	{
		m_blupiStartPos[i] = POINT(table_arena[i]*DIMOBJX+2, (ARENAY-1)*DIMOBJY+BLUPIOFFY);
		m_blupiStartDir[i] = (i < MAXTEAM/2) ? DIR_RIGHT : DIR_LEFT;
	}
	m_bBattleLevel = TRUE;
}

// Has the player not changed anything in the new level yet?

BOOL CDecor::IsUntouched(BOOL bBattle)
{
	int		x, y, i, nb = 0;
	BOOL	bGround;

	for ( x=0 ; x<g_celX ; x++ )
	{
		for ( y=0 ; y<g_celY ; y++ )
		{
			if ( m_bigDecor[x][y].icon != -1 )  return FALSE;
			bGround = bBattle ? (y == ARENAY && x >= ARENALEFT && x <= ARENARIGHT) : (y == 4 && x >= 3 && x <= 5);
			if ( bGround != (m_decor[x][y].icon >= 38 && m_decor[x][y].icon <= 40) )  return FALSE;
			if ( !bGround && m_decor[x][y].icon != -1 )  return FALSE;
		}
	}
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type == 0 )  continue;
		if ( bBattle || (m_moveObject[i].type != TYPE_TRESOR && m_moveObject[i].type != TYPE_GOAL) )  return FALSE;
		nb ++;
	}
	if ( !bBattle && nb != 2 )  return FALSE;
	for ( i=0 ; i<MAXTEAM && bBattle ; i++ )
	{
		if ( m_blupiStartPos[i].x != table_arena[i]*DIMOBJX+2 )  return FALSE;
	}
	return (m_startTeams|m_startCoop) == 0;
}

// It becomes one for battles, or a usual one. The start places for co-op and those of the teams become each other, so
// nothing is lost if he changes his mind.

void CDecor::SetBattleLevel(BOOL bBattle)
{
	char	title[sizeof(m_missionTitle)];
	int		i, music = m_music, tune = m_tune, region = m_region;

	if ( bBattle == m_bBattleLevel )  return;
	m_bBuildBattle = bBattle;
	if ( IsUntouched(m_bBattleLevel) )
	{
		memcpy(title, m_missionTitle, sizeof(title));
		if ( bBattle )  InitBattle();
		else            InitDecor();
		memcpy(m_missionTitle, title, sizeof(title));
		m_music  = music;
		m_tune   = tune;
		m_region = region;
		return;
	}

	if ( bBattle )
	{
		m_startTeams = m_startCoop & ((1<<NBTEAM)-(1<<MAXTEAM));
		m_startCoop  = 0;
	}
	else
	{
		m_startCoop  = m_startTeams;
		m_startTeams = 0;
		for ( i=1 ; i<MAXTEAM ; i++ )
		{
			if ( m_blupiStartPos[i].x != m_blupiStartPos[0].x || m_blupiStartPos[i].y != m_blupiStartPos[0].y )  m_startCoop |= 1<<i;
		}
	}
	m_bBattleLevel = bBattle;
	SameStarts();
}

// The editor empties this cell. In a level for battles, the first MAXTEAM start places are always somewhere, the others
// don't have to be. In the other levels, only the first one is always there.

void CDecor::DeleteStart(POINT cel)
{
	POINT	at;
	int		i;

	for ( i=1 ; i<NBTEAM ; i++ )
	{
		at = ObjectGetCel(m_blupiStartPos[i]);
		if ( at.x != cel.x || at.y != cel.y )  continue;
		m_startTeams &= ~(1<<i);
		m_startCoop  &= ~(1<<i);
	}
	SameStarts();
}

// The players without a start place of their own begin where the first one is. The original writes it like this too.

void CDecor::SameStarts()
{
	int		i;

	if ( m_bBuildBattle )  return;
	for ( i=1 ; i<NBTEAM ; i++ )
	{
		if ( m_startCoop & 1<<i )  continue;
		m_blupiStartPos[i] = m_blupiStartPos[0];
		m_blupiStartDir[i] = m_blupiStartDir[0];
	}
}

// The editor puts a Blupi into a level that is not for battles. With bAll, all of them begin there.

void CDecor::PlaceStart(int color, POINT pos, BOOL bAll)
{
	BOOL	bOwn;

	if ( bAll )  color = m_startCoop = 0;
	bOwn = (color == 0 || (m_startCoop & 1<<color));
	if ( bOwn && pos.x == m_blupiStartPos[color].x && pos.y == m_blupiStartPos[color].y )
	{
		// the same cell again: he turns around
		if ( g_bBuildKeep )  return;
		m_blupiStartDir[color] = (m_blupiStartDir[color] == DIR_LEFT) ? DIR_RIGHT : DIR_LEFT;
	}
	else
	{
		DeleteStart(POINT(pos.x/DIMOBJX, pos.y/DIMOBJY));	// only one of them is in a cell
		m_blupiStartPos[color] = pos;
		if ( !bOwn )  m_blupiStartDir[color] = DIR_RIGHT;
		if ( color != 0 )  m_startCoop |= 1<<color;
		if ( pos.x == m_blupiStartPos[0].x && pos.y == m_blupiStartPos[0].y )  m_startCoop &= ~(1<<color);
	}
	SameStarts();
}

// Where do they begin in co-op? The host decides it. pColor: the players who need a place, or -1. pPlace: gets the number
// of their start place, or NBTEAM: this is not one of their own. Those of the others are already there.
//
// Everybody has the place of his color. A level can need somebody at each place, whatever colors the players have: who has
// no place in it goes to one that is free. If there is none, he begins where the first color is.

void StartChoose(void* pLevel, const int* pColor, BYTE* pPlace)
{
	LevelTeams*	pTeams = GetLevelTeams((DescFile*)pLevel);
	int			i, j, pass, starts, used = 0;

	for ( i=0 ; i<MAXCOOP ; i++ )  used |= (pPlace[i] < NBTEAM) ? 1<<pPlace[i] : 0;
	if ( pTeams == NULL || pTeams->coop == 0 )  return;
	starts = pTeams->coop|1;

	for ( pass=0 ; pass<2 ; pass++ )
	{
		for ( i=0 ; i<MAXCOOP ; i++ )
		{
			if ( pColor[i] < 0 || pPlace[i] < NBTEAM )  continue;
			for ( j=(pass == 0) ? pColor[i] : 0 ; j<NBTEAM ; j++ )
			{
				if ( starts & ~used & 1<<j )  break;
				if ( pass == 0 )  j = NBTEAM;
			}
			if ( j >= NBTEAM )  continue;
			pPlace[i] = j;
			used |= 1<<j;
		}
	}
}

// The start place of this player, in a level that is not for battles. pbOwn: does nobody else begin there?

int CDecor::GetStart(BOOL* pbOwn)
{
	int		place = (CoopIsTogether() && m_startCoop != 0) ? CoopGetStartTeam(CoopGetSelf()) : -1;

	if ( place > 0 && !(m_startCoop & 1<<place) )  place = -1;
	if ( pbOwn != NULL )  *pbOwn = (place != -1);
	return max(place, 0);
}

// In the editor. If one of the first MAXTEAM is at the same place, the number is above that of this one.

void CDecor::DrawStarts(POINT posDecor)
{
	POINT	pos;
	int		i, j, up;

	for ( i=NBTEAM-1 ; i>=MAXTEAM ; i-- )
	{
		if ( !((m_startTeams|m_startCoop) & 1<<i) )  continue;
		for ( j=0, up=0 ; j<MAXTEAM ; j++ )
		{
			if ( m_blupiStartPos[j].x == m_blupiStartPos[i].x && m_blupiStartPos[j].y == m_blupiStartPos[i].y )  up = 16;
		}
		if ( g_build.drag == DRAG_OBJECT && g_build.bMoved && i == g_build.start )  continue;	// it is at the mouse
		pos = m_blupiStartPos[i]-posDecor;
		m_pPixmap->QuickIcon(GetBlupiChannel(i), (m_blupiStartDir[i] == DIR_RIGHT) ? 0 : 4, pos);
		if ( !m_bBuildOfficialMissions && !m_bBuildBattle )  continue;	// like the original for the first colors
		m_pPixmap->QuickIcon(CHCOLOR, ICON_COLORMARK+i, POINT(pos.x+10+(i-MAXTEAM)*8-12, pos.y-20-up));
	}
}

/////////////////////////////////////////////////////////////////////////////
// The places of the teams

// pHome: the place where each team lives, or -1 if nobody is in it. starts: see m_startTeams.

static void FindHomes(const int* pTeam, int starts, int* pHome)
{
	BOOL	bTeam[NBTEAM] = { FALSE };
	int		nb[MAXTEAM] = { 0 };
	int		i, j;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( pTeam[i] >= 0 && pTeam[i] < NBTEAM )  bTeam[pTeam[i]] = TRUE;
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		pHome[i] = -1;
		if ( bTeam[i] && (starts & 1<<i) )
		{
			pHome[i] = i;
			continue;
		}
		if ( !bTeam[i] || nb[i%MAXTEAM] != 0 )  continue;
		pHome[i] = i%MAXTEAM;
		nb[i%MAXTEAM] ++;
	}
	for ( i=MAXTEAM ; i<NBTEAM ; i++ )
	{
		if ( !bTeam[i] || pHome[i] != -1 )  continue;
		for ( j=0 ; j<MAXTEAM && nb[j] != 0 ; j++ );
		pHome[i] = (j < MAXTEAM) ? j : i%MAXTEAM;
		nb[pHome[i]] ++;
	}
}

// The bombs of the level get the colors of those who live there. Without anybody, they stay as they are: nobody can
// take them, like in the original.

void CDecor::BattleBombs(const int* pHome)
{
	int		i, team, first, second, place;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type < TYPE_BOMBEPERSO1 || m_moveObject[i].type >= TYPE_BOMBEPERSO1+MAXTEAM )  continue;
		place = m_moveObject[i].type-TYPE_BOMBEPERSO1;
		for ( team=0, first=second=-1 ; team<NBTEAM ; team++ )
		{
			if ( pHome[team] != place )  continue;
			if ( first == -1 )  first  = team;
			else                second = team;
		}
		if ( first == -1 )  continue;
		m_moveObject[i].type = (second == -1) ? TYPE_BOMBEPERSO1+first : TYPE_BOMBEDUO1+place;
		m_moveObject[i].channel = GetPersoChannel(m_moveObject[i].type);
	}
}

/////////////////////////////////////////////////////////////////////////////
// Places next to a start place

#define DIMFINE		16		// the blocks have 4 x 4 parts, and Blupi goes from one of these parts to the next here
#define WALKX		64		// how far he can go from the start place
#define WALKY		40
#define NBWALKX		(2*WALKX+1)
#define NBWALKY		(2*WALKY+1)
#define AIRUP		5		// a jump goes up as long as this
#define AIRFAR		12		// and forward as long as this, then it goes down

#define RISK_NEVER	-3		// solid or deadly: there is no way through it either
#define RISK_PASS	-2		// not a place to begin
#define RISK_NEW	-1		// not known yet
#define RISK_BOMB	4		// a bomb of his team is in the way
#define RISK_OBJECT	12		// something that he would take at once
#define RISK_SWITCH	4
#define RISK_CLOSE	10		// close to another player

#define GAP			48		// how far they are away from each other, if possible
#define GAPMIN		32
#define GAPFULL		16		// when there is no room for that

struct BattleWalk
{
	POINT	start;
	int		bomb;										// the type of the bombs that do nothing to him
	short	risk[NBWALKX][NBWALKY];
	short	dist[NBWALKX][NBWALKY];						// how long the way is, or -1. Only where one can stand
	BYTE	bDone[NBWALKX][NBWALKY][AIRFAR+1];			// with the time since he has left the ground
	int		list[NBWALKX*NBWALKY*(AIRFAR+1)];
	short	way[NBWALKX*NBWALKY*(AIRFAR+1)];
};

BOOL CDecor::BattleIsSolid(int left, int top, int right, int bottom)
{
	int		x, y, icon;

	if ( left < 0 || top < 0 || right > ((m_dimDecor.x == 0) ? LXIMAGE : g_celX*DIMOBJX) )  return TRUE;
	for ( y=top/DIMFINE ; y<=(bottom-1)/DIMFINE && y<g_celY*4 ; y++ )
	{
		for ( x=left/DIMFINE ; x<=(right-1)/DIMFINE && x<g_celX*4 ; x++ )
		{
			icon = BlockGetRule(m_decor[x/4][y/4].icon);
			if ( icon >= 0 && icon < MAXQUART && table_decor_quart[icon*16+y%4*4+x%4] != 0 )  return TRUE;
		}
	}
	return FALSE;
}

// Blocks that kill him, take him away or change something.

static BOOL IsBadIcon(int icon)
{
	if ( icon >= 110 && icon <= 137 )  return TRUE;		// fans
	if ( icon >= 330 && icon <= 336 )  return TRUE;		// teleporters, doors
	if ( icon >= ICON_CUSTOM && icon < ICON_TEAMSWITCH )  return TRUE;	// water, teleporters, doors
	if ( icon >= ICON_ONEWAY && icon < ICON_BLOCKEND )    return TRUE;	// doors
	switch ( icon )
	{
		case 68: case CEL_LAVAFIRST:					// lava
		case 91: case 92:								// water
		case 211:										// spring
		case 305: case 317: case 373: case 378:			// lightning, crusher, spikes, saw
		case 324: case 364:								// platforms that vanish or fall
		case 404: case 410:								// slime
			return TRUE;
	}
	return FALSE;
}

// How bad is it to begin here? 0 is good, and RISK_PASS or RISK_NEVER are not possible. bomb: the type that is not bad here, -1
// or RISK_SWIM (nor is water).

int CDecor::BattleGetRisk(POINT pos, int bomb)
{
	MoveObject*	pObject;
	int			left, right, top, bottom;
	int			x, y, i, type, edge, value, risk = 0;

	if ( BattleIsSolid(pos.x+12, pos.y+11, pos.x+DIMBLUPIX-12, pos.y+DIMBLUPIY-2) )  return RISK_NEVER;
	if ( pos.y+DIMBLUPIY >= ((m_dimDecor.y == 0) ? LYIMAGE : g_celY*DIMOBJY) )  return RISK_NEVER;

	bottom = pos.y+DIMBLUPIY-3;
	if ( BattleIsSolid(pos.x+12, pos.y+DIMBLUPIY-2, pos.x+DIMBLUPIX-12, pos.y+DIMBLUPIY) )  bottom += 3;	// with the ground
	for ( x=(pos.x+12)/DIMOBJX ; x<=(pos.x+DIMBLUPIX-13)/DIMOBJX && x<g_celX ; x++ )
	{
		for ( y=(pos.y+11)/DIMOBJY ; y<=bottom/DIMOBJY && y<g_celY ; y++ )
		{
			if ( IsBadIcon(m_decor[x][y].icon) && !(bomb == RISK_SWIM && WaterIs(m_decor[x][y].icon)) )  return RISK_NEVER;
			if ( m_decor[x][y].icon == 384 || m_decor[x][y].icon == 385 )  risk = (risk == RISK_PASS) ? risk : max(risk, RISK_SWITCH);
		}
		y = (pos.y+11)/DIMOBJY-1;	// what is above him can also do something
		if ( y >= 0 && IsBadIcon(m_decor[x][y].icon) && !(bomb == RISK_SWIM && WaterIs(m_decor[x][y].icon)) )  risk = RISK_PASS;
	}

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		pObject = &m_moveObject[i];
		type  = pObject->type;
		edge  = 20;
		value = RISK_PASS;
		if ( IsBombePerso(type) )  value = (type == bomb) ? RISK_BOMB : RISK_NEVER;
		if ( type == TYPE_AIR || type == TYPE_NPC || type == TYPE_HUBDOOR || type == TYPE_CANNON || (type >= TYPE_SIGN && type <= TYPE_SIGNEND) )  continue;
		switch ( type )
		{
			case 0:					// in a battle, PlayPrepare takes the others away
			case TYPE_CAISSE:
			case TYPE_GOAL:
			case TYPE_CLE:
			case TYPE_BLUPIHELICO:
			case TYPE_BLUPITANK:
			case TYPE_BALLE:
				continue;

			case TYPE_BOMBEDOWN:
			case TYPE_BOMBEUP:
			case TYPE_BOMBELEFT:
			case TYPE_BOMBERIGHT:
				value = RISK_NEVER;
				edge  = 40;
				break;

			case TYPE_BOMBEMOVE:
			case TYPE_SAWMOVE:
			case TYPE_NESTBIRD:
			case TYPE_NESTWASP:
			case TYPE_BULLDOZER:
			case TYPE_POISSON:
			case TYPE_OISEAU:
			case TYPE_GUEPE:
			case TYPE_CREATURE:
				edge  = 48;
				break;

			case TYPE_BOMBEFOLLOW1:
			case TYPE_BOMBEFOLLOW2:
				edge  = 3*DIMOBJX;
				break;

			case TYPE_TRESOR:
			case TYPE_EGG:
			case TYPE_SHIELD:
			case TYPE_POWER:
			case TYPE_DRINK:
			case TYPE_BULLET:
			case TYPE_DYNAMITE:
			case TYPE_CLE1:
			case TYPE_CLE2:
			case TYPE_CLE3:
			case TYPE_CLE4:
			case TYPE_CLE5:
			case TYPE_CLE6:
			case TYPE_HELICO:
			case TYPE_OVER:
			case TYPE_JEEP:
			case TYPE_TANK:
			case TYPE_SKATE:
				value = RISK_OBJECT;
				break;
		}
		// Everywhere on its way, see MoveObjectDetect for the size of all of them.
		left   = min(pObject->posStart.x, pObject->posEnd.x)+16-(pos.x+DIMBLUPIX-16);
		right  = pos.x+16-(max(pObject->posStart.x, pObject->posEnd.x)+DIMBLUPIX-16);
		top    = min(pObject->posStart.y, pObject->posEnd.y)+((type == TYPE_BOMBEUP) ? 0 : (edge == 48) ? 16 : 36)-(pos.y+DIMBLUPIY-2);
		bottom = pos.y+11-(max(pObject->posStart.y, pObject->posEnd.y)+DIMBLUPIY);
		x = max(left, right);	// how far away
		y = max(top, bottom);
		if ( x >= edge || y >= edge )  continue;
		if ( value == RISK_NEVER && x < 4 && y < 4 )  return RISK_NEVER;
		if ( value < 0 || risk == RISK_PASS )  risk = RISK_PASS;
		else                                   risk = max(risk, value);
	}
	return risk;
}

static POINT GetWalkPos(BattleWalk* pWalk, int x, int y)
{
	return POINT(pWalk->start.x+(x-WALKX)*DIMFINE, pWalk->start.y+(y-WALKY)*DIMFINE);
}

BOOL CDecor::BattleIsWay(BattleWalk* pWalk, int x, int y)
{
	if ( x < 0 || x >= NBWALKX || y < 0 || y >= NBWALKY )  return FALSE;
	if ( pWalk->risk[x][y] == RISK_NEW )  pWalk->risk[x][y] = BattleGetRisk(GetWalkPos(pWalk, x, y), pWalk->bomb);
	return pWalk->risk[x][y] != RISK_NEVER;
}

// Looks for all places where Blupi comes from here, on foot and with jumps, or falling down. Returns TRUE if one of
// them is the start place.

BOOL CDecor::BattleGo(BattleWalk* pWalk, int x, int y)
{
	static const int	move[8][3] = // x, y, and the longest time in the air for it
	{
		{ 1, 0, AIRFAR-1 }, { -1, 0, AIRFAR-1 }, { 0, -1, AIRUP-1 }, { 0, 1, AIRFAR },
		{ 1, 1, AIRFAR }, { -1, 1, AIRFAR }, { 1, -1, 0 }, { -1, -1, 0 }
	};
	POINT	pos;
	int		i, k, nx, ny, air, next, get = 0, put = 0;
	BOOL	bGround;

	memset(pWalk->dist, -1, sizeof(pWalk->dist));
	ZeroMemory(pWalk->bDone, sizeof(pWalk->bDone));
	pWalk->list[put] = (x*NBWALKY+y)*(AIRFAR+1)+AIRFAR;
	pWalk->way[put++] = 0;
	pWalk->bDone[x][y][AIRFAR] = TRUE;

	while ( get < put )
	{
		i = pWalk->list[get];
		air = i%(AIRFAR+1);
		y = i/(AIRFAR+1)%NBWALKY;
		x = i/(AIRFAR+1)/NBWALKY;
		pos = GetWalkPos(pWalk, x, y);
		bGround = BattleIsSolid(pos.x+20, pos.y+DIMBLUPIY-2, pos.x+DIMBLUPIX-20, pos.y+DIMBLUPIY);
		if ( bGround )
		{
			air = 0;
			if ( pWalk->dist[x][y] == -1 )  pWalk->dist[x][y] = pWalk->way[get];
		}
		for ( k=0 ; k<8 ; k++ )
		{
			if ( air > move[k][2] )  continue;
			if ( !bGround && air == 0 )  continue;
			nx = x+move[k][0];
			ny = y+move[k][1];
			next = min(air+1, AIRFAR);
			if ( move[k][1] == 1 )              next = AIRFAR;
			if ( bGround && move[k][1] == 0 )   next = AIRFAR;	// if there is no ground, he falls
			if ( !BattleIsWay(pWalk, nx, ny) || pWalk->bDone[nx][ny][next] )  continue;
			pWalk->bDone[nx][ny][next] = TRUE;
			pWalk->list[put] = (nx*NBWALKY+ny)*(AIRFAR+1)+next;
			pWalk->way[put++] = pWalk->way[get]+1;
		}
		get ++;
	}
	return pWalk->dist[WALKX][WALKY] != -1;
}

static BOOL IsTaken(POINT pos, int gap)
{
	int		i;

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		if ( g_bStart[i] && abs(g_startPos[i].x-pos.x) < gap && abs(g_startPos[i].y-pos.y) < DIMBLUPIY )  return TRUE;
	}
	return FALSE;
}

// Finds the nearest place that is at least so far away from the others. bomb: see BattleWalk.

BOOL CDecor::BattleFind(POINT start, int bomb, int gap, POINT* pPos)
{
	BattleWalk*	pWalk;
	short*		pDist;
	POINT		pos;
	int			i, x, y, cost, best, bestX, bestY;
	BOOL		bFound = FALSE;

	pWalk = (BattleWalk*)malloc(sizeof(BattleWalk));
	pDist = (short*)malloc(sizeof(pWalk->dist));
	if ( pWalk != NULL && pDist != NULL )
	{
		pWalk->start = start;
		pWalk->bomb  = bomb;
		memset(pWalk->risk, RISK_NEW, sizeof(pWalk->risk));
		BattleGo(pWalk, WALKX, WALKY);
		memcpy(pDist, pWalk->dist, sizeof(pWalk->dist));

		while ( !bFound )
		{
			best = -1;
			for ( i=0 ; i<NBWALKX*NBWALKY ; i++ )
			{
				x = i/NBWALKY;
				y = i%NBWALKY;
				if ( pDist[i] == -1 || pWalk->risk[x][y] < 0 )  continue;
				cost = pDist[i]+pWalk->risk[x][y];
				if ( best != -1 && cost >= best )  continue;
				pos = GetWalkPos(pWalk, x, y);
				if ( IsTaken(pos, gap) )  continue;
				if ( IsTaken(pos, GAP) )  cost += RISK_CLOSE;
				if ( best != -1 && cost >= best )  continue;
				if ( !BattleIsSolid(pos.x+18, pos.y+DIMBLUPIY-2, pos.x+20, pos.y+DIMBLUPIY) ||	// both feet
					 !BattleIsSolid(pos.x+DIMBLUPIX-20, pos.y+DIMBLUPIY-2, pos.x+DIMBLUPIX-18, pos.y+DIMBLUPIY) )  continue;
				best  = cost;
				bestX = x;
				bestY = y;
			}
			if ( best == -1 )  break;

			// Can he come back from there? If not, then not from where he comes from there either.
			if ( BattleGo(pWalk, bestX, bestY) )
			{
				*pPos = GetWalkPos(pWalk, bestX, bestY);
				bFound = TRUE;
			}
			for ( i=0 ; i<NBWALKX*NBWALKY ; i++ )
			{
				if ( pWalk->dist[i/NBWALKY][i%NBWALKY] != -1 )  pDist[i] = -1;
			}
			pDist[bestX*NBWALKY+bestY] = -1;
		}
	}
	free(pWalk);
	free(pDist);
	return bFound;
}

// The level has just been read: finds out where each player begins, and gives the bombs to the teams.
// pTeam: the teams of the MAXCOOP players, or -1.

void CDecor::BattlePrepare(const int* pTeam)
{
	int		home[NBTEAM], bomb[NBTEAM], nb[NBTEAM] = { 0 };
	int		i, j, place;
	BOOL	bAlone = TRUE;

	FindHomes(pTeam, m_startTeams, home);
	BattleBombs(home);
	for ( i=0 ; i<NBTEAM ; i++ )  bomb[i] = -1;
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		if ( home[i] == -1 )  continue;
		if ( home[i] >= MAXTEAM )  bAlone = FALSE;	// the level is not one of the original: nobody begins inside another one
		bomb[home[i]] = (bomb[home[i]] == -1) ? TYPE_BOMBEPERSO1+i : TYPE_BOMBEDUO1+home[i];
	}

	for ( i=0 ; i<MAXCOOP ; i++ )
	{
		g_bStart[i] = FALSE;
		if ( pTeam[i] < 0 || pTeam[i] >= NBTEAM )  continue;
		if ( ++nb[home[pTeam[i]]] > 1 )  bAlone = FALSE;
	}
	if ( m_bBattleLevel && CoopGetMission() > COOP_CUSTOM )  bAlone = FALSE;	// the player can put them all in one place

	// First one player for each place, then the others.
	for ( j=0 ; j<2 ; j++ )
	{
		if ( j == 0 )  ZeroMemory(nb, sizeof(nb));
		for ( i=0 ; i<MAXCOOP ; i++ )
		{
			if ( pTeam[i] < 0 || pTeam[i] >= NBTEAM || g_bStart[i] )  continue;
			place = home[pTeam[i]];
			if ( j == 0 && nb[place]++ > 0 )  continue;
			g_startPos[i] = m_blupiStartPos[place];
			g_startDir[i] = m_blupiStartDir[place];
			if ( !bAlone && (j == 1 || IsTaken(g_startPos[i], GAPMIN)) )	// in one level, all four are the same
			{
				if ( !BattleFind(m_blupiStartPos[place], bomb[place], GAPMIN, &g_startPos[i]) )
				{
					BattleFind(m_blupiStartPos[place], bomb[place], GAPFULL, &g_startPos[i]);
				}
			}
			g_bStart[i] = TRUE;
		}
	}
}

BOOL BattleGetStart(int player, POINT* pPos, int* pDir)
{
	if ( player < 0 || player >= MAXCOOP || !g_bStart[player] )  return FALSE;
	*pPos = g_startPos[player];
	*pDir = g_startDir[player];
	return TRUE;
}
