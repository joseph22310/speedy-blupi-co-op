// MapFile.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "build.h"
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
//
// The editor also makes pictures (CDecor::PictureBegin, see buildpicture.cpp): the level is as it was at that moment, and one
// can go on building. Without the background, each part is drawn twice, once on black and once on white. So it is known
// how much one can see through each pixel, also through water or ice.

#define PARTX		512			// so much of what is drawn is taken: near the edges, large things can be missing
#define PARTY		352
#define EDGE		64
#define MAXSIDE		16384
#define MAXPIXEL	110000000
#define AROUND		2			// empty cells around what is there
#define PACKSIZE		500000		// bytes that are packed at once, if there is not much time
#define MAPTIME		32			// the moment that it shows: bridges are there then, and nothing is being crushed

extern BOOL		g_bQuiet;			// decor.cpp

BOOL			g_bMap = FALSE;
BOOL			g_bMapEdit = FALSE;
int				g_mapBack = -1;

typedef struct
{
	FILE*	file;
	WCHAR	name[2 * MAX_PATH];
	WCHAR	temp[2 * MAX_PATH];
	RECT	rect;				// the part of the level
	int		x, y;				// how far it is
	int		row;				// of the strip that is ready: so many are in the file
	BOOL	bEdit;				// from the editor: g_shown is the level
	int		level;				// ...with this number
	int		region;
	BOOL	bClear;				// without the background
	int		size;				// bytes for each pixel in the file
	int		part;				// a pixel of the picture has so many of the level, in both directions
	int		dx, dy;				// of the picture
	DWORD*	pStrip;				// PARTY of the level
	BYTE*	pRow;				// the row before the next one
	DWORD	adler;
	BOOL	bBad;
}
Map;

