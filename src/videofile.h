// videofile.h
//
#ifndef VIDEOFILE_H
#define VIDEOFILE_H

#include <windows.h>

// Not in the original: writes a video (MP4 with H.264 and AAC), picture by picture. Windows itself has everything that is
// needed for that. It is only looked for when somebody wants a video: some editions of Windows don't have it.

#define VIDEO_SOUND		44100		// samples per second, always two of 16 bits

enum
{
	VIDEO_OK,
	VIDEO_NOTHERE,					// this Windows can't do it
	VIDEO_FAILED,
	VIDEO_FULL,						// no more space on the disk
	VIDEO_WRONG						// the finished file isn't what it should be
};

typedef struct
{
	POINT			dim;			// both even
	int				rate;			// pictures per second
	int				bits;			// per second, for the pictures
	BOOL			bSound;
	BOOL			bCard;			// the encoder of the graphics card, if it has one that works
}
VideoFormat;

// Something that is seen in the picture of the video. It gets the size of rect there. Each of its pixels has the color
// 0xRRGGBB. With bLayer, the highest byte tells how much is seen through it (255: everything), like in the layer of the
// counters.

#define MAXVIDEOLAYER	20

typedef struct
{
	const DWORD*	pPixel;
	int				line;			// so many pixels from a row to the next one
	POINT			dim;
	RECT			rect;
	BOOL			bLayer;
}
VideoLayer;

extern BOOL			VideoReduce(const VideoLayer* pLayer, int nb, POINT dimVideo, DWORD* pPixel, POINT dim);	// what it looks like
extern BOOL			VideoIsPossible();
extern int			VideoOpen(const WCHAR* pPath, const VideoFormat* pFormat);	// these return one of the numbers above
extern int			VideoAddPicture(const VideoLayer* pLayer, int nb);			// one above the other
extern int			VideoAddSound(const short* pSample, int nb);				// so many for each ear
extern int			VideoClose();												// the file is complete then
extern void			VideoCancel();												// removes it, at any time
extern int			VideoGetBits(POINT dim, int rate, int quality);				// quality: 0..2
extern BOOL			VideoUsesCard();											// until VideoCancel
extern double		VideoGetExpected(int nb);									// so many bytes for this many pictures, judged by the ones so far. 0: not known yet

// Reads the file again. Call it until pDone is 1 or the result isn't VIDEO_OK. It is ready to be used then.

extern int			VideoCheck(double* pDone);

#endif
