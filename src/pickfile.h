#ifndef PICKFILE_H
#define PICKFILE_H

#include <windows.h>

// Not in the original, see pickfile.cpp.

typedef void (*PICKUSE)(const WCHAR* pPath, BOOL bFolder);

enum
{
	PICK_LEVELS,		// and zip files
	PICK_FOLDERS,
	PICK_MUSIC			// only one MIDI file
};

BOOL	PickFiles(HWND hWnd, int kind, const WCHAR* pTitle, PICKUSE use);

#endif
