// WinFont.h
//
// Not in the original: makes a soundfont for BASS from the instruments of Windows.

#pragma once

BYTE* MakeWindowsFont(DWORD &size);	// free() after use; NULL if it isn't possible
