// EvVideo.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "levels.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "step.h"
#include "text.h"
#include "videofile.h"
#include "surface.h"
#include "view.h"
#include "watch.h"

// Not in the original: makes a video of a recorded game (WM_PHASE_VIDEO, see record.h and videofile.h).
//
// The recording is played again, as on the screen, but not in real time: for each picture of the video, the game goes on for
// exactly the time that this picture is seen. Then the picture is drawn with the view of the video, and what is heard in this
// time is mixed (CSound::VideoMix). So nothing is missing in it, however slow the computer is, and it can be faster than the
// game itself. Meanwhile the page shows how far it is.
//
// While something of the level is drawn, m_phase is WM_PHASE_PLAY, and the pictures in memory and the view are those of the
// video: see VideoEnter and VideoLeave. For all others, it is this page.

void FitText(char* pText, int width);													// evcoop.cpp
void FileAddName(WCHAR* pPath, const char* pName);										// evmaps.cpp
void GameGoOn(int time);																// blupi.cpp

/////////////////////////////////////////////////////////////////////////////
// The choices

enum { ROW_PART, ROW_SIZE, ROW_RATE, ROW_QUALITY, ROW_ZOOM, ROW_PLAYER, ROW_NAMES, ROW_SOUND, NBROW };

#define NBSIZE			4
#define NBQUALITY		3
#define NBZOOM			10

static const POINT	table_size[NBSIZE] = { { 1280, 720 }, { 1920, 1080 }, { 2560, 1440 }, { 3840, 2160 } };
static const int	table_rate[2] = { 30, 60 };

// So many pixels of the level are seen from the top to the bottom. The original view has LYIMAGE of them.

static const int	table_height[NBZOOM] = { 2160, 1440, 1080, 864, 720, 540, 480, 432, 360, 270 };

static const struct
{
	int		setting;	// 0: it is not kept
	int		usual;
	int		text;
	int		tip;
}
table_row[NBROW] =
{
	{ 0,				0,	TX_VIDEOPART,		TX_VIDEOPARTTIP },
	{ SET_VIDEOSIZE,	1,	TX_VIDEOSIZE,		TX_VIDEOSIZETIP },
	{ SET_VIDEORATE,	1,	TX_VIDEORATE,		TX_VIDEORATETIP },
	{ SET_VIDEOQUALITY,	1,	TX_VIDEOQUALITY,	TX_VIDEOQUALITYTIP },
	{ SET_VIDEOZOOM,	5,	TX_VIDEOZOOM,		TX_VIDEOZOOMTIP },
	{ 0,				0,	TX_VIDEOPLAYER,		TX_VIDEOPLAYERTIP },
	{ SET_VIDEONAMES,	1,	TX_VIDEONAMES,		TX_VIDEONAMESTIP },
	{ SET_VIDEOSOUND,	2,	TX_VIDEOSOUND,		TX_VIDEOSOUNDTIP },
};

static int		g_begin, g_end;		// the part of the recording, in steps
static int		g_from;				// where it was when the player has pressed the button of the bar, or -1: he comes from the list
static BOOL		g_bFromStop;		// it was stopped there
static int		g_player;			// whom the camera follows, or -1: whom this player has seen himself
static BOOL		g_bSolo;

static int GetTotal()
{
	return RecGetBegin(RecordGetNbPart());
}

static int GetChoiceNb()
{
	return 1 + ((RecordGetNbPart() > 1) ? RecordGetNbPart() : 0) + ((g_from > 0 && g_from < GetTotal()) ? 2 : 0);
}

// All of it, one of its levels, or up to the place where he has stopped it, and from there.

static void GetChoice(int choice, int* pBegin, int* pEnd)
{
	int		nb = (RecordGetNbPart() > 1) ? RecordGetNbPart() : 0;

	*pBegin = 0;
	*pEnd = GetTotal();
	if (choice > 0 && choice <= nb)
	{
		*pBegin = RecGetBegin(choice - 1);
		*pEnd = RecGetBegin(choice);
	}
	if (choice == nb + 1) *pBegin = g_from;
	if (choice == nb + 2) *pEnd = g_from;
}

static int FindChoice()
{
	int		i, begin, end;

	for (i = 0; i < GetChoiceNb(); i++)
	{
		GetChoice(i, &begin, &end);
		if (begin == g_begin && end == g_end) return i;
	}
	return i;		// one of his own
}

// The players of the recording: at first the one who has made it.

static int GetPlayer(int nb)
{
	const RecordHead*	pHead = RecordGetOpen();
	int		i;

	if (nb == 0) return -1;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (pHead->bPresent[i] && i != pHead->self && --nb == 0) return i;
	}
	return MAXCOOP;
}

static int RowNb(int row)
{
	int		nb;

	switch (row)
	{
	case ROW_PART:		return GetChoiceNb();
	case ROW_SIZE:		return NBSIZE;
	case ROW_QUALITY:	return NBQUALITY;
	case ROW_ZOOM:		return NBZOOM;
	case ROW_SOUND:		return 3;
	case ROW_PLAYER:
		for (nb = 1; GetPlayer(nb) != MAXCOOP; nb++);
		return nb;
	}
	return 2;
}

static int RowGet(int row)
{
	int		i;

	if (row == ROW_PART) return FindChoice();
	if (row == ROW_PLAYER)
	{
		for (i = 0; i < RowNb(row) - 1 && GetPlayer(i) != g_player; i++);
		return i;
	}
	i = GetSetting(table_row[row].setting);
	return (i < 0 || i >= RowNb(row)) ? table_row[row].usual : i;
}

