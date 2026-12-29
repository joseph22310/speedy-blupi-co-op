// MapFile.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "decor.h"
#include "mapfile.h"
#include "pixmap.h"
#include "unzip.h"
#include "view.h"

// Not in the original: writes a whole level into a picture (PNG), as it looks when it begins. CDecor::Build draws it part
// by part, just like it is seen in the game, but the background doesn't move more slowly than the level, so that it fits
// together. What is around the level and has nothing in it is left out.
//
// Each cell has 64 pixels, as in the game. Only if the picture would be too large for most programs, they get smaller.

#define PARTX		512			// so much of what is drawn is taken: near the edges, large things can be missing
#define PARTY		352
#define EDGE		64
#define MAXSIDE		16384
#define MAXPIXEL	110000000
#define AROUND		2			// empty cells around what is there
#define MAPTIME		32			// the moment that it shows: bridges are there then, and nothing is being crushed

extern BOOL		g_bQuiet;			// decor.cpp

BOOL			g_bMap = FALSE;

typedef struct
{
	FILE*	file;
	WCHAR	name[2 * MAX_PATH];
	WCHAR	temp[2 * MAX_PATH];
	RECT	rect;				// the part of the level
	int		y;					// how far it is
	int		part;				// a pixel of the picture has so many of the level, in both directions
	int		dx, dy;				// of the picture
	DWORD*	pStrip;				// PARTY of the level
	BYTE*	pRow;				// the row before the next one
	DWORD	adler;
	BOOL	bBad;
}
Map;

static Map		g_map;

/////////////////////////////////////////////////////////////////////////////
// PNG

static DWORD GetCrc(DWORD crc, const BYTE* pData, int size)
{
	static DWORD	table[256];
	DWORD	c;
	int		i, j;

	if (table[1] == 0)
	{
		for (i = 0; i < 256; i++)
		{
			for (c = i, j = 0; j < 8; j++) c = (c & 1) ? 0xEDB88320 ^ (c >> 1) : c >> 1;
			table[i] = c;
		}
	}
	for (i = 0; i < size; i++) crc = table[(crc ^ pData[i]) & 0xFF] ^ (crc >> 8);
	return crc;
}

static void Put32(BYTE* p, DWORD value)
{
	p[0] = (BYTE)(value >> 24);
	p[1] = (BYTE)(value >> 16);
	p[2] = (BYTE)(value >> 8);
	p[3] = (BYTE)value;
}

static void PutChunk(const char* pType, const BYTE* pData, int size)
{
	BYTE	head[8], end[4];

	Put32(head, size);
	memcpy(head + 4, pType, 4);
	Put32(end, GetCrc(GetCrc(0xFFFFFFFF, head + 4, 4), pData, size) ^ 0xFFFFFFFF);
	if (fwrite(head, 8, 1, g_map.file) != 1) g_map.bBad = TRUE;
	if (size > 0 && fwrite(pData, size, 1, g_map.file) != 1) g_map.bBad = TRUE;
	if (fwrite(end, 4, 1, g_map.file) != 1) g_map.bBad = TRUE;
}

