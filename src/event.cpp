// Event.cpp
//

#include <windows.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>
//#include <ddraw.h>
#include <direct.h>
#include <io.h>
#include "def.h"
#include "step.h"
#include "colors.h"
#include "record.h"
#include "solo.h"
#include "replay.h"
#include "resource.h"
//#include "pixmap.h"
//#include "sound.h"
#include "decor.h"
#include "cheats.h"
#include "movie.h"
#include "screen.h"
#include "view.h"
#include "game.h"
#include "ghost.h"
#include "hubgame.h"
#include "folders.h"
#include "joint.h"
#include "keys.h"
#include "levels.h"
#include "settings.h"

extern void ToggleFullScreen(HWND hWnd);
//#include "button.h"
//#include "menu.h"
//#include "jauge.h"
#include "event.h"
#include "coopsave.h"
#include "build.h"
#include "buildnpc.h"
#include "buildside.h"
#include "buildview.h"
#include "custom.h"
#include "emote.h"
#include "text.h"
#include "misc.h"
#include "network.h"
#include "newversion.h"
#include "notice.h"
#include "watch.h"

#define DEF_TIME_DEMO  1000

// Not in the original: how far a player is in the game that is not played now. For the other one,
// it is in m_mission, m_nbVies and the doors of CDecor. See CEvent::ChooseGame.

typedef struct
{
	int mission;
	int nbVies;
	BYTE doors[200];
}
Progress;

static Progress g_otherGame;

static int g_coopIndex = -1; // like m_saveIndex, for the levels with others that the host has saved

// Not in the original: this number in the reserve of a save makes its speed x1.5 instead of x1. The original doesn't look
// there, and can leave anything in it.

#define SPEEDHALF	0x5B15

// Not in the original: the color of Blupi with only one player (0..MAXCOLOR - 1).

static int GetBlupiColor()
{
	int	color = GetSetting(SET_BLUPICOLOR);

	return (color < 0 || color >= MAXCOLOR) ? 0 : color;
}

// Its button in the settings.

static int GetColorButton(int color)
{
	return (color < MAXTEAM) ? WM_BUTTON22 + color : WM_BUTTON28 + color - MAXTEAM;
}

// The original has 8 saves, on one page.

#define WM_BATTLELEVEL	WM_BUTTON1		// in the editor: is this level for battles?
#define WM_SAVEPREV	WM_BUTTON21		// the two buttons for the other pages
#define WM_SAVENEXT	WM_BUTTON22
#define SAVEWIDTH	234						// of one of them on the page

static int g_savePage = 0;
static char g_saveDoors[SAVEPAGE][100];
static int g_saves[MAXGAMER];		// what the list shows, see SaveList
static int g_nbSaves = 0;
static BOOL g_bTestSaved = TRUE;		// is the level that is tried out in its own file too?
static BOOL g_bSavedMap = FALSE;		// is the small picture that of the saved game that is chosen? See ReadAll

// With more saves than in the original, the list has two columns. Otherwise it looks like there.

static BOOL IsSavesLong()
{
	return g_nbSaves > SAVEFIRST;
}

static int GetSaveWidth()
{
	return IsSavesLong() ? SAVEWIDTH : 470;
}

static int GetSavePages()
{
	return max((g_nbSaves + SAVEPAGE - 1) / SAVEPAGE, 1);
}

// The save that is at this place of the page (0..SAVEPAGE-1), or 0.

static int SaveAt(int i)
{
	i += g_savePage * SAVEPAGE;
	return (i < g_nbSaves) ? g_saves[i] : 0;
}

// Where a save is in the list, or -1.

static int SavePlace(int gamer)
{
	int		i;

	for (i = 0; i < g_nbSaves; i++)
	{
		if (g_saves[i] == gamer) return i;
	}
	return -1;
}

// Not in the original, which stops after 100 of them: the names of all levels in the folder User.

static char (*g_pUserFile)[MAX_PATH] = NULL;
static int g_maxUserFile = 0;			// there is room for so many

static int CompareUserFile(const void* pA, const void* pB)
{
	return strcmp((const char*)pA, (const char*)pB);
}

static int UserFileRead()
{
	struct _finddata_t	find;
	long				hFile;
	void*				pNew;
	int					nb = 0;

	hFile = _findfirst("\\User\\*.xch", &find);
	if (hFile == -1) return 0;
	do
	{
		if (nb == g_maxUserFile)
		{
			pNew = realloc(g_pUserFile, (g_maxUserFile * 2 + 100) * sizeof(g_pUserFile[0]));
			if (pNew == NULL) break;
			g_pUserFile = (char (*)[MAX_PATH])pNew;
			g_maxUserFile = g_maxUserFile * 2 + 100;
		}
		strcpy(g_pUserFile[nb++], find.name);
	}
	while (_findnext(hFile, &find) == 0);
	_findclose(hFile);

	if (nb > 0) qsort(g_pUserFile, nb, sizeof(g_pUserFile[0]), CompareUserFile);
	return nb;
}

#define DRAGMOVE	6		// so far, the mouse must move until a save goes with it
#define DRAGTIME	600		// so long, it must be on the button of another page to go there, in milliseconds

static int g_dragSave = 0;			// the one that the mouse has taken
static BOOL g_bDrag = FALSE;		// and it moves
static POINT g_dragPos;
static DWORD g_dragTime = 0;



// Toutes les premières lettres doivent
// être différentes !

static char cheat_code[NBCHEAT][15] =
{
	"XMISSION",		// 0 (xnjttjpo)
	"OPENDOORS",	// 1
	"CLEANALL",		// 2
	"MEGABLUPI",	// 3
	"LAYEGG",		// 4
	"KILLEGG",		// 5
	"FUNSKATE",		// 6
	"GIVECOPTER",	// 7
	"JEEPDRIVE",	// 8 
	"ALLTREASURE",
	"ENDGOAL",
	"SHOWSECRET",
	"ROUNDSHIELD",
	"QUICKLOLLIPOP",
	"TENBOMBS",
	"BIRDLIME",
	"DRIVETANK",
	"POWERCHARGE",
	"HIDEDRINK",
	"NETPACKED",
	"ZNETDEBUG",
	"YNOSMOOTH",
	"IOVERCRAFT",
	"UDYNAMITE",
	"WELLKEYS",
	"FREECAM",		// not in the original, like the next ones: see cheats.h
	"FLYMODE1",
	"FLYMODE2",
	"AIRJUMP",
	"MOONJUMP",
	"WATERLUNGS",
	"REVIVEALL",
	"BRINGALL",
	"TINYBLUPI",
	"GIANTBLUPI",
	"SAFECOPTER",
	"FASTBLUPI",
	"WATERWALK",
	"STEADYFEET",
	"DISCOBLUPI",
	"HEADSTAND",
};



/////////////////////////////////////////////////////////////////////////////


