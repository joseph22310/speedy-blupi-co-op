// Record.cpp
//

#include <windows.h>
#include <direct.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "record.h"
#include "replay.h"
#include "settings.h"
#include "solo.h"

#pragma comment(lib, "shell32.lib")

// Not in the original, see record.h.

#define RECORDFOLDER	"data\\records"
#define RECORDEND		".rec"
#define STATFILE		"data\\stats.def"
#define RECORDMAGIC		0x31434552		// "REC1"
#define PARTMAGIC		0x54524150		// "PART"
#define RECORDVERSION	1				// another number: the older files can't be played any more
#define RECORDSOLO		2				// the same for those of one player: version 1.3 doesn't know them
#define RECORDWAIT		200				// steps: so long, all waits until it is packed. The messages of the others are never that late
#define RECORDMIN		100				// steps: a game that is shorter is not kept
#define MAXPART			1000
#define MAXPARTSTEP		2000000			// more than a day
#define MAXPARTSIZE		0x8000000

/////////////////////////////////////////////////////////////////////////////
// The statistics

static const char* const g_statName[STAT_MAX] =
{
	"Steps=", "Games=", "Levels=", "LevelsWon=", "Battles=", "BattlesWon=", "Chests=", "ChestsAll=", "ChestsTotal=", "Keys=",
	"LivesFound=", "Way=", "Vehicles=", "Shots=", "Bombs=", "Emotes=", "Chats=", "Revived=", "Died=", "DiedBomb=", "DiedLava=", "DiedWater=",
	"DiedSlime=", "DiedSaw=", "DiedElectro=", "DiedFan=", "DiedFall=", "DiedBulldozer=", "DiedFish=", "DiedBird=", "DiedCreature=",
	"DiedShot="
};

static int		g_part[STAT_MAX];		// of the level that runs
static BOOL		g_bPart = FALSE;		// does one run?
static int		g_partChests, g_partTotal;
static int		g_died;					// what it was, or -1

static void ReadStats(__int64* pStat)
{
	FILE*	file = fopen(STATFILE, "rb");
	char	buffer[4000], name[40];
	char*	pText;
	int		i, nb;

	for (i = 0; i < STAT_MAX; i++) pStat[i] = 0;
	if (file == NULL) return;
	buffer[0] = '\n'; // each name is at the beginning of a line
	nb = 1 + fread(buffer + 1, 1, sizeof(buffer) - 2, file);
	buffer[nb] = 0;
	fclose(file);
	for (i = 0; i < STAT_MAX; i++)
	{
		sprintf(name, "\n%s", g_statName[i]);
		pText = strstr(buffer, name);
		if (pText != NULL) pStat[i] = max(_atoi64(pText + strlen(name)), 0);
	}
}

// The game can run several times in the same folder: so what is new is added to what is in the file now.

static void AddStats()
{
	__int64	stat[STAT_MAX];
	FILE*	file;
	int		i;

	ReadStats(stat);
	file = fopen(STATFILE, "wb");
	if (file == NULL) return;
	for (i = 0; i < STAT_MAX; i++) fprintf(file, "%s%I64d\r\n", g_statName[i], stat[i] + g_part[i]);
	fclose(file);
}

const int* RecordGetStats()
{
	static int	result[STAT_MAX];
	__int64		stat[STAT_MAX];
	int			i;

	ReadStats(stat);
	for (i = 0; i < STAT_MAX; i++) result[i] = (int)min(stat[i], (__int64)0x7fffffff);
	return result;
}

void RecordCount(int stat, int nb)
{
	if (g_bPart) g_part[stat] += nb;
}

void RecordChests(int nb, int total)
{
	g_partChests = nb;
	g_partTotal = total;
}

void RecordDied(int stat)
{
	g_died = stat;
}

void RecordLost()
{
	RecordCount(STAT_DIED);
	if (g_died != -1) RecordCount(g_died);
	g_died = -1;
}

/////////////////////////////////////////////////////////////////////////////
// What waits until it is packed

typedef struct
{
	int			step;			// when it is given to the level
	int			player;			// of a place, or -1 for a message
	CoopSample	sample;
	BYTE*		pData;
	int			size;
}
Item;

static Item*	g_pItem = NULL;		// in the order of their steps
static int		g_nbItem = 0;
static int		g_maxItem = 0;

