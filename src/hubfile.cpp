// HubFile.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "coop.h"
#include "def.h"
#include "hubcopy.h"
#include "hubgame.h"
#include "misc.h"

BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew);	// evcopy.cpp

// Not in the original: which hubs a saved game has, and what is done in them (hubgame.h).
//
// data\hubs001.blp belongs to the saved game 1. It has a line for each hub, with tabs between its parts: the saved game with the
// levels and the number of the main hub ("2:12", or "0:12" for its own levels), whether it is on the page of the games, the lives,
// and the levels that are done ("4-6,9").

static HubSave**	g_pSave = NULL;
static int			g_nbSave = 0;
static int			g_gamer = 0;		// whose are they?
static const int*	g_pMove = NULL;		// the saved games have other numbers, see HubsMoveSave
static BOOL			g_bMove;

static void GetPath(char* pPath, int gamer)
{
	sprintf(pPath, "data\\hubs%.3d.blp", gamer);
	AddUserPath(pPath);
}

BOOL HubsIsDone(const HubSave* pSave, int level)
{
	return pSave != NULL && level >= 1 && level <= NBCUSTOM && (pSave->done[level/8] >> (level%8) & 1);
}

void HubsSetDone(HubSave* pSave, int level, BOOL bDone)
{
	if ( pSave == NULL || level < 1 || level > NBCUSTOM )  return;
	if ( bDone )  pSave->done[level/8] |= 1 << (level%8);
	else          pSave->done[level/8] &= ~(1 << (level%8));
}

void HubsForget()
{
	int		i;

	for ( i=0 ; i<g_nbSave ; i++ )  free(g_pSave[i]);
	free(g_pSave);
	g_pSave  = NULL;
	g_nbSave = 0;
	g_gamer  = 0;
}

static HubSave* Add(int owner, int root)
{
	HubSave**	pNew = (HubSave**)realloc(g_pSave, (g_nbSave+1)*sizeof(HubSave*));

	if ( pNew == NULL )  return NULL;
	g_pSave = pNew;
	g_pSave[g_nbSave] = (HubSave*)calloc(1, sizeof(HubSave));
	if ( g_pSave[g_nbSave] == NULL )  return NULL;
	g_pSave[g_nbSave]->owner = owner;
	g_pSave[g_nbSave]->root  = root;
	g_pSave[g_nbSave]->lives = 3;
	return g_pSave[g_nbSave++];
}

static void ReadNumbers(const char* pText, HubSave* pSave)
{
	int		first, last, lg;

	while ( sscanf(pText, "%d%n", &first, &lg) == 1 )
	{
		pText += lg;
		last = first;
		if ( *pText == '-' && sscanf(pText+1, "%d%n", &last, &lg) == 1 )  pText += lg+1;
		for ( first=max(first, 1) ; first<=last && first<=NBCUSTOM ; first++ )  HubsSetDone(pSave, first, TRUE);
		if ( *pText != ',' )  return;
		pText ++;
	}
}

static void Need(int gamer)
{
	static char	line[NBCUSTOM*6+100];
	char		path[MAX_PATH];
	FILE*		file;
	HubSave*	pSave;
	int			owner, root, bChosen, lives, lg;

	if ( gamer == g_gamer )  return;
	HubsForget();
	g_gamer = gamer;
	GetPath(path, gamer);
	file = fopen(path, "rb");
	if ( file == NULL )  return;
	while ( fgets(line, sizeof(line), file) != NULL )
	{
		lg = 0;
		if ( sscanf(line, "%d:%d\t%d\t%d\t%n", &owner, &root, &bChosen, &lives, &lg) < 4 || lg == 0 )  continue;
		if ( owner == 0 )  owner = gamer;
		else if ( g_pMove != NULL && owner >= 1 && owner <= MAXGAMER )
		{
			g_bMove |= (g_pMove[owner] != owner);
			owner = g_pMove[owner];
		}
		if ( owner < 1 || owner > MAXGAMER || root < 1 || root > NBCUSTOM || HubsFind(gamer, owner, root, FALSE) != NULL )  continue;
		pSave = Add(owner, root);
		if ( pSave == NULL )  break;
		pSave->bChosen = (bChosen != 0);
		pSave->lives   = min(max(lives, 1), 10);
		ReadNumbers(line+lg, pSave);
	}
	fclose(file);
}

int HubsGetNb(int gamer)
{
	Need(gamer);
	return g_nbSave;
}

HubSave* HubsGet(int gamer, int rank)
{
	Need(gamer);
	return (rank >= 0 && rank < g_nbSave) ? g_pSave[rank] : NULL;
}

HubSave* HubsFind(int gamer, int owner, int root, BOOL bMake)
{
	int		i;

	Need(gamer);
	for ( i=0 ; i<g_nbSave ; i++ )
	{
		if ( g_pSave[i]->owner == owner && g_pSave[i]->root == root )  return g_pSave[i];
	}
	return bMake ? Add(owner, root) : NULL;
}

