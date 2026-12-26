// EvCopy.cpp
//

#include <windows.h>
#include <stdio.h>
#include "coop.h"
#include "decor.h"
#include "event.h"
#include "game.h"
#include "misc.h"
#include "network.h"
#include "resource.h"
#include "settings.h"
#include "sound.h"
#include "text.h"

// Not in the original: a copy of the save of the host, for the other players in a game that begins at the hub.
//
// There, all play with the save of the host: its doors come with each level, and what they open is only kept in it.
// Each of the others can have a save for it too, with the name of the host: "Bob's Save File". It's a save like any
// other, so he can go on with it alone, or make a game with it himself. For the first save of the host there is only his
// name, for his other ones their number too: "Bob's Save File 3". So each of them has its own copy.
//
// The copy is made when the first level begins, in a free save. It gets the new doors with each level that comes
// next, and in every other game with this save of a host of this name. A door that is open in one of both stays open: nothing is
// ever closed in the copy, so what the player has done with it alone isn't lost.
//
// No other save may ever be changed. The file data\copies.def tells which ones are copies: the number of the save and
// that of the host ("5:3"), the name of the host and the name of the save. Without the second number, it's from version
// 1.1, and counts for the first save of the host. If the save has another name now, it belongs to the player.

#define COPIESFILE		"data\\copies.def"
#define NAMEWIDTH		290			// of a name on the screen of the players, there must be room for the doors
#define ICON_COPY		53			// the one for a saved game

typedef struct
{
	char	host[COOP_NAME + 1];	// empty if this save isn't a copy
	int		number;					// of the save of the host
	char	save[100];
}
Copy;

static int	g_told = 0;				// which texts have been told in this game: each one only once

/////////////////////////////////////////////////////////////////////////////
// Files

// Also TRUE if nobody can tell at the moment.

static BOOL IsFileThere(const char* pFilename)
{
	DWORD	error;

	if (GetFileAttributes(pFilename) != INVALID_FILE_ATTRIBUTES) return TRUE;
	error = GetLastError();
	return error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
}

// The old file stays as it is until the new one is complete. bNew: there must not be an old one.

static BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew = FALSE)
{
	char	temp[MAX_PATH];
	FILE*	file;
	BOOL	bOK;

	sprintf(temp, "%s.%u.tmp", pFilename, GetCurrentProcessId());
	file = fopen(temp, "wb");
	if (file == NULL) return FALSE;
	bOK = (fwrite(pData, 1, size, file) == (size_t)size);
	if (fclose(file) != 0) bOK = FALSE;
	if (bOK) bOK = MoveFileEx(temp, pFilename, (bNew ? 0 : MOVEFILE_REPLACE_EXISTING) | MOVEFILE_WRITE_THROUGH);
	if (!bOK) remove(temp);
	return bOK;
}

// Returns FALSE if there is a list, but it can't be read now.

static BOOL ReadCopies(Copy* pList)
{
	FILE*	file;
	char	line[200];
	char	*pHost, *pSave, *pNumber;
	int		gamer;

	ZeroMemory(pList, MAXGAMER * sizeof(Copy));
	file = fopen(COPIESFILE, "rb");
	if (file == NULL) return !IsFileThere(COPIESFILE);
	while (fgets(line, sizeof(line), file) != NULL)
	{
		line[strcspn(line, "\r\n")] = 0;
		gamer = atoi(line);
		pHost = strchr(line, '\t');
		pSave = (pHost == NULL) ? NULL : strchr(pHost + 1, '\t');
		if (pSave == NULL || gamer < 1 || gamer > MAXGAMER) continue;
		*pSave++ = 0;
		pHost++;
		if (strlen(pHost) > COOP_NAME || strlen(pSave) >= sizeof(pList->save)) continue;
		pNumber = strchr(line, ':');
		pList[gamer - 1].number = (pNumber != NULL && pNumber < pHost) ? atoi(pNumber + 1) : 1;
		strcpy(pList[gamer - 1].host, pHost);
		strcpy(pList[gamer - 1].save, pSave);
	}
	fclose(file);
	return TRUE;
}

// With an empty name, this save isn't a copy any more. There is only one for each save of a host.

