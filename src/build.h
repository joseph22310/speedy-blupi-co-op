// build.h
//
#ifndef BUILD_H
#define BUILD_H

#include "decor.h"

// Not in the original: what makes the editor easier. decbuild.cpp has what is done to the level, evbuild.cpp the mouse, the
// keys and the buttons. The blocks and objects themselves are still placed by the original functions (decdesign.cpp).

#define DIMSCREENX		10		// a level that isn't larger than a screen has these cells
#define DIMSCREENY		8

// An item of the menus at the left.

struct BuildItem
{
	int		menu;		// 0 for WM_DECOR1...
	int		index;		// its number for CDecor::PlaceDecor1...
	int		slot;		// how it looks: this place in m_lastDecorIndexes (-1: it always looks the same)
	int		variant;
	int		lift;		// the blocks of a lift: m_iconLift (-1: no lift)
	int		key;		// the color of a key
	int		channel;	// the color of an enemy
	BOOL	bBelt;		// a conveyor belt to the left
};

// What the player chooses with a click on an item that is already there. The usual items don't have it.

extern int		g_buildKey;
extern int		g_buildChannel;
extern BOOL		g_buildBelt;
extern void		BuildReset();
extern int*		GetLiftTable(int iconLift);		// decdesign.cpp: what a lift can look like

// A part of a level.

struct BuildPiece
{
	POINT		dim;			// in cells
	Cellule		decor[MAXCELX][MAXCELY];
	Cellule		bigDecor[MAXCELX][MAXCELY];
	int			nbObject;
	MoveObject	object[MAXMOVEOBJECT];	// their positions are counted from the left upper corner
	int			starts;			// one bit for each start place in it
	POINT		startPos[NBTEAM];
	int			startDir[NBTEAM];
};

extern void		PieceMirror(BuildPiece* pPiece);
extern BOOL		PieceCheck(BuildPiece* pPiece);
extern BOOL		PieceWrite(int number, const BuildPiece* pPiece);
extern BOOL		PieceRead(int number, BuildPiece* pPiece);
extern BOOL		PieceDelete(int number);
extern int		PieceList(int* pList, int max);

#define MAXPIECE		99

// The level, without what belongs to its page (its name, its music, its background and its size).

struct BuildState
{
	Cellule		decor[MAXCELX][MAXCELY];
	Cellule		bigDecor[MAXCELX][MAXCELY];
	POINT		blupiStartPos[NBTEAM];
	int			blupiStartDir[NBTEAM];
	int			startTeams;
	int			startCoop;
	int			nbPlace;		// so many of moveObject are in use. Those behind them are empty, or not even there (see BuildGetSize)
	MoveObject	moveObject[MAXMOVEOBJECT];	// must be the last one
};

extern int		BuildGetSize(const BuildState* pState);							// decundo.cpp: without what is empty
extern void		BuildCopyState(BuildState* pDest, const BuildState* pSource);	// pDest must have all its places
extern BOOL		BuildHasColor(int type);		// an object with a color that the player chooses (MoveObject::channel)
extern BOOL		BuildIsSameCell(const Cellule* pA, const Cellule* pB);				// decundo.cpp
extern BOOL		BuildHasIcon(int type);
extern BOOL		BuildIsSameObject(const MoveObject* pA, const MoveObject* pB);
extern BOOL		BuildCheckObject(MoveObject* pObject);								// decbuild.cpp: can it be in a level?
extern void		BuildWriteTeams(DescFile* pDesc, MoveObject* pObject, const BuildState* pState);	// decbattle.cpp

// What the player is doing.

enum { TOOL_ITEM, TOOL_AREA, TOOL_PASTE, TOOL_HERE };
enum { DRAG_NONE, DRAG_VIEW, DRAG_FILL, DRAG_AREA, DRAG_MOVE, DRAG_LIFT, DRAG_NEWLIFT, DRAG_MAP };
enum { PANEL_NONE, PANEL_MAP, PANEL_PIECES, PANEL_HELP };

struct BuildTool
{
	int			tool;
	int			drag;
	int			panel;
	POINT		mouse;			// where it is in the picture
	BOOL		bArea;			// is there a selected area?
	RECT		area;			// in cells
	POINT		from;			// the cell where he has pressed the button
	int			step;			// a large picture fills more than one cell
	BOOL		bErase;			// the rectangle will be empty
	int			lift;			// the object whose way changes
	BOOL		bEnd;			// at its end, or at its start
	BuildPiece*	pPiece;			// what is on the mouse
	POINT		grip;			// its cell that is under the mouse
	BOOL		bFull;			// no object was free
};

extern BuildTool	g_build;

extern RECT		BuildGetRect(POINT cel);		// from where he has pressed the button up to here
extern RECT		BuildGetPlace(POINT cel);		// where the piece on the mouse will be

#endif
