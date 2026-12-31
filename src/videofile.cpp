// VideoFile.cpp
//

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>
#include <codecapi.h>
#include <emmintrin.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "drawjob.h"
#include "videofile.h"

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "mfuuid.lib")		// only numbers, no DLL

#define RELEASE(p)		if ((p) != NULL) { (p)->Release(); (p) = NULL; }

/////////////////////////////////////////////////////////////////////////////
// The parts of Windows

typedef HRESULT (WINAPI *PFNSTARTUP)(ULONG version, DWORD flags);
typedef HRESULT (WINAPI *PFNSHUTDOWN)();
typedef HRESULT (WINAPI *PFNATTRIBUTES)(IMFAttributes** ppAttributes, UINT32 size);
typedef HRESULT (WINAPI *PFNTYPE)(IMFMediaType** ppType);
typedef HRESULT (WINAPI *PFNBUFFER)(DWORD size, IMFMediaBuffer** ppBuffer);
typedef HRESULT (WINAPI *PFNSAMPLE)(IMFSample** ppSample);
typedef HRESULT (WINAPI *PFNWRITER)(LPCWSTR pPath, IMFByteStream* pStream, IMFAttributes* pAttributes, IMFSinkWriter** ppWriter);
typedef HRESULT (WINAPI *PFNREADER)(LPCWSTR pPath, IMFAttributes* pAttributes, IMFSourceReader** ppReader);

static PFNSTARTUP		g_pStartup;
static PFNATTRIBUTES	g_pAttributes;
static PFNTYPE			g_pType;
static PFNBUFFER		g_pBuffer;
static PFNSAMPLE		g_pSample;
static PFNWRITER		g_pNewWriter;
static PFNREADER		g_pNewReader;

static BOOL FindParts()
{
	static int	state = -1;
	HMODULE		hPlat, hRead;

	if (state != -1) return state;
	state = FALSE;
	hPlat = LoadLibraryA("mfplat.dll");
	hRead = LoadLibraryA("mfreadwrite.dll");
	if (hPlat == NULL || hRead == NULL) return FALSE;

	g_pStartup    = (PFNSTARTUP)GetProcAddress(hPlat, "MFStartup");
	g_pAttributes = (PFNATTRIBUTES)GetProcAddress(hPlat, "MFCreateAttributes");
	g_pType       = (PFNTYPE)GetProcAddress(hPlat, "MFCreateMediaType");
	g_pBuffer     = (PFNBUFFER)GetProcAddress(hPlat, "MFCreateMemoryBuffer");
	g_pSample     = (PFNSAMPLE)GetProcAddress(hPlat, "MFCreateSample");
	g_pNewWriter  = (PFNWRITER)GetProcAddress(hRead, "MFCreateSinkWriterFromURL");
	g_pNewReader  = (PFNREADER)GetProcAddress(hRead, "MFCreateSourceReaderFromURL");
	state = g_pStartup != NULL && g_pAttributes != NULL && g_pType != NULL && g_pBuffer != NULL &&
			g_pSample != NULL && g_pNewWriter != NULL && g_pNewReader != NULL;
	return state;
}

/////////////////////////////////////////////////////////////////////////////
// The size of a layer is changed

// A pixel of the video gets the average of what it covers. So it is always sharp: if it is within one pixel of the game, it
// has its color, and only at the edge between two of them it is a mixture. If the video is smaller, it is the average of
// several ones.

typedef struct
{
	int		first;					// the first pixel
	int		nb;						// 0: nothing is there
	int		weight;					// its part of 256 is weight[this], the next ones follow
}
Source;

typedef struct
{
	Source*	pSource;
	WORD*	pWeight;
}
Axis;

static void FreeAxis(Axis* pAxis)
{
	free(pAxis->pSource);
	free(pAxis->pWeight);
	pAxis->pSource = NULL;
	pAxis->pWeight = NULL;
}

// size pixels of the video, dim of the layer are between start and end.

static BOOL MakeAxis(Axis* pAxis, int size, int start, int end, int dim)
{
	double	step, from, to;
	int		most, i, j, k, nb = 0, sum, best, part;

	pAxis->pSource = NULL;
	pAxis->pWeight = NULL;
	if (end <= start || dim <= 0) return FALSE;
	step = (double)dim / (end - start);
	most = (int)ceil(step) + 2;
	pAxis->pSource = (Source*)calloc(size, sizeof(Source));
	pAxis->pWeight = (WORD*)malloc(size * most * sizeof(WORD));
	if (pAxis->pSource == NULL || pAxis->pWeight == NULL)
	{
		FreeAxis(pAxis);
		return FALSE;
	}

	for (i = max(start, 0); i < min(end, size); i++)
	{
		Source*	p = &pAxis->pSource[i];

		from = (i - start) * step;
		to = from + step;
		p->weight = nb;
		sum = 0;
		best = nb;
		for (j = (int)from; j < dim && j < to; j++)
		{
			part = (int)floor((min(to, j + 1.0) - max(from, (double)j)) / step * 256 + 0.5);
			if (part <= 0)
			{
				if (p->nb == 0) continue;
				break;
			}
			if (p->nb == 0) p->first = j;
			pAxis->pWeight[nb] = (WORD)part;
			if (pAxis->pWeight[nb] > pAxis->pWeight[best]) best = nb;
			sum += part;
			p->nb++;
			nb++;
		}
		if (p->nb == 0) continue;
		k = pAxis->pWeight[best] + 256 - sum;
		pAxis->pWeight[best] = (WORD)max(k, 1);
	}
	return TRUE;
}

// The layer of the counters: its pixels become the ones that are added, and the highest byte tells how much of what is below
// they hide.

static __forceinline DWORD GetCover(DWORD pixel)
{
	DWORD	part = pixel >> 24, rest = 255 - part, result;

	if (part == 0) return pixel | 0xFF000000;
	if (part == 255) return 0;
	result  = ((pixel & 0xFF) * rest + 127) / 255;
	result |= (((pixel >> 8) & 0xFF) * rest + 127) / 255 << 8;
	result |= (((pixel >> 16) & 0xFF) * rest + 127) / 255 << 16;
	return result | rest << 24;
}

// Writes one row of a layer with its new size, from one of its pixels up to another one: pLine has space for 8 bytes for each
// pixel of the layer.

