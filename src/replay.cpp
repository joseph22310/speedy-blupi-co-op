// Replay.cpp
//

#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "game.h"
#include "replay.h"

// Not in the original, see replay.h.

#define REPLAYTYPE		"DEMO"			// of the resources: their names are the numbers of the levels
#define REPLAYMAGIC		0x31504C52		// "RLP1"
#define MAXDEMOLEVEL	150000

#pragma pack(push, 1)

typedef struct
{
	DWORD	magic;
	DWORD	level;			// ReplaySum of the file of the level
	int		steps;			// how long it is
	int		size;			// of the messages, without the packing
}
ReplayHead;

#pragma pack(pop)

// When they are unpacked, each message has this in front of it.

typedef struct
{
	int		step;
	int		size;
	BOOL	bSure;
}
ReplayMessage;

static BYTE*	g_pReplay = NULL;		// the messages, one after the other
static int		g_replaySize;			// place for them
static int		g_replayEnd;			// how far they are unpacked
static int		g_replayPos;			// the next one
static int		g_replayLead = REPLAYLEAD;
static BOOL		g_bReplayRecord = FALSE;
static BYTE*	g_pReplayData = NULL;	// what is unpacked, if it isn't a resource
static int		g_replaySteps;
static int		g_replayMission = 0;
static BYTE*	g_pReplayLevel = NULL;
static int		g_replayLevelSize;

/////////////////////////////////////////////////////////////////////////////
// Unpacking

#define NBCONTEXT		0x2000
#define CHANCEBITS		12
#define CHANCESPEED		4

static const BYTE*	g_pIn;
static const BYTE*	g_pInEnd;
static DWORD		g_range, g_code;
static WORD*		g_pChance = NULL;

static BYTE InByte()
{
	return (g_pIn < g_pInEnd) ? *g_pIn++ : 0;
}

static int GetBit(WORD* pChance)
{
	DWORD	bound = (g_range >> CHANCEBITS) * *pChance;
	int		bit;

	if (g_code < bound)
	{
		g_range = bound;
		*pChance += ((1 << CHANCEBITS) - *pChance) >> CHANCESPEED;
		bit = 0;
	}
	else
	{
		g_code -= bound;
		g_range -= bound;
		*pChance -= *pChance >> CHANCESPEED;
		bit = 1;
	}
	while (g_range < 0x1000000)
	{
		g_range <<= 8;
		g_code = (g_code << 8) | InByte();
	}
	return bit;
}

static BYTE GetByte(int context)
{
	WORD*	pChance = &g_pChance[(context & (NBCONTEXT - 1)) << 8];
	int		i, node = 1;

	for (i = 0; i < 8; i++) node = node * 2 + GetBit(&pChance[node]);
	return (BYTE)node;
}

// The places of the players (CoopSample) are 16 numbers for each step.

enum { WAY_SAME, WAY_LINE, WAY_ICON };	// how the next number is guessed: like the last one, on the same way, or from the last one

typedef struct
{
	int		offset, size, way;
}
Field;

#define FIELD(name, way)	{ offsetof(CoopSample, name), sizeof(((CoopSample*)0)->name), way }

static const Field g_field[] =
{
	FIELD(time, WAY_LINE), FIELD(x, WAY_LINE), FIELD(y, WAY_LINE), FIELD(icon, WAY_ICON), FIELD(channel, WAY_SAME), FIELD(sec, WAY_SAME),
	FIELD(flags, WAY_SAME), FIELD(lift, WAY_SAME), FIELD(liftX, WAY_LINE), FIELD(liftY, WAY_LINE), FIELD(validX, WAY_SAME), FIELD(validY, WAY_SAME),
	FIELD(crate, WAY_SAME), FIELD(crateX, WAY_LINE), FIELD(lives, WAY_SAME), FIELD(emote, WAY_SAME), FIELD(emoteTime, WAY_LINE),
	FIELD(bodyLeft, WAY_SAME), FIELD(bodyTop, WAY_SAME), FIELD(bodyBottom, WAY_SAME)
};

