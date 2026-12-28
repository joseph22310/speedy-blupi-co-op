// Deflate.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "unzip.h"

// Not in the original: packs data with "deflate" (RFC 1951), for levels that are larger than usual and for pictures (PNG).
// Unzip.cpp has the other direction.

#define MAXBACK			32768
#define MINLENGTH		3
#define MAXLENGTH		258
#define NBHASH			32768
#define MAXCHAIN		24			// so many earlier places are looked at
#define GOODLENGTH		64			// then it doesn't look for a better one
#define MAXSYMBOL		32768		// of a block
#define NBLENGTHCODE	286
#define NBDISTANCECODE	30
#define NBCODECODE		19

typedef struct
{
	BYTE*	pOut;
	DWORD	size;
	DWORD	max;
	DWORD	bits;
	int		nbBit;
	BOOL	bBad;
}
Out;

static const WORD	table_length[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const BYTE	table_lengthBit[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const WORD	table_distance[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };

static void PutOut(Out* p, BYTE value)
{
	BYTE*	pNew;

	if ( p->size == p->max )
	{
		pNew = (BYTE*)realloc(p->pOut, p->max*2);
		if ( pNew == NULL )
		{
			p->bBad = TRUE;
			p->size = 0;
			return;
		}
		p->pOut = pNew;
		p->max *= 2;
	}
	p->pOut[p->size++] = value;
}

static void PutBits(Out* p, DWORD value, int nb)
{
	p->bits  |= value << p->nbBit;
	p->nbBit += nb;
	while ( p->nbBit >= 8 )
	{
		PutOut(p, (BYTE)p->bits);
		p->bits  >>= 8;
		p->nbBit -= 8;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The codes

typedef struct
{
	BYTE	bit[NBLENGTHCODE];		// 0: it isn't used
	WORD	code[NBLENGTHCODE];		// its first bit is the lowest one
}
Codes;

// How many bits does each symbol get? The two rarest ones are joined again and again. If one of them gets too many, all
// of them are made more equal, and it begins again.

static void MakeLengths(const DWORD* pCount, int nb, int maxBit, BYTE* pBit)
{
	DWORD	count[NBLENGTHCODE], weight[2*NBLENGTHCODE];
	int		up[2*NBLENGTHCODE], list[NBLENGTHCODE];
	int		i, j, n, nbNode, a, b, bit, most;

	memcpy(count, pCount, nb*sizeof(DWORD));
	while ( TRUE )
	{
		ZeroMemory(pBit, nb);
		for ( i=n=0 ; i<nb ; i++ )		// sorted, the most frequent one first
		{
			if ( count[i] == 0 )  continue;
			weight[i] = count[i];
			for ( j=n++ ; j>0 && weight[list[j-1]]<count[i] ; j-- )  list[j] = list[j-1];
			list[j] = i;
		}
		if ( n == 0 )  return;
		if ( n == 1 )
		{
			pBit[list[0]] = 1;
			return;
		}
		nbNode = nb;
		while ( n > 1 )
		{
			a = list[--n];
			b = list[--n];
			weight[nbNode] = weight[a]+weight[b];
			up[a] = up[b] = nbNode;
			for ( j=n++ ; j>0 && weight[list[j-1]]<weight[nbNode] ; j-- )  list[j] = list[j-1];
			list[j] = nbNode++;
		}
		up[nbNode-1] = -1;
		for ( i=0, most=0 ; i<nb ; i++ )
		{
			if ( count[i] == 0 )  continue;
			for ( bit=0, j=i ; up[j]!=-1 ; j=up[j] )  bit ++;
			pBit[i] = (BYTE)min(bit, 255);
			most = max(most, bit);
		}
		if ( most <= maxBit )  return;
		for ( i=0 ; i<nb ; i++ )
		{
			if ( count[i] != 0 )  count[i] = count[i]/2+1;
		}
	}
}

static void MakeCodes(Codes* pCodes, int nb)
{
	WORD	next[17] = { 0 };
	int		nbOf[16] = { 0 }, i, j, code;

	for ( i=0 ; i<nb ; i++ )  nbOf[pCodes->bit[i]] ++;
	nbOf[0] = 0;
	for ( i=1 ; i<16 ; i++ )  next[i+1] = (WORD)((next[i]+nbOf[i]) << 1);
	for ( i=0 ; i<nb ; i++ )
	{
		if ( pCodes->bit[i] == 0 )  continue;
		code = next[pCodes->bit[i]]++;
		for ( j=0, pCodes->code[i]=0 ; j<pCodes->bit[i] ; j++ )  pCodes->code[i] |= ((code >> j) & 1) << (pCodes->bit[i]-1-j);
	}
}

static void PutCode(Out* p, const Codes* pCodes, int symbol)
{
	PutBits(p, pCodes->code[symbol], pCodes->bit[symbol]);
}

/////////////////////////////////////////////////////////////////////////////
// A block: bytes, and places that are like an earlier one

typedef struct
{
	WORD	length;			// 0: a byte
	WORD	value;			// the byte, or how far back less one
}
Symbol;

static int FindCode(const WORD* pTable, int nb, int value)
{
	int		i;

	for ( i=nb-1 ; pTable[i]>value ; i-- );
	return i;
}

static int GetLengthCode(int length)
{
	return FindCode(table_length, 29, length);
}

static int GetDistanceCode(int distance)
{
	return FindCode(table_distance, 30, distance);
}

static int GetDistanceBit(int code)
{
	return (code < 4) ? 0 : code/2-1;
}

static void PutBlock(Out* p, const Symbol* pSymbol, int nb, BOOL bLast)
{
	static const BYTE	order[NBCODECODE] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
	static BYTE	lengthCode[MAXLENGTH+1];
	Codes	length, distance, codes;
	DWORD	count[NBLENGTHCODE] = { 0 }, countDistance[NBDISTANCECODE] = { 0 }, countCode[NBCODECODE] = { 0 };
	BYTE	all[NBLENGTHCODE+NBDISTANCECODE], symbol[NBLENGTHCODE+NBDISTANCECODE], more[NBLENGTHCODE+NBDISTANCECODE];
	int		i, j, code, nbLength, nbDistance, nbCode, nbAll, n = 0, run;

	if ( lengthCode[MAXLENGTH] == 0 )
	{
		for ( i=MINLENGTH ; i<=MAXLENGTH ; i++ )  lengthCode[i] = (BYTE)GetLengthCode(i);
	}
	count[256] = 1;
	for ( i=0 ; i<nb ; i++ )
	{
		if ( pSymbol[i].length == 0 )
		{
			count[pSymbol[i].value] ++;
			continue;
		}
		count[257+lengthCode[pSymbol[i].length]] ++;
		countDistance[GetDistanceCode(pSymbol[i].value+1)] ++;
	}
	MakeLengths(count, NBLENGTHCODE, 15, length.bit);
	MakeCodes(&length, NBLENGTHCODE);
	ZeroMemory(distance.bit, sizeof(distance.bit));
	MakeLengths(countDistance, NBDISTANCECODE, 15, distance.bit);
	MakeCodes(&distance, NBDISTANCECODE);

	// Their numbers of bits come first, packed in the same way.
	for ( nbLength=NBLENGTHCODE ; nbLength>257 && length.bit[nbLength-1]==0 ; nbLength-- );
	for ( nbDistance=NBDISTANCECODE ; nbDistance>1 && distance.bit[nbDistance-1]==0 ; nbDistance-- );
	memcpy(all, length.bit, nbLength);
	memcpy(all+nbLength, distance.bit, nbDistance);
	nbAll = nbLength+nbDistance;
	for ( i=0 ; i<nbAll ; i+=run )
	{
		for ( run=1 ; i+run<nbAll && all[i+run]==all[i] ; run++ );
		if ( all[i] == 0 && run >= 3 )
		{
			run = min(run, 138);
			symbol[n] = (run <= 10) ? 17 : 18;
			more[n]   = (BYTE)((run <= 10) ? run-3 : run-11);
		}
		else if ( i > 0 && all[i] == all[i-1] && run >= 3 )
		{
			run = min(run, 6);
			symbol[n] = 16;
			more[n]   = (BYTE)(run-3);
		}
		else
		{
			run = 1;
			symbol[n] = all[i];
		}
		countCode[symbol[n++]] ++;
	}
	ZeroMemory(codes.bit, sizeof(codes.bit));
	MakeLengths(countCode, NBCODECODE, 7, codes.bit);
	MakeCodes(&codes, NBCODECODE);
	for ( nbCode=NBCODECODE ; nbCode>4 && codes.bit[order[nbCode-1]]==0 ; nbCode-- );

	PutBits(p, bLast ? 1 : 0, 1);
	PutBits(p, 2, 2);
	PutBits(p, nbLength-257, 5);
	PutBits(p, nbDistance-1, 5);
	PutBits(p, nbCode-4, 4);
	for ( i=0 ; i<nbCode ; i++ )  PutBits(p, codes.bit[order[i]], 3);
	for ( i=0 ; i<n ; i++ )
	{
		PutCode(p, &codes, symbol[i]);
		if ( symbol[i] == 16 )  PutBits(p, more[i], 2);
		if ( symbol[i] == 17 )  PutBits(p, more[i], 3);
		if ( symbol[i] == 18 )  PutBits(p, more[i], 7);
	}

	for ( i=0 ; i<nb ; i++ )
	{
		if ( pSymbol[i].length == 0 )
		{
			PutCode(p, &length, pSymbol[i].value);
			continue;
		}
		code = lengthCode[pSymbol[i].length];
		PutCode(p, &length, 257+code);
		PutBits(p, pSymbol[i].length-table_length[code], table_lengthBit[code]);
		j    = pSymbol[i].value+1;
		code = GetDistanceCode(j);
		PutCode(p, &distance, code);
		PutBits(p, j-table_distance[code], GetDistanceBit(code));
	}
	PutCode(p, &length, 256);
}

static int GetHash(const BYTE* p)
{
	return ((p[0] | p[1]<<8 | p[2]<<16)*2654435761u) >> 17;
}

// Returns the packed data, or NULL if there is no memory. It must be freed with free. If bLast is FALSE, the packed data of
// what comes next can be put behind it.

BYTE* Deflate(const BYTE* pIn, DWORD size, DWORD* pSize, BOOL bLast)
{
	Out			out = { NULL, 0, max(size/8, 1000) };
	Symbol*		pSymbol = (Symbol*)malloc(MAXSYMBOL*sizeof(Symbol));
	int*		pHead = (int*)malloc(NBHASH*sizeof(int));		// the last place with this hash, or -1
	int*		pBefore = (int*)malloc(MAXBACK*sizeof(int));	// and the one before each place
	DWORD		pos = 0, end;
	int			nb = 0, at, chain, length, best, from, most, hash;

	*pSize   = 0;
	out.pOut = (BYTE*)malloc(out.max);
	if ( pSymbol != NULL && pHead != NULL && pBefore != NULL && out.pOut != NULL )
	{
		memset(pHead, -1, NBHASH*sizeof(int));
		while ( pos < size && !out.bBad )
		{
			best = 0;
			most = min(size-pos, (DWORD)MAXLENGTH);
			if ( most >= MINLENGTH )
			{
				at = pHead[GetHash(pIn+pos)];
				for ( chain=0 ; chain<MAXCHAIN && at!=-1 && pos-at<=MAXBACK ; chain++ )
				{
					if ( best == 0 || pIn[at+best] == pIn[pos+best] )
					{
						for ( length=0 ; length<most && pIn[at+length]==pIn[pos+length] ; length++ );
						if ( length > best )
						{
							best = length;
							from = at;
							if ( best >= GOODLENGTH || best == most )  break;
						}
					}
					if ( pBefore[at%MAXBACK] >= at )  break;	// its place has already been used again
					at = pBefore[at%MAXBACK];
				}
			}
			if ( best < MINLENGTH )
			{
				pSymbol[nb].length = 0;
				pSymbol[nb].value  = pIn[pos];
				best = 1;
			}
			else
			{
				pSymbol[nb].length = (WORD)best;
				pSymbol[nb].value  = (WORD)(pos-from-1);
			}
			nb ++;
			for ( end=pos+best ; pos<end ; pos++ )
			{
				if ( pos+MINLENGTH > size )  continue;
				hash = GetHash(pIn+pos);
				pBefore[pos%MAXBACK] = pHead[hash];
				pHead[hash] = pos;
			}
			if ( nb == MAXSYMBOL && pos < size )
			{
				PutBlock(&out, pSymbol, nb, FALSE);
				nb = 0;
			}
		}
		PutBlock(&out, pSymbol, nb, bLast);
		if ( !bLast )  PutBits(&out, 0, 3);		// an empty block, because the next one can only begin with a whole byte then
		PutBits(&out, 0, 7);		// the rest of the last byte
		if ( !bLast )
		{
			out.nbBit = 0;
			PutBits(&out, 0, 16);
			PutBits(&out, 0xFFFF, 16);
		}
	}
	else  out.bBad = TRUE;
	free(pSymbol);
	free(pHead);
	free(pBefore);
	if ( out.bBad )
	{
		free(out.pOut);
		return NULL;
	}
	*pSize = out.size;
	return out.pOut;
}
