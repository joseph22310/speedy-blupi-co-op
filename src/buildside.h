// buildside.h
//
#ifndef BUILDSIDE_H
#define BUILDSIDE_H

#include "build.h"

// Not in the original: the window with a list at the right side of the editor (buildside.cpp). It stays open while the player goes
// on building. What it shows is in other files: the older versions of the level (buildsave.cpp), what the level check has found
// (buildcheck.cpp), the items of the level (buildcount.cpp), the layers (buildlayer.cpp)
// and the other levels, for the doors of a hub (buildhub.cpp).

enum { SIDE_NONE, SIDE_VERSIONS, SIDE_CHECK, SIDE_COUNT, SIDE_LAYERS, SIDE_HUB };

// What can be pressed in it

enum { HIT_NONE, HIT_WINDOW, HIT_CLOSE, HIT_BAR, HIT_ROW, HIT_BACK, HIT_NEXT, HIT_SWAP, HIT_AGAIN, HIT_SHOW, HIT_LOCK, HIT_DOOR };

struct SideHit
{
	int			what;			// HIT_...
	int			value;			// the row...
	RECT		rect;
	int			tip;			// a text, or 0
};

extern int		SideGet();							// which one is open
extern void		SideOpen(int list);					// or SIDE_NONE
extern void		SideRefresh();						// something is new in it
extern BOOL		SideHasMouse(POINT pos);			// pos: in the picture
extern BOOL		SideIsOver(int what, int value);	// the mouse is on this one
extern void		SideAddHit(int what, int value, RECT rect, int tip = 0);
extern void		SideDrawRow(CPixmap* pPixmap, int row, RECT rect, BOOL bNow);
extern void		SideDrawButton(CPixmap* pPixmap, int what, int value, RECT rect, BOOL bOn = FALSE);
extern int		SideDrawLines(CPixmap* pPixmap, RECT rect, const char* pText, int font, int max);	// returns how many there are
extern void		SideDrawFit(CPixmap* pPixmap, POINT pos, char* pText, int width, int font);
extern RECT		SideGetRect();
extern int		SideGetOver(int what);				// the value of this one if the mouse is on it, or -1
extern int		SideGetFirst();						// this row is at the top
extern void		SideSetFirst(int first);
extern void		SideTour(int what);					// TOUR_...
extern BOOL		SideGetSpot(int spot, int value, POINT* pPos);	// for the tutorial

extern double	GetFitCell(POINT dim, int width, int height, int most);	// evbuild.cpp, like the next one
extern POINT	BuildMapGetDim(double cell);

// For each of them: how many rows there are, how high each one is, and what is above and below the rows.

struct SideLook
{
	int			name;			// a text
	int			nbRow;
	int			dyRow;
	int			dyHead;
	int			dyFoot;
	int			empty;			// the text if there is no row
};

#define SIDEDX		216
#define SIDEEDGE	8
#define COLORROW	RGB(56, 51, 42)
#define COLOROVER	RGB(96, 86, 66)
#define COLORROWNOW	RGB(78, 70, 54)

#define THUMBMAP	0			// the small pictures, see CPixmap::ThumbBegin: the map, then those of the pieces
#define THUMBSIDE	9
#define THUMBCORNER	10

extern void		VersionsPlace(SideLook* pLook, DWORD number);		// buildsave.cpp
extern void		VersionsDraw(CPixmap* pPixmap, CDecor* pDecor, RECT head, RECT foot);
extern void		VersionsDrawRow(CPixmap* pPixmap, int row, RECT rect);
extern const LevelVersion*	VersionsGet(int row);

#endif
