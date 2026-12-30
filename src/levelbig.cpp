// LevelBig.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "decor.h"
#include "paint.h"
#include "tune.h"
#include "unzip.h"

// Not in the original: levels that are larger than OLDCELX x OLDCELY cells.
//
// In the memory, such a level is like any other: DescFile, both tables of blocks, OLDOBJECT objects, and perhaps MoreObjects.
// Only the tables are larger, and DescFile tells how large they are (LEVELDIMX, LEVELDIMY). In a file, in a message and in a
// recording, it has another form: first a level of the usual size, with the blocks of its upper left part and without objects.
// This is what the original and the older versions see. All of it comes behind that, packed (BigLevel).
//
// The colors of its blocks (paint.h) come behind that, packed too (BigPaint). An older version doesn't look for them. The last
// thing is its own music (tune.h), which is the same in both forms.
//
// A level with the usual size is exactly the same in both forms.

#define BIG_MAGIC		0x67694238

typedef struct
{
	DWORD	magic;
	int		dimX, dimY;		// of the tables
	DWORD	packed;			// so many bytes come behind this
	DWORD	size;			// and so many are in it
	DWORD	sum;
}
BigLevel;

#define BIGPAINT_MAGIC	0x746E6942

typedef struct
{
	DWORD	magic;
	DWORD	packed;			// so many bytes come behind this
	DWORD	size;
	DWORD	sum;
}
BigPaint;

typedef struct				// at the beginning of what is packed: what the level of the usual size has in another way
{
	POINT		posDecor;
	POINT		dimDecor;
	POINT		blupiPos[4];
	LevelTeams	teams;
	int			nbMore;		// objects behind the usual ones, or -1 (see ObjectsPack)
}
BigHead;

#define OLDSIZE			((int)(sizeof(DescFile) + 2*OLDCELX*OLDCELY*sizeof(FileCell) + OLDOBJECT*sizeof(MoveObject)))

POINT LevelGetDim(const void* pLevel)
{
	const DescFile*	pDesc = (const DescFile*)pLevel;

	return POINT(min(max(pDesc->LEVELDIMX, OLDCELX), MAXCELX), min(max(pDesc->LEVELDIMY, OLDCELY), MAXCELY));
}

void LevelSetDim(DescFile* pDesc, POINT dim)
{
	pDesc->LEVELDIMX = (short)((dim.x > OLDCELX) ? dim.x : 0);
	pDesc->LEVELDIMY = (short)((dim.y > OLDCELY) ? dim.y : 0);
}

BOOL LevelIsDim(POINT dim)
{
	if ( dim.x < OLDCELX || dim.x > MAXCELX || dim.y < OLDCELY || dim.y > MAXCELY )  return FALSE;
	return dim.x%CELSTEP == 0 && dim.y%CELSTEP == 0;
}

int LevelGetNbCell(const void* pLevel)
{
	POINT	dim = LevelGetDim(pLevel);

	return dim.x*dim.y;
}

BOOL LevelIsBig(const void* pLevel)
{
	return LevelGetNbCell(pLevel) > OLDCELX*OLDCELY;
}

static BYTE* Copy(const void* pData, int size)
{
	BYTE*	pNew = (BYTE*)malloc(size+1);

	if ( pNew != NULL )  memcpy(pNew, pData, size);
	return pNew;
}

static DWORD GetSum(const BYTE* pData, DWORD size)
{
	DWORD	sum = 2166136261u, i;

	for ( i=0 ; i<size ; i++ )  sum = (sum ^ pData[i])*16777619;
	return sum;
}

static int GetPackedSize(int nbCell, int nbMore)
{
	return sizeof(BigHead) + 2*nbCell*sizeof(FileCell) + (OLDOBJECT+max(nbMore, 0))*sizeof(MoveObject);
}

static void LimitOld(POINT* pPos)
{
	pPos->x = min(max(pPos->x, 0), (OLDCELX-1)*DIMOBJX);
	pPos->y = min(max(pPos->y, 0), (OLDCELY-1)*DIMOBJY);
}

// First all low bytes, then all high ones: they are much more like each other then.

static BYTE* PackCells(const FileCell* pCell, int nb, BYTE* p)
{
	int		i;

	for ( i=0 ; i<nb ; i++ )  p[i]    = (BYTE)pCell[i].icon;
	for ( i=0 ; i<nb ; i++ )  p[nb+i] = (BYTE)(pCell[i].icon >> 8);
	return p+2*nb;
}

