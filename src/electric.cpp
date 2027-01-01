// Electric.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <vector>
#include "cannon.h"
#include "chest.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "electric.h"
#include "game.h"
#include "hub.h"
#include "mapfile.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "record.h"
#include "sound.h"
#include "submarine.h"

/////////////////////////////////////////////////////////////////////////////
// The kinds of bombs

#define NBBOMBFRAME		9		// pictures for each kind and place

static const int	table_place[NBBOMBPLACE][2] =	// type, first picture of the usual one
{
	{ TYPE_BOMBEDOWN, 12 }, { TYPE_BOMBEUP, 48 }, { TYPE_BOMBEMOVE, 69 }, { TYPE_BOMBELEFT, ICON_WALLBOMB }, { TYPE_BOMBERIGHT, ICON_WALLBOMB+9 },
};

static int GetPlace(int type)
{
	int		i;

	for ( i=0 ; i<NBBOMBPLACE ; i++ )  if ( table_place[i][0] == type )  return i;
	return -1;
}

int ObjectGetKind(const MoveObject* pObject)
{
	DWORD	paint;

	if ( GetPlace(pObject->type) == -1 && pObject->type != TYPE_POISSON && pObject->type != TYPE_HELICO )  return 0;
	paint = ObjectGetRaw(pObject);
	return (paint < BOMBKINDS) ? paint : 0;
}

int BombGetKind(const MoveObject* pObject)
{
	return (GetPlace(pObject->type) == -1) ? BOMB_USUAL : ObjectGetKind(pObject);
}

BOOL FishBites(const MoveObject* pObject)
{
	return pObject->type == TYPE_POISSON && ObjectGetKind(pObject) == OBJECT_OTHER;
}

void BombSetKind(MoveObject* pObject, int kind)
{
	ObjectSetRaw(pObject, kind);
}

int BombGetSound(int kind, BOOL bVehicle)
{
	if ( kind == BOMB_SLIME )  return SOUND_GLU;
	return (kind == BOMB_ELECTRIC && !bVehicle) ? SOUND_ELECTRO : SOUND_BOUM;
}

int ObjectGetChannel(const MoveObject* pObject)
{
	if ( BodyGet(pObject) != 0 && pObject->type != TYPE_CANNON )  return CHBLUPI;		// this color is made from the yellow pictures, see BodyMakeShades
	return (ObjectGetKind(pObject) != 0) ? CHOBJECT : pObject->channel;
}

// Its picture. A chest also has a number in the same place (chest.h).

int ObjectGetIcon(const MoveObject* pObject)
{
	int		kind, place;

	if ( pObject->type == TYPE_TRESOR && pObject->icon > 0 )  return pObject->icon & ((1<<CHESTBITS)-1);
	if ( pObject->type == TYPE_HUBDOOR )  return HubGetIcon(pObject);
	if ( FireGet(pObject) != 0 )  return FireGetIcon(pObject);
	if ( pObject->type == TYPE_CANNON && CannonGet(pObject, CANNON_AIM) )  return pObject->icon-ICON_CANNON+ICON_CANNONAIM;
	kind = ObjectGetKind(pObject);
	if ( kind == 0 )  return pObject->icon;
	place = GetPlace(pObject->type);
	if ( pObject->type == TYPE_POISSON )  return ICON_FISHBITE + min(max(pObject->icon-FISHFIRST, 0), NBFISH-1);
	if ( pObject->type == TYPE_HELICO )   return ICON_SUBMARINE + NBSUBPICTURE-1;
	return ICON_BOMBMORE + ((kind-1)*NBBOMBPLACE + place)*NBBOMBFRAME + min(max(pObject->icon-table_place[place][1], 0), NBBOMBFRAME-1);
}

/////////////////////////////////////////////////////////////////////////////
// The field: what it does

BOOL FieldIs(int icon)
{
	return icon == ICON_FIELD || icon == ICON_FIELDOFF;
}

// The same place counts as in IsLave.

BOOL CDecor::IsField(POINT pos, BOOL bAlways)
{
	int		icon;

	pos.x += DIMBLUPIX/2;
	if ( pos.x < 0 || pos.x >= g_celX*DIMOBJX || pos.y < 0 || pos.y >= g_celY*DIMOBJY )  return FALSE;
	icon = m_decor[pos.x/DIMOBJX][pos.y/DIMOBJY].icon;
	return bAlways ? FieldIs(icon) : icon == ICON_FIELD;
}