static BOOL SetCopy(int gamer, const char* pHost, int number, const char* pSave)
{
	Copy	list[MAXGAMER];
	char	text[MAXGAMER * 200];
	int		i, lg = 0;

	if (!ReadCopies(list)) return FALSE;
	for (i = 0; i < MAXGAMER; i++)
	{
		if (i == gamer - 1 || (strcmp(list[i].host, pHost) == 0 && list[i].number == number)) list[i].host[0] = 0;
	}
	strcpy(list[gamer - 1].host, pHost);
	list[gamer - 1].number = number;
	strcpy(list[gamer - 1].save, pSave);
	for (i = 0; i < MAXGAMER; i++)
	{
		if (list[i].host[0] != 0) lg += sprintf(text + lg, "%d:%d\t%s\t%s\r\n", i + 1, list[i].number, list[i].host, list[i].save);
	}
	return WriteWhole(COPIESFILE, text, lg);
}

static void GetSavePath(char* pFilename, int gamer, int game)
{
	if (game == GAME_FIRST) GetProgressPath(pFilename, gamer);
	else sprintf(pFilename, "data\\info%.3d.blp", gamer);
	AddUserPath(pFilename);
}

static BOOL IsThere(int gamer, int game)
{
	char	filename[MAX_PATH];

	GetSavePath(filename, gamer, game);
	return IsFileThere(filename);
}

// Returns 0 if there is none. The save that is chosen is never free: it gets its file later. The game begins with the
// first one, so this is the last that is taken.

static int FindFree(int chosen)
{
	int		i, gamer;

	for (i = 1; i <= MAXGAMER; i++)
	{
		gamer = i % MAXGAMER + 1;
		if (gamer != chosen && !IsThere(gamer, GAME_SECOND) && !IsThere(gamer, GAME_FIRST)) return gamer;
	}
	return 0;
}

// Opens these doors in a save, everything else in it stays as it is. If it has no file for this game yet, it's pNew.
// A door is open if its byte is 0.

static BOOL OpenSave(int gamer, int game, const BYTE* pDoors, const DescInfo* pNew)
{
	char		filename[MAX_PATH];
	BYTE		data[4096];
	DescInfo*	pInfo = (DescInfo*)data;
	FILE*		file;
	int			i, size;
	BOOL		bChange = FALSE, bNew = !IsThere(gamer, game);

	GetSavePath(filename, gamer, game);
	if (!bNew)
	{
		file = fopen(filename, "rb");
		if (file == NULL) return FALSE;
		size = (int)fread(data, 1, sizeof(data), file);
		fclose(file);
		if (size < sizeof(DescInfo) || size == sizeof(data)) return FALSE; // it isn't one
	}
	else
	{
		size = sizeof(DescInfo);
		memcpy(data, pNew, size);
		bChange = TRUE;
	}
	for (i = 0; pDoors != NULL && i < sizeof(pInfo->doors); i++)
	{
		if (pDoors[i] != 0 || pInfo->doors[i] == 0) continue;
		pInfo->doors[i] = 0;
		bChange = TRUE;
	}
	return !bChange || WriteWhole(filename, data, size, bNew);
}

/////////////////////////////////////////////////////////////////////////////
// Names

static void TakeHost(char* pHost)
{
	const char*	pName = CoopGetName(0);
	int			lg;

	while (*pName == ' ') pName++;
	lg = min((int)strlen(pName), COOP_NAME);
	while (lg > 0 && pName[lg - 1] == ' ') lg--;
	memcpy(pHost, pName, lg);
	pHost[lg] = 0;
}

// If it's too long, only the name of the host is cut.

static void MakeName(char* pSave, const char* pHost, int number)
{
	char	res[60], host[COOP_NAME + 3];
	int		lg = strlen(pHost);

	LoadString(TX_COPYNAME, res, sizeof(res) - 10);
	if (number > 1) sprintf(res + strlen(res), " %d", number);
	strcpy(host, pHost);
	sprintf(pSave, res, host);
	while (lg > 1 && GetTextWidth(pSave) > NAMEWIDTH)
	{
		strcpy(host + --lg, "..");
		sprintf(pSave, res, host);
	}
}

// Is this save a copy of that of a host, or of this one and with this number?

BOOL CEvent::IsCopy(int gamer, const char* pHost, int number)
{
	Copy	list[MAXGAMER];
	Copy*	pCopy = &list[gamer - 1];
	char	name[100];

	if (gamer < 1 || gamer > MAXGAMER) return FALSE;
	ReadCopies(list);
	if (pCopy->host[0] == 0 || (pHost != NULL && (strcmp(pCopy->host, pHost) != 0 || pCopy->number != number))) return FALSE;
	return ReadName(gamer, name) && strcmp(name, pCopy->save) == 0;
}

// The player gives it another name, or deletes it.