static BOOL RowIsHere(int row)
{
	return !g_bSolo || (row != ROW_PLAYER && row != ROW_NAMES);
}

static void RowSet(int row, int value)
{
	if (row == ROW_PART) GetChoice(value, &g_begin, &g_end);
	else if (row == ROW_PLAYER) g_player = GetPlayer(value);
	else SetSetting(table_row[row].setting, value);
}

static void GetTime(int steps, BOOL bPart, char* pText)
{
	int		time = steps / 20;

	if (time >= 3600) sprintf(pText, "%d:%02d:%02d", time / 3600, time / 60 % 60, time % 60);
	else sprintf(pText, "%d:%02d", time / 60, time % 60);
	if (bPart) sprintf(pText + strlen(pText), ".%d", steps % 20 / 2);
}

static void GetPartText(int part, char* pText)
{
	const RecordPart*	pPart = RecordGetPart(part);

	GetLevelText(pPart->mission, pPart->kind, pPart->title, pText);
}

static void RowText(int row, char* pText)
{
	static const int	quality[NBQUALITY] = { TX_VIDEOSMALL, TX_VIDEOGOOD, TX_VIDEOBEST };
	static const int	sound[3] = { TX_VIDEONOSOUND, TX_VIDEOONLYSOUND, TX_VIDEOMUSIC };
	const RecordHead*	pHead = RecordGetOpen();
	int		value = RowGet(row), nb = (RecordGetNbPart() > 1) ? RecordGetNbPart() : 0;
	char	text[100];

	switch (row)
	{
	case ROW_PART:
		if (value == 0 || value > nb) LoadString((value == 0) ? TX_VIDEOALL : (value == nb + 1 && value < RowNb(row)) ? TX_VIDEOFROM : (value < RowNb(row)) ? TX_VIDEOUPTO : TX_VIDEOOWN, pText, 100);
		else
		{
			sprintf(text, "%d/%d: ", value, nb);
			GetPartText(value - 1, pText);
			memmove(pText + strlen(text), pText, strlen(pText) + 1);
			memcpy(pText, text, strlen(text));
		}
		break;
	case ROW_SIZE:
		sprintf(pText, "%d x %d", table_size[value].x, table_size[value].y);
		break;
	case ROW_RATE:
		sprintf(pText, "%d", table_rate[value]);
		break;
	case ROW_QUALITY:
		LoadString(quality[value], pText, 100);
		break;
	case ROW_ZOOM:
		sprintf(pText, "%d%%", (LYIMAGE * 100 + table_height[value] / 2) / table_height[value]);
		if (table_height[value] != LYIMAGE) break;
		LoadString(TX_VIDEOUSUAL, text, 100);
		strcat(pText, text);
		break;
	case ROW_PLAYER:
		strcpy(pText, pHead->name[(g_player == -1) ? pHead->self : g_player]);
		break;
	case ROW_NAMES:
		LoadString((value == 0) ? TX_VIDEOHIDE : TX_VIDEOSHOW, pText, 100);
		break;
	case ROW_SOUND:
		LoadString(sound[value], pText, 100);
		break;
	}
}

// The zooms with which each pixel of the level has the same size in the video.

static void GetSharpText(char* pText)
{
	char	res[100], list[100];
	int		i, y = table_size[RowGet(ROW_SIZE)].y;

	list[0] = 0;
	for (i = 0; i < NBZOOM; i++)
	{
		if (y % table_height[i] != 0) continue;
		if (list[0] != 0) strcat(list, ", ");
		sprintf(list + strlen(list), "%d%%", (LYIMAGE * 100 + table_height[i] / 2) / table_height[i]);
	}
	LoadString(TX_VIDEOSHARP, res, 100);
	sprintf(pText, res, list);
}

// It never needs more. Most recordings need less, and some only a tenth: that depends on how much moves.

static double GetMegaBytes()
{
	double	bits = VideoGetBits(table_size[RowGet(ROW_SIZE)], table_rate[RowGet(ROW_RATE)], RowGet(ROW_QUALITY));

	if (RowGet(ROW_SOUND) != 0) bits += 192000;
	return bits / 8 * (g_end - g_begin) / 20 / 1000000;
}

static void GetSizeText(double mega, char* pText)
{
	if (mega >= 1000) sprintf(pText, "%.1f GB", mega / 1000);
	else sprintf(pText, (mega < 10) ? "%.1f MB" : "%.0f MB", mega);
}

/////////////////////////////////////////////////////////////////////////////
// The picture

#define LOOKX			356			// the small one on the page
#define LOOKY			72
#define LOOKDX			236
#define LOOKDY			133

enum { RUN_NONE, RUN_GOES, RUN_CHECK, RUN_DONE };

static struct
{
	int		state;
	int		error;				// VIDEO_OK, or why there is none
	POINT	dim;
	int		rate;
	int		sound;				// see ROW_SOUND
	int		nb;					// so many pictures are finished
	int		most;
	double	done;				// 0..1
	DWORD	start, last;		// GetTickCount
	WCHAR	path[2 * MAX_PATH];
	double	size;				// MB, of the finished file
	double	loud;				// 1, and less and less at the end
	double	expected;			// MB, judged by what is finished. 0: not known yet
	BOOL	bAgain;				// the graphics card couldn't do it
}
g_run;

static BOOL		g_bNoCard = FALSE;		// it couldn't: not until the program ends

static BOOL		g_bInside = FALSE;		// between VideoEnter and VideoLeave
static BOOL		g_bPage = FALSE;		// the page is there

// While Windows works on the video, it treats some of the messages of this window, and what belongs to the video must not go away
// then. So they have to wait: see WindowProc.

static int		g_nbBusy = 0;

