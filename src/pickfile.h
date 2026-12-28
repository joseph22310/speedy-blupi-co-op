#ifndef PICKFILE_H
#define PICKFILE_H

#include <windows.h>

// Not in the original, see pickfile.cpp.

typedef void (*PICKUSE)(const WCHAR* pPath, BOOL bFolder);

BOOL	PickFiles(HWND hWnd, BOOL bFolder, const WCHAR* pTitle, PICKUSE use);

#endif
