// LevelInfo.cpp
//

#include <windows.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "folders.h"
#include "game.h"
#include "hub.h"
#include "hubgame.h"
#include "levels.h"
#include "misc.h"

// Not in the original: what the program knows about the files of the player's own levels. There can be thousands of them, so
// they are only read again if they have changed.
//
// Who has made a level is in its file (LEVELMAKER). It gets there when he exports it, or when somebody keeps it who plays with
// him: the name for online play (see CEvent::GetNetName). If it has one already, that stays. The original and older versions
// don't look at it.

#define MAKER_MAGIC		0x656B614D

struct LevelMaker				// in DescFile, from LEVELMAKER on
{
	DWORD	magic;
	char	name[COOP_NAME + 1];
};

struct Known
{
	DWORD		size;
	FILETIME	time;
	int			kind;			// or -1: not yet, like the next ones
	BOOL		bHub;
	char		title[100];
	char		maker[COOP_NAME + 1];
	BOOL		bInfo;
	LevelInfo	info;
};

static std::map<int, Known>	g_known;

/////////////////////////////////////////////////////////////////////////////

// Without what doesn't belong to a name. Returns how many letters it has.

static int CopyMaker(char* pDest, const char* pName)
{
	int		lg = 0;

	while (*pName == ' ') pName++;
	for (; lg < COOP_NAME && (BYTE)pName[lg] >= ' ' && pName[lg] != 127; lg++) pDest[lg] = pName[lg];
	while (lg > 0 && pDest[lg - 1] == ' ') lg--;
	ZeroMemory(pDest + lg, COOP_NAME + 1 - lg);
	return lg;
}

// pLevel: at least a DescFile. pName: COOP_NAME + 1 letters.

BOOL LevelGetMaker(const void* pLevel, char* pName)
{
	LevelMaker	maker;

	memcpy(&maker, &((const DescFile*)pLevel)->LEVELMAKER, sizeof(maker));
	maker.name[COOP_NAME] = 0;
	return CopyMaker(pName, (maker.magic == MAKER_MAGIC) ? maker.name : "") > 0;
}

// An empty name takes it away.

void LevelSetMaker(void* pLevel, const char* pName)
{
	LevelMaker	maker;

	ZeroMemory(&maker, sizeof(maker));
	if (CopyMaker(maker.name, pName) > 0) maker.magic = MAKER_MAGIC;
	memcpy(&((DescFile*)pLevel)->LEVELMAKER, &maker, sizeof(maker));
}

// For a file, unless there is a name in it.

BOOL LevelPutMaker(const char* pPath, const char* pName)
{
	DescFile	desc;
	char		old[COOP_NAME + 1];
	FILE*		file = fopen(pPath, "r+b");
	BOOL		bOK;

	if (file == NULL) return FALSE;
	bOK = (fread(&desc, sizeof(desc), 1, file) == 1);
	if (bOK && !LevelGetMaker(&desc, old))
	{
		LevelSetMaker(&desc, pName);
		bOK = (fseek(file, 0, SEEK_SET) == 0 && fwrite(&desc, sizeof(desc), 1, file) == 1);
	}
	if (fclose(file) != 0) bOK = FALSE;
	return bOK;
}

/////////////////////////////////////////////////////////////////////////////

// The same level with another title, another number or another maker has the same mark. The levels behind its doors are not a part
// of it either: somebody who imports them has other numbers for them.

ULONGLONG LevelGetMark(const void* pLevel, int size)
{
	const BYTE*		p = (const BYTE*)pLevel;
	const DescFile*	pDesc = (const DescFile*)pLevel;
	const int		title = (const BYTE*)pDesc->name - p, number = (const BYTE*)&pDesc->LEVELNUMBER - p, maker = (const BYTE*)&pDesc->LEVELMAKER - p;
	ULONGLONG		mark = 14695981039346656037ULL;		// FNV-1a
	const int		place = (const BYTE*)&pDesc->LEVELPLACE - p;
	BYTE*			pCopy = NULL;
	int				i;

	if (size >= (int)sizeof(DescFile) && pDesc->LEVELHUB != 0) pCopy = (BYTE*)malloc(size);
	if (pCopy != NULL)
	{
		memcpy(pCopy, p, size);
		HubForget(pCopy, size, TRUE);
		p = pCopy;
	}

	for (i = 0; i < size; i++)
	{
		if ((i >= title && i < title + (int)sizeof(pDesc->name)) || (i >= number && i < number + (int)sizeof(DWORD)) ||
			(i >= maker && i < maker + (int)sizeof(LevelMaker))) continue;
		mark = (mark ^ ((i == place || i == place + 1) ? 0 : p[i])) * 1099511628211ULL;
	}
	free(pCopy);
	return mark;
}

