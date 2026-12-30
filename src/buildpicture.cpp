// BuildPicture.cpp
//

#include <windows.h>
#include <io.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "build.h"
#include "buildview.h"
#include "buildtour.h"
#include "decor.h"
#include "event.h"
#include "mapfile.h"
#include "misc.h"
#include "pixmap.h"
#include "resource.h"
#include "text.h"
#include "view.h"

// Not in the original: pictures (PNG) of the level that is open in the editor, or only of the area that is selected, with or
// without its background. They go to the same folder as those of the page with the maps, see evmaps.cpp.
//
// The level is as it was at the click. The picture is drawn between those of the game, so the player can go on building. A small
// text at the lower left shows how far it is; a click on it stops it.

#define PICTURETIME		25			// ms for each picture of the game

static BOOL		g_bGoes = FALSE;

BOOL PictureGoes()
{
	return g_bGoes;
}

BOOL PictureNeedsArea(int what)
{
	return what == PICTURE_AREA || what == PICTURE_AREACLEAR;
}

void PictureGetText(char* pText, int size)
{
	char	format[100];

	LoadString(TX_PICGOES, format, sizeof(format));
	_snprintf(pText, size-1, format, MapGetPercent());
	pText[size-1] = 0;
}

// The one of the whole level is replaced by a new one, those of an area get another number.

BOOL CEvent::PictureGetFile(BOOL bArea, BOOL bClear, WCHAR* pPath)
{
	WCHAR	folder[3*MAX_PATH];
	char	name[300], more[100], format[100];
	int		i;

	for ( i=1 ; i<10000 ; i++ )
	{
		sprintf(name, "%.3d", GetWorld());
		if ( m_pDecor->GetMissionTitle()[0] != 0 )  sprintf(name+strlen(name), " %.99s", m_pDecor->GetMissionTitle());
		if ( bArea )
		{
			LoadString(TX_PICNAMEAREA, format, sizeof(format));
			sprintf(more, format, i);
			strcat(name, more);
		}
		if ( bClear )
		{
			LoadString(TX_PICNAMECLEAR, more, sizeof(more));
			strcat(name, more);
		}
		MapsGetFolder(folder);
		MapsAddFile(folder, name);
		wcscpy(pPath, folder);
		if ( !bArea || _waccess(pPath, 0) != 0 )  return TRUE;
	}
	return FALSE;
}

void CEvent::PictureDo(int what)
{
	WCHAR	path[3*MAX_PATH];
	BOOL	bArea = PictureNeedsArea(what), bClear = (what == PICTURE_ALLCLEAR || what == PICTURE_AREACLEAR);

	if ( what == PICTURE_FOLDER )
	{
		MapsOpenFolder();
		return;
	}
	if ( bArea && !g_build.bArea )
	{
		ShowNote(TX_PICNOAREA);
		return;
	}
	if ( g_bGoes )  PictureStop();
	g_bGoes = PictureGetFile(bArea, bClear, path) && m_pDecor->PictureBegin(path, bArea ? &g_build.area : NULL, bClear);
	if ( g_bGoes )
	{
		ShowNote(0);		// the text at the lower left says how far it is
		return;
	}
	m_pDecor->MapEnd();
	ShowNote(TX_PICBAD);
}

void CEvent::PictureStop()
{
	if ( !g_bGoes )  return;
	g_bGoes = FALSE;
	m_pDecor->MapEnd();
	ShowNote(TX_PICSTOPPED);
}

// Before each picture of the game. During a test, it waits.

void CEvent::PictureStep()
{
	int		result;

	if ( !g_bGoes || m_phase == WM_PHASE_PLAYTEST || TourIsOn() )  return;		// then it waits
	if ( m_phase != WM_PHASE_BUILD || !m_pDecor->PictureIsHere() )
	{
		PictureStop();
		return;
	}
	result = m_pDecor->MapStep(PICTURETIME);
	if ( result == MAP_GOES )  return;
	g_bGoes = FALSE;
	if ( result == MAP_BAD )  m_pDecor->MapEnd();
	ShowNote((result == MAP_DONE) ? TX_PICSAVED : TX_PICBAD);
}