// All fields that are connected with this one.

void CDecor::FieldGetArea(POINT cel, std::vector<POINT>* pList, std::vector<BYTE>* pSeen)
{
	static const POINT	next[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	size_t	i;
	int		k;
	POINT	to;

	pList->assign(1, cel);
	(*pSeen)[cel.x*g_celY+cel.y] = TRUE;
	for ( i=0 ; i<pList->size() ; i++ )
	{
		for ( k=0 ; k<4 ; k++ )
		{
			to = POINT((*pList)[i].x+next[k].x, (*pList)[i].y+next[k].y);
			if ( !IsValidCel(to) || (*pSeen)[to.x*g_celY+to.y] || !FieldIs(m_decor[to.x][to.y].icon) )  continue;
			(*pSeen)[to.x*g_celY+to.y] = TRUE;
			pList->push_back(to);
		}
	}
}

// Does another timed switch still hold one of these cells?

BOOL CDecor::FieldIsHeld(const std::vector<POINT>* pList)
{
	POINT	cel;
	size_t	j;
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_TIMED || m_moveObject[i].step != STEP_STOPEND )  continue;
		cel = ObjectGetCel(m_moveObject[i].posStart);
		for ( j=0 ; j<pList->size() ; j++ )  if ( (*pList)[j].y == cel.y && abs((*pList)[j].x-cel.x) <= SWITCHFAR )  return TRUE;
	}
	return FALSE;
}

// A switch in this cell: see CDecor::SwitchRow.