void CEvent::CopyForget(int gamer)
{
	Copy	list[MAXGAMER];

	ReadCopies(list);
	if (gamer >= 1 && gamer <= MAXGAMER && list[gamer - 1].host[0] != 0) SetCopy(gamer, "", 0, "");
}

/////////////////////////////////////////////////////////////////////////////

// A game with others begins.

void CEvent::CopyBegin()
{
	g_told = 0;
}

void CEvent::CopyTell(int text, const char* pName)
{
	char	res[100], str[200];
	int		bit = 1 << (text - TX_COPYSAVED);

	if (g_told & bit) return;
	g_told |= bit;
	LoadString(text, res, 100);
	sprintf(str, res, pName);
	if (CoopIsPlaying()) m_pDecor->CoopTell(text, pName);
	if (CoopIsOn()) CoopPushChat(str);
}

// The doors of the host have come. This is also called at the end, in case that it has not worked before.

void CEvent::CopySave()
{
	int			gamer, game, number;
	const BYTE*	pDoors = CoopGetHubDoors(&game, &number);
	DescInfo	info;
	char		host[COOP_NAME + 1], name[100];
	BOOL		bNew, bOK;

	if (pDoors == NULL || GetSetting(SET_COOPCOPY) == 0) return;
	if (game == GAME_FIRST && !HasFirstGame()) return;
	TakeHost(host);
	if (host[0] == 0) return;

	for (gamer = 1; gamer <= MAXGAMER && !IsCopy(gamer, host, number); gamer++);
	bNew = (gamer > MAXGAMER);
	if (bNew)
	{
		gamer = FindFree(m_gamer);
		if (gamer == 0)
		{
			CopyTell(TX_COPYNOSLOT);
			return;
		}
		MakeName(name, host, number);
		if (!SetCopy(gamer, host, number, name))
		{
			CopyTell(TX_COPYFAIL);
			return;
		}
	}
	else ReadName(gamer, name);

	// The same as for a new player, see CEvent::ReadInfo.
	ZeroMemory(&info, sizeof(info));
	info.majRev = 1;
	strcpy(info.name, name);
	info.mission = 1;
	info.speed = 1;
	info.bMovie = TRUE;
	info.bHiliInfoButton = TRUE;
	info.audioVolume = m_pSound->GetAudioVolume();
	info.midiVolume = m_pSound->GetMidiVolume();
	info.prive = 1;
	info.multi = 1;
	info.nbVies = 3;
	memset(info.doors, 1, sizeof(info.doors));

	// A save always has the file of the second game.
	bOK = OpenSave(gamer, GAME_SECOND, (game == GAME_SECOND) ? pDoors : NULL, &info);
	if (!bOK && bNew) SetCopy(gamer, "", 0, "");
	if (bOK && game == GAME_FIRST) bOK = OpenSave(gamer, GAME_FIRST, pDoors, &info);
	CopyTell(bOK ? TX_COPYSAVED : TX_COPYFAIL, name);
}

/////////////////////////////////////////////////////////////////////////////
// Lobby

// While the others are in a level, the lobby doesn't know if they have begun at the hub.

static BOOL IsCopyShown()
{
	return !CoopIsHost() && (CoopGetMission() == COOP_HUB || CoopIsAway());
}

void CEvent::CopyLobby()
{
	static int	icon = ICON_COPY, tip;
	BOOL		bOn = (GetSetting(SET_COOPCOPY) != 0);

	SetHide(WM_BUTTON24, !IsCopyShown());
	SetIconMenu(WM_BUTTON24, &icon, 1);
	SetState(WM_BUTTON24, bOn);
	tip = bOn ? TX_BUTTON_COPYON : TX_BUTTON_COPYOFF;
	m_buttons[GetButtonIndex(WM_BUTTON24)].SetToolTips(&tip, 1);
}

void CEvent::CopyButton()
{
	SetSetting(SET_COOPCOPY, GetSetting(SET_COOPCOPY) == 0);
	g_told = 0;
	CopyLobby();
}

void CEvent::CopyDraw()
{
	char	text[100];
	POINT	pos;

	if (!IsCopyShown()) return;
	pos = GetButtonPos(GetButtonIndex(WM_BUTTON24));
	LoadString((GetSetting(SET_COOPCOPY) != 0) ? TX_COPYON : TX_COPYOFF, text, 100);
	DrawText(m_pPixmap, POINT(pos.x + DIMBUTTONX + 4, pos.y + 11), text, FONTLITTLE);
}
