// BuildBox.h
//

#ifndef BUILDBOX_H
#define BUILDBOX_H

#include "build.h"

// Not in the original: the box that appears above an item in the editor. buildcustom.cpp has the box itself, with numbers, a
// text, or some things to choose from. buildpaint.cpp has what is for colors.
//
// - VIEW_ITEM: what this item has to choose. In its corner there is a small button for the color. If there are pictures, it is a
//   large one next to them
// - VIEW_CHIP: there is nothing but the color. Then it is only this button, on the item itself
// - VIEW_COLOR: the player has pressed it, and chooses the color
//
// The color pencil has one too (BOX_PENCIL). It is always there as long as he has the pencil, see buildpencil.cpp.

enum { VIEW_ITEM, VIEW_CHIP, VIEW_COLOR };
enum { BOX_NONE, BOX_BLOCK, BOX_OBJECT, BOX_TEXT, BOX_PENCIL };
enum { ROW_COLOR = -1, ROW_TIME, ROW_WAITSTART, ROW_GO, ROW_WAITEND, ROW_BACK, ROW_FIRE, ROW_CANNONRATE, ROW_CANNONFIRST, ROW_CANNONEVERY, ROW_CHEST, ROW_DOOR, ROW_LENGTH, ROW_NEED, ROW_SIZE, ROW_HUBNUMBER, ROW_HUBLEVEL, ROW_HUBFREE, ROW_CANNONWAY, ROW_CANNONTURN, ROW_CANNONAIM, ROW_CANNONFAR, ROW_PLACEX, ROW_PLACEY, ROW_ENDX, ROW_ENDY, ROW_RANGE, ROW_RED, ROW_GREEN, ROW_BLUE };

#define MAXROW		6

// The same box can also have the place of an object instead: see buildplace.cpp.

extern BOOL		PlaceIsBox();
extern void		PlaceLeave();
extern BOOL		PlaceIsRow(int row);
extern int		PlaceGetMost(int row);

#define MAXTYPED	6

#define BOXEDGE		8
#define BOXHEAD		15			// of the title
#define COLOREDGE	RGB(255, 210, 60)
#define CHIPDIM		22			// the button for the color, alone on its item...
#define CHIPTINY	12			// in small cells
#define CHIPSMALL	14			// ...or in the corner of the box

struct BoxState
{
	BoxItem	item;
	int		view;
	POINT	anchor;			// above this place in the level
	RECT	rect;			// in the layer of the counters
	RECT	mouse;			// the mouse can be here: up to the item
	RECT	chip;			// VIEW_ITEM: the button for the color
	int		row[MAXROW];	// ROW_...
	int		nbRow;
	BOOL	bSlime;			// colors below them
	RECT	talk;			// the button for what a Blupi says or for the picture of a door, or an empty one
	RECT	slime;			// next to these: the button for any color of the slime, or an empty one
	BOOL	bPaint;			// it can have any color
	int		select;			// this row gets what is typed
	char	typed[MAXTYPED+1];	// the digits of a number
	BOOL	bTyping;
	BOOL	bPress;			// the button was pressed in it
	BoxItem	wait;			// the mouse is on this item...
	DWORD	time;			// ...since then
};

extern BoxState	g_box;

extern void		ItemsDrawName(CPixmap* pPixmap, RECT rect, int name, int font);	// builditem.cpp: in one or two lines
extern void		BoxDrawMiddle(CPixmap* pPixmap, int x, int y, char* pText, int font);
extern BOOL		BoxIsInside(RECT rect, POINT pos);

// buildjump.cpp

extern void		JumpClose();
extern BOOL		JumpHasMouse(POINT pos);
extern BOOL		JumpGetSpot(int spot, POINT* pPos);		// for the tutorial

// buildpaint.cpp

extern DWORD	NextGetPaint(int menu, int index);		// the next one of this item gets it
extern void		NextSetPaint(int menu, int index, DWORD paint);
extern int		PaintGetChannel(BOOL bBig, int icon);	// of a block
extern POINT	ColorGetDim();							// VIEW_COLOR: how large is it?
extern RECT		ColorGetRow(int row);					// the numbers
extern RECT		ChipGetRect();
extern void		ChipDraw(CPixmap* pPixmap, POINT mouse);
extern void		ChipDrawAt(CPixmap* pPixmap, RECT rect, POINT mouse);
extern int		ColorGetPart(int row);					// red, green or blue
extern void		ColorClose();
extern RECT		ColorGetRect(int x, int y, int dx, int dy);	// a place in this box
extern void		ColorKeep(DWORD paint);					// it goes to those that he has chosen before
#define MAXNEXT			128			// items of a menu, for NextGetPaint
#define NEXTSLIME		64			// NextGetPaint for the item + this: its slime, for what also has its own color

extern BOOL		PaintHasBlock(BOOL bBig, int icon);		// can it have another color?
extern BOOL		PaintHasObject(const MoveObject* pObject);

extern RECT		ColorGetPipette();						// its button in the box with the colors

// buildpencil.cpp

extern DWORD	PencilGetPaint();
extern DWORD	PencilGetLast();						// if that is the original color: the one before
extern void		PencilSetPaint(DWORD paint);
extern int		PencilGetRange();
extern void		PencilSetRange(int range);
extern int		PencilStepRange(int range, int way);
extern BOOL		PencilIsOpen();							// are the colors shown?
extern RECT		PencilGetRow();							// the range
extern COLORREF	PencilGetColor();						// of its frames
extern void		PencilLeave();

#endif
