// Npc.h
//

#ifndef NPC_H
#define NPC_H

#include <windows.h>
#include "decor.h"

// Not in the original: a Blupi who stands in an own level, and talks to whoever comes to him (TYPE_NPC). The player goes from
// one of his texts to the next one, or chooses what he answers, and each answer leads to another text. So the texts are boxes
// in a diagram, with lines between them. All of it is chosen in the editor (buildnpc.cpp): also his name, his size, and which
// emotes he shows. His color is that of the object, see paint.h.
//
// All that he says is one block of data, a record. The game keeps all records of all levels that it has seen in the memory, and
// each one has a key, which is made of what is in it. The object only has this key, in its four numbers. So everything that
// copies, turns, sends or undoes an object does it with these too, and there are never two different records with the same key.
// A level has the records of its objects in a part at the end of its file, before its own music (tune.h).
//
// What a player does with him is only for this player: nothing of it changes the level or the rules.

#define NPCNAME			20			// letters
#define NPCTEXT			200
#define NPCANSWER		48
#define MAXNPCANSWER	4
#define MAXNPCBOX		60
#define NPCSIZEMIN		30			// percent
#define NPCSIZEMAX		400
#define NPCSIZESTEP		10
#define NPCFAR			8000		// the largest place in the diagram
#define NPC_END			-1			// no other text comes

struct NpcAnswer
{
	char		text[NPCANSWER+1];
	int			next;				// this box comes then, or NPC_END
};

struct NpcBox
{
	char		text[NPCTEXT+1];
	int			emote;				// what he shows with it: 0 = nothing, 1 = the first emote...
	int			x, y;				// in the diagram
	int			next;				// without answers: this box comes then
	int			nbAnswer;
	NpcAnswer	answer[MAXNPCANSWER];
};

struct Npc
{
	char		name[NPCNAME+1];
	int			size;				// percent
	int			come;				// an emote when somebody comes, and when he goes away again
	int			go;
	int			nbBox;				// at least 1: it begins with the first one
	NpcBox		box[MAXNPCBOX];
};

extern void			NpcNew(Npc* pNpc);						// as it is at first
extern void			NpcClear(NpcBox* pBox);
extern DWORD64		NpcGetFirst();							// buildcustom.cpp: a new one
extern DWORD64		NpcKeep(const Npc* pNpc);				// returns its key, or 0: no memory
extern BOOL			NpcRead(DWORD64 key, Npc* pNpc);		// FALSE: nobody knows it. Then it says nothing
extern int			NpcGetSize(DWORD64 key);				// percent
extern void			NpcGetName(DWORD64 key, char* pName);	// NPCNAME+1 letters: faster than NpcRead
extern const BYTE*	NpcGetRecord(DWORD64 key, int* pSize);	// for the others
extern DWORD64		NpcTakeRecord(const BYTE* pData, int size);	// from them. 0: it is damaged

extern DWORD64		NpcGetKey(const MoveObject* pObject);
extern void			NpcSetKey(MoveObject* pObject, DWORD64 key);

// How far a player is in his conversation. The recordings have it, and in a game with others, all know it from each other: so
// whoever looks at him sees all of it, and also what he answers. Up to version 1.7, only the first text was seen then.

struct NpcTold
{
	BOOL		bKnown;				// FALSE: nobody has told it
	BOOL		bOn;				// the rest is 0 without a conversation
	POINT		place;				// of the one who talks: posStart
	int			box;				// or NPC_END: it is over, but the player is still there
	int			answer;				// chosen
	int			said;				// he says this one now, or -1
};

extern void			NpcGetTold(NpcTold* pTold);				// this player
extern void			NpcTell(int player, const NpcTold* pTold);	// a player in a recording or in the game. 0 for one player
extern void			NpcTellNothing();

// The part of a level: the records of all these objects

extern BYTE*		NpcMakePart(const MoveObject* pObject, int nb, int* pSize);		// free it. NULL: there are none
extern int			NpcCheckPart(const void* pPart, int size);	// how many of these bytes are such a part?
extern void			NpcReadPart(const void* pPart, int size);

#endif
