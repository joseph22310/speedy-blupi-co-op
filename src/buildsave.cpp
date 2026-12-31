// BuildSave.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
#include "buildbox.h"
#include "buildside.h"
#include "buildtour.h"
#include "decor.h"
#include "def.h"
#include "event.h"
#include "game.h"
#include "hubgame.h"
#include "joint.h"
#include "levels.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "text.h"
#include "unzip.h"
#include "view.h"

// Not in the original: the editor saves the level by itself. In the original, that only happens when the player goes back to the
// page of the level: if the game ends before that, everything since then is lost. Now it also happens some time after a change,
// before each test, and when the window is closed.
//
// So that a mistake isn't saved for good, older versions stay (VERSIONS): what was there before the player went on, and then one
// for every ten minutes in which he has built. A level has a number for that (LEVELNUMBER), which stays the same if it gets
// another place in the list, or if the save gets another one. A level that comes from somewhere else doesn't keep its number.


#define SAVETIME		30000		// this long after a change, the level is saved (ms)...
#define SAVELATEST		60000		// ...but if he is just doing something, only after this time
#define SAVEQUIET		1000		// he is doing nothing if there was no key and no movement of the mouse for so long

#define VERSIONS		"data\\versions"
#define VERSIONEND		".old"
#define VERSIONMAGIC	0x726F6C62
#define VERSIONTIME		600			// between two of them (s)
#define VERSIONROOM		256000000	// all of them together
#define PACKMAX			200000		// a larger file is already packed, see LevelPack
#define SECOND			10000000	// so many units of FILETIME

struct VersionHead
{
	DWORD	magic;
	DWORD	size;					// of the file of the level
	DWORD	packed;					// or 0: it is as it was
};

static int		g_saved = -1;		// UndoGetStep when the file had everything
static BOOL		g_bTouched = FALSE;	// something else has changed, see BuildTouch
static BOOL		g_bWait = FALSE;	// there is something to save, since g_since
static DWORD	g_since;
static BOOL		g_bFailed = FALSE;	// he knows that it wasn't possible
static SYSTEMTIME	g_time;			// when it was the last time

/////////////////////////////////////////////////////////////////////////////
// The number of a level

DWORD LevelGetNumber(const void* pLevel)
{
	DWORD	number;

	memcpy(&number, &((const DescFile*)pLevel)->LEVELNUMBER, sizeof(number));
	return number;
}

void LevelSetNumber(void* pLevel, DWORD number)
{
	memcpy(&((DescFile*)pLevel)->LEVELNUMBER, &number, sizeof(number));
}

DWORD LevelNewNumber()
{
	static DWORD	last = 0;
	LARGE_INTEGER	count;
	SYSTEMTIME		time;
	DWORD			number, part[6];
	int				i;

	QueryPerformanceCounter(&count);
	GetSystemTime(&time);
	part[0] = count.LowPart;
	part[1] = count.HighPart;
	part[2] = GetCurrentProcessId();
	part[3] = last;
	memcpy(&part[4], &time.wHour, 8);
	for ( i=0, number=0x811C9DC5+time.wDay*37+time.wMonth*2503+time.wYear*70001 ; i<sizeof(part) ; i++ )  number = (number ^ ((BYTE*)part)[i])*16777619;
	last = max(number, 1);
	return last;
}

// Another number for a file. 0: it gets one when somebody builds in it.

BOOL LevelPutNumber(const char* pPath, DWORD number)
{
	FILE*	file = fopen(pPath, "r+b");
	BOOL	bOK;

	if ( file == NULL )  return FALSE;
	fseek(file, 0, SEEK_END);
	bOK = (ftell(file) >= (long)sizeof(DescFile)+OLDCELX*OLDCELY);
	if ( bOK )  bOK = (fseek(file, (long)((BYTE*)&((DescFile*)0)->LEVELNUMBER - (BYTE*)0), SEEK_SET) == 0 && fwrite(&number, sizeof(number), 1, file) == 1);
	if ( fclose(file) != 0 )  bOK = FALSE;
	return bOK;
}

