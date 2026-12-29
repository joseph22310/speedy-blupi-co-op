// build.h
//
#ifndef BUILD_H
#define BUILD_H

#include "decor.h"
#include "buildtour.h"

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
	int		color;		// of the last menu: which one of several blocks (see BlockKind), or g_buildSlime
	int		time;		// the seconds of a timed switch or of a nest
	DWORD	paint;		// what the player has chosen instead of its color, see NextGetPaint
};

// Some blocks of the last menu are one item: an item with several colors, or one with several sides.

struct BlockKind
{
	int		index;		// of the item, see custom.h
	int		first, nb;	// its blocks
	int*	pLast;		// the next one that is placed
};

extern int		GetShownIcon(int icon);
extern const BlockKind*	KindFind(int icon);		// the one that has this block, or NULL
extern const BlockKind*	KindGet(int index);		// the one of this item

extern int		CustomGetText(int index);		// the name of an item. The next text is what it is for
extern BOOL		CustomIsName(int text);

#define MENUCUSTOM		11		// WM_DECOR12, see buildcustom.cpp

// What the player chooses with a click on an item that is already there. The usual items don't have it.

extern int		g_buildKey;
extern int		g_buildChannel;
extern BOOL		g_buildBelt;
extern int		g_buildSlime;	// these two stay for the next items
extern int		g_buildKeyMore;
extern int		g_buildTime;
extern BOOL		CustomHasWay(int index);		// buildcustom.cpp
extern BOOL		CustomIsObjectItem(int index);
extern BOOL		BoxIsOpen();					// the box above an item
extern BOOL		BoxIsText();
extern BOOL		BoxIsTyping();
extern BOOL		ColorIsDrag();
extern void		GhostBegin(BOOL bGhost);		// the next blocks for CUSTOM_GHOST become walk-through, or solid again
extern void		BoxClose();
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
	BOOL		bTurned;		// all of its blocks must take their look from each other again
};

#define BIGMARINE		203		// it is in bigDecor, but it isn't larger than a cell

extern void		PieceMirror(BuildPiece* pPiece);
extern BOOL		PieceTurn(BuildPiece* pPiece, BOOL bCustom);	// buildturn.cpp
extern BOOL		PieceCheck(BuildPiece* pPiece);
extern BOOL		PieceWrite(int number, const BuildPiece* pPiece);
extern BOOL		PieceRead(int number, BuildPiece* pPiece);
extern BOOL		PieceDelete(int number);
extern int		PieceList(int* pList, int max);

#define MAXPIECE		99

// The level, without what belongs to its page (its name, its music, its background and its size).

struct BuildState
{
	Grid<Cellule>	decor;		// both have the size of the level
	Grid<Cellule>	bigDecor;
	POINT		blupiStartPos[NBTEAM];
	int			blupiStartDir[NBTEAM];
	int			startTeams;
	int			startCoop;
	int			nbPlace;		// so many of moveObject are in use. Those behind them are empty
	MoveObject	moveObject[MAXMOVEOBJECT];	// must be the last one
};

extern void		BuildCopyState(BuildState* pDest, const BuildState* pSource);		// decundo.cpp
extern BOOL		BuildHasColor(int type);		// an object with a color that the player chooses (MoveObject::channel)
extern BOOL		BuildIsSameCell(const Cellule* pA, const Cellule* pB);				// decundo.cpp
extern BOOL		BuildHasIcon(int type);
extern BOOL		BuildIsSameObject(const MoveObject* pA, const MoveObject* pB);
extern BOOL		BuildCheckObject(MoveObject* pObject, POINT dim);					// decbuild.cpp: can it be in a level of this size?
extern void		BuildWriteTeams(DescFile* pDesc, MoveObject* pObject, const BuildState* pState);	// decbattle.cpp

// What the player is doing.

enum { TOOL_ITEM, TOOL_AREA, TOOL_PASTE, TOOL_HERE, TOOL_PENCIL };		// TOOL_PENCIL: see buildpencil.cpp
enum { DRAG_NONE, DRAG_VIEW, DRAG_FILL, DRAG_AREA, DRAG_MOVE, DRAG_LIFT, DRAG_NEWLIFT, DRAG_MAP, DRAG_OBJECT };
enum { PART_ALL, PART_START, PART_END };	// of an object
enum { PANEL_NONE, PANEL_MAP, PANEL_PIECES, PANEL_HELP, PANEL_ITEMS, PANEL_AI };	// see builditem.cpp and aipanel.cpp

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
	int			part;			// DRAG_OBJECT: all of it, or one end of its way
	int			start;			// or this start place, otherwise -1
	POINT		dragFrom;		// where it was in the level
	POINT		dragMouse;		// where the mouse was in the level
	BOOL		bMoved;			// the mouse has moved since the button was pressed
	BuildPiece*	pPiece;			// what is on the mouse
	POINT		grip;			// its cell that is under the mouse
	BOOL		bFull;			// no object was free
};

extern BuildTool	g_build;

// How items are placed: buildfree.cpp.

extern int		BuildGetGrid();					// pixels
extern void		BuildNextGrid();
extern BOOL		BuildIsFree();					// the middle button moves an item to any place
extern BOOL		BuildIsStack();					// an item goes behind what is already there
extern BOOL		BuildFindObject(const MoveObject* pObject, BuildItem* pItem);	// decbuild.cpp: which item of the menus is it?
extern BOOL		BuildFindBlock(BOOL bBig, int icon, BuildItem* pItem);		// the same for a block of m_bigDecor or m_decor
extern int		BuildGetSlot(int menu, int index, int** ppTable);			// where CDecor keeps which one of its looks was the last, or -1
extern BOOL		IsMovingType(int type);			// decbuild.cpp: it always has a way
extern BOOL		BuildIsHidden();				// evbuild.cpp: has the player hidden the buttons at the lower right?
extern BOOL		BuildHasSnap();					// evbuild.cpp: is the current item one that the grid is for?

extern RECT		BuildGetRect(POINT cel);		// from where he has pressed the button up to here
extern RECT		BuildGetPlace(POINT cel);		// where the piece on the mouse will be

#endif