static void MakeRow(const VideoLayer* pLayer, const Axis* pX, const Axis* pY, int y, int from, int to, WORD* pLine, DWORD* pRow)
{
	const Source*	s = &pY->pSource[y];
	const Source*	pSource = pX->pSource;
	const DWORD*	p;
	__m128i			zero = _mm_setzero_si128(), half = _mm_set1_epi16(128), part, sum;
	int				i, x, first, last;
	BOOL			bOne = (s->nb == 1);

	while (from < to && pSource[from].nb == 0) pRow[from++] = 0;
	while (to > from && pSource[to - 1].nb == 0) pRow[--to] = 0;
	if (from >= to) return;
	first = pSource[from].first;
	last  = pSource[to - 1].first + pSource[to - 1].nb;

	// All rows that it covers become one, with 256 times the colors.
	for (i = 0; i < s->nb; i++)
	{
		p = pLayer->pPixel + (s->first + i) * pLayer->line;
		part = _mm_set1_epi16((short)pY->pWeight[s->weight + i]);
		for (x = first; x + 1 < last; x += 2)
		{
			sum = _mm_mullo_epi16(_mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(p + x)), zero), part);
			if (i > 0) sum = _mm_add_epi16(sum, _mm_loadu_si128((const __m128i*)(pLine + 4 * x)));
			_mm_storeu_si128((__m128i*)(pLine + 4 * x), sum);
		}
		if (x < last)
		{
			sum = _mm_mullo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(p[x]), zero), part);
			if (i > 0) sum = _mm_add_epi16(sum, _mm_loadl_epi64((const __m128i*)(pLine + 4 * x)));
			_mm_storel_epi64((__m128i*)(pLine + 4 * x), sum);
		}
	}

	p = pLayer->pPixel + s->first * pLayer->line;
	for (x = from; x < to; x++)
	{
		s = &pSource[x];
		if (s->nb == 1 && bOne)			// it is within one pixel
		{
			pRow[x] = p[s->first];
			continue;
		}
		if (s->nb == 0)
		{
			pRow[x] = 0;
			continue;
		}
		sum = _mm_loadl_epi64((const __m128i*)(pLine + 4 * s->first));
		if (s->nb > 1)
		{
			sum = _mm_mulhi_epu16(sum, _mm_set1_epi16((short)(pX->pWeight[s->weight] << 8)));
			for (i = 1; i < s->nb; i++)
			{
				part = _mm_set1_epi16((short)(pX->pWeight[s->weight + i] << 8));
				sum = _mm_add_epi16(sum, _mm_mulhi_epu16(_mm_loadl_epi64((const __m128i*)(pLine + 4 * (s->first + i))), part));
			}
		}
		sum = _mm_srli_epi16(_mm_adds_epu16(sum, half), 8);
		pRow[x] = _mm_cvtsi128_si32(_mm_packus_epi16(sum, sum));
	}
}

// Puts a row of the counters above one of the level.

static void CoverRow(DWORD* pRow, const DWORD* pCover, int from, int to)
{
	__m128i	zero = _mm_setzero_si128(), half = _mm_set1_epi16(128), sum;
	int		x, rest;

	for (x = from; x < to; x++)
	{
		if (pCover[x] == 0) continue;
		rest = 255 - (pCover[x] >> 24);
		if (rest == 0)
		{
			pRow[x] = pCover[x];
			continue;
		}
		sum = _mm_mullo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(pRow[x]), zero), _mm_set1_epi16((short)rest));
		sum = _mm_add_epi16(sum, half);
		sum = _mm_srli_epi16(_mm_add_epi16(sum, _mm_srli_epi16(sum, 8)), 8);
		pRow[x] = _mm_cvtsi128_si32(_mm_adds_epu8(_mm_packus_epi16(sum, sum), _mm_cvtsi32_si128(pCover[x])));
	}
}

/////////////////////////////////////////////////////////////////////////////
// The colors of a video: how bright each pixel is, and a color for each 2 x 2 of them (NV12, BT.709)

static void MakeBright(const DWORD* pRow, BYTE* pBright, int width)
{
	__m128i	zero = _mm_setzero_si128(), part = _mm_setr_epi16(2032, 20127, 5983, 0, 2032, 20127, 5983, 0);
	__m128i	add = _mm_set1_epi32((16 << 15) + (1 << 14)), p, a, b;
	int		x;

	for (x = 0; x + 3 < width; x += 4)
	{
		p = _mm_loadu_si128((const __m128i*)(pRow + x));
		a = _mm_madd_epi16(_mm_unpacklo_epi8(p, zero), part);
		b = _mm_madd_epi16(_mm_unpackhi_epi8(p, zero), part);
		p = _mm_add_epi32(_mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(a), _mm_castsi128_ps(b), _MM_SHUFFLE(2, 0, 2, 0))),
						  _mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(a), _mm_castsi128_ps(b), _MM_SHUFFLE(3, 1, 3, 1))));
		p = _mm_srai_epi32(_mm_add_epi32(p, add), 15);
		p = _mm_packs_epi32(p, p);
		*(int*)(pBright + x) = _mm_cvtsi128_si32(_mm_packus_epi16(p, p));
	}
	for (; x < width; x++)
	{
		pBright[x] = (BYTE)(((pRow[x] & 0xFF) * 2032 + ((pRow[x] >> 8) & 0xFF) * 20127 + ((pRow[x] >> 16) & 0xFF) * 5983 + (16 << 15) + (1 << 14)) >> 15);
	}
}

static void MakeColor(const DWORD* pRow, const DWORD* pNext, BYTE* pColor, int width)
{
	__m128i	zero = _mm_setzero_si128(), sum, pair;
	__m128i	part = _mm_setr_epi16(14392, -11094, -3298, 0, -1320, -13072, 14392, 0);	// blue and red
	__m128i	add = _mm_set1_epi32((128 << 17) + (1 << 16));
	int		x;

	for (x = 0; x < width; x += 2)
	{
		sum = _mm_add_epi16(_mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(pRow + x)), zero),
							_mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(pNext + x)), zero));
		sum = _mm_add_epi16(sum, _mm_srli_si128(sum, 8));
		sum = _mm_madd_epi16(_mm_unpacklo_epi64(sum, sum), part);
		pair = _mm_add_epi32(_mm_shuffle_epi32(sum, _MM_SHUFFLE(2, 0, 2, 0)), _mm_shuffle_epi32(sum, _MM_SHUFFLE(3, 1, 3, 1)));
		pair = _mm_srai_epi32(_mm_add_epi32(pair, add), 17);
		pair = _mm_packs_epi32(pair, pair);
		*(WORD*)(pColor + x) = (WORD)_mm_cvtsi128_si32(_mm_packus_epi16(pair, pair));
	}
}

/////////////////////////////////////////////////////////////////////////////
// One picture

#define MAXLAYER		MAXVIDEOLAYER
#define BANDROWS		16			// each core takes so many rows at once

typedef struct
{
	POINT	dim;					// of the layer
	RECT	rect;
	Axis	x, y;
	DWORD*	pCover;					// its pixels for CoverRow
	POINT*	pSpan;					// and for each of its rows: only from x to y (not included), something is to be seen
}
Fit;