/////////////////////////////////////////////////////////////////////////////
// Are two levels the same for the player? Which part of it he sees, and where something that moves is just now, doesn't count.

static void MakePlain(BYTE* pLevel, int size)
{
	DescFile*	pDesc = (DescFile*)pLevel;
	MoveObject*	pObject;
	int			i, nb;

	pDesc->posDecor = POINT(0, 0);
	LevelSetNumber(pLevel, 0);
	LevelSetMaker(pLevel, "");
	if ( size != LevelGetSize(pLevel, size) )  return;
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		pObject = LevelGetObject(pLevel, i);
		if ( pObject->type == 0 )
		{
			ZeroMemory(pObject, sizeof(MoveObject));
			continue;
		}
		pObject->posCurrent = pObject->posStart;
		pObject->step  = STEP_STOPSTART;
		pObject->time  = 0;
		pObject->phase = 0;
	}
}

static BOOL IsSameLevel(const BYTE* pLevel1, int size1, const BYTE* pLevel2, int size2)
{
	BYTE*	p1;
	BYTE*	p2;
	BOOL	bSame = FALSE;

	if ( size1 != size2 || size1 < (int)sizeof(DescFile) )  return FALSE;
	p1 = (BYTE*)malloc(size1);
	p2 = (BYTE*)malloc(size2);
	if ( p1 != NULL && p2 != NULL )
	{
		memcpy(p1, pLevel1, size1);
		memcpy(p2, pLevel2, size2);
		MakePlain(p1, size1);
		MakePlain(p2, size2);
		bSame = (memcmp(p1, p2, size1) == 0);
	}
	free(p1);
	free(p2);
	return bSame;
}

/////////////////////////////////////////////////////////////////////////////
// The files with the versions. The name of each one is its time.

static LONGLONG GetSeconds(const FILETIME* pTime)
{
	return ((LONGLONG)pTime->dwHighDateTime << 32 | pTime->dwLowDateTime)/SECOND;
}

static LONGLONG GetNow()
{
	FILETIME	time;

	GetSystemTimeAsFileTime(&time);
	return GetSeconds(&time);
}

static void GetSystem(LONGLONG seconds, SYSTEMTIME* pTime)
{
	FILETIME	time;

	time.dwLowDateTime  = (DWORD)(seconds*SECOND);
	time.dwHighDateTime = (DWORD)(seconds*SECOND >> 32);
	if ( !FileTimeToSystemTime(&time, pTime) )  ZeroMemory(pTime, sizeof(SYSTEMTIME));
}

static LONGLONG GetNameTime(const char* pName)
{
	SYSTEMTIME	time = { 0 };
	FILETIME	file;
	int			year, month, day, hour, minute, second;

	if ( sscanf(pName, "%4d%2d%2d-%2d%2d%2d", &year, &month, &day, &hour, &minute, &second) != 6 )  return 0;
	time.wYear   = year;
	time.wMonth  = month;
	time.wDay    = day;
	time.wHour   = hour;
	time.wMinute = minute;
	time.wSecond = second;
	return SystemTimeToFileTime(&time, &file) ? GetSeconds(&file) : 0;
}

static void GetVersionPath(DWORD number, LONGLONG seconds, char* pPath)
{
	SYSTEMTIME	time;

	GetSystem(seconds, &time);
	sprintf(pPath, "%s\\%08X\\%04d%02d%02d-%02d%02d%02d%s", VERSIONS, number, time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, VERSIONEND);
}

// The newest one is the first.