static Phase table[] =
{
	{
		WM_PHASE_TESTCD,
		"init.blp",
		FALSE,
		FALSE,
		{ 0 }
	},
	{
		WM_PHASE_INTRO1,
		"intro1.blp",
		FALSE,
		FALSE,
		{ 0 }
	},
	{
		WM_PHASE_INTRO2,
		"intro2.blp",
		FALSE,
		FALSE,
		{ 0 }
	},
	{
		WM_PHASE_INIT,
		"init.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMER,
				0,{ 1, 48 },
				44, 410,		// original: 86, without the two buttons behind the next one
				{ 1, 109 }
			},
			{
				WM_PHASE_DEMO,
				0,{ 1, 84 },
				86, 410,		// original: 128
				{ 1, 212 }
			},
			{
				WM_PHASE_SERVICE,	// not in the original
				0,{ 1, 83 },
				128, 410,
				{ 1, 196 }
			},
			{
				WM_DISCORD,			// not in the original
				0,{ 1, IC_BT_DISCORD },
				170, 410,
				{ 1, TX_DISCORD }
			},
			{
				WM_NEWEST,			// not in the original: only one of these two is shown
				0,{ 1, IC_BT_NEWEST },
				519, 410,
				{ 1, TX_BUTTON_NEWEST }
			},
			{
				WM_NEWVERSION,
				0,{ 1, IC_BT_UPDATE },
				519, 410,
				{ 1, TX_BUTTON_UPDATE }
			},
			{
				WM_PHASE_BYE,
				0,{ 1, 6 },
				561, 410,		// original: 540, without these buttons
				{ 1, 106 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_GAMER,
		"gamer.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				60, 58,
				{ 1, 117 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				60, 98,
				{ 1, 117 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				60, 138,
				{ 1, 117 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				60, 178,
				{ 1, 117 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				60, 218,
				{ 1, 117 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				60, 258,
				{ 1, 117 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				60, 298,
				{ 1, 117 }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				60, 338,
				{ 1, 117 }
			},
			{
				WM_BUTTON9,				// not in the original: the second column, and the pages
				0,{ 0 },
				290, 58,
				{ 1, 117 }
			},
			{
				WM_BUTTON10,
				0,{ 0 },
				290, 98,
				{ 1, 117 }
			},
			{
				WM_BUTTON11,
				0,{ 0 },
				290, 138,
				{ 1, 117 }
			},
			{
				WM_BUTTON12,
				0,{ 0 },
				290, 178,
				{ 1, 117 }
			},
			{
				WM_BUTTON13,
				0,{ 0 },
				290, 218,
				{ 1, 117 }
			},
			{
				WM_BUTTON14,
				0,{ 0 },
				290, 258,
				{ 1, 117 }
			},
			{
				WM_BUTTON15,
				0,{ 0 },
				290, 298,
				{ 1, 117 }
			},
			{
				WM_BUTTON16,
				0,{ 0 },
				290, 338,
				{ 1, 117 }
			},
			{
				WM_SAVEPREV,
				0,{ 1, IC_BT_ARROWUP },
				546, 92,
				{ 1, TX_BUTTON_PAGEPREV }
			},
			{
				WM_SAVENEXT,
				0,{ 1, IC_BT_ARROWDOWN },
				546, 134,
				{ 1, TX_BUTTON_PAGENEXT }
			},
			{
				WM_PHASE_NAMEGAMER,
				0,{ 1, 46 },
				546, 178,
				{ 1, 118 }
			},
			{
				WM_PHASE_CLEARGAMER,
				0,{ 1, 36 },
				546, 220,
				{ 1, 127 }
			},
			{
				WM_PHASE_DOPLAY,
				0,{ 1, 48 },
				45, 414,		// original: 65, without the button for the recorded games
				{ 1, 195 }
			},
			{
				WM_PHASE_SERVICE,
				0,{ 1, 83 },
				87, 414,
				{ 1, 196 }
			},
			{
				WM_PHASE_PRIVATE,
				0,{ 1, 49 },
				129, 414,
				{ 1, 188 }
			},
			{
				WM_PHASE_GAMEREAD,
				0,{ 1, 52 },
				171, 414,
				{ 1, 264 }
			},
			{
				WM_PHASE_RECORDS,	// not in the original
				0,{ 1, IC_BT_RECORD },
				213, 414,
				{ 1, TX_RECORDS }
			},
			{
				WM_PHASE_SETUP,
				0,{ 1, 47 },
				330, 414,
				{ 1, 128 }
			},
			{
				WM_PHASE_INIT,
				0,{ 1, 40 },
				540, 414,
				{ 1, 111 }
			},
			{
				WM_LOOK1,			// not in the original: only one of these two is shown
				0,{ 1, IC_BT_TEAM1 },
				546, 284,
				{ 1, TX_LOOKFIRST }
			},
			{
				WM_LOOK2,
				0,{ 1, IC_BT_TEAM2 },
				546, 284,
				{ 1, TX_LOOKSECOND }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_NAMEGAMER,
		"name.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DONAMEGAMER,
				0,{ 1, 18 },
				222, 326,
				{ 1, 174 }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 36 },
				378, 326,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_CLEARGAMER,
		"clear.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DOCLEARGAMER,
				0,{ 1, 18 },
				222, 326,
				{ 1, 176 }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 36 },
				378, 326,
				{ 1, 177 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_SESSION, // not like the original: see SessionDraw
		"session.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				120, 106,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				120, 146,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				120, 186,
				{ 0 }
			},
			{
				WM_BUTTON10,
				0,{ 1, 72 },
				490, 106,
				{ 1, 246 }
			},
			{
				WM_BUTTON11,
				0,{ 1, 73 },
				490, 186,
				{ 1, 245 }
			},
			{
				WM_PHASE_DOADDRESS,
				0,{ 1, IC_BT_JOIN },
				490, 258,
				{ 1, TX_BUTTON_JOINCODE }
			},
			{
				WM_PHASE_NETNAME,
				0,{ 1, IC_BT_NAME },
				120, 304,
				{ 1, TX_BUTTON_NETNAME }
			},
			{
				WM_PHASE_PORT,
				0,{ 1, IC_BT_SETUP },
				490, 304,
				{ 1, TX_BUTTON_PORT }
			},
			{
				WM_PHASE_DP_JOIN,
				0,{ 1, 45 },
				94, 389,
				{ 1, 247 }
			},
			{
				WM_PHASE_DP_CREATELOBBY,
				0,{ 1, 43 },
				196, 389,
				{ 1, 248 }
			},
			{
				WM_PHASE_RECORDS,	// not in the original
				0,{ 1, IC_BT_RECORD },
				368, 381,
				{ 1, TX_RECORDS }
			},
			{
				WM_PHASE_DP_CANCELSESSION,
				0,{ 1, 36 },
				485, 389,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_MULTI,
		"multi.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				80, 98,
				{ 1, 207 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				80, 140,
				{ 1, 207 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				80, 182,
				{ 1, 207 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				80, 224,
				{ 1, 207 }
			},
			{
				WM_BUTTON11,
				0,{ 1, 36 },
				288, 98,
				{ 1, 208 }
			},
			{
				WM_BUTTON12,
				0,{ 1, 36 },
				288, 140,
				{ 1, 208 }
			},
			{
				WM_BUTTON13,
				0,{ 1, 36 },
				288, 182,
				{ 1, 208 }
			},
			{
				WM_BUTTON14,
				0,{ 1, 36 },
				288, 224,
				{ 1, 208 }
			},
			{
				WM_BUTTON5,				// not in the original: the players 5 to 8, see GetButtonPos
				0,{ 0 },
				80, 98,
				{ 1, 207 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				80, 140,
				{ 1, 207 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				80, 182,
				{ 1, 207 }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				80, 224,
				{ 1, 207 }
			},
			{
				WM_BUTTON31,
				0,{ 1, 36 },
				288, 98,
				{ 1, 208 }
			},
			{
				WM_BUTTON32,
				0,{ 1, 36 },
				288, 140,
				{ 1, 208 }
			},
			{
				WM_BUTTON33,
				0,{ 1, 36 },
				288, 182,
				{ 1, 208 }
			},
			{
				WM_BUTTON34,
				0,{ 1, 36 },
				288, 224,
				{ 1, 208 }
			},
			{
				WM_BUTTON20,
				0,{ 1, 94 },
				404, 388,
				{ 1, 262 }
			},
			{
				WM_PREV,
				0,{ 1, 50 },
				438, 249,
				{ 1, 107 }
			},
			{
				WM_NEXT,
				0,{ 1, 51 },
				480, 249,
				{ 1, 108 }
			},
			{
				WM_PHASE_DP_STARTMULTI,
				0,{ 1, 48 },
				508, 389,
				{ 1, 252 }
			},
			{
				WM_PHASE_DP_CANCELMULTI,
				0,{ 1, 36 },
				508, 330,
				{ 1, 175 }
			},
			{
				WM_BUTTON15,			// not in the original, like the next two
				0,{ 1, IC_BT_TEAM2 },
				556, 249,
				{ 1, TX_BUTTON_BATTLELIST }
			},
			{
				WM_BUTTON29,		// the host has made this level: can the others keep it?
				0,{ 1, IC_BT_WRITE },
				363, 249,
				{ 1, TX_BUTTON_KEEPOFF }
			},
			{
				WM_BUTTON30,
				0,{ 1, IC_BT_WRITE },
				556, 249,
				{ 1, TX_TAKE }
			},
			{
				WM_BUTTON19,
				0,{ 1, IC_BT_MULTI },
				404, 296,
				{ 1, TX_BUTTON_NETOFF }
			},
			{
				WM_BUTTON21,
				0,{ 1, IC_BT_WRITE },
				404, 337,
				{ 1, TX_BUTTON_COPYCODE }
			},
			{
				WM_PHASE_PLAYERS,
				0,{ 1, IC_BT_FORALL },
				507, 14,
				{ 1, TX_BUTTON_PLAYERS }
			},
			{
				WM_BUTTON27,		// are the code and the addresses hidden?
				0,{ 1, IC_BT_HIDE },
				548, 14,
				{ 1, TX_BUTTON_CODESHOW }
			},
			{
				WM_PHASE_COOPENTER,		// to watch a battle: at the place of the button that starts one
				0,{ 1, IC_BT_DEMO },
				508, 389,
				{ 1, TX_BUTTON_WATCH }
			},
			{
				WM_BUTTON39,			// a level that they build together: on its small picture, see evjoint.cpp
				0,{ 1, 49 },
				541, 75,
				{ 1, TX_BUTTON_JOINT }
			},
			{
				WM_BUTTON37,		// the host switches between co-op and battle
				0,{ 1, IC_BT_TOGETHER },
				44, 14,
				{ 1, TX_BUTTON_MODECOOP }
			},
			{
				WM_BUTTON38,
				0,{ 1, IC_BT_BATTLE },
				134, 14,
				{ 1, TX_BUTTON_MODEBATTLE }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_INFO,
		"info.blp",
		FALSE,
		TRUE,
		{
			{
				WM_PHASE_WRITEDESIGN,
				0,{ 1, 53 },
				166, 306, // original: 188, 232 and 276, there was no button for the picture
				{ 1, 113 }
			},
			{
				WM_PHASE_READDESIGN,
				0,{ 1, 52 },
				210, 306,
				{ 1, 112 }
			},
			{
				WM_PHASE_CLEARDESIGN,
				0,{ 1, 36 },
				298, 306,
				{ 1, 183 }
			},
			{
				WM_PHASE_MAPS,			// not in the original
				0,{ 1, IC_BT_MAP },
				254, 306,
				{ 1, TX_MAPSTIP }
			},
			{
				WM_PREV,
				0,{ 1, 50 },
				188, 398,
				{ 1, 107 }
			},
			{
				WM_PHASE_PLAYMOVIE,
				0,{ 1, 48 },
				232, 398,
				{ 1, 109 }
			},
			{
				WM_NEXT,
				0,{ 1, 51 },
				276, 398,
				{ 1, 108 }
			},
			{
				WM_PHASE_BUILD,
				0,{ 1, 49 },
				422, 98,
				{ 1, 110 }
			},
			{
				WM_BATTLELEVEL,			// not in the original
				0,{ 1, IC_BT_BATTLE },
				422, 170,				// the three below are a little lower than in the original
				{ 1, TX_BUTTON_TOBATTLE }
			},
			{
				WM_PHASE_REGION,
				0,{ 1, 22 },
				422, 214,
				{ 1, TX_SIZETIP } // original: 144
			},
			{
				WM_PHASE_NAMEDESIGN,
				0,{ 1, 46 },
				422, 258,
				{ 1, 185 }
			},
			{
				WM_PHASE_MUSIC,
				0,{ 1, 44 },
				422, 302,
				{ 1, 129 }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 40 },
				422, 398,
				{ 1, 111 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_PLAY,
		"",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_PLAYTEST,
		"",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_STOP,
		"stop.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMEWRITE,
				0,{ 1, 53 },
				187, 178,
				{ 1, 263 }
			},
			{
				WM_PHASE_GAMEREADp,
				0,{ 1, 52 },
				187, 296,
				{ 1, 264 }
			},
			{
				WM_PHASE_SETUPp,
				0,{ 1, 47 },
				330, 156,			// original: 350, there was no button for the cheats
				{ 1, 128 }
			},
			{
				WM_PHASE_HELP,
				0,{ 1, 86 },
				371, 156,			// original: 391
				{ 1, 267 }
			},
			{
				WM_PHASE_QUITPLAY,
				0,{ 1, 78 },
				413, 262,
				{ 1, 266 }
			},
			{
				WM_PHASE_PLAY,
				0,{ 1, 77 },
				413, 323,
				{ 1, 265 }
			},
			{
				WM_PHASE_CHEAT,		// not in the original
				0,{ 1, IC_BT_KEY },
				412, 156,
				{ 1, TX_CHEATS }
			},
			{
				WM_BUTTON1,			// not in the original
				0,{ 1, IC_BT_IDLE },
				300, 292,
				{ 1, TX_BUTTON_IDLE }
			},
			{
				WM_PHASE_PLAYERS,	// not in the original: for a host
				0,{ 1, IC_BT_FORALL },
				300, 246,
				{ 1, TX_BUTTON_PLAYERS }
			},
			{
				WM_BUTTON30,		// not in the original: the level of the host, see evkeep.cpp
				0,{ 1, IC_BT_WRITE },
				300, 246,
				{ 1, TX_TAKE }
			},
			{
				WM_BUTTON2,			// not in the original: for one player
				0,{ 1, IC_BT_RACE },
				RACEMENUX, RACEMENUY,
				{ 1, TX_RACE }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_HELP,
		"help.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_PLAY,
				0,{ 1, 18 },
				442, 358,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_GAMEREAD,
		"gread.blp",
		FALSE,
		TRUE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				280, 110,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				280, 150,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				280, 190,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				280, 230,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				280, 270,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				280, 310,
				{ 0 }
			},
			{
				WM_BUTTON20,
				0,{ 1, 18 },
				330, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 36 },
				458, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_COOPREAD, // not in the original
		"gread.blp",
		FALSE,
		TRUE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				280, 110,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				280, 150,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				280, 190,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				280, 230,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				280, 270,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				280, 310,
				{ 0 }
			},
			{
				WM_BUTTON20,
				0,{ 1, 18 },
				330, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_COOP,
				0,{ 1, 36 },
				458, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_GAMEREADp,
		"gread.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				280, 110,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				280, 150,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				280, 190,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				280, 230,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				280, 270,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				280, 310,
				{ 0 }
			},
			{
				WM_BUTTON20,
				0,{ 1, 18 },
				330, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_STOP,
				0,{ 1, 36 },
				458, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_GAMEWRITE,
		"gwrite.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				280, 110,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				280, 150,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				280, 190,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				280, 230,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				280, 270,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				280, 310,
				{ 0 }
			},
			{
				WM_BUTTON20,
				0,{ 1, 18 },
				330, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_STOP,
				0,{ 1, 36 },
				458, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_SETUP,
		"setup.blp", // the places of the buttons are not those of the original, see DrawSetup
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, 50 },
				70, 110,
				{ 1, 130 }
			},
			{
				WM_BUTTON2,
				0,{ 1, 51 },
				110, 110,
				{ 1, 131 }
			},
			{
				WM_BUTTON3,
				0,{ 1, 50 },
				190, 110,
				{ 1, 132 }
			},
			{
				WM_BUTTON4,
				0,{ 1, 51 },
				230, 110,
				{ 1, 133 }
			},
			{
				WM_BUTTON5,
				0,{ 1, 133 },
				70, 330,
				{ 1, 154 }
			},
			{
				WM_BUTTON6,
				0,{ 1, 134 },
				110, 330,
				{ 1, 155 }
			},
			{
				WM_BUTTON13,
				0,{ 1, 135 },
				170, 330,
				{ 1, 305 }
			},
			{
				WM_BUTTON14,
				0,{ 1, 136 },
				210, 330,
				{ 1, 306 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				70, 191,
				{ 1, 156 }
			},
			{
				WM_PHASE_KEYS,		// not in the original
				0,{ 1, IC_BT_KEYBOARD },
				262, 191,
				{ 1, TX_KEYSBUTTON }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				70, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON9,
				0,{ 0 },
				118, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON10,
				0,{ 0 },
				166, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON11,
				0,{ 0 },
				214, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON12,
				0,{ 0 },
				262, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON15,
				0,{ 1, 50 },
				332, 106,
				{ 1, TX_BUTTON_ZOOMOUT }
			},
			{
				WM_BUTTON16,
				0,{ 1, 51 },
				372, 106,
				{ 1, TX_BUTTON_ZOOMIN }
			},
			{
				WM_BUTTON17,
				0,{ 1, 79 },
				470, 106,
				{ 1, TX_BUTTON_ORIGINALVIEW }
			},
			{
				WM_BUTTON18,
				0,{ 1, 13 },
				470, 150,
				{ 1, TX_BUTTON_FIXEDRATIO }
			},
			{
				WM_BUTTON19,
				0,{ 1, 38 },
				470, 194,
				{ 1, TX_BUTTON_INTEGERSCALE }
			},
			{
				WM_BUTTON21,
				0,{ 1, 15 },
				332, 150,
				{ 1, TX_BUTTON_FULLSCREEN }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{
				WM_BUTTON22,		// not in the original: the colors, see GetColorButton
				0,{ 0 },
				332, 290,
				{ 1, TX_BLUPIYELLOW }
			},
			{
				WM_BUTTON23,
				0,{ 0 },
				372, 290,
				{ 1, TX_BLUPIORANGE }
			},
			{
				WM_BUTTON24,
				0,{ 0 },
				412, 290,
				{ 1, TX_BLUPIBLUE }
			},
			{
				WM_BUTTON25,
				0,{ 0 },
				452, 290,
				{ 1, TX_BLUPIGREEN }
			},
			{
				WM_BUTTON28,
				0,{ 0 },
				332, 330,
				{ 1, TX_BLUPIRED }
			},
			{
				WM_BUTTON29,
				0,{ 0 },
				372, 330,
				{ 1, TX_BLUPIPURPLE }
			},
			{
				WM_BUTTON30,
				0,{ 0 },
				412, 330,
				{ 1, TX_BLUPIPINK }
			},
			{
				WM_BUTTON31,
				0,{ 0 },
				452, 330,
				{ 1, TX_BLUPIWHITE }
			},
			{
				WM_BUTTON26,
				0,{ 1, 50 },
				332, 194,
				{ 1, TX_BUTTON_RATEDOWN }
			},
			{
				WM_BUTTON27,
				0,{ 1, 51 },
				372, 194,
				{ 1, TX_BUTTON_RATEUP }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_SETUPp,
		"setup.blp", // the places of the buttons are not those of the original, see DrawSetup
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, 50 },
				70, 110,
				{ 1, 130 }
			},
			{
				WM_BUTTON2,
				0,{ 1, 51 },
				110, 110,
				{ 1, 131 }
			},
			{
				WM_BUTTON3,
				0,{ 1, 50 },
				190, 110,
				{ 1, 132 }
			},
			{
				WM_BUTTON4,
				0,{ 1, 51 },
				230, 110,
				{ 1, 133 }
			},
			{
				WM_BUTTON5,
				0,{ 1, 133 },
				70, 330,
				{ 1, 154 }
			},
			{
				WM_BUTTON6,
				0,{ 1, 134 },
				110, 330,
				{ 1, 155 }
			},
			{
				WM_BUTTON13,
				0,{ 1, 135 },
				170, 330,
				{ 1, 305 }
			},
			{
				WM_BUTTON14,
				0,{ 1, 136 },
				210, 330,
				{ 1, 306 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				70, 191,
				{ 1, 156 }
			},
			{
				WM_PHASE_KEYS,		// not in the original
				0,{ 1, IC_BT_KEYBOARD },
				262, 191,
				{ 1, TX_KEYSBUTTON }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				70, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON9,
				0,{ 0 },
				118, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON10,
				0,{ 0 },
				166, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON11,
				0,{ 0 },
				214, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON12,
				0,{ 0 },
				262, 230,
				{ 1, 157 }
			},
			{
				WM_BUTTON15,
				0,{ 1, 50 },
				332, 106,
				{ 1, TX_BUTTON_ZOOMOUT }
			},
			{
				WM_BUTTON16,
				0,{ 1, 51 },
				372, 106,
				{ 1, TX_BUTTON_ZOOMIN }
			},
			{
				WM_BUTTON17,
				0,{ 1, 79 },
				470, 106,
				{ 1, TX_BUTTON_ORIGINALVIEW }
			},
			{
				WM_BUTTON18,
				0,{ 1, 13 },
				470, 150,
				{ 1, TX_BUTTON_FIXEDRATIO }
			},
			{
				WM_BUTTON19,
				0,{ 1, 38 },
				470, 194,
				{ 1, TX_BUTTON_INTEGERSCALE }
			},
			{
				WM_BUTTON21,
				0,{ 1, 15 },
				332, 150,
				{ 1, TX_BUTTON_FULLSCREEN }
			},
			{
				WM_PHASE_PLAY,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{
				WM_BUTTON22,		// not in the original: the colors, see GetColorButton
				0,{ 0 },
				332, 290,
				{ 1, TX_BLUPIYELLOW }
			},
			{
				WM_BUTTON23,
				0,{ 0 },
				372, 290,
				{ 1, TX_BLUPIORANGE }
			},
			{
				WM_BUTTON24,
				0,{ 0 },
				412, 290,
				{ 1, TX_BLUPIBLUE }
			},
			{
				WM_BUTTON25,
				0,{ 0 },
				452, 290,
				{ 1, TX_BLUPIGREEN }
			},
			{
				WM_BUTTON28,
				0,{ 0 },
				332, 330,
				{ 1, TX_BLUPIRED }
			},
			{
				WM_BUTTON29,
				0,{ 0 },
				372, 330,
				{ 1, TX_BLUPIPURPLE }
			},
			{
				WM_BUTTON30,
				0,{ 0 },
				412, 330,
				{ 1, TX_BLUPIPINK }
			},
			{
				WM_BUTTON31,
				0,{ 0 },
				452, 330,
				{ 1, TX_BLUPIWHITE }
			},
			{
				WM_BUTTON26,
				0,{ 1, 50 },
				332, 194,
				{ 1, TX_BUTTON_RATEDOWN }
			},
			{
				WM_BUTTON27,
				0,{ 1, 51 },
				372, 194,
				{ 1, TX_BUTTON_RATEUP }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_LOST,
		"lost.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_PLAY,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_LOSTDESIGN,
		"lost.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_INFO,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_LOSTMULTI,
		"lost.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMER,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_WIN,
		"win.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMER,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_WINDESIGN,
		"win.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_INFO,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_WINMULTI,
		"win.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMER,
				0,{ 1, 18 },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_BUILD,
		"",
		FALSE,
		FALSE,
		{
			{
				WM_DECOR1,
				0,{ 1, 6 },
				11, 6, // original: 11
				{ 1, 1000 }
			},
			{
				WM_DECOR2,
				0,{ 11, 31, 29, 32, 69, 33, 37, 82, 130, 139, 30, 142 },
				11, 45, // original: 53
				{ 11, 2030, 1023, 2072, 1042, 2047, 1026, 1049, 1076, 1080, 1021, 1082 }
			},
			{
				WM_DECOR3,
				0,{ 8, 0, 1, 2, 27, 34, 35, 67, 106 },
				11, 84, // original: 95
				{ 8, 1001, 1002, 1003, 1020, 1024, 1025, 1038, 1062 }
			},
			{
				WM_DECOR4,
				0,{ 10, 22, 59, 68, 118, 127, 100, 128, 129, 39, 38 },
				11, 123, // original: 137
				{ 10, 2033, 1032, 1037, 1067, 1075, 1061, 1074, 1076, 2038, 2041 }
			},
			{
				WM_DECOR5,
				0,{ 11, 137, 138, 65, 66, 112, 58, 23, 80, 81, 79, IC_BT_DREAM }, // original: not the last one
				11, 162, // original: 179
				{ 11, 1079, 1080, 1039, 1040, 1065, 1031, 1015, 1047, 1048, 1022, 1017 }
			},
			{
				WM_DECOR6,
				0,{ 13, 8, 9, 107, 26, IC_BT_LAVAFIRST, 42, 41, 131, 143, 132, 101, 120, 122 }, // original: without IC_BT_LAVAFIRST
				11, 201, // original: 221
				{ 13, 1006, 1007, 1063, 1018, TX_LAVAFIRST, 1028, 1027, 1077, 1083, 1078, 1064, 1069, 1071 }
			},
			{
				WM_DECOR7,
				0,{ 13, 21, 20, 19, 28, 121, 16, 55, 60, 113, 140, 54, 95, 99 },
				11, 240, // original: 263
				{ 13, 1009, 1010, 1011, 1019, 1070, 1012, 1030, 1033, 1066, 1081, 1029, 1059, 1060 }
			},
			{
				WM_DECOR8,
				0,{ 10, 7, 10, 75, IC_BT_SHIELDSECOND, IC_BT_SHIELDFIRST, 89, 88, 93, 92, 87 }, // original: 9, with 74, see g_iconObject
				11, 279, // original: 305
				{ 10, 1004, 1005, 1046, 1045, TX_SHIELDFIRST, 1052, 1051, 1054, 1053, 2007 }
			},
			{
				WM_DECOR9,
				0,{ 10, 125, 126, 144, 124, 56, 70, 123, 141, 17, 76 },
				11, 318, // original: 347
				{ 10, 1036, 1035, 1084, 1073, 1041, 1043, 1072, 2044, 1013, 1014 }
			},
			{
				WM_DECOR10,
				0,{ 5, 119, 24, 71, 57, 85 },
				11, 357, // original: 389
				{ 5, 1068, 1016, 1044, 2004, 1050 }
			},
			{
				WM_DECOR11,
				0,{ 8, 11, 5, 96, 97, 98, 63, 62, 64 },
				11, 396, // original: 431
				{ 8, 1008, 1055, 1056, 1057, 1058, 1035, 1034, 1036 }
			},
			{
				WM_DECOR12,				// not in the original: buildcustom.cpp
				0,{ 1, MENU_CUSTOM }, // see g_iconCustom
				11, 435,
				{ 1, TX_CUSTOM1 }
			},
			{
				WM_BUILDUNDO,			// not in the original, like the next one
				0,{ 1, IC_BT_UNDO },
				544, 389,
				{ 1, TX_BUTTON_UNDO }
			},
			{
				WM_BUILDREDO,
				0,{ 1, IC_BT_REDO },
				586, 389,
				{ 1, TX_BUTTON_REDO }
			},
			{
				WM_PHASE_PLAYTEST,
				0,{ 1, 48 },
				544, 431,
				{ 1, 124 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 40 },
				586, 431,
				{ 1, 119 }
			},
			// not in the original, like all the next ones: see evbuild.cpp
			{
				WM_BUILDTOOLS,
				0,{ 1, IC_BT_TOOLS },
				460, 431,
				{ 1, TX_TOOLSTIP }
			},
			{
				WM_BUILDOPTIONS,
				0,{ 1, IC_BT_OPTIONS },
				502, 431,
				{ 1, TX_OPTIONSTIP }
			},
			{
				WM_BUILDHELP,
				0,{ 1, IC_BT_HELP },
				502, 389,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDCOPY,
				0,{ 1, IC_BT_COPY },
				60, 11,
				{ 1, TX_BUILDCOPY }
			},
			{
				WM_BUILDCUT,
				0,{ 1, IC_BT_CUT },
				102, 11,
				{ 1, TX_BUILDCUT }
			},
			{
				WM_BUILDMIRROR,
				0,{ 1, IC_BT_MIRROR },
				144, 11,
				{ 1, TX_BUILDMIRROR }
			},
			{
				WM_BUILDTURN,
				0,{ 1, IC_BT_TURN },
				186, 11,
				{ 1, TX_BUILDTURN }
			},
			{
				WM_BUILDERASE,
				0,{ 1, IC_BT_DELETE },
				228, 11,
				{ 1, TX_BUILDERASE }
			},
			{
				WM_BUILDKEEP,
				0,{ 1, IC_BT_WRITE },
				270, 11,
				{ 1, TX_BUILDKEEP }
			},
			{
				WM_BUILDALIGN,
				0,{ 1, IC_BT_ALIGN },
				312, 11,
				{ 1, TX_TOOLALIGN }
			},
			{
				WM_BUILDITEM1,
				0,{ 1, IC_BT_HELP },
				60, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM2,
				0,{ 1, IC_BT_HELP },
				102, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM3,
				0,{ 1, IC_BT_HELP },
				144, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM4,
				0,{ 1, IC_BT_HELP },
				186, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM5,
				0,{ 1, IC_BT_HELP },
				228, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM6,
				0,{ 1, IC_BT_HELP },
				270, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM7,
				0,{ 1, IC_BT_HELP },
				312, 11,
				{ 1, TX_BUILDHELP }
			},
			{
				WM_BUILDITEM8,
				0,{ 1, IC_BT_HELP },
				354, 11,
				{ 1, TX_BUILDHELP }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_MUSIC,
		"music.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, 40 },
				200, 130,
				{ 1, 134 }
			},
			{
				WM_BUTTON2,
				0,{ 1, 44 },
				290, 130,
				{ 1, 135 }
			},
			{
				WM_BUTTON3,
				0,{ 1, 44 },
				290, 170,
				{ 1, 136 }
			},
			{
				WM_BUTTON4,
				0,{ 1, 44 },
				290, 210,
				{ 1, 137 }
			},
			{
				WM_BUTTON5,
				0,{ 1, 44 },
				290, 250,
				{ 1, 138 }
			},
			{
				WM_BUTTON6,
				0,{ 1, 44 },
				290, 290,
				{ 1, 139 }
			},
			{
				WM_BUTTON7,
				0,{ 1, 44 },
				350, 130,
				{ 1, 140 }
			},
			{
				WM_BUTTON8,
				0,{ 1, 44 },
				350, 170,
				{ 1, 141 }
			},
			{
				WM_BUTTON9,
				0,{ 1, 44 },
				350, 210,
				{ 1, 142 }
			},
			{
				WM_BUTTON10,
				0,{ 1, 44 },
				350, 250,
				{ 1, 143 }
			},
			{
				WM_BUTTON11,
				0,{ 1, 44 },
				350, 290,
				{ 1, 171 }
			},
			{
				WM_BUTTON12, // not in the original, see TunePick
				0,{ 1, IC_BT_FILES },
				200, 290,
				{ 1, TX_TUNETIP }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 18 },
				540, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_REGION,
		"region.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON3,
				0,{ 0 },
				48, 58,
				{ 1, 217 }
			},
			{
				WM_BUTTON28,
				0,{ 0 },
				48, 98,
				{ 1, 300 }
			},
			{
				WM_BUTTON22,
				0,{ 0 },
				48, 138,
				{ 1, 236 }
			},
			{
				WM_BUTTON19,
				0,{ 0 },
				48, 178,
				{ 1, 233 }
			},
			{
				WM_BUTTON21,
				0,{ 0 },
				48, 218,
				{ 1, 235 }
			},
			{
				WM_BUTTON20,
				0,{ 0 },
				48, 258,
				{ 1, 234 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				48, 298,
				{ 1, 221 }
			},
			{
				WM_BUTTON10,
				0,{ 0 },
				48, 338,
				{ 1, 224 }
			},
			{
				WM_BUTTON1,
				0,{ 0 },
				148, 58,
				{ 1, 215 }
			},
			{
				WM_BUTTON15,
				0,{ 0 },
				148, 98,
				{ 1, 229 }
			},
			{
				WM_BUTTON14,
				0,{ 0 },
				148, 138,
				{ 1, 228 }
			},
			{
				WM_BUTTON11,
				0,{ 0 },
				148, 178,
				{ 1, 225 }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				148, 218,
				{ 1, 222 }
			},
			{
				WM_BUTTON23,
				0,{ 0 },
				148, 258,
				{ 1, 237 }
			},
			{
				WM_BUTTON13,
				0,{ 0 },
				148, 298,
				{ 1, 227 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				148, 338,
				{ 1, 220 }
			},
			{
				WM_BUTTON17,
				0,{ 0 },
				248, 58,
				{ 1, 231 }
			},
			{
				WM_BUTTON18,
				0,{ 0 },
				248, 98,
				{ 1, 232 }
			},
			{
				WM_BUTTON12,
				0,{ 0 },
				248, 138,
				{ 1, 226 }
			},
			{
				WM_BUTTON27,
				0,{ 0 },
				248, 178,
				{ 1, 299 }
			},
			{
				WM_BUTTON16,
				0,{ 0 },
				248, 218,
				{ 1, 230 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				248, 258,
				{ 1, 216 }
			},
			{
				WM_BUTTON30,
				0,{ 0 },
				248, 298,
				{ 1, 302 }
			},
			{
				WM_BUTTON29,
				0,{ 0 },
				248, 338,
				{ 1, 301 }
			},
			{
				WM_BUTTON32,
				0,{ 0 },
				348, 58,
				{ 1, 304 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				348, 98,
				{ 1, 219 }
			},
			{
				WM_BUTTON9,
				0,{ 0 },
				348, 138,
				{ 1, 223 }
			},
			{
				WM_BUTTON31,
				0,{ 0 },
				348, 178,
				{ 1, 303 }
			},
			{
				WM_BUTTON26,
				0,{ 0 },
				348, 218,
				{ 1, 298 }
			},
			{
				WM_BUTTON24,
				0,{ 0 },
				348, 258,
				{ 1, 238 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				348, 298,
				{ 1, 218 }
			},
			{
				WM_BUTTON25,
				0,{ 0 },
				348, 338,
				{ 1, 297 }
			},
			{
				WM_DIMS1,
				0,{ 1, 15 },
				521, 135,
				{ 1, 121 }
			},
			{
				WM_DIMS2,
				0,{ 1, 13 },
				521, 175,
				{ 1, 122 }
			},
			{
				WM_DIMS3,
				0,{ 1, 14 },
				521, 215,
				{ 1, 123 }
			},
			{
				WM_DIMS4,
				0,{ 1, 61 },
				521, 255,
				{ 1, 126 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 18 },
				540, 411,
				{ 1, 174 }
			},
			{
				WM_REGIONGAME, // not in the original
				0,{ 1, IC_BT_ARROWRIGHT },
				521, 325,
				{ 1, TX_REGIONFIRST }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_NAMEDESIGN,
		"name.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DONAMEDESIGN,
				0,{ 1, 18 },
				222, 326,
				{ 1, 174 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 36 },
				378, 326,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_WRITEDESIGN,
		"write.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON10,
				0,{ 1, 72 },
				420, 112,
				{ 1, 193 }
			},
			{
				WM_BUTTON11,
				0,{ 1, 73 },
				420, 252,
				{ 1, 192 }
			},
			{
				WM_PHASE_NETNAME,		// not in the original
				0,{ 1, IC_BT_NAME },
				301, 387,
				{ 1, TX_BUTTON_NETNAME }
			},
			{
				WM_PHASE_DOWRITEDESIGN,
				0,{ 1, 18 },
				222, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 36 },
				380, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_READDESIGN,
		"read.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, 51 },
				190, 110,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 1, 51 },
				190, 150,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 1, 51 },
				190, 190,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 1, 51 },
				190, 230,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 1, 51 },
				190, 270,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 1, 51 },
				190, 310,
				{ 0 }
			},
			{
				WM_BUTTON10,
				0,{ 1, 72 },
				420, 110,
				{ 1, 193 }
			},
			{
				WM_BUTTON11,
				0,{ 1, 73 },
				420, 310,
				{ 1, 192 }
			},
			{
				WM_PHASE_DOREADDESIGN,
				0,{ 1, 18 },
				222, 387,
				{ 1, 174 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 36 },
				380, 387,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_CLEARDESIGN,
		"clear.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DOCLEARDESIGN,
				0,{ 1, 18 },
				222, 326,
				{ 1, 176 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 36 },
				378, 326,
				{ 1, 177 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_PLAYMOVIE,
		"movie.blp",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_WINMOVIE, // original: 0x601
		"movie.blp",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_WINMOVIEDESIGN,
		"movie.blp",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_WINMOVIEMULTI,
		"movie.blp",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_BYE,
		"bye.blp",
		FALSE,
		FALSE,
		{
			{ 0 }
		},
	},
	{
		WM_PHASE_INSERT,
		"insert.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_GAMER,
				0,{ 1, 40 },
				16, 424,
				{ 1, 106 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_GAME, // not in the original
		"music.blp",
		FALSE,
		FALSE,
		{
			{
				WM_GAME1,
				0,{ 1, IC_BT_PLAY },
				220, 300,
				{ 1, TX_PLAYFIRST }
			},
			{
				WM_GAME2,
				0,{ 1, IC_BT_PLAY },
				380, 300,
				{ 1, TX_PLAYSECOND }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_HUB },
				300, 300,
				{ 1, TX_HUBSADDTIP }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 40 },
				540, 411,
				{ 1, TX_CHOOSEPLAYER }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_REGIONFIRST, // not in the original
		PICTURE_FIRST "region.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON3,
				0,{ 0 },
				68, 58,
				{ 1, 217 }
			},
			{
				WM_BUTTON1,
				0,{ 0 },
				68, 98,
				{ 1, 215 }
			},
			{
				WM_BUTTON15,
				0,{ 0 },
				68, 138,
				{ 1, 229 }
			},
			{
				WM_BUTTON14,
				0,{ 0 },
				68, 178,
				{ 1, 228 }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				68, 218,
				{ 1, 216 }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				68, 258,
				{ 1, TX_REGIONFIRST_4 }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				68, 298,
				{ 1, 220 }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				68, 338,
				{ 1, TX_REGIONFIRST_6 }
			},
			{
				WM_BUTTON11,
				0,{ 0 },
				188, 58,
				{ 1, TX_REGIONFIRST_10 }
			},
			{
				WM_BUTTON12,
				0,{ 0 },
				188, 98,
				{ 1, 226 }
			},
			{
				WM_BUTTON16,
				0,{ 0 },
				188, 138,
				{ 1, 230 }
			},
			{
				WM_BUTTON17,
				0,{ 0 },
				188, 178,
				{ 1, 231 }
			},
			{
				WM_BUTTON18,
				0,{ 0 },
				188, 218,
				{ 1, 232 }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				188, 258,
				{ 1, 222 }
			},
			{
				WM_BUTTON23,
				0,{ 0 },
				188, 298,
				{ 1, 237 }
			},
			{
				WM_BUTTON13,
				0,{ 0 },
				188, 338,
				{ 1, 227 }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				308, 58,
				{ 1, 218 }
			},
			{
				WM_BUTTON24,
				0,{ 0 },
				308, 98,
				{ 1, TX_REGIONFIRST_23 }
			},
			{
				WM_BUTTON19,
				0,{ 0 },
				308, 138,
				{ 1, TX_REGIONFIRST_18 }
			},
			{
				WM_BUTTON20,
				0,{ 0 },
				308, 178,
				{ 1, 234 }
			},
			{
				WM_BUTTON21,
				0,{ 0 },
				308, 218,
				{ 1, 235 }
			},
			{
				WM_BUTTON22,
				0,{ 0 },
				308, 258,
				{ 1, TX_REGIONFIRST_21 }
			},
			{
				WM_BUTTON9,
				0,{ 0 },
				308, 298,
				{ 1, 223 }
			},
			{
				WM_BUTTON10,
				0,{ 0 },
				308, 338,
				{ 1, TX_REGIONFIRST_9 }
			},
			{
				WM_DIMS1,
				0,{ 1, 15 },
				521, 135,
				{ 1, 121 }
			},
			{
				WM_DIMS2,
				0,{ 1, 13 },
				521, 175,
				{ 1, 122 }
			},
			{
				WM_DIMS3,
				0,{ 1, 14 },
				521, 215,
				{ 1, 123 }
			},
			{
				WM_DIMS4,
				0,{ 1, 61 },
				521, 255,
				{ 1, 126 }
			},
			{
				WM_PHASE_INFO,
				0,{ 1, 18 },
				540, 411,
				{ 1, 174 }
			},
			{
				WM_REGIONGAME,
				0,{ 1, IC_BT_ARROWLEFT },
				521, 325,
				{ 1, TX_REGIONSECOND }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_CHEAT, // not in the original: WM_BUTTON1 is the first word of cheat_code, and so on
		"cheat.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON7,
				0,{ 1, IC_BT_SKATEBOARD },
				44, 78,
				{ 1, TX_CHEATTIP_6 }
			},
			{
				WM_BUTTON9,
				0,{ 1, IC_BT_JEEP },
				44, 118,
				{ 1, TX_CHEATTIP_8 }
			},
			{
				WM_BUTTON8,
				0,{ 1, IC_BT_HELICOPTER },
				44, 158,
				{ 1, TX_CHEATTIP_7 }
			},
			{
				WM_BUTTON23,
				0,{ 1, IC_BT_HOVERCRAFT },
				44, 198,
				{ 1, TX_CHEATTIP_22 }
			},
			{
				WM_BUTTON17,
				0,{ 1, IC_BT_TANK },
				44, 238,
				{ 1, TX_CHEATTIP_16 }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_GOAL },
				44, 278,
				{ 1, TX_CHEATTIP_10 }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_SHIELD },
				184, 78,
				{ 1, TX_CHEATTIP_12 }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_LOLLIPOP },
				184, 118,
				{ 1, TX_CHEATTIP_13 }
			},
			{
				WM_BUTTON18,
				0,{ 1, IC_BT_CHARGER },
				184, 158,
				{ 1, TX_CHEATTIP_17 }
			},
			{
				WM_BUTTON19,
				0,{ 1, IC_BT_DRINK },
				184, 198,
				{ 1, TX_CHEATTIP_18 }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_EGG },
				184, 238,
				{ 1, TX_CHEATTIP_4 }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_DELETE },
				184, 278,
				{ 1, TX_CHEATTIP_5 }
			},
			{
				WM_BUTTON15,
				0,{ 1, IC_BT_PERSO },
				324, 78,
				{ 1, TX_CHEATTIP_14 }
			},
			{
				WM_BUTTON16,
				0,{ 1, IC_BT_GLUE },
				324, 118,
				{ 1, TX_CHEATTIP_15 }
			},
			{
				WM_BUTTON24,
				0,{ 1, IC_BT_DYNAMITE },
				324, 158,
				{ 1, TX_CHEATTIP_23 }
			},
			{
				WM_BUTTON25,
				0,{ 1, IC_BT_KEYCOLOR },
				324, 198,
				{ 1, TX_CHEATTIP_24 }
			},
			{
				WM_BUTTON10,
				0,{ 1, IC_BT_TREASURE },
				324, 238,
				{ 1, TX_CHEATTIP_9 }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_BOMB },
				324, 278,
				{ 1, TX_CHEATTIP_2 }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_BLUPI },
				484, 78,
				{ 1, TX_CHEATTIP_3 }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_SECRETCASE },
				484, 118,
				{ 1, TX_CHEATTIP_11 }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_DOOR },
				484, 158,
				{ 1, TX_CHEATTIP_1 }
			},
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_DESIGN },
				484, 198,
				{ 1, TX_CHEATTIP_0 }
			},
			{
				WM_BUTTON21,
				0,{ 1, IC_BT_SEND },
				484, 257,
				{ 1, TX_CHEATTIP_20 }
			},
			{
				WM_BUTTON26,
				0,{ 1, IC_BT_FREECAM },
				44, 78,
				{ 1, TX_CHEATTIP_25 }
			},
			{
				WM_BUTTON27,
				0,{ 1, IC_BT_FLY },
				44, 118,
				{ 1, TX_CHEATTIP_26 }
			},
			{
				WM_BUTTON28,
				0,{ 1, IC_BT_GHOST },
				44, 158,
				{ 1, TX_CHEATTIP_27 }
			},
			{
				WM_BUTTON29,
				0,{ 1, IC_BT_AIRJUMP },
				44, 198,
				{ 1, TX_CHEATTIP_28 }
			},
			{
				WM_BUTTON30,
				0,{ 1, IC_BT_MOONJUMP },
				44, 238,
				{ 1, TX_CHEATTIP_29 }
			},
			{
				WM_BUTTON31,
				0,{ 1, IC_BT_LUNGS },
				44, 278,
				{ 1, TX_CHEATTIP_30 }
			},
			{
				WM_BUTTON32,
				0,{ 1, IC_BT_REVIVE },
				484, 78,
				{ 1, TX_CHEATTIP_31 }
			},
			{
				WM_BUTTON33,
				0,{ 1, IC_BT_BRING },
				484, 118,
				{ 1, TX_CHEATTIP_32 }
			},
			{
				WM_BUTTON34,
				0,{ 1, IC_BT_BLUPITINY },
				234, 78,
				{ 1, TX_CHEATTIP_33 }
			},
			{
				WM_BUTTON35,
				0,{ 1, IC_BT_BLUPIGIANT },
				234, 118,
				{ 1, TX_CHEATTIP_34 }
			},
			{
				WM_BUTTON36,
				0,{ 1, IC_BT_SAFECOPTER },
				234, 198,
				{ 1, TX_CHEATTIP_35 }
			},
			{
				WM_CHEAT36,
				0,{ 1, IC_BT_FAST },
				44, 78,
				{ 1, TX_CHEATTIP_36 }
			},
			{
				WM_CHEAT36 + 1,
				0,{ 1, IC_BT_WATERWALK },
				44, 118,
				{ 1, TX_CHEATTIP_37 }
			},
			{
				WM_CHEAT36 + 2,
				0,{ 1, IC_BT_STEADY },
				44, 158,
				{ 1, TX_CHEATTIP_38 }
			},
			{
				WM_CHEAT36 + 3,
				0,{ 1, IC_BT_DISCO },
				234, 78,
				{ 1, TX_CHEATTIP_39 }
			},
			{
				WM_CHEAT36 + 4,
				0,{ 1, IC_BT_HEADS },
				484, 78,
				{ 1, TX_CHEATTIP_40 }
			},
			{
				WM_BUTTON37,
				0,{ 1, IC_BT_ARROWRIGHT },
				484, 411,
				{ 1, TX_CHEATMORE }
			},
			{
				WM_BUTTON38,
				0,{ 1, IC_BT_ARROWLEFT },
				440, 411,
				{ 1, TX_CHEATLESS }
			},
			{
				WM_BUTTON39,
				0,{ 1, IC_BT_FORALL },
				484, 297,
				{ 1, TX_CHEATALLOFF }
			},
			{
				WM_BUTTON39 + 1,
				0,{ 1, IC_BT_TOGETHER },
				484, 337,
				{ 1, TX_BUTTON_CHEATOFF }
			},
			{
				WM_PHASE_PLAY,
				0,{ 1, IC_BT_ACCEPT },
				541, 411,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_PORT, // not in the original
		"create.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DOPORT,
				0,{ 1, 18 },
				222, 326,
				{ 1, 174 }
			},
			{
				WM_PHASE_CANCELADDRESS,
				0,{ 1, 36 },
				378, 326,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_COOP, // not in the original
		"coop.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 0 },
				56, 98,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON2,
				0,{ 0 },
				56, 140,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON3,
				0,{ 0 },
				56, 182,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON4,
				0,{ 0 },
				56, 224,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON5,
				0,{ 0 },
				205, 98,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON6,
				0,{ 0 },
				205, 140,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON7,
				0,{ 0 },
				205, 182,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON8,
				0,{ 0 },
				205, 224,
				{ 1, TX_BUTTON_COLOR }
			},
			{
				WM_BUTTON11,			// is he ready? See BattleGetButton
				0,{ 1, IC_BT_NOTREADY },
				160, 98,
				{ 1, 208 }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_NOTREADY },
				160, 140,
				{ 1, 208 }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_NOTREADY },
				160, 182,
				{ 1, 208 }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_NOTREADY },
				160, 224,
				{ 1, 208 }
			},
			{
				WM_BUTTON31,
				0,{ 1, IC_BT_NOTREADY },
				309, 98,
				{ 1, 208 }
			},
			{
				WM_BUTTON32,
				0,{ 1, IC_BT_NOTREADY },
				309, 140,
				{ 1, 208 }
			},
			{
				WM_BUTTON33,
				0,{ 1, IC_BT_NOTREADY },
				309, 182,
				{ 1, 208 }
			},
			{
				WM_BUTTON34,
				0,{ 1, IC_BT_NOTREADY },
				309, 224,
				{ 1, 208 }
			},
			{
				WM_PREV,				// on the map, see CoopDrawLobby
				0,{ 1, IC_BT_ARROWLEFT },
				377, 194,
				{ 1, 107 }
			},
			{
				WM_NEXT,
				0,{ 1, IC_BT_ARROWRIGHT },
				541, 194,
				{ 1, 108 }
			},
			{
				WM_PHASE_COOPSET,		// all that the host can choose
				0,{ 1, IC_BT_SETUP },
				545, 257,
				{ 1, TX_BUTTON_COOPSET }
			},
			{
				WM_PHASE_PLAYERS,
				0,{ 1, IC_BT_FORALL },
				404, 337,
				{ 1, TX_BUTTON_PLAYERS }
			},
			{
				WM_BUTTON24,			// only for the others: a copy of the save of the host
				0,{ 0 },
				545, 257,
				{ 0 }
			},
			{
				WM_BUTTON39,			// a level that they build together: on its small picture, see evjoint.cpp
				0,{ 1, 49 },
				541, 75,
				{ 1, TX_BUTTON_JOINT }
			},
			{
				WM_BUTTON30,			// and the level that he has made: on the small picture, see evkeep.cpp
				0,{ 1, IC_BT_WRITE },
				542, 190,
				{ 1, TX_TAKE }
			},
			{
				WM_BUTTON21,
				0,{ 1, IC_BT_WRITE },
				507, 14,
				{ 1, TX_BUTTON_COPYCODE }
			},
			{
				WM_BUTTON20,
				0,{ 1, 94 },
				404, 388,
				{ 1, 262 }
			},
			{
				WM_PHASE_COOPREAD,		// a level that he has saved: on the small picture too, see coopsave.h
				0,{ 1, 52 },
				541, 135,
				{ 1, TX_COOPREADTIP }
			},
			{
				WM_PHASE_COOPSTART,
				0,{ 1, 48 },
				508, 389,
				{ 1, TX_BUTTON_COOPSTART }
			},
			{
				WM_PHASE_COOPENTER,
				0,{ 1, 48 },
				508, 389,
				{ 1, TX_BUTTON_COOPENTER }
			},
			{
				WM_BUTTON27,		// are the code and the addresses hidden?
				0,{ 1, IC_BT_HIDE },
				548, 14,
				{ 1, TX_BUTTON_CODESHOW }
			},
			{
				WM_PHASE_COOPLEAVE,
				0,{ 1, 36 },
				508, 330,
				{ 1, TX_BUTTON_COOPLEAVE }
			},
			{
				WM_BUTTON37,		// the host switches between co-op and battle
				0,{ 1, IC_BT_TOGETHER },
				44, 14,
				{ 1, TX_BUTTON_MODECOOP }
			},
			{
				WM_BUTTON38,
				0,{ 1, IC_BT_BATTLE },
				134, 14,
				{ 1, TX_BUTTON_MODEBATTLE }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_VIDEO, // not in the original: see RecVideoDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 94,
				{ 1, 107 }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 94,
				{ 1, 107 }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 135,
				{ 1, 107 }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 135,
				{ 1, 107 }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 176,
				{ 1, 107 }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 176,
				{ 1, 107 }
			},
			{
				WM_BUTTON7,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 217,
				{ 1, 107 }
			},
			{
				WM_BUTTON8,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 217,
				{ 1, 107 }
			},
			{
				WM_BUTTON9,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 258,
				{ 1, 107 }
			},
			{
				WM_BUTTON10,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 258,
				{ 1, 107 }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 299,
				{ 1, 107 }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 299,
				{ 1, 107 }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 340,
				{ 1, 107 }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 340,
				{ 1, 107 }
			},
			{
				WM_BUTTON15,
				0,{ 1, IC_BT_ARROWLEFT },
				513, 246,
				{ 1, 107 }
			},
			{
				WM_BUTTON16,
				0,{ 1, IC_BT_ARROWRIGHT },
				553, 246,
				{ 1, 107 }
			},
			{
				WM_BUTTON17,
				0,{ 1, IC_BT_VIDEO },
				356, VIDEODOY,
				{ 1, TX_VIDEOSTARTTIP }
			},
			{
				WM_BUTTON18,
				0,{ 1, IC_BT_CANCEL2 },
				356, VIDEODOY,
				{ 1, TX_VIDEOSTOPTIP }
			},
			{
				WM_BUTTON19,
				0,{ 1, IC_BT_FOLDER },
				VIDEOFOLDERX, VIDEODOY,
				{ 1, TX_VIDEOFOLDERTIP }
			},
			{
				WM_BUTTON20,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_COOPSET, // not in the original: see CoopSetDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON33,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 94,
				{ 1, TX_BUTTON_LIVES }
			},
			{
				WM_BUTTON23,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 94,
				{ 1, TX_BUTTON_LIVES }
			},
			{
				WM_BUTTON34,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 135,
				{ 1, TX_BUTTON_DOORS }
			},
			{
				WM_BUTTON18,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 135,
				{ 1, TX_BUTTON_DOORS }
			},
			{
				WM_BUTTON28,
				0,{ 1, IC_BT_GOAL },
				254, 176,
				{ 1, TX_BUTTON_GOALONE }
			},
			{
				WM_BUTTON16,
				0,{ 1, IC_BT_TELEPORTER },
				254, 217,
				{ 1, TX_BUTTON_WARPOFF }
			},
			{
				WM_BUTTON17,
				0,{ 1, IC_BT_KEY },
				254, 258,
				{ 1, TX_BUTTON_CHEATOFF }
			},
			{
				WM_BUTTON29,
				0,{ 1, IC_BT_WRITE },
				254, 299,
				{ 1, TX_BUTTON_KEEPOFF }
			},
			{
				WM_BUTTON19,
				0,{ 1, IC_BT_MULTI },
				254, 340,
				{ 1, TX_BUTTON_NETOFF }
			},
			{
				WM_BUTTON35,
				0,{ 1, IC_BT_ARROWLEFT },
				513, 94,
				{ 1, TX_BUTTON_LIST }
			},
			{
				WM_BUTTON36,
				0,{ 1, IC_BT_ARROWRIGHT },
				553, 94,
				{ 1, TX_BUTTON_LIST }
			},
			{
				WM_PREV,
				0,{ 1, IC_BT_ARROWLEFT },
				513, 135,
				{ 1, 107 }
			},
			{
				WM_NEXT,
				0,{ 1, IC_BT_ARROWRIGHT },
				553, 135,
				{ 1, 108 }
			},
			{
				WM_BUTTON25,
				0,{ 1, IC_BT_ARROWLEFT },
				513, 176,
				{ 1, TX_BUTTON_SAVEPREV }
			},
			{
				WM_BUTTON26,
				0,{ 1, IC_BT_ARROWRIGHT },
				553, 176,
				{ 1, TX_BUTTON_SAVENEXT }
			},
			{
				WM_PHASE_COOP,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_RECORDS, // not in the original: see RecDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_TOGETHER },
				54, 90,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_TOGETHER },
				54, 131,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_TOGETHER },
				54, 172,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_TOGETHER },
				54, 213,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_TOGETHER },
				54, 254,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_TOGETHER },
				54, 295,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON7,
				0,{ 1, IC_BT_STATS },
				54, 339,
				{ 1, TX_RECALL }
			},
			{
				WM_BUTTON10,
				0,{ 1, IC_BT_ARROWLEFT },
				214, 339,
				{ 1, TX_RECPREV }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_ARROWRIGHT },
				254, 339,
				{ 1, TX_RECNEXT }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_RECPLAY },
				356, 339,
				{ 1, TX_RECWATCH }
			},
			{
				WM_BUTTON19,
				0,{ 1, IC_BT_VIDEO },
				446, 339,
				{ 1, TX_VIDEOMAKETIP }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_DELETE },
				552, 339,
				{ 1, TX_RECDELETE }
			},
			{
				WM_BUTTON17,		// the same, if there is a level to keep
				0,{ 1, IC_BT_DELETE },
				552, 339,
				{ 1, TX_RECDELETE }
			},
			{
				WM_BUTTON18,
				0,{ 1, IC_BT_WRITE },
				499, 339,
				{ 1, TX_TAKEREC }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_DELETE },
				356, 252,
				{ 1, TX_RECDELETE }
			},
			{
				WM_BUTTON15,
				0,{ 1, IC_BT_CANCEL2 },
				356, 298,
				{ 1, TX_RECKEEPIT }
			},
			{
				WM_BUTTON16,
				0,{ 1, IC_BT_RECORD },
				434, 409,
				{ 1, TX_RECKEEP }
			},
			{
				WM_PHASE_BEST,
				0,{ 1, IC_BT_RACE },
				392, 409,
				{ 1, TX_BESTTIMES }
			},
			{
				WM_PHASE_SESSION,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_BEST, // not in the original: see BestDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_ARROWLEFT },
				54, 339,
				{ 1, TX_RECPREV }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_ARROWRIGHT },
				94, 339,
				{ 1, TX_RECNEXT }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_RACE },
				434, 409,
				{ 1, TX_RACE }
			},
			{
				WM_PHASE_RECORDS,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_LEVELS, // not in the original: see LevelsDraw
		"levels.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_ARROWLEFT },
				LEVELSPREV, LEVELSY,
				{ 1, TX_RECPREV }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_ARROWRIGHT },
				LEVELSNEXT, LEVELSY,
				{ 1, TX_RECNEXT }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_FOLDER },
				LEVELSFOLDER, LEVELSY,
				{ 1, TX_FOLDERDEFAULT }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_NAME },
				LEVELSFOLDER, LEVELSY,
				{ 1, TX_FOLDERRENAME }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_HUB },
				LEVELSHUB, LEVELSY,
				{ 1, TX_HUBNEWTIP }
			},
			{
				WM_PHASE_IMPORT,
				0,{ 1, 52 },
				LEVELSIMPORT, LEVELSY,
				{ 1, TX_IMPORTTIP }
			},
			{
				WM_PHASE_MAPS,
				0,{ 1, IC_BT_MAP },
				LEVELSMAPS, LEVELSY,
				{ 1, TX_MAPSTIP }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_DELETE },
				LEVELSDELETE, LEVELSY,
				{ 1, TX_LEVELSDELTIP }
			},
			{
				WM_BUTTON10,	// these two are on the panel, see LevelsDrawPanel
				0,{ 1, IC_BT_ACCEPT },
				275, 213,
				{ 1, 174 }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_CANCEL2 },
				325, 213,
				{ 1, TX_LEVELSNO }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 40 },
				549, 410,
				{ 1, 111 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_HUBS, // not in the original: see HubsDraw
		"levels.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_ARROWLEFT },
				LEVELSPREV, LEVELSY,
				{ 1, TX_RECPREV }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_ARROWRIGHT },
				LEVELSNEXT, LEVELSY,
				{ 1, TX_RECNEXT }
			},
			{
				WM_PHASE_GAMER,
				0,{ 1, 40 },
				549, 410,
				{ 1, TX_CHOOSEPLAYER }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_IMPORT, // not in the original: see ImportDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, 52 },
				54, IMPORTTOP,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 1, 52 },
				54, IMPORTTOP + IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 1, 52 },
				54, IMPORTTOP + 2 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 1, 52 },
				54, IMPORTTOP + 3 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 1, 52 },
				54, IMPORTTOP + 4 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 1, 52 },
				54, IMPORTTOP + 5 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON10,
				0,{ 1, IC_BT_ARROWLEFT },
				54, 339,
				{ 1, TX_RECPREV }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_ARROWRIGHT },
				94, 339,
				{ 1, TX_RECNEXT }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_ACCEPT },
				IMPORTDOX, IMPORTDOY,
				{ 1, TX_IMPORTDO }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_FILES },
				IMPORTDOX, IMPORTFILESY,
				{ 1, TX_IMPORTFILESTIP }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_OPEN },
				IMPORTDOX, IMPORTFOLDERY,
				{ 1, TX_IMPORTFOLDERTIP }
			},
			{
				WM_PHASE_LEVELS,
				0,{ 1, 40 },
				549, 410,
				{ 1, TX_LEVELSBACK }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_MAPS, // not in the original: see MapsDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 0 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 1 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 2 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 3 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 4 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_MAP },
				54, IMPORTTOP + 5 * IMPORTSTEP,
				{ 0 }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_ACCEPT },
				IMPORTDOX, IMPORTDOY,
				{ 1, TX_MAPSDO }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_CANCEL2 },
				IMPORTDOX, IMPORTDOY,
				{ 1, TX_MAPSSTOP }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_OPEN },
				IMPORTDOX, IMPORTDOY,
				{ 1, TX_MAPSOPEN }
			},
			{
				WM_BUTTON15,
				0,{ 1, 40 },
				549, 410,
				{ 1, 111 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_KEYS, // not in the original: see KeysDraw. Also WM_PHASE_KEYSp, see SearchPhase
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON1,				// the rows, see KeysDraw
				0,{ 1, IC_BT_KEYCAP },
				56, 74,
				{ 0 }
			},
			{
				WM_BUTTON2,
				0,{ 1, IC_BT_KEYCAP },
				56, 117,
				{ 0 }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_KEYCAP },
				56, 160,
				{ 0 }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_KEYCAP },
				56, 203,
				{ 0 }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_KEYCAP },
				56, 246,
				{ 0 }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_KEYCAP },
				56, 289,
				{ 0 }
			},
			{
				WM_BUTTON7,
				0,{ 1, IC_BT_KEYCAP },
				56, 332,
				{ 0 }
			},
			{
				WM_BUTTON8,
				0,{ 1, IC_BT_KEYCAP },
				352, 74,
				{ 0 }
			},
			{
				WM_BUTTON9,
				0,{ 1, IC_BT_KEYCAP },
				352, 117,
				{ 0 }
			},
			{
				WM_BUTTON10,
				0,{ 1, IC_BT_KEYCAP },
				352, 160,
				{ 0 }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_KEYCAP },
				352, 203,
				{ 0 }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_KEYCAP },
				352, 246,
				{ 0 }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_KEYCAP },
				352, 289,
				{ 0 }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_KEYCAP },
				352, 332,
				{ 0 }
			},
			{
				WM_BUTTON15,
				0,{ 1, IC_BT_KEYBOARD },
				346, 409,
				{ 1, TX_KEYSKEYBOARD }
			},
			{
				WM_BUTTON16,
				0,{ 1, IC_BT_PAD },
				386, 409,
				{ 1, TX_KEYSPAD }
			},
			{
				WM_BUTTON17,
				0,{ 1, IC_BT_UNDO },
				440, 409,
				{ 1, TX_KEYSUSUAL }
			},
			{
				WM_PHASE_SETUP,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_PLAYERS, // not in the original: see PlayersDraw
		"coopset.blp",
		FALSE,
		FALSE,
		{
			{
				WM_BUTTON2,				// the players 1 to 7: the host is number 0
				0,{ 1, IC_BT_DELETE },
				254, 94,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON3,
				0,{ 1, IC_BT_DELETE },
				254, 135,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON4,
				0,{ 1, IC_BT_DELETE },
				254, 176,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON5,
				0,{ 1, IC_BT_DELETE },
				254, 217,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON6,
				0,{ 1, IC_BT_DELETE },
				254, 258,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON7,
				0,{ 1, IC_BT_DELETE },
				254, 299,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON8,
				0,{ 1, IC_BT_DELETE },
				254, 340,
				{ 1, TX_BUTTON_REMOVE }
			},
			{
				WM_BUTTON11,
				0,{ 1, IC_BT_ACCEPT },
				356, 252,
				{ 1, TX_REMOVEYES }
			},
			{
				WM_BUTTON12,
				0,{ 1, IC_BT_DELETE },
				356, 298,
				{ 1, 175 }
			},
			{
				WM_BUTTON13,
				0,{ 1, IC_BT_JOIN },
				356, 298,
				{ 1, TX_BUTTON_LETBACK }
			},
			{
				WM_BUTTON14,
				0,{ 1, IC_BT_ACCEPT },
				549, 410,
				{ 1, 174 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_NETNAME, // not in the original
		"name.blp",
		FALSE,
		FALSE,
		{
			{
				WM_PHASE_DONETNAME,
				0,{ 1, 18 },
				222, 326,
				{ 1, 174 }
			},
			{
				WM_PHASE_SERVICE,		// only if he has a name: NetNameInit
				0,{ 1, 36 },
				378, 326,
				{ 1, 175 }
			},
			{ 0 }
		},
	},
	{
		WM_PHASE_NEWVERSION, // not in the original
		"clear.blp",
		FALSE,
		FALSE,
		{
			{
				WM_NEWVERSION,
				0,{ 1, IC_BT_UPDATE },
				222, 326,
				{ 1, TX_BUTTON_UPDATE }
			},
			{
				WM_PHASE_SERVICE,
				0,{ 1, IC_BT_ARROWRIGHT },
				378, 326,
				{ 1, TX_BUTTON_NEWVERSIONGO }
			},
			{ 0 }
		},
	},
	{ 0 }
};


// Constructeur.

CEvent::CEvent()
{
	m_joyIndex = 0;
	m_bFullScreen = TRUE;
	m_mouseType = MOUSETYPEGRA;
	m_index = -1;
	m_saveIndex = -1;	// original: 0x41ca40
	m_nbVies = 3;
	m_mission = 1;
	m_private = 1;
	m_multi = 1;
	m_phase = 0;
	m_bPrivate = FALSE;
	m_bMulti = FALSE;
	m_bBuildOfficialMissions = FALSE;
	m_bRunMovie = FALSE;
	m_bMousePress = FALSE;
	m_bHili = FALSE;
	m_oldMousePos.x = 0;
	m_oldMousePos.y = 0;
	m_mouseSprite = 0;
	m_bWaitMouse = FALSE;
	m_bHideMouse = FALSE;
	m_bShowMouse = FALSE;
	m_bDisableMouse = FALSE;
	m_bMouseRelease = FALSE;
	m_posCheat = 0;
	m_speed = SPEEDONE;
	m_bMovie = TRUE;
	m_bAllMissions = FALSE;
	m_bHiliInfoButton = TRUE;
	m_movieToStart[0] = '\0';
	m_bDemoRec = FALSE;
	m_bDemoPlay = FALSE;
	m_pDemoBuffer = NULL;
	m_demoTime = 0;
	m_demoNumber = 0;
	m_keyPress = 0;

	// original: 0x41ca40 clears 20 ints starting at m_menuIndex
	m_menuIndex = 0;
	ZeroMemory(m_menuDecor, sizeof(m_menuDecor));
	ZeroMemory(m_9840, sizeof(m_9840));
	m_menuDecor[10] = 1;
}

// Destructeur.

CEvent::~CEvent()
{
	KeepInfo(); // original: WriteInfo(m_gamer), also if this makes a new save
}

void CEvent::Create(HINSTANCE hInstance, HWND hWnd, CPixmap *pPixmap, CDecor *pDecor,
					CSound *pSound, CNetwork *pNetwork, CMovie *pMovie )
{
	m_hInstance = hInstance;
	m_hWnd    = hWnd;
	m_pPixmap = pPixmap;
	m_pDecor  = pDecor;
	m_pSound  = pSound;
	m_pMovie  = pMovie;
	m_pNetwork = pNetwork;
	m_gamer = 1;

	ReadInfo(1);
}

int CEvent::GetButtonIndex(int button)
{
	int         i=0;

	while ( table[m_index].buttons[i].message != 0 )
	{
		if ( (UINT)button == table[m_index].buttons[i].message )
		{
			return i;
		}
		i ++;
	}

	return -1;
}

int CEvent::GetState(int button)
{
	int     index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return 0;

	return m_buttons[index].GetState();
}

// Returns the mouse position

POINT CEvent::GetMousePos()
{
	POINT       pos;

	GetCursorPos(&pos);
	ScreenToClient(m_hWnd, &pos);

	return ClientToPicture(pos);
}

void CEvent::SetFullScreen(BOOL bFullScreen)
{
	m_bFullScreen = bFullScreen;
}

// Initializes the mouse type.

void CEvent::SetMouseType(int mouseType)
{
	m_mouseType = mouseType;
}

void CEvent::SetState(int button, int state)
{
	int     index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return;

	m_buttons[index].SetState(state);
}

BOOL CEvent::GetEnable(int button)
{
	int     index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return 0;

	return FALSE;
}

void CEvent::SetEnable(int button, BOOL bEnable)
{
	int      index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return;

	m_buttons[index].SetEnable(bEnable);
}

void CEvent::SetDemo(int button, BOOL bDemo)
{
	int      index;

	index = GetButtonIndex(button);
	if (index < 0) return;

	m_buttons[index].SetDemo(bDemo);
}

void CEvent::SetIconMenu(int button, int* pIcons, int nbMenu)
{
	int      index;

	index = GetButtonIndex(button);
	if (index < 0) return;

	m_buttons[index].SetIconMenu(pIcons, nbMenu);
}

BOOL CEvent::GetHide(int button)
{
	int		index;

	index = GetButtonIndex(button);
	if (index < 0)  return 0;

	return m_buttons[index].GetHide();
}

void CEvent::SetHide(int button, BOOL bHide)
{
	int index;

	index = GetButtonIndex(button);
	if (index < 0) return;

	m_buttons[index].SetHide(bHide);
}

int CEvent::GetMenu(int button)
{
	int     index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return 0;

	return m_buttons[index].GetMenu();
}

void CEvent::SetMenu(int button, int menu)
{
	int     index;

	index = GetButtonIndex(button);
	if ( index < 0 ) return;

	m_buttons[index].SetMenu(menu);
}

// Restore the game after activation in fullScreen mode.

void CEvent::RestoreGame()
{
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		DisableMouse(TRUE); // original: 0x41cef0
	}
	else
	{
		HideMouse(FALSE);
		WaitMouse(TRUE);
		WaitMouse(FALSE);  // force le changement de sprite !
	}
}

void CEvent::FlushInput()
{
	m_keyPress = 0;
	m_pDecor->KeyChange(0);
	EmoteClose(); // not in the original, like the next one
	BuildFlush();
}

POINT CEvent::GetButtonPos(int i)
{
	POINT pos = { table[m_index].buttons[i].x, table[m_index].buttons[i].y };
	int player;

	// not in the original: with a wide view, the last buttons of the editor stay in the corner
	if (m_phase == WM_PHASE_BUILD && pos.x > LXIMAGE / 2 && pos.y > LYIMAGE / 4)
	{
		pos.x += GetToolsDim().x - LXIMAGE;
		pos.y += GetToolsDim().y - LYIMAGE;
	}
	if (m_phase == WM_PHASE_GAMER && IsSavesLong() && table[m_index].buttons[i].message >= WM_BUTTON1 &&
		table[m_index].buttons[i].message < WM_BUTTON1 + SAVEFIRST) pos.x -= 10; // there is a second column
	if (m_phase == WM_PHASE_MULTI)
	{
		player = BattleGetPlayer(table[m_index].buttons[i].message);
		if (player != -1) pos = BattleGetPos(player, table[m_index].buttons[i].message >= WM_BUTTON11);
	}
	return pos;
}

// Not in the original: the size of the picture has changed.

void CEvent::AdaptView()
{
	for (int i = 0; table[m_index].buttons[i].message != 0; i++)
	{
		m_buttons[i].SetPos(GetButtonPos(i));
	}
	if (m_phase == WM_PHASE_BUILD) BuildShow(); // which buttons are below a panel?
	m_textToolTips[0] = 0;
	m_posToolTips.x = -1;
	m_oldMousePos = GetMousePos();
	BuildSetMouse(m_oldMousePos);
	MouseSprite(m_oldMousePos);
}

// Not in the original: the lava of the first game is next to the other one, but only if its pictures are there. Without
// it, the menu is this one.

#define TRAPLAVA	4		// its place in the menu
#define TRAPFIRST	12		// its number for CDecor::PlaceDecor5: the original items have the ones before

static int g_iconTrap[] = { 12, 8, 9, 107, 26, 42, 41, 131, 143, 132, 101, 120, 122 };
static int g_tipTrap[] = { 12, 1006, 1007, 1063, 1018, 1028, 1027, 1077, 1083, 1078, 1064, 1069, 1071 };

// The number of an item at this place of the menu, when an additional one with this number has the place first of it.

static int GetWith(int menu, int first, int number)
{
	if (menu < first) return menu;
	return (menu == first) ? number : menu - 1;
}

static int GetTrap(int menu, BOOL bFirst)
{
	return bFirst ? GetWith(menu, TRAPLAVA, TRAPFIRST) : menu;
}

// The same for the shield of the first game. No level of the games gets it: it is one of the new items.

#define PLACESHIELD	4

static int g_iconObject[] = { 9, 7, 10, 75, 74, 89, 88, 93, 92, 87 };
static int g_tipObject[] = { 9, 1004, 1005, 1046, 1045, 1052, 1051, 1054, 1053, 2007 };

static int GetObjectItem(int menu, BOOL bFirst)
{
	return bFirst ? GetWith(menu, PLACESHIELD, ITEM_SHIELDFIRST) : menu;
}

BOOL CEvent::HasFirstShield()
{
	return HasFirstItems() && BuildHasPaint();
}

// Not in the original: the menu with the start places also has the other colors, next to the first ones. The items keep the
// numbers that CDecor::PlaceDecor10 knows: these are the last ones. In a level for battles, they are teams. In the others,
// they are for co-op, also in those of the player: the original only has the first color there.

static int	g_iconStart[] = { 12, 11, MENU_COLOR + ICON_COLORHEAD, MENU_COLOR + ICON_COLORHEAD + 1, MENU_COLOR + ICON_COLORHEAD + 2,
	MENU_COLOR + ICON_COLORHEAD + 3, MENU_COLOR + ICON_COLORHEAD + 4, MENU_COLOR + ICON_COLORHEAD + 5, MENU_COLOR + ICON_COLORHEAD + 6,
	MENU_COLOR + ICON_COLORHEAD + 7, 63, 62, 64 };
static int	g_tipStart[] = { 12, 1008, 1055, 1056, 1057, 1058, TX_DESIGNBLUPI5, TX_DESIGNBLUPI6, TX_DESIGNBLUPI7, TX_DESIGNBLUPI8, 1035, 1034, 1036 };
static int	g_tipCoop[] = { 12, 1008, TX_DESIGNCOOP1, TX_DESIGNCOOP2, TX_DESIGNCOOP3, TX_DESIGNCOOP4, TX_DESIGNCOOP5, TX_DESIGNCOOP6, TX_DESIGNCOOP7, TX_DESIGNCOOP8, 1035, 1034, 1036 };
static int	g_nbMenuStart = 0;

int CEvent::GetMenuBlupi()
{
	int menu = GetMenu(WM_DECOR11);

	if (menu <= MAXTEAM) return menu;
	return (menu <= NBTEAM) ? menu - MAXTEAM - 1 + DESIGN_BLUPI5 : menu - (NBTEAM - MAXTEAM);
}

void CEvent::SetMenuBlupi(int index)
{
	if (index >= DESIGN_BLUPI5) index += MAXTEAM + 1 - DESIGN_BLUPI5;
	else if (index > MAXTEAM) index += NBTEAM - MAXTEAM;
	if (index >= g_nbMenuStart) index = 1; // the last level had more items
	SetMenu(WM_DECOR11, index);
}

// Not in the original: the number of the current item for CDecor::PlaceDecor1..., and the other way round, its place in the
// menu (-1 if this menu doesn't have it now). The menus with new items have other places than the original.

int CEvent::BuildGetItem()
{
	int menu = GetMenu(WM_DECOR1 + m_menuIndex);

	if (m_menuIndex == 5) return GetTrap(menu, HasFirstItems());
	if (m_menuIndex == 7) return GetObjectItem(menu, HasFirstShield());
	if (m_menuIndex == 10) return GetMenuBlupi();
	return menu;
}

int CEvent::BuildFindMenu(int menu, int index)
{
	CButton* pButton = BuildGetButton(WM_DECOR1 + menu);
	int place = index;

	if (pButton == NULL || index < 0) return -1;
	if (menu == MENUCUSTOM && index >= CUSTOM_ICE && !BuildHasPaint()) return -1;
	if (menu == MENUCUSTOM && index >= CUSTOM_CHEST && !BuildHasNewest()) return -1;
	if (menu == MENUCUSTOM && index >= CUSTOM_GRAVITY && !BuildHasLatest()) return -1;
	if (menu == MENUCUSTOM && index >= CUSTOM_SPRING && !BuildHasTurned()) return -1;
	if (menu == MENUCUSTOM && index == CUSTOM_SLIME && BuildHasPaint()) return -1; // the box for the colors does it, see buildpaint.cpp
	if (menu == 7 && index == ITEM_SHIELDFIRST) place = HasFirstShield() ? PLACESHIELD : -1;
	else if (menu == 7 && HasFirstShield() && index >= PLACESHIELD) place = index + 1;
	if (menu == 5 && index == TRAPFIRST) place = HasFirstItems() ? TRAPLAVA : -1;
	else if (menu == 5 && HasFirstItems() && index >= TRAPLAVA) place = index + 1;
	if (menu == 10 && index >= DESIGN_BLUPI5) place = index + MAXTEAM + 1 - DESIGN_BLUPI5;
	else if (menu == 10 && index > MAXTEAM) place = index + NBTEAM - MAXTEAM;
	return (place >= 0 && place < pButton->GetNbMenu()) ? place : -1;
}

BOOL CEvent::CreateButtons()
{
	int		message;
	int*	iconMenu;
	int*	toolTips;
	int		nbMenu;
	POINT	pos;
	BOOL	bMinimizeRedraw = FALSE, bBattle;

	
	for (int i = 0; table[m_index].buttons[i].message != 0; i++)
	{
		pos = GetButtonPos(i);
		message = table[m_index].buttons[i].message;

		m_buttons[i].Create(m_hWnd, m_pPixmap, m_pSound, pos,
			table[m_index].buttons[i].type,
			bMinimizeRedraw, message);

		iconMenu = table[m_index].buttons[i].iconMenu;
		toolTips = table[m_index].buttons[i].toolTips;
		if (m_phase == WM_PHASE_BUILD && message == WM_DECOR11) // not in the original
		{
			bBattle = m_bBuildOfficialMissions ? IsBattleWorld(GetWorld()) : m_pDecor->IsBattleLevel();
			m_pDecor->SetBuildBattle(bBattle);
			iconMenu = g_iconStart;
			toolTips = bBattle ? g_tipStart : g_tipCoop;
		}
		if (m_phase == WM_PHASE_BUILD && message == WM_DECOR6 && !HasFirstItems()) // not in the original
		{
			iconMenu = g_iconTrap;
			toolTips = g_tipTrap;
		}
		if (m_phase == WM_PHASE_BUILD && message == WM_DECOR8 && !HasFirstShield())
		{
			iconMenu = g_iconObject;
			toolTips = g_tipObject;
		}
		nbMenu = iconMenu[0];
		if (!m_bBuildOfficialMissions && m_phase == WM_PHASE_BUILD && message == WM_DECOR11)
		{
			nbMenu -= 3;  // original: 0x41d246 (sub ecx, 6 on the menu count), without the last three colors
		}
		if (m_phase == WM_PHASE_BUILD && message == WM_DECOR5 && !HasFirstItems())
		{
			nbMenu--;  // not in the original: the Dream blocks need the pictures of the first game
		}

		if (message == WM_DECOR11) g_nbMenuStart = nbMenu;

		if (message == WM_DECOR12)
		{
			int icon[NBCUSTOMITEM], tip[NBCUSTOMITEM];
			for (int j = 0; j < NBCUSTOMITEM; j++) icon[j] = MENU_CUSTOM + j, tip[j] = CustomGetText(j);
			m_buttons[i].SetIconMenu(icon, NBCUSTOMITEM);
			m_buttons[i].SetToolTips(tip, NBCUSTOMITEM);
			m_buttons[i].SetHide(!BuildHasCustom());
			continue;
		}

		m_buttons[i].SetIconMenu(&iconMenu[1], nbMenu); // original: always from the table
		m_buttons[i].SetToolTips(&toolTips[1], toolTips[0]);
	}
	if (m_phase == WM_PHASE_BUILD) ItemsShow(); // not in the original
	return TRUE;
}

// Not in the original: the title pictures of WM_PHASE_GAME.

#define DXGAME	144
#define DYGAME	108
#define XGAME1	168
#define XGAME2	328
#define YGAME	122

static int CountDoors(const BYTE* doors)
{
	int nb = 0;

	for (int i = 0; i < 200; i++)
	{
		if (doors[i] == 0) nb++;
	}
	return nb;
}

// How many doors the player has opened in one of the games, or nothing. For the page of the games.

void CEvent::GetDoorsText(BOOL bFirst, char* pText)
{
	char	res[100], str[100];
	BYTE	doors[200];
	int		nb;

	pText[0] = 0;
	m_pDecor->GetDoors(doors);	// the second game is chosen until a button is pressed
	nb = CountDoors(bFirst ? g_otherGame.doors : doors);
	if (nb == 0) return;
	LoadString(nb == 1 ? TX_NUMDOOROPEN : TX_NUMDOORSOPEN, res, 100);
	sprintf(str, res, nb);
	strcpy(pText, str + strspn(str, " "));
}

// Draws one of the two games to choose from: its title picture, its name and how many doors the
// player has opened.

void CEvent::DrawGame(int channel, const char* pFilename, int x, int text, const BYTE* doors)
{
	char res[100], str[100];
	int nb = CountDoors(doors);

	m_pPixmap->Fill(RECT( x - 2, YGAME - 2, x + DXGAME + 2, YGAME + DYGAME + 2 ), RGB(0, 0, 0));
	m_pPixmap->DrawIcon(-1, channel, 0, POINT( x, YGAME ), 1);

	x += DXGAME / 2;
	LoadString(text, res, 100);
	DrawTextLeft(m_pPixmap, POINT( x - GetTextWidth(res) / 2, YGAME + DYGAME + 14 ), res, FONTWHITE);
	if (nb > 0)
	{
		LoadString(nb == 1 ? TX_NUMDOOROPEN : TX_NUMDOORSOPEN, res, 100);
		sprintf(str, res, nb);
		strcpy(res, str + strspn(str, " "));
		DrawTextLeft(m_pPixmap, POINT( x - GetTextWidth(res) / 2, YGAME + DYGAME + 36 ), res, FONTWHITE);
	}
}

BOOL CEvent::LoadImageFromDisc()
{
	char res[100];

	strcpy(res, table[m_index].backName);
	if (res[0] && table[m_index].bCDrom)
		AddCDPath(res);
	return m_pPixmap->CacheAll(FALSE, m_hWnd, TRUE, TRUE, TRUE, 1, res, m_pDecor->GetRegion());
}

// Not in the original: the cross of a controller does the same as its stick. It is an angle, or something else if nothing is
// pressed. A joystick without a cross can also have 0 there, so this asks what it has.

static UINT		g_crossJoy = (UINT)-1;	// the one that was asked
static BOOL		g_bCross;

UINT CEvent::GetPadCross(DWORD angle)
{
	JOYCAPS		caps;
	UINT		key = 0;

	if (g_crossJoy != (UINT)m_joyID)
	{
		ZeroMemory(&caps, sizeof(caps));
		g_bCross = joyGetDevCaps(m_joyID, &caps, sizeof(caps)) == JOYERR_NOERROR && (caps.wCaps & JOYCAPS_HASPOV);
		g_crossJoy = m_joyID;
	}
	if (!g_bCross || angle >= 36000) return 0;
	if (angle >= 29250 || angle <= 6750) key |= KEY_UP;
	if (angle >= 2250 && angle <= 15750) key |= KEY_RIGHT;
	if (angle >= 11250 && angle <= 24750) key |= KEY_DOWN;
	if (angle >= 20250 && angle <= 33750) key |= KEY_LEFT;
	return key;
}

void CEvent::ReadInput()
{
	BOOL bAllowDiagonalDown;
	int  i;
	UINT newKeyPress;
	BOOL bSkateboard;
	BOOL bHelicopter;
	BOOL bCar;
	BOOL bWater;
	JOYINFOEX joyInfo;
	UINT joyID;

	PadKeys(); // not in the original

	// not in the original: a level with others also goes on while the player is in a menu or in another window
	if (m_joyIndex == NULL || m_bDemoPlay || RecIsShown() || (CoopIsPlaying() && m_phase != WM_PHASE_PLAY) || ((CoopIsPlaying() || m_phase == WM_PHASE_BUILD) && GetForegroundWindow() != m_hWnd))
	{
		m_pDecor->SetJoystickEnable(FALSE);
	}
	else
	{
		m_pDecor->GetBlupiInfo(&bHelicopter, &bCar, &bSkateboard, &bWater);
		bAllowDiagonalDown = TRUE;

		if (bHelicopter || bCar || bSkateboard)
		{
			bAllowDiagonalDown = FALSE;
		}
		joyID = m_joyID;
		ZeroMemory(&joyInfo, sizeof(JOYINFOEX));
		joyInfo.dwSize = 52;
		joyInfo.dwFlags = JOY_RETURNALL;

		if (joyGetPosEx(joyID, &joyInfo) == JOYERR_NOERROR)
		{
			m_keyPress = 0;

			if (joyInfo.dwXpos < 16384)
			{
				m_keyPress = KEY_LEFT;
			}
			if (joyInfo.dwXpos > 49152)
			{
				m_keyPress |= KEY_RIGHT;
			}
#if ALLOW_JOYSTICK_DIAGONALS
			// the original code prevents holding diagonals.
			// this is not necessarily a bug but it sucks so we're fixing it.
			if (joyInfo.dwYpos < 16384)
			{
				m_keyPress |= KEY_UP;
			}
			if (joyInfo.dwYpos > 49152)
			{
				m_keyPress |= KEY_DOWN;
			}
#else
			if (m_keyPress == KEY_NONE && joy.dwYpos < 16384)
			{
				m_keyPress = KEY_UP;
			}
			if ((m_keyPress == KEY_NONE || bAllowDiagonalDown) && joy.dwYpos > 49152)
			{
				m_keyPress |= KEY_DOWN;
			}
#endif
			m_keyPress |= GetPadCross(joyInfo.dwPOV); // not in the original
			// original: always the first four buttons, see keys.h
			if (PadIsDown(joyInfo.dwButtons, KEYS_JUMP))
			{
				m_keyPress = m_keyPress & ~(KEY_DOWN | KEY_UP) | KEY_JUMP;
			}
			if (PadIsDown(joyInfo.dwButtons, KEYS_HIGH))
			{
				if (bSkateboard)
				{
					newKeyPress = m_keyPress & ~(KEY_DOWN | KEY_UP) | KEY_JUMP;
					
				}
				else
				{
					newKeyPress = m_keyPress & ~KEY_DOWN | KEY_UP | KEY_JUMP;
				}
				m_keyPress = newKeyPress;
			}
			if (PadIsDown(joyInfo.dwButtons, KEYS_SMALL))
			{
				if (bHelicopter)
				{
					newKeyPress = m_keyPress | KEY_DOWN;
				}
				else
				{
					if (bSkateboard)
					{
						newKeyPress = m_keyPress & ~(KEY_DOWN | KEY_UP) | KEY_JUMP;
					}
					else
					{
						newKeyPress = m_keyPress | KEY_DOWN | KEY_JUMP;
					}
				}
				m_keyPress = newKeyPress;
				m_keyPress = newKeyPress & ~KEY_UP; // lol
			}
			if (PadIsDown(joyInfo.dwButtons, KEYS_FIRE))
			{
				m_keyPress = m_keyPress & ~(KEY_DOWN | KEY_UP) | KEY_FIRE;
			}
			m_keyPress = m_pDecor->NpcStick(EmoteStick(m_keyPress)); // not in the original
			m_pDecor->KeyChange(m_keyPress);
			m_pDecor->SetJoystickEnable(TRUE);
		}
	}
}

void CEvent::ChangePause(BOOL bPause)
{
	m_pDecor->ChangePause(bPause);
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		if (bPause)
			m_pSound->SuspendMusic();
		else
			m_pSound->RestartMusic();
	}
}