typedef struct
{
	const VideoLayer*	pLayer;
	int					nb;
	POINT				dim;		// of the video
	BYTE*				pOut;
	volatile LONG		bBad;		// not enough memory
}
Picture;

static Fit		g_fit[MAXLAYER];

static void FreeFit(Fit* p)
{
	FreeAxis(&p->x);
	FreeAxis(&p->y);
	free(p->pCover);
	free(p->pSpan);
	p->pCover = NULL;
	p->pSpan = NULL;
	p->dim = POINT{ 0, 0 };
}

// What is needed for a layer stays the same for all pictures, as long as it has the same size.

static BOOL PrepareFit(Fit* p, const VideoLayer* pLayer, POINT dim)
{
	if (p->dim.x == pLayer->dim.x && p->dim.y == pLayer->dim.y && EqualRect(&p->rect, &pLayer->rect) && (p->pCover != NULL || !pLayer->bLayer)) return TRUE;
	FreeFit(p);
	if (!MakeAxis(&p->x, dim.x, pLayer->rect.left, pLayer->rect.right, pLayer->dim.x)) return FALSE;
	if (!MakeAxis(&p->y, dim.y, pLayer->rect.top, pLayer->rect.bottom, pLayer->dim.y)) return FALSE;
	if (pLayer->bLayer && (p->pSpan = (POINT*)malloc(pLayer->dim.y * sizeof(POINT))) == NULL) return FALSE;
	if (pLayer->bLayer && (p->pCover = (DWORD*)malloc(pLayer->dim.x * pLayer->dim.y * sizeof(DWORD))) == NULL) return FALSE;
	p->dim = pLayer->dim;
	p->rect = pLayer->rect;
	return TRUE;
}

typedef struct
{
	const VideoLayer*	pLayer;
	DWORD*				pCover;
	POINT*				pSpan;
}
CoverJob;

static void CoverBand(void* pData, int i)
{
	const CoverJob*		pJob = (const CoverJob*)pData;
	const VideoLayer*	pLayer = pJob->pLayer;
	const DWORD*		s;
	DWORD*				d;
	__m128i				clear = _mm_set1_epi32(255);
	int					x, y, from, to, dx = pLayer->dim.x;

	for (y = i * BANDROWS; y < min((i + 1) * BANDROWS, pLayer->dim.y); y++)
	{
		s = pLayer->pPixel + y * pLayer->line;
		d = pJob->pCover + y * dx;
		from = dx;
		to = 0;
		for (x = 0; x < dx; x++)
		{
			// Nearly all of it is empty
			while (x + 4 <= dx && _mm_movemask_epi8(_mm_cmpeq_epi32(_mm_srli_epi32(_mm_loadu_si128((const __m128i*)(s + x)), 24), clear)) == 0xFFFF)
			{
				_mm_storeu_si128((__m128i*)(d + x), _mm_setzero_si128());
				x += 4;
			}
			if (x == dx) break;
			d[x] = GetCover(s[x]);
			if (d[x] == 0) continue;
			from = min(from, x);
			to = x + 1;
		}
		pJob->pSpan[y].x = from;
		pJob->pSpan[y].y = to;
	}
}

// Where is this layer to be seen in a row of the video? Perhaps a little less than what is returned. FALSE: nowhere.

static BOOL GetSpan(const Fit* p, BOOL bLayer, int y, int width, int* pFrom, int* pTo)
{
	const Source*	s = &p->y.pSource[y];
	int				i, from = p->dim.x, to = 0, size = p->rect.right - p->rect.left;

	if (s->nb == 0) return FALSE;
	*pFrom = 0;
	*pTo = width;
	if (!bLayer) return TRUE;
	for (i = s->first; i < s->first + s->nb; i++)
	{
		from = min(from, p->pSpan[i].x);
		to = max(to, p->pSpan[i].y);
	}
	if (from >= to) return FALSE;
	*pFrom = max(p->rect.left + MulDiv(from, size, p->dim.x) - 2, 0);
	*pTo   = min(p->rect.left + MulDiv(to, size, p->dim.x) + 2, width);
	return *pFrom < *pTo;
}

static BOOL IsSameRow(const Axis* pAxis, int y)
{
	const Source*	p = &pAxis->pSource[y];

	return p[0].nb <= 1 && p[-1].nb == p[0].nb && p[-1].first == p[0].first;
}

// If a pixel of the game is several ones of the video, many rows are the same as the one above. They are only copied.

static void PictureBand(void* pData, int i)
{
	Picture*	p = (Picture*)pData;
	int			width = p->dim.x, line = 0, k, y, top = i * BANDROWS, bottom = min((i + 1) * BANDROWS, p->dim.y), size, nbSame = 0;
	int			from[MAXLAYER], to[MAXLAYER];
	BOOL		bHere, bLast[MAXLAYER], bNew[MAXLAYER], bSame, bEmpty;
	BYTE*		pMemory;
	BYTE*		pColor;
	WORD*		pLine;
	DWORD*		pRow[2];
	DWORD*		pLast[MAXLAYER];
	DWORD*		pNow = NULL;
	DWORD*		pUp = NULL;			// the row above

	for (k = 0; k < p->nb; k++) line = max(line, p->pLayer[k].dim.x);
	size = (line + 2) * 4 * sizeof(WORD) + (2 + p->nb) * width * sizeof(DWORD);
	pMemory = (BYTE*)malloc(size);
	if (pMemory == NULL)
	{
		InterlockedExchange(&p->bBad, TRUE);
		return;
	}
	pLine = (WORD*)pMemory;
	pRow[0] = (DWORD*)(pLine + (line + 2) * 4);
	pRow[1] = pRow[0] + width;
	for (k = 0; k < p->nb; k++) pLast[k] = pRow[1] + (k + 1) * width;

	for (y = top; y < bottom; y++)
	{
		bSame = (y > top);
		for (k = 0; k < p->nb; k++)
		{
			bHere = GetSpan(&g_fit[k], p->pLayer[k].bLayer, y, width, &from[k], &to[k]);
			bNew[k] = bHere && (y == top || !bLast[k] || !IsSameRow(&g_fit[k].y, y));
			if (y > top && (bNew[k] || bHere != bLast[k])) bSame = FALSE;
			bLast[k] = bHere;
		}
		nbSame = bSame ? nbSame + 1 : 0;	// so many rows are like the one above them, one after the other
		if (bSame) memcpy(p->pOut + y * width, p->pOut + (y - 1) * width, width);
		else
		{
			pNow = (pUp == pRow[0]) ? pRow[1] : pRow[0];
			bEmpty = TRUE;
			for (k = 0; k < p->nb; k++)
			{
				const Fit*	pFit = &g_fit[k];
				VideoLayer	layer = p->pLayer[k];

				if (!bLast[k]) continue;
				if (layer.bLayer)
				{
					layer.pPixel = pFit->pCover;
					layer.line = layer.dim.x;
				}
				if (bNew[k]) MakeRow(&layer, &pFit->x, &pFit->y, y, from[k], to[k], pLine, pLast[k]);
				if (bEmpty && layer.bLayer) memset(pNow, 0, width * sizeof(DWORD));
				if (layer.bLayer) CoverRow(pNow, pLast[k], from[k], to[k]);
				else memcpy(pNow, pLast[k], width * sizeof(DWORD));
				bEmpty = FALSE;
			}
			if (bEmpty) memset(pNow, 0, width * sizeof(DWORD));
			MakeBright(pNow, p->pOut + y * width, width);
		}
		if (y & 1)
		{
			pColor = p->pOut + p->dim.y * width + y / 2 * width;
			if (nbSame >= 3) memcpy(pColor, pColor - width, width);
			else MakeColor(pUp, pNow, pColor, width);
		}
		pUp = pNow;
	}
	free(pMemory);
}

