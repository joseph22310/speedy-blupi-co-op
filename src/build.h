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
	DWORD	slime;		// the color of its slime, if it also has its own color
	int		length;		// of lightning, see lightning.h
	int		fire;		// how often an enemy shoots, see cannon.h
	DWORD64	npc;		// what this Blupi says (npc.h). 0: he is a new one. For a cannon: CannonGetKey
};

// One of several items in the same place, see buildpile.cpp.

struct PileItem
{
	BuildItem	item;
	int			channel, icon;	// its picture. -1: that of the menu
	DWORD		paint;
};

// One of the looks of an item, see buildlook.cpp.

#define MAXLOOKS		160

struct BuildLook
{
	BuildItem	item;
	int			channel, icon;	// its picture
	int			number;			// what is written on it, or 0
	int			text;			// and below it
	BOOL		bNow;			// the next one looks like this
};

// The pipette, see buildpick.cpp.

extern BOOL		PickIsColor();			// the next click in the level is for the open box with the colors, or for the pencil
extern BOOL		PickIsOn();
extern void		PickEnd();
extern void		PickClose();
extern void		PickSee(CPixmap* pPixmap);

extern BOOL		ToolHasItem();
extern int		LooksGetMenu();			// of the item whose looks are shown
extern int		ItemsGetMenu();			// builditem.cpp: the menu that is open

// Some blocks of the last menu are one item: an item with several colors, or one with several sides.

struct BlockKind
{
	int		index;		// of the item, see custom.h
	int		first, nb;	// its blocks
	int*	pLast;		// the next one that is placed
	const short*	pIcon;	// its blocks, if their numbers aren't one after the other
};

extern int		GetShownIcon(int icon);
extern const BlockKind*	KindFind(int icon);		// the one that has this block, or NULL
extern const BlockKind*	KindGet(int index);		// the one of this item
extern int		KindGetIcon(const BlockKind* pKind, int look);	// the block
extern int		KindGetLook(const BlockKind* pKind, int icon);	// the other way round. -1: it has no such block
extern BOOL		TurnedCan();			// are there machines, springs and lightning in all directions, and cannons?
extern BOOL		FarCan();				// can one choose how far a cannon sees?

extern int		CustomGetText(int index);		// the name of an item. The next text is what it is for
extern BOOL		CustomIsName(int text);

#define MENUCUSTOM		11		// WM_DECOR12, see buildcustom.cpp

// What the player chooses with a click on an item that is already there. The usual items don't have it.

extern int		g_buildKey;
extern int		g_buildChannel;
extern BOOL		g_buildBelt;
extern int		g_buildSlime;	// these two stay for the next items
extern int		g_buildKeyMore;
extern int		g_buildChest;	// the next connected chest gets this number+1, see chest.h
extern int		g_buildTime;
extern DWORD64	g_buildNpc;		// what the next talking Blupi says, see npc.h. 0: he is a new one
extern BOOL		CustomHasWay(int index);		// buildcustom.cpp
extern BOOL		CustomIsObjectItem(int index);
extern BOOL		BoxIsOpen();					// the box above an item
extern BOOL		BoxIsText();
extern BOOL		BoxIsMinus();			// is - a part of what he is typing there?
extern BOOL		BoxIsTyping();
extern BOOL		ColorIsDrag();
extern BOOL		BuildShowsChests();				// does he have connected chests? Then he sees all lines between them
extern void		GhostBegin(BOOL bGhost);		// the next blocks for CUSTOM_GHOST become walk-through, or solid again
extern void		BoxClose();
extern void		BuildReset();

// In the original, a click on an item that is already there gives it its next look: another block of the same kind, another
// color, or another side. The player can lock the look (BuildIsLock). Then all of them get the one that he has chosen, also if
// he chooses another item in the meantime. g_bBuildKeep is only TRUE while the level gets such a click: the tutorial and the AI
// helper build in their own way.
//
// g_lastKey and the next two are what the last click has made of it. The next item doesn't get that, but if he locks it, it
// is what he wants to keep.