static Known* GetKnown(int gamer, const LevelFile* pFile)
{
	Known*	p = &g_known[gamer * (NBCUSTOM + 1) + pFile->number];	// zero if it is new

	if (p->size == pFile->size && CompareFileTime(&p->time, &pFile->time) == 0) return p;
	p->size  = pFile->size;
	p->time  = pFile->time;
	p->kind  = -1;
	p->bInfo = FALSE;
	return p;
}

// Only looks at its beginning.

static Known* ReadBegin(int gamer, const LevelFile* pFile)
{
	static DescFile	desc;
	char	path[MAX_PATH];
	FILE*	file;
	Known*	p = GetKnown(gamer, pFile);
	int		i;

	if (p->kind != -1) return p;
	p->title[0] = p->maker[0] = 0;
	p->bHub = FALSE;
	LevelGetPath(gamer, pFile->number, path);
	file = fopen(path, "rb");
	if (file == NULL) return p;
	p->kind = (fread(&desc, sizeof(desc), 1, file) != 1) ? LEVEL_BAD : IsBattleFile(&desc) ? LEVEL_BATTLE : LEVEL_USUAL;
	fclose(file);
	if (p->kind == LEVEL_BAD) return p;
	LevelGetMaker(&desc, p->maker);
	p->bHub = (desc.LEVELHUB != 0 && p->kind != LEVEL_BATTLE);
	if (desc.majRev < 1 || desc.minRev < 3) return p;	// it has no title, see CDecor::Read
	for (i = 0; i < (int)sizeof(p->title) - 1 && desc.name[i] != 0; i++) p->title[i] = ((BYTE)desc.name[i] < ' ') ? ' ' : desc.name[i];
	p->title[i] = 0;
	return p;
}

int LevelGetKind(int gamer, const LevelFile* pFile)
{
	const Known*	p = ReadBegin(gamer, pFile);

	return (p->kind != -1) ? p->kind : LEVEL_BAD;	// it can be another moment
}

// Has it doors to other levels?

BOOL LevelIsHub(int gamer, const LevelFile* pFile)
{
	return ReadBegin(gamer, pFile)->bHub;
}

BOOL LevelGetNames(int gamer, const LevelFile* pFile, const char** ppTitle, const char** ppMaker)
{
	const Known*	p = ReadBegin(gamer, pFile);

	*ppTitle = p->title;
	*ppMaker = p->maker;
	return p->kind != -1 && p->kind != LEVEL_BAD;
}

// Two files can have the same size and time, so it would not notice that they have changed their places.

void LevelsForget()
{
	g_known.clear();
	HubForget();
}

const LevelInfo* LevelGetInfo(CDecor* pDecor, int gamer, const LevelFile* pFile)
{
	Known*	p = GetKnown(gamer, pFile);
	BYTE*	pLevel;
	int		size;
	BOOL	bOriginal;

	if (p->bInfo) return &p->info;
	ZeroMemory(&p->info, sizeof(p->info));
	pLevel = pDecor->CoopReadLevel(gamer, COOP_CUSTOM + pFile->number, &size, &bOriginal);
	if (pLevel != NULL && CoopCheckLevel(pLevel, size))
	{
		p->info.bGood = TRUE;
		p->info.mark = LevelGetMark(pLevel, size);
		strcpy(p->info.title, ((const DescFile*)pLevel)->name);	// CoopCheckLevel has looked for its end
	}
	free(pLevel);
	p->bInfo = TRUE;
	return &p->info;
}