void CEvent::ChatPush(char *str)
{
	int i;

	// original: 0x423730
	for (i = 0; i < MAXCHAT; i++)
	{
		if (m_chatZone[i][0] == '\0') break;
	}
	if (i >= MAXCHAT)
	{
		ChatPop();
		i = MAXCHAT - 1;
	}
	strcpy(m_chatZone[i], str);
	m_pSound->PlayImage(SOUND_BLUP, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1); // original: SOUND_TRESOR, which now tells that somebody has a chest
}

void CEvent::ChatFlush()
{
	for (int i = 0; i < MAXCHAT; i++)
	{
		m_chatZone[i][0] = '\0';
	}
}

void CEvent::ChatPop()
{
	int i;

	// original: 0x4236e0
	for (i = 0; i < MAXCHAT - 1; i++)
	{
		strcpy(m_chatZone[i], m_chatZone[i + 1]);
	}
	m_chatZone[MAXCHAT - 1][0] = '\0';
}

void CEvent::OutputNetDebug(const char* str)
{
	FILE* file;

	if (m_pDecor->GetNetDebug())
	{
		file = fopen("debug.txt", "ab");
		if (file)
		{
			fwrite(str, 1, strlen(str), file);
			fclose(file);
		}
	}
}

void AddCheatCode(char *pDst, char *pSrc)
{
	int     i, j;

	if ( pDst[0] != 0 ) strcat(pDst, " / ");

	i = 0;
	j = strlen(pDst);
	while ( pSrc[i] != 0 )
	{
		pDst[j++] = tolower(pSrc[i++]);
	}
	pDst[j] = 0;
}

// Dessine une texte multi-lignes centré.

void CEvent::DrawTextCenter(int res, int x, int y, int font)
{
	char    text[100];
	POINT   pos;

	LoadString(res, text, 100);
	pos.x = x;
	pos.y = y;
	::DrawTextCenter(m_pPixmap, pos, text, font);
}

// Dessine tous les boutons de la phase en cours.

// Not in the original: there is more to choose now, so the page is laid out differently. What is heard is at the top left,
// the device below it, and the picture at the right.

void CEvent::DrawSetup()
{
	char		text[100];
	POINT		pos;
	int			i;
	static const struct { int text, x, y; } title[] =
	{
		{ TX_SOUNDVOL,	70,  80 },
		{ TX_MUSICVOL,	190, 80 },
		{ TX_INPUT,		70,  175 },
		{ TX_COLORDEP,	70,  300 },
		{ TX_DISPLAY,	332, 80 },
		{ TX_BLUPICOLOR, 332, 270 }
	};
	static const struct { int text, key, button, nb; } option[] = // nb: buttons before the text
	{
		{ TX_ZOOM,			TX_KEY_ZOOM,			WM_BUTTON15, 2 },
		{ TX_ORIGINALVIEW,	TX_KEY_ORIGINALVIEW,	WM_BUTTON17, 1 },
		{ TX_FULLSCREEN,	TX_KEY_FULLSCREEN,		WM_BUTTON21, 1 },
		{ TX_FIXEDRATIO,	0,						WM_BUTTON18, 1 },
		{ TX_FRAMERATE,		TX_RATESCREEN,			WM_BUTTON26, 2 },
		{ TX_INTEGERSCALE,	0,						WM_BUTTON19, 1 }
	};

	for (i = 0; i < sizeof(title) / sizeof(title[0]); i++)
	{
		LoadString(title[i].text, text, 100);
		DrawTextLeft(m_pPixmap, POINT(title[i].x, title[i].y), text, FONTWHITE);
	}
	sprintf(text, "%d", m_pSound->GetAudioVolume());
	DrawTextLeft(m_pPixmap, POINT( 155, 122 ), text, FONTWHITE);
	sprintf(text, "%d", m_pSound->GetMidiVolume());
	DrawTextLeft(m_pPixmap, POINT( 275, 122 ), text, FONTWHITE);

	LoadString(TX_BUTTON_SETUP7, text, 100);
	DrawTextLeft(m_pPixmap, POINT( 118, 203 ), text, FONTWHITE);
	LoadString(TX_KEYS, text, 100);
	DrawTextLeft(m_pPixmap, POINT( 256 - GetTextWidth(text), 203 ), text, FONTWHITE);
	for (i = 0; i < m_nbJoy; i++)
	{
		// with more than one, there is only place for their numbers: Windows has the same name for all of them
		if (m_nbJoy == 1) strcpy(text, m_joyNames[0]);
		else sprintf(text, "%d", i + 1);
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON8 + i));
		if (m_nbJoy == 1) FitText(text, 180);
		else pos.x += 16 - GetTextWidth(text) / 2 - 44;
		DrawTextLeft(m_pPixmap, POINT(pos.x + 48, pos.y + 12), text, FONTWHITE);
	}

	for (i = 0; i < MAXCOLOR; i++) // as in the lobby: the buttons of the game have a thinner Blupi for some of them
	{
		m_pPixmap->DrawIcon(-1, CHCOLOR, ICON_COLORHEAD + i, GetButtonPos(GetButtonIndex(GetColorButton(i))));
	}

	for (i = 0; i < sizeof(option) / sizeof(option[0]); i++)
	{
		pos = GetButtonPos(GetButtonIndex(option[i].button));
		pos.x += option[i].nb * DIMBUTTONX + 6;
		pos.y += (option[i].key != 0) ? 4 : 12;
		LoadString(option[i].text, text, 100);
		if (option[i].button == WM_BUTTON15) sprintf(text + strlen(text), " %d", GetZoomNumber());
		DrawTextLeft(m_pPixmap, pos, text, FONTWHITE);
		if (option[i].key == 0) continue;
		LoadString(option[i].key, text, 100);
		if (option[i].button == WM_BUTTON26 && GetFrameRate() != RATE_SCREEN) sprintf(text, "%d", GetFrameRate());
		DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 16), text, FONTGOLD);
	}
}

