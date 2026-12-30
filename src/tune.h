// Tune.h
//

#ifndef TUNE_H
#define TUNE_H

#include <windows.h>

// Not in the original: a level of the editor can have its own music, a MIDI file of the player. It is a part of the level: at
// the end of its file, in the message to the others, and in recordings and saved games. An older version doesn't look for it,
// and plays the music that was chosen before (DescFile::music).
//
// While the game runs, each of them has a number, which can be used like the numbers of the usual ones (CSound::PlayMusic).

#define TUNE_FIRST		1000			// the usual ones have smaller numbers
#define MAXTUNE			1000000			// bytes of a MIDI file
#define MAXTUNENAME		64

enum
{
	TUNE_OK,
	TUNE_BAD,			// no MIDI file, or no note in it
	TUNE_LARGE,
	TUNE_NOFILE
};

extern BOOL			TuneIs(int tune);					// is it still there?
extern const BYTE*	TuneGet(int tune, int* pSize);		// as a MIDI file
extern const char*	TuneGetName(int tune);				// that of its file, without ".mid"
extern int			TuneReadFile(const WCHAR* pPath, int* pResult);	// its number, or 0
extern BOOL			TuneIsFile(const WCHAR* pPath);		// only by its name

// The part of a level. All of these return 0 if there is none.

extern int			TuneGetSize(int tune);				// bytes
extern void			TuneWrite(void* pPart, int tune);
extern int			TuneCheck(const void* pPart, int size);	// how many of these bytes are such a part?
extern int			TuneRead(const void* pPart, int size);	// the number

#endif