static BOOL MakePicture(const VideoLayer* pLayer, int nb, POINT dim, BYTE* pOut)
{
	Picture		picture = { pLayer, nb, dim, pOut, FALSE };
	int			i;

	if (nb > MAXLAYER) return FALSE;
	for (i = 0; i < nb; i++)
	{
		if (!PrepareFit(&g_fit[i], &pLayer[i], dim)) return FALSE;
		if (pLayer[i].bLayer)
		{
			CoverJob	job = { &pLayer[i], g_fit[i].pCover, g_fit[i].pSpan };

			DrawParallel(CoverBand, &job, (pLayer[i].dim.y + BANDROWS - 1) / BANDROWS);
		}
	}
	DrawParallel(PictureBand, &picture, (dim.y + BANDROWS - 1) / BANDROWS);
	return !picture.bBad;
}

// The same picture for the screen, with another size.

BOOL VideoReduce(const VideoLayer* pLayer, int nb, POINT dimVideo, DWORD* pPixel, POINT dim)
{
	static Fit	fit[MAXLAYER];
	VideoLayer	layer[MAXLAYER];
	WORD*		pLine;
	DWORD*		pRow;
	int			i, k, y, line = 0;

	if (nb > MAXLAYER) return FALSE;
	for (k = 0; k < nb; k++)
	{
		layer[k] = pLayer[k];
		layer[k].rect.left   = MulDiv(pLayer[k].rect.left, dim.x, dimVideo.x);
		layer[k].rect.right  = MulDiv(pLayer[k].rect.right, dim.x, dimVideo.x);
		layer[k].rect.top    = MulDiv(pLayer[k].rect.top, dim.y, dimVideo.y);
		layer[k].rect.bottom = MulDiv(pLayer[k].rect.bottom, dim.y, dimVideo.y);
		if (!PrepareFit(&fit[k], &layer[k], dim)) return FALSE;
		if (layer[k].bLayer)
		{
			CoverJob	job = { &pLayer[k], fit[k].pCover, fit[k].pSpan };

			for (i = 0; i * BANDROWS < layer[k].dim.y; i++) CoverBand(&job, i);
			layer[k].pPixel = fit[k].pCover;
			layer[k].line = layer[k].dim.x;
		}
		line = max(line, layer[k].dim.x);
	}
	pLine = (WORD*)malloc((line + 2) * 4 * sizeof(WORD) + dim.x * sizeof(DWORD));
	if (pLine == NULL) return FALSE;
	pRow = (DWORD*)(pLine + (line + 2) * 4);
	ZeroMemory(pPixel, dim.x * dim.y * sizeof(DWORD));
	for (y = 0; y < dim.y; y++)
	{
		for (k = 0; k < nb; k++)
		{
			if (fit[k].y.pSource[y].nb == 0) continue;
			MakeRow(&layer[k], &fit[k].x, &fit[k].y, y, 0, dim.x, pLine, layer[k].bLayer ? pRow : pPixel + y * dim.x);
			if (layer[k].bLayer) CoverRow(pPixel + y * dim.x, pRow, 0, dim.x);
		}
	}
	free(pLine);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The file

// How bright some parts of a picture are. After that, the finished video is compared with it.

#define SIGNX			8
#define SIGNY			6

typedef struct
{
	BYTE	part[SIGNY][SIGNX];
}
Sign;

static IMFSinkWriter*	g_pWriter = NULL;
static IMFSourceReader*	g_pReader = NULL;
static VideoFormat		g_format;
static WCHAR			g_path[2 * MAX_PATH];
static WCHAR			g_temp[2 * MAX_PATH];		// it only gets its name when it is complete
static DWORD			g_picture, g_sound;			// the numbers of both parts of the file
static int				g_nbPicture;
static LONGLONG			g_nbSound;					// samples
static Sign*			g_pSign = NULL;				// of all pictures
static int				g_maxSign = 0;
static BOOL				g_bStarted = FALSE;
static BOOL				g_bCard = FALSE;			// the graphics card does it

#define PLACENONE		-2
static int				g_place = PLACENONE;	// where the finished file is looked at. -1: its pictures are counted
static int				g_state = VIDEO_OK;

static void MakeSign(const BYTE* pBright, int line, POINT dim, Sign* pSign)
{
	int			i, j, x, y, sum, nb, step = max(dim.y / 270, 4);

	for (j = 0; j < SIGNY; j++)
	{
		for (i = 0; i < SIGNX; i++)
		{
			sum = nb = 0;
			for (y = dim.y * j / SIGNY; y < dim.y * (j + 1) / SIGNY; y += step)
			{
				for (x = dim.x * i / SIGNX; x < dim.x * (i + 1) / SIGNX; x += step, nb++) sum += pBright[y * line + x];
			}
			pSign->part[j][i] = (BYTE)(sum / max(nb, 1));
		}
	}
}

static LONGLONG GetPictureTime(int picture)
{
	return 10000000LL * picture / g_format.rate;
}

static int GetProblem(HRESULT hr)
{
	if (hr == HRESULT_FROM_WIN32(ERROR_DISK_FULL) || hr == HRESULT_FROM_WIN32(ERROR_HANDLE_DISK_FULL) || hr == STG_E_MEDIUMFULL) return VIDEO_FULL;
	return VIDEO_FAILED;
}

BOOL VideoIsPossible()
{
	return FindParts();
}

// A video that is twice as large doesn't need twice as much: what is seen is the same.

int VideoGetBits(POINT dim, int rate, int quality)
{
	static const double	table[3] = { 5e6, 12e6, 25e6 };			// 1920 x 1080 with 60 pictures per second

	return (int)(table[quality] * pow((double)dim.x * dim.y / (1920 * 1080), 0.75) * pow(rate / 60.0, 0.6));
}

// New memory for each picture would take Windows as long as making the picture. So it is used again, as soon as the encoder
// doesn't need it any more.

class Block : public IMFMediaBuffer
{
public:
	static HRESULT	Create(DWORD size, IMFMediaBuffer** ppBuffer);
	static void		Clear();					// the ones that are still needed go away later

	STDMETHODIMP	QueryInterface(REFIID id, void** ppObject);
	STDMETHODIMP_(ULONG) AddRef();
	STDMETHODIMP_(ULONG) Release();
	STDMETHODIMP	Lock(BYTE** ppData, DWORD* pMax, DWORD* pLength);
	STDMETHODIMP	Unlock();
	STDMETHODIMP	GetCurrentLength(DWORD* pLength);
	STDMETHODIMP	SetCurrentLength(DWORD length);
	STDMETHODIMP	GetMaxLength(DWORD* pMax);

private:
	Block*			m_pNext;
	BYTE*			m_pData;
	DWORD			m_size, m_length;
	volatile LONG	m_nb;

	static Block*	m_pFree;
	static DWORD	m_sizeFree;					// only blocks of this size are kept. 0: none
	static SRWLOCK	m_lock;						// the encoder has its own threads
};

Block*	Block::m_pFree = NULL;
DWORD	Block::m_sizeFree = 0;
SRWLOCK	Block::m_lock = SRWLOCK_INIT;

HRESULT Block::Create(DWORD size, IMFMediaBuffer** ppBuffer)
{
	Block*	p;

	*ppBuffer = NULL;
	if (m_sizeFree != size) Clear();
	AcquireSRWLockExclusive(&m_lock);
	m_sizeFree = size;
	p = m_pFree;
	if (p != NULL) m_pFree = p->m_pNext;
	ReleaseSRWLockExclusive(&m_lock);
	if (p == NULL)
	{
		p = new Block;
		p->m_size = size;
		p->m_pData = (BYTE*)VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		if (p->m_pData == NULL)
		{
			delete p;
			return E_OUTOFMEMORY;
		}
	}
	p->m_pNext = NULL;
	p->m_length = 0;
	p->m_nb = 1;
	*ppBuffer = p;
	return S_OK;
}

void Block::Clear()
{
	Block*	p;
	Block*	pNext;

	AcquireSRWLockExclusive(&m_lock);
	p = m_pFree;
	m_pFree = NULL;
	m_sizeFree = 0;
	ReleaseSRWLockExclusive(&m_lock);
	for (; p != NULL; p = pNext)
	{
		pNext = p->m_pNext;
		VirtualFree(p->m_pData, 0, MEM_RELEASE);
		delete p;
	}
}

STDMETHODIMP Block::QueryInterface(REFIID id, void** ppObject)
{
	if (ppObject == NULL) return E_POINTER;
	*ppObject = NULL;
	if (id != __uuidof(IUnknown) && id != __uuidof(IMFMediaBuffer)) return E_NOINTERFACE;
	*ppObject = (IMFMediaBuffer*)this;
	AddRef();
	return S_OK;
}

STDMETHODIMP_(ULONG) Block::AddRef()
{
	return InterlockedIncrement(&m_nb);
}

STDMETHODIMP_(ULONG) Block::Release()
{
	LONG	nb = InterlockedDecrement(&m_nb);
	BOOL	bKeep;

	if (nb > 0) return nb;
	AcquireSRWLockExclusive(&m_lock);
	bKeep = (m_size == m_sizeFree);
	if (bKeep)
	{
		m_pNext = m_pFree;
		m_pFree = this;
	}
	ReleaseSRWLockExclusive(&m_lock);
	if (!bKeep)
	{
		VirtualFree(m_pData, 0, MEM_RELEASE);
		delete this;
	}
	return 0;
}

STDMETHODIMP Block::Lock(BYTE** ppData, DWORD* pMax, DWORD* pLength)
{
	if (ppData == NULL) return E_POINTER;
	*ppData = m_pData;
	if (pMax != NULL) *pMax = m_size;
	if (pLength != NULL) *pLength = m_length;
	return S_OK;
}

STDMETHODIMP Block::Unlock()
{
	return S_OK;
}

STDMETHODIMP Block::GetCurrentLength(DWORD* pLength)
{
	if (pLength == NULL) return E_POINTER;
	*pLength = m_length;
	return S_OK;
}

STDMETHODIMP Block::SetCurrentLength(DWORD length)
{
	if (length > m_size) return E_INVALIDARG;
	m_length = length;
	return S_OK;
}

STDMETHODIMP Block::GetMaxLength(DWORD* pMax)
{
	if (pMax == NULL) return E_POINTER;
	*pMax = m_size;
	return S_OK;
}

// Windows takes far more pictures than it can write at the moment, and a large one needs more than 12 MB. So this waits until
// only few of them are left. It keeps the last ones until it also has the sound for them, which is why it isn't fewer, and why
// this doesn't wait forever.

#define MAXTHREAD		6			// with more, it isn't faster, but it needs twice as much memory
#define MAXWAITING		12
#define WAITTIME		2000		// ms
#define CARDSPEED		50			// 0..100: good and quick. Without it, some cards take the best quality, and more time than the processor

static void WaitPictures(DWORD size)
{
	MF_SINK_WRITER_STATISTICS	info;
	DWORD						begin = GetTickCount();

	while (TRUE)
	{
		memset(&info, 0, sizeof(info));
		info.cb = sizeof(info);
		if (FAILED(g_pWriter->GetStatistics(g_picture, &info)) || info.dwByteCountQueued <= MAXWAITING * size) return;
		if (GetTickCount() - begin > WAITTIME) return;
		Sleep(1);
	}
}

static BOOL AddPictures()
{
	IMFMediaType*	pType = NULL;
	IMFMediaType*	pInput = NULL;
	IMFAttributes*	pEncoder = NULL;
	IMFMediaType*	p;
	SYSTEM_INFO		info;
	UINT32			bits;
	BOOL			bOK = FALSE;
	int				i, more;

	GetSystemInfo(&info);
	if (FAILED(g_pType(&pType)) || FAILED(g_pType(&pInput)) || FAILED(g_pAttributes(&pEncoder, 8))) goto end;
	for (i = 0; i < 2; i++)
	{
		p = i ? pInput : pType;
		p->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
		p->SetGUID(MF_MT_SUBTYPE, i ? MFVideoFormat_NV12 : MFVideoFormat_H264);
		p->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
		p->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
		p->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709);
		p->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
		p->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
		MFSetAttributeSize(p, MF_MT_FRAME_SIZE, g_format.dim.x, g_format.dim.y);
		MFSetAttributeRatio(p, MF_MT_FRAME_RATE, g_format.rate, 1);
		MFSetAttributeRatio(p, MF_MT_PIXEL_ASPECT_RATIO, 1, 1);
	}
	pType->SetUINT32(MF_MT_AVG_BITRATE, g_format.bits);
	pType->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High);
	pInput->SetUINT32(MF_MT_DEFAULT_STRIDE, g_format.dim.x);
	if (FAILED(g_pWriter->AddStream(pType, &g_picture))) goto end;

	// A scene with much in it may take more for a while. Not the best quality at the cost of time, which this encoder also
	// has: some of its pictures are broken then.
	pEncoder->SetUINT32(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_PeakConstrainedVBR);
	pEncoder->SetUINT32(CODECAPI_AVEncCommonMeanBitRate, g_format.bits);
	pEncoder->SetUINT32(CODECAPI_AVEncMPVGOPSize, 2 * g_format.rate);
	pEncoder->SetUINT32(CODECAPI_AVEncH264CABACEnable, 1);
	if (g_bCard) pEncoder->SetUINT32(CODECAPI_AVEncCommonQualityVsSpeed, CARDSPEED);
	else         pEncoder->SetUINT32(CODECAPI_AVEncNumWorkerThreads, min(info.dwNumberOfProcessors, MAXTHREAD));
	pEncoder->SetUINT32(CODECAPI_AVEncMPVDefaultBPictureCount, 0);	// with some, all pictures come too late for the sound

	// How much more is possible depends on the size of the pictures and on their number. If it is too much, all of it is
	// refused, and it must not go on with the usual values of Windows: then the pictures come too late.
	for (more = 12; more >= 3 && !bOK; more--)
	{
		bits = (UINT32)(min(g_format.bits, 80000000) / 4.0 * more);
		pEncoder->SetUINT32(CODECAPI_AVEncCommonMaxBitRate, bits);
		if (more == 3) // another Windows or another card can refuse something else
		{
			pEncoder->DeleteAllItems();
			pEncoder->SetUINT32(CODECAPI_AVEncMPVDefaultBPictureCount, 0);
			if (g_bCard) pEncoder->SetUINT32(CODECAPI_AVEncCommonQualityVsSpeed, CARDSPEED);
		}
		bOK = SUCCEEDED(g_pWriter->SetInputMediaType(g_picture, pInput, pEncoder));
	}

