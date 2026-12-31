// HubZip.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "coop.h"
#include "decor.h"
#include "def.h"
#include "folders.h"
#include "hub.h"
#include "hubgame.h"
#include "levels.h"
#include "unzip.h"

BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew);	// evcopy.cpp

// Not in the original, see hubgame.h: a hub leaves the game together with all its levels, in one zip file. Each of them tells which
// number it has here (LEVELPLACE), so its doors lead to the right ones again when somebody imports them: see evimport.cpp.

#define ZIPNAME			60			// letters of a title in the name of a file
#define ZIPVERSION		20			// what a program must know to read it
#define ZIPUTF8			0x0800

struct ZipFile
{
	std::vector<BYTE>	data;
	std::vector<BYTE>	list;		// the list of the files, at the end
	int					nb;
};

static void Put2(std::vector<BYTE>* pData, int value)
{
	pData->push_back((BYTE)value);
	pData->push_back((BYTE)(value >> 8));
}

static void Put4(std::vector<BYTE>* pData, DWORD value)
{
	Put2(pData, value & 0xFFFF);
	Put2(pData, value >> 16);
}

static void PutBytes(std::vector<BYTE>* pTo, const void* pFrom, int size)
{
	pTo->insert(pTo->end(), (const BYTE*)pFrom, (const BYTE*)pFrom + size);
}

static void AddFile(ZipFile* pZip, const char* pName, const BYTE* pData, int size)
{
	std::vector<BYTE>	head;
	SYSTEMTIME	time;
	DWORD		packed = size, offset = pZip->data.size();
	BYTE*		pPacked = Deflate(pData, size, &packed);

	if ( pPacked == NULL || packed >= (DWORD)size )
	{
		free(pPacked);
		pPacked = NULL;
		packed  = size;
	}
	GetLocalTime(&time);
	Put2(&head, ZIPVERSION);
	Put2(&head, ZIPUTF8);
	Put2(&head, (pPacked != NULL) ? 8 : 0);
	Put2(&head, time.wHour << 11 | time.wMinute << 5 | time.wSecond / 2);
	Put2(&head, (time.wYear - 1980) << 9 | time.wMonth << 5 | time.wDay);
	Put4(&head, GetZipCrc(pData, size));
	Put4(&head, packed);
	Put4(&head, size);
	Put2(&head, strlen(pName));
	Put2(&head, 0);

	Put4(&pZip->data, 0x04034B50);
	PutBytes(&pZip->data, &head[0], head.size());
	PutBytes(&pZip->data, pName, strlen(pName));
	PutBytes(&pZip->data, (pPacked != NULL) ? pPacked : pData, packed);
	free(pPacked);

	Put4(&pZip->list, 0x02014B50);
	Put2(&pZip->list, ZIPVERSION);
	PutBytes(&pZip->list, &head[0], head.size());
	Put2(&pZip->list, 0);			// no comment
	Put2(&pZip->list, 0);
	Put2(&pZip->list, 0);
	Put4(&pZip->list, 0);
	Put4(&pZip->list, offset);
	PutBytes(&pZip->list, pName, strlen(pName));
	pZip->nb ++;
}

static BOOL WriteZip(ZipFile* pZip, const char* pPath)
{
	DWORD	offset = pZip->data.size(), size = pZip->list.size();

	PutBytes(&pZip->data, &pZip->list[0], size);
	Put4(&pZip->data, 0x06054B50);
	Put4(&pZip->data, 0);
	Put2(&pZip->data, pZip->nb);
	Put2(&pZip->data, pZip->nb);
	Put4(&pZip->data, size);
	Put4(&pZip->data, offset);
	Put2(&pZip->data, 0);
	return WriteWhole(pPath, &pZip->data[0], pZip->data.size(), FALSE);
}

// "3 The old mine.xch": they stay in this order when they are imported.

static void GetFileName(int rank, int level, const char* pTitle, char* pName)
{
	WCHAR	text[200];
	char	name[100];
	int		i, lg;

	if ( pTitle[0] == 0 )  sprintf(name, "Level %d", level);
	else                   lstrcpynA(name, pTitle, ZIPNAME+1);
	for ( i=0 ; name[i] != 0 ; i++ )
	{
		if ( (BYTE)name[i] < ' ' || strchr("\\/:*?\"<>|", name[i]) != NULL )  name[i] = '-';
	}
	lg = _snwprintf(text, 199, L"%d ", rank);
	MultiByteToWideChar(CP_ACP, 0, name, -1, text+lg, 150);
	for ( lg=wcslen(text) ; lg > 0 && (text[lg-1] == ' ' || text[lg-1] == '.') ; lg-- );
	wcscpy(text+lg, L".xch");
	WideCharToMultiByte(CP_UTF8, 0, text, -1, pName, 400, NULL, NULL);
}

// The hub is the first one, then come its levels in the order of their doors. Returns NULL as long as there is one that can't be read.

static BYTE* ReadLevel(int gamer, int level, int* pSize)
{
	char	path[MAX_PATH];
	FILE*	file;
	BYTE*	pData;

	LevelGetPath(gamer, level, path);			// as it is: a large one is packed there
	file = fopen(path, "rb");
	if ( file == NULL )  return NULL;
	fseek(file, 0, SEEK_END);
	*pSize = ftell(file);
	fseek(file, 0, SEEK_SET);
	pData = (*pSize >= (int)sizeof(DescFile) && *pSize <= MAXLEVELFILE) ? (BYTE*)malloc(*pSize) : NULL;
	if ( pData != NULL && fread(pData, *pSize, 1, file) != 1 )
	{
		free(pData);
		pData = NULL;
	}
	fclose(file);
	return pData;
}

int HubGetAll(int gamer, int root, std::vector<int>* pLevel)
{
	std::vector<HubTarget>	target;
	int		i, j;

	pLevel->clear();
	pLevel->push_back(root);
	HubList(gamer, gamer, root, &target);
	for ( i=0 ; i<(int)target.size() ; i++ )
	{
		for ( j=0 ; j<(int)pLevel->size() && (*pLevel)[j] != target[i].level ; j++ );
		if ( j == (int)pLevel->size() )  pLevel->push_back(target[i].level);	// two hubs can have the same level
	}
	return pLevel->size();
}

// pMaker: his name, for those that don't tell who has made them, or NULL.

BOOL HubExport(const char* pPath, int gamer, int root, const char* pMaker, int* pBad)
{
	std::vector<int>	level;
	ZipFile		zip;
	DescFile*	pDesc;
	BYTE*		pData;
	char		title[sizeof(pDesc->name)+1], maker[COOP_NAME+1], name[400];
	int			i, size;

	zip.nb = 0;
	HubGetAll(gamer, root, &level);
	for ( i=0 ; i<(int)level.size() ; i++ )
	{
		pData = ReadLevel(gamer, level[i], &size);
		*pBad = level[i];
		if ( pData == NULL )  return FALSE;		// better than a hub where one is missing
		pDesc = (DescFile*)pData;
		pDesc->LEVELPLACE = (short)level[i];
		LevelSetNumber(pDesc, 0);
		if ( pMaker != NULL && !LevelGetMaker(pDesc, maker) )  LevelSetMaker(pDesc, pMaker);
		memcpy(title, pDesc->name, sizeof(pDesc->name));
		title[(pDesc->majRev == 1 && pDesc->minRev >= 3) ? sizeof(pDesc->name) : 0] = 0;
		GetFileName(i+1, level[i], title, name);
		AddFile(&zip, name, pData, size);
		free(pData);
	}
	*pBad = 0;
	return WriteZip(&zip, pPath);
}