#define NBFIELD			(sizeof(g_field) / sizeof(g_field[0]))
#define CONTEXTFIELD	0x400		// the ones before are for all the rest

typedef struct
{
	int		value[NBFIELD], before[NBFIELD], rest[NBFIELD];
}
Track;

static void GetSample(Track* pTrack, CoopSample* pSample)
{
	int		i, context, guess, number;

	for (i = 0; i < NBFIELD; i++)
	{
		guess = (g_field[i].way == WAY_SAME) ? pTrack->value[i] : (g_field[i].way == WAY_LINE) ? 2 * pTrack->value[i] - pTrack->before[i] : 0;
		context = CONTEXTFIELD + i * 0x140 + (((g_field[i].way == WAY_ICON) ? pTrack->value[i] : pTrack->rest[i]) & 0xff);
		number = GetByte(context);
		if (g_field[i].size > 1) number |= GetByte(CONTEXTFIELD + i * 0x140 + 0x100 + min(number, 0x3f)) << 8;
		pTrack->rest[i] = number;
		number += guess;
		pTrack->before[i] = pTrack->value[i];
		if (g_field[i].size == 1) pTrack->value[i] = (BYTE)number;
		else if (g_field[i].size == 2) pTrack->value[i] = (short)number;
		else pTrack->value[i] = (short)number;	// the step: no demo is that long
		memcpy((BYTE*)pSample + g_field[i].offset, &pTrack->value[i], g_field[i].size);
	}
}

static BOOL AddMessage(int step, const void* pData, int size, BOOL bSure)
{
	ReplayMessage	head = { step, size, bSure };
	BYTE*			pReplay;

	if (g_replaySize < g_replayEnd + (int)sizeof(head) + size)
	{
		if (!g_bReplayRecord) return FALSE;
		pReplay = (BYTE*)realloc(g_pReplay, g_replaySize * 2 + sizeof(head) + size);
		if (pReplay == NULL) return FALSE;
		g_pReplay = pReplay;
		g_replaySize = g_replaySize * 2 + sizeof(head) + size;
	}
	memcpy(g_pReplay + g_replayEnd, &head, sizeof(head));
	memcpy(g_pReplay + g_replayEnd + sizeof(head), pData, size);
	g_replayEnd += sizeof(head) + size;
	return TRUE;
}

// What follows is one of these. The last two are only in the recordings of the player.

enum { ITEM_END, ITEM_STEP, ITEM_MESSAGE, ITEM_PLACES, ITEM_LONG, ITEM_LEVEL };

static BYTE		g_data[LINK_MAXSURE];
static Track	g_track[MAXCOOP];
static int		g_unpackStep;
static int		g_unpackLast;
static BOOL		g_bUnpackEnd;

static BOOL UnpackBegin(const BYTE* pData, int size)
{
	int		i;

	g_pIn = pData;
	g_pInEnd = pData + size;
	if (g_pChance == NULL) g_pChance = (WORD*)malloc((NBCONTEXT << 8) * sizeof(WORD));
	if (g_pChance == NULL) return FALSE;
	for (i = 0; i < NBCONTEXT << 8; i++) g_pChance[i] = 1 << (CHANCEBITS - 1);
	memset(g_track, 0, sizeof(g_track));
	g_range = 0xffffffff;
	for (i = 0; i < 4; i++) g_code = (g_code << 8) | InByte();
	g_replayEnd = g_replayPos = 0;
	g_unpackStep = -1;
	g_unpackLast = 0;
	g_bUnpackEnd = FALSE;
	return TRUE;
}

// A level is a table of cells with 4 bytes, and then a table of objects. Many cells are like the one before, or like the
// one beside it in the row before.

#define CELLSIZE		4
#define CELLROW			(OLDCELY * CELLSIZE)
#define CONTEXTCELL		0x1D00		// behind those of the places

enum { CELL_NEW, CELL_SAME, CELL_ROW };

static int GetCellContext(int pos, const BYTE* pData)
{
	return CONTEXTCELL + 8 + (pos % CELLSIZE) + ((pos % CELLSIZE == 1) ? 4 + min(pData[pos - 1], 0xbf) : 0);
}