static Map			g_map;
static BuildState	g_shown;		// the level in the picture, if it comes from the editor
static BuildState	g_here;			// the one that is there while a part is being drawn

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
	head[9] = g_map.bClear ? 6 : 2;		// red, green and blue. 6: and how much one can see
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
	int		nb = g_map.size, size = g_map.dx * nb, i, k, a, b, c, kind, value;
	DWORD	sum, best = 0xFFFFFFFF;
	BYTE*	pNow = pOut + 1 + size;			// here is more space, see PutStrip
	BYTE*	pTry = pNow + size;
	BYTE*	pUp = g_map.pRow;

	for (i = 0; i < g_map.dx; i++)
	{
		pNow[nb * i] = (BYTE)(pPixel[i] >> 16);
		pNow[nb * i + 1] = (BYTE)(pPixel[i] >> 8);
		pNow[nb * i + 2] = (BYTE)pPixel[i];
		if (nb == 4) pNow[nb * i + 3] = (BYTE)(pPixel[i] >> 24);
	}
	for (k = 0; k < sizeof(table_kind) / sizeof(table_kind[0]); k++)
	{
		kind = table_kind[k];
		for (i = 0, sum = 0; i < size && sum < best; i++)
		{
			a = (i >= nb) ? pNow[i - nb] : 0;
			b = pUp[i];
			c = (i >= nb) ? pUp[i - nb] : 0;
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

static void PutStrip(int first, int nb)
{
	int		line = 1 + g_map.dx * g_map.size, i;
	BYTE*	pAll = (BYTE*)malloc((nb + 2) * line);
	BYTE*	pPacked = NULL;
	DWORD	size;

	if (pAll != NULL)
	{
		for (i = 0; i < nb; i++) PutRow(g_map.pStrip + (first + i) * g_map.dx, pAll + i * line);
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

static BOOL MapOpen(const WCHAR* pName, RECT rect, BOOL bClear)
{
	int		dx, dy;

	if (wcslen(pName) + 5 > sizeof(g_map.temp) / sizeof(WCHAR)) return FALSE;
	wcscpy(g_map.name, pName);
	wcscpy(g_map.temp, pName);
	wcscat(g_map.temp, L".tmp");
	g_map.rect = rect;
	g_map.x = g_map.rect.left;
	g_map.y = g_map.rect.top;
	g_map.bClear = bClear;
	g_map.size = bClear ? 4 : 3;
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
	g_map.pRow = (BYTE*)calloc(g_map.dx, g_map.size);
	if (g_map.pStrip == NULL || g_map.pRow == NULL) return FALSE;
	g_map.file = _wfopen(g_map.temp, L"wb");
	if (g_map.file == NULL) return FALSE;
	PutHead();
	PutChunk("IDAT", (const BYTE*)"\x78\x9C", 2);
	return TRUE;
}

// The level has just been read. Returns FALSE if the file can't be written.

BOOL CDecor::MapBegin(const WCHAR* pName)
{
	MapEnd();
	PlayPrepare(TRUE);
	return MapOpen(pName, MapGetRect(), FALSE);
}

// The other level takes the place of the one in the editor. Nothing else is told about it, so it has to be back very soon.

void CDecor::MapTake(const BuildState* pState)
{
	m_decor.Copy(pState->decor);
	m_bigDecor.Copy(pState->bigDecor);
	SetPlaces(pState->nbPlace);
	memcpy(m_moveObject, pState->moveObject, min(g_nbPlace, pState->nbPlace) * sizeof(MoveObject));
	memcpy(m_blupiStartPos, pState->blupiStartPos, sizeof(m_blupiStartPos));
	memcpy(m_blupiStartDir, pState->blupiStartDir, sizeof(m_blupiStartDir));
	m_startTeams = pState->startTeams;
	m_startCoop = pState->startCoop;
}

// The level in the editor, or only these cells of it. Everything is where it begins, and in the order in which a game has it.

BOOL CDecor::PictureBegin(const WCHAR* pName, const RECT* pCells, BOOL bClear)
{
	RECT	rect;
	int		i;

	MapEnd();
	UndoKeep(&g_here);
	for (i = 0; i < g_nbPlace; i++)
	{
		m_moveObject[i].posCurrent = m_moveObject[i].posStart;
		m_moveObject[i].step = STEP_STOPSTART;
		m_moveObject[i].phase = 0;
		m_moveObject[i].time = 0;
	}
	MoveObjectSort();
	UndoKeep(&g_shown);
	MapTake(&g_here);

	g_map.bEdit = TRUE;
	g_map.level = GetLevelNumber();
	g_map.region = GetRegion();
	rect = MapGetRect();
	if (pCells != NULL) rect = RECT(pCells->left * DIMOBJX, pCells->top * DIMOBJY, pCells->right * DIMOBJX, pCells->bottom * DIMOBJY);
	return MapOpen(pName, rect, bClear);
}

// Is it still the same level, with the same background?

BOOL CDecor::PictureIsHere()
{
	return g_map.bEdit && g_map.file != NULL && g_map.level == GetLevelNumber() && g_map.region == GetRegion() && g_shown.decor.IsSameDim(m_decor);
}

// The same part on black and on white: what one can see through is lighter on white. The result is the part on black, with how
// much one can see of it.

static void MixClear(const DWORD* pWhite, DWORD* pBlack, int nb)
{
	int		i, k, diff, less;

	for (i = 0; i < nb; i++)
	{
		for (k = 0, less = 255; k < 24; k += 8)
		{
			diff = (int)(pWhite[i] >> k & 0xFF) - (int)(pBlack[i] >> k & 0xFF);
			less = min(less, max(diff, 0));
		}
		pBlack[i] = (pBlack[i] & 0xFFFFFF) | (DWORD)(255 - less) << 24;
	}
}

static DWORD GetClear(int r, int g, int b, int part)
{
	if (part == 0) return 0;
	r = min((r * 255 + part / 2) / part, 255);
	g = min((g * 255 + part / 2) / part, 255);
	b = min((b * 255 + part / 2) / part, 255);
	return (DWORD)part << 24 | r << 16 | g << 8 | b;
}

static void ReducePart(const DWORD* pSrc, int dx, int dy, DWORD* pDst)
{
	int		x, y, i, j, r, g, b, a, part = g_map.part, nb = part * part;
	const DWORD*	p;

	for (y = 0; y < dy / part; y++)
	{
		for (x = 0; x < dx / part; x++)
		{
			for (j = 0, r = g = b = a = nb / 2; j < part; j++)
			{
				p = pSrc + (y * part + j) * PARTX + x * part;
				for (i = 0; i < part; i++)
				{
					r += p[i] >> 16 & 0xFF;
					g += p[i] >> 8 & 0xFF;
					b += p[i] & 0xFF;
					a += p[i] >> 24;
				}
			}
			pDst[y * g_map.dx + x] = g_map.bClear ? GetClear(r / nb, g / nb, b / nb, a / nb) : r / nb << 16 | g / nb << 8 | b / nb;
		}
	}
}

BOOL CDecor::MapGetPart(POINT place, DWORD* pPixel, POINT dim)
{
	m_posDecor = POINT(max(place.x - EDGE, 0), max(place.y - EDGE, 0));
	m_time = MAPTIME;
	Build(RECT(0, 0, LXIMAGE, LYIMAGE));
	return m_pPixmap->GetBack(place - m_posDecor, pPixel, dim, PARTX);
}

// Draws the parts of the next strip, from the left to the right.

void CDecor::MapDrawStrip(int time)
{
	static DWORD	part[PARTX * PARTY], white[PARTX * PARTY];
	DWORD	start = GetTickCount();
	POINT	oldPosDecor = m_posDecor, oldViewDim = g_viewDim, place;
	int		oldPhase = m_phase, oldChannel = m_blupiChannel, oldTeam = m_team, oldTime = m_time, dx, dy;
	BOOL	bOldMulti = m_bMulti;

	if (g_map.bEdit)
	{
		UndoKeep(&g_here);
		MapTake(&g_shown);
		g_bMapEdit = TRUE;
	}
	m_phase = WM_PHASE_PLAY;
	m_blupiChannel = CHBLUPI;
	m_team = 0;
	m_bMulti = FALSE;
	g_viewDim = POINT(LXIMAGE, LYIMAGE);
	EnableHud(FALSE);
	LoadImages();
	g_bQuiet = g_bMap = TRUE;
	dy = min(PARTY, g_map.rect.bottom - g_map.y);
	for (; g_map.x < g_map.rect.right && (time == 0 || GetTickCount() - start < (DWORD)time); g_map.x += PARTX)
	{
		place = POINT(g_map.x, g_map.y);
		dx = min(PARTX, g_map.rect.right - place.x);
		if (g_map.bClear)
		{
			g_mapBack = RGB(255, 255, 255);
			if (!MapGetPart(place, white, POINT(dx, dy))) g_map.bBad = TRUE;
			g_mapBack = RGB(0, 0, 0);
		}
		if (!MapGetPart(place, part, POINT(dx, dy))) g_map.bBad = TRUE;
		if (g_map.bClear) MixClear(white, part, PARTX * PARTY);
		ReducePart(part, dx, dy, g_map.pStrip + (place.x - g_map.rect.left) / g_map.part);
	}
	g_bQuiet = g_bMap = g_bMapEdit = FALSE;
	g_mapBack = -1;
	EnableHud(TRUE);
	g_viewDim = oldViewDim;
	m_posDecor = oldPosDecor;
	m_phase = oldPhase;
	m_blupiChannel = oldChannel;
	m_team = oldTeam;
	m_time = oldTime;
	m_bMulti = bOldMulti;
	if (g_map.bEdit) MapTake(&g_here);
}

// The next rows of it, or as much as is possible in this time (ms). Until it is done, no other level may be read.

int CDecor::MapStep(int time)
{
	DWORD	start = GetTickCount();
	int		dy = min(PARTY, g_map.rect.bottom - g_map.y), dx, nb;

	if (g_map.file == NULL) return MAP_BAD;
	if (g_map.x < g_map.rect.right) MapDrawStrip(time);
	if (g_map.x < g_map.rect.right && !g_map.bBad) return MAP_GOES;
	while (g_map.row < dy / g_map.part && !g_map.bBad)
	{
		if (time != 0 && GetTickCount() - start >= (DWORD)time) return MAP_GOES;
		nb = dy / g_map.part - g_map.row;
		if (time != 0) nb = min(nb, PACKSIZE / (g_map.dx * g_map.size) + 1);
		PutStrip(g_map.row, nb);
		g_map.row += nb;
	}
	g_map.row = 0;
	g_map.x = g_map.rect.left;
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