static const BYTE* UnpackCells(FileCell* pCell, int nb, const BYTE* p)
{
	int		i;

	for ( i=0 ; i<nb ; i++ )  pCell[i].icon = (short)(p[i] | p[nb+i]<<8);
	return p+2*nb;
}

// Frees pData, and returns the longer one.

static BYTE* AddPaint(BYTE* pData, const BYTE* pPaint, int size, int* pSize)
{
	BigPaint	paint = { BIGPAINT_MAGIC, 0, (DWORD)size, GetSum(pPaint, size) };
	BYTE*		pPacked = Deflate(pPaint, size, &paint.packed);
	BYTE*		pNew = NULL;

	if ( pPacked != NULL )  pNew = (BYTE*)realloc(pData, *pSize+sizeof(paint)+paint.packed);
	if ( pNew == NULL )  free(pData);
	else
	{
		memcpy(pNew+*pSize, &paint, sizeof(paint));
		memcpy(pNew+*pSize+sizeof(paint), pPacked, paint.packed);
		*pSize += sizeof(paint)+paint.packed;
	}
	free(pPacked);
	return pNew;
}

// The other direction. Without it, or if it is damaged, the level only has its usual colors.

static BYTE* TakePaint(BYTE* pLevel, int* pSize, const BYTE* pData, int size, int nbCell, int* pUsed)
{
	BigPaint	paint = { 0 };
	BYTE*		pNew;

	*pUsed = 0;
	if ( size >= (int)sizeof(paint) )  memcpy(&paint, pData, sizeof(paint));
	if ( paint.magic != BIGPAINT_MAGIC || paint.packed > (DWORD)(size-(int)sizeof(paint)) || paint.size == 0 || paint.size > (DWORD)nbCell*12+16 )  return pLevel;
	*pUsed = sizeof(paint)+paint.packed;
	pNew = (BYTE*)malloc(*pSize+paint.size);
	if ( pNew == NULL )  return pLevel;
	if ( !Inflate(pData+sizeof(paint), paint.packed, pNew+*pSize, paint.size) || GetSum(pNew+*pSize, paint.size) != paint.sum || PaintGetSize(pNew+*pSize, paint.size) != (int)paint.size )
	{
		free(pNew);
		return pLevel;
	}
	memcpy(pNew, pLevel, *pSize);
	free(pLevel);
	*pSize += paint.size;
	return pNew;
}

// Frees pData too. A level without its music, or what its Blupis say, is better than none.

static BYTE* AddTail(BYTE* pData, int* pSize, const BYTE* pTail, int size)
{
	BYTE*	pNew;

	if ( pData == NULL || size == 0 )  return pData;
	pNew = (BYTE*)realloc(pData, *pSize+size);
	if ( pNew == NULL )  return pData;
	memcpy(pNew+*pSize, pTail, size);
	*pSize += size;
	return pNew;
}

// From the memory to a file. pLevel: size is LevelGetSize. The result must be freed with free.

