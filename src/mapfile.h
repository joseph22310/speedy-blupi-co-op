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

#endif
