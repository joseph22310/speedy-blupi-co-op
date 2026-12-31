// Settings.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"

#define SETTINGSFILE	"data\\settings.def"
#define OLDFILE			"data\\view.def"		// name in the first versions with a wide view

static struct
{
	const char*	pName;
	int			value;
}
g_setting[SET_MAX] =
{
	{ "Zoom=",			NOSETTING },
	{ "OriginalView=",	NOSETTING },
	{ "FixedRatio=",	NOSETTING },
	{ "IntegerScale=",	NOSETTING },
	{ "FullScreen=",	NOSETTING },
	{ "SoundVolume=",	NOSETTING },
	{ "MusicVolume=",	NOSETTING },
	{ "ColorBack=",		NOSETTING },
	{ "ColorDecor=",	NOSETTING },
	{ "InputDevice=",	NOSETTING },
	{ "MenuStyle=",		NOSETTING },
	{ "BlupiColor=",	NOSETTING },
	{ "FrameRate=",		NOSETTING },
	{ "CoopWarp=",		NOSETTING },
	{ "CoopCheat=",		NOSETTING },
	{ "CoopColor=",		NOSETTING },
	{ "CoopDoors=",		NOSETTING },
	{ "CoopLives=",		NOSETTING },
	{ "CoopInternet=",	NOSETTING },
	{ "HostPort=",		NOSETTING },
	{ "Battle=",		NOSETTING },
	{ "CoopCopy=",		NOSETTING },
	{ "LastSave=",		NOSETTING },
	{ "CoopLevel=",		NOSETTING },
	{ "CoopGoal=",		NOSETTING },
	{ "CoopCheatAll=",	NOSETTING },
	{ "HostBattle=",	NOSETTING },
	{ "Record=",		NOSETTING },
	{ "CoopKeep=",		NOSETTING },
	{ "Race=",			NOSETTING },
	{ "BuildFree=",		NOSETTING },
	{ "BuildGrid=",		NOSETTING },
	{ "BuildStack=",	NOSETTING },
	{ "BuildLock=",		NOSETTING },
	{ "BuildCorner=",		NOSETTING },
	{ "BuildStatus=",		NOSETTING },
	{ "BuildTrace=",		NOSETTING },
	{ "PencilColor=",	NOSETTING },
	{ "PencilAll=",		NOSETTING },
	{ "PencilRange=",	NOSETTING },
	{ "BuildView=",		NOSETTING },	// not "...Zoom=": the first one would be found in it
	{ "BuildSpeed=",	NOSETTING },
	{ "TourSeen=",		NOSETTING },
	{ "BuildAI=",		NOSETTING },
	{ "VideoSize=",		NOSETTING },
	{ "VideoRate=",		NOSETTING },
	{ "VideoQuality=",	NOSETTING },
	{ "VideoLarge=",	NOSETTING },	// not "...Zoom=", as above
	{ "VideoNames=",	NOSETTING },
	{ "VideoSound=",	NOSETTING },
	{ "VideoCard=",		NOSETTING },
	{ "HostNumber=",	NOSETTING },
	{ "KeyLeft=",		NOSETTING },
	{ "KeyRight=",		NOSETTING },
	{ "KeyUp=",			NOSETTING },
	{ "KeyDown=",		NOSETTING },
	{ "KeyJump=",		NOSETTING },
	{ "KeyAction=",		NOSETTING },
	{ "KeyChat=",		NOSETTING },
	{ "KeyEmote=",		NOSETTING },
	{ "KeyTeleport=",	NOSETTING },
	{ "KeyIdle=",		NOSETTING },
	{ "KeyPause=",		NOSETTING },
	{ "PadJump=",		NOSETTING },
	{ "PadAction=",		NOSETTING },
	{ "PadChat=",		NOSETTING },
	{ "PadEmote=",		NOSETTING },
	{ "PadTeleport=",	NOSETTING },
	{ "PadIdle=",		NOSETTING },
	{ "PadPause=",		NOSETTING },
	{ "PadMenu=",		NOSETTING },
	{ "PadHighJump=",	NOSETTING },
	{ "PadSmallJump=",	NOSETTING },
};