BYTE* LevelPack(const void* pLevel, int size, int* pSize)
{
	const DescFile*	pDesc = (const DescFile*)pLevel;
	const FileCell*	pCell = (const FileCell*)(pDesc+1);
	POINT		dim = (size >= OLDSIZE) ? LevelGetDim(pLevel) : POINT(OLDCELX, OLDCELY);
	int			nbCell = dim.x*dim.y, i, x, nbMore, nbObject;
	BigHead		head;
	BigLevel	big = { BIG_MAGIC, dim.x, dim.y };
	DescFile*	pOld;
	FileCell*	pOldCell;
	BYTE*		pAll;
	BYTE*		pPacked;
	BYTE*		pResult;
	BYTE*		p;
	int			paint = LevelGetPaint(pLevel, size), tail = LevelGetTail(pLevel, size), end = LevelGetSize(pLevel, size);

	*pSize = size;
	if ( nbCell == OLDCELX*OLDCELY )  return Copy(pLevel, size);
	nbMore   = LevelIsLarge(pLevel, size) ? LevelGetNbObject(pLevel, size)-OLDOBJECT : -1;
	nbObject = OLDOBJECT+max(nbMore, 0);

	ZeroMemory(&head, sizeof(head));
	head.posDecor = pDesc->posDecor;
	head.dimDecor = pDesc->dimDecor;
	memcpy(head.blupiPos, pDesc->blupiPos, sizeof(head.blupiPos));
	memcpy(&head.teams, pDesc->reserve3, sizeof(head.teams));
	head.nbMore = nbMore;
	big.size = GetPackedSize(nbCell, nbMore);
	pAll = (BYTE*)malloc(big.size);
	if ( pAll == NULL )  return NULL;
	memcpy(pAll, &head, sizeof(head));
	p = PackCells(pCell, 2*nbCell, pAll+sizeof(head));
	for ( i=0 ; i<nbObject ; i++, p+=sizeof(MoveObject) )  memcpy(p, LevelGetObject((void*)pLevel, i), sizeof(MoveObject));
	big.sum = GetSum(pAll, big.size);
	pPacked = Deflate(pAll, big.size, &big.packed);
	free(pAll);
	if ( pPacked == NULL )  return NULL;

	*pSize  = OLDSIZE+sizeof(big)+big.packed;
	pResult = (BYTE*)calloc(*pSize+1, 1);
	if ( pResult != NULL )
	{
		pOld  = (DescFile*)pResult;
		*pOld = *pDesc;
		LevelSetDim(pOld, POINT(0, 0));
		pOld->dimDecor = POINT((pDesc->dimDecor.x == 0) ? 0 : OLDCELX, (pDesc->dimDecor.y == 0) ? 0 : OLDCELY);
		LimitOld(&pOld->posDecor);
		for ( i=0 ; i<4 ; i++ )  LimitOld(&pOld->blupiPos[i]);
		for ( i=0 ; i<NBTEAM-MAXTEAM ; i++ )  LimitOld(&((LevelTeams*)pOld->reserve3)->blupiPos[i]);
		ZeroMemory(((LevelTeams*)pOld->reserve3)->bomb, sizeof(head.teams.bomb));
		if ( ((LevelTeams*)pDesc->reserve3)->magic != TEAMS_MAGIC )  memcpy(pOld->reserve3, pDesc->reserve3, sizeof(pOld->reserve3));
		pOldCell = (FileCell*)(pOld+1);
		for ( x=0 ; x<OLDCELX ; x++ )
		{
			memcpy(pOldCell+x*OLDCELY, pCell+x*dim.y, OLDCELY*sizeof(FileCell));
			memcpy(pOldCell+(OLDCELX+x)*OLDCELY, pCell+nbCell+x*dim.y, OLDCELY*sizeof(FileCell));
		}
		memcpy(pResult+OLDSIZE, &big, sizeof(big));
		memcpy(pResult+OLDSIZE+sizeof(big), pPacked, big.packed);
	}
	free(pPacked);
	if ( paint != 0 && pResult != NULL )  pResult = AddPaint(pResult, (const BYTE*)pLevel+paint, end-tail-paint, pSize);
	return AddTail(pResult, pSize, (const BYTE*)pLevel+end-tail, tail);
}

// From a file to the memory. Everything that isn't such a level stays as it is. Returns NULL if it is damaged. The result must
// be freed with free.