int VersionList(DWORD number, LevelVersion* pList, int max)
{
	WIN32_FIND_DATAA	data;
	HANDLE		hFind;
	char		path[MAX_PATH];
	LONGLONG	time;
	int			i, nb = 0;

	if ( number == 0 )  return 0;
	sprintf(path, "%s\\%08X\\*%s", VERSIONS, number, VERSIONEND);
	hFind = FindFirstFileA(path, &data);
	if ( hFind == INVALID_HANDLE_VALUE )  return 0;
	do
	{
		time = GetNameTime(data.cFileName);
		if ( time == 0 || (nb == max && time <= pList[nb-1].time) )  continue;
		if ( nb < max )  nb ++;
		for ( i=nb-1 ; i>0 && pList[i-1].time<time ; i-- )  pList[i] = pList[i-1];
		pList[i].number = number;
		pList[i].time   = time;
	}
	while ( FindNextFileA(hFind, &data) );
	FindClose(hFind);
	return nb;
}

// Returns the level as it is in the memory, or NULL. Free it.

BYTE* VersionRead(const LevelVersion* pVersion, int* pSize)
{
	VersionHead	head;
	char		path[MAX_PATH];
	FILE*		file;
	BYTE*		pFile = NULL;
	BYTE*		pLevel = NULL;
	BYTE*		pResult = NULL;
	DWORD		size;

	GetVersionPath(pVersion->number, pVersion->time, path);
	file = fopen(path, "rb");
	if ( file == NULL )  return NULL;
	if ( fread(&head, sizeof(head), 1, file) == 1 && head.magic == VERSIONMAGIC && head.size > 0 && head.size <= MAXLEVELFILE && head.packed <= MAXLEVELFILE )
	{
		size  = (head.packed != 0) ? head.packed : head.size;
		pFile = (BYTE*)malloc(size);
		if ( pFile != NULL && fread(pFile, size, 1, file) == 1 )
		{
			if ( head.packed == 0 )
			{
				pLevel = pFile;
				pFile  = NULL;
			}
			else
			{
				pLevel = (BYTE*)malloc(head.size);
				if ( pLevel != NULL && !Inflate(pFile, head.packed, pLevel, head.size) )
				{
					free(pLevel);
					pLevel = NULL;
				}
			}
		}
	}
	fclose(file);
	if ( pLevel != NULL )  pResult = LevelUnpack(pLevel, head.size, pSize);
	free(pFile);
	free(pLevel);
	return pResult;
}

static BOOL VersionWrite(DWORD number, LONGLONG time, const BYTE* pLevel, int size)
{
	VersionHead	head = { VERSIONMAGIC };
	char		path[MAX_PATH], temp[MAX_PATH];
	FILE*		file;
	BYTE*		pFile = LevelPack(pLevel, size, &size);		// as it was in its file
	BYTE*		pPacked = NULL;
	BOOL		bOK;

	if ( pFile == NULL )  return FALSE;
	head.size = size;
	if ( size <= PACKMAX )  pPacked = Deflate(pFile, size, &head.packed);
	if ( pPacked == NULL )  head.packed = 0;
	CreateDirectoryA(VERSIONS, NULL);
	sprintf(path, "%s\\%08X", VERSIONS, number);
	CreateDirectoryA(path, NULL);
	GetVersionPath(number, time, path);
	sprintf(temp, "%s.tmp", path);		// there can be one already, see VersionsRenumber
	file = fopen(temp, "wb");
	bOK  = (file != NULL);
	if ( bOK )
	{
		bOK = (fwrite(&head, sizeof(head), 1, file) == 1 && fwrite((pPacked != NULL) ? pPacked : pFile, (pPacked != NULL) ? head.packed : size, 1, file) == 1);
		if ( fclose(file) != 0 )  bOK = FALSE;
		if ( bOK )   bOK = MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING);
		if ( !bOK )  remove(temp);
	}
	free(pFile);
	free(pPacked);
	return bOK;
}

// Has it doors to other levels? This only looks at its beginning.