BOOL CEvent::DrawButtons()
{
	int         i;
	int         levels[2];
	int         types[2];
	int         world, time, lg, volume;
	char        res[100];
	char        text[300]; // original: 100, the cheats and their numbers can be longer
	POINT       pos;
	RECT        rect;
	BOOL		bEnable;

//?
#if 0
	pos.x = 1;
	pos.y = 1;
	rect.left   = pos.x;
	rect.right  = pos.x+50;
	rect.top    = pos.y;
	rect.bottom = pos.y+DIMLITTLEY;
	m_pPixmap->DrawPart(-1, CHBACK, pos, rect, 1);  // dessine le fond
	time = m_pDecor->GetTotalTime();
	sprintf(text, "time=%d", time);
	DrawText(m_pPixmap, pos, text, FONTLITTLE);
#endif
//?

	// original: 0x41d7dc tests INSERT and BYE; the two intro phases only exist in this project (_INTRO)
	if (m_phase != WM_PHASE_INSERT &&
		m_phase != WM_PHASE_INTRO1 &&
		m_phase != WM_PHASE_INTRO2 &&
		m_phase != WM_PHASE_BYE)
	{
		text[0] = 0;
		if (m_bBuildOfficialMissions)
		{
			AddCheatCode(text, cheat_code[0]);
		}
		if (HasAllMissions()) // original: m_bAllMissions
		{
			AddCheatCode(text, cheat_code[1]);
		}
		if (m_pDecor->GetSuperBlupi())
		{
			AddCheatCode(text, cheat_code[3]);
		}
		if (m_pDecor->GetDrawSecret())
		{
			AddCheatCode(text, cheat_code[11]);
		}
		for (i = CHEAT_FREECAM; i < NBCHEAT; i++) // not in the original
		{
			if (CheatIsOn(i)) AddCheatCode(text, cheat_code[i]);
		}
		if (m_pDecor->GetNetDebug()) // original: CDecor::OutputNetDebug adds what the battles have sent
		{
			if (!CoopGetTraffic(0, res)) strcpy(res, "snd=0 rcv=0");
			if (text[0] != 0) strcat(text, " / ");
			strcat(text, res);
		}

		if (m_phase != WM_PHASE_PLAY &&
			m_phase != WM_PHASE_PLAYTEST &&
			m_phase != WM_PHASE_BUILD)
		{
			m_pPixmap->DrawPart(-1, CHBACK, POINT(2, 2), RECT(2, 2, 302, 14), 1, FALSE); // dessine le fond
		}
		m_pPixmap->HudBegin();
		DrawTextLeft(m_pPixmap, HudPos(2, 2), text, FONTLITTLE);
		for (i = 1; m_phase == WM_PHASE_PLAY && CoopGetTraffic(i, text); i++) // not in the original
		{
			DrawTextLeft(m_pPixmap, HudPos(2, 2 + i * DIMLITTLEY), text, FONTLITTLE);
		}
		m_pPixmap->HudEnd();
	}

	if (m_phase == WM_PHASE_INIT)
	{
		pos.x = 414;
#if _VALUE || _DEMO
		pos.y = 437;
#else
		pos.y = 446;
#endif
#if _EGAMES
		DrawText(m_pPixmap, pos, (char*)"Version 1.0", FONTLITTLE);
#else
		DrawText(m_pPixmap, pos, (char*)"co-op v" VERSION, FONTLITTLE); // original: "Version 2.2"
#endif
#if _DEMO
		pos.x = 414;
		pos.y = 450;
		DrawText(m_pPixmap, pos, (char*)"D E M O", FONTGOLD);
#endif
#if _VALUE
		pos.x = 414;
		pos.y = 450;
		DrawText(m_pPixmap, pos), (char*)"VALUEWARE", FONTGOLD);
#endif

#undef INIT_VERSION_Y

		// not in the original: is there a newer version?
		SetHide(WM_NEWEST, NewVersionGet() != NULL);
		SetHide(WM_NEWVERSION, NewVersionGet() == NULL);
		NoticeDrawUpdate(m_pPixmap, NewVersionGet(), POINT( 539, 407 ));
	}

	if (m_phase == WM_PHASE_GAMER)
	{
#if _EGAMES && !(_DEMO || _VALUE)
		pos.x = 510;
		pos.y = 465;
		DrawText(m_pPixmap, pos, (char*)"by www.epsitec.com", FONTLITTLE);
#endif
		LoadString(TX_CHOOSEGAMER, res, 100);
		DrawTextLeft(m_pPixmap, POINT( LXIMAGE / 2 - GetTextWidth(res) / 2, 26 ), res, FONTGOLD);
	}

	if (m_phase == WM_PHASE_NETNAME) NetNameDraw(); // not in the original
	if (m_phase == WM_PHASE_NAMEGAMER)
	{
		// original: 0x41db16 (x = 320 - width / 2)
		LoadString(TX_CHOOSEGAMER, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 102;
		DrawTextLeft(m_pPixmap, pos, res, 1);
		LoadString(TX_WRITENAME, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 190;
		DrawTextLeft(m_pPixmap, pos, res, 0);

		PutTextInputBox(POINT( LXIMAGE / 2, 232 ));
	}

	if (m_phase == WM_PHASE_NEWVERSION && NewVersionGet() != NULL) // not in the original
	{
		DrawTextCenter(TX_NEWVERSION, LXIMAGE / 2, 102, FONTGOLD);
		LoadString(TX_NEWVERSION1, res, 100);
		sprintf(text, res, NewVersionGet());
		::DrawTextCenter(m_pPixmap, POINT( LXIMAGE / 2, 166 ), text, FONTWHITE);
		LoadString(TX_NEWVERSION2, res, 100);
		sprintf(text, res, VERSION);
		::DrawTextCenter(m_pPixmap, POINT( LXIMAGE / 2, 188 ), text, FONTWHITE);
		DrawTextCenter(TX_NEWVERSION3, LXIMAGE / 2, 226, FONTWHITE);
		DrawTextCenter(TX_NEWVERSIONGET, 242, 288, FONTWHITE);
		DrawTextCenter(TX_NEWVERSIONGO, 398, 288, FONTWHITE);
	}

	if (m_phase == WM_PHASE_NAMEDESIGN)
	{
		// original: 0x41dbd5 (x = 320 - width / 2)
		LoadString(TX_DESIGNMISSION, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 103;
		DrawTextLeft(m_pPixmap, pos, res, 1);
		LoadString(TX_NAMEOFMISSION, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 190;
		DrawTextLeft(m_pPixmap, pos, res, 0);

		PutTextInputBox(POINT( LXIMAGE / 2, 232 ));
	}

	if (m_phase == WM_PHASE_CLEARGAMER)
	{
		LoadString(TX_CHOOSEGAMER, res, 100);
		// original: 0x41dc94 (x = 320 - width / 2)
		lg = GetTextWidth((char*)res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 102;
		DrawTextLeft(m_pPixmap, pos, (char*)res, 1);
		LoadString(TX_DISCARDGAME, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 210;
		DrawTextLeft(m_pPixmap, pos, res, 0);
		strcpy(text, m_name);
		strcat(text, " ?");
		lg = GetTextWidth(text, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 230;
		DrawTextLeft(m_pPixmap, pos, text, 0);
	}

	if (m_phase == WM_PHASE_CLEARDESIGN)
	{
		LoadString(TX_DESIGNMISSION, res, 100);
		// original: 0x41ddce (x = 320 - width / 2)
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 104;
		DrawTextLeft(m_pPixmap, pos, res, 1);
		LoadString(TX_DELETEMISSION, res, 100);
		sprintf(text, res, GetWorld());
		lg = GetTextWidth(text, 0);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 210;
		DrawTextLeft(m_pPixmap, pos, text, 0);
		// original: 0x41de8a (third line is the mission title, or TX_NONAME when empty, plus " ?")
		strcpy(res, m_pDecor->GetMissionTitle());

		if (res[0] == '\0')
		{
			LoadString(TX_NONAME, res, 100);
		}
		strcat(res, " ?");
		lg = GetTextWidth(res, 0);
		pos.y = 230;
		pos.x = LXIMAGE / 2 - lg / 2;
		DrawTextLeft(m_pPixmap, pos, res, 0);
	}

	if (m_phase == WM_PHASE_SETUP ||
		m_phase == WM_PHASE_SETUPp)
	{
		volume = m_pSound->GetAudioVolume();
		bEnable = TRUE;
		if (volume == 0 ||
			!m_pSound->GetEnable()) bEnable = FALSE;
		SetEnable(WM_BUTTON1, bEnable);

		bEnable = TRUE;
		if (volume >= 20 ||
			!m_pSound->GetEnable()) bEnable = FALSE;
		SetEnable(WM_BUTTON2, bEnable);

		volume = m_pSound->GetMidiVolume();
		bEnable = TRUE;
		if (volume == 0 ||
			!m_pSound->GetEnable()) bEnable = FALSE;
		SetEnable(WM_BUTTON3, bEnable);

		bEnable = TRUE;
		if (volume >= 20 ||
			!m_pSound->GetEnable()) bEnable = FALSE;
		SetEnable(WM_BUTTON4, bEnable);

		if (!m_pPixmap->GetBenchmarkSuccess())
		{
			SetEnable(WM_BUTTON6, FALSE);
			SetEnable(WM_BUTTON14, FALSE);
		}

		SetState(WM_BUTTON5, !m_pPixmap->GetTrueColorBack());
		SetState(WM_BUTTON6, m_pPixmap->GetTrueColorBack());
		SetState(WM_BUTTON13, !m_pPixmap->GetTrueColorDecor());
		SetState(WM_BUTTON14, m_pPixmap->GetTrueColorDecor());

		for (i = 0; i < 6; ++i) {
			SetState(WM_BUTTON7 + i, m_joyIndex == i);
		}

		SetEnable(WM_BUTTON15, !GetOriginalView() && CanStepZoom(-1));
		SetEnable(WM_BUTTON16, !GetOriginalView() && CanStepZoom(1));
		SetState(WM_BUTTON17, GetOriginalView());
		SetEnable(WM_BUTTON18, !GetOriginalView());
		SetState(WM_BUTTON18, GetFixedRatio());
		SetState(WM_BUTTON19, GetIntegerScale());
		SetState(WM_BUTTON21, m_bFullScreen);
		for (i = 0; i < MAXCOLOR; ++i) {
			SetState(GetColorButton(i), GetBlupiColor() == i);
		}
	}

	if (m_phase == WM_PHASE_CHEAT) UpdateCheats(); // not in the original
	if (m_phase == WM_PHASE_BUILD) BuildShow(); // not in the original

	m_pPixmap->ToolsBegin(); // not in the original, like the next one
	for (i = 0; table[m_index].buttons[i].message != 0; i++)
	{
		m_buttons[i].Draw();
	}
	m_pPixmap->ToolsEnd();
	
	m_pPixmap->HudBegin(); // not in the original (and HudPos), it changes nothing with the original view
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		if (m_pDecor->GetPause())
		{
			if (m_pDecor->GetTime() % 20 < 15)
			{
				POINT center = HudPos(LXIMAGE / 2, LYIMAGE / 2);
				DrawTextCenter(TX_PAUSE, center.x, center.y, 0);
			}
		}
		else
		{
			if (m_bDemoRec)
			{
				LoadString(TX_DEMOREC, res, 100);
				DrawTextLeft(m_pPixmap, HudPos(10, 10), res, FONTGOLD);
			}
			if (m_bDemoPlay)
			{
				LoadString(TX_DEMOPLAY, res, 100);
				DrawTextLeft(m_pPixmap, HudPos(10, 10), res, FONTGOLD);
			}
		}
		
		if (GetSpeed() > SPEEDONE && !RecIsShown()) // original: m_speed > 1
		{
			sprintf(res, (GetSpeed() % SPEEDONE == 0) ? "x%d" : "x%d.5", GetSpeed() / SPEEDONE);
			DrawTextLeft(m_pPixmap, HudPos(LivesAreCounted() ? 10 : 64, LivesGetTop() - DIMTEXTY + 1), res, FONTWHITE); // original: 64, LYIMAGE
		}
	}
	if (m_phase == WM_PHASE_BUILD && JointIsHere()) JointDraw();
	if (TalkIsPossible()) TalkDraw();
	if (m_phase == WM_PHASE_PLAY && RecIsShown()) RecBarDraw();
	if (m_phase == WM_PHASE_PLAY && !CoopIsOn() && !m_bMulti && !RecIsShown() && !IsDemo()) RaceDraw(m_pPixmap);
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST || m_phase == WM_PHASE_BUILD)
	{
		if (GetViewText(text))
		{
			::DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, (m_phase == WM_PHASE_BUILD) ? 60 : 30), text, FONTWHITE); // in the editor, there are buttons above it
		}
	}
	m_pPixmap->HudEnd();
	if (m_phase == WM_PHASE_STOP)
	{
		LoadString((CoopIsPlaying() && !CoopIsHost()) ? TX_COOPMENU : TX_GAMEPAUSE, res, 100); // original: TX_GAMEPAUSE
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - 1 - lg / 2; // original: 0x41e27e (319 - width / 2)
		pos.y = 103;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		RaceMenuDraw(); // not in the original, like the next one
		TakeMenuDraw();
	}
	if (m_phase == WM_PHASE_HELP)
	{
		LoadString(TX_HELP, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2; // original: 0x41e2dc
		pos.y = 65;
		DrawTextLeft(m_pPixmap, pos, res, 1);
		int y = 140;
		for (int j = 601; j < 625; j += 3)
		{
			int id;
			if (m_joyIndex == 0)
			{
				id = j - 1;
			}
			else
			{
				id = j;
			}
			LoadString(id, res, 100);
			KeysHelp((j - 601) / 3, res); // not in the original
			pos.x = 110;
			pos.y = y;
			DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
			LoadString(j + 1, res, 100);
			pos.x = 230;
			pos.y = y;
			DrawTextLeft(m_pPixmap, pos, res, FONTWHITE);
			y += 20;
		}
	}
	if (m_phase == WM_PHASE_MUSIC)
	{
		LoadString(TX_MUSIC, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2; // original: 0x41e3bd
		pos.y = 84;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		TuneDraw(); // not in the original
	}
	if (m_phase == WM_PHASE_GAME) // not in the original
	{
		BYTE doors[200];
		m_pDecor->GetDoors(doors); // the second game is chosen until a button is pressed

		LoadString(TX_CHOOSEGAME, res, 100);
		DrawTextLeft(m_pPixmap, POINT( LXIMAGE / 2 - GetTextWidth(res) / 2, 84 ), res, FONTGOLD);
		DrawGame(CHTITLE1, PICTURE_FIRST "init.blp", XGAME1, TX_GAMEFIRST, g_otherGame.doors);
		DrawGame(CHTITLE2, "init.blp", XGAME2, TX_GAMESECOND, doors);
	}
	if (m_phase == WM_PHASE_CHEAT) DrawCheats(); // not in the original
	if (m_phase == WM_PHASE_REGION || m_phase == WM_PHASE_REGIONFIRST)
	{
		LoadString(TX_REGION, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2; // original: 0x41e417
		pos.y = 26;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		SizeDraw(); // not in the original
	}
	if (m_phase == WM_PHASE_INFO)
	{
		LoadString(TX_DESIGNMISSION, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2; // original: 0x41e475
		pos.y = 37;
		DrawTextLeft(m_pPixmap, pos, res, 0);
		if (m_bDrawMap)
		{
			pos.x = 148;
			pos.y = 96;
			m_pPixmap->DrawIcon(-1, 8, 0, pos, 0, FALSE);
		}
		LoadString(TX_MISSNUM, res, 100);
		if (m_bPrivate)
			world = m_private;
		else
			world = m_mission;
		sprintf(text, res, world);
		lg = GetTextWidth(text, 0);
		pos.y = 106;
		pos.x = 250 - lg / 2;
		DrawTextLeft(m_pPixmap, pos, text, 1);
		if (IsBattleInfo()) // not in the original
		{
			LoadString(TX_BATTLELEVEL, res, 100);
			DrawTextLeft(m_pPixmap, POINT( 250 - GetTextWidth(res) / 2, 122 ), res, FONTWHITE);
		}
		// original: 0x41e545 (the mission title is drawn, TX_NONAME only when it is empty)
		strcpy(res, m_pDecor->GetMissionTitle());
		if (res[0] == '\0')
		{
			LoadString(TX_NONAME, res, 100);
		}
		lg = GetTextWidth(res, 0);
		pos.y = 269;
		pos.x = 250 - lg / 2;
		DrawTextLeft(m_pPixmap, pos, res, 0);
		if (m_bDrawMap && m_pDecor->GetMaker()[0] != 0) // not in the original
		{
			LoadString(TX_MAKER, res, 100);
			sprintf(text, res, m_pDecor->GetMaker());
			DrawText(m_pPixmap, POINT(250 - GetTextWidth(text, FONTLITTLE) / 2, 287), text, FONTLITTLE);
		}
	}
	if (m_phase == WM_PHASE_LOST ||
		m_phase == WM_PHASE_LOSTDESIGN ||
		m_phase == WM_PHASE_LOSTMULTI)
	{
		LoadString(TX_LOST1 + GetWorld() % 5, res, 100);
		DrawTextLeft(m_pPixmap, POINT( 50, 424 ), res, FONTWHITE);
	}
	if (m_phase == WM_PHASE_WIN ||
		m_phase == WM_PHASE_WINDESIGN ||
		m_phase == WM_PHASE_WINMULTI)
	{
		LoadString(TX_WIN1 + GetWorld() % 5, res, 100);
		DrawTextLeft(m_pPixmap, POINT( 50, 424 ), res, FONTWHITE);
		if (m_phase != WM_PHASE_WINMULTI && RaceGetResult(text)) DrawTextLeft(m_pPixmap, POINT(50, 442), text, FONTGOLD); // not in the original
	}
	if (m_phase == WM_PHASE_LASTWIN)
	{
		int string;

		if (m_bPrivate)
			string = TX_LASTWIN3;
		else
			string = TX_LASTWIN2;
		LoadString(string, res, 100);
		pos.x = 60;
		pos.y = 443;
		DrawTextLeft(m_pPixmap, pos, res, 0);
	}
	if (m_phase == WM_PHASE_GAMER) DrawSaves(); // the original has all of them on one page
	if (m_phase == WM_PHASE_SETUP || // decomp: yes it actually checks for the setup phases twice
		m_phase == WM_PHASE_SETUPp)
	{
		LoadString(TX_SETTING, text, 100);
		lg = GetTextWidth(text, 0);
		DrawTextLeft(m_pPixmap, POINT( LXIMAGE / 2 - lg / 2, 34 ), text, FONTGOLD); // original: 0x41e728
		DrawSetup();
	}
	// not in the original
	if (m_phase == WM_PHASE_SESSION) SessionDraw();
	if (m_phase == WM_PHASE_PORT) PortDraw();
	if (m_phase == WM_PHASE_COOP) CoopDrawLobby();
	if (m_phase == WM_PHASE_COOPSET) CoopSetDraw();
	if (m_phase == WM_PHASE_PLAYERS) PlayersDraw();
	if (m_phase == WM_PHASE_RECORDS) RecDraw();
	if (m_phase == WM_PHASE_VIDEO) RecVideoDraw();
	if (m_phase == WM_PHASE_BEST) BestDraw();
	if (m_phase == WM_PHASE_LEVELS) LevelsDraw();
	if (m_phase == WM_PHASE_HUBS) HubsDraw();
	if (m_phase == WM_PHASE_IMPORT) ImportDraw();
	if (m_phase == WM_PHASE_MAPS) MapsDraw();
	if (IsKeysPage()) KeysDraw();

	if (m_phase == WM_PHASE_MULTI)
	{
		char line[CHATLINE];
		LobbyDrawTitle(); // original: only the text 0xFD
		BattleDrawPlayers(); // the original does it here, for MAXNETPLAYER players
		LoadString(0x100, res, 100);
		DrawTextLeft(m_pPixmap, POINT(80, 301), res, FONTWHITE);
		if (m_bDrawMap)
		{
			m_pPixmap->DrawIcon(-1, CHMAP, 0, POINT(377, 75));
		}
		BattleDrawLevel(); // original: the text 0xFF
		pos = POINT(80, 323);
		for (i = 0; i < MAXCHAT; i++)
		{
			GetChatLine(i, line); // original: m_chatZone[i], like in the next lines
			if (line[0] != '\0')
			{
				DrawText(m_pPixmap, pos, line, FONTLITTLE);
			}
			pos.y += DIMLITTLEY;
		}
		LobbyDrawInput(); // original: PutTextInputBox(POINT(221, 418))
		SetEnable(WM_BUTTON20, m_textInput[0] != '\0');
		EnterDraw(); // not in the original
	}
	if (m_phase == WM_PHASE_READDESIGN)
	{
		LoadString(TX_OPENMISS, res, 100);
		lg = GetTextWidth(res, 0);
		pos.x = LXIMAGE / 2 - lg / 2; // original: 0x41ee9e
		pos.y = 31;
		DrawTextLeft(m_pPixmap, pos, res, 1);
		LoadString(TX_CONTENT, res, 100);
		pos.x = 190;
		pos.y = 79;
		DrawTextLeft(m_pPixmap, pos, res, 0);
	
		pos.x = 240;
		pos.y = 122;
		for (i = 0; i < m_nbFiles && i < 6; i++)
		{
			if (m_filePageOffset + i >= m_nbFiles) break;
			strncpy(res, g_pUserFile[m_filePageOffset + i], 100);
			strcpy(res + 26, "..."); // original: 0x41ef63 (file names are cut at 26)
			DrawTextLeft(m_pPixmap, pos, res, m_fileIndex == m_filePageOffset + i ? FONTSELECTED : FONTWHITE);
			pos.y += 40;
		}
	}
	if (m_phase == WM_PHASE_WRITEDESIGN)
	{
		LoadString(0xA1, res, 100);
		DrawTextLeft(m_pPixmap, POINT(LXIMAGE / 2 - GetTextWidth(res) / 2, 32), res, FONTGOLD);
		LoadString(0xC2, res, 100);
		DrawTextLeft(m_pPixmap, POINT(190, 79), res, FONTWHITE); // original: 0x41f04f (font 0)

		pos.x = 190;
		pos.y = 107;
		for (i = 0; i < m_nbFiles && i < 12; i++)
		{
			if (m_filePageOffset + i >= m_nbFiles) break;
			strncpy(res, g_pUserFile[m_filePageOffset + i], 100);
			strcpy(res + 32, "..."); // original: 0x41f0cc (file names are cut at 32)
			DrawTextLeft(m_pPixmap, pos, res, FONTWHITE);
			pos.y += DIMTEXTY;
		}
		PutTextInputBox(POINT( LXIMAGE / 2, 333 )); // original: 0x41f11e
		MakerDraw(); // not in the original, like the next one
		HubDrawExport();
	}
	if (m_phase == WM_PHASE_GAMEREAD ||
		m_phase == WM_PHASE_GAMEREADp ||
		m_phase == WM_PHASE_COOPREAD || // not in the original
		m_phase == WM_PHASE_GAMEWRITE)
	{
		if (m_phase == WM_PHASE_GAMEWRITE)
		{
			LoadString(TX_SAVE_CGAME, res, 100);
		}
		else
		{
			LoadString(TX_LOAD_CGAME, res, 100);
		}
		DrawTextLeft(m_pPixmap, POINT(415 - GetTextWidth(res) / 2, 31), res, FONTGOLD);
		LoadString(0x10F, res, 100);
		DrawTextLeft(m_pPixmap, POINT(280, 78), res, FONTWHITE);
		pos.y = 122;
		for (i = 0; i < MAXSAVE; i++) // original: 0x41f380 (always 6 lines, m_nbFiles is not read)
		{
			pos.x = 296;
			sprintf(res, "%d", i + 1);
			DrawTextLeft(m_pPixmap, pos, res, m_fileIndex == i ? FONTGOLD : FONTWHITE);

			// manually split the string into two draw calls if it contains a newline
			char* line2 = strchr(m_filenameBuffer[i], '\n');
			if (line2)
			{
				strcpy(res, m_filenameBuffer[i]);
				res[line2 - m_filenameBuffer[i]] = '\0'; // original: 0x41f30e (cut the copy at the newline)
				pos.x = 330;
				pos.y -= DIMTEXTY / 2;
				DrawTextLeft(m_pPixmap, pos, res, m_fileIndex == i ? FONTSELECTED : FONTWHITE);
				pos.y += DIMTEXTY;
				DrawTextLeft(m_pPixmap, pos, line2 + 1, m_fileIndex == i ? FONTSELECTED : FONTWHITE);
				pos.y += DIMBUTTONY - DIMTEXTY / 2;
			}
			else
			{
				pos.x = 330;
				// original: 0x41f275 (the save name, not the number string)
				DrawTextLeft(m_pPixmap, pos, m_filenameBuffer[i], m_fileIndex == i ? FONTSELECTED : FONTWHITE);
				pos.y += DIMBUTTONY;
			}
		}

		if (m_fileIndex >= 0)
		{
			if (m_bNamesExist[m_fileIndex] && g_bSavedMap)
			{
				m_pPixmap->DrawIcon(-1, CHMAP, 0, POINT(19, 149));
			}
		}
	}
	if (m_phase == WM_PHASE_BYE)
	{
		// original: 0x41f3da (x = 320 - width / 2 for all four lines)
		LoadString(TX_FULL_END1, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 20;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		LoadString(TX_FULL_END2, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 40;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		LoadString(TX_FULL_END3, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 430;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
		LoadString(TX_FULL_END4, res, 100);
		lg = GetTextWidth(res);
		pos.x = LXIMAGE / 2 - lg / 2;
		pos.y = 450;
		DrawTextLeft(m_pPixmap, pos, res, FONTGOLD);
	}
	if (m_phase == WM_PHASE_INSERT)
	{
		DrawTextCenter(TX_INSERT, LXIMAGE / 2, 20);
	}

	BuildDrawPanel(); // not in the original
	if (m_textToolTips[0] != '\0')
	{
		m_pPixmap->ToolsBegin(); // not in the original, like the next one
		DrawTextLeft(m_pPixmap, m_posToolTips, m_textToolTips, FONTWHITE);
		if (m_textToolTips2[0] != '\0')
		{
			DrawTextLeft(m_pPixmap, POINT(m_posToolTips.x, m_posToolTips.y + 14), m_textToolTips2, FONTGOLD);
		}
		m_pPixmap->ToolsEnd();
	}
	TourDraw(); // not in the original

	return TRUE;
}

void CEvent::PutTextInputBox(POINT pos)
{
	char textInput[100];
	int	 lg;
	int  num;
	UINT textHili;
	LONG posD;

	lg = GetTextWidth(m_textInput, 0);
	posD = pos.x - lg / 2;
	
	if (0 < m_textHiliStart)
	{
		memcpy(textInput, m_textInput, m_textHiliStart);
		textInput[m_textHiliStart] = 0;
		pos.x = posD;
		pos.y = pos.y;
		DrawTextLeft(m_pPixmap, pos, textInput, 0);
		lg = GetTextWidth(textInput, 0);
		posD += lg;
	}
	if (m_textHiliStart < m_textHiliEnd)
	{
		// original: 0x423910 (the selection length is only read, and the pen advances past it)
		textHili = m_textHiliEnd - m_textHiliStart;
		memcpy(textInput, m_textInput + m_textHiliStart, textHili);
		textInput[textHili] = 0;
		pos.x = posD;
		pos.y = pos.y;
		DrawTextLeft(m_pPixmap, pos, textInput, 2);
		lg = GetTextWidth(textInput, 0);
		posD += lg;
	}
	if (m_textCursorIndex % 16 < 8)
	{
		pos.x = posD;
		pos.y = pos.y;
		DrawTextLeft(m_pPixmap, pos, (char*)"|", 0);
	}

	if (m_textHiliEnd < (int)strlen(m_textInput))
	{
		pos.x = posD;
		pos.y = pos.y;
		strcpy(textInput, m_textInput + m_textHiliEnd);
		DrawTextLeft(m_pPixmap, pos, textInput, 0);
	}
	if (g_bStepPicture) m_textCursorIndex++; // original: always
}

BOOL CEvent::TextInputDelete()
{
	int start;
	char* pText;

	start = m_textHiliStart;
	if (start >= m_textHiliEnd) return FALSE;

	do {
		m_textInput[start] = m_textInput[m_textHiliEnd + start - m_textHiliStart];
		pText = m_textInput + start;
		start++;
	} while (*pText != 0);

	m_textHiliEnd = m_textHiliStart;
	return TRUE;
}

// original: 0x423b00
BOOL CEvent::TreatTextInput(UINT message, WPARAM wParam, LPARAM lParam)
{
	int len, i;

	if (message == WM_CHAR && wParam == 0x16 && (m_phase == WM_PHASE_SESSION || m_phase == WM_PHASE_PORT)) // not in the original: Ctrl+V
	{
		PasteText();
		return TRUE;
	}
	if (message == WM_CHAR && wParam == 0x03 && (m_phase == WM_PHASE_COOP || m_phase == WM_PHASE_MULTI)) // not in the original: Ctrl+C
	{
		CoopCopyCode();
		return TRUE;
	}

	if (message == WM_CHAR && m_phase == WM_PHASE_PORT) // not in the original: only a number
	{
		if (wParam < '0' || wParam > '9') return TRUE;
		if (m_textHiliStart == m_textHiliEnd && strlen(m_textInput) >= 5) return TRUE;
	}

	if (message == WM_CHAR)
	{
		TextInputDelete();
		len = strlen(m_textInput);
		if (IsChatInput() && wParam >= 0x20 && !ChatHasPlace((char)wParam)) return TRUE; // not in the original, like the next ones
		if (m_phase == WM_PHASE_SESSION && GetTextWidth(m_textInput) > 330) return TRUE;
		if (m_phase == WM_PHASE_NETNAME && len >= COOP_NAME) return TRUE; // the others don't get more
		if (len < (IsChatInput() ? CHATTEXT : 40) && wParam >= 0x20 && wParam <= 0xff) // original: always 40
		{
			for (i = len + 1; i > m_textHiliStart; i--)
			{
				m_textInput[i] = m_textInput[i - 1];
			}
			m_textInput[m_textHiliStart] = (char)wParam;
			m_textHiliStart++;
			m_textHiliEnd++;
			m_textCursorIndex = 0;
			return TRUE;
		}
	}

	if (message != WM_KEYDOWN) return FALSE;

	if (wParam == VK_BACK && !TextInputDelete() && m_textHiliStart > 0)
	{
		len = strlen(m_textInput);
		for (i = m_textHiliStart - 1; i < len; i++)
		{
			m_textInput[i] = m_textInput[i + 1];
		}
		m_textHiliStart--;
		m_textHiliEnd--;
		m_textCursorIndex = 0;
		return TRUE;
	}

	if (wParam == VK_DELETE && !TextInputDelete())
	{
		len = strlen(m_textInput);
		if (m_textHiliStart < len)
		{
			for (i = m_textHiliStart; i < len; i++)
			{
				m_textInput[i] = m_textInput[i + 1];
			}
			m_textCursorIndex = 0;
			return TRUE;
		}
	}

	switch (wParam)
	{
	case VK_LEFT:
		if (m_textHiliStart < m_textHiliEnd)
		{
			m_textHiliEnd = m_textHiliStart;
		}
		if (m_textHiliStart > 0)
		{
			m_textHiliStart--;
			m_textHiliEnd--;
		}
		m_textCursorIndex = 0;
		return TRUE;

	case VK_RIGHT:
		len = strlen(m_textInput);
		if (m_textHiliStart < m_textHiliEnd)
		{
			m_textHiliStart = m_textHiliEnd;
		}
		if (m_textHiliStart < len)
		{
			m_textHiliStart++;
			m_textHiliEnd++;
		}
		m_textCursorIndex = 0;
		return TRUE;

	case VK_UP:
	case VK_HOME:
		m_textHiliStart = 0;
		m_textHiliEnd = 0;
		m_textCursorIndex = 0;
		return TRUE;

	case VK_DOWN:
	case VK_END:
		len = strlen(m_textInput);
		m_textHiliStart = len;
		m_textHiliEnd = len;
		m_textCursorIndex = 0;
		return TRUE;
	}

	return FALSE;
}

POINT CEvent::GetLastMousePos()
{
	return m_oldMousePos;
}

// Not in the original: the word of a cheat, letter by letter. The first one is not the one in the table.

static char		g_cheatTyped[15];		// m_posCheat letters
DWORD			g_cheatTime = 0;		// when the last one was typed

static char GetCheatChar(int cheat, int pos)
{
	char	c = cheat_code[cheat][pos];

	return (cheat == 0 && pos > 0 && c != 0) ? c + 1 : c;
}

static BOOL IsCheatBegin(int cheat, int lg)
{
	int		i;

	for (i = 0; i < lg && GetCheatChar(cheat, i) == g_cheatTyped[i]; i++);
	return i == lg;
}

// Not in the original: does this key begin the word of a cheat, or go on with it? In the original, all words have
// different first letters.

BOOL CEvent::IsCheatKey(char key)
{
	int		i;

	for (i = 0; i < NBCHEAT; i++)
	{
		if (IsCheatBegin(i, m_posCheat) && GetCheatChar(i, m_posCheat) == key) return TRUE;
	}
	return FALSE;
}

// Not in the original: most of them give something to Blupi, or change the level where he is. Who has no life left and
// only looks at the others can't use them.

static BOOL IsCheatForBlupi(int cheat)
{
	return cheat != 1 && cheat != 3 && cheat != 11 && cheat != 20 && cheat != CHEAT_REVIVE;
}

// Uses a cheat, whether its word has been typed or its button pressed. In the original, this is a part of
// TreatEventBase, and there is no WM_PHASE_CHEAT.

void CEvent::UseCheat(int cheat)
{
	POINT pos;
	BOOL bEnable;
	BOOL bLevel = (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST || m_phase == WM_PHASE_CHEAT);

	// not in the original: these two were for the network of the battles, which works in another way now
	if (cheat == 19 || cheat == 21) return;

	// not in the original: with others, the host decides about it. The lives are not always counted then, and the
	// editor is for the levels of the player. In a battle, everybody can cheat like in the original.
	if (CoopIsOn() && (!IsLevelRunning() || CoopGetState() != COOP_PLAY)) return;
	if (IsCheatForBlupi(cheat) && CoopIsWatching()) return;
	if (CoopIsOn() && !CoopIsBattle())
	{
		if (cheat == 0 || ((cheat == 4 || cheat == 5) && !LivesAreCounted())) return;
		if (!CoopCanCheat() && cheat != 20) // to look at the traffic changes nothing
		{
			m_pDecor->CoopTell(TX_COOPNOCHEAT);
			return;
		}
	}

	if (cheat >= CHEAT_FREECAM && CoopIsOn() && CoopIsBattle())
	{
		m_pDecor->CoopTell(TX_CHEATNOBATTLE);
		return;
	}

	if (cheat > 1 && cheat != 20) GhostCheat(); // not in the original

	bEnable = FALSE;  // original: 0x4241f9
	if (cheat >= CHEAT_FREECAM) bEnable = m_pDecor->UseNewCheat(cheat, bLevel); // not in the original
	if (cheat == 0)
	{
		// original: 0x4241ff
		m_bBuildOfficialMissions = !m_bBuildOfficialMissions;
		m_pDecor->SetBuildOfficialMissions(m_bBuildOfficialMissions);
		bEnable = m_bBuildOfficialMissions;
	}
	if (cheat == 1)
	{
		m_bAllMissions = !HasAllMissions(); // original: !m_bAllMissions
		m_pDecor->SetAllMissions(m_bAllMissions);
		ShareAllDoors(m_bAllMissions); // for the other players
		bEnable = m_bAllMissions;
	}
	if (cheat == 2 ||
		cheat == 6 ||
		cheat == 7 ||
		cheat == 8 ||
		cheat == 9 ||
		cheat == 10 ||
		cheat == 12 ||
		cheat == 13 ||
		cheat == 14 ||
		cheat == 15 ||
		cheat == 16 ||
		cheat == 17 ||
		cheat == 18 ||
		cheat == 22 ||
		cheat == 23 ||
		cheat == 24)
	{
		if (bLevel)
		{
			g_bShareMine = TRUE; // for the other players, see share.h
			m_pDecor->CheatAction(cheat);
			m_pDecor->ShareCheat();
			g_bShareMine = FALSE;
			bEnable = TRUE;
		}
	}
	if (cheat == 3)
	{
		m_pDecor->SetSuperBlupi(!m_pDecor->GetSuperBlupi());
		bEnable = m_pDecor->GetSuperBlupi();
	}
	if (cheat == 4)
	{
		if (bLevel)
		{
			m_pDecor->SetNbVies(10);
			bEnable = TRUE;
		}
		else if (m_nbVies < 10)  // original: 0x424321 (no early exit)
		{
			m_nbVies++;
			bEnable = TRUE;
		}
	}
	if (cheat == 5)
	{
		if (bLevel)
		{
			if (m_pDecor->GetNbVies() > (LivesAreCounted() ? 1 : 0))  // original: 0x424364, > 0 (no early exit)
			{
				m_pDecor->SetNbVies(m_pDecor->GetNbVies() - 1);
				bEnable = TRUE;
			}
		}
		else
		{
			if (m_nbVies > 0)
			{
				m_nbVies--;
				bEnable = TRUE;
			}
		}
	}
	if (cheat == 11)
	{
		bEnable = !m_pDecor->GetDrawSecret();
		m_pDecor->SetDrawSecret(bEnable);
		
	}
	if (cheat == 20)
	{
		bEnable = !m_pDecor->GetNetDebug();
		m_pDecor->SetNetDebug(bEnable);
	}
	if (m_phase == WM_PHASE_CHEAT)
	{
		m_pDecor->ChangePhase(GetLevelPhase()); // no motor before the player is back in the level
	}
	else if (!bLevel)
	{
		ChangePhase(m_phase);
	}
	if (bLevel && bEnable) m_pDecor->GiftAll(cheat); // not in the original
	pos.x = LXIMAGE / 2;
	pos.y = LYIMAGE / 2;
	if (bEnable)
		m_pSound->PlayImage(SOUND_RESSORT, pos, -1);
	else
		m_pSound->PlayImage(SOUND_JUMPEND, pos, -1);
	// this one takes Blupi away, and he may have won
	if (m_phase == WM_PHASE_CHEAT && cheat == 10) ChangePhase(WM_PHASE_PLAY);
}

// Not in the original: the menu of the cheats. Each of them has its button, its name and the word to type.

static struct { short cheat, page, x, y; } table_cheat[] =
{
	{ 6, 0, 44, 78 },
	{ 8, 0, 44, 118 },
	{ 7, 0, 44, 158 },
	{ 22, 0, 44, 198 },
	{ 16, 0, 44, 238 },
	{ 10, 0, 44, 278 },
	{ 12, 0, 184, 78 },
	{ 13, 0, 184, 118 },
	{ 17, 0, 184, 158 },
	{ 18, 0, 184, 198 },
	{ 4, 0, 184, 238 },
	{ 5, 0, 184, 278 },
	{ 14, 0, 324, 78 },
	{ 15, 0, 324, 118 },
	{ 23, 0, 324, 158 },
	{ 24, 0, 324, 198 },
	{ 9, 0, 324, 238 },
	{ 2, 0, 324, 278 },
	{ 3, 0, 484, 78 },
	{ 11, 0, 484, 118 },
	{ 1, 0, 484, 158 },
	{ 0, 0, 484, 198 },
	{ 20, 0, 484, 257 },
	{ CHEAT_FREECAM, 1, 44, 78 },
	{ CHEAT_FLY, 1, 44, 118 },
	{ CHEAT_GHOST, 1, 44, 158 },
	{ CHEAT_AIRJUMP, 1, 44, 198 },
	{ CHEAT_MOONJUMP, 1, 44, 238 },
	{ CHEAT_LUNGS, 1, 44, 278 },
	{ CHEAT_TINY, 1, 234, 78 },
	{ CHEAT_GIANT, 1, 234, 118 },
	{ CHEAT_COPTER, 1, 234, 198 },
	{ CHEAT_REVIVE, 1, 484, 78 },
	{ CHEAT_BRING, 1, 484, 118 },
	{ CHEAT_FAST, 2, 44, 78 },
	{ CHEAT_WATER, 2, 44, 118 },
	{ CHEAT_STEADY, 2, 44, 158 },
	{ CHEAT_DISCO, 2, 234, 78 },
	{ CHEAT_HEADS, 2, 484, 78 },
};

static struct { int page, text; POINT pos; int font; } table_cheatText[] =
{
	{ 0, TX_CHEATONCE, { 46, 58 }, FONTWHITE },
	{ 0, TX_CHEATSWITCH, { 486, 58 }, FONTWHITE },
	{ 0, TX_CHEATNET, { 486, 241 }, FONTWHITE },
	{ 0, TX_CHEATTYPE1, { 46, 334 }, FONTWHITE },
	{ 0, TX_CHEATTYPE2, { 46, 350 }, FONTWHITE },
	{ 1, TX_CHEATSWITCH, { 46, 58 }, FONTWHITE },
	{ 1, TX_CHEATSIZE, { 236, 58 }, FONTWHITE },
	{ 1, TX_CHEATSWITCH, { 236, 178 }, FONTWHITE },
	{ 1, TX_CHEATNET, { 486, 58 }, FONTWHITE },
	{ 1, TX_CHEATNOTE1, { 46, 334 }, FONTWHITE },
	{ 1, TX_CHEATNOTE2, { 46, 350 }, FONTWHITE },
	{ 2, TX_CHEATSWITCH, { 46, 58 }, FONTWHITE },
	{ 2, TX_CHEATSIZE, { 236, 58 }, FONTWHITE },
	{ 2, TX_CHEATNET, { 486, 58 }, FONTWHITE },
	{ 2, TX_CHEATNOTE1, { 46, 334 }, FONTWHITE },
	{ 2, TX_CHEATNOTE2, { 46, 350 }, FONTWHITE },
};

#define NBCHEATPAGE		3
#define WM_CHEATMORE	WM_BUTTON37		// the two buttons for the other pages
#define WM_CHEATLESS	WM_BUTTON38
#define WM_CHEATALL		WM_BUTTON39		// on all pages, for the host of a game with others: see CheatIsForAll
#define WM_CHEATOTHERS	(WM_BUTTON39 + 1)	// and he can let the others cheat: see COOPOPTION_CHEAT
#define CHEATALLX		484
#define CHEATALLY		297
#define CHEATOTHERSY	337

static int		g_cheatPage = 0;

static UINT GetCheatButton(int cheat)
{
	return (cheat < 36) ? WM_BUTTON1 + cheat : WM_CHEAT36 + cheat - 36;
}

// Shows which cheats are on. Those that would not change anything are disabled.

void CEvent::UpdateCheats()
{
	for (int i = 0; i < sizeof(table_cheat) / sizeof(table_cheat[0]); i++)
	{
		int cheat = table_cheat[i].cheat;
		int button = GetCheatButton(cheat);
		int state = m_pDecor->GetCheatState(cheat);

		if (cheat == 0) state = m_bBuildOfficialMissions != FALSE;
		if (cheat == 1) state = HasAllMissions() != FALSE;
		if (cheat == 3) state = m_pDecor->GetSuperBlupi() != FALSE;
		if (cheat == 11) state = m_pDecor->GetDrawSecret() != FALSE;
		if (cheat == 20) state = m_pDecor->GetNetDebug() != FALSE;

		if (CoopIsOn() && !CoopIsBattle() && (cheat == 0 || ((cheat == 4 || cheat == 5) && !LivesAreCounted()))) state = -1; // see UseCheat
		if (cheat == 5 && LivesAreCounted() && m_pDecor->GetNbVies() <= 1) state = -1;
		if (IsCheatForBlupi(cheat) && CoopIsWatching()) state = -1;
		SetHide(button, table_cheat[i].page != g_cheatPage);
		SetEnable(button, state != -1);
		if (state == -1) state = 0;
		if (GetState(button) != state) SetState(button, state);
	}
	SetHide(WM_CHEATMORE, g_cheatPage == NBCHEATPAGE - 1);
	SetHide(WM_CHEATLESS, g_cheatPage == 0);
	SetHide(WM_CHEATALL, !CheatCanBeForAll());
	if (GetState(WM_CHEATALL) != CheatIsForAll())
	{
		SetState(WM_CHEATALL, CheatIsForAll());
		SetTip(WM_CHEATALL, CheatIsForAll() ? TX_CHEATALLON : TX_CHEATALLOFF);
	}
	SetHide(WM_CHEATOTHERS, !CheatCanBeForAll());
	if (GetState(WM_CHEATOTHERS) != CoopGetOption(COOPOPTION_CHEAT))
	{
		SetState(WM_CHEATOTHERS, CoopGetOption(COOPOPTION_CHEAT));
		SetTip(WM_CHEATOTHERS, CoopGetOption(COOPOPTION_CHEAT) ? TX_BUTTON_CHEATON : TX_BUTTON_CHEATOFF);
	}
}

void CEvent::DrawCheats()
{
	char res[100], text[100];
	int i, j, cheat;

	LoadString(TX_CHEATS, text, 100);
	DrawTextLeft(m_pPixmap, POINT( LXIMAGE / 2 - GetTextWidth(text) / 2, 26 ), text, FONTGOLD);
	for (i = 0; i < sizeof(table_cheatText) / sizeof(table_cheatText[0]); i++)
	{
		if (table_cheatText[i].page != g_cheatPage) continue;
		LoadString(table_cheatText[i].text, text, 100);
		DrawTextLeft(m_pPixmap, table_cheatText[i].pos, text, table_cheatText[i].font);
	}

	for (i = 0; i < sizeof(table_cheat) / sizeof(table_cheat[0]); i++)
	{
		if (table_cheat[i].page != g_cheatPage) continue;
		cheat = table_cheat[i].cheat;
		LoadString(CheatGetName(cheat), res, 100);
		sprintf(text, res, m_pDecor->GetNbVies());
		DrawTextLeft(m_pPixmap, POINT( table_cheat[i].x + 44, table_cheat[i].y + 4 ), text, FONTWHITE);

		for (j = 0; cheat_code[cheat][j] != 0; j++) text[j] = tolower(GetCheatChar(cheat, j));
		text[j] = 0;
		DrawTextLeft(m_pPixmap, POINT( table_cheat[i].x + 44, table_cheat[i].y + 20 ), text, FONTGOLD);
	}

	if (!CheatCanBeForAll()) return;
	LoadString(TX_CHEATALL, text, 100);
	DrawTextLeft(m_pPixmap, POINT( CHEATALLX + 44, CHEATALLY + 4 ), text, FONTWHITE);
	LoadString(CheatIsForAll() ? TX_CHEATSHARED : TX_CHEATMINE, text, 100);
	DrawTextLeft(m_pPixmap, POINT( CHEATALLX + 44, CHEATALLY + 20 ), text, FONTGOLD);
	LoadString(TX_CHEATOTHERS, text, 100);
	DrawTextLeft(m_pPixmap, POINT( CHEATALLX + 44, CHEATOTHERSY + 4 ), text, FONTWHITE);
	LoadString(CoopGetOption(COOPOPTION_CHEAT) ? TX_CHEATCAN : TX_CHEATCANT, text, 100);
	DrawTextLeft(m_pPixmap, POINT( CHEATALLX + 44, CHEATOTHERSY + 20 ), text, FONTGOLD);
}

BOOL CEvent::TreatEvent(UINT message, WPARAM wParam, LPARAM lParam)
{
	if (m_bDemoPlay)
	{
		if (message == WM_KEYDOWN ||
			message == WM_KEYUP ||
			message == WM_LBUTTONUP ||
			message == WM_RBUTTONUP)
		{
			DemoPlayStop();
			return TRUE;
		}
		if (message == WM_MOUSEMOVE)
		{
			return TRUE;
		}
	}
	if (RecIsShown() && m_phase == WM_PHASE_PLAY && RecEvent(message, wParam, lParam)) return TRUE; // not in the original, like the next ones
	if (RecVideoEvent(message, wParam, lParam)) return TRUE;
	if (TourEvent(message, wParam, lParam)) return TRUE;

	return TreatEventBase(message, wParam, lParam);
}

// Not in the original: the mouse wheel does the same as the two arrows, for the levels in a lobby and on their page in the
// editor, and for the pages with the files of the folder User. Up is back, and down is on. Some wheels turn in smaller parts
// than WHEEL_DELTA.

BOOL CEvent::ArrowWheel(int turn)
{
	static int	wheel = 0;
	UINT		message;
	int			index;

	if (IsCoopLobby() || m_phase == WM_PHASE_MULTI || m_phase == WM_PHASE_INFO) message = (turn < 0) ? WM_NEXT : WM_PREV;
	else if (m_phase == WM_PHASE_READDESIGN || m_phase == WM_PHASE_WRITEDESIGN) message = (turn < 0) ? WM_BUTTON11 : WM_BUTTON10;
	else return FALSE;

	if ((turn < 0) != (wheel < 0)) wheel = 0;
	for (wheel += turn; abs(wheel) >= WHEEL_DELTA; wheel -= (turn < 0) ? -WHEEL_DELTA : WHEEL_DELTA)
	{
		index = GetButtonIndex(message);
		if (index < 0 || m_buttons[index].GetHide() || !m_buttons[index].GetEnable()) continue;
		TreatEventBase(message, 0, 0);
	}
	return TRUE;
}

BOOL CEvent::TreatEventBase(UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT	pos;
	int		fwKeys;
	int		i;
	char	c;
	BOOL	bEnable;
	UINT	key;

	// The original looks here if there is a message for the lobby of a battle, see TreatCoop.
	pos = ConvLongToPos(lParam);
	fwKeys = wParam;
	if (m_phase == WM_PHASE_BUILD && message >= WM_MOUSEMOVE && message <= WM_MBUTTONUP) fwKeys = BuildHeld(message, fwKeys); // not in the original, like the next one
	if (message >= WM_DECOR1 && message <= WM_DECOR12)
	{
		BuildEnd(TRUE);
		SetState(WM_DECOR12, message == WM_DECOR12);
	}

	// Not in the original: who was idle and does something in the lobby is there again.
	if ((message == WM_KEYDOWN || message == WM_LBUTTONDOWN) && CoopGetState() == COOP_LOBBY && CoopIsIdle(CoopGetSelf())) CoopSetIdle(FALSE);

	switch (message)
	{
	case WM_MOUSEWHEEL: // not in the original
		if (EmoteWheel((short)HIWORD(wParam))) return TRUE;
		if (BuildWheel((short)HIWORD(wParam), LOWORD(wParam))) return TRUE;
		if (ArrowWheel((short)HIWORD(wParam))) return TRUE;
		if (SizeWheel((short)HIWORD(wParam))) return TRUE;
		if (m_phase == WM_PHASE_GAMER)
		{
			SavePage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		if (m_phase == WM_PHASE_RECORDS)
		{
			RecPage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		if (m_phase == WM_PHASE_BEST)
		{
			BestPage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		if (m_phase == WM_PHASE_LEVELS)
		{
			LevelsPage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		if (m_phase == WM_PHASE_HUBS)
		{
			HubsPage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		if (m_phase == WM_PHASE_IMPORT)
		{
			ImportPage(((short)HIWORD(wParam) > 0) ? -1 : 1);
			return TRUE;
		}
		break;

	case WM_KEYDOWN:
		// not in the original: the player can choose his own keys. From here on, there are only the usual ones
		if (IsKeysPage() && KeysKey(wParam)) return TRUE;
		wParam = KeysDown(wParam, (lParam & 0x40000000) != 0, (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST) && !IsTalking() && !RecIsShown());
		key = KeysReal();
		if (NpcEditKey(wParam, lParam)) return TRUE; // not in the original, like the next seven
		if (BoxKey(wParam, lParam)) return TRUE;
		if (SizeKey(wParam)) return TRUE;
		if (NpcKey(wParam, lParam)) return TRUE;
		if (TalkKey(wParam, lParam)) return TRUE;
		if (EmoteKey(wParam, lParam)) return TRUE;
		if (IdleKey(wParam, lParam)) return TRUE;
		if (m_phase == WM_PHASE_RECORDS && RecKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_BEST && BestKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_LEVELS && LevelsKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_HUBS && HubsKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_IMPORT && ImportKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_MAPS && MapsKey(wParam)) return TRUE;
		if (m_phase == WM_PHASE_PLAY && CoopIsWatching() && m_pDecor->WatchKey(wParam, (lParam & 0x40000000) != 0)) return TRUE;
		if (m_phase == WM_PHASE_NAMEGAMER ||
			  m_phase == WM_PHASE_NETNAME || // not in the original
			  m_phase == WM_PHASE_NAMEDESIGN ||
			  m_phase == WM_PHASE_WRITEDESIGN ||
			  m_phase == WM_PHASE_SESSION || // not in the original, like the next ones
			  m_phase == WM_PHASE_PORT ||
			  m_phase == WM_PHASE_COOP ||
			  m_phase == WM_PHASE_MULTI)
		{
			if (TreatTextInput(WM_KEYDOWN, wParam, lParam)) return TRUE;
		}
		if (m_phase == WM_PHASE_BUILD && BuildKey(wParam, lParam)) return TRUE; // not in the original, like the next one
		if (m_phase == WM_PHASE_BUILD && (wParam == 'Z' || wParam == 'Y') && ((m_keyPress & KEY_JUMP) || GetKeyState(VK_CONTROL) < 0)) // not in the original
		{
			m_posCheat = 0;
			if (m_pDecor->UndoIsPossible(wParam == 'Y')) m_pSound->PlayImage(SOUND_CLICK, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1);
			BuildUndo(wParam == 'Y');
			return TRUE;
		}
		c = (key >= 'A' && key <= 'Z') ? (char)key : 0; // the word of a cheat has the real keys
		if (key == '1' || key == VK_NUMPAD1) c = '1'; // not in the original: "flymode1"
		if (key == '2' || key == VK_NUMPAD2) c = '2';
		if (m_phase == WM_PHASE_COOPSET || m_phase == WM_PHASE_PLAYERS) c = 0;
		if (c != 0 && IsCheatKey(c))
		{
			// If this letter is one of his own keys, it also does what it is there for. But in the middle of a word, only
			// Blupi's moves go on.
			bEnable = wParam != key && (m_posCheat == 0 || KeysIsMove(wParam));
			g_cheatTyped[m_posCheat++] = c;
			g_cheatTime = GetTickCount();
			for (i = 0; i < NBCHEAT; i++)
			{
				if (!IsCheatBegin(i, m_posCheat) || cheat_code[i][m_posCheat] != 0) continue;
				m_posCheat = 0;
				UseCheat(i);
				return TRUE;
			}
			if (!bEnable) return TRUE;
		}
		// original: 0x4244c8 (reset for every key that does not continue a cheat code)
		else m_posCheat = 0;
		if (m_phase == WM_PHASE_BYE) PostMessage(m_hWnd, WM_CLOSE, 0, 0);

		switch (wParam)
		{
		case VK_END:
			DemoRecStop();
			return TRUE;
		case VK_PRIOR: // not in the original, like the next one
		case VK_NEXT:
			if (m_phase != WM_PHASE_GAMER) break;
			SavePage((wParam == VK_PRIOR) ? -1 : 1);
			return TRUE;
		case VK_ESCAPE:
			if (m_bRunMovie)
			{
				StopMovie();
				m_pSound->SetSuspendSkip(1);
				return TRUE;
			}
			switch (m_phase)
			{
				case WM_PHASE_PLAY:
					// The original leaves the rooms with the doors at once, without this menu. WM_PHASE_QUITPLAY does that.
					ChangePhase(WM_PHASE_STOP);
					return TRUE;
				case WM_PHASE_GAMEREADp:
				case WM_PHASE_GAMEWRITE:
					ChangePhase(WM_PHASE_STOP);
					return TRUE;
				case WM_PHASE_SETUP:
				case WM_PHASE_NAMEGAMER:
				case WM_PHASE_CLEARGAMER:
				case WM_PHASE_GAMEREAD:
				case WM_PHASE_INFO:
				case WM_PHASE_LOSTMULTI:
				case WM_PHASE_GAME: // not in the original
				case WM_PHASE_LEVELS:
				case WM_PHASE_HUBS:
					ChangePhase(WM_PHASE_GAMER);
					return TRUE;
				case WM_PHASE_IMPORT: // not in the original
					ChangePhase(WM_PHASE_LEVELS);
					return TRUE;
				case WM_PHASE_COOPREAD:
					ChangePhase(WM_PHASE_COOP);
					return TRUE;
				case WM_PHASE_SETUPp:
				case WM_PHASE_HELP:
				case WM_PHASE_STOP:
				case WM_PHASE_CHEAT: // not in the original
					ChangePhase(WM_PHASE_PLAY);
					return TRUE;
				case WM_PHASE_PLAYTEST:
					ChangePhase(WM_PHASE_QUITPLAYTEST);
					return TRUE;
				case WM_PHASE_LOST:
				case WM_PHASE_LOSTDESIGN:
				case WM_PHASE_BUILD:
				case WM_PHASE_REGION:
				case WM_PHASE_REGIONFIRST: // not in the original
				case WM_PHASE_NAMEDESIGN:
				case WM_PHASE_MUSIC:
				case WM_PHASE_READDESIGN:
				case WM_PHASE_WRITEDESIGN:
					// BUG: changing from WM_PHASE_LOST to WM_PHASE_INFO lets the player warp
					ChangePhase(WM_PHASE_INFO);
					return TRUE;
				case WM_PHASE_GAMER:
					if (SaveDragStop()) return TRUE; // not in the original
					ChangePhase(WM_PHASE_INIT);
					return TRUE;
				case WM_PHASE_NETNAME: // not in the original
					ChangePhase((GetNetName() != NULL) ? WM_PHASE_SERVICE : WM_PHASE_DP_CANCELSERVICE);
					return TRUE;
				case WM_PHASE_NEWVERSION:
					ChangePhase(WM_PHASE_DP_CANCELSERVICE);
					return TRUE;
				case WM_PHASE_SESSION:
					ChangePhase(WM_PHASE_DP_CANCELSESSION);
					return TRUE;
				case WM_PHASE_MULTI:
					ChangePhase(WM_PHASE_DP_CANCELMULTI);
					return TRUE;
				case WM_PHASE_PORT: // not in the original
					ChangePhase(WM_PHASE_CANCELADDRESS);
					return TRUE;
				case WM_PHASE_COOP: // not in the original
					if (NoticeCloseResult()) return TRUE;
					ChangePhase(WM_PHASE_COOPLEAVE);
					return TRUE;
				case WM_PHASE_COOPSET:
					ChangePhase(WM_PHASE_COOP);
					return TRUE;
				case WM_PHASE_PLAYERS:
					return PlayersKey(FALSE);
				case WM_PHASE_RECORDS:
					return RecEscape();
				case WM_PHASE_BEST:
					return ChangePhase(WM_PHASE_RECORDS);
				case WM_PHASE_BYE:
					PostMessage(m_hWnd, WM_CLOSE, 0, 0);
					return FALSE;
				default:
					return TRUE;
			}
			break;
		case VK_RETURN:
			if (m_bRunMovie)
			{
				StopMovie();
				m_pSound->SetSuspendSkip(1);
				return TRUE;
			}
			switch (m_phase)
			{
			case WM_PHASE_PLAYTEST:
				ChangePhase(WM_PHASE_QUITPLAYTEST);
				return TRUE;
			case WM_PHASE_SETUP:
			case WM_PHASE_INIT:
			case WM_PHASE_LOSTMULTI:
				ChangePhase(WM_PHASE_GAMER);
				return TRUE;
			case WM_PHASE_NAMEGAMER:
				if (strcmp(m_name, m_textInput) != 0) CopyForget(m_gamer); // not in the original
				strcpy(m_name, m_textInput);
				ChangePhase(WM_PHASE_GAMER);
				return TRUE;
			case WM_PHASE_NETNAME: // not in the original
				ChangePhase(WM_PHASE_DONETNAME);
				return TRUE;
			case WM_PHASE_NEWVERSION:
				ChangePhase(WM_PHASE_SERVICE);
				return TRUE;
			case WM_PHASE_NAMEDESIGN:
				m_pDecor->SetMissionTitle(m_textInput);
				ChangePhase(WM_PHASE_INFO);
				return TRUE;
			case WM_PHASE_INFO:
			case WM_PHASE_STOP:
			case WM_PHASE_HELP:
			case WM_PHASE_SETUPp:
			case WM_PHASE_CHEAT: // not in the original
				ChangePhase(WM_PHASE_PLAY);
				return TRUE;
			case WM_PHASE_BUILD:
				if (JointIsHere()) return TRUE; // not in the original: this key is for the chat
			case WM_PHASE_LOSTDESIGN:
			case WM_PHASE_LOST:
				ChangePhase(WM_PHASE_INFO);
				return TRUE;
			case WM_PHASE_SESSION: // not in the original
				return SessionEnter();
			case WM_PHASE_MULTI:
				CoopSendChat(); // original: ChatSend
				return TRUE;
			case WM_PHASE_PORT: // not in the original
				ChangePhase(WM_PHASE_DOPORT);
				return TRUE;
			case WM_PHASE_COOP: // not in the original
				CoopSendChat();
				return TRUE;
			case WM_PHASE_COOPSET:
				ChangePhase(WM_PHASE_COOP);
				return TRUE;
			case WM_PHASE_PLAYERS:
				return PlayersKey(TRUE);
			case WM_PHASE_GAMEREAD:
			case WM_PHASE_GAMEREADp:
			case WM_PHASE_COOPREAD: // not in the original
				if (m_fileIndex >= 0 && CurrentRead(m_fileIndex))
				{
					ChangePhase(WM_PHASE_PLAY);
					
				}
				return TRUE;
			case WM_PHASE_GAMEWRITE:
				if (m_fileIndex >= 0 && CurrentWrite(m_fileIndex))
				{
					ChangePhase(WM_PHASE_PLAY);
					
				}
				return TRUE;
			default:
				return TRUE;
			}
		case VK_SHIFT:
			m_keyPress |= KEY_FIRE;
			break;
		case VK_CONTROL:
			m_keyPress |= KEY_JUMP;
			break;
		case VK_TAB: // not in the original
			if (m_phase == WM_PHASE_PLAY && !(lParam & 0x40000000) && CoopGetOption(COOPOPTION_WARP) && CoopIsPlaying())
			{
				m_pDecor->CoopWarp();
			}
			return TRUE;
		case VK_PAUSE:
			if (CoopIsOn()) // not in the original
			{
				CoopPause();
				return TRUE;
			}
			ChangePause(!m_pDecor->GetPause());
			return TRUE;  // original: 0x4248ef
		case VK_LEFT:
			m_keyPress |= KEY_LEFT;
			break;
		case VK_UP:
			m_keyPress |= KEY_UP;
			break;
		case VK_RIGHT:
			m_keyPress |= KEY_RIGHT;
			break;
		case VK_DOWN:
			m_keyPress |= KEY_DOWN;
			break;
		case VK_HOME:
			return TRUE;  // original: 0x425ae9
		case VK_SPACE:
			if (m_bRunMovie)
			{
				StopMovie();
				m_pSound->SetSuspendSkip(1);
				return TRUE;
			}
			m_keyPress |= KEY_FIRE;
			break;
		// original: 0x424955..0x424a0c (F1..F4 always return TRUE)
		case VK_F1:
			if (m_phase == WM_PHASE_PLAY)
			{
				ChangePhase(WM_PHASE_HELP);
			}
			return TRUE;
		case VK_F2:
			if (m_phase == WM_PHASE_PLAY)
			{
				ChangePhase(WM_PHASE_SETUPp);
			}
			return TRUE;
		case VK_F3:
			if (m_phase == WM_PHASE_PLAY && (!CoopIsPlaying() || CoopCanSave())) // original: without CoopIsPlaying, like the next one
			{
				ChangePhase(WM_PHASE_GAMEWRITE);
			}
			return TRUE;
		case VK_F4:
			if (m_phase == WM_PHASE_PLAY && (!CoopIsPlaying() || CoopCanSave()))
			{
				ChangePhase(WM_PHASE_GAMEREADp);
			}
			return TRUE;
		default:
			return FALSE;  // original: 0x425b2a
		}

		// original: 0x424af3 (no test of m_phase here)
		if (CoopIsPlaying() && m_phase != WM_PHASE_PLAY) return TRUE; // not in the original: he is in a menu
		m_pDecor->KeyChange(m_keyPress);
		DemoRecEvent();
		return TRUE;

		// Unknown Function
	case WM_KEYUP:
		wParam = KeysUp(wParam); // not in the original, like the next one
		EmoteKeyUp(wParam);
		BuildKeyUp(wParam);
		switch (wParam)
		{
		case VK_SHIFT:
		case VK_SPACE:
			m_keyPress &= ~KEY_FIRE;
			break;
		case VK_CONTROL:
			m_keyPress &= ~KEY_JUMP;
			break;
		case VK_LEFT:
			m_keyPress &= ~KEY_LEFT;
			break;
		case VK_UP:
			m_keyPress &= ~KEY_UP;
			break;
		case VK_RIGHT:
			m_keyPress &= ~KEY_RIGHT;
			break;
		case VK_DOWN:
			m_keyPress &= ~KEY_DOWN;
			break;
		default:
			return FALSE;  // original: 0x425b2a (jump table 0x425d50)
		}

		if (CoopIsPlaying() && m_phase != WM_PHASE_PLAY) return TRUE; // not in the original, like above
		m_pDecor->KeyChange(m_keyPress);
		DemoRecEvent();
		return TRUE;

	case WM_MBUTTONDOWN: // not in the original
	case WM_MBUTTONUP:
		if (SideMouse(message, pos, fwKeys)) return TRUE;
		if (m_phase == WM_PHASE_BUILD && BuildMouse(message, lParam, fwKeys)) return TRUE;
		break;

	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
		m_bMousePress = TRUE;
		if (m_phase == WM_PHASE_BUILD && !NpcEditIsOpen()) m_pDecor->UndoStroke(); // not in the original
		if (m_phase == WM_PHASE_COOP && NoticeIsOnResult(pos))
		{
			NoticeCloseResult();
			return TRUE;
		}
		MouseSprite(pos);
		if (SaveDrag(message, wParam, pos)) return TRUE; // not in the original, like the next one
		if (LevelsMouse(message, wParam, pos)) return TRUE;
		if (BuildHasMouse(message) && BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original
		if (message == WM_LBUTTONDOWN && SizePress(pos)) return TRUE; // not in the original, like the next one
		if (ItemsMouse(message, pos, fwKeys)) return TRUE;
		if (EventButtons(message, wParam, lParam)) return TRUE;
		if (HubsMouse(message, pos)) return TRUE; // not in the original
		if (m_phase == WM_PHASE_BUILD)
		{
			if (BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original
			if (BuildDown(pos, fwKeys)) return TRUE;
		}
		if (m_phase == WM_PHASE_PLAY ||
			m_phase == WM_PHASE_PLAYTEST)  // original: 0x424cf3
		{
			if (PlayDown(pos, fwKeys)) return TRUE;
		}
		break;
	case WM_MOUSEMOVE:
		if (m_mouseType == MOUSETYPEGRA)
		{
			if (m_bShowMouse)
			{
				// original: 0x424b33 (no ShowCursor call here)
				m_pPixmap->MouseShow(TRUE);  // montre sprite
				m_bShowMouse = FALSE;
			}
		}
		if (m_mouseType == MOUSETYPEWINPOS &&
			(pos.x != m_oldMousePos.x ||
				pos.y != m_oldMousePos.y))
		{
			m_oldMousePos = PictureToClient(pos);
			ClientToScreen(m_hWnd, &m_oldMousePos);
			SetCursorPos(m_oldMousePos.x, m_oldMousePos.y);  // (*)
		}
		m_oldMousePos = pos;

		MouseSprite(pos);
		if (SaveDrag(message, wParam, pos)) return TRUE; // not in the original, like the next one
		if (LevelsMouse(message, wParam, pos)) return TRUE;
		if (BuildHasMouse(message) && BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original, like the next one
		if (ItemsMouse(message, pos, fwKeys)) return TRUE;
		if (EventButtons(message, wParam, lParam))  return TRUE;
		if (m_phase == WM_PHASE_BUILD)
		{
			if (BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original
			if (BuildMove(pos, fwKeys))  return TRUE;
		}
		if (m_phase == WM_PHASE_PLAY ||
			m_phase == WM_PHASE_PLAYTEST)
		{
			if (PlayMove(pos, fwKeys))  return TRUE;
		}
		break;

	case WM_NCMOUSEMOVE:
		if (m_mouseType == MOUSETYPEGRA)
		{
			if (!m_bShowMouse)
			{
				m_pPixmap->MouseShow(FALSE);  // cache sprite
				m_bShowMouse = TRUE;
			}
		}
		break;

	case WM_LBUTTONUP:
	case WM_RBUTTONUP:
		m_bMousePress = FALSE;
		if (SaveDrag(message, wParam, pos)) return TRUE; // not in the original, like the next one
		if (LevelsMouse(message, wParam, pos)) return TRUE;
		if (ItemsMouse(message, pos, fwKeys)) return TRUE;
		if (BuildHasMouse(message) && BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original
		if (EventButtons(message, wParam, lParam))  return TRUE;
		if (HubsMouse(message, pos)) return TRUE; // not in the original, like the next one
		if (m_phase == WM_PHASE_GAME && pos.y >= YGAME && pos.y < YGAME + DYGAME) // not in the original
		{
			i = 0;
			if (pos.x >= XGAME1 && pos.x < XGAME1 + DXGAME) i = WM_GAME1;
			if (pos.x >= XGAME2 && pos.x < XGAME2 + DXGAME) i = WM_GAME2;
			if (i != 0)
			{
				m_pSound->PlayImage(SOUND_CLICK, pos);
				PostMessage(m_hWnd, i, 0, 0);
				return TRUE;
			}
		}
		if (m_phase == WM_PHASE_INIT && NoticeIsOnUpdate(pos))
		{
			m_pSound->PlayImage(SOUND_CLICK, pos);
			PostMessage(m_hWnd, WM_NEWVERSION, 0, 0);
			return TRUE;
		}
		if (m_phase == WM_PHASE_BUILD)
		{
			if (BuildMouse(message, lParam, fwKeys)) return TRUE; // not in the original
			if (BuildUp(pos, fwKeys))  return TRUE;
		}
		if (m_phase == WM_PHASE_PLAY ||
			m_phase == WM_PHASE_PLAYTEST)  // original: 0x424d9b
		{
			if (PlayUp(pos, fwKeys))  return TRUE;
		}
		if (m_phase == WM_PHASE_BYE)
		{
			PostMessage(m_hWnd, WM_CLOSE, 0, 0);
		}
		break;
	case WM_CHAR:
		if (TalkChar(wParam, lParam)) return TRUE; // not in the original, like the next one
		if (NpcEditChar(wParam)) return TRUE;
		if (BoxChar(wParam)) return TRUE;
		if (LevelsChar(wParam)) return TRUE;
		if (m_phase == WM_PHASE_NAMEGAMER ||
			m_phase == WM_PHASE_NETNAME ||
			m_phase == WM_PHASE_NAMEDESIGN ||
			m_phase == WM_PHASE_WRITEDESIGN ||
			m_phase == WM_PHASE_SESSION || // not in the original, like the next ones
			m_phase == WM_PHASE_PORT ||
			m_phase == WM_PHASE_COOP ||
			m_phase == WM_PHASE_MULTI)
		{
			return TreatTextInput(WM_CHAR, wParam, lParam);
		}
		break;
	case WM_PHASE_INTRO1: // these two only exist in this project (_INTRO)
	case WM_PHASE_INTRO2:
	case WM_PHASE_INIT:
	case WM_PHASE_PLAY:
	case WM_PHASE_BUILD:
	case WM_PHASE_NAMEGAMER:
	case WM_PHASE_CLEARGAMER:
	case WM_PHASE_INFO:
	case WM_PHASE_PLAYTEST:
	case WM_PHASE_SETUP:
	case WM_PHASE_MUSIC:
	case WM_PHASE_PLAYMOVIE:
	case WM_PHASE_WINMOVIE:
	case WM_PHASE_SETUPp:
	case WM_PHASE_REGION:
	case WM_PHASE_REGIONFIRST: // not in the original
	case WM_PHASE_CHEAT: // not in the original
	case WM_PHASE_GAMER:
	case WM_PHASE_WINMOVIEDESIGN:
	case WM_PHASE_WINMOVIEMULTI:
	case WM_PHASE_BYE:
	case WM_PHASE_NAMEDESIGN:
	case WM_PHASE_WRITEDESIGN:
	case WM_PHASE_READDESIGN:
	case WM_PHASE_CLEARDESIGN:
	case WM_PHASE_SERVICE:
	case WM_PHASE_DP_CANCELSERVICE:
	case WM_PHASE_SESSION:
	case WM_PHASE_DP_JOIN:
	case WM_PHASE_DP_CREATELOBBY:
	case WM_PHASE_DP_CANCELSESSION:
	case WM_PHASE_MULTI:
	case WM_PHASE_DP_STARTMULTI:
	case WM_PHASE_DP_CANCELMULTI:
	case WM_PHASE_DOADDRESS: // not in the original, like the next ones
	case WM_PHASE_CANCELADDRESS:
	case WM_PHASE_PORT:
	case WM_PHASE_DOPORT:
	case WM_PHASE_NETNAME:
	case WM_PHASE_DONETNAME:
	case WM_PHASE_COOPSTART:
	case WM_PHASE_COOPLEAVE:
	case WM_PHASE_COOPENTER:
	case WM_PHASE_COOP:
	case WM_PHASE_COOPSET:
	case WM_PHASE_PLAYERS:
	case WM_PHASE_COOPREAD:
	case WM_PHASE_RECORDS:
	case WM_PHASE_BEST:
	case WM_PHASE_LEVELS:
	case WM_PHASE_IMPORT:
	case WM_PHASE_MAPS:
	case WM_PHASE_KEYS:
	case WM_PHASE_STOP:
	case WM_PHASE_HELP:
	case WM_PHASE_GAMEWRITE:
	case WM_PHASE_GAMEREADp:
	case WM_PHASE_GAMEREAD:
	case WM_PHASE_QUITPLAY:
	case WM_PHASE_DOQUIT:
		if (ChangePhase(message))  return TRUE;
		break;
	case WM_PHASE_DOPLAY:
		m_bPrivate = FALSE;
		if (HasFirstGame() || HubsGetChosen(m_gamer) > 0) return ChangePhase(WM_PHASE_GAME); // not in the original, like the next one
		if (HubsHasAny(m_gamer)) // he can add it there
		{
			HubsBegin(FALSE);
			return ChangePhase(WM_PHASE_HUBS);
		}
		m_mission = 1;
		if (CheckWorld1())
		{
			return ChangePhase(WM_PHASE_PLAY);
		}
		else
		{
			m_tryInsertCount = 40;
			m_tryPhase = WM_PHASE_PLAY;
			return ChangePhase(WM_PHASE_INSERT);
		}
		break;
	case WM_GAME1: // not in the original
	case WM_GAME2:
		ChooseGame(message == WM_GAME1 ? GAME_FIRST : GAME_SECOND);
		if (m_bPrivate)
		{
			m_private = min(m_private, GetNbMissions());
			if (m_private == 100 && m_bBuildOfficialMissions && GetGame() == GAME_FIRST) m_private--;
			return ChangePhase(WM_PHASE_INFO);
		}
		m_mission = 1;
		return ChangePhase(WM_PHASE_PLAY);
	case WM_LOOK1:
	case WM_LOOK2:
		SetLook(message == WM_LOOK1 ? GAME_SECOND : GAME_FIRST);
		return ChangePhase(WM_PHASE_GAMER);
	case WM_NEWEST:
	case WM_NEWVERSION:
		NewVersionOpen(m_hWnd);
		m_demoTime = 0;
		return TRUE;
	case WM_DISCORD:
		DiscordOpen(m_hWnd);
		m_demoTime = 0;
		return TRUE;
	case WM_BUILDUNDO:
	case WM_BUILDREDO:
		if (m_phase == WM_PHASE_BUILD) BuildUndo(message == WM_BUILDREDO);
		return TRUE;
	case WM_BUILDAREA: // not in the original, like all of these
	case WM_BUILDPIECES:
	case WM_BUILDMAP:
	case WM_BUILDHELP:
	case WM_BUILDHERE:
	case WM_BUILDFREE:
	case WM_BUILDGRID:
	case WM_BUILDSTACK:
	case WM_BUILDPENCIL:
	case WM_BUILDFILL:
	case WM_BUILDSPEED:
	case WM_BUILDLOCK:
	case WM_BUILDLOOKS:
	case WM_BUILDPICK:
	case WM_BUILDTOOLS:
	case WM_BUILDOPTIONS:
	case WM_BUILDVERSIONS:
	case WM_BUILDCHECK:
	case WM_BUILDCOUNT:
	case WM_BUILDHUB:
	case WM_BUILDLAYERS:
	case WM_BUILDLINE:
	case WM_BUILDPLACE:
	case WM_BUILDALIGN:
	case WM_BUILDPICTURE:
	case WM_BUILDCORNER:
	case WM_BUILDSTATUS:
	case WM_BUILDTRACE:
	case WM_BUILDTOUR:
	case WM_BUILDAI:
	case WM_BUILDCOPY:
	case WM_BUILDCUT:
	case WM_BUILDMIRROR:
	case WM_BUILDTURN:
	case WM_BUILDERASE:
	case WM_BUILDKEEP:
	case WM_BUILDITEM1:
	case WM_BUILDITEM2:
	case WM_BUILDITEM3:
	case WM_BUILDITEM4:
	case WM_BUILDITEM5:
	case WM_BUILDITEM6:
	case WM_BUILDITEM7:
	case WM_BUILDITEM8:
		if (m_phase == WM_PHASE_BUILD) BuildButton(message);
		return TRUE;
	case WM_REGIONGAME:
		return ChangePhase(m_phase == WM_PHASE_REGION ? WM_PHASE_REGIONFIRST : WM_PHASE_REGION);
	case WM_PHASE_PRIVATE:
		m_bPrivate = true;
		// not in the original: the levels of which game?
		if (m_bBuildOfficialMissions && (HasFirstGame() || HubsGetChosen(m_gamer) > 0)) return ChangePhase(WM_PHASE_GAME);
		return ChangePhase(LevelsAreMine() ? WM_PHASE_LEVELS : WM_PHASE_INFO); // original: always the page of one level
		break;
	case WM_PHASE_DEMO: // original: begins with the first one
		DemoPlayStart();
		return FALSE;
		break;
	case WM_PHASE_DONAMEGAMER:
	case WM_PHASE_DOCLEARGAMER:
	case WM_PHASE_DONAMEDESIGN:
	case WM_PHASE_DOWRITEDESIGN:
	case WM_PHASE_DOREADDESIGN:
	case WM_PHASE_DOCLEARDESIGN:
		ChangeButtons(message);
		return FALSE;
	case WM_PREV:
		if (IsCoopLobby()) // not in the original
		{
			CoopButton(message);
			return TRUE;
		}
		i = (m_keyPress & KEY_JUMP) ? 10 : 1;
		if (m_phase == WM_PHASE_MULTI)
		{
			BattleStep(-i); // it comes back with COOPEVENT_LOBBY
			return TRUE;
		}

		if (m_bPrivate)
		{
			m_private = LevelsAreMine() ? LevelsNext(-i) : m_private - i;
			if (m_private < 1) m_private = 1;
			if (m_private == 100 && m_bBuildOfficialMissions && GetGame() == GAME_FIRST) m_private--; // see GetNbMissions

			return ChangePhase(WM_PHASE_INFO);
		}
		else
		{
			m_mission -= i;
			if (m_mission < 1) m_mission = 1;

			return ChangePhase(WM_PHASE_INFO);
		}
		break;
	case WM_NEXT:
		if (IsCoopLobby()) // not in the original
		{
			CoopButton(message);
			return TRUE;
		}
		i = (m_keyPress & KEY_JUMP) ? 10 : 1;
		if (m_phase == WM_PHASE_MULTI)
		{
			BattleStep(i); // it comes back with COOPEVENT_LOBBY
			return TRUE;
		}

		{
			// original: 0x4259dd (m_bBuildOfficialMissions only chooses the limit)
			int nbMax = GetNbMissions();

			if (m_bPrivate)
			{
				m_private = LevelsAreMine() ? LevelsNext(i) : m_private + i;
				if (m_private > nbMax) m_private = nbMax;
				if (m_private == 100 && m_bBuildOfficialMissions && GetGame() == GAME_FIRST) m_private++; // see GetNbMissions
			}
			else
			{
				m_mission += i;
				if (m_mission > nbMax) m_mission = nbMax;
			}
			return ChangePhase(WM_PHASE_INFO);
		}
	case WM_DECOR1:
		SetState(WM_DECOR1, 1);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR1);
		m_pDecor->SetIconLiftAndStuff(1, i);
		m_menuIndex = 0;
		m_menuDecor[0] = i;
		break;

	case WM_DECOR2:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 1);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR2);
		m_pDecor->SetIconLiftAndStuff(2, i);
		m_menuIndex = 1;
		m_menuDecor[1] = i;
		break;

	case WM_DECOR3:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 1);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR3);
		m_pDecor->SetIconLiftAndStuff(3, i);
		m_menuIndex = 2;
		m_menuDecor[2] = i;
		break;

	case WM_DECOR4:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 1);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR4);
		m_pDecor->SetIconLiftAndStuff(4, i);
		m_menuIndex = 3;
		m_menuDecor[3] = i;
		break;

	case WM_DECOR5:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 1);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR5);
		m_pDecor->SetIconLiftAndStuff(5, i);
		m_menuIndex = 4;
		m_menuDecor[4] = i;
		break;

	case WM_DECOR6:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 1);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR6);
		m_pDecor->SetIconLiftAndStuff(6, i);
		m_menuIndex = 5;
		m_menuDecor[5] = i;
		break;

	case WM_DECOR7:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 1);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR7);
		m_pDecor->SetIconLiftAndStuff(7, i);
		m_menuIndex = 6;
		m_menuDecor[6] = i;
		break;

	case WM_DECOR8:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 1);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR8);
		m_pDecor->SetIconLiftAndStuff(8, i);
		m_menuIndex = 7;
		m_menuDecor[7] = i;
		break;

	case WM_DECOR9:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 1);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR9);
		m_pDecor->SetIconLiftAndStuff(9, i);
		m_menuIndex = 8;
		m_menuDecor[8] = i;
		break;

	case WM_DECOR10:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 1);
		SetState(WM_DECOR11, 0);

		i = GetMenu(WM_DECOR10);
		m_pDecor->SetIconLiftAndStuff(10, i);
		m_menuIndex = 9;
		m_menuDecor[9] = i;
		break;

	case WM_DECOR11:
		SetState(WM_DECOR1, 0);
		SetState(WM_DECOR2, 0);
		SetState(WM_DECOR3, 0);
		SetState(WM_DECOR4, 0);
		SetState(WM_DECOR5, 0);
		SetState(WM_DECOR6, 0);
		SetState(WM_DECOR7, 0);
		SetState(WM_DECOR8, 0);
		SetState(WM_DECOR9, 0);
		SetState(WM_DECOR10, 0);
		SetState(WM_DECOR11, 1);

		i = GetMenuBlupi(); // original: GetMenu(WM_DECOR11)
		m_pDecor->SetIconLiftAndStuff(11, i);
		m_menuIndex = 10;
		m_menuDecor[10] = i; 
		break;

	case WM_DECOR12: // not in the original
		for (i = WM_DECOR1; i < WM_DECOR12; i++) SetState(i, 0);
		i = GetMenu(WM_DECOR12);
		m_pDecor->SetIconLiftAndStuff(12, i);
		m_menuIndex = MENUCUSTOM;
		m_menuDecor[MENUCUSTOM] = i;
		break;

	case WM_BUTTON0:
	case WM_BUTTON1:
	case WM_BUTTON2:
	case WM_BUTTON3:
	case WM_BUTTON4:
	case WM_BUTTON5:
	case WM_BUTTON6:
	case WM_BUTTON7:
	case WM_BUTTON8:
	case WM_BUTTON9:
	case WM_BUTTON10:
	case WM_BUTTON11:
	case WM_BUTTON12:
	case WM_BUTTON13:
	case WM_BUTTON14:
	case WM_BUTTON15:
	case WM_BUTTON16:
	case WM_BUTTON17:
	case WM_BUTTON18:
	case WM_BUTTON19:
	case WM_BUTTON20:
	case WM_BUTTON21:
	case WM_BUTTON22:
	case WM_BUTTON23:
	case WM_BUTTON24:
	case WM_BUTTON25:
	case WM_BUTTON26:
	case WM_BUTTON27:
	case WM_BUTTON28:
	case WM_BUTTON29:
	case WM_BUTTON30:
	case WM_BUTTON31:
	case WM_BUTTON32:
	case WM_BUTTON33:
	case WM_BUTTON34:
	case WM_BUTTON35:
	case WM_BUTTON36:
	case WM_BUTTON37:
	case WM_BUTTON38:
	case WM_BUTTON39:
	// original: 0x424ed7 (every message 0x4c8..0x4f9 goes to ChangeButtons)
	case WM_BUTTON39 + 1:
	case WM_DIMS1:
	case WM_DIMS2:
	case WM_DIMS3:
	case WM_DIMS4:
	case WM_DIMS4 + 1:
	case WM_DIMS4 + 2:
	case WM_DIMS4 + 3:
	case WM_DIMS4 + 4:
	case WM_DIMS4 + 5:
	case WM_CHEAT36: // not in the original, like the next ones
	case WM_CHEAT36 + 1:
	case WM_CHEAT36 + 2:
	case WM_CHEAT36 + 3:
	case WM_CHEAT36 + 4:
		ChangeButtons(message);
		break;
	case WM_MOVIE:
		StartMovie((char*)"movie\\essai.avi");
		ChangePhase(WM_PHASE_INIT);
		break;
	}

	return FALSE;
}

BOOL CEvent::LoadState(BOOL save)
{
	BOOL saveNum;
	CEvent* pEvent;

	saveNum = save;

	// not in the original
	int game = GetGame();
	ChooseGame(m_pDecor->GetSavedGame(m_gamer, save));

	if (m_pDecor->CurrentRead(m_gamer, save, (BOOL*)&pEvent, &save) == FALSE)
	{
		ChooseGame(game);
		return FALSE;
	}
	m_bPrivate = save;
	SetMission((int)pEvent);
	m_saveIndex = saveNum;
	return TRUE;
}

int CEvent::MousePosToSprite(POINT pos)
{
	int sprite;

	sprite = SPRITE_POINTER;

	if (m_phase != WM_PHASE_PLAY &&
		m_phase != WM_PHASE_PLAYTEST &&
		m_phase != WM_PHASE_BUILD &&
		m_phase != WM_PHASE_BYE &&
		!(m_phase == WM_PHASE_INIT && NoticeIsOnUpdate(pos)) && // not in the original, like the next two
		!LevelsIsOn(pos) &&
		!HubsIsOn(pos) &&
		SizeGetRow(pos) == -1 &&
		!(m_phase == WM_PHASE_COOP && NoticeIsOnResult(pos)) &&
		!MouseOnButton(pos))
	{
		sprite = SPRITE_ARROW;
	}
	if (m_bWaitMouse)
	{
		sprite = SPRITE_WAIT;
	}
	if (m_bHideMouse)
	{
		sprite = SPRITE_EMPTY;
	}
	if (m_bDisableMouse)
	{
		sprite = SPRITE_DISABLE;
	}

	return sprite;
}

void CEvent::MouseSprite(POINT pos)
{
	m_mouseSprite = MousePosToSprite(pos);

	m_pPixmap->SetMousePosSprite(pos, m_mouseSprite, m_bDemoPlay);
	ChangeSprite(m_mouseSprite);
}

void CEvent::WaitMouse(BOOL bWait)
{
	m_bWaitMouse = bWait;

	if ( bWait )
	{
		m_mouseSprite = SPRITE_WAIT;
	}
	else
	{
		m_mouseSprite = MousePosToSprite(GetMousePos());
	}
	m_pPixmap->SetMouseSprite(m_mouseSprite, m_bDemoPlay);
	ChangeSprite(m_mouseSprite);
}

void CEvent::HideMouse(BOOL bHide)
{
	m_bHideMouse = bHide;
	m_bDisableMouse = FALSE;

	if ( bHide )
	{
		m_mouseSprite = SPRITE_EMPTY;
	}
	else
	{
		m_mouseSprite = MousePosToSprite(GetMousePos());
	}
	m_pPixmap->SetMouseSprite(m_mouseSprite, m_bDemoPlay);
	ChangeSprite(m_mouseSprite);
}

void CEvent::DisableMouse(int bDisable)
{
	m_bDisableMouse = bDisable;

	if (bDisable)
	{
		m_mouseSprite = SPRITE_DISABLE;
	}
	else
	{
		m_mouseSprite = MousePosToSprite(GetMousePos());
	}
	m_pPixmap->SetMouseSprite(m_mouseSprite, m_bDemoPlay);
	ChangeSprite(m_mouseSprite);
}

BOOL CEvent::EventButtons(UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT		pos, test;
	int			i, lg, oldx, res;
	UINT uid;

	pos = ConvLongToPos(lParam);  // original: 0x41f7ee
	if (GetToolsZoom() != 1) // not in the original
	{
		pos = ViewToTools(pos);
		lParam = MAKELPARAM(pos.x, pos.y);
	}
	m_textToolTips[0] = 0;
	m_textToolTips2[0] = 0;
	oldx = m_posToolTips.x;
	m_posToolTips.x = -1;
	if (m_phase != WM_PHASE_PLAY && m_phase != WM_PHASE_PLAYTEST && table[m_index].buttons[0].message)
	{
		i = 0;
		while (table[m_index].buttons[i].message != 0)
		{
			res = m_buttons[i].GetToolTips(pos);
			if (res != -1)
			{
				if (res < 0)
				{
					LoadString(TX_NOTINDEMO, m_textToolTips2, 100);
					res = -res;
					pos.y -= 12;
				}
				LoadString(res, m_textToolTips, 100);
				lg = GetTextWidth(m_textToolTips);
				if (CustomIsName(res)) // not in the original: what it is for
				{
					LoadString(res + 1, m_textToolTips2, 100);
					lg = max(lg, GetTextWidth(m_textToolTips2));
					if (pos.y > GetToolsDim().y - 14 - 20 - 14) pos.y = GetToolsDim().y - 14 - 20 - 14;
				}
				pos.x += 10;
				pos.y += 20;
				if (pos.x > GetToolsDim().x - lg) pos.x = GetToolsDim().x - lg;
				if (pos.y > GetToolsDim().y - 14) pos.y = GetToolsDim().y - 14;
				m_posToolTips = pos;
				break;
			}
			i++;
		}
	}
	i = 0;
	while (table[m_index].buttons[i].message != 0)
	{
		if (m_buttons[i].TreatEvent(message, wParam, lParam)) return TRUE;
		i++;
	}
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		if (m_menu.TreatEvent(message, wParam, lParam)) return TRUE;
	}
	return FALSE;
}

