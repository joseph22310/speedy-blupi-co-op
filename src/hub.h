// Hub.h
//

#ifndef HUB_H
#define HUB_H

#include <windows.h>
#include "decor.h"
#include "def.h"

// Not in the original: hubs that the player makes. A hub is an own level with doors to other own levels, like the hubs of the
// games. The player puts the doors into it in the editor. A door can also lead to another hub, and so on.
//
// A door is an object (TYPE_HUBDOOR). All about it is in its numbers, in the same place as the key of a Blupi who talks (npc.h):
//
// - its number: any one from 1 to 9999. The doors open in this order
// - the level that it leads to: the number of an own level of the same saved game
// - its picture: any block or item, with the color of the object. Without one, it is the blue sign with the number
//
// There is also the way back: a sign that leads to the hub where Blupi has come from.

#define HUBNUMBERMOST	9999
#define HUBBACK			32000		// in the place of a level: the way back
#define NOPICTURE		(-1)
#define HUBPICTURE		10			// a block of the first one of the menus: what a new door has

enum // HubDoor::state. In the editor it is 0: the doors look as if they were open
{
	HUB_SHUT = 1,		// he can't go in yet
	HUB_DONE = 2,		// what is behind it is done
	HUB_NEW = 4			// it opens now
};

struct HubDoor
{
	int		number;
	int		level;		// 0: the player hasn't chosen one yet
	BOOL	bBack;		// the way back: it has no number and no level
	BOOL	bFree;		// open from the beginning
	int		state;		// HUB_...
	int		channel;	// the picture, or NOPICTURE
	int		icon;
	BOOL	bKeep;		// in all doors of a hub: they stay open when all lives are lost
};

extern DWORD64	HubPack(const HubDoor* pDoor);
extern void		HubUnpack(DWORD64 key, HubDoor* pDoor);
extern void		HubGetDoor(const MoveObject* pObject, HubDoor* pDoor);
extern void		HubSetDoor(MoveObject* pObject, const HubDoor* pDoor);
extern void		HubCheck(MoveObject* pObject);			// what comes from a file or from somebody else can be anything
extern int		HubGetItem(const HubDoor* pDoor);		// CUSTOM_HUBLEVEL...
extern BOOL		HubHasPicture(int channel, int icon);	// can it be on a door?
extern BOOL		HubHasSlime(int channel, int icon);		// its color is that of the slime
extern BOOL		HubHasPaint(int channel, int icon);		// can it have another color? It is that of the object

// Its sign: hubsign.cpp. There are so many different ones that they are made when they are needed (CPixmap::PaintFind). Each one
// that has been needed has a number, like an icon of CHOBJECT.

#define ICON_HUBSIGN	22000
#define NBHUBSIGN		4096
#define ICON_HUBBACK	184			// this one is a picture of the original
#define ICON_HUBGATE	182			// two blocks of the original: the columns next to its doors. The next one is gold

extern int		HubGetIcon(const MoveObject* pObject);
extern int		HubFindSign(const HubDoor* pDoor, DWORD paint);
extern BOOL		HubSignIs(int icon);
extern DWORD	HubSignGetSerial(int icon);				// another one for each picture

// In the editor: buildhub.cpp

#define HUBTEXT			120			// for CEvent::HubGetName

extern void		HubTakeNext(DWORD64 key);				// the next door is like this one
extern DWORD64	HubGetNext(int index);
extern void		HubForget();							// the files of the levels are other ones
extern void		HubBegin();
extern BOOL		HubIsDrag();
extern BOOL		HubIsPick();							// the menus are open for the picture of a door
extern BOOL		HubCanPick(int menu, int index);
extern void		HubPickEnd();
extern void		HubTour(int what);

// A new one, with its doors: hubnew.cpp

#define HUBSTART		5			// so many doors, if there is no level for them yet

extern int		HubBuildMost();							// so many doors can it have

#endif
