// Hub.cpp
//

#include <windows.h>
#include "custom.h"
#include "def.h"
#include "deccustom.h"
#include "electric.h"
#include "hub.h"
#include "npc.h"
#include "paint.h"
#include "recolor.h"

// Not in the original, see hub.h.

/////////////////////////////////////////////////////////////////////////////
// The numbers of a door

#define NUMBERBITS		14
#define LEVELSHIFT		14
#define LEVELBITS		15
#define BACKSHIFT		29
#define FREESHIFT		30
#define STATESHIFT		31
#define STATEBITS		3
#define CHANNELSHIFT	34
#define CHANNELBITS		4
#define ICONSHIFT		38
#define ICONBITS		15
#define KEEPSHIFT		53

// The place in this list is in the files: only add something at the end.

static const int	table_channel[] = { NOPICTURE, CHOBJECT, CHELEMENT, CHEXPLO, CHBLUPI, CHBLUPI1, CHBLUPI2, CHBLUPI3, CHBLUPI4, CHBUTTON, CHCOLOR, CHCUSTOMMENU, CHBLUPI5, CHBLUPI6, CHBLUPI7 };
#define NBCHANNEL	(sizeof(table_channel)/sizeof(table_channel[0]))

static DWORD64 Put(int value, int shift, int bits)
{
	return (DWORD64)(value & ((1<<bits)-1)) << shift;
}

static int Take(DWORD64 key, int shift, int bits)
{
	return (int)(key >> shift) & ((1<<bits)-1);
}

DWORD64 HubPack(const HubDoor* pDoor)
{
	int		i;

	for ( i=NBCHANNEL-1 ; i>0 && table_channel[i] != pDoor->channel ; i-- );
	return Put(pDoor->number, 0, NUMBERBITS) | Put(pDoor->level, LEVELSHIFT, LEVELBITS) | Put(pDoor->bBack != FALSE, BACKSHIFT, 1) | Put(pDoor->bFree != FALSE, FREESHIFT, 1) |
		Put(pDoor->state, STATESHIFT, STATEBITS) | Put(i, CHANNELSHIFT, CHANNELBITS) | Put((i == 0) ? 0 : pDoor->icon, ICONSHIFT, ICONBITS) | Put(pDoor->bKeep != FALSE, KEEPSHIFT, 1);
}

void HubUnpack(DWORD64 key, HubDoor* pDoor)
{
	int		channel = Take(key, CHANNELSHIFT, CHANNELBITS);

	pDoor->number  = min(max(Take(key, 0, NUMBERBITS), 1), HUBNUMBERMOST);
	pDoor->level   = Take(key, LEVELSHIFT, LEVELBITS);
	pDoor->bBack   = Take(key, BACKSHIFT, 1);
	pDoor->bFree   = Take(key, FREESHIFT, 1);
	pDoor->state   = Take(key, STATESHIFT, STATEBITS);
	pDoor->channel = (channel < (int)NBCHANNEL) ? table_channel[channel] : NOPICTURE;
	pDoor->icon    = Take(key, ICONSHIFT, ICONBITS);
	pDoor->bKeep   = Take(key, KEEPSHIFT, 1);
	if ( pDoor->level > NBCUSTOM )  pDoor->level = 0;
}

void HubGetDoor(const MoveObject* pObject, HubDoor* pDoor)
{
	HubUnpack(NpcGetKey(pObject), pDoor);
}

void HubSetDoor(MoveObject* pObject, const HubDoor* pDoor)
{
	NpcSetKey(pObject, HubPack(pDoor));
}

void HubCheck(MoveObject* pObject)
{
	HubDoor	door;

	HubGetDoor(pObject, &door);
	if ( door.channel != NOPICTURE && !HubHasPicture(door.channel, door.icon) )
	{
		door.channel = CHOBJECT;
		door.icon    = HUBPICTURE;
	}
	HubSetDoor(pObject, &door);
	pObject->channel = CHOBJECT;
	pObject->icon    = ICON_HUBBACK;
	pObject->posEnd  = pObject->posStart;
	pObject->posCurrent = pObject->posStart;
}

int HubGetItem(const HubDoor* pDoor)
{
	return pDoor->bBack ? CUSTOM_HUBBACK : (pDoor->channel == NOPICTURE) ? CUSTOM_HUBLEVEL : CUSTOM_HUBWORLD;
}

// Not a sign on a sign

BOOL HubHasPicture(int channel, int icon)
{
	return channel != NOPICTURE && icon >= 0 && icon < 1<<ICONBITS && !(channel == CHOBJECT && HubSignIs(icon));
}

// The slime creature and the glue

BOOL HubHasSlime(int channel, int icon)
{
	return channel == CHELEMENT && (icon == 244 || icon == 177);
}

BOOL HubHasPaint(int channel, int icon)
{
	if ( channel == NOPICTURE )  return FALSE;
	if ( channel >= CHBLUPI1 && channel <= CHBLUPI3 )  channel = CHBLUPI;
	return HubHasSlime(channel, icon) || ((channel == CHBLUPI) ? BodyCan() : PaintGetRule(channel, icon) != NULL);
}