struct Busy
{
	Busy()		{ g_nbBusy++; }
	~Busy()		{ g_nbBusy--; }
};
static VIEW		g_view;					// of the video
static VIEW		g_viewPage;
static POINT	g_viewPageDim;
static DWORD	g_look[LOOKDX * LOOKDY];
static BOOL		g_bLook;
static int		g_lookStep;				// what it shows

// Are the names and everything that the players say left out?

BOOL VideoHidesNames()
{
	return g_bInside && !g_bSolo && RowGet(ROW_NAMES) == 0;
}

// From here to VideoLeave, it is as if the recording was played on a screen with the size of the video.

BOOL CEvent::RecVideoEnter()
{
	if (g_bInside) return TRUE;
	GetLastView(&g_viewPage);
	g_viewPageDim = g_viewDim;
	m_pPixmap->VideoSwap(TRUE);
	m_phase = WM_PHASE_PLAY;
	g_bInside = TRUE;
	return RecVideoAdapt();
}

void CEvent::RecVideoLeave()
{
	if (!g_bInside) return;
	g_bInside = FALSE;
	m_pPixmap->VideoSwap(FALSE);
	SetView(&g_viewPage);
	g_viewDim = g_viewPageDim;
	if (!RecIsShown()) // it couldn't be played: he is back in the list
	{
		g_bPage = FALSE;
		return;
	}
	m_phase = WM_PHASE_VIDEO;
	if (m_index != SearchPhase(WM_PHASE_VIDEO)) RecVideoPage(); // another level has begun
	DisableMouse(FALSE);
}

// Each level can have another view: some of them don't scroll.

BOOL CEvent::RecVideoAdapt()
{
	POINT	size = (g_run.state == RUN_GOES) ? g_run.dim : table_size[RowGet(ROW_SIZE)];

	GetVideoView(size, m_pDecor->GetDim(), table_height[RowGet(ROW_ZOOM)], &g_view);
	if (!m_pPixmap->VideoHas(g_view.dim, g_view.dimHud) && !m_pPixmap->SetDim(g_view.dim, g_view.dimHud)) return FALSE;
	SetView(&g_view);
	g_viewDim = g_view.dim;
	return TRUE;
}

// Like SetDecor and DrawButtons, but only what belongs to the level.

void CEvent::RecVideoPicture()
{
	m_pPixmap->HudClear();
	m_pDecor->Build(RECT(0, 0, g_viewDim.x, g_viewDim.y));
	if (TalkIsPossible() && !VideoHidesNames())
	{
		m_pPixmap->HudBegin();
		TalkDraw();
		m_pPixmap->HudEnd();
	}
	g_bStepPicture = FALSE;
}

// The level, the Blupis in it that have another size (see fine.h), and the counters above all that.

static int GetLayers(CPixmap* pPixmap, VideoLayer* pLayer)
{
	FineLayer	fine[NBFINE];
	POINT		dim = (g_run.state == RUN_GOES) ? g_run.dim : table_size[RowGet(ROW_SIZE)];
	int			i, k, nb = 0, nbFine;

	for (i = 0; i < 2; i++)
	{
		if (!pPixmap->VideoGet(i == 1, &pLayer[nb].pPixel, &pLayer[nb].dim)) continue;
		pLayer[nb].line = pLayer[nb].dim.x;
		pLayer[nb].rect = (i == 1) ? g_view.rectHud : g_view.rect;
		pLayer[nb].bLayer = (i == 1);
		nb++;
		if (i == 1) continue;
		nbFine = pPixmap->VideoFine(g_view.rect, dim, fine);
		for (k = 0; k < nbFine; k++)
		{
			pLayer[nb].pPixel = fine[k].pSurface->ReadRow(0);
			pLayer[nb].line = fine[k].pSurface->GetDx();
			pLayer[nb].dim = fine[k].dim;
			pLayer[nb].rect = fine[k].rect;
			pLayer[nb].bLayer = TRUE;
			nb++;
		}
	}
	return nb;
}

void CEvent::RecVideoTakeLook()
{
	VideoLayer	layer[MAXVIDEOLAYER];
	int			nb = GetLayers(m_pPixmap, layer);
	POINT		dim = { LOOKDX, LOOKDY };

	g_bLook = VideoReduce(layer, nb, (g_run.state == RUN_GOES) ? g_run.dim : table_size[RowGet(ROW_SIZE)], g_look, dim);
}

// Shows this moment on the page, with the present choices.

void CEvent::RecVideoLook(int step)
{
	g_lookStep = min(max(step, 0), max(GetTotal() - 1, 0));
	if (!RecVideoEnter())
	{
		RecVideoLeave();
		g_run.error = VIDEO_FAILED;
		return;
	}
	m_pSound->SetQuiet(TRUE);	// no music
	WatchChoose(g_player);
	RecSeek(g_lookStep);
	if (RecIsShown() && RecVideoAdapt())
	{
		m_pDecor->WatchJump();
		RecVideoPicture();
		RecVideoTakeLook();
	}
	m_pSound->SetQuiet(FALSE);
	RecVideoLeave();
}

/////////////////////////////////////////////////////////////////////////////
// Making it

BOOL CEvent::RecVideoIsBusy()
{
	return g_nbBusy > 0;
}

BOOL CEvent::RecVideoIsRunning()
{
	return g_run.state == RUN_GOES || g_run.state == RUN_CHECK;
}

static void GetVideoFolder(WCHAR* pPath)
{
	wcscpy(pPath, GetUserFolder());
	CreateDirectoryW(pPath, NULL);
	wcscat(pPath, L"\\Videos");
	CreateDirectoryW(pPath, NULL);
}