// Not in the original. After a click, the mouse is still on the button, but its text can be another one now.

void CEvent::LobbyTip()
{
	int		i, text;

	if (m_textToolTips[0] == 0) return;
	for (i = 0; table[m_index].buttons[i].message != 0; i++)
	{
		text = m_buttons[i].GetToolTips(GetMousePos());
		if (text < 0) continue;
		LoadString(text, m_textToolTips, 100);
		return;
	}
	m_textToolTips[0] = m_textToolTips2[0] = 0; // this button isn't there any more
	m_posToolTips.x = -1;
}

BOOL CEvent::MouseOnButton(POINT pos)
{
	int 	i;

	if (m_phase == WM_PHASE_BUILD && (SideHasMouse(pos) || ViewHasMouse(pos) || PileHasMouse(pos))) return TRUE; // not in the original, like the next one
	pos = ViewToTools(pos);
	i = 0;
	while ( table[m_index].buttons[i].message != 0 )
	{
		if ( m_buttons[i].MouseOnButton(pos) ) return TRUE;
		i ++;
	}

	return FALSE;
}

int CEvent::SearchPhase(UINT phase)
{
	int		i = 0;

	if (phase == WM_PHASE_KEYSp) phase = WM_PHASE_KEYS; // not in the original: it is the same page
	while (table[i].phase != 0)
	{
		if (table[i].phase == phase) return i;
		i++;
	}

	return -1;
}

