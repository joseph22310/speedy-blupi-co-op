// HubNew.cpp
//

#include <windows.h>
#include <math.h>
#include <string.h>
#include "coop.h"
#include "custom.h"
#include "decor.h"
#include "def.h"
#include "hub.h"
#include "misc.h"
#include "paint.h"

// Not in the original: a new hub with a door for each of its levels, for the button "New level hub" on the page of all levels (see
// evlevels.cpp). The player goes on building it in the editor.
//
// It is a house with rooms next to each other: each one has a door, and a gate at its entrance that opens after the level before
// it. At the end of a floor, Blupi goes down to the next one, where he walks the other way. The steps there lead up again:
//
//		=====.....|		the floor above him, and the way down
//		.....=....|
//		......=...|
//		........=.|		the wall
//		===========

#define ROOMDX		5			// the gate, a free place, the door and two free places
#define ROOMDOOR	2
#define STEPSDX		4
#define FLOORDY		4			// with the floor itself
#define HOUSEX		3			// the first free column
#define HOUSEY		2			// the roof
#define MOSTROOMS	17			// next to each other
#define MOSTFLOORS	((MAXCELY-HOUSEY-4)/FLOORDY)
#define ONEFLOOR	5			// so many rooms never need a second floor
#define ICONWALL	0x99		// the square rock

static const int	table_world[] = { 10, 0x9d, 396, 0xd7, 41, 78, 0x105, 0x99 };		// the pictures of the doors to other hubs: blocks

int HubBuildMost()
{
	return MOSTROOMS*MOSTFLOORS;
}

static int GetRooms(int nb)
{
	int		rooms;

	if ( nb <= ONEFLOOR )  return max(nb, 1);
	rooms = min(max((int)ceil(sqrt((double)nb)*0.9), 4), MOSTROOMS);
	while ( rooms < MOSTROOMS && (nb+rooms-1)/rooms > MOSTFLOORS )  rooms ++;
	return rooms;
}

// The level in the memory becomes this hub. pLevel: where its doors lead to. 0: nowhere yet. pbHub: which of them are hubs.

void CDecor::HubBuild(const char* pName, const int* pLevel, const BYTE* pbHub, int nb)
{
	int			rooms = GetRooms(nb), floors = (nb+rooms-1)/rooms, width = rooms*ROOMDX+STEPSDX*((floors == 1) ? 1 : 2);
	int			f, i, x, y, u, rank, nbWorld = 0;
	HubDoor		door;
	POINT		cel;

	#define ATX(u, f)	(((f)%2 == 0) ? HOUSEX+(u) : HOUSEX+width-1-(u))
	#define ATY(f)		(HOUSEY+((f)+1)*FLOORDY)
	#define WALL(x, y)	m_decor[x][y].icon = ICONWALL

	InitDecor();
	m_dimDecor = POINT(OLDCELX, max(OLDCELY, (ATY(floors)+CELSTEP-1)/CELSTEP*CELSTEP));
	SetCells(m_dimDecor);
	CellClear(m_decor.cell, m_decor.GetNb());
	CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
	SetPlaces(nb);
	for ( i=0 ; i<g_nbPlace ; i++ )  m_moveObject[i].type = 0;
	strncpy(m_missionTitle, pName, sizeof(m_missionTitle)-1);
	m_missionTitle[sizeof(m_missionTitle)-1] = 0;

	for ( y=HOUSEY ; y<=ATY(floors-1) ; y++ )
	{
		WALL(HOUSEX-1, y);
		WALL(HOUSEX+width, y);
	}
	for ( x=HOUSEX ; x<HOUSEX+width ; x++ )  WALL(x, HOUSEY);
	for ( f=0 ; f<floors ; f++ )
	{
		y = ATY(f);
		for ( u=0 ; u<width ; u++ )
		{
			if ( f == floors-1 || u < width-STEPSDX )  WALL(ATX(u, f), y);
		}
		if ( f == 0 )  continue;
		WALL(ATX(0, f), y-1);
		WALL(ATX(2, f), y-2);
		WALL(ATX(3, f), y-3);
	}

	for ( i=0 ; i<nb ; i++ )
	{
		f = i/rooms;
		y = ATY(f)-1;
		u = STEPSDX+(i%rooms)*ROOMDX;
		if ( i > 0 )		// the first door is always open
		{
			x = ATX(u, f);
			m_decor[x][y].icon = ICON_HUBGATE+(pbHub[i] ? 1 : 0);
			WALL(x, y-1);
			WALL(x, y-2);
		}
		if ( i%2 == 1 )  m_bigDecor[ATX(u+ROOMDX-1, f)][y-1].icon = 23+i/2%3;	// a plant: two cells high
		cel  = POINT(ATX(u+ROOMDOOR, f), y);
		rank = CustomPlace(cel, TYPE_HUBDOOR, ICON_HUBBACK);
		if ( rank == -1 )  break;
		ZeroMemory(&door, sizeof(door));
		door.number  = i+1;
		door.level   = pLevel[i];
		door.channel = NOPICTURE;
		if ( pbHub[i] )
		{
			door.channel = CHOBJECT;
			door.icon    = table_world[nbWorld++%(sizeof(table_world)/sizeof(table_world[0]))];
		}
		HubSetDoor(&m_moveObject[rank], &door);
	}

	for ( x=0 ; x<g_celX ; x++ )		// their edges
	{
		for ( y=0 ; y<g_celY ; y++ )
		{
			if ( m_decor[x][y].icon != -1 )  AdaptMidBorder(POINT(x, y));
		}
	}
	for ( i=0 ; i<NBTEAM ; i++ )
	{
		m_blupiStartPos[i] = POINT((HOUSEX+1)*DIMOBJX+2, (ATY(0)-1)*DIMOBJY+BLUPIOFFY);
		m_blupiStartDir[i] = DIR_RIGHT;
	}
}