static void PutHead()
{
	static const BYTE	sign[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	BYTE	head[13] = { 0 };

	Put32(head, g_map.dx);
	Put32(head + 4, g_map.dy);
	head[8] = 8;		// bits
	head[9] = 2;		// red, green and blue
	if (fwrite(sign, 8, 1, g_map.file) != 1) g_map.bBad = TRUE;
	PutChunk("IHDR", head, 13);
}

static int GetPaeth(int a, int b, int c)
{
	int		pa = abs(b - c), pb = abs(a - c), pc = abs(a + b - 2 * c);

	return (pa <= pb && pa <= pc) ? a : (pb <= pc) ? b : c;
}

// A row comes as it is, or as the difference to the pixels to the left, above... What gives the smallest numbers is
// what can be packed best.

static void PutRow(const DWORD* pPixel, BYTE* pOut)
{
	static const int	table_kind[] = { 0, 1, 2, 4 };
	int		size = g_map.dx * 3, i, k, a, b, c, kind, value;
	DWORD	sum, best = 0xFFFFFFFF;
	BYTE*	pNow = pOut + 1 + size;			// here is more space, see PutStrip
	BYTE*	pTry = pNow + size;
	BYTE*	pUp = g_map.pRow;

	for (i = 0; i < g_map.dx; i++)
	{
		pNow[3 * i] = (BYTE)(pPixel[i] >> 16);
		pNow[3 * i + 1] = (BYTE)(pPixel[i] >> 8);
		pNow[3 * i + 2] = (BYTE)pPixel[i];
	}
	for (k = 0; k < sizeof(table_kind) / sizeof(table_kind[0]); k++)
	{
		kind = table_kind[k];
		for (i = 0, sum = 0; i < size && sum < best; i++)
		{
			a = (i >= 3) ? pNow[i - 3] : 0;
			b = pUp[i];
			c = (i >= 3) ? pUp[i - 3] : 0;
			value = pNow[i] - ((kind == 0) ? 0 : (kind == 1) ? a : (kind == 2) ? b : GetPaeth(a, b, c));
			pTry[i] = (BYTE)value;
			sum += abs((signed char)value);
		}
		if (sum >= best) continue;
		best = sum;
		pOut[0] = (BYTE)kind;
		memcpy(pOut + 1, pTry, size);
	}
	memcpy(pUp, pNow, size);
}

static void AddSum(const BYTE* pData, int size)
{
	DWORD	a = g_map.adler & 0xFFFF, b = g_map.adler >> 16;
	int		i, n;

	for (; size > 0; size -= n, pData += n)
	{
		n = min(size, 5552);		// so many can't be too much for 32 bits
		for (i = 0; i < n; i++)
		{
			a += pData[i];
			b += a;
		}
		a %= 65521;
		b %= 65521;
	}
	g_map.adler = b << 16 | a;
}

static void PutStrip(int nb)
{
	int		line = 1 + g_map.dx * 3, i;
	BYTE*	pAll = (BYTE*)malloc((nb + 2) * line);
	BYTE*	pPacked = NULL;
	DWORD	size;

	if (pAll != NULL)
	{
		for (i = 0; i < nb; i++) PutRow(g_map.pStrip + i * g_map.dx, pAll + i * line);
		AddSum(pAll, nb * line);
		pPacked = Deflate(pAll, nb * line, &size, FALSE);
	}
	if (pPacked != NULL) PutChunk("IDAT", pPacked, size);
	else g_map.bBad = TRUE;
	free(pPacked);
	free(pAll);
}

static void PutEnd()
{
	BYTE	end[9] = { 1, 0, 0, 0xFF, 0xFF };	// the last block of "deflate": nothing is in it

	Put32(end + 5, g_map.adler);
	PutChunk("IDAT", end, 9);
	PutChunk("IEND", NULL, 0);
}

/////////////////////////////////////////////////////////////////////////////
// The level

int MapGetPercent()
{
	int		dy = g_map.rect.bottom - g_map.rect.top;

	return (g_map.file != NULL && dy > 0) ? (int)((double)(g_map.y - g_map.rect.top) * 100 / dy) : 0;
}

static void AddRect(RECT* pRect, POINT pos)
{
	pRect->left = min(pRect->left, pos.x);
	pRect->top = min(pRect->top, pos.y);
	pRect->right = max(pRect->right, pos.x + DIMOBJX);
	pRect->bottom = max(pRect->bottom, pos.y + DIMOBJY);
}

// Is there a start place with this number? The first one is where Blupi stands.

BOOL CDecor::MapHasStart(int i)
{
	if (i == 0) return TRUE;
	return ((m_bBattleLevel ? (1 << MAXTEAM) - 1 | m_startTeams : m_startCoop) >> i) & 1;
}

RECT CDecor::MapGetRect()
{
	RECT	rect = { 0x7FFFFFFF, 0x7FFFFFFF, 0, 0 };
	POINT	dim;
	int		i, j;

	dim.x = (m_dimDecor.x != 0) ? g_celX * DIMOBJX : LXIMAGE;
	dim.y = (m_dimDecor.y != 0) ? g_celY * DIMOBJY : LYIMAGE;
	for (i = 0; i < g_celX; i++)
	{
		for (j = 0; j < g_celY; j++)
		{
			if (GetShownCell(i, j) != -1 || m_bigDecor[i][j].icon != -1) AddRect(&rect, POINT(i * DIMOBJX, j * DIMOBJY));
		}
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == 0) continue;
		AddRect(&rect, m_moveObject[i].posStart);
		AddRect(&rect, m_moveObject[i].posEnd);
	}
	for (i = 0; i < NBTEAM; i++)
	{
		if (MapHasStart(i)) AddRect(&rect, m_blupiStartPos[i]);
	}
	if (m_dimDecor.x == 0) rect.left = rect.right = 0;	// there, everything is always visible
	if (m_dimDecor.y == 0) rect.top = rect.bottom = 0;
	rect.left = max(rect.left / DIMOBJX - AROUND, 0) * DIMOBJX;
	rect.top = max(rect.top / DIMOBJY - AROUND, 0) * DIMOBJY;
	rect.right = min(((rect.right - 1) / DIMOBJX + 1 + AROUND) * DIMOBJX, dim.x);
	rect.bottom = min(((rect.bottom - 1) / DIMOBJY + 1 + AROUND) * DIMOBJY, dim.y);
	if (m_dimDecor.x == 0) rect.right = dim.x;
	if (m_dimDecor.y == 0) rect.bottom = dim.y;
	return rect;
}

// The level has just been read. Returns FALSE if the file can't be written.

