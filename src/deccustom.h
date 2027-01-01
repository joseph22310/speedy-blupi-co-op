// DecCustom.h
//

#ifndef DECCUSTOM_H
#define DECCUSTOM_H

#include "custom.h"
#include "decor.h"

// Not in the original: the rules of the items in custom.h (deccustom.cpp). Those that need the level are in CDecor.

#define TIMEDMAX	99			// seconds of a timed switch, or from one bird of a nest to the next one
#define TIMEDUSUAL	5
#define NBNEST		16			// so many birds of a nest have different numbers, see CDecor::ShareNest
#define SWITCHFAR	20		// cells: the saws next to a switch

#define NBSWARM		3			// so many come out of a nest that has been destroyed
#define SIGNPART	7			// letters in each part of the text of a sign
#define SIGNTEXT	(SIGNPART * (TYPE_SIGNEND - TYPE_SIGNTEXT + 1))
#define SLIMEVALUE	4096		// see SHARE_START

struct NestSwarm
{
	int		number;				// of the first one, see NBNEST
	int		way[NBSWARM];		// see CDecor::SwarmChoose. 16 bits
};

typedef struct
{
	int			id;				// see share.h
	int			type;
	POINT		pos;
	NestSwarm	swarm;
}
NestBroken;

extern BOOL		CustomIsBlock(int icon);
extern BOOL		CustomIsObject(const MoveObject* pObject);
extern BOOL		CustomIsNewBlock(int icon);					// version 1.5 doesn't know it yet
extern BOOL		ShieldIsFirst(const MoveObject* pObject);	// see ICON_SHIELDFIRST
extern BOOL		CustomIsNewObject(const MoveObject* pObject);
extern BOOL		CustomIsNewestBlock(int icon);
extern BOOL		CustomIsLatestBlock(int icon);
extern BOOL		CustomIsTurnedBlock(int icon);
extern BOOL		CustomIsTurnedObject(const MoveObject* pObject);
extern BOOL		CustomIsTurnedFile(const void* pLevel, int size);	// is there something that is newer than version 1.73?
extern void		CustomRemoveTurned(void* pLevel, int size);
extern BOOL		CustomIsFarObject(const MoveObject* pObject);			// ...than version 1.74? That one can play it, but not build it: it puts the usual number back
extern BOOL		CustomIsLatestFile(const void* pLevel, int size);	// is there something that is newer than version 1.72?
extern void		CustomRemoveLatest(void* pLevel, int size);
extern BOOL		CustomIsNewestObject(const MoveObject* pObject);		// version 1.64 doesn't know it yet
extern BOOL		CustomIsNewestFile(const void* pLevel, int size);	// is there something that is newer than version 1.64?
extern BOOL		CustomIsNewFile(const void* pLevel, int size);	// or its colors, and the blocks that nobody touches
extern BOOL		CustomIsFile(const void* pLevel, int size);	// a level as it is in a file: does it have them?
extern void		CustomRemoveNewest(void* pLevel, int size);
extern void		CustomRemove(void* pLevel);					// for an older version: only the first OLDOBJECT objects
extern BOOL		CustomIsStill(const MoveObject* pObject);	// it doesn't go its way (now)
extern BOOL		CustomIsBehind(int type);					// Blupi doesn't touch it
extern BOOL		CustomIsText(int type);						// a part of the text of a sign
extern BOOL		CustomIsBack(int type);						// it is behind Blupi
extern void		CustomCheck(MoveObject* pObject);			// one from a file or from the network

// As long as there is one of these, new shots and what comes from them have this color.

class SlimeUse
{
public:
	SlimeUse(int slime);
	~SlimeUse();

private:
	int		m_before;
};

// Enemies in a helicopter or in a tank have a color of their own, and one for their slime.

extern BOOL		BodyHas(int type);
extern BOOL		BodyCan();									// not in the editor of a host with an older version
extern DWORD	BodyGet(const MoveObject* pObject);			// PAINT_ON | color, or 0: one of the usual ones (its channel)
extern void		BodySet(MoveObject* pObject, DWORD paint);
extern DWORD	BodyRound(DWORD color);					// what is left of a color if the object has two of them (PAINT_BOTH)

extern BOOL		SlimeHas(int type);
extern int		SlimeGet(const MoveObject* pObject);
extern void		SlimeSet(MoveObject* pObject, int slime);
extern int		SlimeGetCreature(const MoveObject* pObject);
extern void		SlimeStart(MoveObject* pObject);
extern int		ObjectGetCycle(const MoveObject* pObject);		// the steps of its way, there and back
extern int		SlimeGetStop(const MoveObject* pObject);	// timeStopEnd without the color
extern void		SlimeSetStop(MoveObject* pObject, int stop);

extern RECT		WallBombGetRect(const MoveObject* pObject);
extern BOOL		NestIs(int type);
extern BOOL		NestIsBird(const MoveObject* pObject);
extern BOOL		SwarmIs(const MoveObject* pObject);			// it has just come out of a nest that was destroyed
extern const NestSwarm*	NestGetSwarm(int id);				// what comes out of a nest that this player has just destroyed, or NULL

#endif
