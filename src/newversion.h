// newversion.h
//
#ifndef NEWVERSION_H
#define NEWVERSION_H

#include <windows.h>

// Not in the original: is there a newer version of this program? It is on the page of its releases on GitHub.

// The second number is read like behind a decimal point: 1.2, 1.21, 1.3. After 1.9 comes 2.0, and not 1.10.

#define VERSION			"1.61"		// of this program. It must be the same as the name of its release, without the "v"

extern void			NewVersionCheck();			// asks GitHub in the background, until there has been an answer
extern const char*	NewVersionGet();			// the newer version, for example "1.2", or NULL
extern void			NewVersionOpen(HWND hWnd);	// shows the newest version in the browser

extern void			DiscordOpen(HWND hWnd);		// shows the invitation to the players' Discord server in the browser

#endif