extern BOOL		BuildIsLock();
extern BOOL		g_bBuildKeep;
extern int		g_lastKey;
extern int		g_lastChannel;
extern BOOL		g_lastBelt;
extern void		BuildSetLast();					// the last ones are like the next ones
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

// The older versions of a level, see buildsave.cpp.

#define MAXVERSION		20

struct LevelVersion
{
	DWORD		number;			// LevelGetNumber
	LONGLONG	time;			// in seconds
};

extern int		VersionList(DWORD number, LevelVersion* pList, int max);
extern BYTE*	VersionRead(const LevelVersion* pVersion, int* pSize);
extern void		VersionGetText(const LevelVersion* pVersion, char* pText);
extern BOOL		BuildGetSaveTime(SYSTEMTIME* pTime);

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

enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT, ALIGN_TOP, ALIGN_MIDDLE, ALIGN_BOTTOM, ALIGN_SPREADX, ALIGN_SPREADY, ALIGN_GRID, NBALIGN };	// PANEL_ALIGN
enum { TOOL_ITEM, TOOL_AREA, TOOL_PASTE, TOOL_HERE, TOOL_PENCIL, TOOL_FILL, TOOL_PICK, TOOL_LINE, TOOL_PLACE };	// see buildpencil.cpp, buildfill.cpp, buildpick.cpp, buildline.cpp and buildplace.cpp
enum { DRAG_NONE, DRAG_VIEW, DRAG_FILL, DRAG_AREA, DRAG_MOVE, DRAG_LIFT, DRAG_NEWLIFT, DRAG_MAP, DRAG_OBJECT, DRAG_LINE };
enum { PART_ALL, PART_START, PART_END };	// of an object
enum { PANEL_NONE, PANEL_MAP, PANEL_PIECES, PANEL_HELP, PANEL_ITEMS, PANEL_AI, PANEL_LOOKS, PANEL_TOOLS, PANEL_OPTIONS, PANEL_ALIGN, PANEL_PICTURE };	// see builditem.cpp, aipanel.cpp, buildlook.cpp and buildtool.cpp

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
extern int		BuildGetSpeed();				// how fast the view moves: 0 to 4
extern int		BuildGetPercent();
extern void		BuildNextSpeed();
extern int		BuildGetWay(int way);
extern void		BuildNextGrid();
extern BOOL		BuildIsFree();					// the middle button moves an item to any place
extern BOOL		BuildIsStack();					// an item goes behind what is already there
extern BOOL		BuildFindObject(const MoveObject* pObject, BuildItem* pItem);	// decbuild.cpp: which item of the menus is it?
extern BOOL		BuildFindBlock(BOOL bBig, int icon, BuildItem* pItem);		// the same for a block of m_bigDecor or m_decor
extern int		BuildGetSlot(int menu, int index, int** ppTable);			// where CDecor keeps which one of its looks was the last, or -1
extern BOOL		IsMovingType(int type);			// decbuild.cpp: it always has a way
extern BOOL		BuildIsHidden();				// evbuild.cpp: has the player hidden the buttons at the lower right?
extern BOOL		BuildIsMenu();					// evbuild.cpp: is a menu open? It has the size of the buttons
extern BOOL		BuildHasSnap();					// evbuild.cpp: is the current item one that the grid is for?
extern BOOL		BuildHasFill(BOOL bEmpty);		// evbuild.cpp: can it fill an area? bEmpty: one without blocks
extern POINT	FillGet(int rank);				// buildfill.cpp: the cells that FillFind has found
extern BOOL		FillIsIn(int x, int y);

extern RECT		BuildGetRect(POINT cel);		// from where he has pressed the button up to here
extern RECT		BuildGetPlace(POINT cel);		// where the piece on the mouse will be

#endif
