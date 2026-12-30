// MapFile.h

#ifndef MAPFILE_H
#define MAPFILE_H

// Not in the original: a picture of a whole level, see mapfile.cpp. CDecor::MapBegin, MapStep and MapEnd make it.

enum
{
	MAP_GOES,		// call MapStep again
	MAP_DONE,
	MAP_BAD			// the file can't be written
};

extern BOOL	g_bMap;				// a map is being drawn: no counters, and all at the same moment

int		MapGetPercent();		// how much of it is there

// Those of the editor, see buildpicture.cpp

extern BOOL	g_bMapEdit;			// the level is open in the editor: nobody plays there, so Blupi is at his start
extern int	g_mapBack;			// instead of the background, only this color. -1: the background

enum { PICTURE_ALL, PICTURE_ALLCLEAR, PICTURE_AREA, PICTURE_AREACLEAR, PICTURE_FOLDER };

BOOL	PictureGoes();
BOOL	PictureNeedsArea(int what);
void	PictureGetText(char* pText, int size);

#endif