int CEvent::GetWorld()
{
	if (HubGameIsOn()) return g_hubGame.level; // not in the original
	if (m_bPrivate) return m_private;
	if (m_bMulti)	return m_multi+200;
	else			return m_mission;
}

BOOL CEvent::IsPrivate()
{
	return m_bPrivate;
}

BOOL CEvent::IsMulti()
{
	return m_bMulti;
}

// Not in the original: is a demo played or recorded?

BOOL CEvent::IsDemo()
{
	return m_bDemoPlay || m_bDemoRec;
}

// Not in the original: is the level on the page of the editor one for battles?

BOOL CEvent::IsBattleInfo()
{
	return m_bPrivate && (m_bBuildOfficialMissions ? IsBattleWorld(GetWorld()) : m_pDecor->IsBattleLevel());
}

// Not in the original: which level is recorded, see solo.h. All levels until the player comes back to the list of the saves
// are one game. Those from the editor too, as long as he only looks at its page between them.

void CEvent::SoloPhase(UINT oldPhase)
{
	static const UINT	behind[] = { WM_PHASE_STOP, WM_PHASE_HELP, WM_PHASE_SETUPp, WM_PHASE_KEYSp, WM_PHASE_CHEAT, WM_PHASE_PLAYERS, WM_PHASE_GAMEREAD, WM_PHASE_GAMEREADp, WM_PHASE_GAMEWRITE };
	static const UINT	between[] = { WM_PHASE_PLAYMOVIE, WM_PHASE_WINMOVIE, WM_PHASE_WINMOVIEDESIGN, WM_PHASE_WIN, WM_PHASE_WINDESIGN, WM_PHASE_LOST, WM_PHASE_LOSTDESIGN, WM_PHASE_INFO, WM_PHASE_INSERT };
	int		i;
	BOOL	bGoes = FALSE;

	if (RecIsShown()) return;
	for (i = 0; i < sizeof(behind) / sizeof(behind[0]); i++)
	{
		if (m_phase == behind[i]) return; // the level is still there
		if (oldPhase == behind[i]) bGoes = TRUE;
	}
	if (m_phase == WM_PHASE_PLAY && !CoopIsOn() && !m_bMulti && !IsDemo())
	{
		if (!bGoes) SoloNew(HubGameIsOn() ? g_hubGame.owner : m_gamer, m_name, FALSE);
		return;
	}
	for (i = 0; i < sizeof(between) / sizeof(between[0]) && m_phase != between[i]; i++);
	SoloLeave(i == sizeof(between) / sizeof(between[0]));
}

int CEvent::GetWorldGroup()
{
	if (m_mission % 10 != 0 && m_mission != GetLastWorld()) // original: 99, the last level of the first game
	{
		m_mission = (m_mission / 10) * 10;
		return -(m_mission >> 31);
	}
	m_mission = 1;
	return m_mission / 10;
}

void CEvent::SetMission(int index)
{
	if (m_bPrivate) m_private = index;
	else if (m_bMulti) m_multi = index;
	else m_mission = index;
}

UINT CEvent::GetPhase()
{
	return m_phase;
}

void CEvent::TryInsert()
{
	if ( m_tryInsertCount == 0 )
	{
		// original: 0x42176d
		if ( CheckWorld1() )
		{
			ChangePhase(m_tryPhase);
		}
		else
		{
			m_tryInsertCount = 40;
		}
	}
	else
	{
		m_tryInsertCount --;
	}
}

// The small picture of the saved game that is chosen. The level that is played is in a file in the meantime.

void CEvent::ReadAll()
{
	int mission, game = GetGame();
	BOOL bPrivate;

	g_bSavedMap = FALSE;
	if (m_fileIndex < 0 || !m_bNamesExist[m_fileIndex]) return;
	if (CoopIsOn()) // not in the original
	{
		g_bSavedMap = CoopReadAll();
		return;
	}
	if (!m_pDecor->CurrentWrite(m_gamer, 999)) return;

	// Not in the original, like StateHold and StateRelease: it can be a level of the other game. Not with ChooseGame, which
	// also changes how far the player is in both of them.
	m_pDecor->StateHold();
	SetGame(m_pDecor->GetSavedGame(m_gamer, m_fileIndex));
	if (m_pDecor->CurrentRead(m_gamer, m_fileIndex, &mission, &bPrivate))
	{
		m_pDecor->DrawMap(FALSE, -1);
		g_bSavedMap = TRUE;
	}
	SetGame(game);
	m_pDecor->CurrentRead(m_gamer, 999, &mission, &bPrivate);
	m_pDecor->StateRelease();
}

BOOL CEvent::CurrentWrite(int rank)
{
	char str[100];

	if (CoopIsOn()) // not in the original: at the end of the next step
	{
		if (!CoopCanSave()) return FALSE;
		CoopSaveAsk(m_gamer, rank);
		g_coopIndex = rank;
		return TRUE;
	}
	if (!m_pDecor->CurrentWrite(m_gamer, rank)) return FALSE;

	LoadString(TX_GAMESAVED, str, 100);
	m_pDecor->NotifPush(str);
	m_saveIndex = rank;
	return TRUE;
}

// Very rough code, needs improvement

BOOL CEvent::ChangePhase(UINT phase)
{
	int	  i, mission;
	char  str[MAX_PATH];
	char  text[100];
	char  res[100];
	BOOL  bEnable;

	if (m_phase == WM_PHASE_BUILD && phase != WM_PHASE_BUILD) NpcEditLeave(); // not in the original
	text[0] = 0;

	sprintf(str, "CEvent::ChangePhase [Begin] --- %d\r\n", phase - WM_USER);
	OutputNetDebug(str);
	if (m_phase == WM_PHASE_BUILD) TourEnd(); // not in the original: the player gets his level back, before it is written

	// Not in the original: the page with the keys goes back to the page it was opened from. There are two
	// pages of settings, and one of them is for the level.
	if (phase == WM_PHASE_KEYS && m_phase == WM_PHASE_SETUPp) phase = WM_PHASE_KEYSp;
	if (phase == WM_PHASE_SETUP && m_phase == WM_PHASE_KEYSp) phase = WM_PHASE_SETUPp;

	// The same for the recorded games.
	static UINT recordsFrom = WM_PHASE_SESSION;
	if (phase == WM_PHASE_RECORDS && (m_phase == WM_PHASE_GAMER || m_phase == WM_PHASE_SESSION)) recordsFrom = m_phase;
	if (phase == WM_PHASE_SESSION && m_phase == WM_PHASE_RECORDS) phase = recordsFrom;

	// Not in the original: the title screen has the button for several players too. If there is a newer version of
	// the program, the player hears about it first. Without a name for the others, he must type one then.
	static BOOL bNetFromTitle = FALSE;
	if (m_phase == WM_PHASE_NETNAME && NetNameIsExport() && (phase == WM_PHASE_SERVICE || phase == WM_PHASE_DP_CANCELSERVICE))
	{
		phase = (GetNetName() != NULL) ? WM_PHASE_WRITEDESIGN : WM_PHASE_INFO;
	}
	if (phase == WM_PHASE_DONETNAME)
	{
		if (!SetNetName()) return FALSE;
		phase = NetNameIsExport() ? WM_PHASE_WRITEDESIGN : WM_PHASE_SERVICE;
	}
	if (phase == WM_PHASE_WRITEDESIGN && m_phase == WM_PHASE_INFO && MakerIsMine() && GetNetName() == NULL) phase = WM_PHASE_NETNAME;
	if (phase == WM_PHASE_SERVICE && (m_phase == WM_PHASE_INIT || m_phase == WM_PHASE_GAMER || m_phase == WM_PHASE_NEWVERSION))
	{
		if (m_phase != WM_PHASE_NEWVERSION)
		{
			bNetFromTitle = (m_phase == WM_PHASE_INIT);
			if (NewVersionGet() != NULL) phase = WM_PHASE_NEWVERSION;
		}
		if (phase == WM_PHASE_SERVICE && GetNetName() == NULL) phase = WM_PHASE_NETNAME;
		m_pNetwork->SetError(LINKEND_NONE);
	}
	if (phase == WM_PHASE_NETNAME && m_phase != WM_PHASE_NETNAME) NetNameSetExport(m_phase == WM_PHASE_INFO || m_phase == WM_PHASE_WRITEDESIGN);
	if (phase == WM_PHASE_SERVICE) phase = WM_PHASE_SESSION; // original: a page to choose the kind of connection

	// Not in the original: the backgrounds of both games are on two screens.
	if (phase == WM_PHASE_REGION && m_phase == WM_PHASE_INFO &&
		m_pDecor->GetRegion() >= REGION_FIRST && HasFirstGame()) phase = WM_PHASE_REGIONFIRST;

	if (m_phase == WM_PHASE_MAPS) MapsStop(); // not in the original

	// not in the original: on the page of all own levels, first out of the folder
	if (phase == WM_PHASE_GAMER && m_phase == WM_PHASE_LEVELS && LevelsBack()) return TRUE;
	if (phase == WM_PHASE_GAMER && m_phase == WM_PHASE_HUBS && HubsBack()) return TRUE;

	// not in the original: this saved game also has hubs of the player
	if (phase == WM_PHASE_GAME && !CoopIsOn() && HubsGetChosen(m_gamer) > 0)
	{
		HubsBegin(FALSE);
		phase = WM_PHASE_HUBS;
	}

	// not in the original: from the page of one of his own levels, back to that of all
	if (phase == WM_PHASE_GAMER && m_phase == WM_PHASE_INFO && LevelsAreMine()) phase = WM_PHASE_LEVELS;

	// not in the original: they have finished the game together
	if (m_phase == WM_PHASE_WIN && CoopIsOn()) phase = GetLobbyPhase();

	// not in the original: after a battle, they are still together
	if (phase == WM_PHASE_GAMER && (m_phase == WM_PHASE_LOSTMULTI || m_phase == WM_PHASE_WINMULTI) && CoopIsOn()) phase = GetLobbyPhase();

#if BYE_SCREEN
	if (phase == WM_PHASE_DOQUIT)
#else
	if (phase == WM_PHASE_BYE)
#endif
	{
		PostMessage(m_hWnd, WM_CLOSE, 0, 0);
		return TRUE;
	}
	m_pDecor->SetDemoPlay(m_bDemoPlay);
	if (m_mouseType == MOUSETYPEGRA && m_bFullScreen)
	{
		m_bShowMouse = FALSE;
	}
	if (m_phase == WM_PHASE_BUILD) BuildLeave(); // not in the original
	if (JointPhase(&phase)) return TRUE; // not in the original, like the next one
	HubPhase(&phase);
	if (phase == WM_PHASE_QUITPLAYTEST)
	{
		m_pDecor->Read(m_gamer, TESTCUSTOM, TRUE);
		phase = WM_PHASE_BUILD;
	}

	if (!m_bDemoPlay &&
		(phase != WM_PHASE_PLAY || m_phase == WM_PHASE_PLAY) &&
		phase != WM_PHASE_STOP &&
		phase != WM_PHASE_SETUPp && // original: 0x41fd38 tests 0x605
		phase != WM_PHASE_KEYSp && // not in the original
		phase != WM_PHASE_HELP &&
		phase != WM_PHASE_CHEAT && // not in the original
		phase != WM_PHASE_PLAYERS &&
		phase != WM_PHASE_GAMEREAD &&
		phase != WM_PHASE_GAMEREADp &&
		phase != WM_PHASE_GAMEWRITE)
	{
		m_pSound->StopMusic();
	}

	m_textToolTips[0] = 0;
	m_posToolTips.x = -1;
	m_pDecor->ChangePause(FALSE);
	m_bHili = FALSE;
	m_introTime = 0;
	//m_bMousePress = FALSE;
	m_bInfoHelp = FALSE;

	if (m_bMulti &&
		phase != WM_PHASE_PLAY &&
		phase != WM_PHASE_QUITPLAY &&
		phase != WM_PHASE_STOP &&
		phase != WM_PHASE_SETUPp &&
		phase != WM_PHASE_KEYSp && // not in the original
		phase != WM_PHASE_HELP &&
		phase != WM_PHASE_CHEAT && // not in the original
		phase != WM_PHASE_PLAYERS &&
		phase != WM_PHASE_GAMEREAD &&
		phase != WM_PHASE_GAMEREADp &&
		phase != WM_PHASE_GAMEWRITE)
	{
		m_bMulti = FALSE; // original: also m_pNetwork->Close()
		m_pDecor->SetMulti(FALSE);
		m_pDecor->SetTeam(0); // not in the original: the levels for one player don't have the bombs of this team
	}

	if (phase == WM_PHASE_INIT)
	{
		NewVersionCheck(); // not in the original
		m_demoTime = 0;
	}
	// original: 0x41fe3a DemoRecStop for every phase except WM_PHASE_PLAY
	if (phase != WM_PHASE_PLAY)
	{
		DemoRecStop();
	}
	switch (phase)
	{
	case WM_PHASE_PLAY:
		if (!m_bDemoPlay && GetWorld() >= 300 && GetWorld() < 320 && !LevelsAreMine() && !CoopIsOn()) // original: without the last two
		{
			DemoRecStart();
		}
		break;
	case WM_PHASE_QUITPLAY:
		if (CoopIsBattle()) // not in the original, see below
		{
			CoopOut((CoopGetNbFighter() < 2 && !CoopIsWatching()) ? COOPOUT_WON : COOPOUT_LEFT);
			return ChangePhase(WM_PHASE_MULTI);
		}
		if (CoopIsPlaying()) // not in the original
		{
			if (!CoopIsHost()) return CoopLeave();
			if (CoopIsHub() && (HubGameIsCoop() ? !HubGameIsRoot() : m_mission != COOP_HUB)) CoopBack(); // like with one player
			else CoopStop(); // back to the lobby, with all the others
			return TRUE;
		}
		if (m_bPrivate && !m_bMulti)
		{
			return ChangePhase(WM_PHASE_INFO);
		}
		else // original: 0x41fed9 also has the end of a battle here, and leaves the game
		{
			if (m_mission == 1)
				return ChangePhase(WM_PHASE_GAMER);
			else if (m_mission == GetLastWorld() || m_mission % 10 == 0) // original: 99, see GetWorldGroup
				SetMission(1);
			else
				SetMission(10 * (m_mission / 10));
			m_phase = WM_PHASE_PLAY;
			return ChangePhase(WM_PHASE_PLAY);
		}
		break;
	case WM_PHASE_DP_CANCELSERVICE:
		if (bNetFromTitle) // not in the original
		{
			KeepInfo();
			ReadInfo(m_gamer); // like in WM_PHASE_GAMER: a game with others has changed the doors in memory
			return ChangePhase(WM_PHASE_INIT);
		}
		return ChangePhase(WM_PHASE_GAMER);
	case WM_PHASE_DP_JOIN:
		// original: waits for the host here, and goes on to WM_PHASE_MULTI. See SessionStep.
		return m_pNetwork->JoinSession(m_fileIndex, GetNetName());
	case WM_PHASE_DOADDRESS: // not in the original
		return AddressJoin();
	case WM_PHASE_CANCELADDRESS:
		return ChangePhase(WM_PHASE_SESSION);
	case WM_PHASE_DOPORT:
		return PortSet();
	case WM_PHASE_COOPSTART:
		return CoopBegin();
	case WM_PHASE_COOPENTER:
		CoopEnter(); // COOPEVENT_LEVEL comes next
		return TRUE;
	case WM_PHASE_COOPLEAVE:
		return CoopLeave();
	case WM_PHASE_DP_CREATELOBBY:
		return GameCreate(); // original: WM_PHASE_CREATE, to type a name for it
	case WM_PHASE_DP_CANCELSESSION:
		if (m_pNetwork->IsOpen()) // not in the original: only stops waiting for the host
		{
			m_pNetwork->Close();
			return TRUE;
		}
		m_pNetwork->FreeSessionList();
		return ChangePhase(WM_PHASE_DP_CANCELSERVICE); // original: WM_PHASE_SERVICE
	case WM_PHASE_DP_STARTMULTI:
		return BattleBegin(); // COOPEVENT_LEVEL comes next, for everybody
	case WM_PHASE_DP_CANCELMULTI:
		return CoopLeave();
	default:
		break;
	}

	if (SearchPhase(phase) < 0)
	{
		return FALSE;
	}
	m_pPixmap->MouseInvalidate();
	HideMouse(FALSE);
	WaitMouse(TRUE);

	if (phase == WM_PHASE_GAMER || phase == WM_PHASE_PLAY)
	{
		OutputNetDebug("CEvent::ChangePhase [WriteInfo]\r\n");
		if (phase == WM_PHASE_PLAY && !m_bDemoPlay && !CoopIsOn())
		{
			WriteInfo(m_gamer);
			if (!RecIsShown()) SetSetting(SET_LASTSAVE, m_gamer); // not in the original
		}
		else KeepInfo(); // original: WriteInfo, so a save was made as soon as somebody had looked at the list
	}
	if (phase == WM_PHASE_INFO && (m_phase == WM_PHASE_GAMER || m_phase == WM_PHASE_LEVELS || m_phase == WM_PHASE_GAME || m_phase == WM_PHASE_HUBS) && !CoopIsOn()) WriteInfo(m_gamer); // he makes levels in it

	int oldPhase = m_phase;
	if (oldPhase == WM_PHASE_BUILD) m_pDecor->UndoClose(); // not in the original
	if ((oldPhase == WM_PHASE_BUILD && phase == WM_PHASE_INFO) ||
		oldPhase == WM_PHASE_REGION ||
		oldPhase == WM_PHASE_REGIONFIRST ||
		oldPhase == WM_PHASE_NAMEDESIGN ||
		oldPhase == WM_PHASE_MUSIC)
	{
		SizeReady(); // not in the original
		BuildSave(); // original: m_pDecor->Write(m_gamer, GetWorld(), !m_bBuildOfficialMissions)
	}
	
	m_phase = phase;
	DropAccept(); // not in the original, like the next one
	SoloPhase(oldPhase);
	m_index = SearchPhase(phase);
	if (table[m_index].bLocked && !CheckWorld1())
	{
		m_tryInsertCount = 40;
		m_tryPhase = m_phase;
		return ChangePhase(WM_PHASE_INSERT);
	}

	if (table[m_index].backName[0] != '\0')
	{
		strcpy(str, table[m_index].backName);
		if (str[0] != '\0')
		{
			if (table[m_index].bCDrom)
			{
				AddCDPath(str);
			}
			if (!m_pPixmap->CacheBack(str))
			{
				OutputNetDebug("CEvent::ChangePhase [Cache error]\r\n");
				WaitMouse(FALSE);
				m_tryInsertCount = 40;
				m_tryPhase = m_phase;
				return ChangePhase(WM_PHASE_INSERT);
			}
		}
	}

	if (m_phase == WM_PHASE_PLAY && (!m_bPrivate || CoopIsPlaying() || HubGameIsOn()) && // original: without the last two
		oldPhase != WM_PHASE_SETUPp &&
		oldPhase != WM_PHASE_KEYSp && // not in the original
		oldPhase != WM_PHASE_HELP &&
		oldPhase != WM_PHASE_CHEAT && // not in the original
		oldPhase != WM_PHASE_PLAYERS &&
		oldPhase != WM_PHASE_GAMEREAD &&
		oldPhase != WM_PHASE_GAMEREADp &&
		oldPhase != WM_PHASE_GAMEWRITE &&
		oldPhase != WM_PHASE_STOP)
	{
		sprintf(str, "CEvent::ChangePhase [Read] %d, %d\r\n", m_gamer, GetWorld());
		OutputNetDebug(str);

		if (HubGameIsOn() ? !HubRead() : !m_pDecor->Read(m_gamer, GetWorld(), FALSE))
		{
			OutputNetDebug("CEvent::ChangePhase [Read error]\r\n");
			m_tryInsertCount = 40;
			m_tryPhase = m_phase;
			return ChangePhase(WM_PHASE_INSERT);
		}
		m_pDecor->DrawMap(TRUE, -1);
	}

	if (m_phase == WM_PHASE_INFO && m_bPrivate)
	{
		// not in the original: with xmission, the editor also has the levels of the game, and the save keeps which one it was
		if (m_private > GetNbMissions() || (!m_bBuildOfficialMissions && !ISCUSTOM(m_private))) m_private = 1;
		m_bDrawMap = m_pDecor->Read(m_gamer, GetWorld(), !m_bBuildOfficialMissions);
		if (m_bDrawMap)
		{
			m_pDecor->DrawMap(TRUE, -1);
		}
	
	}

	if ((m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST) &&
		oldPhase != WM_PHASE_SETUPp &&
		oldPhase != WM_PHASE_KEYSp && // not in the original
		oldPhase != WM_PHASE_HELP &&
		oldPhase != WM_PHASE_CHEAT && // not in the original
		oldPhase != WM_PHASE_PLAYERS &&
		oldPhase != WM_PHASE_GAMEREAD &&
		oldPhase != WM_PHASE_GAMEREADp &&
		oldPhase != WM_PHASE_GAMEWRITE &&
		oldPhase != WM_PHASE_STOP)
	{
		if (CoopIsPlaying()) m_pDecor->HubEnter(CoopIsOwnHub(), 0, CoopGetDoors()); // not in the original
		else m_pDecor->HubEnter(HubGameIsOn() && m_phase == WM_PHASE_PLAY, g_hubGame.from);
		m_pDecor->AdaptDoors(m_bPrivate, GetWorld());
	}

	if (m_phase == WM_PHASE_TESTCD)
	{
		if (m_pDecor->Read(1, 1, FALSE))
		{
			return ChangePhase(WM_PHASE_INIT);
		}
		else
		{
			m_tryInsertCount = 40;
			m_tryPhase = m_phase;
			return ChangePhase(WM_PHASE_INSERT);
		}
	}

	if (m_phase == WM_PHASE_PLAYTEST)
	{
		if (!JointIsHere() && !BuildIsSaved()) BuildSave(); // not in the original
		if (!JointIsHere()) m_pDecor->Write(m_gamer, TESTCUSTOM, TRUE); // original: always
		g_bTestSaved = JointIsHere() || BuildIsSaved();
		m_pDecor->PlayPlaces(); // not in the original
		m_pDecor->PlayPrepare(TRUE);
	}

	if (m_phase == WM_PHASE_PLAY &&
		oldPhase != WM_PHASE_SETUPp &&
		oldPhase != WM_PHASE_KEYSp && // not in the original
		oldPhase != WM_PHASE_HELP &&
		oldPhase != WM_PHASE_CHEAT && // not in the original
		oldPhase != WM_PHASE_PLAYERS &&
		oldPhase != WM_PHASE_GAMEREAD &&
		oldPhase != WM_PHASE_GAMEREADp &&
		oldPhase != WM_PHASE_GAMEWRITE &&
		oldPhase != WM_PHASE_STOP)
	{
		if (HubGameIsOn()) // not in the original
		{
			m_pDecor->PlayPrepare(FALSE);
			m_pDecor->SetNbVies(HubGameGetLives());
			HubTell();
		}
		else if ((m_bPrivate && !CoopIsPlaying()) || m_bMulti) // original: without CoopIsPlaying
		{
			m_pDecor->PlayPrepare(TRUE);
		}
		else
		{
			m_pDecor->PlayPrepare(FALSE);
			m_pDecor->SetNbVies(CoopIsPlaying() ? LivesBegin() : m_nbVies); // original: m_nbVies
		}
	}

	if (m_phase == WM_PHASE_BUILD)
	{
		m_pDecor->BuildPrepare();
	}

	CreateButtons();
	m_96b4 = 0;
	m_menu.Delete();
	if (m_phase == WM_PHASE_BUILD)
	{
		
		if (m_menuIndex == MENUCUSTOM && !BuildHasCustom()) m_menuIndex = 0; // not in the original
		SetMenu(WM_DECOR12, m_menuDecor[MENUCUSTOM]);
		SetState(m_menuIndex + WM_DECOR1, 1);
		SetMenu(WM_DECOR1, m_menuDecor[0]);
		SetMenu(WM_DECOR2, m_menuDecor[1]);
		SetMenu(WM_DECOR3, m_menuDecor[2]);
		SetMenu(WM_DECOR4, m_menuDecor[3]);
		SetMenu(WM_DECOR5, m_menuDecor[4]);
		SetMenu(WM_DECOR6, m_menuDecor[5]);
		SetMenu(WM_DECOR7, m_menuDecor[6]);
		SetMenu(WM_DECOR8, m_menuDecor[7]);
		SetMenu(WM_DECOR9, m_menuDecor[8]);
		SetMenu(WM_DECOR10, m_menuDecor[9]);
		SetMenuBlupi(m_menuDecor[10]); // original: SetMenu(WM_DECOR11...
		for (int i = 0; i < sizeof(m_menuDecor) / sizeof(m_menuDecor[0]); i++) // not in the original: the last level had more items
		{
			CButton* pButton = BuildGetButton(WM_DECOR1 + i);
			if (pButton != NULL && GetMenu(WM_DECOR1 + i) >= max(pButton->GetNbMenu(), 1)) SetMenu(WM_DECOR1 + i, 0);
		}
		if (BuildFindMenu(MENUCUSTOM, GetMenu(WM_DECOR12)) == -1) SetMenu(WM_DECOR12, 0);
		m_pDecor->SetIconLiftAndStuff(m_menuIndex + 1, GetMenu(m_menuIndex + WM_DECOR1));
		BuildEnter(); // not in the original, like the next ones
		m_pDecor->UndoOpen(BuildGetLevel()); // not in the original, like the next ones
		BuildSaved();
		if (oldPhase == WM_PHASE_PLAYTEST && !g_bTestSaved) BuildTouch(); // that was not possible before the test, so it tries again
		BuildButtons();
	}
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST || m_phase == WM_PHASE_BUILD)
	{
		OutputNetDebug("CEvent::ChangePhase [LoadImages]\r\n");
		m_pDecor->LoadImages();
	}
	if (m_phase == WM_PHASE_INFO)
	{
#if _DEMO || _VALUE
		SetDemo(WM_PHASE_REGION, TRUE);
		SetDemo(WM_PHASE_NAMEDESIGN, TRUE);
		SetDemo(WM_PHASE_MUSIC, TRUE);
		SetDemo(WM_PREV, TRUE);
		SetDemo(WM_NEXT, TRUE);
		SetHide(WM_PHASE_BUILD, FALSE);
		SetDemo(WM_PHASE_WRITEDESIGN, TRUE);
		SetDemo(WM_PHASE_READDESIGN, TRUE);
#else
		// original: 0x420825
		bEnable = TRUE;
		if (GetWorld() == 1)
		{
			bEnable = FALSE;
		}
		SetEnable(WM_PREV, bEnable);
		bEnable = TRUE;
		if (!m_bBuildOfficialMissions && GetWorld() >= GetNbMissions()) // original: 20
		{
			bEnable = FALSE;
		}
		if (m_bBuildOfficialMissions && GetWorld() >= GetNbMissions()) // original: 320
		{
			bEnable = FALSE;
		}
		SetEnable(WM_NEXT, bEnable);
		if (LevelsAreMine()) // not in the original: only those of the same folder
		{
			SetEnable(WM_PREV, LevelsNext(-1) != m_private);
			SetEnable(WM_NEXT, LevelsNext(1) != m_private);
		}
		SetHide(WM_PHASE_BUILD, FALSE);
		SetEnable(WM_PHASE_WRITEDESIGN, m_bDrawMap);
		SetEnable(WM_PHASE_READDESIGN, !m_bDrawMap);
		SetEnable(WM_PHASE_MAPS, m_bDrawMap); // not in the original
#endif
		SetEnable(WM_PHASE_CLEARDESIGN, m_bDrawMap);
		SetEnable(WM_PHASE_PLAYMOVIE, m_bDrawMap);

		// not in the original: the levels of the games are what their number says
		SetHide(WM_BATTLELEVEL, m_bBuildOfficialMissions);
		SetState(WM_BATTLELEVEL, IsBattleInfo());
		SetTip(WM_BATTLELEVEL, IsBattleInfo() ? TX_BUTTON_TONORMAL : TX_BUTTON_TOBATTLE);
		SetTip(WM_PHASE_PLAYMOVIE, IsBattleInfo() ? TX_BUTTON_TRYBATTLE : TX_BUTTON_PLAYP);

		// not in the original: a level that comes with the game stays, only a changed one can be
		// cleared or replaced
		if (m_bBuildOfficialMissions)
		{
			m_pDecor->GetMissionPath(str, m_gamer, GetWorld(), FALSE);
			SetEnable(WM_PHASE_READDESIGN, !IsFile(str));
			SetEnable(WM_PHASE_CLEARDESIGN, IsFile(str));
		}
	}
	if (m_phase == WM_PHASE_GAMER)
	{
#if _DEMO || _VALUE
		SetDemo(WM_BUTTON2, TRUE);
		SetDemo(WM_BUTTON3, TRUE);
		SetDemo(WM_BUTTON4, TRUE);
		SetDemo(WM_BUTTON5, TRUE);
		SetDemo(WM_BUTTON6, TRUE);
		SetDemo(WM_BUTTON7, TRUE);
		SetDemo(WM_BUTTON8, TRUE);
		SetDemo(WM_PHASE_GAMEREAD, TRUE);
#endif
		KeepInfo();
		g_savePage = -1; // that of the save which is chosen
		ReadSaves();
	}
	if (m_phase == WM_PHASE_NAMEGAMER ||
		m_phase == WM_PHASE_NETNAME) // not in the original
	{
		if (m_phase == WM_PHASE_NETNAME) NetNameInit();
		else strcpy(m_textInput, m_name);
		m_textHiliStart = 0;
		m_textCursorIndex = 0;
		m_textHiliEnd = strlen(m_textInput);
	}
	if (m_phase == WM_PHASE_NAMEDESIGN)
	{
		strcpy(m_textInput, m_pDecor->GetMissionTitle());
		m_textHiliStart = 0;
		m_textCursorIndex = 0;
		m_textHiliEnd = strlen(m_textInput);
	}
	if (m_phase == WM_PHASE_MUSIC) TuneInit(oldPhase); // original: also chosen by m_pDecor->GetMusic, here
	if (m_phase == WM_PHASE_GAMER) // not in the original
	{
		SetHide(WM_LOOK1, !HasFirstGame() || GetLook() != GAME_FIRST);
		SetHide(WM_LOOK2, !HasFirstGame() || GetLook() == GAME_FIRST);
	}
	if (m_phase == WM_PHASE_GAME) // not in the original
	{
		m_pPixmap->CacheSmall(CHTITLE1, PICTURE_FIRST "init.blp", POINT( DXGAME, DYGAME ));
		m_pPixmap->CacheSmall(CHTITLE2, "init.blp", POINT( DXGAME, DYGAME ));
	}
	if (m_phase == WM_PHASE_REGION || m_phase == WM_PHASE_REGIONFIRST)
	{
		int region = m_pDecor->GetRegion();
		if (m_phase == WM_PHASE_REGIONFIRST) region -= REGION_FIRST;
		SizeReset(); // not in the original
		SetHide(WM_REGIONGAME, !HasFirstGame());
		for (int i = 0; i < 32; i++)
		{
			SetState(WM_BUTTON1 + i, i == region);
		}
		POINT dim = m_pDecor->GetDim();
		if (dim.x == g_celX)
		{
			if (dim.y == g_celY)
			{
				SetState(WM_DIMS1, 1);
				SetState(WM_DIMS2, 0);
				SetState(WM_DIMS3, 0);
				SetState(WM_DIMS4, 0);
			}
			else // original: 0x420c3b
			{
				SetState(WM_DIMS1, 0);
				SetState(WM_DIMS2, 1);
				SetState(WM_DIMS3, 0);
				SetState(WM_DIMS4, 0);
			}
		}
		else if (dim.y == g_celY)
		{
			SetState(WM_DIMS1, 0);
			SetState(WM_DIMS2, 0);
			SetState(WM_DIMS3, 1);
			SetState(WM_DIMS4, 0);
		}
		else
		{
			SetState(WM_DIMS1, 0);
			SetState(WM_DIMS2, 0);
			SetState(WM_DIMS3, 0);
			SetState(WM_DIMS4, 1);
		}
	}
	if (m_phase == WM_PHASE_SESSION) SessionInit(); // not in the original
	if (m_phase == WM_PHASE_MULTI) BattleInit(); // the original reads the level here, and sends MESS_JOIN
	if (m_phase == WM_PHASE_PORT) PortInit(); // not in the original, like the next ones
	if (m_phase == WM_PHASE_COOP) CoopInit();
	if (m_phase == WM_PHASE_COOPSET) CoopSetInit();
	if (m_phase == WM_PHASE_PLAYERS) PlayersInit(oldPhase);
	if (m_phase == WM_PHASE_RECORDS) RecInit();
	if (m_phase == WM_PHASE_BEST) BestInit();
	if (m_phase == WM_PHASE_LEVELS) LevelsInit(oldPhase);
	if (m_phase == WM_PHASE_HUBS) HubsInit();
	if (m_phase == WM_PHASE_IMPORT) ImportInit();
	if (m_phase == WM_PHASE_MAPS) MapsInit(oldPhase);
	if (m_phase == WM_PHASE_INFO && LevelsAreMine()) SetTip(WM_PHASE_GAMER, TX_LEVELSBACK);
	if (IsKeysPage()) KeysInit();
	if (m_phase == WM_PHASE_CHEAT) g_cheatPage = 0; // not in the original
	if (m_phase == WM_PHASE_STOP)
	{
#if _DEMO || _VALUE
		SetDemo(WM_PHASE_GAMEWRITE, TRUE);
		SetDemo(WM_PHASE_GAMEREADp, TRUE);
#endif
		if (CoopIsTogether()) SetEnable(WM_PHASE_CHEAT, CoopCanCheat()); // not in the original, like the next one
		IdleMenu();
		RaceMenu();
		TakeMenu();
		SetHide(WM_PHASE_PLAYERS, !CoopIsPlaying() || !CoopIsHost());
		if (m_bMulti || (CoopIsPlaying() && !CoopCanSave())) // original: without CoopIsPlaying
		{
			SetEnable(WM_PHASE_GAMEWRITE, FALSE);
			SetEnable(WM_PHASE_GAMEREADp, FALSE);
		}
		// not in the original: this menu is there in the rooms with the doors too
		if (!m_bPrivate && !m_bMulti && !CoopIsPlaying() && (m_mission == 1 || (m_mission % 10 == 0 && m_mission != 10)))
		{
			SetTip(WM_PHASE_QUITPLAY, (m_mission == 1) ? TX_BUTTON_LEAVEHUB : TX_BUTTON_LEAVEROOM);
		}
		if (HubGameIsOn() && HubGameIsHub()) SetTip(WM_PHASE_QUITPLAY, HubGameIsRoot() ? TX_BUTTON_LEAVEHUB : TX_BUTTON_LEAVEROOM);
	}
	if (m_phase == WM_PHASE_WRITEDESIGN || m_phase == WM_PHASE_READDESIGN)
	{
		m_nbFiles = UserFileRead(); // original: the first 100 of them, in m_filenameBuffer
		m_filePageOffset = 0;
		m_fileIndex = 0;
	}
	if (m_phase == WM_PHASE_READDESIGN)
	{
		SetHide(WM_BUTTON10, m_filePageOffset == 0);
		SetHide(WM_BUTTON11, (((m_nbFiles + 5) / 6) * 6 <= m_filePageOffset + 6));
		for (i = 0; i < 6; i++)
		{
			if (i + m_filePageOffset < m_nbFiles)
			{
				SetHide(WM_BUTTON1 + i, FALSE);
				SetState(WM_BUTTON1 + i, i + m_filePageOffset == m_fileIndex);
			}
			else
			{
				SetHide(WM_BUTTON1 + i, TRUE);
			}
		}
		SetEnable(WM_PHASE_DOREADDESIGN, m_nbFiles != 0);
	}
	if (m_phase == WM_PHASE_WRITEDESIGN)
	{
		SetHide(WM_BUTTON10, m_filePageOffset == 0);
		SetHide(WM_BUTTON11, m_filePageOffset + 12 >= 12 * ((m_nbFiles + 11) / 12));
		strcpy(m_textInput, m_pDecor->GetMissionTitle());
		if (!m_textInput[0])
		{
			LoadString(TX_MISSION2D, res, 100);
			sprintf(m_textInput, res, GetWorld());
		}
		m_textHiliStart = 0;
		m_textHiliEnd = strlen(m_textInput);
		memcpy(&m_textInput[strlen(m_textInput)], HubIsExport() ? ".zip" : ".xch", strlen(".xch") + 1); // original: always ".xch"
		m_textCursorIndex = 0;
		SetHide(WM_PHASE_NETNAME, !MakerIsMine()); // not in the original
	}
	if (m_phase == WM_PHASE_GAMEWRITE || m_phase == WM_PHASE_GAMEREADp || m_phase == WM_PHASE_GAMEREAD || m_phase == WM_PHASE_COOPREAD) // original: without the last one
	{
		m_fileIndex = CoopIsOn() ? g_coopIndex : m_saveIndex; // original: m_saveIndex

		for (i = 0; i < MAXSAVE; i++)
		{
			SetState(WM_BUTTON1 + i, i == m_fileIndex);
			if (CoopIsOn() ? CoopSaveGetText(m_gamer, i, m_filenameBuffer[i]) : m_pDecor->FileExist(m_gamer, i, m_filenameBuffer[i])) // original: only FileExist
			{
				m_bNamesExist[i] = TRUE;
			}
			else
			{
				m_bNamesExist[i] = FALSE;
				LoadString(TX_MISSIONFREE, m_filenameBuffer[i], 50);
				if (m_phase == WM_PHASE_GAMEREAD || m_phase == WM_PHASE_GAMEREADp || m_phase == WM_PHASE_COOPREAD)
				{
					SetEnable(WM_BUTTON1 + i, FALSE);
				}
			}
		}
			ReadAll();
			if (m_fileIndex >= 0)
			{
				SetEnable(WM_BUTTON20, m_bNamesExist[m_fileIndex]);
			}
			else
			{
				SetEnable(WM_BUTTON20, FALSE);
			}
	}
	if (m_phase == WM_PHASE_SETUP || m_phase == WM_PHASE_SETUPp)
	{
		SetupJoysticks();
	}
	if ((m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST || m_phase == WM_PHASE_MUSIC) && !m_bDemoPlay)
	{
		// not in the original: after opening a saved game, the music of the level before goes on. Not with an own one
		if (m_pSound->IsOtherTune(m_pDecor->GetTune())) m_pSound->StopMusic();
		if (m_pSound->IsPlayingMusic())
		{
			m_pSound->AdaptVolumeMusic();
		}
		else
		{
			int music = m_pDecor->GetTune(); // original: GetMusic, like the next ones
			if (music > 0)
			{
				m_pSound->PlayMusic(m_hWnd, music);
			}
		}
	}
	if (m_phase == WM_PHASE_PLAYMOVIE)
	{
		sprintf(m_movieToStart, "%s\\play%.3d.avi", GetMovieFolder(), GetWorld());
		AddCDPath(m_movieToStart);
		m_phaseAfterMovie = WM_PHASE_PLAY;
	}
	if (m_phase == WM_PHASE_WINMOVIE)
	{
		sprintf(m_movieToStart, "%s\\win%.3d.avi", GetMovieFolder(), GetWorld());
		AddCDPath(m_movieToStart);
		m_phaseAfterMovie = WM_PHASE_WIN;
	}
	if (m_phase == WM_PHASE_WINMOVIEDESIGN)
	{
		sprintf(m_movieToStart, "%s\\win%.3d.avi", GetMovieFolder(), GetWorld());
		AddCDPath(m_movieToStart);
		m_phaseAfterMovie = WM_PHASE_WINDESIGN;
	}
	if (m_phase == WM_PHASE_WINMOVIEMULTI)
	{
		sprintf(m_movieToStart, "%s\\win%.3d.avi", GetMovieFolder(), GetWorld());
		AddCDPath(m_movieToStart);
		m_phaseAfterMovie = WM_PHASE_WINMULTI;
	}
	WaitMouse(FALSE);
	if (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST)
	{
		DisableMouse(TRUE);
	}
	if (IsLevelRunning() && oldPhase != m_phase) FlushInput(); // not in the original: with others, the level goes on
	if (oldPhase != m_phase) CheatRight();
	m_pDecor->ChangePhase(GetLevelPhase()); // original: phase
	OutputNetDebug("CEvent::ChangePhase [End]\r\n");
	
	return TRUE;

}