end:
	RELEASE(pType);
	RELEASE(pInput);
	RELEASE(pEncoder);
	return bOK;
}

static BOOL AddSounds()
{
	IMFMediaType*	pType = NULL;
	IMFMediaType*	pInput = NULL;
	IMFMediaType*	p;
	BOOL			bOK = FALSE;
	int				i;

	if (FAILED(g_pType(&pType)) || FAILED(g_pType(&pInput))) goto end;
	for (i = 0; i < 2; i++)
	{
		p = i ? pInput : pType;
		p->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
		p->SetGUID(MF_MT_SUBTYPE, i ? MFAudioFormat_PCM : MFAudioFormat_AAC);
		p->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
		p->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, VIDEO_SOUND);
		p->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2);
		p->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, i ? VIDEO_SOUND * 4 : 24000);
	}
	pInput->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
	bOK = SUCCEEDED(g_pWriter->AddStream(pType, &g_sound)) && SUCCEEDED(g_pWriter->SetInputMediaType(g_sound, pInput, NULL));

end:
	RELEASE(pType);
	RELEASE(pInput);
	return bOK;
}

// The parts of Windows for this stay ready until the program ends (no MFShutdown): in the middle of a video, they still have
// something to do in the background for a while after it is given up, and then the next one fails or the program crashes.

