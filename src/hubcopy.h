// HubCopy.h
//

#ifndef HUBCOPY_H
#define HUBCOPY_H

#include <windows.h>

// Not in the original: when the host plays one of his own hubs with others, each of them gets a copy of it, with all of its levels.
// It is in the same saved game as the copy of his doors (evcopy.cpp). See hubcopy.cpp.

#define COOPMSG_COPY	35

enum { HUBCOPY_WAIT, HUBCOPY_ALL };		// HubCopyStep. HUBCOPY_ALL: now everything is there

extern void		HubSendStep();									// host: for every picture
extern void		HubSendLeft(int player);
extern void		HubCopyReceive(int player, const BYTE* pData, int size);
extern BOOL		HubCopyWaits(int* pNumber);						// a hub of the host has come: from which of his saved games?
extern void		HubCopyBegin(int gamer);						// the copy is in this saved game. 0: there is no place for it
extern int		HubCopyStep();									// for every picture
extern int		HubCopyGetSave();
extern void		HubCopyClose();									// the connection ends, for the host too
extern BOOL		HubCopyIsTaken(int gamer, int level);			// a level that is still on its way gets this number
extern void		HubCopyRenumber(int gamer, const int* pNew);	// the levels of a saved game have other numbers. 0: this one is gone

#endif