static BOOL VersionIsHub(const LevelVersion* pVersion)
{
	static BYTE	data[5000];
	VersionHead	head;
	DescFile	desc;
	char		path[MAX_PATH];
	FILE*		file;
	DWORD		size;

	ZeroMemory(&desc, sizeof(desc));
	GetVersionPath(pVersion->number, pVersion->time, path);
	file = fopen(path, "rb");
	if ( file == NULL )  return FALSE;
	if ( fread(&head, sizeof(head), 1, file) == 1 && head.magic == VERSIONMAGIC )
	{
		size = fread(data, 1, sizeof(data), file);
		if ( head.packed != 0 )  Inflate(data, min(size, head.packed), (BYTE*)&desc, sizeof(desc));	// it stops when there is no more room
		else                     memcpy(&desc, data, min(size, sizeof(desc)));
	}
	fclose(file);
	return desc.majRev == 0 || desc.LEVELHUB != 0;
}

// Other levels have other numbers: so have the doors in the older versions of this one. Returns FALSE if one can't be written.

BOOL VersionsRenumber(DWORD number, const int* pNew)
{
	LevelVersion	list[MAXVERSION+20];
	BYTE*	pLevel;
	int		i, size, nb = VersionList(number, list, MAXVERSION+20);
	BOOL	bOK = TRUE;

	for ( i=0 ; i<nb ; i++ )
	{
		pLevel = VersionIsHub(&list[i]) ? VersionRead(&list[i], &size) : NULL;
		if ( pLevel == NULL )  continue;
		if ( HubChangeDoors(pLevel, size, pNew) && !VersionWrite(number, list[i].time, pLevel, size) )  bOK = FALSE;
		free(pLevel);
	}
	return bOK;
}

static void VersionRemove(const LevelVersion* pVersion)
{
	char	path[MAX_PATH];

	GetVersionPath(pVersion->number, pVersion->time, path);
	DeleteFileA(path);
	path[strlen(VERSIONS)+9] = 0;
	RemoveDirectoryA(path);			// only if there is nothing in it any more
}

// If there are too many, one goes that is near the ones around it. For those that are old, more time can be between them. The
// first one and the last one stay.

static void VersionThin(DWORD number)
{
	LevelVersion	list[MAXVERSION+20];
	int			nb = VersionList(number, list, MAXVERSION+20), i, best;
	LONGLONG	now = GetNow();
	double		near_, least;

	while ( nb > MAXVERSION )
	{
		for ( best=1, least=0, i=1 ; i<nb-1 ; i++ )
		{
			near_ = (double)(list[i-1].time-list[i+1].time)/max(now-list[i].time, 60);
			if ( i > 1 && near_ >= least )  continue;
			least = near_;
			best  = i;
		}
		VersionRemove(&list[best]);
		nb --;
		for ( i=best ; i<nb ; i++ )  list[i] = list[i+1];
	}
}

// All of them together need too much room: the oldest ones go.

