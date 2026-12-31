// Misc.cpp
//

#include <dsound.h>
#include <ddraw.h>
#include <stdio.h>
#include <stdlib.h>
#include "def.h"

// Variables globales

HINSTANCE      g_hInstance;
int            g_lastSprite = 0;
extern BOOL    g_bFullScreen;
extern int     g_mouseType;
extern char    g_CDPath[MAX_PATH];

// Initalise HInstance.

void InitHInstance(HINSTANCE hInstance)
{
	g_hInstance = hInstance;
}

// Affiche un message de debug.

void OutputDebug(const char *pMessage)
{
#ifdef _DEBUG
	OutputDebugString(pMessage);
#endif
}

// Charge un texte dans une ressource.

void LoadString(UINT nID, char *pBuffer, int lgBuffer)
{
	LoadString(g_hInstance, nID, pBuffer, lgBuffer);
}

// Change le lutin de la souris.

void ChangeSprite(int sprite)
{
	HCURSOR		hCursor = NULL;

	if ( g_mouseType == MOUSETYPEGRA )  return;
	if ( g_lastSprite == sprite )  return;

	if ( sprite == SPRITE_ARROW   )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROW");
	if ( sprite == SPRITE_POINTER )  hCursor = LoadCursorA(g_hInstance, "IDC_POINTER");
	if ( sprite == SPRITE_ARROWU  )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWU");
	if ( sprite == SPRITE_ARROWD  )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWD");
	if ( sprite == SPRITE_ARROWL  )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWL");
	if ( sprite == SPRITE_ARROWR  )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWR");
	if ( sprite == SPRITE_ARROWUL )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWUL");
	if ( sprite == SPRITE_ARROWUR )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWUR");
	if ( sprite == SPRITE_ARROWDL )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWDL");
	if ( sprite == SPRITE_ARROWDR )  hCursor = LoadCursorA(g_hInstance, "IDC_ARROWDR");
	if ( sprite == SPRITE_WAIT    )  hCursor = LoadCursorA(g_hInstance, "IDC_WAIT");
	if ( sprite == SPRITE_EMPTY   )  hCursor = LoadCursorA(g_hInstance, "IDC_EMPTY");
	SetCursor(hCursor);

	g_lastSprite = sprite;
}

// Conversion de la position de la souris.

POINT ConvLongToPos(LPARAM lParam)
{
	POINT   pos;

	pos.x = LOWORD(lParam);  // horizontal position of cursor 
	pos.y = HIWORD(lParam);  // vertical position of cursor

//	if ( !g_bFullScreen )
//	{
//		pos.y -= GetSystemMetrics(SM_CYCAPTION);
//	}

	return pos;
}

// Not in the original, see misc.h.

static DWORD g_chance = 1;

int Chance()
{
	g_chance = g_chance * 214013 + 2531011;
	return (g_chance >> 16) & 0x7fff;
}

DWORD ChanceGet()
{
	return g_chance;
}

void ChanceSet(DWORD chance)
{
	g_chance = chance;
}

LONGLONG GetFar(int dx, int dy)
{
	return (LONGLONG)dx * dx + (LONGLONG)dy * dy;
}

// Réinitialise le générateus aléatoire.

static double	g_clockHeld = 0;
static double	g_clockAdd = 0;
static BOOL		g_bClockHeld = FALSE;

static double GetRealClock()
{
	static LARGE_INTEGER	frequency = { 0 };
	LARGE_INTEGER			counter;

	if (frequency.QuadPart == 0) QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&counter);
	return counter.QuadPart * 1000.0 / frequency.QuadPart;
}

double GameClock()
{
	return g_bClockHeld ? g_clockHeld : GetRealClock() + g_clockAdd;
}

void GameClockHold(double add)
{
	g_clockHeld = GameClock() + add;
	g_bClockHeld = TRUE;
}

// It goes on by itself again, without a jump.

void GameClockFree()
{
	if (g_bClockHeld) g_clockAdd = g_clockHeld - GetRealClock();
	g_bClockHeld = FALSE;
}

void InitRandom()
{
	ChanceSet(1); // original: srand
}


// Retourne un nombre aléatoire compris entre
// deux bornes (inclues).

int Random(int min, int max)
{
	long    n;

	n = Chance(); // original: rand
	n = min+(n%(max-min+1));

	return (int)n;
}

// Retourne le nom de dossier en cours.

void GetCurrentDir(char *pName, int lg)
{
	int		i;

	strncpy(pName, _pgmptr, lg-1);
	pName[lg-1] = 0;

	lg = strlen(pName);
	if ( lg == 0 )  return;

	for ( i=0 ; i<lg ; i++ )
	{
		pName[i] = tolower(pName[i]);
	}

	while ( lg > 0 )
	{
		lg --;
		if ( pName[lg] == '\\' )
		{
			pName[lg+1] = 0;
			break;
		}
	}

	if ( lg > 6 && strcmp(pName+lg-6, "\\debug\\") == 0 )
	{
		pName[lg-5] = 0;  // ignore le dossier \debug !
	}
}