static BYTE* UnpackCells(int size)
{
	int		i, j, way = 0;
	BYTE*	pLevel;

	if (size <= 0 || size > LINK_MAXSURE) return NULL;
	pLevel = (BYTE*)malloc(size + CELLSIZE);
	for (i = 0; i < size && pLevel != NULL; i += CELLSIZE)
	{
		way = GetByte(CONTEXTCELL + (way & 3));
		if (way == CELL_SAME && i >= CELLSIZE) memcpy(pLevel + i, pLevel + i - CELLSIZE, CELLSIZE);
		else if (way == CELL_ROW && i >= CELLROW) memcpy(pLevel + i, pLevel + i - CELLROW, CELLSIZE);
		else if (way == CELL_NEW)
		{
			for (j = 0; j < CELLSIZE; j++) pLevel[i + j] = GetByte(GetCellContext(i + j, pLevel));
		}
		else
		{
			free(pLevel);
			return NULL;
		}
	}
	return pLevel;
}

static BOOL UnpackLevel()
{
	int		i, j, size, way = 0;
	BYTE*	pLevel;

	size = GetByte(4);
	size |= GetByte(5) << 8;
	size |= GetByte(7) << 16;
	if (g_pReplayLevel != NULL) return FALSE;
	g_pReplayLevel = UnpackCells(size);
	if (g_pReplayLevel == NULL) return FALSE;
	g_replayLevelSize = size;
	return TRUE;
}

static BOOL UnpackItem()
{
	CoopSample	sample[MAXCOOP];
	BYTE		player[MAXCOOP];
	int			i, nb, size, item;

	item = GetByte(g_unpackLast);
	g_unpackLast = item & 3;
	switch (item)
	{
	case ITEM_END:
		g_bUnpackEnd = TRUE;
		return TRUE;

	case ITEM_STEP:
		g_unpackStep++;
		return g_pIn < g_pInEnd || !g_bReplayRecord; // otherwise, a file that is not complete would never end

	case ITEM_MESSAGE:
	case ITEM_LONG:
		size = GetByte(4);
		size |= GetByte(5) << 8;
		if (item == ITEM_LONG) size |= GetByte(7) << 16;
		if (size == 0 || size > sizeof(g_data)) return FALSE;
		for (i = 0; i < size; i++) g_data[i] = GetByte(0x100 + min(i, 0x2ff));
		return AddMessage(g_unpackStep, g_data, size, TRUE);

	case ITEM_PLACES:
		nb = GetByte(6);
		if (nb > MAXCOOP) return FALSE;
		for (i = 0; i < nb; i++)
		{
			player[i] = GetByte(8 + i);
			if (player[i] >= MAXCOOP) return FALSE;
			GetSample(&g_track[player[i]], &sample[i]);
			sample[i].time = g_unpackStep + (short)(sample[i].time - g_unpackStep); // only its last two bytes are in it
		}
		size = CoopPackMoves(g_data, g_unpackStep, nb, player, sample);
		return AddMessage(g_unpackStep, g_data, size, FALSE);

	case ITEM_LEVEL:
		return g_bReplayRecord && UnpackLevel();
	}
	return FALSE;
}

// Up to the end of this step. What comes later is unpacked when it is needed.