// "Level 21, 2026-12-30 22.14.mp4". A file that is already there stays.

static void GetVideoPath(WCHAR* pPath)
{
	const RecordHead*	pHead = RecordGetOpen();
	int		first = RecGetPartAt(g_begin), last = RecGetPartAt(g_end - 1), i, lg;
	char	name[200], text[100];

	if (first == last) GetPartText(first, text);
	else LoadString((pHead->kind == RECORD_BATTLE) ? TX_MODEBATTLE : (pHead->kind == RECORD_SOLO) ? TX_RECALONE : TX_MODECOOP, text, 100);
	for (i = 0; text[i] != 0; i++)
	{
		if ((BYTE)text[i] < ' ') text[i] = ' ';
	}
	sprintf(name, "%.80s, %.4d-%.2d-%.2d %.2d.%.2d", text, pHead->year, pHead->month, pHead->day, pHead->hour, pHead->minute);
	GetVideoFolder(pPath);
	wcscat(pPath, L"\\");
	FileAddName(pPath, name);
	lg = wcslen(pPath);
	wcscpy(pPath + lg, L".mp4");
	for (i = 2; GetFileAttributesW(pPath) != INVALID_FILE_ATTRIBUTES && i < 10000; i++) wsprintfW(pPath + lg, L" (%d).mp4", i);
}

static LONGLONG GetUnits(int nb)	// how far the game has gone for the picture with this number
{
	return (LONGLONG)nb * 20 * STEPONE / g_run.rate;
}

static int GetSamples(int nb)
{
	return (int)((LONGLONG)nb * VIDEO_SOUND / g_run.rate);
}

#define SPACEBEGIN		500			// MB: this is enough to begin...
#define SPACELEFT		200			// ...and so much always stays free for everything else on this disk

static double GetSpaceLeft()		// MB
{
	ULARGE_INTEGER	space;
	WCHAR			folder[2 * MAX_PATH];

	GetVideoFolder(folder);
	if (!GetDiskFreeSpaceExW(folder, &space, NULL, NULL)) return SPACEBEGIN;
	return space.QuadPart / 1000000.0;
}

void CEvent::RecVideoBegin()
{
	Busy	busy;
	VideoFormat		format;

	if (RecVideoIsRunning()) return;
	ZeroMemory(&g_run, sizeof(g_run));
	g_run.dim   = table_size[RowGet(ROW_SIZE)];
	g_run.rate  = table_rate[RowGet(ROW_RATE)];
	g_run.sound = RowGet(ROW_SOUND);
	g_run.loud  = 1;
	g_run.most  = (g_end - g_begin + 200 + 40 * RecordGetNbPart()) * g_run.rate / 20;

	if (g_end <= g_begin) g_run.error = VIDEO_FAILED;
	else if (!VideoIsPossible()) g_run.error = VIDEO_NOTHERE;
	else if (GetSpaceLeft() < min(GetMegaBytes() + SPACELEFT, SPACEBEGIN)) g_run.error = VIDEO_FULL;
	else
	{
		GetVideoPath(g_run.path);
		format.dim    = g_run.dim;
		format.rate   = g_run.rate;
		format.bits   = VideoGetBits(g_run.dim, g_run.rate, RowGet(ROW_QUALITY));
		format.bSound = (g_run.sound != 0);
		format.bCard  = !g_bNoCard && GetSetting(SET_VIDEOCARD) != 0;
		g_run.error = VideoOpen(g_run.path, &format);
	}
	if (g_run.error != VIDEO_OK)
	{
		RecVideoShow();
		return;
	}

	g_run.state = RUN_GOES;
	g_run.start = g_run.last = GetTickCount();
	SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED); // the computer doesn't fall asleep
	m_pSound->VideoBegin(g_run.sound == 2);
	GameClockHold(0);
	if (RecVideoEnter())
	{
		WatchChoose(g_player);
		RecForget(); // the level begins again, and its music too
		RecSeek(g_begin);
		if (RecIsShown())
		{
			RecHold(FALSE);
			if (!RecVideoAdapt()) g_run.error = VIDEO_FAILED;
			m_pDecor->WatchJump();
		}
	}
	else g_run.error = VIDEO_FAILED;
	RecVideoLeave();
	if (g_run.error != VIDEO_OK || !g_bPage) RecVideoEnd(TRUE);
	else RecVideoShow();
}

#define FADESTEPS		6

// The next picture. FALSE: there is none any more, or something has gone wrong (g_run.error).

BOOL CEvent::RecVideoNext()
{
	static short	sample[2 * VIDEO_SOUND / 30 + 2];
	VideoLayer		layer[MAXVIDEOLAYER];
	int				nb = GetSamples(g_run.nb + 1) - GetSamples(g_run.nb), i;

	if (g_run.nb > 0)
	{
		GameClockHold(1000.0 / g_run.rate);
		GameGoOn((int)(GetUnits(g_run.nb) - GetUnits(g_run.nb - 1)));
		if (!RecIsShown())
		{
			g_run.error = VIDEO_FAILED;
			return FALSE;
		}
	}
	if (RecGetNow() >= g_end || RecIsEnd() || g_run.nb >= g_run.most) return FALSE;
	g_run.done = max(g_run.done, (double)(RecGetNow() - g_begin) / (g_end - g_begin));
	if (!RecVideoAdapt())
	{
		g_run.error = VIDEO_FAILED;
		return FALSE;
	}
	RecVideoPicture();
	g_run.error = VideoAddPicture(layer, GetLayers(m_pPixmap, layer));
	if (g_run.error != VIDEO_OK) return FALSE;

	m_pSound->VideoMix(sample, nb);
	if (g_run.sound != 0)
	{
		for (i = 0; i < nb && g_end - RecGetNow() <= FADESTEPS; i++) // it doesn't break off at the end
		{
			g_run.loud = max(g_run.loud - 20.0 / VIDEO_SOUND / FADESTEPS, 0);
			sample[2 * i]     = (short)(sample[2 * i] * g_run.loud);
			sample[2 * i + 1] = (short)(sample[2 * i + 1] * g_run.loud);
		}
		g_run.error = VideoAddSound(sample, nb);
		if (g_run.error != VIDEO_OK) return FALSE;
	}
	g_run.nb++;
	return TRUE;
}