// Ajoute le chemin permettant de lire un fichier
// sur le CD-Rom.

void AddCDPath(char *pFilename)
{
	char	temp[MAX_PATH];

	if (g_CDPath[0] == '\0') return;

#if _DEMO
	strcpy(temp, g_CDPath);
	strcat(temp, pFilename);
#else
	if (strstr(pFilename, "data\\") == pFilename ||
		  strstr(pFilename, "image\\") == pFilename ||
		  strstr(pFilename, "image08\\") == pFilename ||
		  strstr(pFilename, "image16\\") == pFilename ||
		  strstr(pFilename, "movie\\") )
	{
		// decomp: the following is Planet Blupi behavior, but the disassemblies seem to do extra with strlen?
		strcpy(temp, g_CDPath);
		strcat(temp, "..\\");
		strcat(temp, pFilename);
	}
	else
	{
		// decomp: see above
		strcpy(temp, g_CDPath);
		strcat(temp, pFilename);
	}
#endif

	strcpy(pFilename, temp);
}

// Ajoute le chemin permettant de lire un fichier
// utilisateur.

void AddUserPath(char *pFilename)
{
#if REQUIRE_CD || LEGACY_CODE
	char					temp[MAX_PATH];
	char*					pText;
	int						pos;
	char					last;
	SECURITY_ATTRIBUTES		att;

	if ( g_CDPath[0] != 0 )  return;

	// Planet Blupi used different directories for _EGAMES, but Speedy Blupi does not
	strcpy(temp, "c:\\Speedy Blupi\\");

	att.nLength = sizeof(SECURITY_ATTRIBUTES);
	att.lpSecurityDescriptor = NULL;
	att.bInheritHandle = FALSE;
	CreateDirectory(temp, &att);

	pText = strstr(pFilename, "\\");
	if ( pText != NULL )
	{
		pos = strlen(temp)+(pText-pFilename)+1;
		strcat(temp, pFilename);
		last = temp[pos];
		temp[pos] = 0;
		CreateDirectoryA(temp, &att);
		temp[pos] = last;
	}
	else
	{
		strcat(temp, pFilename);
	}

	strcpy(pFilename, temp);
#endif
}

//----------------------------------------------------------------------
// 
// Function     : TraceErrorDS()
//
// Purpose      : Traces an error (DirectSound)
//
//----------------------------------------------------------------------

void TraceErrorDS(HRESULT hErr, const char *sFile, int nLine)
{       
	char dserr[256];
	char err[1024];

	switch (hErr)
	{
		case DS_OK : sprintf(dserr, "DD_OK"); break;
		case DSERR_ALLOCATED : sprintf(dserr, "DSERR_ALLOCATED"); break;
		case DSERR_CONTROLUNAVAIL : sprintf(dserr, "DSERR_CONTROLUNAVAIL"); break;
		case DSERR_INVALIDPARAM : sprintf(dserr, "DSERR_INVALIDPARAM"); break;
		case DSERR_INVALIDCALL : sprintf(dserr, "DSERR_INVALIDCALL"); break;
		case DSERR_GENERIC : sprintf(dserr, "DSERR_GENERIC"); break;
		case DSERR_PRIOLEVELNEEDED : sprintf(dserr, "DSERR_PRIOLEVELNEEDED"); break;
		case DSERR_OUTOFMEMORY : sprintf(dserr, "DSERR_OUTOFMEMORY"); break;
		case DSERR_BADFORMAT : sprintf(dserr, "DSERR_BADFORMAT"); break;
		case DSERR_UNSUPPORTED : sprintf(dserr, "DSERR_UNSUPPORTED"); break;
		case DSERR_NODRIVER : sprintf(dserr, "DSERR_NODRIVER"); break;
		case DSERR_ALREADYINITIALIZED : sprintf(dserr, "DSERR_ALREADYINITIALIZED"); break;
		case DSERR_NOAGGREGATION : sprintf(dserr, "DSERR_NOAGGREGATION"); break;
		case DSERR_BUFFERLOST : sprintf(dserr, "DSERR_BUFFERLOST"); break;
		case DSERR_OTHERAPPHASPRIO : sprintf(dserr, "DSERR_OTHERAPPHASPRIO"); break;
		case DSERR_UNINITIALIZED : sprintf(dserr, "DSERR_UNINITIALIZED"); break;

		default : sprintf(dserr, "Unknown Error"); break;
	}
	sprintf(err, "DirectSound Error %s in file %s at line %d\n", dserr, sFile, nLine);
	OutputDebug(err);
}

