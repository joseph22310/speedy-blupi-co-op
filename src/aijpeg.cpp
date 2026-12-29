// AiJpeg.cpp
//

#include <windows.h>
#include <math.h>
#include <vector>
#include "aibuild.h"

// Not in the original: a picture as JPEG, for the AI helper (aihelp.h). The AI apps only take pictures up to some size, and as
// PNG a picture of a level is often too large. This is the usual kind (ISO 10918-1, "baseline"), with the tables of its annex K.

static const BYTE	table_zigzag[64] =
{
	0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

static const BYTE	table_quant[2][64] =	// how exact: for the light, and for the color
{
	{
		16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56, 14, 17, 22, 29, 51, 87, 80, 62,
		18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113, 92, 49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99
	},
	{
		17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99,
		99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99
	}
};

// The codes: how many have 1, 2... 16 bits, and what they mean.

static const BYTE	table_nbDC[2][16] =
{
	{ 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0 },
	{ 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0 }
};
static const BYTE	table_DC[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

static const BYTE	table_nbAC[2][16] =
{
	{ 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7D },
	{ 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 }
};
static const BYTE	table_AC[2][162] =
{
	{
		0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08,
		0x23, 0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28,
		0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
		0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
		0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6,
		0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2,
		0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA
	},
	{
		0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
		0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15, 0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26,
		0x27, 0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
		0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
		0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4,
		0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA,
		0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA
	}
};

struct HuffCode
{
	WORD	code;
	BYTE	nb;			// bits
};

struct JpegOut
{
	std::vector<BYTE>*	pOut;
	DWORD				bits;
	int					nb;
};

static void MakeCodes(const BYTE* pNb, const BYTE* pValue, HuffCode* pCode)
{
	int		i, j, code = 0;

	for (i = 0; i < 16; i++, code <<= 1)
	{
		for (j = 0; j < pNb[i]; j++, pValue++, code++)
		{
			pCode[*pValue].code = (WORD)code;
			pCode[*pValue].nb   = (BYTE)(i + 1);
		}
	}
}

static void PutBits(JpegOut* pOut, DWORD value, int nb)
{
	pOut->bits = pOut->bits << nb | value;
	for (pOut->nb += nb; pOut->nb >= 8; pOut->nb -= 8)
	{
		BYTE	byte = (BYTE)(pOut->bits >> (pOut->nb - 8));

		pOut->pOut->push_back(byte);
		if (byte == 0xFF) pOut->pOut->push_back(0);
	}
}

// How many bits a value needs, and then these bits

static int GetNbBits(int value)
{
	int		nb;

	for (nb = 0, value = abs(value); value != 0; value >>= 1) nb++;
	return nb;
}

static void PutValue(JpegOut* pOut, int value, int nb)
{
	if (nb > 0) PutBits(pOut, ((value < 0) ? value - 1 : value) & ((1 << nb) - 1), nb);
}

static void Transform(float* p, const float cosine[8][8])		// in both directions
{
	float	temp[64], sum;
	int		i, j, k;

	for (i = 0; i < 8; i++)
	{
		for (j = 0; j < 8; j++)
		{
			for (k = 0, sum = 0; k < 8; k++) sum += p[i * 8 + k] * cosine[j][k];
			temp[i * 8 + j] = sum;
		}
	}
	for (i = 0; i < 8; i++)
	{
		for (j = 0; j < 8; j++)
		{
			for (k = 0, sum = 0; k < 8; k++) sum += temp[k * 8 + i] * cosine[j][k];
			p[j * 8 + i] = sum;
		}
	}
}

static void PutBlock(JpegOut* pOut, const int* pValue, int* pLast, const HuffCode* pDC, const HuffCode* pAC)
{
	int		i, run, nb, diff = pValue[0] - *pLast;

	*pLast = pValue[0];
	nb = GetNbBits(diff);
	PutBits(pOut, pDC[nb].code, pDC[nb].nb);
	PutValue(pOut, diff, nb);
	for (i = 1, run = 0; i < 64; i++)
	{
		if (pValue[i] == 0)
		{
			run++;
			continue;
		}
		for (; run >= 16; run -= 16) PutBits(pOut, pAC[0xF0].code, pAC[0xF0].nb);
		nb = GetNbBits(pValue[i]);
		PutBits(pOut, pAC[run << 4 | nb].code, pAC[run << 4 | nb].nb);
		PutValue(pOut, pValue[i], nb);
		run = 0;
	}
	if (run > 0) PutBits(pOut, pAC[0].code, pAC[0].nb);
}

static void Put16(std::vector<BYTE>* pOut, int value)
{
	pOut->push_back((BYTE)(value >> 8));
	pOut->push_back((BYTE)value);
}

static void PutTable(std::vector<BYTE>* pOut, int number, const BYTE* pNb, const BYTE* pValue)
{
	int		i, nb;

	for (i = 0, nb = 0; i < 16; i++) nb += pNb[i];
	Put16(pOut, 0xFFC4);
	Put16(pOut, 19 + nb);
	pOut->push_back((BYTE)number);
	pOut->insert(pOut->end(), pNb, pNb + 16);
	pOut->insert(pOut->end(), pValue, pValue + nb);
}

// quality: 1 (small) to 100. Each pixel is 0xRRGGBB.

BOOL AiJpeg(const DWORD* pPixel, int dx, int dy, int quality, std::vector<BYTE>* pOut)
{
	static const BYTE	head[] = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 16, 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1, 0, 1, 0, 0 };
	static HuffCode	codeDC[2][256], codeAC[2][256];
	float	cosine[8][8], block[3][64];
	int		quant[2][64], value[64], last[3] = { 0, 0, 0 };
	int		i, j, x, y, k, table, scale = (quality < 50) ? 5000 / max(quality, 1) : 200 - 2 * min(quality, 100);
	JpegOut	out = { pOut, 0, 0 };

	if (dx <= 0 || dy <= 0 || dx > 65535 || dy > 65535) return FALSE;
	pOut->assign(head, head + sizeof(head));
	for (i = 0; i < 2; i++)
	{
		MakeCodes(table_nbDC[i], table_DC, codeDC[i]);
		MakeCodes(table_nbAC[i], table_AC[i], codeAC[i]);
		Put16(pOut, 0xFFDB);
		Put16(pOut, 67);
		pOut->push_back((BYTE)i);
		for (j = 0; j < 64; j++)
		{
			quant[i][j] = min(max((table_quant[i][table_zigzag[j]] * scale + 50) / 100, 1), 255);
			pOut->push_back((BYTE)quant[i][j]);
		}
	}
	Put16(pOut, 0xFFC0);
	Put16(pOut, 17);
	pOut->push_back(8);
	Put16(pOut, dy);
	Put16(pOut, dx);
	pOut->push_back(3);
	for (i = 0; i < 3; i++)
	{
		pOut->push_back((BYTE)(i + 1));
		pOut->push_back(0x11);
		pOut->push_back((BYTE)(i > 0));
	}
	for (i = 0; i < 2; i++)
	{
		PutTable(pOut, i, table_nbDC[i], table_DC);
		PutTable(pOut, 0x10 | i, table_nbAC[i], table_AC[i]);
	}
	Put16(pOut, 0xFFDA);
	Put16(pOut, 12);
	pOut->push_back(3);
	for (i = 0; i < 3; i++)
	{
		pOut->push_back((BYTE)(i + 1));
		pOut->push_back((i > 0) ? 0x11 : 0);
	}
	pOut->push_back(0);
	pOut->push_back(63);
	pOut->push_back(0);

	for (i = 0; i < 8; i++)
	{
		for (j = 0; j < 8; j++) cosine[i][j] = (float)(((i == 0) ? sqrt(0.125) : 0.5) * cos((2 * j + 1) * i * 3.14159265358979 / 16));
	}
	for (y = 0; y < dy; y += 8)
	{
		for (x = 0; x < dx; x += 8)
		{
			for (j = 0; j < 8; j++)
			{
				const DWORD*	pRow = pPixel + min(y + j, dy - 1) * dx;

				for (i = 0; i < 8; i++)
				{
					DWORD	pixel = pRow[min(x + i, dx - 1)];
					float	r = (float)(pixel >> 16 & 0xFF), g = (float)(pixel >> 8 & 0xFF), b = (float)(pixel & 0xFF);

					block[0][j * 8 + i] = 0.299f * r + 0.587f * g + 0.114f * b - 128;
					block[1][j * 8 + i] = -0.168736f * r - 0.331264f * g + 0.5f * b;
					block[2][j * 8 + i] = 0.5f * r - 0.418688f * g - 0.081312f * b;
				}
			}
			for (k = 0; k < 3; k++)
			{
				table = (k > 0);
				Transform(block[k], cosine);
				for (i = 0; i < 64; i++) value[i] = (int)floor(block[k][table_zigzag[i]] / quant[table][i] + 0.5f);
				PutBlock(&out, value, &last[k], codeDC[table], codeAC[table]);
			}
		}
	}
	PutBits(&out, 0x7F, 7);			// the rest of the last byte
	Put16(pOut, 0xFFD9);
	return TRUE;
}

std::string AiBase64(const BYTE* pData, int size)
{
	static const char	table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string	text;
	DWORD		value;
	int			i, j, nb;

	text.reserve(size / 3 * 4 + 4);
	for (i = 0; i < size; i += 3)
	{
		nb = min(size - i, 3);
		for (j = 0, value = 0; j < 3; j++) value = value << 8 | ((j < nb) ? pData[i + j] : 0);
		for (j = 0; j < 4; j++) text += (j <= nb) ? table[value >> (18 - 6 * j) & 63] : '=';
	}
	return text;
}
