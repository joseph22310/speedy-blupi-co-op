// misc.h
//
#ifndef MISC_H
#define MISC_H

#include <WTypes.h>

#pragma once

extern void InitHInstance(HINSTANCE hInstance);
extern void OutputDebug(const char *pMessage);
extern void LoadString(unsigned nID, char *pBuffer, int lgBuffer);
extern void ChangeSprite(int sprite);

extern POINT ConvLongToPos(LPARAM lParam);

// Not in the original: how far away something is, squared. In a large level, that is too much for an int.
extern LONGLONG GetFar(int dx, int dy);

// Not in the original: the time in milliseconds, for what fades away and doesn't belong to the steps of the level. While a
// video is made, it stands still, and only goes on with the pictures of the video (see evvideo.cpp).
extern double GameClock();
extern void GameClockHold(double add);
extern void GameClockFree();

extern void InitRandom();
extern int  Random(int min, int max);

// Not in the original: the same numbers as rand of the C library, but a recording must know where it is (see solo.h).
extern int  Chance();
extern DWORD ChanceGet();
extern void ChanceSet(DWORD chance);

extern void GetCurrentDir(char *pName, int lg);
extern void AddCDPath(char *pFilename);
extern void AddUserPath(char *pFilename);

extern void TraceErrorDS(HRESULT hErr, const char *sFile, int nLine);

#endif