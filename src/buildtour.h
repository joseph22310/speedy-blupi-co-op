// BuildTour.h
//

#ifndef BUILDTOUR_H
#define BUILDTOUR_H

#include <windows.h>

// Not in the original: the tutorial of the editor. A second pointer shows on a practice level how everything works, see
// buildtour.cpp. While it is there, the level of the player and all that he has chosen in the editor are kept, and then they
// come back. Each file of the editor does this for what it has:

enum
{
	TOUR_KEEP,		// it is put away
	TOUR_CLEAN,		// everything is like for somebody who has never used the editor. Each step begins with it
	TOUR_BACK		// it is there again
};

#define NBMENUDECOR		12		// WM_DECOR1...

extern BOOL		TourIsOn();
extern void		TourAgain();						// this step begins again
extern BOOL		TourHasCtrl();						// does the second pointer hold it?
extern BOOL		TourHasShift();
extern int		TourGetRoom(int bottom, BOOL bHud);	// what is said is at the lower edge: the boxes and menus end above it


extern void		PaintTour(int what);				// buildpaint.cpp
extern void		PencilTour(int what);				// buildpencil.cpp
extern void		CustomTour(int what);				// buildcustom.cpp
extern void		PieceTour(int what);				// decbuild.cpp: a piece isn't a file then

// Where the second pointer can go. Returns FALSE if it isn't there now. The place is in the layer of the counters.

enum { SPOT_CHIP, SPOT_PLUS, SPOT_MINUS, SPOT_SWATCH, SPOT_PENCILTURN, SPOT_PENCILMODE, SPOT_PENCILPLUS, SPOT_PIECE, SPOT_MAP, SPOT_JUMP, SPOT_LOOK, SPOT_TOOL, SPOT_SIDE, SPOT_TALK, SPOT_CORNER, SPOT_ZOOM };

extern BOOL		BoxGetSpot(int spot, int value, POINT* pPos);		// buildcustom.cpp
extern RECT		ColorGetSwatch(int i);								// buildpaint.cpp
extern BOOL		PencilGetSpot(int spot, int value, RECT* pRect);	// buildpencil.cpp
extern BOOL		LooksGetSpot(int spot, int value, POINT* pPos);		// buildlook.cpp
extern BOOL		ToolsGetSpot(int spot, int value, POINT* pPos);		// buildtool.cpp
extern BOOL		PanelGetSpot(int spot, POINT value, POINT* pPos);	// evbuild.cpp
extern BOOL		ViewGetSpot(int spot, POINT value, POINT* pPos);	// buildview.cpp

#endif
