// Tune.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "tune.h"
#include "unzip.h"

#define TUNE_MAGIC		0x656E7554		// "Tune"
#define MAXKEEP			32				// so many are kept in the memory: those that were used last

typedef struct
{
	DWORD	magic;
	int		packed;			// so many bytes come behind this
	int		size;			// and so many are in it
	DWORD	sum;
	char	name[MAXTUNENAME];
}
TunePart;

typedef struct
{
	int		number;			// or 0: this place is free
	DWORD	used;
	int		size, packed;
	DWORD	sum;
	BYTE*	pData;
	BYTE*	pPacked;
	char	name[MAXTUNENAME];
}
Tune;

static Tune		g_tune[MAXKEEP];
static int		g_number = TUNE_FIRST;
static DWORD	g_used = 0;

static DWORD GetSum(const BYTE* pData, int size)
{
	DWORD	sum = 2166136261u;
	int		i;

	for ( i=0 ; i<size ; i++ )  sum = (sum ^ pData[i])*16777619;
	return sum;
}

static Tune* Find(int tune)
{
	int		i;

	if ( tune < TUNE_FIRST )  return NULL;
	for ( i=0 ; i<MAXKEEP && g_tune[i].number != tune ; i++ );
	if ( i == MAXKEEP )  return NULL;
	g_tune[i].used = ++g_used;
	return &g_tune[i];
}

BOOL TuneIs(int tune)
{
	return Find(tune) != NULL;
}

const BYTE* TuneGet(int tune, int* pSize)
{
	Tune*	p = Find(tune);

	*pSize = (p != NULL) ? p->size : 0;
	return (p != NULL) ? p->pData : NULL;
}

const char* TuneGetName(int tune)
{
	Tune*	p = Find(tune);

	return (p != NULL) ? p->name : "";
}

/////////////////////////////////////////////////////////////////////////////
// MIDI files. They come from anywhere, also from other players. So BASS and Windows only get what is checked here: a head, then
// tracks where each event is whole. All the rest is left out.

static DWORD GetLong(const BYTE* p)
{
	return (DWORD)p[0]<<24 | (DWORD)p[1]<<16 | (DWORD)p[2]<<8 | p[3];
}

static void PutLong(BYTE* p, DWORD value)
{
	p[0] = (BYTE)(value >> 24);
	p[1] = (BYTE)(value >> 16);
	p[2] = (BYTE)(value >> 8);
	p[3] = (BYTE)value;
}

// A number with 7 bits in each byte. Returns FALSE if it doesn't end.

static BOOL GetNumber(const BYTE* pData, int* pPos, int end, int* pNumber)
{
	int		i;

	*pNumber = 0;
	for ( i=0 ; i<4 && *pPos<end ; i++ )
	{
		*pNumber = *pNumber<<7 | (pData[*pPos] & 0x7F);
		if ( (pData[(*pPos)++] & 0x80) == 0 )  return TRUE;
	}
	return FALSE;
}

// Where does the last whole event of this track end? Counts its notes.

static int CheckTrack(const BYTE* pData, int size, int* pNote)
{
	int		pos = 0, good, lg;
	BYTE	status, running = 0;

	while ( TRUE )
	{
		good = pos;
		if ( !GetNumber(pData, &pos, size, &lg) || pos >= size )  return good;
		status = running;
		if ( pData[pos] & 0x80 )  status = pData[pos++];
		if ( status == 0xFF )
		{
			if ( pos >= size || pData[pos++] == 0x2F )  return good;	// the end of the track
			if ( !GetNumber(pData, &pos, size, &lg) || lg > size-pos )  return good;
			pos += lg;
			continue;
		}
		if ( status == 0xF0 || status == 0xF7 )
		{
			if ( !GetNumber(pData, &pos, size, &lg) || lg > size-pos )  return good;
			pos += lg;
			continue;
		}
		if ( status < 0x80 || status >= 0xF0 )  return good;
		running = status;
		lg = (status >= 0xC0 && status < 0xE0) ? 1 : 2;
		if ( lg > size-pos || (pData[pos] & 0x80) || (pData[pos+lg-1] & 0x80) )  return good;
		if ( (status & 0xF0) == 0x90 && pData[pos+1] != 0 )  (*pNote) ++;
		pos += lg;
	}
}