BOOL CDecor::MapBegin(const WCHAR* pName)
{
	int		dx, dy;

	MapEnd();
	if (wcslen(pName) + 5 > sizeof(g_map.temp) / sizeof(WCHAR)) return FALSE;
	PlayPrepare(TRUE);
	wcscpy(g_map.name, pName);
	wcscpy(g_map.temp, pName);
	wcscat(g_map.temp, L".tmp");
	g_map.rect = MapGetRect();
	g_map.y = g_map.rect.top;
	dx = g_map.rect.right - g_map.rect.left;
	dy = g_map.rect.bottom - g_map.rect.top;
	if (dx <= 0 || dy <= 0) return FALSE;
	for (g_map.part = 1; g_map.part < 8; g_map.part *= 2)
	{
		if (dx / g_map.part <= MAXSIDE && dy / g_map.part <= MAXSIDE && (double)dx * dy / g_map.part / g_map.part <= MAXPIXEL) break;
	}
	g_map.dx = dx / g_map.part;
	g_map.dy = dy / g_map.part;
	g_map.adler = 1;
	g_map.pStrip = (DWORD*)malloc(g_map.dx * (PARTY / g_map.part) * sizeof(DWORD));
	g_map.pRow = (BYTE*)calloc(g_map.dx, 3);
	if (g_map.pStrip == NULL || g_map.pRow == NULL) return FALSE;
	g_map.file = _wfopen(g_map.temp, L"wb");
	if (g_map.file == NULL) return FALSE;
	PutHead();
	PutChunk("IDAT", (const BYTE*)"\x78\x9C", 2);
	return TRUE;
}

static void ReducePart(const DWORD* pSrc, int dx, int dy, DWORD* pDst)
{
	int		x, y, i, j, r, g, b, part = g_map.part, nb = part * part;
	const DWORD*	p;

	for (y = 0; y < dy / part; y++)
	{
		for (x = 0; x < dx / part; x++)
		{
			for (j = 0, r = g = b = nb / 2; j < part; j++)
			{
				p = pSrc + (y * part + j) * PARTX + x * part;
				for (i = 0; i < part; i++)
				{
					r += p[i] >> 16 & 0xFF;
					g += p[i] >> 8 & 0xFF;
					b += p[i] & 0xFF;
				}
			}
			pDst[y * g_map.dx + x] = r / nb << 16 | g / nb << 8 | b / nb;
		}
	}
}

// The next rows of it. Until it is done, no other level may be read.

int CDecor::MapStep()
{
	static DWORD	part[PARTX * PARTY];
	POINT	oldPosDecor = m_posDecor, oldViewDim = g_viewDim, place;
	int		oldPhase = m_phase, oldChannel = m_blupiChannel, oldTeam = m_team, oldTime = m_time, dx, dy;
	BOOL	bOldMulti = m_bMulti;

	if (g_map.file == NULL) return MAP_BAD;
	m_phase = WM_PHASE_PLAY;
	m_blupiChannel = CHBLUPI;
	m_team = 0;
	m_bMulti = FALSE;
	g_viewDim = POINT(LXIMAGE, LYIMAGE);
	EnableHud(FALSE);
	LoadImages();
	g_bQuiet = g_bMap = TRUE;
	dy = min(PARTY, g_map.rect.bottom - g_map.y);
	for (place = POINT(g_map.rect.left, g_map.y); place.x < g_map.rect.right; place.x += PARTX)
	{
		m_posDecor = POINT(max(place.x - EDGE, 0), max(place.y - EDGE, 0));
		m_time = MAPTIME;
		Build(RECT(0, 0, LXIMAGE, LYIMAGE));
		dx = min(PARTX, g_map.rect.right - place.x);
		if (!m_pPixmap->GetBack(place - m_posDecor, part, POINT(dx, dy), PARTX)) g_map.bBad = TRUE;
		ReducePart(part, dx, dy, g_map.pStrip + (place.x - g_map.rect.left) / g_map.part);
	}
	g_bQuiet = g_bMap = FALSE;
	EnableHud(TRUE);
	g_viewDim = oldViewDim;
	m_posDecor = oldPosDecor;
	m_phase = oldPhase;
	m_blupiChannel = oldChannel;
	m_team = oldTeam;
	m_time = oldTime;
	m_bMulti = bOldMulti;

	PutStrip(dy / g_map.part);
	g_map.y += dy;
	if (g_map.y < g_map.rect.bottom && !g_map.bBad) return MAP_GOES;
	if (!g_map.bBad) PutEnd();
	if (fclose(g_map.file) != 0) g_map.bBad = TRUE;
	g_map.file = NULL;
	if (!g_map.bBad && !MoveFileExW(g_map.temp, g_map.name, MOVEFILE_REPLACE_EXISTING)) g_map.bBad = TRUE;
	dx = g_map.bBad ? MAP_BAD : MAP_DONE;
	MapEnd();
	return dx;
}

// Also when it isn't done: then there is no file.

void CDecor::MapEnd()
{
	if (g_map.file != NULL) fclose(g_map.file);
	if (g_map.file != NULL || g_map.bBad) DeleteFileW(g_map.temp);
	free(g_map.pStrip);
	free(g_map.pRow);
	ZeroMemory(&g_map, sizeof(g_map));
}
