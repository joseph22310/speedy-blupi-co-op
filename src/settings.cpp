// Settings.cpp
//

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
};

void ReadSettings()
{
	FILE*	file;
	char	buffer[1000];
	char*	pText;
	int		i, nb;

	file = fopen(SETTINGSFILE, "rb");
	if ( file == NULL )  file = fopen(OLDFILE, "rb");
	if ( file == NULL )  return;
	nb = fread(buffer, 1, sizeof(buffer)-1, file);
	buffer[nb] = 0;
	fclose(file);

	for ( i=0 ; i<SET_MAX ; i++ )
	{
		pText = strstr(buffer, g_setting[i].pName);
		if ( pText != NULL )  g_setting[i].value = atoi(pText + strlen(g_setting[i].pName));
	}
}

static void WriteSettings()
{
	FILE*	file;
	int		i;

	file = fopen(SETTINGSFILE, "wb");
	if ( file == NULL )  return;
	for ( i=0 ; i<SET_MAX ; i++ )
	{
		if ( g_setting[i].value != NOSETTING )  fprintf(file, "%s%d\r\n", g_setting[i].pName, g_setting[i].value);
	}
	fclose(file);
}

int GetSetting(int setting)
{
	return g_setting[setting].value;
}

void SetSetting(int setting, int value)
{
	if ( g_setting[setting].value == value )  return;
	g_setting[setting].value = value;
	WriteSettings();
}