static BOOL UnpackUntil(int step)
{
	while (!g_bUnpackEnd && g_unpackStep <= step)
	{
		if (UnpackItem()) continue;
		g_bUnpackEnd = TRUE;
		return FALSE;
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Packing

static BYTE*	g_pOut = NULL;
static int		g_outSize, g_outMax;
static BOOL		g_bOutFail;
static WORD*	g_pOutChance = NULL;
static ULONGLONG	g_low;
static DWORD	g_outRange;
static BYTE		g_cache;
static int		g_nbCache;
static Track	g_outTrack[MAXCOOP];
static int		g_packStep;
static int		g_packLast;

static void OutByte(BYTE byte)
{
	BYTE*	pOut;

	if (g_outSize == g_outMax && !g_bOutFail)
	{
		pOut = (BYTE*)realloc(g_pOut, g_outMax * 2 + 0x10000);
		if (pOut == NULL)
		{
			g_bOutFail = TRUE;
			return;
		}
		g_pOut = pOut;
		g_outMax = g_outMax * 2 + 0x10000;
	}
	if (!g_bOutFail) g_pOut[g_outSize++] = byte;
}

// The first byte would always be 0: it is left out (g_outSize begins with -1).

static void OutShift()
{
	int		carry = (int)(g_low >> 32);

	if ((DWORD)g_low < 0xff000000 || carry != 0)
	{
		for (; g_nbCache > 0; g_nbCache--)
		{
			if (g_outSize == -1) g_outSize = 0;
			else OutByte((BYTE)(g_cache + carry));
			g_cache = 0xff;
		}
		g_cache = (BYTE)(g_low >> 24);
	}
	g_nbCache++;
	g_low = (DWORD)g_low << 8;
}

static void PutBit(WORD* pChance, int bit)
{
	DWORD	bound = (g_outRange >> CHANCEBITS) * *pChance;

	if (bit == 0)
	{
		g_outRange = bound;
		*pChance += ((1 << CHANCEBITS) - *pChance) >> CHANCESPEED;
	}
	else
	{
		g_low += bound;
		g_outRange -= bound;
		*pChance -= *pChance >> CHANCESPEED;
	}
	while (g_outRange < 0x1000000)
	{
		g_outRange <<= 8;
		OutShift();
	}
}

static void PutByte(int context, BYTE byte)
{
	WORD*	pChance = &g_pOutChance[(context & (NBCONTEXT - 1)) << 8];
	int		i, bit, node = 1;

	for (i = 7; i >= 0; i--)
	{
		bit = (byte >> i) & 1;
		PutBit(&pChance[node], bit);
		node = node * 2 + bit;
	}
}

static void PutItem(int item)
{
	PutByte(g_packLast, (BYTE)item);
	g_packLast = item & 3;
}

static void PutSample(Track* pTrack, const CoopSample* pSample)
{
	int		i, context, guess, number, value;

	for (i = 0; i < NBFIELD; i++)
	{
		if (g_field[i].size == 1) value = *((const BYTE*)pSample + g_field[i].offset);
		else value = *(const short*)((const BYTE*)pSample + g_field[i].offset); // the last two bytes of the step
		guess = (g_field[i].way == WAY_SAME) ? pTrack->value[i] : (g_field[i].way == WAY_LINE) ? 2 * pTrack->value[i] - pTrack->before[i] : 0;
		number = (value - guess) & ((g_field[i].size == 1) ? 0xff : 0xffff);
		context = CONTEXTFIELD + i * 0x140 + (((g_field[i].way == WAY_ICON) ? pTrack->value[i] : pTrack->rest[i]) & 0xff);
		PutByte(context, (BYTE)number);
		if (g_field[i].size > 1) PutByte(CONTEXTFIELD + i * 0x140 + 0x100 + min(number & 0xff, 0x3f), (BYTE)(number >> 8));
		pTrack->rest[i] = number;
		pTrack->before[i] = pTrack->value[i];
		pTrack->value[i] = value;
	}
}

BOOL PackBegin()
{
	int		i;

	free(PackEnd(&i));
	g_pOutChance = (WORD*)malloc((NBCONTEXT << 8) * sizeof(WORD));
	if (g_pOutChance == NULL) return FALSE;
	for (i = 0; i < NBCONTEXT << 8; i++) g_pOutChance[i] = 1 << (CHANCEBITS - 1);
	memset(g_outTrack, 0, sizeof(g_outTrack));
	g_pOut = NULL;
	g_outSize = -1;
	g_outMax = 0;
	g_bOutFail = FALSE;
	g_low = 0;
	g_outRange = 0xffffffff;
	g_cache = 0;
	g_nbCache = 1;
	g_packStep = -1;
	g_packLast = 0;
	return TRUE;
}

static void PackCells(const BYTE* pLevel, int size)
{
	int		i, j, way = 0;
	BYTE	cell[CELLSIZE];

	for (i = 0; i < size; i += CELLSIZE)
	{
		if (i + CELLSIZE > size) // its last bytes
		{
			PutByte(CONTEXTCELL + (way & 3), CELL_NEW);
			memset(cell, 0, sizeof(cell));
			memcpy(cell, pLevel + i, size - i);
			for (j = 0; j < CELLSIZE; j++) PutByte(GetCellContext(j, cell), cell[j]);
			break;
		}
		j = way;
		way = CELL_NEW;
		if (i >= CELLSIZE && memcmp(pLevel + i, pLevel + i - CELLSIZE, CELLSIZE) == 0) way = CELL_SAME;
		else if (i >= CELLROW && memcmp(pLevel + i, pLevel + i - CELLROW, CELLSIZE) == 0) way = CELL_ROW;
		PutByte(CONTEXTCELL + (j & 3), (BYTE)way);
		for (j = 0; j < CELLSIZE && way == CELL_NEW; j++) PutByte(GetCellContext(i + j, pLevel), pLevel[i + j]);
	}
}

void PackLevel(const BYTE* pLevel, int size)
{
	PutItem(ITEM_LEVEL);
	PutByte(4, (BYTE)size);
	PutByte(5, (BYTE)(size >> 8));
	PutByte(7, (BYTE)(size >> 16));
	PackCells(pLevel, size);
}

void PackStep(int step)
{
	for (; g_packStep < step; g_packStep++) PutItem(ITEM_STEP);
}

void PackMessage(const void* pData, int size)
{
	int		i;

	if (size <= 0 || size > LINK_MAXSURE) return;
	PutItem((size < 0x10000) ? ITEM_MESSAGE : ITEM_LONG);
	PutByte(4, (BYTE)size);
	PutByte(5, (BYTE)(size >> 8));
	if (size >= 0x10000) PutByte(7, (BYTE)(size >> 16));
	for (i = 0; i < size; i++) PutByte(0x100 + min(i, 0x2ff), ((const BYTE*)pData)[i]);
}

void PackPlaces(int nb, const BYTE* pPlayer, const CoopSample* pSample)
{
	int		i;

	PutItem(ITEM_PLACES);
	PutByte(6, (BYTE)nb);
	for (i = 0; i < nb; i++)
	{
		PutByte(8 + i, pPlayer[i]);
		PutSample(&g_outTrack[pPlayer[i]], &pSample[i]);
	}
}

BYTE* PackEnd(int* pSize)
{
	BYTE*	pOut = g_pOut;
	int		i;

	*pSize = 0;
	if (g_pOutChance == NULL) return NULL;
	PutItem(ITEM_END);
	for (i = 0; i < 5; i++) OutShift();
	for (i = 0; i < 8; i++) OutByte(0); // who unpacks it reads a little further than he needs, see ITEM_STEP
	free(g_pOutChance);
	g_pOutChance = NULL;
	pOut = g_pOut;
	g_pOut = NULL;
	if (g_bOutFail && pOut != NULL)
	{
		free(pOut);
		return NULL;
	}
	*pSize = g_outSize;
	return pOut;
}

void PackByte(int context, BYTE byte)
{
	PutByte(context, byte);
}

void PackBlock(const BYTE* pLevel, int size)
{
	PackCells(pLevel, size);
}

BYTE* UnpackBlock(int size)
{
	return UnpackCells(size);
}

BOOL UnpackOpen(const BYTE* pData, int size)
{
	ReplayClose();
	return UnpackBegin(pData, size);
}

BYTE UnpackByte(int context)
{
	return GetByte(context);
}

BOOL UnpackIsOver()
{
	return g_pIn >= g_pInEnd;
}

void UnpackShut()
{
	ReplayClose();
}

/////////////////////////////////////////////////////////////////////////////
// The recording that is shown

DWORD ReplaySum(const BYTE* pData, int size)
{
	DWORD	sum = 0x811C9DC5;
	int		i;

	for (i = 0; i < size; i++) sum = (sum ^ pData[i]) * 0x01000193;
	return sum;
}

static BOOL ReadLevelFile(int mission)
{
	char	path[MAX_PATH];
	FILE*	file;

	GetWorldPath(path, mission);
	file = fopen(path, "rb");
	if (file == NULL) return FALSE;
	g_pReplayLevel = (BYTE*)malloc(MAXDEMOLEVEL);
	g_replayLevelSize = (g_pReplayLevel != NULL) ? fread(g_pReplayLevel, 1, MAXDEMOLEVEL, file) : 0;
	fclose(file);
	return g_replayLevelSize > 0;
}

BOOL ReplayOpen(int mission)
{
	HRSRC		hInfo = FindResourceA(NULL, MAKEINTRESOURCEA(mission), REPLAYTYPE);
	HGLOBAL		hData;
	ReplayHead	head;
	const BYTE*	pData;
	int			size;

	ReplayClose();
	hData = (hInfo != NULL) ? LoadResource(NULL, hInfo) : NULL;
	pData = (hData != NULL) ? (const BYTE*)LockResource(hData) : NULL;
	if (pData == NULL) return FALSE;
	size = SizeofResource(NULL, hInfo);
	if (size < sizeof(head)) return FALSE;
	memcpy(&head, pData, sizeof(head));
	if (head.magic != REPLAYMAGIC || !ReadLevelFile(mission) || ReplaySum(g_pReplayLevel, g_replayLevelSize) != head.level)
	{
		ReplayClose();
		return FALSE;
	}

	g_replaySize = head.size;
	g_pReplay = (BYTE*)malloc(g_replaySize);
	if (g_pReplay == NULL || !UnpackBegin(pData + sizeof(head), size - sizeof(head)) || !UnpackUntil(0x7fffffff))
	{
		ReplayClose();
		return FALSE;
	}
	g_replaySteps = head.steps;
	g_replayMission = mission;
	return TRUE;
}

void ReplayClose()
{
	if (g_pReplay != NULL) free(g_pReplay);
	if (g_pReplayLevel != NULL) free(g_pReplayLevel);
	if (g_pReplayData != NULL) free(g_pReplayData);
	if (g_pChance != NULL) free(g_pChance);
	g_pReplay = g_pReplayLevel = g_pReplayData = NULL;
	g_pChance = NULL;
	g_replayMission = 0;
	g_bReplayRecord = FALSE;
	g_replayLead = REPLAYLEAD;
}

BOOL ReplayOpenLevel(BYTE* pData, int size, int last)
{
	ReplayClose();
	g_pReplayData = pData;
	g_bReplayRecord = TRUE;
	g_replayLead = 0;
	g_replaySize = 0x40000;
	g_pReplay = (BYTE*)malloc(g_replaySize);
	if (g_pReplay == NULL || !UnpackBegin(pData, size) || !UnpackUntil(-1) || g_pReplayLevel == NULL)
	{
		ReplayClose();
		return FALSE;
	}
	g_replaySteps = last;
	g_replayMission = REPLAY_MISSION;
	return TRUE;
}

BOOL ReplayIsRecord()
{
	return g_bReplayRecord;
}

void ReplayRewind()
{
	g_replayPos = 0;
}

BOOL ReplayIsOn()
{
	return g_replayMission != 0;
}

int ReplayGetMission()
{
	return g_replayMission;
}

const BYTE* ReplayGetLevel(int* pSize)
{
	*pSize = g_replayLevelSize;
	return g_pReplayLevel;
}

BOOL ReplayGet(int step, BYTE* pData, int* pSize, BOOL* pbSure)
{
	ReplayMessage	head;

	if (g_pReplay == NULL) return FALSE;
	step = max(step + g_replayLead, -1); // -1: what comes before the first step
	UnpackUntil(step);
	if (g_replayPos + (int)sizeof(head) > g_replayEnd) return FALSE;
	memcpy(&head, g_pReplay + g_replayPos, sizeof(head));
	if (head.step > step || head.size > *pSize) return FALSE;
	memcpy(pData, g_pReplay + g_replayPos + sizeof(head), head.size);
	g_replayPos += sizeof(head) + head.size;
	*pSize = head.size;
	*pbSure = head.bSure;
	return TRUE;
}

BOOL ReplayIsOver(int step)
{
	return step >= g_replaySteps;
}
