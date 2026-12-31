// ChestDoor.h
//

#ifndef CHESTDOOR_H
#define CHESTDOOR_H

#include <windows.h>

// Not in the original: a door that opens after more than 20 chests. The original has a picture for each number from 1 to 20:
// the blocks 421 to 440. The others are blocks, too: ICON_CHESTDOOR + the number. They follow the same rules as 440, and their
// picture is made when it is needed: the digits come from the other doors (CPixmap::ChestDoorMake). A teleporter that needs
// chests has the same sign (teleport.h).

#define DOORCHEST		421			// the door for one chest
#define NBDOORCHEST		20
#define ICON_CHESTDOOR	1000
#define MAXCHESTDOOR	20000		// a level can have so many objects
#define DIMDOOR			64
#define SLOTCHESTDOOR	71			// CDecor::m_lastDecorIndexes: the number for the next one, less 1

extern BOOL		ChestDoorIs(int icon);		// one of the new ones?
extern int		ChestDoorGet(int icon);		// so many chests open it. 0: it is no such door
extern int		ChestDoorIcon(int nb);
extern int		BlockGetRule(int icon);		// the block with the same rules, for the tables of the original
extern BOOL		BlockIsKnown(int icon);		// -1 or a block: what comes from somebody else can be anything

#endif