// The encoder of the graphics card has stopped, or its video is wrong: then the processor makes it, from the beginning.

void CEvent::RecVideoAgain()
{
	g_bNoCard = TRUE;
	RecVideoBegin();
	g_run.bAgain = TRUE;
	if (g_bPage) RecVideoShow();
}

// It is complete, or it is given up. The recording stands still again.

void CEvent::RecVideoEnd(BOOL bCancel)
{
	Busy	busy;
	BOOL	bCard = VideoUsesCard();

	if (g_run.state == RUN_NONE || g_run.state == RUN_DONE) return;
	if (g_run.state == RUN_CHECK)
	{
		if (bCancel) VideoCancel();
		g_run.state = RUN_NONE;
		if (g_bPage) RecVideoShow();
		return;
	}
	if (bCancel || g_run.error != VIDEO_OK || g_run.nb == 0) VideoCancel(), g_run.state = RUN_NONE;
	else
	{
		g_run.error = VideoClose();
		g_run.state = (g_run.error == VIDEO_OK) ? RUN_CHECK : RUN_NONE;
		g_run.done = 0;
	}
	if (RecIsShown()) RecHold(TRUE);
	m_pSound->VideoEnd();
	GameClockFree();
	SetThreadExecutionState(ES_CONTINUOUS);
	if (!g_bPage) return;
	RecForget();
	RecVideoLook(g_begin);
	if (!g_bPage) return;
	if (bCard && !bCancel && g_run.error == VIDEO_FAILED) RecVideoAgain();
	else RecVideoShow();
}

// The main loop calls it all the time, as long as there is something to do.

#define RUNTIME			30			// ms
#define RUNLOOK			150			// after so many, the page shows another picture

void CEvent::RecVideoStep()
{
	Busy	busy;
	WIN32_FILE_ATTRIBUTE_DATA	data;
	DWORD	start = GetTickCount();
	BOOL	bGoes = TRUE, bCard = VideoUsesCard();

	if (g_run.state == RUN_CHECK)
	{
		g_run.error = VideoCheck(&g_run.done);
		if (g_run.error == VIDEO_OK && g_run.done < 1) return;
		g_run.state = (g_run.error == VIDEO_OK) ? RUN_DONE : RUN_NONE;
		if (g_run.error != VIDEO_OK) VideoCancel();
		if (g_run.error == VIDEO_WRONG && bCard)
		{
			RecVideoAgain();
			return;
		}
		if (GetFileAttributesExW(g_run.path, GetFileExInfoStandard, &data)) g_run.size = (data.nFileSizeHigh * 4294967296.0 + data.nFileSizeLow) / 1000000;
		RecVideoShow();
		return;
	}
	if (g_run.state != RUN_GOES) return;

	if (!RecVideoEnter()) g_run.error = VIDEO_FAILED, bGoes = FALSE;
	while (bGoes && GetTickCount() - start < RUNTIME) bGoes = RecVideoNext();
	if (bGoes && start - g_run.last >= RUNLOOK)
	{
		RecVideoTakeLook();
		g_run.last = start;
		g_run.expected = VideoGetExpected((g_end - g_begin) * g_run.rate / 20) / 1000000;
		if (GetSpaceLeft() < SPACELEFT) g_run.error = VIDEO_FULL, bGoes = FALSE;
	}
	RecVideoLeave();
	if (!bGoes || !g_bPage) RecVideoEnd(FALSE);
}

/////////////////////////////////////////////////////////////////////////////
// The page

#define LINEX			360			// the timeline
#define LINEDX			228
#define LINEY			215
#define ROWX			58
#define ROWWIDTH		152
#define SOUNDY			246
#define NOTEY			292
#define JUMP			20			// steps: a second

static int		g_handle = 0;		// 0: the beginning, 1: the end
static BOOL		g_bPull = FALSE;	// he moves it
static BOOL		g_bPulled;			// the picture doesn't show it yet

// From the list (then RecPlay has opened the recording), or from the bar.

void CEvent::RecVideoOpen(BOOL bBar)
{
	int		part;

	if (!RecIsShown() || m_phase != WM_PHASE_PLAY) return;
	g_from = bBar ? RecGetNow() : -1;
	g_bFromStop = RecIsStopped();
	g_bSolo = RecIsSolo();
	g_player = bBar ? RecGetChoice() : -1;
	g_begin = 0;
	g_end = GetTotal();
	part = RecGetPartAt(g_from);
	if (bBar && RecordGetNbPart() > 1) GetChoice(part + 1, &g_begin, &g_end);
	ZeroMemory(&g_run, sizeof(g_run));
	g_handle = 0;
	g_bPull = g_bPulled = FALSE;
	g_bLook = FALSE;
	g_bPage = TRUE;
	RecHold(TRUE);
	m_pSound->StopAllSounds();
	m_pSound->StopMusic();
	RecVideoPage();
	RecVideoLook(bBar ? g_from : 0);
}

