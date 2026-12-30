// BuildNpc.h
//

#ifndef BUILDNPC_H
#define BUILDNPC_H

// Not in the original: the window of the editor for what a talking Blupi says (npc.h), see buildnpc.cpp. While it is open, it
// gets everything: the mouse, the keys and the wheel.

extern BOOL		NpcEditIsOpen();
extern BOOL		NpcEditGetSpot(int what, int value, POINT* pPos);	// for the tutorial: a place in it, in the layer of the counters

#endif
