// Joint.h
//

#ifndef JOINT_H
#define JOINT_H

#include "build.h"

// Not in the original: several players build a level together. It is one of those that the host has made with the editor. They
// are in the lobby (COOP_LOBBY) all the time, but the editor is on the screen of those who take part.
//
// What a player does is on his own screen at once. It goes to the host as an edit: the cells, objects and start places that
// are different now. The host puts all edits in an order, and sends them to everybody, also to the one who has made them. So
// each computer has the level as it is for the host (g_sure), and above it the own edits that the host has not sent back yet.
// What the player sees is both together (JointGetLevel). In the end, it is the same for everybody. A sum shows whether it
// really is: if not, the player gets the whole level again.
//
// Undo only takes back what the player has done himself, and nothing that somebody else has changed since then.
//
// Only the host has a file for the level. The others can keep a copy after it, if he allows it (evkeep.cpp). The name of the
// level, its music and its background can't be changed here.
//
// The versions up to 1.3 don't know these messages: such a player stays in the lobby. Those up to 1.41 only know levels with
// OLDOBJECT objects. When there are more, such a player goes back to the lobby. If the host has such a version, there can't
// be more (JointIsLarge). It is the same with version 1.5 and what it doesn't know yet (JointIsNew).
//
// - JOINTMSG_BEGIN from the host: they build this level from now on. Also for somebody who comes later, or asks for it
// - JOINTMSG_END from the host
// - JOINTMSG_EDIT from a player to the host, and from the host to all. JOINTMSG_EDITLARGE if there are many objects in it
// - JOINTMSG_PAINT: one of these two, and which colors its blocks and objects have (paint.h)
// - JOINTMSG_HERE: a player goes to the editor, tries the level out, or is in the lobby again
// - JOINTMSG_AGAIN from a player: his level is not like that of the host any more
// - JOINTMSG_NPC: what a Blupi says (npc.h), before the level or the edit with him
// - JOINTMSG_MOUSE: where the mouse of a player is (fast), and from the host those of all

enum // JointGetPlayer
{
	JOINT_AWAY,				// in the lobby
	JOINT_BUILDS,
	JOINT_TESTS
};

extern BOOL		JointIsOn();				// do they build a level?
extern BOOL		JointIsHere();				// does this player take part?
extern BOOL		FirstItemsAreThere();		// evjoint.cpp. Are there the pictures for the items of the first game?
extern int		JointGetMost();					// so many places for objects are possible: it depends on the version of the host
extern BOOL		JointIsLarge();				// can the level have more than OLDOBJECT objects, and the items of custom.h?
extern BOOL		JointIsLatest();			// does the host know what is newer than version 1.72?
extern BOOL		JointIsTurned();			// ...than version 1.73?
extern BOOL		JointIsFar();				// ...than version 1.74?
extern BOOL		JointIsNewest();			// and what is newer than version 1.64?
extern BOOL		JointIsNew();				// and what is newer than version 1.5?
extern BOOL		JointIsOut(int player);		// host: his version is too old for this level
extern int		JointGetPlayer(int player);
extern int		JointGetGame();
extern int		JointGetMission();
extern BOOL		JointHost(const DescFile* pDesc, const BuildState* pState, int game, int mission, int tune);
extern void		JointEnd();					// host
extern void		JointSetHere(int here);		// this player: JOINT_AWAY...

// The level as this player sees it. JointGetFile writes it like in a file: free it.
extern const BuildState*	JointGetLevel();
extern BYTE*	JointGetFile(int* pSize);
extern BOOL		JointHasChanged();			// is there something new from the others since the last time?
extern BOOL		JointMustSave(BOOL bNow);	// host: has it been changed since the last time that this was TRUE?
extern void		JointSaveFailed();			// it must be tried again

// This player has changed something. bSame: it is a part of the last step for undo. Returns FALSE if this step is empty now.
extern BOOL		JointEdit(const BuildState* pBefore, const BuildState* pNow, BOOL bSame);
extern BOOL		JointCanUndo(BOOL bRedo);
extern BOOL		JointUndo(BOOL bRedo, RECT* pArea);	// pArea: the cells where something is different now

// The mice of the others, in pixels of the level.
extern void		JointSetMouse(POINT pos);
extern BOOL		JointGetMouse(int player, POINT* pPos);

// For coop.cpp.
extern void		JointClose();
extern void		JointJoin(int player);		// host: this player is there now
extern void		JointLeft(int player);
extern void		JointReceive(int player, const BYTE* pData, int size);
extern void		JointUpdate();

#endif