// The buttons of this page. The recording stays open, so this isn't done by ChangePhase.

void CEvent::RecVideoPage()
{
	char	name[20];
	int		i;

	m_phase = WM_PHASE_VIDEO;
	m_index = SearchPhase(m_phase);
	strcpy(name, "coopset.blp");
	m_pPixmap->CacheBack(name);
	m_textToolTips[0] = 0;
	m_posToolTips.x = -1;
	m_bHili = FALSE;
	CreateButtons();
	for (i = 0; i < NBROW; i++)
	{
		SetTip(WM_BUTTON1 + 2 * i, table_row[i].tip);
		SetTip(WM_BUTTON2 + 2 * i, table_row[i].tip);
	}
	WaitMouse(FALSE);
	DisableMouse(FALSE);
	RecVideoShow();
}

void CEvent::RecVideoShow()
{
	BOOL	bRun = RecVideoIsRunning();
	int		i;

	for (i = 0; i < NBROW; i++)
	{
		SetHide(WM_BUTTON1 + 2 * i, bRun || !RowIsHere(i));
		SetHide(WM_BUTTON2 + 2 * i, bRun || !RowIsHere(i));
		SetEnable(WM_BUTTON1 + 2 * i, RowGet(i) > 0);
		SetEnable(WM_BUTTON2 + 2 * i, RowGet(i) + 1 < RowNb(i));
	}
	SetHide(WM_BUTTON17, bRun);
	SetHide(WM_BUTTON18, !bRun);
	SetHide(WM_BUTTON19, g_run.state != RUN_DONE);
	m_textToolTips[0] = 0;	// another button can be there now
}

void CEvent::RecVideoClose()
{
	RecVideoEnd(TRUE);
	if (!g_bPage) return;
	g_bPage = FALSE;
	m_pPixmap->VideoFree();
	m_phase = WM_PHASE_PLAY;
	if (g_from == -1)
	{
		RecStop();
		return;
	}
	RecForget();
	RecSeek(g_from);
	if (RecIsShown()) RecHold(g_bFromStop);
}

// The game ends.

void CEvent::RecVideoStop()
{
	if (!g_bPage) return;
	g_bPage = FALSE;
	RecVideoEnd(TRUE);
}

static void MoveHandle(int step)
{
	int		least = min(20, GetTotal());

	if (g_handle == 0) g_begin = min(max(step, 0), g_end - least);
	else g_end = max(min(step, GetTotal()), g_begin + least);
}

static int GetHandle()
{
	return (g_handle == 0) ? g_begin : g_end;
}

static int LineX(int step)
{
	return LINEX + (int)((double)LINEDX * step / max(GetTotal(), 1));
}

static int LineStep(int x)
{
	return (int)((double)GetTotal() * min(max(x - LINEX, 0), LINEDX) / LINEDX + 0.5);
}

void CEvent::RecVideoChange(int row, int step)
{
	int		value = RowGet(row) + step;

	if (RecVideoIsRunning() || !RowIsHere(row) || value < 0 || value >= RowNb(row)) return;
	if (g_run.state == RUN_DONE) g_run.state = RUN_NONE;
	g_run.error = VIDEO_OK;
	RowSet(row, value);
	if (row == ROW_PART) RecVideoLook(g_begin);
	if (row == ROW_SIZE || row == ROW_ZOOM || row == ROW_NAMES || row == ROW_PLAYER) RecVideoLook(g_lookStep);
	if (g_bPage) RecVideoShow();
}

void CEvent::RecVideoPull(int step)
{
	MoveHandle(step);
	if (g_run.state == RUN_DONE) g_run.state = RUN_NONE;
	g_run.error = VIDEO_OK;
	g_bPulled = TRUE;
	RecVideoShow();
}

void CEvent::RecVideoButton(int message)
{
	WCHAR	path[2 * MAX_PATH];

	if (message >= WM_BUTTON1 && message < WM_BUTTON1 + 2 * NBROW) RecVideoChange((message - WM_BUTTON1) / 2, ((message - WM_BUTTON1) % 2) ? 1 : -1);
	if (message == WM_BUTTON17) RecVideoBegin();
	if (message == WM_BUTTON18) RecVideoEnd(TRUE);
	if (message == WM_BUTTON19 && g_run.state == RUN_DONE)
	{
		GetVideoFolder(path);
		MapsShowFolder(path);
	}
	if (message == WM_BUTTON20) RecVideoClose();
}

static int GetRowAt(POINT pos)
{
	int		i;

	if (pos.x >= 356 && pos.y >= SOUNDY && pos.y < SOUNDY + DIMBUTTONY) return ROW_SOUND;
	i = (pos.y - VIDEOROWY) / 41;
	return (pos.x < 300 && pos.y >= VIDEOROWY && i < ROW_SOUND) ? i : -1;
}

// The mouse on the timeline, and the keys. The rest is done by the buttons.