static void VersionLimit()
{
	WIN32_FIND_DATAA	folder, data;
	HANDLE			hFolder, hFind;
	LevelVersion	oldest = { 0 };
	char			path[MAX_PATH];
	LONGLONG		room, time;
	DWORD			number;
	int				i;

	for ( i=0 ; i<100 ; i++ )
	{
		room = 0;
		oldest.time = 0;
		hFolder = FindFirstFileA(VERSIONS "\\*", &folder);
		if ( hFolder == INVALID_HANDLE_VALUE )  return;
		do
		{
			if ( !(folder.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || strlen(folder.cFileName) != 8 || sscanf(folder.cFileName, "%8X", &number) != 1 )  continue;
			sprintf(path, "%s\\%08X\\*%s", VERSIONS, number, VERSIONEND);
			hFind = FindFirstFileA(path, &data);
			if ( hFind == INVALID_HANDLE_VALUE )  continue;
			do
			{
				time = GetNameTime(data.cFileName);
				if ( time == 0 )  continue;
				room += data.nFileSizeLow;
				if ( oldest.time != 0 && time >= oldest.time )  continue;
				oldest.time   = time;
				oldest.number = number;
			}
			while ( FindNextFileA(hFind, &data) );
			FindClose(hFind);
		}
		while ( FindNextFileA(hFolder, &folder) );
		FindClose(hFolder);
		if ( room <= VERSIONROOM || oldest.time == 0 )  return;
		VersionRemove(&oldest);
	}
}

// Before this file gets another content (pNew, or NULL if nobody knows it): what is there now becomes a version, if it is time
// for one. bAlways: in any case. A version that is already there doesn't come twice.

void VersionKeep(DWORD number, const char* pPath, const BYTE* pNew, int sizeNew, BOOL bAlways)
{
	WIN32_FILE_ATTRIBUTE_DATA	data;
	LevelVersion	last;
	BYTE*		pOld;
	BYTE*		pLast = NULL;
	int			size, sizeLast;
	LONGLONG	time, now = GetNow();
	BOOL		bKeep = TRUE;

	if ( number == 0 || !GetFileAttributesExA(pPath, GetFileExInfoStandard, &data) )  return;
	time = GetSeconds(&data.ftLastWriteTime);
	if ( VersionList(number, &last, 1) == 0 )  last.time = 0;
	if ( !bAlways && last.time != 0 && time >= last.time && time-last.time < VERSIONTIME && now-time < VERSIONTIME )  return;

	pOld = LevelReadFile(pPath, MAXLEVELFILE, &size);
	if ( pOld == NULL )  return;
	if ( size < (int)sizeof(DescFile) || size != LevelGetSize(pOld, size) )  bKeep = FALSE;
	if ( bKeep && pNew != NULL )  bKeep = !IsSameLevel(pOld, size, pNew, sizeNew);
	if ( bKeep && last.time != 0 )  pLast = VersionRead(&last, &sizeLast);
	if ( pLast != NULL && IsSameLevel(pOld, size, pLast, sizeLast) )  bKeep = FALSE;
	free(pLast);
	if ( bKeep && VersionWrite(number, time, pOld, size) )
	{
		SideRefresh();
		VersionThin(number);
		VersionLimit();
	}
	free(pOld);
}

// Returns the number that the new content must get, see LevelPutNumber.

DWORD VersionBefore(const char* pPath)
{
	BYTE*	pLevel;
	int		size;
	DWORD	number = 0;

	pLevel = LevelReadFile(pPath, MAXLEVELFILE, &size);
	if ( pLevel == NULL )  return 0;
	if ( size >= (int)sizeof(DescFile) )  number = LevelGetNumber(pLevel);
	free(pLevel);
	if ( number == 0 )  number = LevelNewNumber();
	VersionKeep(number, pPath, NULL, 0, TRUE);
	return number;
}

// When was it? "today" is the best text for the versions of this day.

void VersionGetText(const LevelVersion* pVersion, char* pText)
{
	SYSTEMTIME	time, now, local;
	char		date[60], hour[40];

	GetSystem(pVersion->time, &time);
	if ( !SystemTimeToTzSpecificLocalTime(NULL, &time, &local) )  local = time;
	GetLocalTime(&now);
	date[0] = hour[0] = 0;
	if ( local.wYear == now.wYear && local.wMonth == now.wMonth && local.wDay == now.wDay )  LoadString(TX_TODAY, date, sizeof(date));
	else  GetDateFormatA(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &local, NULL, date, sizeof(date));
	GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &local, NULL, hour, sizeof(hour));
	sprintf(pText, "%s  %s", date, hour);
}

/////////////////////////////////////////////////////////////////////////////
// The level that the player builds

int CEvent::BuildGetLevel()
{
	return GetWorld() + OWNSAVE * m_gamer + (m_bBuildOfficialMissions ? OWNBATTLE * (1 + GetGame()) : 0);
}

// Writes the file of this level. The name, the background and the music can also have changed. FALSE: that is not possible.

