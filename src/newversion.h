// newversion.h
//
#ifndef NEWVERSION_H
#define NEWVERSION_H

#include <windows.h>

// Not in the original: is there a newer version of this program? It is on the page of its releases on GitHub.

#define VERSION			"1.1"		// of this program. It must be the same as the name of its release, without the "v"

extern void			NewVersionCheck();			// asks GitHub in the background, until there has been an answer
extern const char*	NewVersionGet();			// the newer version, for example "1.2", or NULL
extern void			NewVersionOpen(HWND hWnd);	// shows the newest version in the browser

#endif
