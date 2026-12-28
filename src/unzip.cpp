// Unzip.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "unzip.h"

// Not in the original: reads the files in a zip file. It knows the two ways that almost all of them use: files that are only
// stored, and those that are packed with "deflate" (RFC 1951). Nothing in the file is trusted: it can be damaged.

#define ZIP_END			0x06054B50
#define ZIP_CENTRAL		0x02014B50
#define ZIP_LOCAL		0x04034B50
#define DIMEND			22
#define DIMCENTRAL		46
#define DIMLOCAL		30
#define MAXCENTRAL		(64 * 1024 * 1024)
#define FLAG_SECRET		0x0001		// it needs a password
#define FLAG_UTF8		0x0800

static DWORD Get2(const BYTE* p)
{
	return p[0] | (p[1] << 8);
}

static DWORD Get4(const BYTE* p)
{
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((DWORD)p[3] << 24);
}

static BYTE* ReadAt(FILE* pFile, DWORD offset, DWORD size)
{
	BYTE*	pData;

	if ( offset > 0x7FFFFFFF || fseek(pFile, offset, SEEK_SET) != 0 )  return NULL;
	pData = (BYTE*)malloc(size + 1);
	if ( pData != NULL && fread(pData, 1, size, pFile) == size )  return pData;
	free(pData);
	return NULL;
}

// Tells pUse all files that are in it, until it returns FALSE. Returns how many there are, or -1 if this is no good zip file.

int ZipCount(FILE* pFile, BOOL (*pUse)(const ZipEntry* pEntry, void* pData), void* pData)
{
	ZipEntry	entry;
	BYTE*		pEnd;
	BYTE*		pCentral;
	BYTE*		p;
	DWORD		size, last, i, nb, dim, begin, lgName, lgAll, move;
	long		end;

	if ( fseek(pFile, 0, SEEK_END) != 0 )  return -1;
	end = ftell(pFile);
	if ( end < DIMEND )  return -1;
	size = end;

	// Its end tells where the list is. A comment can come behind it.
	last = min(size, DIMEND + 0xFFFF);
	pEnd = ReadAt(pFile, size - last, last);
	if ( pEnd == NULL )  return -1;
	for ( i=last-DIMEND ; ; i-- )
	{
		if ( Get4(pEnd + i) == ZIP_END && i + DIMEND + Get2(pEnd + i + 20) <= last )  break;
		if ( i > 0 )  continue;
		free(pEnd);
		return -1;
	}
	nb    = Get2(pEnd + i + 10);
	dim   = Get4(pEnd + i + 12);
	begin = Get4(pEnd + i + 16);
	end   = size - last + i;		// here the list ends
	free(pEnd);
	if ( dim > (DWORD)end || dim > MAXCENTRAL || begin > (DWORD)end - dim )  return -1;
	move  = end - dim - begin;		// something else is before the zip file
	pCentral = ReadAt(pFile, begin + move, dim);
	if ( pCentral == NULL )  return -1;

	p = pCentral;
	for ( i=0 ; i<nb ; i++ )
	{
		if ( dim < DIMCENTRAL || Get4(p) != ZIP_CENTRAL )  break;
		lgName = Get2(p + 28);
		lgAll  = DIMCENTRAL + lgName + Get2(p + 30) + Get2(p + 32);
		if ( lgAll > dim )  break;

		ZeroMemory(&entry, sizeof(entry));
		entry.flags  = (WORD)Get2(p + 8);
		entry.method = (WORD)Get2(p + 10);
		entry.crc    = Get4(p + 16);
		entry.packed = Get4(p + 20);
		entry.size   = Get4(p + 24);
		entry.offset = Get4(p + 42) + move;
		if ( lgName > 0 && MultiByteToWideChar((entry.flags & FLAG_UTF8) ? CP_UTF8 : CP_OEMCP, 0, (const char*)p + DIMCENTRAL, lgName, entry.name, MAX_PATH - 1) > 0 )
		{
			if ( !pUse(&entry, pData) )  break;
		}
		p   += lgAll;
		dim -= lgAll;
	}
	free(pCentral);
	return i;
}

/////////////////////////////////////////////////////////////////////////////

typedef struct
{
	const BYTE*	pIn;
	const BYTE*	pInEnd;
	DWORD		bits;			// that have been read, but not used
	int			nbBit;
	BYTE*		pOut;
	DWORD		size;			// so much must come out
	DWORD		pos;
	BOOL		bBad;
}
Packed;