static int		g_lent[SET_MAX];		// what the player has chosen for the editor, while the tutorial has something else
static BOOL		g_bLent = FALSE;
static BOOL		g_bNoWrite = FALSE;		// the file is protected: what the player chooses is only for this time

// Reads what is in the file now, NOSETTING for what is not in it.

static BOOL ReadValues(int* pValue)
{
	FILE*	file;
	char	buffer[2000];
	char*	pText;
	int		i, nb;

	file = fopen(SETTINGSFILE, "rb");
	if ( file == NULL )  file = fopen(OLDFILE, "rb");
	if ( file == NULL )  return FALSE;
	nb = fread(buffer, 1, sizeof(buffer)-1, file);
	buffer[nb] = 0;
	fclose(file);

	for ( i=0 ; i<SET_MAX ; i++ )
	{
		pText = strstr(buffer, g_setting[i].pName);
		pValue[i] = (pText != NULL) ? atoi(pText + strlen(g_setting[i].pName)) : NOSETTING;
	}
	return TRUE;
}

void ReadSettings()
{
	RefreshSettings(0, SET_MAX-1);
}

// The game can run several times in the same folder. This takes over what another one has changed.

void RefreshSettings(int first, int last)
{
	int		value[SET_MAX], i;

	if ( g_bNoWrite || !ReadValues(value) )  return;
	for ( i=first ; i<=last ; i++ )  g_setting[i].value = value[i];
}

static BOOL IsLent(int setting)
{
	return g_bLent && setting >= SET_BUILDFREE && setting <= SET_BUILDSPEED;
}

// These settings only change for a while: nothing of it is written, and then they are like before.

void SettingsLend(BOOL bLend)
{
	int		i;

	if ( bLend == g_bLent )  return;
	for ( i=0 ; i<SET_MAX ; i++ )
	{
		if ( bLend )           g_lent[i] = g_setting[i].value;
		else if ( IsLent(i) )  g_setting[i].value = g_lent[i];
	}
	g_bLent = bLend;
}

// Writes only this setting: the others stay as they are in the file, also if this game has older ones.

static void WriteSetting(int setting)
{
	FILE*	file;
	int		value[SET_MAX], i;
	BOOL	bFile;

	if ( IsLent(setting) )  return;
	bFile = ReadValues(value);
	if ( bFile && value[setting] == g_setting[setting].value )  return;
	for ( i=0 ; i<SET_MAX ; i++ )
	{
		if ( i == setting || !bFile || value[i] == NOSETTING )  value[i] = IsLent(i) ? g_lent[i] : g_setting[i].value;
	}

	file = fopen(SETTINGSFILE, "wb");
	g_bNoWrite = (file == NULL);
	if ( file == NULL )  return;
	for ( i=0 ; i<SET_MAX ; i++ )
	{
		if ( value[i] != NOSETTING )  fprintf(file, "%s%d\r\n", g_setting[i].pName, value[i]);
	}
	fclose(file);
}

int GetSetting(int setting)
{
	return g_setting[setting].value;
}

// The number for SET_BATTLE. In older versions, there was less room for the player's own levels.

int GetBattle()
{
	int		battle = GetSetting(SET_BATTLE);

	if (battle > 1000 && battle < 100000) battle = OWNBATTLE + OWNSAVE * ((battle - 1000) / 100) + battle % 100;
	else if (battle > 100000 && battle < OWNBATTLE) battle = OWNBATTLE + OWNSAVE * ((battle - 100000) / 1000) + battle % 1000;
	return battle;
}

void SetSetting(int setting, int value)
{
	g_setting[setting].value = value;
	WriteSetting(setting);
}