static BOOL IsEmpty(const HubSave* pSave)
{
	int		i;

	if ( pSave->bChosen || pSave->lives != 3 )  return FALSE;
	for ( i=0 ; i<(int)sizeof(pSave->done) && pSave->done[i] == 0 ; i++ );
	return i == sizeof(pSave->done);
}

BOOL HubsWrite()
{
	char	path[MAX_PATH];
	char*	pText;
	int		i, j, last, nb, lg = 0;
	BOOL	bFirst, bOK;

	if ( g_gamer == 0 )  return TRUE;
	GetPath(path, g_gamer);
	for ( i=0, nb=0 ; i<g_nbSave ; i++ )  nb += !IsEmpty(g_pSave[i]);
	if ( nb == 0 && GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES )  return TRUE;
	pText = (char*)malloc(nb*(NBCUSTOM/2*6+100)+1);
	if ( pText == NULL )  return FALSE;
	for ( i=0 ; i<g_nbSave ; i++ )
	{
		if ( IsEmpty(g_pSave[i]) )  continue;
		lg += sprintf(pText+lg, "%d:%d\t%d\t%d\t", (g_pSave[i]->owner == g_gamer) ? 0 : g_pSave[i]->owner, g_pSave[i]->root, g_pSave[i]->bChosen != FALSE, g_pSave[i]->lives);
		for ( j=1, bFirst=TRUE ; j<=NBCUSTOM ; j++ )
		{
			if ( !HubsIsDone(g_pSave[i], j) )  continue;
			for ( last=j ; last<NBCUSTOM && HubsIsDone(g_pSave[i], last+1) ; last++ );
			lg += sprintf(pText+lg, (last > j) ? "%s%d-%d" : "%s%d", bFirst ? "" : ",", j, last);
			bFirst = FALSE;
			j = last;
		}
		lg += sprintf(pText+lg, "\r\n");
	}
	bOK = WriteWhole(path, pText, lg, FALSE);
	free(pText);
	return bOK;
}

/////////////////////////////////////////////////////////////////////////////
// Other numbers

static BOOL IsThere(int gamer)
{
	char	path[MAX_PATH];

	GetPath(path, gamer);
	return GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES;
}

static void Remove(int rank)
{
	free(g_pSave[rank]);
	g_nbSave --;
	memmove(&g_pSave[rank], &g_pSave[rank+1], (g_nbSave-rank)*sizeof(HubSave*));
}

// The levels of this saved game, for all saved games that play them. 0: this level is gone.

BOOL HubsRenumber(int owner, const int* pNew)
{
	static BYTE	done[sizeof(((HubSave*)0)->done)];
	int		gamer, i, j;
	BOOL	bChange, bOK = TRUE;

	for ( gamer=1 ; gamer<=MAXGAMER ; gamer++ )
	{
		if ( !IsThere(gamer) )  continue;
		Need(gamer);
		for ( i=0, bChange=FALSE ; i<g_nbSave ; i++ )
		{
			if ( g_pSave[i]->owner != owner )  continue;
			g_pSave[i]->root = pNew[g_pSave[i]->root];
			memcpy(done, g_pSave[i]->done, sizeof(done));
			ZeroMemory(g_pSave[i]->done, sizeof(done));
			for ( j=1 ; j<=NBCUSTOM ; j++ )
			{
				if ( done[j/8] >> (j%8) & 1 )  HubsSetDone(g_pSave[i], pNew[j], TRUE);
			}
			bChange = TRUE;
			if ( g_pSave[i]->root == 0 )  Remove(i--);
		}
		if ( bChange && !HubsWrite() )  bOK = FALSE;
	}
	HubsForget();
	HubCopyRenumber(owner, pNew);
	return bOK;
}

// This level is gone: another one that gets its number isn't done yet.

void HubsLevelGone(int owner, int level)
{
	static int	number[NBCUSTOM+1];
	int		i;

	if ( level < 1 || level > NBCUSTOM )  return;
	for ( i=0 ; i<=NBCUSTOM ; i++ )  number[i] = i;
	number[level] = 0;
	HubsRenumber(owner, number);
}

// The files already have their new names. Each of them says 0 for its own levels, so only the others change. 0: they are gone.

BOOL HubsMoveSave(const int* pNew)
{
	int		gamer;
	BOOL	bOK = TRUE;

	HubsForget();
	g_pMove = pNew;
	for ( gamer=1 ; gamer<=MAXGAMER ; gamer++ )
	{
		if ( !IsThere(gamer) )  continue;
		g_bMove = FALSE;
		Need(gamer);
		if ( g_bMove && !HubsWrite() )  bOK = FALSE;
	}
	g_pMove = NULL;
	HubsForget();
	return bOK;
}