#define MAXCODEBIT	15
#define MAXLENGTH	288
#define MAXDISTANCE	32

typedef struct
{
	WORD	count[MAXCODEBIT + 1];	// how many codes have so many bits
	WORD	symbol[MAXLENGTH];		// in the order of their codes
}
Code;

static int GetBits(Packed* p, int nb)
{
	int		value;

	while ( p->nbBit < nb )
	{
		if ( p->pIn == p->pInEnd )
		{
			p->bBad = TRUE;
			return 0;
		}
		p->bits |= (DWORD)*p->pIn++ << p->nbBit;
		p->nbBit += 8;
	}
	value = p->bits & ((1 << nb) - 1);
	p->bits >>= nb;
	p->nbBit -= nb;
	return value;
}

// The number of bits of all symbols gives their codes. Returns FALSE if there would be too many.

static BOOL MakeCode(Code* pCode, const BYTE* pLength, int nb)
{
	WORD	first[MAXCODEBIT + 2];
	int		i, left = 1;

	ZeroMemory(pCode, sizeof(Code));
	for ( i=0 ; i<nb ; i++ )  pCode->count[pLength[i]] ++;
	pCode->count[0] = 0;
	first[1] = 0;
	for ( i=1 ; i<=MAXCODEBIT ; i++ )
	{
		left = 2*left - pCode->count[i];
		if ( left < 0 )  return FALSE;
		first[i + 1] = first[i] + pCode->count[i];
	}
	for ( i=0 ; i<nb ; i++ )
	{
		if ( pLength[i] != 0 )  pCode->symbol[first[pLength[i]]++] = i;
	}
	return TRUE;
}

static int GetSymbol(Packed* p, const Code* pCode)
{
	int		i, code = 0, first = 0, index = 0;

	for ( i=1 ; i<=MAXCODEBIT && !p->bBad ; i++ )
	{
		code |= GetBits(p, 1);
		if ( code - first < pCode->count[i] )  return pCode->symbol[index + code - first];
		index += pCode->count[i];
		first  = (first + pCode->count[i]) << 1;
		code <<= 1;
	}
	p->bBad = TRUE;
	return 0;
}

static void PutByte(Packed* p, BYTE value)
{
	if ( p->pos < p->size )  p->pOut[p->pos++] = value;
	else                     p->bBad = TRUE;
}

