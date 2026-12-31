// Paint.h
//

#ifndef PAINT_H
#define PAINT_H

#include <windows.h>
#include "decor.h"

// Not in the original: in an own level, blocks and objects can have another color, and nobody touches some blocks: one goes
// through them (a secret). Both are kept as one number, which is 0 if nothing is different from the usual one:
//
//    PAINT_ON | 0xRRGGBB		this color
//    PAINT_GHOST				nobody touches it. Only for the blocks of CDecor::m_decor
//    1, 2					a kind of bomb, see electric.h. Only for objects
//    PAINT_LENGTH			how long the lightning of this machine is, see lightning.h. For a teleporter: how many chests it needs, see
//							teleport.h. Only for the blocks of CDecor::m_decor
//
// Enemies in a helicopter or in a tank have two colors: their own one (ObjectGetPaint) and that of their slime (SlimeGet). This is
// only what is behind both, see ObjectGetRaw:
//
//    PAINT_BODY | 0xRRGGBB	its own color. That of its slime is a number, see SlimeGet
//    PAINT_BOTH | ...		both, a bit less exact: 16 bits for each one. The last 5 bits are where that number is otherwise
//
// - A block has it in its Cellule.
// - An object has it in two numbers that the original doesn't use: MoveObject::depth (with what buildfree.cpp has there) and
//   MoveObject::unknown2. So everything that copies, sends or saves an object does it with its color, too.
// - In the file of a level, the blocks are like in the original. Their paint comes behind everything else (PaintPart). An older
//   version doesn't look there: it shows the level as if nothing had a color, and all blocks were solid.
//
// While a level is played, a block that nobody touches isn't in m_decor at all, but in m_ghost: so there is nothing for the
// rules of the game, and only the picture shows it.

#define PAINT_ON		0x01000000
#define PAINT_GHOST		0x02000000
#define PAINT_LENGTH	0xFC000000		// above LENGTHSHIFT bits
#define LENGTHSHIFT		26
#define PAINT_KEEP		(PAINT_GHOST|PAINT_LENGTH)		// what isn't about the color
#define PAINT_BODY		0x04000000
#define PAINT_BOTH		0x08000000
#define PAINT_MOST		0x0FFFFFFF		// more than what ObjectGetRaw returns

extern DWORD	CellGetPaint(const Cellule* pCell);
extern void		CellSetPaint(Cellule* pCell, DWORD paint);
extern BOOL		CellIsSame(const Cellule* pA, const Cellule* pB);
extern void		CellClear(Cellule* pCell, int nb);
extern void		CellRead(Cellule* pCell, const FileCell* pFrom, int nb);	// only the pictures
extern void		CellWrite(FileCell* pTo, const Cellule* pCell, int nb);

extern DWORD	ObjectGetPaint(const MoveObject* pObject);
extern void		ObjectSetPaint(MoveObject* pObject, DWORD paint);
extern DWORD	ObjectGetRaw(const MoveObject* pObject);			// all of it, to copy it with ObjectSetRaw
extern void		ObjectSetRaw(MoveObject* pObject, DWORD raw);
extern void		ObjectSetDepth(MoveObject* pObject, int depth);
extern BOOL		LevelHasObjectPaint(const void* pLevel, int size);		// does an object of it have a color?

// Two tables of blocks as a part of a file. PaintSize: 0 if none of them has any paint. Then there is no such part.

extern int		PaintSize(const Cellule* pDecor, const Cellule* pBigDecor, int nb);
extern void		PaintWrite(BYTE* pPart, const Cellule* pDecor, const Cellule* pBigDecor, int nb);
extern int		PaintGetSize(const void* pPart, int size);	// 0: this is no such part
extern void		PaintRead(const void* pPart, int size, Cellule* pDecor, Cellule* pBigDecor, int nb, BOOL bPlay = FALSE);	// bPlay: empty blocks keep it, too

// The paint of some blocks of m_decor. Both lists have so many bytes from one to the next, and the cells become larger and larger.

extern void		PaintFindSome(const void* pPart, int size, const int* pCell, DWORD* pPaint, int step, int nb);

struct BuildPiece;

extern int		PieceGetShape(const BuildPiece* pPiece, int x, int y);		// for ice, see ice.h

#endif