void CEvent::MovieToStart()
{
	if (m_movieToStart[0] != 0)
	{
		HideMouse(TRUE);

		if (StartMovie(m_movieToStart))
		{
			m_phase = m_phaseAfterMovie;
		}
		else
		{
			ChangePhase(m_phaseAfterMovie);
		}

		m_movieToStart[0] = 0;
	}
}

void CEvent::MouseRelease()
{
	m_bMouseRelease = TRUE;
	ShowCursor(TRUE);
}

void CEvent::MouseCapture()
{
	m_bMouseRelease = FALSE;
	ShowCursor(FALSE);
}

BOOL CEvent::NetEnumSessions()
{
	BOOL enumSess;

	MouseRelease();
	enumSess = m_pNetwork->EnumSessions(); // original: 0x41d16b calls 0x427cf0
	MouseCapture();
	return enumSess;
}

void CEvent::DrawMap()
{
	m_pDecor->DrawMap(TRUE, CoopGetSelf()); // original: NetSearchPlayer(m_pNetwork->m_dpid)
}

// In the original, this is a part of BuildDown, and it asks which of the buttons is pressed: that is m_menuIndex. The new tools
// also use it for other cells.

void CEvent::BuildCel(POINT cel, int fwKeys, BOOL bMix)
{
	int old = m_pDecor->GetCell(cel)->icon, oldBig = m_pDecor->GetCell(cel, TRUE)->icon; // not in the original, like the next one
	BOOL ghost = !m_pDecor->BlockIsWall(cel) && m_pDecor->GetCell(cel)->icon != -1; // a block, but one that nobody touches (or a small one)
	BOOL bEnd = m_pDecor->BuildIsLift();

	if (fwKeys & MK_RBUTTON)
	{
		m_pDecor->DeleteCel(cel);
		return;
	}
	switch (m_menuIndex)
	{
	case 0:
		m_pDecor->DeleteCel(cel);
		break;
	case 1:
		m_pDecor->PlaceDecor1(cel, GetMenu(WM_DECOR2), fwKeys, bMix);
		break;
	case 2:
		m_pDecor->PlaceDecor2(cel, GetMenu(WM_DECOR3), fwKeys, bMix);
		break;
	case 3:
		m_pDecor->PlaceDecor3(cel, GetMenu(WM_DECOR4), fwKeys, bMix);
		break;
	case 4:
		m_pDecor->PlaceDecor4(cel, GetMenu(WM_DECOR5), fwKeys, bMix);
		break;
	case 5:
		m_pDecor->PlaceDecor5(cel, GetTrap(GetMenu(WM_DECOR6), HasFirstItems()), fwKeys, bMix); // original: without GetTrap
		break;
	case 6:
		m_pDecor->PlaceDecor6(cel, GetMenu(WM_DECOR7), fwKeys, bMix);
		break;
	case 7:
		m_pDecor->PlaceDecor7(cel, GetObjectItem(GetMenu(WM_DECOR8), HasFirstShield()), fwKeys, bMix); // original: without GetObjectItem
		break;
	case 8:
		m_pDecor->PlaceDecor8(cel, GetMenu(WM_DECOR9), fwKeys, bMix);
		break;
	case 9:
		m_pDecor->PlaceDecor9(cel, GetMenu(WM_DECOR10), fwKeys, bMix);
		break;
	case 10:
		m_pDecor->PlaceDecor10(cel, GetMenuBlupi(), fwKeys, bMix);
		break;
	case MENUCUSTOM: // not in the original
		m_pDecor->PlaceDecor11(cel, GetMenu(WM_DECOR12), fwKeys, bMix);
		break;
	}
	if (!bEnd && BuildHasPaint()) // not in the original
	{
		m_pDecor->PaintPlaced(cel, m_menuIndex, BuildGetItem(), old, oldBig);
		if (ghost && m_pDecor->BlockIsWall(cel)) m_pDecor->BlockDelete(cel); // what was in there can't stay
	}
}

BOOL CEvent::BuildDown(POINT pos, int fwKeys, BOOL bMix)
{
	POINT cel;

	if (pos.x < 0 || pos.x > g_viewDim.x ||
		pos.y < 0 || pos.y > g_viewDim.y) return FALSE;

	m_pDecor->UndoBefore(); // not in the original
	g_bBuildKeep = BuildIsLock(); // not in the original
	cel = m_pDecor->ScreenPosToCelPos(pos);
	if (BuildIsGhost()) BuildGhost(cel, fwKeys, bMix); // not in the original, like the next two
	else if ((fwKeys & MK_RBUTTON) || m_menuIndex == 0) BuildDelete(pos, bMix);
	else if (BuildIsSnap()) BuildPlace(m_pDecor->BuildSnap(pos, BuildGetGrid()), BuildGetGrid(), fwKeys, bMix);
	else BuildCel(cel, fwKeys, bMix);
	g_bBuildKeep = FALSE; // not in the original
	m_pDecor->UndoAfter((fwKeys & MK_RBUTTON) != 0 && !BuildIsGhost()); // not in the original
	BuildButtons();
	return TRUE;
}

// Not in the original, see decundo.cpp.

void CEvent::BuildButtons()
{
	SetEnable(WM_BUILDUNDO, m_pDecor->UndoIsPossible(FALSE));
	SetEnable(WM_BUILDREDO, m_pDecor->UndoIsPossible(TRUE));
	BuildShow();
}

void CEvent::BuildUndo(BOOL bRedo)
{
	BuildDragStop();
	m_pDecor->Undo(bRedo);
	BuildButtons();
}

BOOL CEvent::BuildMove(POINT pos, int fwKeys)
{
	if (fwKeys & (MK_LBUTTON | MK_RBUTTON)) BuildDown(pos, fwKeys, FALSE);
	m_pDecor->SetCelHiliFromScreenPos(pos);
	return TRUE;
}

BOOL CEvent::BuildUp(POINT pos, int fwKeys)
{
	return TRUE;
}

/*
void CEvent::TryPhase()
{
	m_tryPhase = 1;
	ShowCursor(1);
}

void CEvent::UnTryPhase()
{
	m_tryPhase = 0;
	ShowCursor(1);
}

int CEvent::GetTryPhase()
{
	return m_tryPhase;
}

void CEvent::GetDoors(int doors)
{
	for (int i = 0; i < 200; i++)
	{
		doors[i] = (int)data[Gamer];
	}
}


void CEvent::TableSomething()
{
	char filename[MAX_PATH];

	if (strstr(filename, table[m_index].backName))
	{
		AddCDPath(filename);
	}
	if (!m_pPixmap->CacheAll(CHBACK, filename, totalDim, iconDim, FALSE, GetRegion()))
	{
		return;
	}
}
*/



BOOL CEvent::StartMovie(char* pFilename)
{
	RECT	 rect;
	char	 filename[MAX_PATH];

	if (!m_pMovie->GetEnable()) return FALSE;
	if (!m_bMovie) return FALSE;

	if (!m_pMovie->IsExist(pFilename)) return FALSE;

	rect.left = 1;
	rect.top = 1;
	rect.right = LXIMAGE - 2;
	rect.bottom = LYIMAGE - 2;

	m_pSound->StopMusic();
	m_pPixmap->SavePalette();

	strcpy(filename, pFilename);
	strcpy(filename + strlen(filename) - 4, ".blp");
	m_pSound->Cache(SOUND_MOVIE, filename);

	m_pPixmap->SetFilm(TRUE); // not in the original
	if (!m_pMovie->Play(m_hWnd, rect, pFilename))  // original: 0x422d6d
	{
		m_pPixmap->SetFilm(FALSE);
		return FALSE;
	}
	m_bRunMovie = TRUE;
	m_pSound->Play(SOUND_MOVIE, 0, 0);
	return TRUE;
}

void CEvent::StopMovie()
{
	m_pMovie->Stop(m_hWnd);
	m_pPixmap->SetFilm(FALSE); // not in the original
	m_pPixmap->RestorePalette();
	m_pPixmap->MouseInvalidate();
	m_pSound->Flush(SOUND_MOVIE);
	ChangePhase(m_phase);
	m_bRunMovie = FALSE;
}

BOOL CEvent::IsMovie()
{
	return m_bRunMovie;
}

BOOL CEvent::IsMouseRelease()
{
	return m_bMouseRelease;
}

void CEvent::AddUserExportPath(char* dst, char* pFileName)
{
	char* suffix;

	// original: 0x4219b0
	_mkdir("\\User");
	strcpy(dst, "\\User\\");
	strcat(dst, pFileName);
	suffix = strstr(dst, ".xch");
	if (!suffix || suffix - dst != strlen(dst) - 4)
	{
		strcat(dst, ".xch");
	}
}

void CEvent::SetNbVies(int lives)
{
	m_nbVies = lives;
}

void CEvent::SetSpeed(int speed)
{
	if ( CoopIsOn() ) // not in the original
	{
		CoopSpeed(speed);
		return;
	}
	if ( speed > 3*SPEEDONE ) speed = 3*SPEEDONE;  // original: 2
	
	m_speed = speed;
}

int CEvent::GetSpeed()
{
	if ( CoopIsPlaying() ) return CoopGetSpeed(); // not in the original
	return m_speed;
}

void CEvent::DemoRecStart()
{
	m_pDemoBuffer = (DemoEvent*)malloc(MAXDEMO*sizeof(DemoEvent));
	if ( m_pDemoBuffer == NULL ) return;
	memset(m_pDemoBuffer, 0, MAXDEMO*sizeof(DemoEvent));

	m_demoTime  = 0;
	m_demoIndex = 0;
	m_bDemoRec  = TRUE;
	m_bDemoPlay = FALSE;

	InitRandom();
	m_pDecor->SetTime(0);
	m_speed = SPEEDONE;
}

void CEvent::DemoRecStop()
{
	FILE* 		 file = NULL;
	DemoHeader   header;
	char		 filename[MAX_PATH];

	if ( m_bDemoPlay ) return;

	if ( m_pDemoBuffer != NULL )
	{
		// original: 0x4232a0
		sprintf(filename, "data\\demo%.3d.blp", GetWorld());
		DeleteFile(filename);
		file = fopen(filename, "wb");
		if ( file != NULL )
		{
			memset(&header, 0, sizeof(DemoHeader));
			header.majRev 	= 1;
			header.minRev   = 0;
			fwrite(&header, sizeof(DemoHeader), 1, file);
			fwrite(m_pDemoBuffer, sizeof(DemoEvent), m_demoIndex, file);
			fclose(file);
		}
		free(m_pDemoBuffer);
		m_pDemoBuffer = NULL;
	}

	m_bDemoRec = FALSE;
	m_demoTime = 0;
}

// Not in the original, which plays its demos one after the other: here, those of both games are played in a random order,
// whatever the menus look like. When all of them have been shown, they are shuffled again.

#define MAXDEMOLIST		40

static int	g_demo[MAXDEMOLIST];		// their levels, m_demoNumber is the next one
static int	g_nbDemo = 0;

static void GetDemoPath(char* pPath, int mission)
{
	sprintf(pPath, (mission < DEMO_SECOND) ? "game1\\data\\demo%.3d.blp" : "data\\demo%.3d.blp", mission);
}

// rand is not good for this: each demo makes it begin with the same number (InitRandom).

static int DemoRandom(int nb)
{
	static DWORD	number = 0;
	LARGE_INTEGER	time;

	QueryPerformanceCounter(&time);
	number = (number + time.LowPart) * 1664525 + 1013904223;
	return (number >> 12) % nb;
}

static void DemoShuffle()
{
	static const int	first[] = { DEMO_FIRST, DEMO_SECOND };
	char				path[MAX_PATH];
	int					i, j, demo, last = (g_nbDemo > 0) ? g_demo[g_nbDemo - 1] : 0;

	g_nbDemo = 0;
	for (i = 0; i < 2; i++)
	{
		for (j = 0; j < MAXDEMOLIST / 2; j++)
		{
			GetDemoPath(path, first[i] + j);
			if (!IsFile(path)) break;
			g_demo[g_nbDemo++] = first[i] + j;
		}
	}
	do
	{
		for (i = g_nbDemo - 1; i > 0; i--)
		{
			j = DemoRandom(i + 1);
			demo = g_demo[i];
			g_demo[i] = g_demo[j];
			g_demo[j] = demo;
		}
	}
	while (g_nbDemo > 1 && g_demo[0] == last); // not the same one twice
}

BOOL CEvent::DemoPlayStart()
{
	char		filename[MAX_PATH];
	FILE* file = NULL;
	DemoHeader	header;
	int			nb, world, time, total, mission, music;
	BOOL		bFirst;

	// original: mission = m_demoNumber + 300
	if (m_demoNumber >= g_nbDemo)
	{
		DemoShuffle();
		m_demoNumber = 0;
	}
	if (g_nbDemo == 0) return FALSE;
	mission = g_demo[m_demoNumber++];

	SetDemoGame((mission < DEMO_SECOND) ? GAME_FIRST : GAME_SECOND); // not in the original

	// not in the original: the same level with several players
	if (m_pDemoBuffer != NULL) free(m_pDemoBuffer);
	m_pDemoBuffer = NULL;
	DemoCoopStop();
	bFirst = !m_bDemoPlay;
	m_bDemoPlay = TRUE;
	if (DemoCoopStart(mission))
	{
		music = m_pDecor->GetTune();
		if (bFirst && music > 0) m_pSound->PlayMusic(m_hWnd, music);
		m_bDemoRec = FALSE;
		m_demoTime = 0;
		m_keyPress = KEY_NONE;
		m_pDecor->KeyChange(KEY_NONE);
		InitRandom();
		m_pDecor->SetTime(0);
		m_speed = SPEEDONE;
		return TRUE;
	}
	m_bDemoPlay = !bFirst;

	m_pDemoBuffer = (DemoEvent*)malloc(MAXDEMO * sizeof(DemoEvent));
	if (m_pDemoBuffer == NULL)  return FALSE;
	memset(m_pDemoBuffer, 0, MAXDEMO * sizeof(DemoEvent));
	GetDemoPath(filename, mission);
	file = fopen(filename, "rb");
	if (file == NULL)
	{
		SetDemoGame(GAME_SECOND);
		return FALSE;  // original: 0x423401 (no DemoPlayStop on this path)
	}

	nb = fread(&header, sizeof(DemoHeader), 1, file);
	if (nb < 1)
	{
		DemoPlayStop();
		return FALSE;
	}

	m_demoEnd = fread(m_pDemoBuffer, sizeof(DemoEvent), MAXDEMO, file);
	fclose(file);

	m_bPrivate = TRUE;
	m_private = mission;

	if (!m_pDecor->Read(m_gamer, mission, FALSE))
	{
		DemoPlayStop();
		return FALSE;
	}
	if (!m_bDemoPlay)
	{
		music = m_pDecor->GetTune();
		if (music > 0) m_pSound->PlayMusic(m_hWnd, music);
	}
	m_demoTime = 0;
	m_demoIndex = 0;
	m_bDemoPlay = TRUE;
	m_bDemoRec = FALSE;
	m_keyPress = KEY_NONE;
	m_pDecor->KeyChange(KEY_NONE);
	ChangePhase(WM_PHASE_PLAY);
	InitRandom();
	m_pDecor->SetTime(0);
	m_speed = SPEEDONE;
	return TRUE;
}

void CEvent::DemoPlayStop()
{
	if (m_pDemoBuffer != NULL)
	{
		free(m_pDemoBuffer);
		m_pDemoBuffer = NULL;
	}
	DemoCoopStop(); // not in the original
	m_bDemoPlay = FALSE;
	m_bDemoRec = FALSE;
	m_demoTime = 0;
	m_keyPress = KEY_NONE;
	m_pDecor->KeyChange(KEY_NONE);
	m_private = 1;
	SetDemoGame(GAME_SECOND); // not in the original
	ChangePhase(WM_PHASE_INIT);
}

void CEvent::DemoStep()
{
	int			time;
	int		input;

	if (m_phase == WM_PHASE_INIT)
	{
		if (m_demoTime > DEF_TIME_DEMO)  // ~30 secondes écoulées ?
		{
			DemoPlayStart();  // démarre une démo automatique
		}
	}

	if (m_bDemoPlay &&  // démo en lecture ?
		m_pDemoBuffer != NULL)
	{
		while (TRUE)
		{
			time = m_pDemoBuffer[m_demoIndex].time;
			if (time > m_demoTime)  break;

			input = m_pDemoBuffer[m_demoIndex].input;
			m_keyPress = input;
			m_demoIndex++;
			m_pDecor->KeyChange(input);

			if (m_demoIndex >= m_demoEnd)
			{
				// original: m_demoNumber++, or the first one again if there is no other
				if (!DemoPlayStart()) DemoPlayStart();
				return;
			}
		}
	}

	if (RecIsShown()) // not in the original
	{
		RecNext();
		return;
	}
	if (CoopIsReplay() && ReplayIsOver(CoopGetStep())) // not in the original
	{
		if (!DemoPlayStart()) DemoPlayStart();
		return;
	}

	m_demoTime++;
}

void CEvent::DemoRecEvent()
{
	if (m_bDemoRec)
	{
		m_pDemoBuffer[m_demoIndex].time = m_demoTime;
		m_pDemoBuffer[m_demoIndex].input = m_keyPress;
		m_demoIndex++;
		if (m_demoIndex >= MAXDEMO)
		{
			DemoRecStop();
		}
	}
}

// Not in the original: chooses the game that is played. The player has a progress in each of them.

void CEvent::ChooseGame(int game)
{
	Progress old;

	if (game == GAME_FIRST && !HasFirstGame()) game = GAME_SECOND;
	if (game == GetGame()) return;

	old.mission = m_mission;
	old.nbVies = m_nbVies;
	m_pDecor->GetDoors(old.doors);

	m_mission = g_otherGame.mission;
	m_nbVies = g_otherGame.nbVies;
	m_pDecor->SetDoors(g_otherGame.doors);

	g_otherGame = old;
	SetGame(game);
}

// Not in the original: the last level for WM_NEXT. The first game has fewer of them.

int CEvent::GetNbMissions()
{
	if (!m_bBuildOfficialMissions) return NBCUSTOM; // original: 20
	return (GetGame() == GAME_FIRST) ? 100 + NBBATTLE_FIRST : 320; // 101..110 are its battles, and there is no 100
}

// Not in the original: the CD of the first game can have its own movies.

const char* CEvent::GetMovieFolder()
{
	if (GetGame() == GAME_FIRST && !m_bMulti && (!m_bPrivate || m_bBuildOfficialMissions)) return "game1\\movie";
	return "movie";
}

// Not in the original: only the name of a save (pName: 100 characters).

BOOL CEvent::ReadName(int gamer, char* pName)
{
	char		filename[MAX_PATH];
	DescInfo	info;
	FILE*		file;
	size_t		nb;

	sprintf(filename, "data\\info%.3d.blp", gamer);
	AddUserPath(filename);
	file = fopen(filename, "rb");
	if (file == NULL) return FALSE;
	nb = fread(&info, sizeof(info), 1, file);
	fclose(file);
	if (nb != 1) return FALSE;
	memcpy(pName, info.name, sizeof(info.name));
	pName[sizeof(info.name) - 1] = 0;
	return TRUE;
}

// Not in the original: only the doors of a game in a save (200 of them). Everything else in it stays as it is.

static FILE* OpenDoors(int gamer, int game, const char* pMode)
{
	char		filename[MAX_PATH];
	FILE*		file;

	if (game == GAME_FIRST) GetProgressPath(filename, gamer);
	else sprintf(filename, "data\\info%.3d.blp", gamer);
	AddUserPath(filename);
	file = fopen(filename, pMode);
	if (file != NULL) fseek(file, offsetof(DescInfo, doors), SEEK_SET);
	return file;
}

BOOL CEvent::ReadDoors(int gamer, int game, BYTE* pDoors)
{
	FILE*		file = OpenDoors(gamer, game, "rb");
	BOOL		bOK;

	if (file == NULL) return FALSE;
	bOK = (fread(pDoors, sizeof(DescInfo::doors), 1, file) == 1);
	fclose(file);
	return bOK;
}

BOOL CEvent::WriteDoors(int gamer, int game, const BYTE* pDoors)
{
	FILE*		file = OpenDoors(gamer, game, "r+b");
	BOOL		bOK;

	if (file == NULL) return FALSE;
	bOK = (fwrite(pDoors, sizeof(DescInfo::doors), 1, file) == 1);
	if (fclose(file) != 0) bOK = FALSE;
	return bOK;
}

// Not in the original: writes the save that is chosen, but only if it is there already. A free one gets its file when
// somebody plays with it, gives it a name or makes a level in it, not because it was chosen.

void CEvent::KeepInfo()
{
	if (SaveIsThere(m_gamer)) WriteInfo(m_gamer);
}

// The saves of the page that is shown. The original reads all 8 of them in ChangePhase. The one that is chosen is read
// again behind them, because its values are used from now on.
//
// The first 8 always have a place in the list, like in the original. Of the others, only those that are there, and if there
// is no other free one, the next free one.

void CEvent::ReadSaves()
{
	BYTE	door[200];
	char	res[100];
	int		i, j, num;

	g_nbSaves = SaveList(g_saves);
	if (SavePlace(m_gamer) < 0) m_gamer = SaveFree(); // it is free too, but not shown
	if (g_savePage < 0) g_savePage = SavePlace(m_gamer) / SAVEPAGE;
	g_savePage = min(g_savePage, GetSavePages() - 1);
	for (i = 0; i < SAVEPAGE; i++)
	{
		g_saveDoors[i][0] = m_names[i][0] = 0;
		m_bNamesExist[i] = FALSE;
		if (SaveAt(i) == 0) continue;
		m_bNamesExist[i] = ReadInfo(SaveAt(i));
		if (!m_bNamesExist[i])
		{
			LoadString(TX_PLAYERFREE, m_names[i], 100);
			continue;
		}
		strcpy(m_names[i], m_name);
		m_pDecor->GetDoors(door);
		num = CountDoors(g_otherGame.doors); // original: 0, there is only one game
		for (j = 0; j < 200; j++)
		{
			if (door[j] == 0) num++;
		}
		if (num == 0) continue;
		if (IsSavesLong()) LoadString((num == 1) ? TX_SAVEDOOR : TX_SAVEDOORS, res, 100);
		else LoadString((num == 1) ? TX_NUMDOOROPEN : TX_NUMDOORSOPEN, res, 100);
		sprintf(g_saveDoors[i], res, num); // original: in m_names, behind the name
	}
	ReadInfo(m_gamer);
	SavesChange();
}

// Another one is chosen, or another page is shown.

void CEvent::SavesChange()
{
	int		place = SavePlace(m_gamer), i;
	BOOL	bShown = place / SAVEPAGE == g_savePage;

	for (i = 0; i < SAVEPAGE; i++)
	{
		SetHide(WM_BUTTON1 + i, SaveAt(i) == 0);
		m_buttons[GetButtonIndex(WM_BUTTON1 + i)].SetPos(GetButtonPos(GetButtonIndex(WM_BUTTON1 + i)));
		SetState(WM_BUTTON1 + i, SaveAt(i) == m_gamer);
	}
	SetHide(WM_SAVEPREV, GetSavePages() == 1);
	SetHide(WM_SAVENEXT, GetSavePages() == 1);
	SetEnable(WM_SAVEPREV, g_savePage > 0);
	SetEnable(WM_SAVENEXT, g_savePage < GetSavePages() - 1);
	for (i = 0; i < SAVEPAGE; i++)
	{
		SetTip(WM_BUTTON1 + i, m_bNamesExist[i] ? TX_BUTTON_SAVEDRAG : TX_CHOOSEPLAYER);
	}
	SetEnable(WM_PHASE_NAMEGAMER, bShown); // nobody should change one that he doesn't see
	SetEnable(WM_PHASE_CLEARGAMER, bShown && m_bNamesExist[place % SAVEPAGE]); // original: 0x41da11 (m_gamer is 1-based)
}

void CEvent::SavePage(int step)
{
	int		page = min(max(g_savePage + step, 0), GetSavePages() - 1);

	if (page == g_savePage) return;
	g_savePage = page;
	ReadSaves();
}

