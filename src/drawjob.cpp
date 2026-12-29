// DrawJob.cpp
//

#include <windows.h>
#include <stdlib.h>
#include "drawjob.h"

#define MAXCORE			6			// more of them would only wait for the memory
#define SMALLWORK		(256*256)	// so many pixels are drawn faster by one core
#define MINROWS			24			// a core takes at least so many rows at once

DWORD			g_drawBatch = 1;

static DrawJob*	g_pJob = NULL;
static int		g_nbJob = 0;
static int		g_maxJob = 0;
static double	g_nbPixel = 0;		// for all jobs
static int		g_top, g_bottom;	// the rows that they need

/////////////////////////////////////////////////////////////////////////////
// The cores

static int		g_nbCore = 0;		// with the one of the game itself. 0: not known yet
static HANDLE	g_hStart = NULL;	// the others wait for it
static void		(*g_pWork)(void* pData, int i);
static void*	g_pData;
static volatile LONG	g_nbLeft = 0;	// so many numbers are not taken yet. If somebody comes too late, it is less than 0
static volatile LONG	g_nbDone = 0;

// A number is only taken with one single instruction. After that, g_pWork is the right one, and stays the same until it's done.

static void Work()
{
	LONG	i;

	while ( (i = InterlockedDecrement(&g_nbLeft)) >= 0 )
	{
		g_pWork(g_pData, i);
		InterlockedIncrement(&g_nbDone);
	}
}

static DWORD WINAPI CoreThread(LPVOID)
{
	while ( WaitForSingleObject(g_hStart, INFINITE) == WAIT_OBJECT_0 )  Work();
	return 0;
}

// One core always remains for Windows and the other programs.

int DrawGetCores()
{
	DWORD_PTR	mask = 0, all = 0;
	HANDLE		hThread;
	int			nb = 0, i;

	if ( g_nbCore != 0 )  return g_nbCore;
	g_nbCore = 1;
	GetProcessAffinityMask(GetCurrentProcess(), &mask, &all);
	for ( ; mask!=0 ; mask&=mask-1 )  nb ++;
	nb = min(nb-1, MAXCORE);
	if ( nb < 2 )  return g_nbCore;

	g_hStart = CreateSemaphore(NULL, 0, 0x7FFF, NULL);
	if ( g_hStart == NULL )  return g_nbCore;
	for ( i=1 ; i<nb ; i++ )
	{
		hThread = CreateThread(NULL, 0x10000, CoreThread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
		if ( hThread == NULL )  break;
		SetThreadPriority(hThread, THREAD_PRIORITY_ABOVE_NORMAL);	// the game waits for them
		CloseHandle(hThread);
		g_nbCore ++;
	}
	return g_nbCore;
}

void DrawParallel(void (*pWork)(void* pData, int i), void* pData, int nb)
{
	int		i;

	if ( nb < 2 || DrawGetCores() < 2 )
	{
		for ( i=0 ; i<nb ; i++ )  pWork(pData, i);
		return;
	}
	g_pWork  = pWork;
	g_pData  = pData;
	g_nbDone = 0;
	InterlockedExchange(&g_nbLeft, nb);
	ReleaseSemaphore(g_hStart, min(nb, g_nbCore) - 1, NULL);
	Work();
	for ( i=0 ; g_nbDone<nb ; i++ )		// the others are still busy with their last ones
	{
		if ( i < 4000 )  YieldProcessor();
		else             SwitchToThread();
	}
}

/////////////////////////////////////////////////////////////////////////////
// The list

// Returns FALSE if it must be drawn now, after DrawFlush.

BOOL DrawAdd(const DrawJob* pJob)
{
	DrawJob*	pNew;
	int			max;

	if ( g_nbJob == g_maxJob )
	{
		if ( DrawGetCores() < 2 )  return FALSE;
		max  = g_maxJob*2 + 1024;
		pNew = (DrawJob*)realloc(g_pJob, max * sizeof(DrawJob));
		if ( pNew == NULL )  return FALSE;
		g_pJob   = pNew;
		g_maxJob = max;
	}
	if ( g_nbJob == 0 )
	{
		g_top     = pJob->y;
		g_bottom  = pJob->y + pJob->dy;
		g_nbPixel = 0;
	}
	g_top      = min(g_top, pJob->y);
	g_bottom   = max(g_bottom, pJob->y + pJob->dy);
	g_nbPixel += (double)pJob->dx * pJob->dy;
	g_pJob[g_nbJob++] = *pJob;
	return TRUE;
}

typedef struct
{
	int		nbJob;
	int		nbBand;
}
Bands;

static void DrawBand(void* pData, int i)
{
	const Bands*	pBands = (const Bands*)pData;
	int				from = g_top + MulDiv(g_bottom-g_top, i, pBands->nbBand);
	int				to   = g_top + MulDiv(g_bottom-g_top, i+1, pBands->nbBand);
	int				j;

	for ( j=0 ; j<pBands->nbJob ; j++ )
	{
		if ( g_pJob[j].y < to && g_pJob[j].y+g_pJob[j].dy > from )  DrawRows(&g_pJob[j], from, to);
	}
}

void DrawFlush()
{
	Bands	bands = { g_nbJob, 1 };

	if ( g_nbJob == 0 )  return;
	g_nbJob = 0;
	g_drawBatch ++;
	if ( g_nbPixel >= SMALLWORK )  bands.nbBand = min(max((g_bottom-g_top) / MINROWS, 1), 4*DrawGetCores());
	DrawParallel(DrawBand, &bands, bands.nbBand);
}
