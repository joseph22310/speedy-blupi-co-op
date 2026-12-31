// videosound.h
//
#ifndef VIDEOSOUND_H
#define VIDEOSOUND_H

#include "dsound.h"

// Not in the original: while a video is made, nothing is heard. The game plays its sounds as usual, but the buffers of
// DirectSound are replaced by these: they are mixed here, exactly as long as each picture of the video is seen. See
// CSound::VideoBegin.

extern LPDIRECTSOUND	MixCreate();
extern void				MixAdd(float* pSample, int nb);		// so many samples for each ear, VIDEO_SOUND per second
extern void				MixReset();							// nothing is heard any more
extern void				MixLimit(float* pSample, int nb, short* pResult);

#endif