// The time at the end of a track, before "end of track": it can be a pause before the music begins again.

static int GetPause(const BYTE* pData, int size, int good)
{
	int		pos = good, lg;

	if ( !GetNumber(pData, &pos, size, &lg) || size-pos < 2 || pData[pos] != 0xFF || pData[pos+1] != 0x2F )  return 0;
	return pos-good;
}

// Makes a clean one. It must be freed with free. Returns NULL if there is no music in it.

static BYTE* CleanMidi(const BYTE* pData, int size, int* pSize)
{
	static const BYTE	end[3] = { 0xFF, 0x2F, 0x00 };
	BYTE*	pNew;
	int		pos, lg, good, pause, nbTrack = 0, nbNote = 0, format;

	// Some are in a file like a sound: "RIFF", "RMID", "data".
	if ( size > 20 && memcmp(pData, "RIFF", 4) == 0 && memcmp(pData+8, "RMIDdata", 8) == 0 )
	{
		pData += 20;
		size  -= 20;
	}
	if ( size < 14 || memcmp(pData, "MThd", 4) != 0 )  return NULL;
	lg     = (int)min(GetLong(pData+4), (DWORD)size);
	format = pData[8]<<8 | pData[9];
	if ( lg < 6 || format > 1 || (pData[12] == 0 && pData[13] == 0) )  return NULL;
	pNew = (BYTE*)malloc(size+14+(size/8+1)*4);		// each track can become a little longer
	if ( pNew == NULL )  return NULL;
	memcpy(pNew, "MThd\0\0\0\6", 8);
	memcpy(pNew+8, pData+8, 6);
	*pSize = 14;
	for ( pos=8+lg ; pos<=size-8 ; pos+=lg )
	{
		lg   = (int)min(GetLong(pData+pos+4), (DWORD)(size-pos-8));
		pos += 8;
		if ( memcmp(pData+pos-8, "MTrk", 4) != 0 )  continue;
		if ( nbTrack == 0xFFFF || (format == 0 && nbTrack == 1) )  break;
		good  = CheckTrack(pData+pos, lg, &nbNote);
		pause = GetPause(pData+pos, lg, good);
		memcpy(pNew+*pSize, "MTrk", 4);
		PutLong(pNew+*pSize+4, good+max(pause, 1)+sizeof(end));
		*pSize += 8;
		memcpy(pNew+*pSize, pData+pos, good+pause);
		*pSize += good+pause;
		if ( pause == 0 )  pNew[(*pSize)++] = 0;
		memcpy(pNew+*pSize, end, sizeof(end));
		*pSize += sizeof(end);
		nbTrack ++;
	}
	pNew[10] = (BYTE)(nbTrack >> 8);
	pNew[11] = (BYTE)nbTrack;
	if ( nbNote > 0 )  return pNew;
	free(pNew);
	return NULL;
}

/////////////////////////////////////////////////////////////////////////////

static void Free(Tune* p)
{
	free(p->pData);
	free(p->pPacked);
	ZeroMemory(p, sizeof(Tune));
}

// Only letters that can be drawn.

static void SetName(char* pDest, const char* pName)
{
	int		i;

	ZeroMemory(pDest, MAXTUNENAME);
	for ( i=0 ; i<MAXTUNENAME-1 && pName[i] != 0 ; i++ )  pDest[i] = ((BYTE)pName[i] < ' ' || pName[i] == 127) ? ' ' : pName[i];
}

// Keeps a music, and returns its number, or 0.

static int Add(const BYTE* pData, int size, const char* pName)
{
	Tune	tune = { 0 };
	Tune*	p = &g_tune[0];
	DWORD	packed = 0;
	int		i;

	tune.pData = CleanMidi(pData, size, &tune.size);
	if ( tune.pData == NULL )  return 0;
	tune.sum = GetSum(tune.pData, tune.size);
	SetName(tune.name, pName);
	for ( i=0 ; i<MAXKEEP ; i++ )
	{
		if ( g_tune[i].number == 0 || g_tune[i].size != tune.size || g_tune[i].sum != tune.sum || strcmp(g_tune[i].name, tune.name) != 0 )  continue;
		if ( memcmp(g_tune[i].pData, tune.pData, tune.size) != 0 )  continue;
		free(tune.pData);
		g_tune[i].used = ++g_used;
		return g_tune[i].number;
	}
	tune.pPacked = Deflate(tune.pData, tune.size, &packed);
	if ( tune.pPacked == NULL )
	{
		free(tune.pData);
		return 0;
	}
	for ( i=1 ; i<MAXKEEP ; i++ )
	{
		if ( g_tune[i].used < p->used )  p = &g_tune[i];
	}
	Free(p);
	*p = tune;
	p->packed = packed;
	p->used   = ++g_used;
	p->number = g_number++;
	return p->number;
}