static void Leave()
{
	int		i;

	g_place = PLACENONE;
	g_bCard = FALSE;
	RELEASE(g_pWriter);
	if (g_pReader != NULL) g_pReader->Flush((DWORD)MF_SOURCE_READER_ALL_STREAMS);
	RELEASE(g_pReader);
	for (i = 0; i < MAXLAYER; i++) FreeFit(&g_fit[i]);
	free(g_pSign);
	g_pSign = NULL;
	g_maxSign = 0;
	Block::Clear();
}

// Is it really the graphics card? If it has no encoder, Windows takes the usual one without a word.

static BOOL IsCard()
{
	IMFSinkWriterEx*	pWriter = NULL;
	IMFTransform*		pPart = NULL;
	IMFAttributes*		pAttributes = NULL;
	GUID				kind;
	UINT32				bCard = FALSE;
	int					i;

	if (FAILED(g_pWriter->QueryInterface(__uuidof(IMFSinkWriterEx), (void**)&pWriter))) return FALSE;
	for (i = 0; !bCard && SUCCEEDED(pWriter->GetTransformForStream(g_picture, i, &kind, &pPart)); i++)
	{
		if (kind == MFT_CATEGORY_VIDEO_ENCODER && SUCCEEDED(pPart->GetAttributes(&pAttributes)) && pAttributes != NULL)
		{
			if (FAILED(pAttributes->GetUINT32(MF_TRANSFORM_ASYNC, &bCard))) bCard = FALSE;	// only those of a card work like that
		}
		RELEASE(pAttributes);
		RELEASE(pPart);
	}
	RELEASE(pWriter);
	return bCard;
}

static void RemoveFile()
{
	int		i;

	for (i = 0; g_temp[0] != 0 && !DeleteFileW(g_temp) && i < 50; i++) // sometimes, Windows still has it for a moment
	{
		if (GetLastError() != ERROR_SHARING_VIOLATION && GetLastError() != ERROR_ACCESS_DENIED) break;
		Sleep(20);
	}
}

static int OpenWriter(BOOL bCard)
{
	IMFAttributes*	pAttributes = NULL;
	HRESULT			hr;

	g_bCard = bCard;
	hr = g_pAttributes(&pAttributes, 2);
	if (SUCCEEDED(hr)) hr = pAttributes->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4);
	if (SUCCEEDED(hr) && bCard) hr = pAttributes->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
	if (SUCCEEDED(hr)) hr = g_pNewWriter(g_temp, NULL, pAttributes, &g_pWriter);
	RELEASE(pAttributes);
	if (FAILED(hr)) return GetProblem(hr);
	if (!AddPictures() || (g_format.bSound && !AddSounds()) || (bCard && !IsCard())) return VIDEO_NOTHERE;
	hr = g_pWriter->BeginWriting();
	return SUCCEEDED(hr) ? VIDEO_OK : GetProblem(hr);
}