BOOL CEvent::BuildSave()
{
	char	path[MAX_PATH];
	BYTE*	pLevel;
	int		size;
	BOOL	bOK = FALSE;

	if ( m_pDecor->GetLevelNumber() == 0 )  m_pDecor->SetLevelNumber(LevelNewNumber());
	m_pDecor->GetMissionPath(path, m_gamer, GetWorld(), !m_bBuildOfficialMissions);
	pLevel = m_pDecor->MakeLevel(&size);
	if ( pLevel != NULL )
	{
		VersionKeep(m_pDecor->GetLevelNumber(), path, pLevel, size, FALSE);
		bOK = LevelWriteFile(path, pLevel, size);
		free(pLevel);
	}
	if ( bOK )
	{
		BuildSaved();
		GetLocalTime(&g_time);
	}
	return bOK;
}

// The file and the editor have the same now.

void CEvent::BuildSaved()
{
	g_saved    = m_pDecor->UndoGetStep();
	g_bTouched = FALSE;
	g_bWait    = FALSE;
	g_bFailed  = FALSE;
	g_time.wYear = 0;
}

// Something has changed that UndoGetStep doesn't know: the name, the music...

void CEvent::BuildTouch()
{
	g_bTouched = TRUE;
}

BOOL CEvent::BuildIsSaved()
{
	return m_pDecor->UndoGetStep() == g_saved && !g_bTouched;
}

// For the line at the bottom. FALSE: not yet, since he is here.

BOOL BuildGetSaveTime(SYSTEMTIME* pTime)
{
	*pTime = g_time;
	return g_time.wYear != 0;
}

// Before something else happens with this level: a test, the tutorial, or the end of the program. The last one can also come on a
// page that only writes the level when he leaves it.

void CEvent::BuildSaveNow()
{
	if ( m_phase == WM_PHASE_BUILD && !JointIsHere() && !TourIsOn() && !BuildIsSaved() )  BuildSave();
	if ( m_phase == WM_PHASE_REGION || m_phase == WM_PHASE_REGIONFIRST || m_phase == WM_PHASE_MUSIC || m_phase == WM_PHASE_NAMEDESIGN )  BuildSave();
}

// Again and again. While others build with this player, their host saves the level: see JointSave.

void CEvent::BuildSaveStep()
{
	LASTINPUTINFO	info = { sizeof(info) };
	DWORD	now = GetTickCount(), time;

	if ( m_phase != WM_PHASE_BUILD || JointIsHere() || TourIsOn() || BuildIsSaved() )
	{
		g_bWait = FALSE;
		return;
	}
	if ( !g_bWait )
	{
		g_bWait = TRUE;
		g_since = now;
	}
	time = now-g_since;
	if ( time < SAVETIME || g_build.drag != DRAG_NONE || m_bMousePress )  return;
	if ( time < SAVELATEST && GetLastInputInfo(&info) && now-info.dwTime < SAVEQUIET )  return;
	if ( BuildSave() )  return;
	if ( !g_bFailed )  ShowNote(TX_JOINTFAIL);
	g_bFailed = TRUE;
	g_since   = now;
}

// Back to an older version. What is there now becomes one too.