BYTE* LevelUnpack(const void* pData, int size, int* pSize)
{
	const DescFile*	pOld = (const DescFile*)pData;
	DescFile*	pDesc;
	BigLevel	big = { 0 };
	BigHead		head;
	MoreObjects	more = { MORE_MAGIC };
	BYTE*		pAll;
	BYTE*		pLevel;
	BYTE*		p;
	const BYTE*	pFrom;
	int			nbCell, end = size, used;

	*pSize = size;
	if ( size >= OLDSIZE+(int)sizeof(big) && pOld->majRev == 1 && pOld->minRev >= 2 )  memcpy(&big, (const BYTE*)pData+OLDSIZE, sizeof(big));
	if ( big.magic != BIG_MAGIC )
	{
		pLevel = Copy(pData, size);
		if ( pLevel != NULL && size >= (int)sizeof(DescFile) )  LevelSetDim((DescFile*)pLevel, POINT(0, 0));
		return pLevel;
	}

	if ( !LevelIsDim(POINT(big.dimX, big.dimY)) )  return NULL;
	if ( big.packed > (DWORD)(size-OLDSIZE-(int)sizeof(big)) )  return NULL;
	nbCell = big.dimX*big.dimY;
	if ( nbCell == OLDCELX*OLDCELY )  return NULL;
	if ( big.size < (DWORD)GetPackedSize(nbCell, 0) || big.size > (DWORD)GetPackedSize(nbCell, MAXMOVEOBJECT-OLDOBJECT) )  return NULL;
	pAll = (BYTE*)malloc(big.size);
	if ( pAll == NULL )  return NULL;
	if ( Inflate((const BYTE*)pData+OLDSIZE+sizeof(big), big.packed, pAll, big.size) && GetSum(pAll, big.size) == big.sum )
	{
		memcpy(&head, pAll, sizeof(head));
		if ( head.nbMore < -1 || head.nbMore > MAXMOVEOBJECT-OLDOBJECT || big.size != (DWORD)GetPackedSize(nbCell, head.nbMore) )  size = 0;
	}
	else  size = 0;
	*pSize = sizeof(DescFile)+2*nbCell*sizeof(FileCell)+OLDOBJECT*sizeof(MoveObject);
	if ( head.nbMore >= 0 )  *pSize += sizeof(more)+head.nbMore*sizeof(MoveObject);
	pLevel = (size > 0) ? (BYTE*)malloc(*pSize+1) : NULL;
	if ( pLevel == NULL )
	{
		free(pAll);
		return NULL;
	}

	pDesc  = (DescFile*)pLevel;
	*pDesc = *pOld;
	LevelSetDim(pDesc, POINT(big.dimX, big.dimY));
	pDesc->posDecor = head.posDecor;
	pDesc->dimDecor = POINT((head.dimDecor.x == 0) ? 0 : big.dimX, (head.dimDecor.y == 0) ? 0 : big.dimY);
	memcpy(pDesc->blupiPos, head.blupiPos, sizeof(pDesc->blupiPos));
	memcpy(pDesc->reserve3, &head.teams, sizeof(head.teams));
	p     = (BYTE*)(pDesc+1);
	pFrom = UnpackCells((FileCell*)p, 2*nbCell, pAll+sizeof(head));
	p    += 2*nbCell*sizeof(FileCell);
	memcpy(p, pFrom, OLDOBJECT*sizeof(MoveObject));
	p     += OLDOBJECT*sizeof(MoveObject);
	pFrom += OLDOBJECT*sizeof(MoveObject);
	if ( head.nbMore >= 0 )
	{
		more.nb = head.nbMore;
		memcpy(p, &more, sizeof(more));
		memcpy(p+sizeof(more), pFrom, head.nbMore*sizeof(MoveObject));
	}
	free(pAll);
	pFrom  = (const BYTE*)pData+OLDSIZE+sizeof(big)+big.packed;
	end   -= OLDSIZE+(int)sizeof(big)+(int)big.packed;
	pLevel = TakePaint(pLevel, pSize, pFrom, end, nbCell, &used);
	return AddTail(pLevel, pSize, pFrom+used, LevelCheckTail(pFrom+used, end-used));
}

// Reads a whole file. Returns NULL if there is none, or if it is empty. More than max bytes are never a part of a level.

BYTE* LevelReadFile(const char* pFilename, int max, int* pSize)
{
	FILE*	file = fopen(pFilename, "rb");
	BYTE*	pData = NULL;
	BYTE*	pLevel;
	int		size;

	*pSize = 0;
	if ( file == NULL )  return NULL;
	fseek(file, 0, SEEK_END);
	size = min(ftell(file), max);
	fseek(file, 0, SEEK_SET);
	if ( size > 0 )  pData = (BYTE*)malloc(size);
	if ( pData != NULL && fread(pData, 1, size, file) != (size_t)size )
	{
		free(pData);
		pData = NULL;
	}
	fclose(file);
	if ( pData == NULL )  return NULL;
	pLevel = LevelUnpack(pData, size, pSize);
	free(pData);
	return pLevel;
}

// Writes one. If something goes wrong, the file is the same as before.

BOOL LevelWriteFile(const char* pFilename, const void* pLevel, int size)
{
	BYTE*	pData = LevelPack(pLevel, size, &size);
	char	temp[MAX_PATH];
	FILE*	file;
	BOOL	bOK = FALSE;
	int		i;

	sprintf(temp, "%s.%u.tmp", pFilename, GetCurrentProcessId());
	file = (pData != NULL) ? fopen(temp, "wb") : NULL;

	if ( file != NULL )
	{
		bOK = (fwrite(pData, size, 1, file) == 1);
		if ( fclose(file) != 0 )  bOK = FALSE;
		for ( i=0 ; bOK && !MoveFileExA(temp, pFilename, MOVEFILE_REPLACE_EXISTING) ; i++ )		// another program can look at the file just now
		{
			if ( i == 5 )  bOK = FALSE;
			else           Sleep(20);
		}
		if ( !bOK )  remove(temp);
	}
	free(pData);
	return bOK;
}