static void CodedBlock(Packed* p, const Code* pLength, const Code* pDistance)
{
	static const WORD	length[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
	static const BYTE	lengthBit[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
	static const WORD	distance[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
	int			symbol, nb;
	DWORD		back;

	while ( !p->bBad )
	{
		symbol = GetSymbol(p, pLength);
		if ( p->bBad || symbol == 256 )  return;
		if ( symbol < 256 )
		{
			PutByte(p, symbol);
			continue;
		}
		symbol -= 257;
		if ( symbol >= 29 )  break;
		nb     = length[symbol] + GetBits(p, lengthBit[symbol]);
		symbol = GetSymbol(p, pDistance);
		if ( p->bBad || symbol >= 30 )  break;
		back   = distance[symbol] + GetBits(p, (symbol < 4) ? 0 : symbol / 2 - 1);
		if ( back > p->pos )  break;
		for ( ; nb>0 && !p->bBad ; nb-- )  PutByte(p, p->pOut[p->pos - back]);
	}
	p->bBad = TRUE;
}

static void FixedBlock(Packed* p)
{
	Code	length, distance;
	BYTE	bits[MAXLENGTH];

	memset(bits, 8, 144);
	memset(bits + 144, 9, 112);
	memset(bits + 256, 7, 24);
	memset(bits + 280, 8, 8);
	MakeCode(&length, bits, MAXLENGTH);
	memset(bits, 5, 30);
	MakeCode(&distance, bits, 30);
	CodedBlock(p, &length, &distance);
}

static void DynamicBlock(Packed* p)
{
	static const BYTE	order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
	Code	length, distance;
	BYTE	bits[MAXLENGTH + MAXDISTANCE];
	int		nbLength = GetBits(p, 5) + 257, nbDistance = GetBits(p, 5) + 1, nb = GetBits(p, 4) + 4;
	int		i, symbol, repeat;
	BYTE	value;

	if ( p->bBad || nbLength > 286 || nbDistance > 30 )
	{
		p->bBad = TRUE;
		return;
	}
	ZeroMemory(bits, sizeof(bits));
	for ( i=0 ; i<nb ; i++ )  bits[order[i]] = GetBits(p, 3);
	if ( !MakeCode(&length, bits, 19) )  p->bBad = TRUE;

	for ( i=0 ; i<nbLength+nbDistance && !p->bBad ; )
	{
		symbol = GetSymbol(p, &length);
		if ( symbol < 16 )
		{
			bits[i++] = symbol;
			continue;
		}
		value = 0;
		if ( symbol == 16 )
		{
			if ( i == 0 )
			{
				p->bBad = TRUE;
				return;
			}
			value  = bits[i - 1];
			repeat = 3 + GetBits(p, 2);
		}
		else if ( symbol == 17 )  repeat = 3 + GetBits(p, 3);
		else                      repeat = 11 + GetBits(p, 7);
		if ( i + repeat > nbLength + nbDistance )
		{
			p->bBad = TRUE;
			return;
		}
		for ( ; repeat>0 ; repeat-- )  bits[i++] = value;
	}
	if ( p->bBad )  return;
	if ( !MakeCode(&length, bits, nbLength) || !MakeCode(&distance, bits + nbLength, nbDistance) )
	{
		p->bBad = TRUE;
		return;
	}
	CodedBlock(p, &length, &distance);
}

static void StoredBlock(Packed* p)
{
	DWORD	nb;

	p->bits  = 0;		// it begins with a whole byte
	p->nbBit = 0;
	if ( p->pInEnd - p->pIn < 4 || (Get2(p->pIn) ^ Get2(p->pIn + 2)) != 0xFFFF )
	{
		p->bBad = TRUE;
		return;
	}
	nb = Get2(p->pIn);
	p->pIn += 4;
	if ( nb > (DWORD)(p->pInEnd - p->pIn) || nb > p->size - p->pos )
	{
		p->bBad = TRUE;
		return;
	}
	memcpy(p->pOut + p->pos, p->pIn, nb);
	p->pIn += nb;
	p->pos += nb;
}

BOOL Inflate(const BYTE* pIn, DWORD packed, BYTE* pOut, DWORD size)
{
	Packed	data = { pIn, pIn + packed, 0, 0, pOut, size, 0, FALSE };
	int		type;
	BOOL	bLast;

	do
	{
		bLast = GetBits(&data, 1);
		type  = GetBits(&data, 2);
		if ( data.bBad )     return FALSE;
		if ( type == 0 )        StoredBlock(&data);
		else if ( type == 1 )   FixedBlock(&data);
		else if ( type == 2 )   DynamicBlock(&data);
		else                    return FALSE;
	}
	while ( !bLast && !data.bBad );
	return !data.bBad && data.pos == size;
}

static DWORD GetZipCrc(const BYTE* pData, DWORD size)
{
	DWORD	crc = 0xFFFFFFFF, i;
	int		bit;

	for ( i=0 ; i<size ; i++ )
	{
		crc ^= pData[i];
		for ( bit=0 ; bit<8 ; bit++ )  crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
	}
	return ~crc;
}

// Returns one of the files, or NULL if it can't be read, or if it has more than so many bytes. It must be freed with free.

BYTE* ZipRead(FILE* pFile, const ZipEntry* pEntry, DWORD max)
{
	BYTE*	pHead;
	BYTE*	pPacked;
	BYTE*	pData;
	DWORD	offset;
	BOOL	bOK;

	if ( (pEntry->flags & FLAG_SECRET) || (pEntry->method != 0 && pEntry->method != 8) )  return NULL;
	if ( pEntry->size > max || pEntry->packed > 2*max )  return NULL;
	pHead = ReadAt(pFile, pEntry->offset, DIMLOCAL);
	if ( pHead == NULL )  return NULL;
	bOK    = (Get4(pHead) == ZIP_LOCAL);
	offset = pEntry->offset + DIMLOCAL + Get2(pHead + 26) + Get2(pHead + 28);
	free(pHead);
	pPacked = bOK ? ReadAt(pFile, offset, pEntry->packed) : NULL;
	if ( pPacked == NULL )  return NULL;

	pData = (BYTE*)malloc(pEntry->size + 1);
	if ( pData == NULL )  bOK = FALSE;
	else if ( pEntry->method == 8 )  bOK = Inflate(pPacked, pEntry->packed, pData, pEntry->size);
	else
	{
		bOK = (pEntry->packed == pEntry->size);
		if ( bOK )  memcpy(pData, pPacked, pEntry->size);
	}
	free(pPacked);
	if ( bOK && GetZipCrc(pData, pEntry->size) == pEntry->crc )  return pData;
	free(pData);
	return NULL;
}