BOOL CEvent::BuildTakeVersion(const LevelVersion* pVersion)
{
	char	path[MAX_PATH];
	BYTE*	pLevel;
	POINT	pos = m_pDecor->GetCamera(), dim = m_pDecor->GetDim();
	DWORD	number = m_pDecor->GetLevelNumber();
	int		size;
	BOOL	bOK;

	if ( m_phase != WM_PHASE_BUILD || JointIsHere() || TourIsOn() )  return FALSE;
	pLevel = VersionRead(pVersion, &size);
	if ( pLevel == NULL )  return FALSE;
	BuildDragStop();
	BoxClose();
	m_pDecor->GetMissionPath(path, m_gamer, GetWorld(), !m_bBuildOfficialMissions);
	bOK = (BuildIsSaved() || BuildSave());
	if ( bOK )
	{
		VersionKeep(number, path, pLevel, size, TRUE);
		LevelSetNumber(pLevel, number);
		bOK = LevelWriteFile(path, pLevel, size) && m_pDecor->Read(m_gamer, GetWorld(), !m_bBuildOfficialMissions);
	}
	free(pLevel);
	if ( !bOK )  return FALSE;
	if ( m_pDecor->GetDim().x == dim.x && m_pDecor->GetDim().y == dim.y )  m_pDecor->SetCamera(pos);
	m_pDecor->LoadImages();
	m_pDecor->BuildPrepare();
	m_pDecor->UndoForget();
	m_pDecor->UndoOpen(BuildGetLevel());
	g_build.bArea = FALSE;
	BuildSaved();
	BuildButtons();
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The window with the older versions, see buildside.h. A picture of the one under the mouse is above them.

#define PICTUREDY		108
#define ROWDY			30

struct VersionRow
{
	LevelVersion	version;
	BOOL			bKnown;
	int				nbBlock, nbObject;		// -1: the file is damaged
};

static VersionRow	g_row[MAXVERSION+20];
static int			g_nbRow = 0;
static int			g_picture = -1;			// THUMBSIDE shows this one
static POINT		g_pictureDim;

void VersionsPlace(SideLook* pLook, DWORD number)
{
	LevelVersion	list[MAXVERSION+20];
	int			i, nb = VersionList(number, list, MAXVERSION+20);

	for ( i=0 ; i<nb ; i++ )
	{
		if ( i < g_nbRow && g_row[i].version.number == number && g_row[i].version.time == list[i].time )  continue;
		g_row[i].version = list[i];
		g_row[i].bKnown  = FALSE;
		if ( i <= g_picture )  g_picture = -1;
	}
	g_nbRow = nb;
	if ( g_picture >= nb )  g_picture = -1;
	pLook->name   = TX_TOOLVERSIONS;
	pLook->nbRow  = nb;
	pLook->dyRow  = ROWDY;
	pLook->dyHead = (nb == 0) ? 0 : PICTUREDY+6;
	pLook->dyFoot = (nb == 0) ? 0 : 2*DIMLITTLEY+6;
	pLook->empty  = TX_VERSIONSNONE;
}

const LevelVersion* VersionsGet(int row)
{
	return (row >= 0 && row < g_nbRow) ? &g_row[row].version : NULL;
}

static void CountRow(VersionRow* pRow)
{
	int			size, i, nb;
	BYTE*		pLevel = VersionRead(&pRow->version, &size);
	FileCell*	pCell;

	pRow->bKnown  = TRUE;
	pRow->nbBlock = pRow->nbObject = -1;
	if ( pLevel == NULL )  return;
	if ( size == LevelGetSize(pLevel, size) )
	{
		pCell = (FileCell*)(pLevel+sizeof(DescFile));
		nb    = LevelGetNbCell(pLevel);
		if ( ((DescFile*)pLevel)->majRev != 1 || ((DescFile*)pLevel)->minRev != 0 )  nb *= 2;
		for ( pRow->nbBlock=0, i=0 ; i<nb ; i++ )  pRow->nbBlock += (pCell[i].icon != -1);
		nb = LevelGetNbObject(pLevel, size);
		for ( pRow->nbObject=0, i=0 ; i<nb ; i++ )  pRow->nbObject += (LevelGetObject(pLevel, i)->type != 0);
	}
	free(pLevel);
}

// A piece that has the whole level.

static BOOL GetPiece(const BYTE* pLevel, int size, BuildPiece* pPiece)
{
	const DescFile*	pDesc = (const DescFile*)pLevel;
	POINT			dim = LevelGetDim(pDesc);
	Grid<Cellule>*	pCells;
	const MoveObject*	pObject;
	int				i, x, nb, paint;

	if ( size != LevelGetSize(pLevel, size) || (pDesc->majRev == 1 && pDesc->minRev <= 1) )  return FALSE;
	pCells = (Grid<Cellule>*)malloc(2*sizeof(Grid<Cellule>));
	if ( pCells == NULL )  return FALSE;
	paint = LevelGetPaint(pLevel, size);
	for ( i=0 ; i<2 ; i++ )
	{
		pCells[i].SetDim(dim.x, dim.y);
		CellRead(pCells[i].cell, (FileCell*)(pLevel+sizeof(DescFile))+i*dim.x*dim.y, dim.x*dim.y);
	}
	if ( paint != 0 )  PaintRead(pLevel+paint, size-paint, pCells[0].cell, pCells[1].cell, dim.x*dim.y);
	pPiece->dim = POINT((pDesc->dimDecor.x != 0) ? dim.x : DIMSCREENX, (pDesc->dimDecor.y != 0) ? dim.y : DIMSCREENY);
	for ( x=0 ; x<pPiece->dim.x ; x++ )
	{
		memcpy(pPiece->decor[x], pCells[0][x], pPiece->dim.y*sizeof(Cellule));
		memcpy(pPiece->bigDecor[x], pCells[1][x], pPiece->dim.y*sizeof(Cellule));
	}
	free(pCells);
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		pObject = LevelGetObject((void*)pLevel, i);
		if ( pObject->type == 0 || pPiece->nbObject == MAXMOVEOBJECT )  continue;
		pPiece->object[pPiece->nbObject] = *pObject;
		if ( !BuildCheckObject(&pPiece->object[pPiece->nbObject], pPiece->dim) )  continue;
		pPiece->object[pPiece->nbObject].posCurrent = pObject->posStart;
		pPiece->nbObject ++;
	}
	return TRUE;
}