int VideoOpen(const WCHAR* pPath, const VideoFormat* pFormat)
{
	static BOOL	bNoCard = FALSE;
	int		length, result = VIDEO_FAILED;

	VideoCancel();
	if (!FindParts()) return VIDEO_NOTHERE;
	length = (int)wcslen(pPath) - 4;			// without ".mp4": Windows only reads it with this end
	if (length <= 0 || length + 10 > (int)(sizeof(g_temp) / sizeof(WCHAR))) return VIDEO_FAILED;
	g_format = *pFormat;
	g_nbPicture = 0;
	g_nbSound = 0;
	g_state = VIDEO_OK;
	wcscpy(g_path, pPath);
	wcscpy(g_temp, pPath);
	wcscpy(g_temp + length, L".part.mp4");

	if (!g_bStarted) CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	if (!g_bStarted && FAILED(g_pStartup(MF_VERSION, MFSTARTUP_NOSOCKET)))
	{
		g_temp[0] = 0;
		Leave();
		return VIDEO_NOTHERE;
	}
	g_bStarted = TRUE;

	if (pFormat->bCard && !bNoCard)
	{
		result = OpenWriter(TRUE);
		if (result != VIDEO_OK)
		{
			bNoCard = (result == VIDEO_NOTHERE);	// it isn't tried again
			RELEASE(g_pWriter);
			RemoveFile();
		}
	}
	if (result != VIDEO_OK) result = OpenWriter(FALSE);
	if (result != VIDEO_OK) VideoCancel();
	return result;
}

BOOL VideoUsesCard()
{
	return g_bCard;
}

// What is seen changes how much is needed, so nobody knows it before.

double VideoGetExpected(int nb)
{
	MF_SINK_WRITER_STATISTICS	info;

	memset(&info, 0, sizeof(info));
	info.cb = sizeof(info);
	if (g_pWriter == NULL || FAILED(g_pWriter->GetStatistics(g_picture, &info)) || info.qwNumSamplesProcessed < 5 * g_format.rate) return 0;
	return (double)info.qwByteCountProcessed / info.qwNumSamplesProcessed * nb + (g_format.bSound ? 24000.0 * nb / g_format.rate : 0);
}

static HRESULT AddSample(DWORD part, IMFMediaBuffer* pBuffer, DWORD size, LONGLONG time, LONGLONG end)
{
	IMFSample*	pSample = NULL;
	HRESULT		hr = pBuffer->SetCurrentLength(size);

	if (SUCCEEDED(hr)) hr = g_pSample(&pSample);
	if (SUCCEEDED(hr)) hr = pSample->AddBuffer(pBuffer);
	if (SUCCEEDED(hr)) hr = pSample->SetSampleTime(time);
	if (SUCCEEDED(hr)) hr = pSample->SetSampleDuration(end - time);
	if (SUCCEEDED(hr)) hr = g_pWriter->WriteSample(part, pSample);
	RELEASE(pSample);
	return hr;
}

// It waits if Windows still has enough to do with the last pictures.

int VideoAddPicture(const VideoLayer* pLayer, int nb)
{
	IMFMediaBuffer*	pBuffer = NULL;
	BYTE*			pData = NULL;
	DWORD			size = g_format.dim.x * g_format.dim.y * 3 / 2;
	HRESULT			hr;
	Sign*			pNew;

	if (g_pWriter == NULL || g_state != VIDEO_OK) return (g_state != VIDEO_OK) ? g_state : VIDEO_FAILED;
	if (g_nbPicture == g_maxSign)
	{
		pNew = (Sign*)realloc(g_pSign, (g_maxSign * 2 + 1000) * sizeof(Sign));
		if (pNew == NULL) return g_state = VIDEO_FAILED;
		g_pSign = pNew;
		g_maxSign = g_maxSign * 2 + 1000;
	}

	WaitPictures(size);
	hr = Block::Create(size, &pBuffer);
	if (SUCCEEDED(hr)) hr = pBuffer->Lock(&pData, NULL, NULL);
	if (SUCCEEDED(hr))
	{
		if (!MakePicture(pLayer, nb, g_format.dim, pData)) hr = E_OUTOFMEMORY;
		else MakeSign(pData, g_format.dim.x, g_format.dim, &g_pSign[g_nbPicture]);
		pBuffer->Unlock();
	}
	if (SUCCEEDED(hr)) hr = AddSample(g_picture, pBuffer, size, GetPictureTime(g_nbPicture), GetPictureTime(g_nbPicture + 1));
	RELEASE(pBuffer);
	if (FAILED(hr)) return g_state = GetProblem(hr);
	g_nbPicture++;
	return VIDEO_OK;
}

int VideoAddSound(const short* pSample, int nb)
{
	IMFMediaBuffer*	pBuffer = NULL;
	BYTE*			pData = NULL;
	HRESULT			hr;

	if (g_pWriter == NULL || g_state != VIDEO_OK) return (g_state != VIDEO_OK) ? g_state : VIDEO_FAILED;
	if (!g_format.bSound || nb <= 0) return VIDEO_OK;
	hr = g_pBuffer(4 * nb, &pBuffer);
	if (SUCCEEDED(hr)) hr = pBuffer->Lock(&pData, NULL, NULL);
	if (SUCCEEDED(hr))
	{
		memcpy(pData, pSample, 4 * nb);
		pBuffer->Unlock();
		hr = AddSample(g_sound, pBuffer, 4 * nb, g_nbSound * 10000000 / VIDEO_SOUND, (g_nbSound + nb) * 10000000 / VIDEO_SOUND);
	}
	RELEASE(pBuffer);
	if (FAILED(hr)) return g_state = GetProblem(hr);
	g_nbSound += nb;
	return VIDEO_OK;
}

int VideoClose()
{
	HRESULT		hr;

	if (g_pWriter == NULL || g_state != VIDEO_OK) return (g_state != VIDEO_OK) ? g_state : VIDEO_FAILED;
	hr = (g_nbPicture > 0) ? g_pWriter->Finalize() : E_FAIL;
	RELEASE(g_pWriter);
	if (FAILED(hr)) g_state = GetProblem(hr);
	return g_state;
}

void VideoCancel()
{
	Leave();
	RemoveFile();
	g_temp[0] = 0;
	g_state = VIDEO_FAILED;
}

/////////////////////////////////////////////////////////////////////////////
// Is the finished file all right?

// First, all its pictures and sounds are counted, and their times are looked at. That is quick, because nothing has to be
// decoded. Then some places are really looked at: do they show what they should?

#define NBPLACE			12
#define NBLOOK			3			// so many pictures at each place
#define MAXTRY			4
#define READTIME		40			// ms for each call
#define SIGNNEAR		5			// so far from how bright it should be, on average...
#define SIGNFAR			14			// ...and at most

static int				g_nbTry;		// so often it didn't work at this place
static int				g_count;
static LONGLONG			g_countSound;	// 100 ns
static DWORD			g_readPicture;	// the numbers of the parts may be others in the file
static BOOL				g_bEndPicture, g_bEndSound;