BOOL TuneIsFile(const WCHAR* pPath)
{
	const WCHAR*	pEnd = wcsrchr(pPath, L'.');

	return pEnd != NULL && (_wcsicmp(pEnd, L".mid") == 0 || _wcsicmp(pEnd, L".midi") == 0 || _wcsicmp(pEnd, L".rmi") == 0);
}

int TuneReadFile(const WCHAR* pPath, int* pResult)
{
	FILE*	file = _wfopen(pPath, L"rb");
	const WCHAR*	pName;
	WCHAR	name[MAX_PATH] = { 0 };
	char	text[MAX_PATH*2] = "";
	BYTE*	pData;
	int		size = 0, tune = 0;

	*pResult = TUNE_NOFILE;
	if ( file == NULL )  return 0;
	pData = (BYTE*)malloc(MAXTUNE+1);
	if ( pData != NULL )  size = fread(pData, 1, MAXTUNE+1, file);
	fclose(file);
	if ( pData == NULL || size == 0 )
	{
		free(pData);
		return 0;
	}
	*pResult = TUNE_LARGE;
	if ( size <= MAXTUNE )
	{
		for ( pName=pPath+wcslen(pPath) ; pName>pPath && pName[-1] != '\\' && pName[-1] != '/' ; pName-- );
		wcsncpy(name, pName, MAX_PATH-1);
		if ( wcsrchr(name, L'.') != NULL )  *wcsrchr(name, L'.') = 0;
		WideCharToMultiByte(CP_ACP, 0, name, -1, text, sizeof(text)-1, NULL, NULL);
		tune = Add(pData, size, text);
		*pResult = (tune != 0) ? TUNE_OK : TUNE_BAD;
	}
	else if ( memcmp(pData, "MThd", 4) != 0 && memcmp(pData, "RIFF", 4) != 0 )  *pResult = TUNE_BAD;
	free(pData);
	return tune;
}

/////////////////////////////////////////////////////////////////////////////
// The part of a level

int TuneGetSize(int tune)
{
	Tune*	p = Find(tune);

	return (p != NULL) ? sizeof(TunePart)+p->packed : 0;
}

void TuneWrite(void* pPart, int tune)
{
	Tune*		p = Find(tune);
	TunePart	part = { TUNE_MAGIC };

	if ( p == NULL )  return;
	part.packed = p->packed;
	part.size   = p->size;
	part.sum    = p->sum;
	memcpy(part.name, p->name, sizeof(part.name));
	memcpy(pPart, &part, sizeof(part));
	memcpy((BYTE*)pPart+sizeof(part), p->pPacked, p->packed);
}

int TuneCheck(const void* pPart, int size)
{
	TunePart	part;

	if ( size < (int)sizeof(part) )  return 0;
	memcpy(&part, pPart, sizeof(part));
	if ( part.magic != TUNE_MAGIC || part.packed <= 0 || part.packed > size-(int)sizeof(part) )  return 0;
	if ( part.size <= 0 || part.size > 2*MAXTUNE || part.packed > 2*MAXTUNE )  return 0;	// a clean one can be a little longer
	return sizeof(part)+part.packed;
}

int TuneRead(const void* pPart, int size)
{
	TunePart	part;
	BYTE*		pData;
	int			tune = 0;

	if ( TuneCheck(pPart, size) == 0 )  return 0;
	memcpy(&part, pPart, sizeof(part));
	part.name[MAXTUNENAME-1] = 0;
	pData = (BYTE*)malloc(part.size);
	if ( pData == NULL )  return 0;
	if ( Inflate((const BYTE*)pPart+sizeof(part), part.packed, pData, part.size) && GetSum(pData, part.size) == part.sum )  tune = Add(pData, part.size, part.name);
	free(pData);
	return tune;
}