BOOL CEvent::RecVideoEvent(UINT message, WPARAM wParam, LPARAM lParam)
{
	static int	wheel = 0;
	POINT	pos = ConvLongToPos(lParam);
	int		step;

	if (m_phase != WM_PHASE_VIDEO) return FALSE;
	switch (message)
	{
	case WM_KEYDOWN:
		if (wParam == VK_ESCAPE && !(lParam & 0x40000000)) RecVideoButton(RecVideoIsRunning() ? WM_BUTTON18 : WM_BUTTON20);
		if (RecVideoIsRunning() || g_bPull) return TRUE;
		if (wParam == VK_RETURN && !(lParam & 0x40000000)) RecVideoButton(WM_BUTTON17);
		if (wParam == VK_TAB)
		{
			g_handle = 1 - g_handle;
			g_bPulled = TRUE;
		}
		step = (GetKeyState(VK_SHIFT) < 0) ? 1 : JUMP;
		if (wParam == VK_LEFT || wParam == VK_RIGHT) RecVideoPull(GetHandle() + ((wParam == VK_LEFT) ? -step : step));
		return TRUE;

	case WM_KEYUP:
	case WM_CHAR:
		return TRUE;

	case WM_MOUSEWHEEL:
		pos = GetMousePos();
		wheel = ((short)HIWORD(wParam) > 0) == (wheel > 0) ? wheel + (short)HIWORD(wParam) : (short)HIWORD(wParam);
		if (RecVideoIsRunning() || g_bPull || abs(wheel) < WHEEL_DELTA) return TRUE; // some wheels turn in smaller parts
		step = (wheel > 0) ? -1 : 1;
		wheel = 0;
		if (GetRowAt(pos) != -1) RecVideoChange(GetRowAt(pos), step);
		else if (pos.x >= LOOKX && pos.y < SOUNDY) RecVideoPull(GetHandle() + step * JUMP);
		return TRUE;

	case WM_LBUTTONDOWN:
		if (RecVideoIsRunning() || pos.x < LINEX - 8 || pos.x > LINEX + LINEDX + 8 || pos.y < LINEY - 10 || pos.y > LINEY + 10) return FALSE;
		step = LineStep(pos.x);
		g_handle = (abs(step - g_end) < abs(step - g_begin) || (step >= g_end)) ? 1 : 0;
		g_bPull = TRUE;
		RecVideoPull(step);
		return TRUE;

	case WM_MOUSEMOVE:
		if (g_bPull && LineStep(pos.x) != GetHandle()) RecVideoPull(LineStep(pos.x));
		return FALSE;

	case WM_LBUTTONUP:
		if (!g_bPull) return FALSE;
		g_bPull = FALSE;
		return TRUE;
	}
	return FALSE;
}

// 20 times a second. While he pulls, the picture only goes along if that doesn't take too much time.

void CEvent::RecVideoTimer()
{
	int		step = GetHandle() - g_handle;

	if (g_run.state == RUN_GOES && GetTickCount() - g_run.last > 1000) RecVideoStep(); // he moves the window
	if (!g_bPage || !g_bPulled || RecVideoIsRunning()) return;
	if (g_bPull && (RecGetPartAt(step) != RecGetPartAt(g_lookStep) || step - RecGetBegin(RecGetPartAt(step)) > 5000)) return;
	g_bPulled = FALSE;
	RecVideoLook(step);
}

static void DrawRow(CPixmap* pPixmap, POINT pos, int row, int width)
{
	char	text[200];

	LoadString(table_row[row].text, text, 100);
	FitText(text, width);
	DrawTextLeft(pPixmap, POINT(pos.x, pos.y + 4), text, FONTWHITE);
	RowText(row, text);
	FitText(text, width);
	DrawTextLeft(pPixmap, POINT(pos.x, pos.y + 20), text, FONTGOLD);
}

static int DrawNote(CPixmap* pPixmap, POINT pos, const char* pText, int font, int nbLine)
{
	char	line[300];

	while (*pText != 0 && nbLine-- > 0)
	{
		pText = GetTextLine(pText, line, LOOKDX, font);
		DrawTextLeft(pPixmap, pos, line, font);
		pos.y += 14;
	}
	return pos.y;
}

static void DrawBox(CPixmap* pPixmap, int x1, int y1, int x2, int y2, COLORREF color)
{
	if (x2 > x1) pPixmap->FillPart(RECT(x1, y1, x2, y2), color);
}