static void MakePicture(CDecor* pDecor, int row)
{
	BuildPiece*	pPiece = (BuildPiece*)calloc(1, sizeof(BuildPiece));
	int			size;
	BYTE*		pLevel = VersionRead(&g_row[row].version, &size);

	g_picture    = row;
	g_pictureDim = POINT(0, 0);
	if ( pLevel != NULL && pPiece != NULL && GetPiece(pLevel, size, pPiece) )
	{
		g_pictureDim = pDecor->BuildThumb(THUMBSIDE, pPiece, GetFitCell(pPiece->dim, SIDEDX-2*SIDEEDGE-4, PICTUREDY-4, 32));
	}
	free(pLevel);
	free(pPiece);
}

void VersionsDrawRow(CPixmap* pPixmap, int row, RECT rect)
{
	char	text[100], res[60];

	SideDrawRow(pPixmap, row, rect, row == g_picture);
	VersionGetText(&g_row[row].version, text);
	SideDrawFit(pPixmap, POINT(rect.left+6, rect.top), text, rect.right-rect.left-12, FONTWHITE);
	if ( !g_row[row].bKnown || g_row[row].nbBlock == -1 )  return;
	LoadString(TX_VERSIONINFO, res, sizeof(res));
	sprintf(text, res, g_row[row].nbBlock, g_row[row].nbObject);
	SideDrawFit(pPixmap, POINT(rect.left+6, rect.top+14), text, rect.right-rect.left-12, FONTLITTLE);
}

// One of them is looked at for each picture of the game: large levels need some time.

void VersionsDraw(CPixmap* pPixmap, CDecor* pDecor, RECT head, RECT foot)
{
	char	text[200];
	int		i, over = SideGetOver(HIT_ROW);

	if ( g_nbRow == 0 )  return;
	for ( i=0 ; i<g_nbRow && g_row[i].bKnown ; i++ );
	if ( i < g_nbRow )  CountRow(&g_row[i]);
	if ( over == -1 && g_picture == -1 )  over = 0;
	if ( over != -1 && over != g_picture )  MakePicture(pDecor, over);
	head.bottom -= 6;
	pPixmap->FillPart(head, RGB(92, 84, 68));
	InflateRect(&head, -1, -1);
	pPixmap->FillPart(head, RGB(30, 27, 22));
	if ( g_pictureDim.x != 0 )  pPixmap->ThumbDraw(THUMBSIDE, POINT((head.left+head.right-g_pictureDim.x)/2, (head.top+head.bottom-g_pictureDim.y)/2));
	LoadString(TX_VERSIONSFOOT, text, sizeof(text));
	foot.top += 4;
	SideDrawLines(pPixmap, foot, text, FONTLITTLE, 2);
}