// The place of a save on this page: 0..SAVEPAGE-1, or -1.

int CEvent::SaveDetect(POINT pos)
{
	POINT	button;
	int		i;

	for (i = 0; i < SAVEPAGE && SaveAt(i) != 0; i++)
	{
		button = GetButtonPos(GetButtonIndex(WM_BUTTON1 + i));
		if (pos.x >= button.x && pos.x < button.x + GetSaveWidth() && pos.y >= button.y && pos.y < button.y + DIMBUTTONY) return i;
	}
	return -1;
}

// The player can put a save in another place: he takes it with the mouse, and lets it go there. If there is another one, it
// comes where this one was. Returns TRUE if the message is only for this.

BOOL CEvent::SaveDrag(UINT message, WPARAM wParam, POINT pos)
{
	int		i, from;

	if (m_phase != WM_PHASE_GAMER)
	{
		SaveDragStop();
		return FALSE;
	}
	if (message == WM_LBUTTONDOWN)
	{
		SaveDragStop();
		i = SaveDetect(pos);
		if (i < 0 || !m_bNamesExist[i]) return FALSE;
		g_dragSave = SaveAt(i);
		g_dragPos = pos;
		return FALSE; // it can still be a click
	}
	if (g_dragSave == 0) return FALSE;
	if (message == WM_MOUSEMOVE)
	{
		if (!(wParam & MK_LBUTTON)) // it was let go outside of the window
		{
			SaveDragStop();
			return FALSE;
		}
		if (!g_bDrag)
		{
			if (abs(pos.x - g_dragPos.x) < DRAGMOVE && abs(pos.y - g_dragPos.y) < DRAGMOVE) return FALSE;
			g_bDrag = TRUE;
			i = GetButtonIndex(WM_BUTTON1 + SavePlace(g_dragSave) % SAVEPAGE);
			m_buttons[i].TreatEvent(WM_LBUTTONUP, 0, MAKELPARAM(-1, -1)); // it isn't pressed any more
			m_textToolTips[0] = m_textToolTips2[0] = 0;
			m_posToolTips.x = -1;
			g_dragTime = 0;
		}
		g_dragPos = pos;
		return TRUE;
	}
	if (message != WM_LBUTTONUP || !g_bDrag)
	{
		SaveDragStop();
		return FALSE;
	}
	from = g_dragSave;
	i = SaveDetect(pos);
	SaveDragStop();
	m_bMousePress = FALSE;
	if (i < 0 || from == SaveAt(i)) return TRUE;
	m_pSound->PlayImage(MoveSave(from, SaveAt(i)) ? SOUND_CLICK : SOUND_JUMPEND, pos);
	ReadSaves();
	return TRUE;
}

BOOL CEvent::SaveDragStop()
{
	BOOL	bDrag = g_bDrag;

	g_dragSave = 0;
	g_bDrag = FALSE;
	return bDrag;
}

void CEvent::DrawSaves()
{
	static char	name[100], doors[100];
	char	res[100], text[100];
	POINT	pos;
	RECT	rect;
	int		i, page, target = g_bDrag ? SaveDetect(g_dragPos) : -1;

	LoadString(TX_SAVEPAGE, res, 100);
	sprintf(text, res, g_savePage + 1, GetSavePages());
	if (GetSavePages() > 1) DrawTextLeft(m_pPixmap, POINT( 588 - GetTextWidth(text), 26 ), text, FONTWHITE);
	for (i = 0; i < SAVEPAGE && SaveAt(i) != 0; i++)
	{
		pos = GetButtonPos(GetButtonIndex(WM_BUTTON1 + i));
		if (g_dragSave == SaveAt(i))
		{
			strcpy(name, m_names[i]);
			strcpy(doors, g_saveDoors[i]);
			if (g_bDrag && i != target) continue; // the mouse has it
		}
		if (i == target)
		{
			SetRect(&rect, pos.x + DIMBUTTONX + 2, pos.y + 1, pos.x + GetSaveWidth(), pos.y + DIMBUTTONY - 1);
			m_pPixmap->DrawPanel(rect, RGB(255, 210, 60), 160);
		}
		if (IsSavesLong())
		{
			sprintf(text, "%d", SaveAt(i));
			DrawTextLeft(m_pPixmap, POINT(pos.x + (DIMBUTTONX - GetTextWidth(text)) / 2, pos.y + 11), text, FONTWHITE);
		}
		DrawSave(POINT(pos.x + (IsSavesLong() ? 48 : 50), pos.y), m_names[i], g_saveDoors[i]);
	}
	if (!g_bDrag) return;

	pos = POINT(g_dragPos.x + 14, g_dragPos.y + 6);
	SetRect(&rect, pos.x, pos.y, pos.x + 20, pos.y + DIMBUTTONY);
	rect.right += IsSavesLong() ? max(GetTextWidth(name), GetTextWidth(doors)) : GetTextWidth(name) + GetTextWidth(doors);
	rect.right = min(rect.right, rect.left + GetSaveWidth() - 28);
	m_pPixmap->DrawPanel(rect, RGB(255, 255, 255), 224);
	DrawSave(POINT(pos.x + 10, pos.y), name, doors);

	// on the button of another page, he only has to wait
	for (page = -1; page <= 1 && GetSavePages() > 1; page += 2)
	{
		if (!m_buttons[GetButtonIndex((page < 0) ? WM_SAVEPREV : WM_SAVENEXT)].MouseOnButton(g_dragPos)) continue;
		if (g_dragTime == 0) g_dragTime = GetTickCount() | 1;
		if ((int)(GetTickCount() - g_dragTime) < DRAGTIME) return;
		g_dragTime = GetTickCount() | 1;
		SavePage(page);
		return;
	}
	g_dragTime = 0;
}

void CEvent::DrawSave(POINT pos, const char* pName, char* pDoors)
{
	char	text[200];

	strcpy(text, pName);
	if (!IsSavesLong())
	{
		FitText(text, GetSaveWidth() - 50 - GetTextWidth(pDoors));
		strcat(text, pDoors);
		DrawText(m_pPixmap, POINT(pos.x, pos.y + 11), text, FONTWHITE);
		return;
	}
	FitText(text, SAVEWIDTH - 50);
	DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + ((pDoors[0] != 0) ? 3 : 11)), text, FONTWHITE);
	if (pDoors[0] != 0) DrawTextLeft(m_pPixmap, POINT(pos.x, pos.y + 20), pDoors, FONTGOLD);
}

BOOL CEvent::WriteInfo(int gamer)
{
	char		filename[MAX_PATH];
	FILE*		file = NULL;
	DescInfo	info;
	int			nb;
	int			doors;
	char		text[100];

	if (m_6d30 == 0) return TRUE;
	if (CoopGetProgress()) return TRUE; // not in the original
	sprintf(filename, "data\\info%.3d.blp", gamer);
	AddUserPath(filename);

	file = fopen(filename, "wb");
	if (file == NULL) goto error;

	info.majRev = 1;
	info.minRev = 0;
	strcpy(info.name, m_name);
	info.mission = m_mission;
	info.prive = m_private;
	info.multi = m_multi;
	info.nbVies = m_nbVies;
	info.speed = m_speed / SPEEDONE; // a save only has whole numbers
	info.reserve1[0] = (m_speed % SPEEDONE != 0) ? SPEEDHALF : 0;
	info.bHiliInfoButton = m_bHiliInfoButton;
	info.bMovie = m_bMovie;
	info.bBuildOfficialMissions = m_bBuildOfficialMissions;

	info.audioVolume = m_pSound->GetAudioVolume();
	info.midiVolume = m_pSound->GetMidiVolume();

	m_pDecor->GetDoors(info.doors);

	// not in the original: this file is for the second game, there is another one for the first
	DescInfo first;
	first = info;
	DescInfo* pOther;
	pOther = (GetGame() == GAME_FIRST) ? &info : &first;
	pOther->mission = g_otherGame.mission;
	pOther->nbVies = g_otherGame.nbVies;
	memcpy(pOther->doors, g_otherGame.doors, sizeof(pOther->doors));

	nb = fwrite(&info, sizeof(DescInfo), 1, file);
	if (nb < 1) goto error;

	fclose(file);

	GetProgressPath(filename, gamer);
	AddUserPath(filename);
	if (HasFirstGame() && (GetGame() == GAME_FIRST || IsFile(filename)))
	{
		file = fopen(filename, "wb");
		if (file == NULL) goto error;
		nb = fwrite(&first, sizeof(DescInfo), 1, file);
		if (nb < 1) goto error;
		fclose(file);
	}
	return TRUE;

error:
	if (file != NULL) fclose(file);
	return FALSE;

}

// Finds the joysticks for the settings screens.

void CEvent::ListJoysticks()
{
	m_nbJoy = 0;
	g_crossJoy = (UINT)-1; // not in the original
	int i, numDevs;
	JOYCAPS joyCaps;
	numDevs = joyGetNumDevs();
	if (numDevs > 0)
	{
		for (i = 0; i < numDevs; i++)
		{
			ZeroMemory(&joyCaps, sizeof(JOYCAPS));
			if (!joyGetDevCaps(i, &joyCaps, sizeof(JOYCAPS)))
			{
				m_joyIDList[m_nbJoy] = i;
				strcpy(m_joyNames[m_nbJoy], joyCaps.szPname);
				m_nbJoy++;
				if (m_nbJoy >= 5) break;
			}
		}
	}
}

// The devices on the page of the settings. Not in the original: this is also called when Windows says that something was
// plugged in or removed, and if the chosen one isn't there any more, it's the keyboard.

void CEvent::SetupJoysticks()
{
	int		i;

	if (m_phase != WM_PHASE_SETUP && m_phase != WM_PHASE_SETUPp && !IsKeysPage()) return;
	ListJoysticks();
	if (m_joyIndex > 0)
	{
		for (i = 0; i < m_nbJoy && m_joyIDList[i] != m_joyID; i++);
		m_joyIndex = (i < m_nbJoy) ? i + 1 : 0;
	}
	if (IsKeysPage())
	{
		KeysShow();
		return;
	}
	for (i = 0; i < 5; i++)
	{
		SetHide(WM_BUTTON8 + i, i >= m_nbJoy);
	}
}

// Not in the original: takes the settings of the player when the game starts.

void CEvent::UseSettings()
{
	char	name[100];
	int		gamer = GetSetting(SET_LASTSAVE);

	// The list of the saves has pages now, so it begins with the one that he has used last. The original takes the first one.
	if (gamer > 1 && gamer <= MAXGAMER && ReadName(gamer, name))
	{
		m_gamer = gamer;
		ReadInfo(m_gamer);
	}

	if (GetSetting(SET_SOUND) != NOSETTING) m_pSound->SetAudioVolume(min(max(GetSetting(SET_SOUND), 0), 20));
	if (GetSetting(SET_MUSIC) != NOSETTING) m_pSound->SetMidiVolume(min(max(GetSetting(SET_MUSIC), 0), 20));

	if (GetSetting(SET_INPUT) > 0)
	{
		ListJoysticks();
		for (int i = 0; i < m_nbJoy; i++)
		{
			if (m_joyIDList[i] != GetSetting(SET_INPUT) - 1) continue;
			m_joyIndex = i + 1;
			m_joyID = m_joyIDList[i];
		}
	}
}

BOOL CEvent::ReadInfo(int gamer)
{
	char	 filename[MAX_PATH];
	FILE*	 file = NULL;
	DescInfo info;
	int		 nb;
	char	 str[100];

	m_6d30 = 1;

	// not in the original
	CoopSetProgress(FALSE);
	SetGame(GAME_SECOND);
	g_otherGame.mission = 1;
	g_otherGame.nbVies = 3;
	memset(g_otherGame.doors, 1, sizeof(g_otherGame.doors));

	m_pDecor->InitGamer();
	m_nbVies = 3;
	m_mission = 1;
	m_private = 1;
	m_multi = 1;

	LoadString(TX_READINFO, str, 100);
	sprintf(m_name, str, gamer);
	sprintf(filename, "data\\info%.3d.blp", gamer);
	AddUserPath(filename);


	file = fopen(filename, "rb");
	if (file == NULL) goto error;
	
	nb = fread(&info, sizeof(DescInfo), 1, file);
	if (nb < 1) goto error;

	if (m_name[0] != '\0')
		strcpy(m_name, info.name);

	m_private = info.prive;
	m_multi = info.multi;
	m_nbVies = info.nbVies;
	m_bMovie = info.bMovie;
	m_mission = info.mission;
	m_bHiliInfoButton = info.bHiliInfoButton;
	m_speed = min(max(info.speed, 1), 3) * SPEEDONE;
	if (info.speed == 1 && info.reserve1[0] == SPEEDHALF) m_speed += SPEEDONE / 2;
	m_bBuildOfficialMissions = info.bBuildOfficialMissions;

	m_pDecor->SetBuildOfficialMissions(info.bBuildOfficialMissions);
	// not like the original: once the volumes have been changed, they are the same for all players
	if (GetSetting(SET_SOUND) == NOSETTING) m_pSound->SetAudioVolume(info.audioVolume);
	if (GetSetting(SET_MUSIC) == NOSETTING) m_pSound->SetMidiVolume(info.midiVolume == MIDIVOLUMEOLD ? MIDIVOLUME : info.midiVolume); // never changed
	m_pDecor->SetDoors(info.doors);
	fclose(file);

	// not in the original
	GetProgressPath(filename, gamer);
	AddUserPath(filename);
	file = HasFirstGame() ? fopen(filename, "rb") : NULL;
	if (file != NULL)
	{
		if (fread(&info, sizeof(DescInfo), 1, file) == 1)
		{
			g_otherGame.mission = info.mission;
			g_otherGame.nbVies = info.nbVies;
			memcpy(g_otherGame.doors, info.doors, sizeof(g_otherGame.doors));
		}
		fclose(file);
	}
	return TRUE;

error:
	if (file != NULL) fclose(file);
	return FALSE;
}

// Modifie le décor lorsque le bouton de la sourie est pressé.

BOOL CEvent::PlayDown(POINT pos, int fwKeys)
{
	if (CoopIsWatching()) m_pDecor->WatchClick((fwKeys & MK_RBUTTON) != 0); // not in the original
	return TRUE;
}

// Modifie le décor lorsque la souris est déplacée.

BOOL CEvent::PlayMove(POINT pos, int fwKeys)
{
	return TRUE;
}

// Modifie le décor lorsque le bouton de la sourie est relâché.

BOOL CEvent::PlayUp(POINT pos, int fwKeys)
{
	return TRUE;
}

void CEvent::ChangeButtons(int message)
{
	int choice;

	if (IsCoopLobby()) // not in the original
	{
		CoopButton(message);
		return;
	}
	if (m_phase == WM_PHASE_STOP) // not in the original
	{
		if (message == WM_BUTTON1) IdleButton();
		if (message == WM_BUTTON2) RaceSwitch(WM_BUTTON2);
		if (message == WM_BUTTON30) TakeButton();
		return;
	}
	if (m_phase == WM_PHASE_PLAYERS) // not in the original
	{
		PlayersButton(message);
		return;
	}
	if (m_phase == WM_PHASE_RECORDS) // not in the original, like the next one
	{
		RecButton(message);
		return;
	}
	if (m_phase == WM_PHASE_VIDEO)
	{
		RecVideoButton(message);
		return;
	}
	if (m_phase == WM_PHASE_BEST)
	{
		BestButton(message);
		return;
	}
	if (m_phase == WM_PHASE_LEVELS)
	{
		LevelsButton(message);
		return;
	}
	if (m_phase == WM_PHASE_HUBS)
	{
		HubsButton(message);
		return;
	}
	if (m_phase == WM_PHASE_GAME)
	{
		HubsBegin(TRUE);
		ChangePhase(WM_PHASE_HUBS);
		return;
	}
	if (m_phase == WM_PHASE_IMPORT)
	{
		ImportButton(message);
		return;
	}
	if (m_phase == WM_PHASE_MAPS)
	{
		MapsButton(message);
		return;
	}
	if (IsKeysPage())
	{
		KeysButton(message);
		return;
	}
	if (m_phase == WM_PHASE_INFO) // not in the original
	{
		if (message != WM_BATTLELEVEL || m_bBuildOfficialMissions) return;
		m_pDecor->SetBattleLevel(!m_pDecor->IsBattleLevel()); // without a file, it is the new level of InitDecor
		m_pDecor->Write(m_gamer, GetWorld(), TRUE);
		ChangePhase(WM_PHASE_INFO);
		return;
	}
	if (m_phase == WM_PHASE_CHEAT) // not in the original
	{
		for (int i = 0; i < NBCHEAT; i++)
		{
			if (message != (int)GetCheatButton(i)) continue;
			UseCheat(i);
			return;
		}
		if (message == WM_CHEATMORE || message == WM_CHEATLESS)
		{
			g_cheatPage = max(0, min(NBCHEATPAGE - 1, g_cheatPage + ((message == WM_CHEATMORE) ? 1 : -1)));
			m_textToolTips[0] = 0; // this button can be gone now
		}
		if (message == WM_CHEATALL && CheatCanBeForAll())
		{
			SetSetting(SET_COOPCHEATALL, !CheatIsForAll());
			UpdateCheats();
			LobbyTip();
			m_pSound->PlayImage(CheatIsForAll() ? SOUND_RESSORT : SOUND_JUMPEND, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1);
		}
		if (message == WM_CHEATOTHERS && CheatCanBeForAll())
		{
			SetSetting(SET_COOPCHEAT, !CoopGetOption(COOPOPTION_CHEAT));
			CoopSetOption(COOPOPTION_CHEAT, !CoopGetOption(COOPOPTION_CHEAT)); // see CheatRight
			UpdateCheats();
			LobbyTip();
			m_pSound->PlayImage(CoopGetOption(COOPOPTION_CHEAT) ? SOUND_RESSORT : SOUND_JUMPEND, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1);
		}
		return;
	}
	if (m_phase == WM_PHASE_GAMER && (message == WM_SAVEPREV || message == WM_SAVENEXT)) // not in the original
	{
		SavePage((message == WM_SAVEPREV) ? -1 : 1);
		return;
	}
	if (m_phase == WM_PHASE_GAMER && message >= WM_BUTTON1 && message < WM_BUTTON1 + SAVEPAGE)
	{
		if (SaveAt(message - WM_BUTTON1) == 0) return;
		m_gamer = SaveAt(message - WM_BUTTON1);
		SavesChange();
		ReadInfo(m_gamer);
		SetSetting(SET_LASTSAVE, m_gamer); // not in the original
	}
	if (m_phase == WM_PHASE_NAMEGAMER && message == WM_PHASE_DONAMEGAMER)
	{
		if (strcmp(m_name, m_textInput) != 0) CopyForget(m_gamer); // not in the original
		strcpy(m_name, m_textInput);
		WriteInfo(m_gamer);
		ChangePhase(WM_PHASE_GAMER);
	}
	if (m_phase == WM_PHASE_NAMEDESIGN && message == WM_PHASE_DONAMEDESIGN)
	{
		m_pDecor->SetMissionTitle(m_textInput);
		ChangePhase(WM_PHASE_INFO);
	}
	if (m_phase == WM_PHASE_CLEARGAMER && message == WM_PHASE_DOCLEARGAMER)
	{
		ClearGamer(m_gamer);
		ChangePhase(WM_PHASE_GAMER);
	}
	if (m_phase == WM_PHASE_CLEARDESIGN && message == WM_PHASE_DOCLEARDESIGN)
	{
		m_pDecor->DeleteMission(m_gamer, GetWorld(), !m_bBuildOfficialMissions);
		if (!m_bBuildOfficialMissions && !LevelIsThere(m_gamer, GetWorld())) HubsLevelGone(m_gamer, GetWorld()); // not in the original
		ChangePhase(WM_PHASE_INFO);
	}
	if (m_phase == WM_PHASE_MUSIC)
	{
		TuneButton(message); // original: SetMusic, then ChangePhase
	}
	if (m_phase == WM_PHASE_REGION || m_phase == WM_PHASE_REGIONFIRST)
	{
		if (message >= WM_BUTTON1 && message <= WM_BUTTON32)
		{
			m_pDecor->SetRegion(message - WM_BUTTON1 + (m_phase == WM_PHASE_REGIONFIRST ? REGION_FIRST : 0));
			ChangePhase(m_phase);
		}
		if (message >= WM_DIMS1 && message <= WM_DIMS4)
		{
			SetState(WM_DIMS1, 0);
			SetState(WM_DIMS2, 0);
			SetState(WM_DIMS3, 0);
			SetState(WM_DIMS4, 0);
			SetState(message, 1);
			SizeReady(); // not in the original
			if (message == WM_DIMS1) m_pDecor->SetDim(POINT( g_celX, g_celY ));
			if (message == WM_DIMS2) m_pDecor->SetDim(POINT( g_celX, 0 ));
			if (message == WM_DIMS3) m_pDecor->SetDim(POINT( 0, g_celY ));
			if (message == WM_DIMS4) m_pDecor->SetDim(POINT( 0, 0 ));
		}
	}
	if (m_phase == WM_PHASE_SESSION) SessionButton(message); // not in the original
	if (m_phase == WM_PHASE_MULTI)
	{
		// not like the original: the host tells everybody what has changed, and all show it then (BattleChange)
		if (BattleGetPlayer(message) != -1)
		{
			if (message < WM_BUTTON11) CoopNextTeam();
			else CoopTick();
		}
		if (message == WM_BUTTON15) BattleNextList();
		if ((message >= WM_BUTTON19 && message <= WM_BUTTON21) || message == WM_BUTTON27) CoopButton(message);
		if (message == WM_BUTTON29 || message == WM_BUTTON30 || message == WM_BUTTON39) CoopButton(message);
		if (message == WM_BUTTON37 || message == WM_BUTTON38) CoopButton(message);
	}
	if (m_phase == WM_PHASE_READDESIGN)
	{
		BOOL bBuild;
		char out[100];
		char file[MAX_PATH + 10];
		if (message >= WM_BUTTON1 && message <= WM_BUTTON6)
		{
			m_fileIndex = m_filePageOffset + message - WM_BUTTON1;
		}
		if (message == WM_BUTTON10)
		{
			choice = m_filePageOffset;
			m_filePageOffset = choice - 6;
			if (choice - 6 < 0)
				m_filePageOffset = 0;
		}
		if (message == WM_BUTTON11)
			m_filePageOffset += 6;
		if (message == WM_PHASE_DOREADDESIGN)
		{
			AddUserExportPath(file, g_pUserFile[m_fileIndex]);
			bBuild = !m_bBuildOfficialMissions;
			m_pDecor->GetMissionPath(out, m_gamer, GetWorld(), bBuild);
			DWORD number = VersionBefore(out); // not in the original
			CopyMission(file, out);
			LevelPutNumber(out, number); // not in the original, like the next one
			m_pDecor->ImportMission(out);
			HubMapDoors(out, NULL); // not in the original: its doors would lead to other levels here
			ChangePhase(WM_PHASE_INFO);
		}
		SetHide(WM_BUTTON10, m_filePageOffset == 0);
		SetHide(WM_BUTTON11, (m_nbFiles + 5) / 6 * 6 <= m_filePageOffset + 6);  // original: 0x421b40 (phase 0x618)
		for (int k = 0; k < 6; k++)
		{
			if (m_filePageOffset + k >= m_nbFiles)
			{
				SetHide(k + WM_BUTTON1, 1);
			}
			else
			{
				SetHide(k + WM_BUTTON1, 0);
				SetState(k + WM_BUTTON1, m_filePageOffset + k == m_fileIndex);
			}
		}
	}
	if (m_phase == WM_PHASE_WRITEDESIGN)
	{
		if (message == WM_BUTTON10)
		{
			m_filePageOffset -= 12;
			if (m_filePageOffset < 0) m_filePageOffset = 0;
		}
		if (message == WM_BUTTON11) m_filePageOffset += 12;
		if (message == WM_PHASE_DOWRITEDESIGN)
		{
			char str[256];
			char filename[256];
			if (HubIsExport()) // not in the original
			{
				if (HubDoExport()) ChangePhase(WM_PHASE_INFO);
				return;
			}
			AddUserExportPath(str, m_textInput);
			m_pDecor->GetMissionPath(filename, m_gamer, GetWorld(), !m_bBuildOfficialMissions);
			if (m_bBuildOfficialMissions && !IsFile(filename))
			{
				// not in the original: the level has not been changed, so there is no file of it that
				// also tells which game its background comes from
				m_pDecor->Write(m_gamer, GetWorld(), FALSE);
				CopyMission(filename, str);
				m_pDecor->DeleteMission(m_gamer, GetWorld(), FALSE);
			}
			else
			{
				CopyMission(filename, str);
				if (MakerIsMine() && GetNetName() != NULL) LevelPutMaker(str, GetNetName()); // not in the original
			}
			ChangePhase(WM_PHASE_INFO);
		}
		SetHide(WM_BUTTON10, m_filePageOffset == 0);
		SetHide(WM_BUTTON11, m_filePageOffset + 12 >= 12 * ((m_nbFiles + 11) / 12));
	}
	if (m_phase == WM_PHASE_GAMEREAD || m_phase == WM_PHASE_GAMEREADp || m_phase == WM_PHASE_COOPREAD) // original: without the last one
	{
		if (message >= WM_BUTTON1 && message <= WM_BUTTON6)
		{
			m_fileIndex = message - WM_BUTTON1;
			ReadAll();
			for (int n = 0; n < 6; n++)
			{
				SetState(n + WM_BUTTON1, n == m_fileIndex);
			}
			SetEnable(WM_BUTTON20, GetState(m_fileIndex + WM_BUTTON1));
		}
		if (message == WM_BUTTON20 && CurrentRead(m_fileIndex))  // original: 0x42247d
			ChangePhase(WM_PHASE_PLAY);
	}
	if (m_phase == WM_PHASE_GAMEWRITE)
	{
		if (message >= WM_BUTTON1 && message <= WM_BUTTON6)  // original: 0x4224a2
		{
			m_fileIndex = message - WM_BUTTON1;
			ReadAll();
			for (int n = 0; n < 6; n++)
			{
				SetState((n + WM_BUTTON1), n == m_fileIndex);
			}
			SetEnable(WM_BUTTON20, GetState(m_fileIndex + WM_BUTTON1));
		}
		if (message == WM_BUTTON20 && CurrentWrite(m_fileIndex))
		{
			ChangePhase(WM_PHASE_PLAY);
		}
	}
	if (m_phase == WM_PHASE_SETUP || m_phase == WM_PHASE_SETUPp)
	{
		int volume = m_pSound->GetAudioVolume();
		int midi = m_pSound->GetMidiVolume();
		if (message == WM_BUTTON1)
		{
			if (volume > 0)
				m_pSound->SetAudioVolume(volume - 1);
		}
		if (message == WM_BUTTON2)
		{
			if (volume < 20)
				m_pSound->SetAudioVolume(volume + 1);
		}
		if (message == WM_BUTTON3)
		{
			if (midi > 0)
			{
				m_pSound->SetMidiVolume(midi - 1);
				m_pSound->SuspendMusic();
			}
		}
		if (message == WM_BUTTON4)
		{
			if (midi < 20)
			{
				m_pSound->SetMidiVolume(midi + 1);
				m_pSound->SuspendMusic();
			}
		}
		if (message == WM_BUTTON5 && m_pPixmap->GetTrueColorBack())
		{
			m_pPixmap->SetTrueColorBack(FALSE);
			LoadImageFromDisc();  // original: 0x421b40 calls 0x422730
			SetState(WM_BUTTON5, 1);
			SetState(WM_BUTTON6, 0);
		}
		if (message == WM_BUTTON6 && !m_pPixmap->GetTrueColorBack())
		{
			m_pPixmap->SetTrueColorBack(TRUE);
			LoadImageFromDisc();  // original: 0x421b40 calls 0x422730
			SetState(WM_BUTTON5, 0);
			SetState(WM_BUTTON6, 1);
		}
		if (message == WM_BUTTON13 && m_pPixmap->GetTrueColorDecor())
		{
			m_pPixmap->SetTrueColorDecor(FALSE);
			LoadImageFromDisc();  // original: 0x421b40 calls 0x422730
			SetState(WM_BUTTON13, 1);
			SetState(WM_BUTTON14, 0);
		}
		if (message == WM_BUTTON14 && !m_pPixmap->GetTrueColorDecor())
		{
			m_pPixmap->SetTrueColorDecor(TRUE);
			LoadImageFromDisc();  // original: 0x421b40 calls 0x422730
			SetState(WM_BUTTON13, 0);
			SetState(WM_BUTTON14, 1);
		}
		if (message >= WM_BUTTON7 && message <= WM_BUTTON12)
		{
			m_joyIndex = message - WM_BUTTON7;
			if (message > WM_BUTTON7) m_joyID = m_joyIDList[message - WM_BUTTON7 - 1];  // original: 0x422719
		}
		if (message == WM_BUTTON15) StepZoom(-1);
		if (message == WM_BUTTON16) StepZoom(1);
		if (message == WM_BUTTON17) SetOriginalView(!GetOriginalView());
		if (message == WM_BUTTON18) SetFixedRatio(!GetFixedRatio());
		if (message == WM_BUTTON19) SetIntegerScale(!GetIntegerScale());
		if (message == WM_BUTTON21) ToggleFullScreen(m_hWnd);
		if (message == WM_BUTTON26) StepFrameRate(-1);
		if (message == WM_BUTTON27) StepFrameRate(1);
		for (int i = 0; i < MAXCOLOR; i++)
		{
			if (message == GetColorButton(i)) SetSetting(SET_BLUPICOLOR, i);
		}

		// not in the original: keeps what has been changed
		if (message >= WM_BUTTON1 && message <= WM_BUTTON4)
		{
			SetSetting(SET_SOUND, m_pSound->GetAudioVolume());
			SetSetting(SET_MUSIC, m_pSound->GetMidiVolume());
		}
		if (message == WM_BUTTON5 || message == WM_BUTTON6) SetSetting(SET_COLORBACK, m_pPixmap->GetTrueColorBack());
		if (message == WM_BUTTON13 || message == WM_BUTTON14) SetSetting(SET_COLORDECOR, m_pPixmap->GetTrueColorDecor());
		if (message >= WM_BUTTON7 && message <= WM_BUTTON12) SetSetting(SET_INPUT, m_joyIndex == 0 ? 0 : m_joyID + 1);
	}
}

BOOL CEvent::ClearGamer(int gamer)
{
	char filename[MAX_PATH];

	m_6d30 = 0;
	sprintf(filename, "data\\info%.3d.blp", gamer);
	AddUserPath(filename);
	remove(filename);
	GetProgressPath(filename, gamer); // not in the original
	AddUserPath(filename);
	remove(filename);
	sprintf(filename, "data\\hubs%.3d.blp", gamer);
	AddUserPath(filename);
	remove(filename);
	HubsForget();
	CopyForget(gamer);
	return TRUE;
}

BOOL CEvent::CheckWorld1()
{
#if REQUIRE_CD
	FILE* file;
	char buf[260];

	strcpy(buf, "data\\world001.blp");
	AddCDPath(buf);
	file = fopen(buf, "rb");
	if (file)
	{
		fclose(file);
		return TRUE;
	}
	return FALSE;
#else
	return TRUE;
#endif
}

BOOL CEvent::CopyMission(char *srcFileName, char *dstFileName)
{
	FILE *srcFile = NULL;
	FILE *destFile = NULL;
	size_t num;
	BOOL bOK = TRUE;
	void *buffer = malloc(2560);

	if (buffer)
	{
		srcFile = fopen(srcFileName, "rb");
		if (!srcFile) goto die;
		destFile = fopen(dstFileName, "wb");
		if (destFile)
		{

#if LEGACY_CODE && defined(_IOERR)
			// original code relies on implementation-specific behavior.
			// incompatible with modern toolsets.
			do
			{
				num = fread(buffer, 1, 2560, srcFile);
				if (srcFile->_flag & _IOERR) break;
				if (num <= 0)
				{
					bOK = FALSE;
					break;
				}
				fwrite(buffer, 1, num, destFile);
			} while (!(destFile->_flag & _IOERR));
#else
			do
			{
				num = fread(buffer, 1, 2560, srcFile);
				if (ferror(srcFile)) break; // *
				if (num <= 0)
				{
					bOK = FALSE;
					break;
				}
				fwrite(buffer, 1, num, destFile);
			} while (!ferror(destFile)); // *
#endif // _LEGACY

		}
	}
	if (srcFile) fclose(srcFile);
die:
	if (destFile) fclose(destFile);
	if (buffer) free(buffer);
	return bOK;
	
}

void CEvent::NetAdjustLobbyButtons()
{
	int nbReady = 0;
	BOOL allReady = TRUE;

	for (int i = 0; i < MAXCOOP; i++) // original: MAXNETPLAYER
	{
		NetPlayer* pPlayer = &m_pNetwork->m_players[i];
		int team = BattleGetButton(i, FALSE);
		int tick = BattleGetButton(i, TRUE);
		m_buttons[GetButtonIndex(team)].SetPos(BattleGetPos(i, FALSE)); // not in the original, like the next one
		m_buttons[GetButtonIndex(tick)].SetPos(BattleGetPos(i, TRUE));
		if (pPlayer->bIsPresent)
		{
			SetHide(team, FALSE);
			SetHide(tick, FALSE);
			SetEnable(team, pPlayer->dpid == m_pNetwork->m_dpid && !pPlayer->ready);
			SetEnable(tick, pPlayer->dpid == m_pNetwork->m_dpid);  // original: 0x41d2d0 (second SetEnable)
			int icon = pPlayer->team + 108;
			SetIconMenu(team, &icon, (pPlayer->team < MAXTEAM) ? 1 : 0); // see BattleDrawPlayers for the other teams
			if (pPlayer->ready)
			{
				icon = 91;
				SetIconMenu(tick, &icon, 1);
				++nbReady;
			}
			else
			{
				icon = 90;
				SetIconMenu(tick, &icon, 1);
				allReady = FALSE;
			}
		}
		else
		{
			SetHide(team, TRUE);
			SetHide(tick, TRUE);
		}
	}

	// not in the original: some of them can still be in the last battle
	if (CoopGetState() != COOP_LOBBY) allReady = FALSE;

	// not in the original
	int game = (CoopGetMission() > COOP_CUSTOM) ? IC_BT_DESIGN : (CoopGetGame() == GAME_FIRST) ? IC_BT_TEAM1 : IC_BT_TEAM2; // "1" and "2"
	SetIconMenu(WM_BUTTON15, &game, 1);
	SetHide(WM_BUTTON15, !m_pNetwork->IsHost());

	if (m_pNetwork->IsHost())
	{
#if _DEMO || _VALUE
		SetDemo(WM_PREV, TRUE);
		SetDemo(WM_NEXT, TRUE);
#else
		SetEnable(WM_PREV, BattleIsLevel(-1) && !(allReady && nbReady > 1) && CoopGetState() == COOP_LOBBY);
		SetEnable(WM_NEXT, BattleIsLevel(1) && !(allReady && nbReady > 1) && CoopGetState() == COOP_LOBBY); // original: 12
		SetEnable(WM_BUTTON15, !(allReady && nbReady > 1) && CoopGetState() == COOP_LOBBY); // not in the original
#endif
		SetEnable(WM_PHASE_DP_STARTMULTI, allReady && nbReady > 1);
	}
	else
	{
		SetHide(WM_PREV, TRUE);
		SetHide(WM_NEXT, TRUE);
		SetHide(WM_PHASE_DP_STARTMULTI, TRUE);
	}
}

BOOL CEvent::CurrentRead(int rank)
{
	char buf[100];
	int mission;
	BOOL bPrivate;
	
	// not in the original
	if (CoopIsOn())
	{
		if (CoopReadSaved(rank)) g_coopIndex = rank;
		return FALSE; // the page changes when the level is there: COOPEVENT_LEVEL
	}
	int game = GetGame();
	ChooseGame(m_pDecor->GetSavedGame(m_gamer, rank));

	if (m_pDecor->CurrentRead(m_gamer, rank, &mission, &bPrivate))
	{
		m_bPrivate = bPrivate;
		if (!HubGameIsOn()) SetMission(mission); // original: always
		else if (HubGameIsHub()) // more of its doors can be open now
		{
			if (HasAllMissions()) m_pDecor->HubOpenAll();
			m_pDecor->HubGates();
		}
		m_saveIndex = rank;
		SoloNew(HubGameIsOn() ? g_hubGame.owner : m_gamer, m_name, TRUE);
		return TRUE;
	}
	ChooseGame(game);
	return FALSE;
}

// Passe les images d'introduction.

void CEvent::IntroStep()
{
	m_introTime++;

	if (m_introTime > 20 * 3)
	{
		if (m_phase == WM_PHASE_INTRO1)
		{
			ChangePhase(WM_PHASE_INTRO2);
			return;
		}

		if (m_phase == WM_PHASE_INTRO2)
		{
			ChangePhase(WM_PHASE_INIT);
			return;
		}
	}
}