static char		g_path[MAX_PATH];
static BOOL		g_bFile = FALSE;	// is there a file for this game?
static BOOL		g_bGame = FALSE;
static BOOL		g_bSolo = FALSE;	// is it a game of one player?
static RecordHead	g_head;
static RecordPart	g_partHead;
static BOOL		g_bPack = FALSE;	// is this level recorded?
static BOOL		g_bArea;
static int		g_step;				// how far the level is
static int		g_stepPack;			// everything before it is packed
static int		g_self;
static int		g_view;
static int		g_viewStep;
static int		g_lastX, g_lastY;
static BOOL		g_bLast;

static void FreeItems()
{
	int		i;

	for (i = 0; i < g_nbItem; i++)
	{
		if (g_pItem[i].pData != NULL) free(g_pItem[i].pData);
	}
	if (g_pItem != NULL) free(g_pItem);
	g_pItem = NULL;
	g_nbItem = g_maxItem = 0;
}

// Not enough memory: the game goes on without it.

static void StopPack()
{
	int		size;

	free(PackEnd(&size));
	FreeItems();
	g_bPack = FALSE;
}

static Item* AddItem(int step)
{
	Item*	pItem;
	int		i;

	if (!g_bPack) return NULL;
	if (g_nbItem == g_maxItem)
	{
		pItem = (Item*)realloc(g_pItem, (g_maxItem + 500) * sizeof(Item));
		if (pItem == NULL)
		{
			StopPack();
			return NULL;
		}
		g_pItem = pItem;
		g_maxItem += 500;
	}
	step = max(step, g_stepPack);
	for (i = g_nbItem; i > 0 && g_pItem[i - 1].step > step; i--);
	memmove(&g_pItem[i + 1], &g_pItem[i], (g_nbItem - i) * sizeof(Item));
	g_nbItem++;
	ZeroMemory(&g_pItem[i], sizeof(Item));
	g_pItem[i].step = step;
	g_pItem[i].player = -1;
	return &g_pItem[i];
}

// All that belongs to this step: first the messages, then the places.

static void PackItems(Item* pItem, int nb)
{
	CoopSample	sample[MAXCOOP];
	BYTE		player[MAXCOOP];
	int			i, j, n;

	PackStep(pItem[0].step);
	for (i = 0; i < nb; i++)
	{
		if (pItem[i].player != -1) continue;
		PackMessage(pItem[i].pData, pItem[i].size);
		free(pItem[i].pData);
		pItem[i].pData = NULL;
	}
	do
	{
		for (i = n = 0; i < nb; i++)
		{
			if (pItem[i].player == -1) continue;
			for (j = 0; j < n && player[j] != pItem[i].player; j++);
			if (j < n) continue; // the next one of the same player comes behind all these
			player[n] = (BYTE)pItem[i].player;
			sample[n++] = pItem[i].sample;
			pItem[i].player = -1;
		}
		if (n > 0) PackPlaces(n, player, sample);
	}
	while (n > 0);
}

static void PackUntil(int step)
{
	int		i = 0, nb;

	while (i < g_nbItem && g_pItem[i].step <= step)
	{
		for (nb = 1; i + nb < g_nbItem && g_pItem[i + nb].step == g_pItem[i].step; nb++);
		PackItems(&g_pItem[i], nb);
		i += nb;
	}
	if (i > 0)
	{
		g_nbItem -= i;
		memmove(&g_pItem[0], &g_pItem[i], g_nbItem * sizeof(Item));
	}
	g_stepPack = max(g_stepPack, step + 1);
}

/////////////////////////////////////////////////////////////////////////////
// The file