void CDecor::FieldSwitch(BOOL bOn, POINT cel, BOOL bTimed)
{
	std::vector<POINT>	list;
	std::vector<BYTE>	seen;
	int		x, to = bOn ? ICON_FIELD : ICON_FIELDOFF;
	size_t	i;

	for ( x=max(cel.x-SWITCHFAR, 0) ; x<=cel.x+SWITCHFAR && x<g_celX ; x++ )
	{
		if ( !FieldIs(m_decor[x][cel.y].icon) )  continue;
		if ( seen.empty() )  seen.assign(g_celX*g_celY, FALSE);
		if ( seen[x*g_celY+cel.y] )  continue;
		FieldGetArea(POINT(x, cel.y), &list, &seen);
		if ( bTimed && FieldIsHeld(&list) )  continue;
		for ( i=0 ; i<list.size() ; i++ )
		{
			if ( m_decor[list[i].x][list[i].y].icon != to )  ModifDecor(POINT(list[i].x*DIMOBJX, list[i].y*DIMOBJY), to);
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// The field: what it looks like
//
// There are two flashes in each cell. They go from one end of the field to the other: up and down, or across if there is only a
// wall at the left or at the right. Where they come out of a wall, there is a rail. At an end without a wall, they meet. A field
// that is switched off only has its rails, so that one sees where it is. In the editor, one also sees the flashes, but faintly.

enum { SIDE_UP, SIDE_DOWN, SIDE_LEFT, SIDE_RIGHT };

#define FIELDFAR		40			// it looks so far for the end of the field
#define FIELDOFFPART	70			// of 256

void CDecor::FieldDraw(int x, int y, POINT pos)
{
	static const POINT	way[4] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
	DWORD	paint = CellGetPaint(&m_decor[x][y]);
	BOOL	bOn = (GetShownCell(x, y) == ICON_FIELD), bEditor = (m_phase == WM_PHASE_BUILD && !g_bMap);
	BOOL	bWall[4], bEnd[4], bAcross, bRail;
	POINT	cel;
	int		k, i, side, frame;

	for ( k=0 ; k<4 ; k++ )
	{
		cel = POINT(x+way[k].x, y+way[k].y);
		bEnd[k] = !IsValidCel(cel) || !FieldIs(GetShownCell(cel.x, cel.y));
		for ( i=0 ; i<FIELDFAR && IsValidCel(cel) && FieldIs(GetShownCell(cel.x, cel.y)) ; i++ )  cel = POINT(cel.x+way[k].x, cel.y+way[k].y);
		bWall[k] = !IsValidCel(cel) || !IsPassIcon(GetShownCell(cel.x, cel.y));
	}
	bAcross = !bWall[SIDE_UP] && !bWall[SIDE_DOWN] && (bWall[SIDE_LEFT] || bWall[SIDE_RIGHT]);
	frame = (DWORD)(m_time/2*7 + x*13 + y*29)*2654435761u >> 30;

	if ( bEditor && (paint & PAINT_GHOST) )  m_pPixmap->SetPart(128);
	else if ( bEditor && !bOn )              m_pPixmap->SetPart(FIELDOFFPART);
	for ( k=0 ; k<2 && (bOn || bEditor) ; k++ )
	{
		side  = bAcross*2 + k;
		bRail = bWall[side] || !bWall[side^1];
		m_pPixmap->PaintIcon(CHOBJECT, ICON_FIELDFLASH + side*8 + (bEnd[side] && !bRail)*4 + frame, pos, paint);
	}
	if ( bEditor && !(paint & PAINT_GHOST) )  m_pPixmap->SetPart(256);
	for ( k=0 ; k<2 ; k++ )
	{
		side  = bAcross*2 + k;
		if ( bEnd[side] && (bWall[side] || !bWall[side^1]) )  m_pPixmap->QuickIcon(CHOBJECT, ICON_FIELDRAIL + side*2 + bOn, pos);
	}
	if ( bEditor )  m_pPixmap->SetPart(256);
}

/////////////////////////////////////////////////////////////////////////////
// What happens to Blupi

// He is electrocuted. A field stays there, so he comes back where he was safe. A bomb is gone, and he comes back like after a
// usual one.

void CDecor::ElectricDie(BOOL bBomb)
{
	BOOL	bSub = (m_blupiHelico == VEHICLE_SUB);		// it explodes in BlupiDead
	BOOL	bFall = (!bBomb || m_blupiHelico || m_blupiOver || m_blupiBalloon || m_blupiEcrase) && !bSub;
	BOOL	bVehicle = (m_blupiHelico || m_blupiOver || m_blupiJeep || m_blupiTank || m_blupiSkate) && !bSub;

	BlupiDead(ACTION_ELECTRO, -1);
	RecordDied(STAT_DIEDELECTRO);
	m_blupiRestart = !bBomb || bSub;
	if ( bFall )  m_blupiAir = TRUE;
	StopVehicleSound();
	if ( bVehicle && !bBomb )
	{
		ObjectStart(POINT(m_blupiPos.x-34, m_blupiPos.y-34), TYPE_EXPLO3, 0, TRUE);
		PlaySound(SOUND_BOUM, m_blupiPos);
	}
	PlaySound(SOUND_ELECTRO, m_blupiPos);
}

// Does a fish that bites come here? Unlike the usual one, it is still there after it has caught Blupi. He drifts up when he
// swims, and would come into its way from below if he doesn't do anything.

BOOL CDecor::FishIsWay(POINT pos)
{
	const MoveObject*	pObject;
	RECT	rect = BlupiRect(pos), way, both;
	BOOL	bWater = IsDeepWater(pos);
	int		i;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( !FishBites(pObject) )  continue;
		way.left   = min(pObject->posStart.x, pObject->posEnd.x)+16;
		way.right  = max(pObject->posStart.x, pObject->posEnd.x)+DIMBLUPIX-16;
		way.top    = min(pObject->posStart.y, pObject->posEnd.y)+16;
		way.bottom = max(pObject->posStart.y, pObject->posEnd.y)+DIMBLUPIY-16+(bWater ? 2*DIMOBJY : 0);
		if ( IntersectRect(&both, &rect, &way) )  return TRUE;
	}
	return FALSE;
}

// After an accident in the water, he stays where he is. In the original, he sinks when a shot has hit him, and also while he comes
// back to a place in the water: out of the level, if nothing is below it. The levels of the games are as they were.

void CDecor::DeadFloat()
{
	POINT	pos = m_blupiPos;

	if ( !m_bPrivate || !m_blupiAir || m_blupiFocus )  return;
	if ( !IsDeadAction(m_blupiAction) && m_blupiAction != ACTION_GLU && m_blupiAction != ACTION_ELECTRO && m_blupiAction != ACTION_HIDE )  return;
	if ( pos.x < 0 || pos.y < 0 || pos.x+DIMBLUPIX/2 >= g_celX*DIMOBJX || pos.y >= g_celY*DIMOBJY )  return;
	if ( !IsDeepWater(pos) && (pos.y+BLUPISURF >= g_celY*DIMOBJY || !IsSurfWater(pos)) )  return;
	m_blupiAir     = FALSE;
	m_blupiVitesse = POINT(0, 0);
}

// The water covers half of the points of what is in it, and the red would hardly be seen: the eyes shine through it.

void CDecor::FishDrawEyes(POINT posDecor)
{
	MoveObject*	pObject;
	POINT		pos;
	int			i, y;

	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		pObject = &m_moveObject[i];
		if ( pObject->type != TYPE_POISSON || !FishBites(pObject) || ObjectGetDepth(pObject) != 0 || BuildDragHides(i) )  continue;
		pos = pObject->posCurrent;
		y   = (pos.y+16)/DIMOBJY;
		if ( pos.x < 0 || pos.y < 0 || !IsValidCel(POINT(pos.x/DIMOBJX, y)) || !IsValidCel(POINT((pos.x+DIMBLUPIX)/DIMOBJX, y)) )  continue;
		if ( !WaterIs(GetShownCell(pos.x/DIMOBJX, y)) || !WaterIs(GetShownCell((pos.x+DIMBLUPIX)/DIMOBJX, y)) )  continue;
		pos -= posDecor;
		if ( pos.x < -DIMOBJX || pos.y < -DIMOBJY || pos.x > g_viewDim.x || pos.y > g_viewDim.y )  continue;
		m_pPixmap->QuickIcon(CHOBJECT, ObjectGetIcon(pObject)-ICON_FISHBITE+ICON_FISHEYE, pos);
	}
}

// The slime of a bomb: like what falls into a trap.

void CDecor::SlimeDie()
{
	BlupiDead(ACTION_GLU, -1);
	RecordDied(STAT_DIEDSLIME);
	m_slimeOn = 0;
	m_blupiRestart = TRUE;
	m_blupiAir = TRUE;
	StopVehicleSound();
	ObjectStart(m_blupiPos, TYPE_TENTACULE, 0, TRUE);
	PlaySound(SOUND_GLU, m_blupiPos);
}

/////////////////////////////////////////////////////////////////////////////
// In the editor

// Fields that are connected are either all on or all off: the last one that is placed or changed says which.

void CDecor::FieldAdapt(POINT cel)
{
	static const POINT	next[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	std::vector<POINT>	list;
	std::vector<BYTE>	seen;
	POINT	to;
	int		k, icon = m_decor[cel.x][cel.y].icon;
	size_t	i;

	if ( !FieldIs(icon) )  return;
	for ( k=0 ; k<4 ; k++ )
	{
		to = POINT(cel.x+next[k].x, cel.y+next[k].y);
		if ( IsValidCel(to) && FieldIs(m_decor[to.x][to.y].icon) && m_decor[to.x][to.y].icon != icon )  break;
	}
	if ( k == 4 )  return;
	seen.assign(g_celX*g_celY, FALSE);
	FieldGetArea(cel, &list, &seen);
	for ( i=0 ; i<list.size() ; i++ )  m_decor[list[i].x][list[i].y].icon = icon;
}

// A bomb is on the ground, below a ceiling or at a wall. A click on it: the next side.

void CDecor::PlaceBomb(POINT cel, int kind, BOOL bMix)
{
	static const POINT	way[4]  = { { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };
	static const int	place[4] = { 0, 3, 1, 4 };		// see table_place
	BOOL	bWall[4];
	int		i, rank, side = -1, nb = 0, icon;
	POINT	rest;

	for ( i=0 ; i<4 ; i++ )
	{
		bWall[i] = BlockIsWall(POINT(cel.x+way[i].x, cel.y+way[i].y));
		nb += bWall[i];
		rank = CustomFind(cel, table_place[place[i]][0]);
		if ( rank != -1 && BombGetKind(&m_moveObject[rank]) == kind )  side = i;
	}
	if ( side != -1 && !bMix )  return;
	do  side = (side+1)%4;
	while ( nb > 0 && !bWall[side] );

	icon = table_place[place[side]][1];
	rank = CustomPlace(cel, table_place[place[side]][0], icon);
	if ( rank == -1 )  return;
	rest = ObjectGetRest(m_moveObject[rank].type);
	m_moveObject[rank].posStart   = m_moveObject[rank].posStart+rest;
	m_moveObject[rank].posEnd     = m_moveObject[rank].posStart;
	m_moveObject[rank].posCurrent = m_moveObject[rank].posStart;
	if ( icon < ICON_CUSTOM )  m_moveObject[rank].channel = CHELEMENT;
	BombSetKind(&m_moveObject[rank], kind);
}
