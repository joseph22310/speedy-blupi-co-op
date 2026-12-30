// buildview.h
//
#ifndef BUILDVIEW_H
#define BUILDVIEW_H

// Not in the original: small helps of the editor that the player can switch on in the options.
//
// - The corner map (buildview.cpp): the whole level at the upper right. A click on it goes there.
// - The status line (buildview.cpp): where the mouse is, what is there, and a slider for the zoom.
// - The path of the last test (buildtrace.cpp): where Blupi was, and where he has died.
//
// - The layers (buildlayer.cpp): what the player has hidden or locked.
//
// And the list of what lies on top of each other (buildpile.cpp): it comes after the pipette if there is more than one item.

extern BOOL		CornerIsOn();
extern int		CornerGetBottom();			// the window with a list begins below it
extern BOOL		StatusIsOn();
extern BOOL		TraceIsOn();
extern BOOL		ViewHasMouse(POINT pos);	// one of these two has the mouse. pos: in the picture
extern void		ViewReset();

extern BOOL		TraceIsThere(DWORD level);
extern void		TraceBegin(DWORD level);	// a test begins

enum { LAYER_OBJECTS, LAYER_BLOCKS, LAYER_BACK, NBLAYER };

extern BOOL		LayerIsHidden(int layer);
extern BOOL		LayerIsClosed(int layer);	// hidden or locked
extern BOOL		LayersAreUsed();
extern void		LayersOpen(int level);		// the editor begins, see CDecor::UndoOpen
extern void		LayersTour(int what);		// TOUR_...
extern void		LayersGetText(char* pText, int size);

extern void		PileClose();
extern BOOL		PileIsOpen();
extern BOOL		PileHasMouse(POINT pos);

#endif