static void BeginGame(int kind, int self)
{
	SYSTEMTIME	time;

	if (g_bGame && g_bSolo == (kind == RECORD_SOLO)) return;
	RecordClose();
	g_bSolo = (kind == RECORD_SOLO);

	ZeroMemory(&g_head, sizeof(g_head));
	GetLocalTime(&time);
	g_head.magic = RECORDMAGIC;
	g_head.version = g_bSolo ? RECORDSOLO : RECORDVERSION;
	g_head.sizeHead = sizeof(RecordHead);
	g_head.size = sizeof(RecordHead);
	g_head.year = time.wYear;
	g_head.month = time.wMonth;
	g_head.day = time.wDay;
	g_head.hour = time.wHour;
	g_head.minute = time.wMinute;
	g_head.kind = (BYTE)kind;
	g_head.self = (BYTE)self;
	g_head.stat[STAT_GAMES] = 1;
	sprintf(g_path, "%s\\%04d-%02d-%02d %02d-%02d-%02d", RECORDFOLDER, time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
	g_bFile = FALSE;
	g_bGame = TRUE;
	g_part[STAT_GAMES] = 1;
}

// Two copies of the game can begin in the same second.

static FILE* CreateRecord()
{
	char	path[MAX_PATH];
	HANDLE	file;
	int		i;

	_mkdir(RECORDFOLDER);
	for (i = 1; i < 20; i++)
	{
		if (i == 1) sprintf(path, "%s%s", g_path, RECORDEND);
		else sprintf(path, "%s (%d)%s", g_path, i, RECORDEND);
		file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (file == INVALID_HANDLE_VALUE) continue;
		CloseHandle(file);
		strcpy(g_path, path);
		return fopen(path, "r+b");
	}
	return NULL;
}

// First the level, then the head: until then, the file is still like before.

static void WritePart(const BYTE* pData)
{
	FILE*	file = g_bFile ? fopen(g_path, "r+b") : CreateRecord();
	BOOL	bOK;
	int		size = g_head.size;

	if (file == NULL) return;
	g_bFile = TRUE;
	bOK = (size != sizeof(RecordHead) || fwrite(&g_head, sizeof(g_head), 1, file) == 1);
	bOK = bOK && fseek(file, size, SEEK_SET) == 0;
	bOK = bOK && fwrite(&g_partHead, sizeof(g_partHead), 1, file) == 1;
	bOK = bOK && fwrite(pData, 1, g_partHead.size, file) == (size_t)g_partHead.size;
	bOK = bOK && fflush(file) == 0;
	if (bOK)
	{
		g_head.size += sizeof(g_partHead) + g_partHead.size;
		bOK = (fseek(file, 0, SEEK_SET) == 0 && fwrite(&g_head, sizeof(g_head), 1, file) == 1);
	}
	fclose(file);
}

BOOL RecordIsOn()
{
	return GetSetting(SET_RECORD) != 0;
}

static void BeginPart(int kind, int game, int mission, BOOL bArea, int step, int self)
{
	RecordEnd();
	ZeroMemory(g_part, sizeof(g_part));
	BeginGame(kind, self);
	g_bPart = TRUE;
	g_bArea = bArea;
	g_partChests = g_partTotal = 0;
	g_died = -1;
	g_step = g_stepPack = step;
	g_self = self;
	g_view = -2;
	g_bLast = FALSE;

	ZeroMemory(&g_partHead, sizeof(g_partHead));
	g_partHead.magic = PARTMAGIC;
	g_partHead.first = step;
	g_partHead.game = (BYTE)game;
	g_partHead.kind = (BYTE)kind;
	g_partHead.mission = (short)mission;
}

void RecordBegin(const BYTE* pLevel, int size, BOOL bBattle, int game, int mission, BOOL bArea, int step, int self)
{
	BeginPart(bBattle ? RECORD_BATTLE : RECORD_COOP, game, mission, bArea, step, self);
	if (size >= sizeof(DescFile)) memcpy(g_partHead.title, ((const DescFile*)pLevel)->name, sizeof(g_partHead.title) - 1);

	g_bPack = (RecordIsOn() && PackBegin());
	if (g_bPack) PackLevel(pLevel, size);
}

BOOL RecordBeginSolo(int game, int mission, BOOL bArea, const char* pTitle, const char* pName, int look)
{
	BeginPart(RECORD_SOLO, game, mission, bArea, 0, 0);
	strncpy(g_partHead.title, pTitle, sizeof(g_partHead.title) - 1);
	RecordPlayer(0, pName, look);
	g_bPack = (RecordIsOn() && PackBegin());
	return g_bPack;
}

BOOL RecordStepSolo()
{
	if (!g_bPart) return FALSE;
	RecordStep(g_step + 1);
	if (g_bPack && g_step >= MAXPARTSTEP) StopPack();
	return g_bPack;
}

void RecordCloseSolo()
{
	if (g_bGame && g_bSolo) RecordClose();
}

void RecordPlayer(int player, const char* pName, int look)
{
	if (!g_bPart || player < 0 || player >= MAXCOOP) return;
	g_head.bPresent[player] = TRUE;
	g_head.look[player] = (BYTE)look;
	strncpy(g_head.name[player], pName, COOP_NAME);
}

void RecordMessage(const void* pData, int size, int step)
{
	Item*	pItem;
	BYTE*	pCopy;

	if (!g_bPack) return;
	if (step < 0) // before the level begins
	{
		PackMessage(pData, size);
		return;
	}
	pCopy = (BYTE*)malloc(size);
	pItem = (pCopy != NULL) ? AddItem(step) : NULL;
	if (pItem == NULL)
	{
		if (pCopy != NULL) free(pCopy);
		return;
	}
	memcpy(pCopy, pData, size);
	pItem->pData = pCopy;
	pItem->size = size;
}

void RecordSample(int player, const CoopSample* pSample)
{
	Item*	pItem;
	int		dx, dy;

	if (!g_bPart) return;
	if (player == g_self)
	{
		dx = abs(pSample->x - g_lastX);
		dy = abs(pSample->y - g_lastY);
		if (g_bLast && dx < DIMOBJX && dy < DIMOBJY) RecordCount(STAT_WAY, max(dx, dy)); // not through a teleporter
		g_lastX = pSample->x;
		g_lastY = pSample->y;
		g_bLast = TRUE;
	}
	pItem = AddItem(pSample->time - RECORDLEAD);
	if (pItem == NULL) return;
	pItem->player = player;
	pItem->sample = *pSample;
}

void RecordView(int player, BOOL bBegin)
{
	BYTE	view[2] = { REPLAY_VIEW, (BYTE)player };

	// From time to time it is said again: when somebody is out for a moment, a recording could look at another one instead.
	if (player < 0 || (player == g_view && g_step < g_viewStep + 100)) return;
	g_view = player;
	g_viewStep = g_step;
	RecordMessage(view, sizeof(view), bBegin ? -1 : g_step);
}

void RecordStep(int step)
{
	if (!g_bPart) return;
	g_step = step;
	RecordCount(STAT_TIME);
	if (g_bPack) PackUntil(step - RECORDWAIT);
}

// A level of one player has its sum behind it: a file that is damaged would show something, but not what has happened.

static BYTE* AddSum(BYTE* pData, int* pSize)
{
	DWORD	sum = ReplaySum(pData, *pSize);
	BYTE*	pNew = (BYTE*)realloc(pData, *pSize + sizeof(sum));

	if (pNew == NULL)
	{
		free(pData);
		return NULL;
	}
	memcpy(pNew + *pSize, &sum, sizeof(sum));
	*pSize += sizeof(sum);
	return pNew;
}

void RecordEnd()
{
	BYTE*	pData;
	int		i, size;
	BOOL	bKeep;

	if (!g_bPart) return;
	if (g_partHead.kind != RECORD_BATTLE)
	{
		RecordCount(STAT_CHESTSALL, g_partChests);
		RecordCount(STAT_CHESTSTOTAL, g_partTotal);
	}
	g_bPart = FALSE;
	AddStats();
	for (i = 0; i < STAT_MAX; i++)
	{
		if (i != STAT_GAMES) g_head.stat[i] += g_part[i];
	}
	if (!g_bPack) return;

	PackUntil(g_step);
	pData = PackEnd(&size);
	if (g_bSolo && pData != NULL) pData = AddSum(pData, &size);
	FreeItems();
	g_bPack = FALSE;
	bKeep = (pData != NULL && (g_bFile || g_step - g_partHead.first >= RECORDMIN));
	if (bKeep)
	{
		g_partHead.size = size;
		g_partHead.last = g_step;
		g_head.steps += g_partHead.last - g_partHead.first;
		g_head.nbLevel++;
		g_head.game = g_partHead.game;
		if (!g_bArea) g_head.nbReal++;
		if (!g_bArea || g_head.nbReal == 0)
		{
			g_head.mission = g_partHead.mission;
			memcpy(g_head.title, g_partHead.title, sizeof(g_head.title));
		}
		WritePart(pData);
	}
	if (pData != NULL) free(pData);
}

void RecordClose()
{
	RecordEnd();
	g_bGame = g_bFile = FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// The list

typedef struct
{
	char		path[MAX_PATH];
	int			size;
	BOOL		bOK;
	RecordHead	head;
}
RecordFile;

static RecordFile*	g_pFile = NULL;
static int			g_nbFile = 0;

// Whatever is in the file: the texts have an end, and the numbers are possible.

static BOOL CheckHead(RecordHead* pHead, int size)
{
	int		i;

	if (pHead->magic != RECORDMAGIC || pHead->version != ((pHead->kind == RECORD_SOLO) ? RECORDSOLO : RECORDVERSION) || pHead->sizeHead != sizeof(RecordHead)) return FALSE;
	if (pHead->size < sizeof(RecordHead) || pHead->size > size || pHead->self >= MAXCOOP) return FALSE;
	if (pHead->steps < 0 || pHead->nbLevel < 0 || pHead->nbReal < 0) return FALSE;
	pHead->title[sizeof(pHead->title) - 1] = 0;
	pHead->month = min(max(pHead->month, 1), 12);
	for (i = 0; i < MAXCOOP; i++)
	{
		pHead->name[i][COOP_NAME] = 0;
		pHead->look[i] = min(pHead->look[i], MAXCOLOR - 1);
	}
	for (i = 0; i < NBSTATFILE; i++) pHead->stat[i] = max(pHead->stat[i], 0);
	return TRUE;
}

static int CompareFile(const void* p1, const void* p2)
{
	return strcmp(((const RecordFile*)p2)->path, ((const RecordFile*)p1)->path); // the name begins with the date
}

int RecordFind()
{
	WIN32_FIND_DATAA	find;
	HANDLE		hFind;
	RecordFile*	pFile;
	FILE*		file;

	if (g_pFile != NULL) free(g_pFile);
	g_pFile = NULL;
	g_nbFile = 0;
	hFind = FindFirstFileA(RECORDFOLDER "\\*" RECORDEND, &find);
	if (hFind == INVALID_HANDLE_VALUE) return 0;
	do
	{
		if (find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		if (strlen(find.cFileName) + sizeof(RECORDFOLDER) + 1 > MAX_PATH) continue;
		pFile = (RecordFile*)realloc(g_pFile, (g_nbFile + 1) * sizeof(RecordFile));
		if (pFile == NULL) break;
		g_pFile = pFile;
		pFile = &g_pFile[g_nbFile++];
		ZeroMemory(pFile, sizeof(RecordFile));
		sprintf(pFile->path, "%s\\%s", RECORDFOLDER, find.cFileName);
		pFile->size = (find.nFileSizeHigh != 0) ? 0x7fffffff : (int)min(find.nFileSizeLow, 0x7fffffffUL);
		file = fopen(pFile->path, "rb");
		if (file == NULL) continue;
		pFile->bOK = (fread(&pFile->head, sizeof(RecordHead), 1, file) == 1 && CheckHead(&pFile->head, pFile->size));
		fclose(file);
	}
	while (FindNextFileA(hFind, &find));
	FindClose(hFind);
	qsort(g_pFile, g_nbFile, sizeof(RecordFile), CompareFile);
	return g_nbFile;
}

const RecordHead* RecordGetHead(int index)
{
	return (index >= 0 && index < g_nbFile && g_pFile[index].bOK) ? &g_pFile[index].head : NULL;
}

int RecordGetSize(int index)
{
	return (index >= 0 && index < g_nbFile) ? g_pFile[index].size : 0;
}

double RecordGetAllSize()
{
	double	size = 0;
	int		i;

	for (i = 0; i < g_nbFile; i++) size += g_pFile[i].size;
	return size;
}

BOOL RecordDelete(int index)
{
	SHFILEOPSTRUCTW	op;
	WCHAR			path[MAX_PATH], from[MAX_PATH + 2];
	DWORD			lg;

	if (index < 0 || index >= g_nbFile) return FALSE;
	if (MultiByteToWideChar(CP_ACP, 0, g_pFile[index].path, -1, path, MAX_PATH) == 0) return FALSE;
	ZeroMemory(from, sizeof(from)); // it needs two zeros at the end
	lg = GetFullPathNameW(path, MAX_PATH, from, NULL);
	if (lg == 0 || lg >= MAX_PATH) return FALSE;
	ZeroMemory(&op, sizeof(op));
	op.wFunc = FO_DELETE;
	op.pFrom = from;
	op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
	return SHFileOperationW(&op) == 0 && !op.fAnyOperationsAborted;
}

/////////////////////////////////////////////////////////////////////////////
// The one that is shown

static RecordFile	g_open;
static BOOL			g_bOpen = FALSE;
static RecordPart*	g_pPart = NULL;
static int*			g_pPlace = NULL;		// where they are in the file
static int			g_nbPart = 0;

void RecordShut()
{
	if (g_pPart != NULL) free(g_pPart);
	if (g_pPlace != NULL) free(g_pPlace);
	g_pPart = NULL;
	g_pPlace = NULL;
	g_nbPart = 0;
	g_bOpen = FALSE;
}

BOOL RecordOpen(int index)
{
	RecordPart	part;
	FILE*		file;
	int			pos;

	RecordShut();
	if (RecordGetHead(index) == NULL) return FALSE;
	g_open = g_pFile[index];
	file = fopen(g_open.path, "rb");
	if (file == NULL) return FALSE;
	g_pPart = (RecordPart*)malloc(MAXPART * sizeof(RecordPart));
	g_pPlace = (int*)malloc(MAXPART * sizeof(int));
	for (pos = sizeof(RecordHead); g_pPart != NULL && g_pPlace != NULL && g_nbPart < MAXPART; pos += part.size)
	{
		if (pos > g_open.head.size - (int)sizeof(part)) break;
		if (fseek(file, pos, SEEK_SET) != 0 || fread(&part, sizeof(part), 1, file) != 1) break;
		pos += sizeof(part);
		if (part.magic != PARTMAGIC || part.size <= 0 || part.size > MAXPARTSIZE || part.size > g_open.head.size - pos) break;
		if ((part.kind == RECORD_SOLO) != (g_open.head.kind == RECORD_SOLO) || (part.kind == RECORD_SOLO && part.first != 0)) break;
		if (part.first < 0 || part.last <= part.first || part.last > 0x3fffffff || part.last - part.first > MAXPARTSTEP) break;
		part.title[sizeof(part.title) - 1] = 0;
		g_pPart[g_nbPart] = part;
		g_pPlace[g_nbPart++] = pos;
	}
	fclose(file);
	g_bOpen = (g_nbPart > 0);
	if (!g_bOpen) RecordShut();
	return g_bOpen;
}

BOOL RecordIsOpen()
{
	return g_bOpen;
}

const RecordHead* RecordGetOpen()
{
	return &g_open.head;
}

int RecordGetNbPart()
{
	return g_nbPart;
}

const RecordPart* RecordGetPart(int part)
{
	return &g_pPart[part];
}

static BYTE* ReadPart(int part)
{
	FILE*	file;
	BYTE*	pData;
	BOOL	bOK;
	int		size;

	if (part < 0 || part >= g_nbPart) return NULL;
	pData = (BYTE*)malloc(g_pPart[part].size);
	if (pData == NULL) return NULL;
	file = fopen(g_open.path, "rb");
	bOK = (file != NULL && fseek(file, g_pPlace[part], SEEK_SET) == 0 && fread(pData, 1, g_pPart[part].size, file) == (size_t)g_pPart[part].size);
	if (file != NULL) fclose(file);
	if (bOK && g_pPart[part].kind == RECORD_SOLO)
	{
		size = g_pPart[part].size - sizeof(DWORD);
		bOK = (size > 0 && ReplaySum(pData, size) == *(DWORD*)(pData + size));
	}
	if (bOK) return pData;
	free(pData);
	return NULL;
}

BOOL RecordLoad(int part)
{
	BYTE*	pData = ReadPart(part);

	if (pData == NULL) return FALSE;
	if (g_pPart[part].kind != RECORD_SOLO) return ReplayOpenLevel(pData, g_pPart[part].size, g_pPart[part].last);
	return SoloOpen(pData, g_pPart[part].size - sizeof(DWORD), g_pPart[part].last);
}

BYTE* RecordGetLevel(int part, int* pSize, BOOL* pbMayKeep)
{
	BYTE*	pData = ReadPart(part);
	BYTE*	pLevel = NULL;
	const BYTE*	pReplay;

	*pbMayKeep = TRUE;
	if (pData == NULL) return NULL;
	if (g_pPart[part].kind == RECORD_SOLO)
	{
		pLevel = SoloReadLevel(pData, g_pPart[part].size - sizeof(DWORD), pSize);
		free(pData);
		return pLevel;
	}
	if (!ReplayOpenLevel(pData, g_pPart[part].size, g_pPart[part].last)) return NULL;
	pReplay = ReplayGetLevel(pSize);
	pLevel = (BYTE*)malloc(*pSize);
	if (pLevel != NULL) memcpy(pLevel, pReplay, *pSize);
	if (g_open.head.self != 0) *pbMayKeep = CoopReplayMayKeep(); // the host is number 0
	ReplayClose();
	return pLevel;
}