void CEvent::RecVideoDraw()
{
	static const int	error[] = { 0, TX_VIDEONOTHERE, TX_VIDEOFAILED, TX_VIDEOFULL, TX_VIDEOWRONG };
	BOOL	bRun = RecVideoIsRunning();
	POINT	dim = { LOOKDX, LOOKDY };
	char	text[2 * MAX_PATH + 100], res[300], time[40];
	double	rest;
	int		i, x, y;

	LoadString(TX_VIDEO, text, 100);
	DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(text) / 2, 36), text, FONTGOLD);
	for (i = 0; i < ROW_SOUND; i++)
	{
		if (RowIsHere(i)) DrawRow(m_pPixmap, POINT(ROWX, VIDEOROWY + i * 41), i, bRun ? LOOKDX : ROWWIDTH);
	}

	DrawBox(m_pPixmap, LOOKX - 2, LOOKY - 2, LOOKX + LOOKDX + 2, LOOKY + LOOKDY + 2, RGB(0, 0, 0));
	if (g_bLook) m_pPixmap->DrawPicture(g_look, dim, RECT(LOOKX, LOOKY, LOOKX + LOOKDX, LOOKY + LOOKDY));

	// The timeline: the part, where the levels begin, and its two ends. Later, how far it is.
	DrawBox(m_pPixmap, LINEX - 2, LINEY - 4, LINEX + LINEDX + 2, LINEY + 4, RGB(0, 0, 0));
	DrawBox(m_pPixmap, LineX(g_begin), LINEY - 2, max(LineX(g_end), LineX(g_begin) + 1), LINEY + 2, bRun ? RGB(120, 100, 40) : RGB(255, 210, 60));
	if (bRun)
	{
		x = LineX(g_begin) + (int)((LineX(g_end) - LineX(g_begin)) * ((g_run.state == RUN_CHECK) ? 1 : g_run.done));
		DrawBox(m_pPixmap, LineX(g_begin), LINEY - 2, x, LINEY + 2, RGB(255, 210, 60));
	}
	for (i = 1; i < RecordGetNbPart(); i++)
	{
		x = LineX(RecGetBegin(i));
		DrawBox(m_pPixmap, x, LINEY - 6, x + 1, LINEY + 6, RGB(255, 255, 255));
	}
	for (i = 0; i < 2 && !bRun; i++)
	{
		x = LineX((i == 0) ? g_begin : g_end);
		DrawBox(m_pPixmap, x - 4, LINEY - 9, x + 4, LINEY + 9, RGB(0, 0, 0));
		DrawBox(m_pPixmap, x - 3, LINEY - 8, x + 3, LINEY + 8, (i == g_handle) ? RGB(255, 210, 60) : RGB(255, 255, 255));
	}

	y = LINEY + 12;
	if (bRun)
	{
		if (g_run.bAgain)
		{
			LoadString(TX_VIDEOAGAIN, text, 100);
			DrawTextLeft(m_pPixmap, POINT(LOOKX, y + 4), text, FONTGOLD);
		}
		if (g_run.state == RUN_CHECK)
		{
			LoadString(TX_VIDEOCHECK, text, 100);
			DrawTextLeft(m_pPixmap, POINT(LOOKX, y + 20), text, FONTWHITE);
		}
		else
		{
			GetTime((int)(g_run.done * (g_end - g_begin)), FALSE, text);
			GetTime(g_end - g_begin, FALSE, time);
			sprintf(text + strlen(text), " / %s", time);
			DrawTextLeft(m_pPixmap, POINT(LOOKX, y + 20), text, FONTWHITE);
			rest = GetTickCount() - g_run.start;
			if (rest > 2000 && g_run.done > 0.005)
			{
				rest = rest * (1 - g_run.done) / g_run.done / 1000;
				GetTime((int)(rest * 20) + 19, FALSE, time);
				LoadString(TX_VIDEOREST, res, 100);
				sprintf(text, res, time);
				DrawTextLeft(m_pPixmap, POINT(LOOKX, y + 72), text, FONTWHITE);
			}
			if (g_run.expected > 0)
			{
				GetSizeText(g_run.expected, time);
				LoadString(TX_VIDEOEXPECT, res, 100);
				sprintf(text, res, time);
				DrawTextLeft(m_pPixmap, POINT(LOOKX, y + 88), text, FONTWHITE);
			}
		}
		DrawBox(m_pPixmap, LOOKX, y + 42, LOOKX + LOOKDX, y + 60, RGB(0, 0, 0));
		DrawBox(m_pPixmap, LOOKX + 2, y + 44, LOOKX + 2 + (int)((LOOKDX - 4) * g_run.done), y + 58, RGB(255, 210, 0));
		LoadString(TX_VIDEOSTOP, text, 100);
		DrawTextLeft(m_pPixmap, POINT(LOOKX + DIMBUTTONX + 6, VIDEODOY + 12), text, FONTWHITE);
	}
	else
	{
		GetTime(g_begin, TRUE, text);
		GetTime(g_end, TRUE, time);
		sprintf(text + strlen(text), " - %s", time);
		DrawTextLeft(m_pPixmap, POINT(LOOKX, y), text, FONTWHITE);
		GetTime(g_end - g_begin, TRUE, text);
		DrawTextLeft(m_pPixmap, POINT(LOOKX + LOOKDX - GetTextWidth(text), y), text, FONTGOLD);
		DrawRow(m_pPixmap, POINT(LOOKX, SOUNDY), ROW_SOUND, ROWWIDTH);

		if (g_run.error != VIDEO_OK)
		{
			LoadString(error[g_run.error], text, 300);
			DrawNote(m_pPixmap, POINT(LOOKX, NOTEY), text, FONTGOLD, 3);
		}
		else if (g_run.state == RUN_DONE)
		{
			LoadString(TX_VIDEODONE, res, 100);
			GetSizeText(g_run.size, time);
			sprintf(text, res, time);
			i = DrawNote(m_pPixmap, POINT(LOOKX, NOTEY), text, FONTGOLD, 1);
			res[0] = 0;
			WideCharToMultiByte(CP_ACP, 0, wcsrchr(g_run.path, '\\') + 1, -1, res, 299, NULL, NULL);
			DrawNote(m_pPixmap, POINT(LOOKX, i), res, FONTWHITE, 2);
		}
		else
		{
			GetSizeText(GetMegaBytes(), time);
			LoadString(TX_VIDEOABOUT, res, 100);
			sprintf(text, res, time);
			i = DrawNote(m_pPixmap, POINT(LOOKX, NOTEY), text, FONTWHITE, 1);
			GetSharpText(text);
			DrawNote(m_pPixmap, POINT(LOOKX, i), text, FONTWHITE, 2);
		}
		LoadString(TX_VIDEOSTART, text, 100);
		DrawTextLeft(m_pPixmap, POINT(LOOKX + DIMBUTTONX + 6, VIDEODOY + 12), text, FONTWHITE);
		if (g_run.state == RUN_DONE)
		{
			LoadString(TX_VIDEOFOLDER, text, 100);
			DrawTextLeft(m_pPixmap, POINT(VIDEOFOLDERX + DIMBUTTONX + 6, VIDEODOY + 12), text, FONTWHITE);
		}
	}

	LoadString(TX_VIDEOGOESTO, text, 100);
	DrawTextLeft(m_pPixmap, POINT(56, 414), text, FONTWHITE);
	GetFolderText(text);
	strcat(text, "\\Videos");
	FitText(text, 420);
	DrawTextLeft(m_pPixmap, POINT(56, 430), text, FONTGOLD);
}