static BOOL OpenReader(BOOL bLook)
{
	IMFMediaType*	pType = NULL;
	GUID			major;
	BOOL			bOK;

	RELEASE(g_pReader);
	if (FAILED(g_pNewReader(g_temp, NULL, &g_pReader))) return FALSE;
	if (!bLook)
	{
		for (g_readPicture = 0; ; g_readPicture++)
		{
			if (FAILED(g_pReader->GetNativeMediaType(g_readPicture, 0, &pType))) return FALSE;
			bOK = SUCCEEDED(pType->GetMajorType(&major)) && major == MFMediaType_Video;
			RELEASE(pType);
			if (bOK) return TRUE;
		}
	}
	g_pReader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
	if (FAILED(g_pReader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE))) return FALSE;
	if (FAILED(g_pType(&pType))) return FALSE;
	pType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
	pType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
	bOK = SUCCEEDED(g_pReader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, pType));
	RELEASE(pType);
	return bOK;
}

static BOOL IsAlike(const Sign* p1, const Sign* p2)
{
	int		i, away, sum = 0;

	for (i = 0; i < SIGNX * SIGNY; i++)
	{
		away = abs(p1->part[0][i] - p2->part[0][i]);
		if (away > SIGNFAR) return FALSE;
		sum += away;
	}
	return sum <= SIGNNEAR * SIGNX * SIGNY;
}

// Is this picture the one that belongs to its time?

static BOOL LookAt(IMFSample* pSample, LONGLONG time)
{
	IMFMediaBuffer*	pBuffer = NULL;
	IMFMediaType*	pType = NULL;
	BYTE*			pData = NULL;
	DWORD			size;
	UINT32			line = g_format.dim.x;
	int				picture = (int)((time * g_format.rate + 5000000) / 10000000);
	Sign			sign;
	BOOL			bOK = FALSE;

	if (picture < 0 || picture >= g_nbPicture || _abs64(time - GetPictureTime(picture)) > 5000) return FALSE;
	if (SUCCEEDED(g_pReader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &pType)))
	{
		pType->GetUINT32(MF_MT_DEFAULT_STRIDE, &line);
		RELEASE(pType);
	}
	if (FAILED(pSample->ConvertToContiguousBuffer(&pBuffer))) return FALSE;
	if (SUCCEEDED(pBuffer->Lock(&pData, NULL, &size)))
	{
		if ((int)line >= g_format.dim.x && size >= line * g_format.dim.y)
		{
			MakeSign(pData, line, g_format.dim, &sign);
			bOK = IsAlike(&sign, &g_pSign[picture]);
		}
		pBuffer->Unlock();
	}
	RELEASE(pBuffer);
	return bOK;
}

static BOOL CountNext()
{
	static LONGLONG	last;
	IMFSample*		pSample = NULL;
	LONGLONG		time, life;
	DWORD			part, flags;
	HRESULT			hr;

	if (g_count == 0) last = -1;
	hr = g_pReader->ReadSample((DWORD)MF_SOURCE_READER_ANY_STREAM, 0, &part, &flags, &time, &pSample);
	if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR)) return FALSE;
	if (pSample != NULL)
	{
		if (part == g_readPicture)
		{
			if (_abs64(time - GetPictureTime(g_count)) > 5000 || time <= last) g_count = -g_nbPicture;		// a hole
			last = time;
			g_count++;
		}
		else if (SUCCEEDED(pSample->GetSampleDuration(&life))) g_countSound = time + life;
		RELEASE(pSample);
	}
	if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
	{
		if (part == g_readPicture) g_bEndPicture = TRUE;
		else g_bEndSound = TRUE;
	}
	return TRUE;
}

static BOOL LookNext(int place)
{
	IMFSample*	pSample = NULL;
	PROPVARIANT	var;
	LONGLONG	time, from;
	DWORD		flags;
	int			nb = 0;

	from = GetPictureTime((g_nbPicture - 1) * place / (NBPLACE - 1));
	memset(&var, 0, sizeof(var));
	var.vt = VT_I8;
	var.hVal.QuadPart = from;
	if (FAILED(g_pReader->SetCurrentPosition(GUID_NULL, var))) return FALSE;
	while (nb < NBLOOK)
	{
		if (FAILED(g_pReader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, NULL, &flags, &time, &pSample))) return FALSE;
		if (flags & MF_SOURCE_READERF_ERROR) return FALSE;
		if (pSample != NULL)
		{
			if (time >= from - 5000)
			{
				if (!LookAt(pSample, time))
				{
					RELEASE(pSample);
					return FALSE;
				}
				nb++;
			}
			RELEASE(pSample);
		}
		if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
	}
	return nb > 0;
}

int VideoCheck(double* pDone)
{
	DWORD	begin = GetTickCount();

	*pDone = 0;
	if (g_state != VIDEO_OK) return g_state;
	if (g_place == PLACENONE)
	{
		g_place = -1;
		g_count = 0;
		g_countSound = 0;
		g_bEndPicture = g_bEndSound = FALSE;
		if (!OpenReader(FALSE)) return g_state = VIDEO_WRONG;
	}

	while (g_place == -1)
	{
		if (!CountNext()) return g_state = VIDEO_WRONG;
		if (g_bEndPicture && (g_bEndSound || !g_format.bSound))
		{
			if (g_count != g_nbPicture) return g_state = VIDEO_WRONG;
			if (g_format.bSound && _abs64(g_countSound - g_nbSound * 10000000 / VIDEO_SOUND) > 2000000) return g_state = VIDEO_WRONG;
			g_place = g_nbTry = 0;
			RELEASE(g_pReader);
			break;
		}
		if (GetTickCount() - begin >= READTIME)
		{
			*pDone = 0.5 * max(g_count, 0) / g_nbPicture;
			return VIDEO_OK;
		}
	}

	// What is in it can only be looked at if this Windows can also show such videos. The file is complete, so it is kept anyway.
	// If a place isn't right, it can also be this Windows that has a problem: it gets another chance.
	*pDone = 0.5 + 0.5 * g_place / NBPLACE;
	if (g_pReader == NULL && !OpenReader(TRUE))
	{
		RELEASE(g_pReader);
		if (++g_nbTry < MAXTRY) return VIDEO_OK;
		g_place = NBPLACE;
	}
	else if (!LookNext(g_place))
	{
		RELEASE(g_pReader);
		return (++g_nbTry < MAXTRY) ? VIDEO_OK : (g_state = VIDEO_WRONG);
	}
	else g_place++, g_nbTry = 0;
	*pDone = 0.5 + 0.5 * g_place / NBPLACE;
	if (g_place < NBPLACE) return VIDEO_OK;

	*pDone = 1;
	Leave();
	if (!MoveFileExW(g_temp, g_path, MOVEFILE_REPLACE_EXISTING)) return g_state = VIDEO_FAILED;
	g_temp[0] = 0;
	return VIDEO_OK;
}
