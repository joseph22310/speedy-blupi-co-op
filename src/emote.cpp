// Emote.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <math.h>
#include "coop.h"
#include "decor.h"
#include "dectables.h"
#include "colors.h"
#include "emote.h"
#include "event.h"
#include "keys.h"
#include "misc.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "share.h"
#include "sound.h"
#include "step.h"
#include "text.h"
#include "view.h"

/////////////////////////////////////////////////////////////////////////////
// The emotes

#define EL			1000		// this icon is one of CHELEMENT
#define MAXBEGIN	7
#define MAXMIDDLE	14
#define MAXEND		14
#define MAXCUE		3

enum // what belongs to an emote, besides the pictures of Blupi
{
	EFFECT_NONE,
	EFFECT_STING,			// he sways, with stars at the beginning and at the end
	EFFECT_DROWN,			// at the end he lies on the ground: in the water, he is above it
	EFFECT_SWIM,			// the same all the time
	EFFECT_FIRE,			// the fire of the lava
	EFFECT_BOOM,			// an explosion
	EFFECT_CRUSH,			// dust and stars
	EFFECT_SAW,				// dust
	EFFECT_ANGEL,			// an angel flies up
	EFFECT_TELEPORT			// the flashes of a teleporter
};

typedef struct
{
	short	icon;
	short	time;			// how many steps it is shown (0: no icon)
}
Frame;

typedef struct
{
	short	sound;			// 0: none
	short	when;			// at which step
	short	every;			// and again after so many steps (0: only once)
}
Cue;

typedef struct
{
	short	text;				// its name
	short	icon;				// its picture in the bubble
	short	effect;
	short	repeat;				// how many times the middle part is shown (0: until he does something else)
	Frame	begin[MAXBEGIN];
	Frame	middle[MAXMIDDLE];
	Frame	end[MAXEND];
	Cue		cue[MAXCUE];
}
Emote;

// The frames are those of table_blupi, or are put together from them. An emote with an end has less than
// 256 steps, and one without an end less than 256 before it begins again: see CoopSample.

static const Emote table_emote[] =
{
	{ TX_EMOTE_WAVE, 47, EFFECT_NONE, 3,
		{ {1,2} }, { {25,2},{29,2},{46,2},{47,2},{46,2},{29,2} }, { {1,2} },
		{ {SOUND_BYE,1} } },
	{ TX_EMOTE_HOORAY, 43, EFFECT_NONE, 9,
		{ {1,2},{2,2} }, { {41,2},{42,2},{43,2} }, { {2,2},{1,2} },
		{ {SOUND_ENDOK,2} } },
	{ TX_EMOTE_TADA, 107, EFFECT_NONE, 1,
		{ {105,2},{106,2} }, { {107,22} }, { {106,2},{105,2} },
		{ {SOUND_PERSOTAKE,2} } },
	{ TX_EMOTE_YES, 33, EFFECT_NONE, 3,
		{ {0,1} }, { {33,2},{34,2},{33,2},{0,3} }, { {0,1} },
		{ {SOUND_UP,1} } },
	{ TX_EMOTE_NO, 1, EFFECT_NONE, 4,
		{ {1,2} }, { {2,1},{3,2},{2,1},{1,2} }, { {1,2} },
		{ {SOUND_ERROR,1} } },
	{ TX_EMOTE_THERE, 28, EFFECT_NONE, 4,
		{ {26,2},{172,1} }, { {28,5},{172,2} }, { {28,4},{172,1},{26,2} },
		{ {SOUND_LOOKUP,2} } },
	{ TX_EMOTE_LAUGH, 227, EFFECT_NONE, 3,
		{ {1,2} }, { {227,2},{228,2},{229,2},{228,2},{227,2},{226,2} }, { {227,2},{1,2} },
		{ {SOUND_PERSOPOSE,2} } },
	{ TX_EMOTE_GIGGLE, 288, EFFECT_NONE, 5,
		{ {1,2} }, { {288,2},{289,2},{290,3},{289,1} }, { {1,2} },
		{ {SOUND_OUF2,3},{SOUND_OUF2,21} } },
	{ TX_EMOTE_TONGUE, 264, EFFECT_NONE, 9,
		{ {0,0} }, { {263,1},{264,1},{265,1},{264,1} }, { {263,2} },
		{ {SOUND_MOCKERY,1} } },
	{ TX_EMOTE_TONGUES, 286, EFFECT_NONE, 2,
		{ {0,0} }, { {263,1},{264,1},{265,1},{264,1},{263,1},{264,1},{265,1},{264,1},{263,1},{264,1},{265,1},{264,1},{1,2},{2,2} },
		{ {3,2},{285,1},{286,1},{287,1},{286,1},{285,1},{286,1},{287,1},{286,1},{285,1},{286,1},{287,1},{286,1},{3,2} },
		{ {SOUND_MOCKERY,1},{SOUND_MOCKERY,34} } },

	{ TX_EMOTE_BORED, 137, EFFECT_NONE, 0,
		{ {135,2},{136,2} }, { {137,8},{138,2},{137,3},{138,2},{137,3},{138,2},{137,3},{138,2} }, { {0,0} },
		{ {SOUND_PATIENT,12,10},{SOUND_PATIENT,17,25} } },
	{ TX_EMOTE_ANGRY, 230, EFFECT_NONE, 5,
		{ {135,2},{136,2},{137,2} }, { {231,4},{230,2} }, { {231,4},{137,2},{136,2},{135,2} },
		{ {SOUND_OUF3,1} } },
	{ TX_EMOTE_OHNO, 179, EFFECT_NONE, 3,
		{ {135,1},{177,2} }, { {178,2},{179,2},{180,2},{179,2} }, { {178,2},{177,2},{135,1} },
		{ {SOUND_JUMPAIE,0} } },
	{ TX_EMOTE_PHEW, 224, EFFECT_NONE, 1,
		{ {1,2} }, { {222,4},{223,2},{224,2},{225,5},{224,1},{223,1},{222,3},{223,2},{224,2},{225,3} }, { {1,2} },
		{ {SOUND_OUF1,3} } },
	{ TX_EMOTE_TREMBLE, 232, EFFECT_NONE, 26,
		{ {135,2},{136,2},{137,2} }, { {232,1},{233,1} }, { {137,2},{136,2},{135,2} },
		{ {SOUND_OUF4,1} } },
	{ TX_EMOTE_WHOA, 171, EFFECT_NONE, 5,
		{ {0,1} }, { {169,1},{26,1},{170,1},{27,1},{171,1},{28,1},{172,1},{0,1} }, { {0,1} },
		{ {SOUND_VERTIGO,1},{SOUND_VERTIGO,21} } },
	{ TX_EMOTE_SULK, 269, EFFECT_NONE, 1,
		{ {0,1},{268,2} }, { {269,46} }, { {268,2},{0,1} },
		{ {SOUND_TURN,1},{SOUND_TURN,49} } },
	{ TX_EMOTE_LOOKUP, 44, EFFECT_NONE, 1,
		{ {0,0} }, { {44,34} }, { {0,1} },
		{ {SOUND_LOOKUP,2} } },
	{ TX_EMOTE_DUCK, 35, EFFECT_NONE, 1,
		{ {33,1},{34,1} }, { {35,34} }, { {34,1},{33,1} },
		{ {SOUND_DOWN,2},{SOUND_UP,36} } },
	{ TX_EMOTE_PUSH, 51, EFFECT_NONE, 7,
		{ {0,0} }, { {49,1},{50,1},{51,1},{52,1},{53,1},{54,1} }, { {0,1} },
		{ {SOUND_PUSH,1},{SOUND_PUSH,13},{SOUND_PUSH,25} } },

	{ TX_EMOTE_DANCE, 163, EFFECT_NONE, 0,
		{ {1,2} },
		{ {106,2},{107,2},{108,2},{107,2},{106,2},{107,2},{108,2},{107,2},{43,2},{41,2},{43,2},{41,2},{43,2},{41,2} },
		{ {0,0} },
		{ {SOUND_NEW,2} } },
	{ TX_EMOTE_MONKEY, 163, EFFECT_NONE, 5,
		{ {144,2},{143,2},{151,2} }, { {162,2},{163,2},{164,2},{163,2} }, { {162,2},{151,2},{143,2},{144,2} },
		{ {SOUND_SINGE,6} } },
	{ TX_EMOTE_SPIN, 270, EFFECT_NONE, 6,
		{ {1,2},{2,2},{3,2} }, { {4,1},{270,1},{269,1},{268,1},{0,1},{1,1},{2,1},{3,1} }, { {4,2},{270,2},{269,2},{268,2} },
		{ {SOUND_CHARGE,0} } },
	{ TX_EMOTE_JOG, 5, EFFECT_NONE, 9,
		{ {0,0} }, { {5,1},{6,1},{7,1},{8,1},{9,1},{10,1} }, { {0,1} },
		{ {SOUND_JUMPTOC,2,6} } },
	{ TX_EMOTE_SWIM, 80, EFFECT_SWIM, 3,
		{ {0,0} }, { {76,2},{77,2},{78,2},{79,2},{80,2},{81,2},{80,2},{79,2},{78,2},{77,2} }, { {0,0} },
		{ {SOUND_BLUP,1},{SOUND_BLUP,31} } },
	{ TX_EMOTE_LOLLIPOP, 235, EFFECT_NONE, 4,
		{ {1,2} }, { {234,2},{235,2},{236,2},{235,2} }, { {1,2} },
		{ {SOUND_SUCETTE,1} } },
	{ TX_EMOTE_DRINK, 254, EFFECT_NONE, 8,
		{ {0,0} }, { {253,2},{254,2} }, { {0,1} },
		{ {SOUND_DRINK,1} } },
	{ TX_EMOTE_SHOCK, 267, EFFECT_NONE, 15,
		{ {0,0} }, { {266,1},{267,1} },
		{ {EL+40,4},{EL+41,4},{EL+40,7},{EL+41,3},{EL+40,7},{EL+41,3},{EL+40,2} },
		{ {SOUND_ELECTRO,0} } },
	{ TX_EMOTE_BURN, EL+42, EFFECT_FIRE, 5,
		{ {EL+40,12},{EL+41,3},{EL+40,7},{EL+42,3},{EL+43,3},{EL+44,3},{EL+45,3} }, { {EL+46,2},{EL+47,2} }, { {EL+46,2} },
		{ {SOUND_FALL,0} } },
	{ TX_EMOTE_BOOM, EL+40, EFFECT_BOOM, 1,
		{ {0,0} }, { {0,4},{EL+40,24},{EL+41,3},{EL+40,7},{EL+41,3},{EL+40,7} }, { {0,0} },
		{ {SOUND_BOUM,0} } },

	{ TX_EMOTE_DROWN, 95, EFFECT_DROWN, 1,
		{ {93,1},{96,1},{98,1},{94,1},{95,1},{93,1} },
		{ {95,1},{98,1},{93,1},{94,1},{96,2},{94,2},{98,2},{93,2},{97,2},{94,3},{96,3},{93,4},{94,5},{97,5} },
		{ {76,10},{79,2},{76,4},{79,2},{76,16} },
		{ {SOUND_DROWN,0} } },
	{ TX_EMOTE_GLUE, EL+170, EFFECT_NONE, 4,
		{ {0,0} }, { {EL+168,2},{EL+169,2},{EL+170,2},{EL+171,2},{EL+170,2},{EL+169,2} }, { {EL+168,2} },
		{ {SOUND_GLU,0} } },
	{ TX_EMOTE_CRUSH, 320, EFFECT_CRUSH, 2,
		{ {320,14} }, { {319,2},{318,2},{317,2},{318,2},{319,2},{320,2},{321,2},{322,2},{323,2},{322,2},{321,2},{320,2} }, { {320,6} },
		{ {SOUND_ECRASE,0},{SOUND_RESSORT,66} } },
	{ TX_EMOTE_STING, 293, EFFECT_STING, 5,
		{ {0,0} }, { {291,2},{292,2},{293,2},{294,2},{295,2},{294,2},{293,2},{292,2} }, { {291,2} },
		{ {SOUND_JUMPAIE,0},{SOUND_RESSORT,77} } },
	{ TX_EMOTE_SAW, 330, EFFECT_SAW, 1,
		{ {324,1},{325,1},{324,1},{325,1},{324,1},{325,1} },
		{ {324,1},{325,1},{324,1},{325,1},{324,2},{325,2},{326,2},{327,2},{328,2},{329,2},{330,2},{331,2},{332,2},{333,2} },
		{ {334,2},{333,2},{332,2},{331,2},{330,2},{329,3},{330,3},{331,3},{332,3},{331,3},{330,3},{329,12} },
		{ {SOUND_SCIE,0} } },
	{ TX_EMOTE_ANGEL, EL+233, EFFECT_ANGEL, 1,
		{ {325,2},{326,2},{327,2},{328,2} }, { {329,90} }, { {328,2},{327,2},{326,2},{325,2} },
		{ {SOUND_ANGEL,6} } },
	{ TX_EMOTE_TELEPORT, 2, EFFECT_TELEPORT, 8,
		{ {1,2},{2,2},{3,2},{4,2},{270,2},{269,2} }, { {268,1},{0,1},{1,1},{2,1},{3,1},{4,1},{270,1},{269,1} }, { {268,2},{0,2} },
		{ {SOUND_TELEPORTE,0} } },
	{ TX_EMOTE_DEAD, 334, EFFECT_NONE, 0,
		{ {325,2},{326,2},{327,2},{328,2},{331,2},{332,2} }, { {333,8},{334,28} }, { {0,0} },
		{ {SOUND_ENDKO,4} } },
};

#define NBEMOTE		((int)(sizeof(table_emote) / sizeof(table_emote[0])))

static int GetTime(const Frame* pFrame, int max)
{
	int		i, time = 0;

	for (i = 0; i < max; i++) time += pFrame[i].time;
	return time;
}

static int GetBegin(const Emote* pEmote)
{
	return GetTime(pEmote->begin, MAXBEGIN);
}

static int GetMiddle(const Emote* pEmote)
{
	return GetTime(pEmote->middle, MAXMIDDLE);
}

// An emote without an end goes on with its middle part, and time stays the same as the first time then.

static int GetStep(const Emote* pEmote, int time)
{
	int		begin = GetBegin(pEmote);

	if (pEmote->repeat == 0 && time > begin) time = begin + (time - begin) % GetMiddle(pEmote);
	return time;
}

static int GetTotal(const Emote* pEmote)
{
	return GetBegin(pEmote) + GetMiddle(pEmote) * max(pEmote->repeat, 1) + GetTime(pEmote->end, MAXEND);
}

static int GetFrame(const Frame* pFrame, int max, int time)
{
	int		i, icon = 0;

	for (i = 0; i < max && pFrame[i].time > 0; i++)
	{
		icon = pFrame[i].icon;
		time -= pFrame[i].time;
		if (time < 0) break;
	}
	return icon;
}

static int GetEmoteIcon(const Emote* pEmote, int time)
{
	int		begin = GetBegin(pEmote), middle = GetMiddle(pEmote);

	if (time < begin) return GetFrame(pEmote->begin, MAXBEGIN, time);
	time -= begin;
	if (pEmote->repeat == 0 || time < middle * pEmote->repeat) return GetFrame(pEmote->middle, MAXMIDDLE, time % middle);
	return GetFrame(pEmote->end, MAXEND, time - middle * pEmote->repeat);
}

// The same icon when he looks to the left, like in BlupiSearchIcon.

static int GetLeftIcon(int icon)
{
	if (icon >= EL + 168 && icon <= EL + 171) return icon + 4;
	if (icon >= EL) return icon;
	if (icon == 144) icon = 158;
	if (icon == 143) icon = 145;
	if (icon == 151) icon = 146;
	return table_mirror[icon];
}

// Sounds that don't go on when the emote is over before its end. The others are short.

static BOOL IsLong(int sound)
{
	switch (sound)
	{
	case SOUND_FALL:
	case SOUND_NEW:
	case SOUND_BOUM:
	case SOUND_ENDKO:
	case SOUND_ENDOK:
	case SOUND_DROWN:
	case SOUND_SINGE:
	case SOUND_OUF4:
	case SOUND_SUCETTE:
	case SOUND_GLU:
	case SOUND_CHARGE:
	case SOUND_ELECTRO:
	case SOUND_PERSOPOSE:
	case SOUND_MOCKERY:
	case SOUND_ECRASE:
	case SOUND_TELEPORTE:
	case SOUND_ANGEL:
	case SOUND_SCIE:
	case SOUND_DRINK:
		return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// For a Blupi who is no player (npc.h). emote is from 0 on, and time in steps.

int EmoteGetNb()
{
	return NBEMOTE;
}

int EmoteGetName(int emote)
{
	return table_emote[emote].text;
}

int EmoteGetPicture(int emote, int* pChannel)
{
	*pChannel = (table_emote[emote].icon >= EL) ? CHELEMENT : CHBLUPI;
	return table_emote[emote].icon%EL;
}

int EmoteGetSteps(int emote, BOOL* pbEndless)
{
	*pbEndless = (table_emote[emote].repeat == 0);
	return GetTotal(&table_emote[emote]);
}

int EmoteGetIcon(int emote, int time, BOOL bLeft, int* pChannel)
{
	int		icon = GetEmoteIcon(&table_emote[emote], time);

	if (bLeft) icon = GetLeftIcon(icon);
	*pChannel = (icon >= EL) ? CHELEMENT : CHBLUPI;
	return icon % EL;
}

// The sound that begins with this step, or 0

int EmoteGetCue(int emote, int time)
{
	const Cue*	pCue = table_emote[emote].cue;
	int			i, sound = 0;

	for (i = 0; i < MAXCUE; i++)
	{
		if (pCue[i].sound == 0 || time < pCue[i].when) continue;
		if (time == pCue[i].when || (pCue[i].every != 0 && (time - pCue[i].when) % pCue[i].every == 0)) sound = pCue[i].sound;
	}
	return sound;
}

BOOL EmoteIsLong(int sound)
{
	return IsLong(sound);
}

/////////////////////////////////////////////////////////////////////////////
// What Blupi does

#define ASKTIME		20		// how many steps he has to come to a stand after the key

static int		g_emote = -1;		// what he shows, or -1
static int		g_time;				// how many steps he has shown it
static int		g_cueTime;			// the sounds are played up to this step
static double	g_shown;			// the same as g_time for the picture that comes now, see EmoteEffect
static int		g_sound = -1;		// the long sound that can still be heard
static int		g_lift;				// what carries him
static BOOL		g_bCalm = FALSE;	// after an emote: he only stands until he would do so without it
static int		g_ask = -1;			// what he will show
static int		g_askTime;
static int		g_last = 0;			// what he has shown the last time
static int		g_sendEmote = 0;	// for the others: 0 = nothing, 1 = the first emote...
static int		g_sendTime = 0;

/////////////////////////////////////////////////////////////////////////////
// The bubble with all emotes

#define TAPTIME		250		// ms: a shorter time is not enough to choose something
#define SHOWTIME	120		// ms: the bubble can't be seen before, otherwise it would blink each time
#define NBHINT		3		// how many times the keys are explained
#define HINTTIME	60		// steps

static BOOL		g_bKey = FALSE;		// V is down
static BOOL		g_bOpen = FALSE;	// the bubble is there, and the arrow keys are for it
static BOOL		g_bDone = FALSE;	// V has done what it can: nothing more until it is pressed again
static BOOL		g_bMoved;			// he has chosen something
static DWORD	g_keyTime;
static int		g_sel = 0;
static BOOL		g_bHold[4];			// this arrow key has chosen something, and has not come up since
static int		g_wheel;			// how far the mouse wheel has turned since the last picture that it has chosen
static UINT		g_stick = 0;		// the same as g_bHold for the joystick
static DWORD	g_stickTime;
static int		g_nbHint = 0;
static int		g_nbTap = 0;
static BOOL		g_bKnown = FALSE;	// he has chosen something in the bubble
static BOOL		g_bTold = FALSE;

static const int arrow[4] = { VK_LEFT, VK_RIGHT, VK_UP, VK_DOWN };

void EmoteReset()
{
	g_emote = g_ask = g_sound = -1;
	g_bCalm = FALSE;
	g_sendEmote = g_sendTime = 0;
	EmoteClose();
}

BOOL EmoteIsOpen()
{
	return g_bOpen;
}

void EmoteClose()
{
	g_bKey = g_bOpen = FALSE;
	ZeroMemory(g_bHold, sizeof(g_bHold));
}

// While he shows an emote, the waiting and the gestures that he does by himself can't be heard. And a
// sound that he makes now for another reason must go on after the emote.

BOOL EmoteHush(int sound)
{
	if (!CoopIsPlaying()) return FALSE; // he has left the others in the middle of an emote
	if (g_emote != -1 || g_bCalm)
	{
		switch (sound)
		{
		case SOUND_PATIENT:
		case SOUND_OUF1:
		case SOUND_OUF2:
		case SOUND_OUF3:
		case SOUND_OUF4:
		case SOUND_MOCKERY:
			return TRUE;
		}
	}
	if (sound == g_sound) g_sound = -1;
	return FALSE;
}

void EmoteGetSample(BYTE* pEmote, BYTE* pTime)
{
	*pEmote = (BYTE)g_sendEmote;
	*pTime = (BYTE)g_sendTime;
}

BOOL EmoteCheckSample(int emote, int time)
{
	return emote == 0 || (emote <= NBEMOTE && time < GetTotal(&table_emote[emote - 1]));
}

// The next place of another player has not arrived: the emote goes on like before for this many steps.

BYTE EmoteGoOn(int emote, int time, int step)
{
	if (emote <= 0 || emote > NBEMOTE) return 0;
	return (BYTE)min(time + step, GetTotal(&table_emote[emote - 1]) - 1);
}

// Is he on his feet, and has nothing to do?

BOOL CDecor::EmoteIsFree()
{
	if ((!m_blupiFocus && !ShareIsWaiting()) || m_blupiAir || m_blupiNage || m_blupiSurf || m_blupiSuspend || m_blupiVent) return FALSE;
	if (IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase) return FALSE;

	switch (m_blupiAction)
	{
	case ACTION_STOP:
	case ACTION_VERTIGO:
	case ACTION_OUF1a: // these he does by himself while he stands
	case ACTION_OUF1b:
	case ACTION_OUF2:
	case ACTION_OUF3:
	case ACTION_OUF4:
	case ACTION_OUF5:
	case ACTION_MOCKERY:
	case ACTION_MOCKERYi:
	case ACTION_MOCKERYp:
		return TRUE;
	}
	return FALSE;
}

void CDecor::EmoteStart(int emote)
{
	if (emote == g_emote && g_time < 8) return; // the key is pressed again and again
	EmoteStop(TRUE);
	g_emote = emote;
	RecordCount(STAT_EMOTES);
	g_time = 0;
	g_cueTime = -1;
	g_lift = m_blupiTransport;
	if (m_blupiAction == ACTION_MOCKERY || m_blupiAction == ACTION_MOCKERYi) StopSound(SOUND_MOCKERY);
	if (m_blupiAction == ACTION_MOCKERYp || m_blupiAction == ACTION_OUF5) StopSound(SOUND_OUF2);
	if (m_blupiAction == ACTION_OUF4) StopSound(SOUND_OUF4);
}

void CDecor::EmoteStop(BOOL bBefore)
{
	if (g_emote == -1) return;
	if (bBefore && g_sound != -1) StopSound(g_sound);
	g_sound = -1;
	g_emote = -1;
	g_bCalm = TRUE;
}

// After BlupiStep, for each part of a step.

void CDecor::EmoteStep()
{
	const Emote*	pEmote;
	BOOL			bFree = EmoteIsFree();
	int				i, icon;

	if (!CoopIsPlaying()) return;

	// Before a battle, there is no list of the keys.
	if (m_bMulti && !g_bTold && !g_bKnown && g_bStepEnd && m_time >= HINTTIME)
	{
		g_bTold = TRUE;
		CoopTell(TX_EMOTEHINT);
	}

	if (g_emote != -1 && (!bFree || m_keyPress != 0 || m_blupiTransport != g_lift)) EmoteStop(TRUE);
	if (!bFree || m_keyPress != 0) g_bCalm = FALSE;

	if (g_bOpen && !bFree)
	{
		g_bOpen = FALSE;
		g_bDone = TRUE;
	}
	if (g_bKey && !g_bOpen && !g_bDone && bFree && m_keyPress == 0) EmoteOpen();
	if (g_ask != -1 && bFree && m_keyPress == 0)
	{
		EmoteStart(g_ask);
		g_ask = -1;
	}
	if (g_ask != -1 && g_bStepEnd && --g_askTime <= 0) g_ask = -1;

	g_sendEmote = g_sendTime = 0;
	if (g_emote == -1)
	{
		if (!g_bCalm) return;
		if (m_blupiAction == ACTION_VERTIGO || (m_blupiAction == ACTION_STOP && (m_blupiIcon == 0 || m_blupiIcon == 4)))
		{
			g_bCalm = FALSE;
			return;
		}
		icon = 0;
	}
	else
	{
		pEmote = &table_emote[g_emote];
		if (g_cueTime != g_time)
		{
			g_cueTime = g_time;
			for (i = 0; i < MAXCUE; i++)
			{
				const Cue* pCue = &pEmote->cue[i];

				if (pCue->sound == 0 || g_time < pCue->when) continue;
				if (g_time != pCue->when && (pCue->every == 0 || (g_time - pCue->when) % pCue->every != 0)) continue;
				if (g_sound != -1 && g_sound != pCue->sound) StopSound(g_sound);
				m_pSound->PlayImage(pCue->sound, GetPosSound(m_blupiPos), -1);
				ShareEmote(pCue->sound, m_blupiPos);
				g_sound = IsLong(pCue->sound) ? pCue->sound : -1;
			}
		}

		icon = GetEmoteIcon(pEmote, g_time);
		g_shown = GetStep(pEmote, g_time) + (double)g_stepTo / STEPONE;
		g_sendEmote = g_emote + 1;
		g_sendTime = GetStep(pEmote, g_time);
		if (g_bStepEnd)
		{
			g_time++;
			if (pEmote->repeat > 0 && g_time >= GetTotal(pEmote)) EmoteStop(FALSE);
		}
	}

	if ((m_blupiDir == DIR_LEFT) != (m_blupiInvert != FALSE)) icon = GetLeftIcon(icon);
	m_blupiChannel = (icon >= EL) ? CHELEMENT : CHBLUPI;
	m_blupiIcon = icon % EL;
}

/////////////////////////////////////////////////////////////////////////////
// What is around him

// What does this player show in this moment? player = -1 is the own Blupi.

static BOOL GetShown(int player, int* pEmote, double* pTime)
{
	CoopSample	from, to;
	double		part;

	if (player == -1)
	{
		*pEmote = g_sendEmote - 1;
		*pTime = g_shown;
		return *pEmote != -1 && CoopIsPlaying();
	}
	if (!CoopGetPlace(player, &from, &to, &part) || from.emote == 0) return FALSE;
	*pEmote = from.emote - 1;
	*pTime = from.emoteTime + 1;
	if (to.emote == from.emote && to.emoteTime > from.emoteTime) *pTime += (to.emoteTime - from.emoteTime) * part;
	return TRUE;
}

// Where he is drawn.

POINT CDecor::EmotePos(int player, POINT pos)
{
	int		emote;
	double	time;

	return GetShown(player, &emote, &time) ? pos + EmoteGetShift(emote, time) : pos;
}

POINT EmoteGetShift(int emote, double time)
{
	POINT	pos = { 0, 0 };
	double	begin;

	switch (table_emote[emote].effect)
	{
	case EFFECT_STING:
		pos.x += (int)floor(5 * min(time / 6, 1) * sin(time * 2 * 3.14159265 / 16) + 0.5);
		break;
	case EFFECT_DROWN:
		begin = GetBegin(&table_emote[emote]) + GetMiddle(&table_emote[emote]);
		if (time > begin) pos.y += (int)floor(16 * min((time - begin) / 6, 1) + 0.5);
		break;
	case EFFECT_SWIM:
		pos.y += 14 + (int)floor(2 * sin(time * 2 * 3.14159265 / 20) + 0.5);
		break;
	}
	return pos;
}

// Draws an object that the game shows when this really happens. pos is where he is drawn.

void CDecor::EmoteEffect(int player, POINT pos)
{
	int		emote;
	double	time;

	if (GetShown(player, &emote, &time)) EmoteShow(emote, time, pos);
}

void CDecor::EmoteShow(int emote, double time, POINT pos)
{
	POINT	explo = { pos.x - 34, pos.y - 34 };
	int		step, total, i;

	step = max((int)ceil(time) - 1, 0);
	total = GetTotal(&table_emote[emote]);

	switch (table_emote[emote].effect)
	{
	case EFFECT_STING:
		if (step < 12) m_pPixmap->QuickIcon(CHEXPLO, table_explo5[step], explo);
		if (step >= total - 6) m_pPixmap->QuickIcon(CHEXPLO, table_explo6[(step - total + 6) % 6], explo);
		break;
	case EFFECT_FIRE:
		if (step < 20) m_pPixmap->QuickIcon(CHEXPLO, table_explo3[step], explo);
		break;
	case EFFECT_BOOM:
		if (step < 36) m_pPixmap->QuickIcon(CHEXPLO, step / 3, explo);
		break;
	case EFFECT_CRUSH:
	case EFFECT_SAW:
		for (i = -1; i <= 1; i += 2)
		{
			if (step < 16) m_pPixmap->QuickIcon(CHELEMENT, table_invertstart[step / 2], POINT(pos.x + i * (int)floor(time * 3 + 0.5), pos.y));
		}
		if (table_emote[emote].effect == EFFECT_CRUSH && step < 12) m_pPixmap->QuickIcon(CHEXPLO, table_explo5[step], explo);
		break;
	case EFFECT_ANGEL:
		time -= GetBegin(&table_emote[emote]);
		if (time < 0 || step >= total - 8) break;
		pos.y -= (int)floor(time * 3 + 0.5);
		m_pPixmap->SetInk((int)(256 * min((total - 8 - GetBegin(&table_emote[emote]) - time) / 20, 1)));
		m_pPixmap->DrawIcon(-1, CHELEMENT, 230 + (int)time / 2 % 12, pos);
		m_pPixmap->SetInk(256);
		break;
	case EFFECT_TELEPORT:
		if (step < 128) m_pPixmap->QuickIcon(CHEXPLO, table_explo7[step], POINT(pos.x, pos.y - 5));
		break;
	}
}

/////////////////////////////////////////////////////////////////////////////
// The bubble

#define CELL		44
#define CELLZOOM	0.7
#define COLUMNS		10
#define PANELX		8			// between the frame and the pictures
#define PANELY		7
#define PANELTIP	12			// between the bubble and Blupi

void CDecor::EmoteOpen()
{
	g_sel = g_last;
	g_bOpen = TRUE;
	g_bMoved = FALSE;
	g_wheel = 0;
	m_pPixmap->SmallReset();
}

void CDecor::EmoteDraw()
{
	char	text[100];
	POINT	pos, posView = GetPosView(), dim = GetHudDim(), foot;
	RECT	rect, cell;
	int		i, icon, col = COLUMNS, row, dx, dy, channel;
	BOOL	bHint;
	COLORREF	color = GetBlupiColor(m_bMulti ? m_team : CoopGetColor(CoopGetSelf()));

	if (CoopGetPause()) EmoteClose();
	if (!g_bOpen) return;
	if (!g_bMoved && GetTickCount() - g_keyTime < SHOWTIME) return;

	bHint = g_nbHint < NBHINT;
	if (!IsHud()) dim = POINT(LXIMAGE, LYIMAGE);
	row = (NBEMOTE + col - 1) / col;
	dx = col * CELL + 2 * PANELX;
	dy = row * CELL + 2 * PANELY + DIMTEXTY + 2 + (bHint ? DIMLITTLEY : 0);

	// Above Blupi. If there is no room, below him.
	pos.x = m_blupiPos.x + DIMBLUPIX / 2 - posView.x;
	pos.y = m_blupiPos.y - posView.y;
	foot = ViewToHud(POINT(pos.x, pos.y + DIMBLUPIY));
	pos = ViewToHud(pos);
	rect.left = max(4, min(pos.x - dx / 2, dim.x - dx - 4));
	rect.top = pos.y - PANELTIP - dy;
	if (rect.top < 4 && foot.y + PANELTIP + dy <= dim.y - 4)
	{
		rect.top = foot.y + PANELTIP;
		pos = foot;
	}
	rect.top = max(4, min(rect.top, dim.y - dy - 4));
	rect.right = rect.left + dx;
	rect.bottom = rect.top + dy;
	m_pPixmap->DrawBubble(rect, pos, color, 256);

	channel = m_bMulti ? GetBlupiChannel(m_team) : GetChannelColor(CHBLUPI);
	for (i = 0; i < NBEMOTE; i++)
	{
		pos.x = rect.left + PANELX + i % col * CELL;
		pos.y = rect.top + PANELY + i / col * CELL;
		if (i == g_sel)
		{
			cell = RECT(pos.x, pos.y, pos.x + CELL, pos.y + CELL);
			m_pPixmap->DrawCell(cell, color);
		}
		icon = table_emote[i].icon;
		m_pPixmap->IconSmall((icon >= EL) ? CHELEMENT : channel, icon % EL, POINT(pos.x + (CELL - (int)(DIMBLUPIX * CELLZOOM)) / 2, pos.y + (CELL - (int)(DIMBLUPIY * CELLZOOM)) / 2), CELLZOOM);
	}

	LoadString(table_emote[g_sel].text, text, 100);
	pos.x = (rect.left + rect.right) / 2;
	pos.y = rect.top + PANELY + row * CELL + 3;
	DrawTextCenter(m_pPixmap, pos, text, FONTGOLD);
	if (bHint)
	{
		LoadString(TX_EMOTEKEYS, text, 100);
		KeysFix(text);
		pos.x -= GetTextWidth(text, FONTLITTLE) / 2;
		pos.y += DIMTEXTY - 1;
		m_pPixmap->SetInk(256, RGB(24, 20, 16));
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
		m_pPixmap->SetInk(256);
	}
}

/////////////////////////////////////////////////////////////////////////////
// Keys

// The next picture at the left, right, above or below. At the edge, it goes on at the other side.

static void Move(int way)
{
	int		col = COLUMNS, row = (NBEMOTE + col - 1) / col;

	g_bMoved = g_bKnown = TRUE;
	if (way == 0) g_sel = (g_sel + NBEMOTE - 1) % NBEMOTE;
	if (way == 1) g_sel = (g_sel + 1) % NBEMOTE;
	if (way < 2) return;
	do
	{
		g_sel = (g_sel + ((way == 2) ? row - 1 : 1) * col) % (row * col);
	}
	while (g_sel >= NBEMOTE);
}

static void Ask(int emote)
{
	g_ask = g_last = emote;
	g_askTime = ASKTIME;
}

static void Choose()
{
	if (g_bMoved || GetTickCount() - g_keyTime >= SHOWTIME) g_nbHint++;
	Ask(g_sel);
	g_bOpen = FALSE;
	g_bDone = TRUE;
}

BOOL CEvent::EmoteKey(WPARAM wParam, LPARAM lParam)
{
	BOOL	bRepeat = (lParam & 0x40000000) != 0;
	int		i;

	if (m_phase != WM_PHASE_PLAY || !CoopIsPlaying() || CoopIsWatching()) return FALSE;

	if (wParam == 'V')
	{
		if (bRepeat) return g_bKey;
		if ((m_posCheat != 0 && IsCheatKey((char)KeysReal())) || CoopGetPause()) return FALSE;
		m_posCheat = 0;
		g_bKey = TRUE;
		g_bOpen = g_bDone = FALSE;
		g_keyTime = GetTickCount();
		g_ask = -1;
		if (m_keyPress == 0 && m_pDecor->EmoteIsFree()) m_pDecor->EmoteOpen();
		return TRUE;
	}

	for (i = 0; i < 4; i++)
	{
		if (wParam != (WPARAM)arrow[i]) continue;
		if (g_bOpen)
		{
			g_bHold[i] = TRUE;
			Move(i);
			return TRUE;
		}
		// The key is still down since it has chosen something: this must not end the emote.
		if (g_bHold[i] && bRepeat) return TRUE;
		g_bHold[i] = FALSE;
	}
	if (!g_bOpen) return FALSE;

	switch (wParam)
	{
	case VK_RETURN:
		Choose();
		return TRUE;
	case VK_ESCAPE:
		g_bOpen = FALSE;
		g_bDone = TRUE;
		return TRUE;
	case VK_SPACE: // he has something better to do
	case VK_SHIFT:
	case VK_CONTROL:
		g_bOpen = FALSE;
		g_bDone = TRUE;
		break;
	}
	return FALSE;
}

// The mouse wheel goes through all pictures: down to the next one, up to the one before. Some wheels turn in smaller
// parts than WHEEL_DELTA.

BOOL CEvent::EmoteWheel(int turn)
{
	if (!g_bOpen || m_phase != WM_PHASE_PLAY) return FALSE;

	if ((turn < 0) != (g_wheel < 0)) g_wheel = 0;
	for (g_wheel += turn; abs(g_wheel) >= WHEEL_DELTA; g_wheel -= (turn < 0) ? -WHEEL_DELTA : WHEEL_DELTA)
	{
		Move((turn < 0) ? 1 : 0);
	}
	return TRUE;
}

void CEvent::EmoteKeyUp(WPARAM wParam)
{
	BOOL	bTap = GetTickCount() - g_keyTime < TAPTIME;
	int		i;

	for (i = 0; i < 4; i++)
	{
		if (wParam == (WPARAM)arrow[i]) g_bHold[i] = FALSE;
	}
	if (wParam != 'V' || !g_bKey) return;

	g_bKey = FALSE;
	if (m_phase != WM_PHASE_PLAY || !CoopIsPlaying() || CoopIsWatching() || CoopGetPause())
	{
		EmoteClose();
		return;
	}
	if (g_bOpen)
	{
		bTap = bTap && !g_bMoved;
		Choose();
	}
	else
	{
		bTap = bTap && !g_bDone;
		if (bTap) Ask(g_last); // he is on his way: as soon as he stands
	}
	if (bTap && !g_bKnown && g_nbTap++ < 2) m_pDecor->CoopTell(TX_EMOTEHINT);
}

// The joystick can choose too. After that, it does nothing else until it is in the middle again.

UINT EmoteStick(UINT key)
{
	static const UINT	way[4] = { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN };
	UINT	stick = key & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN);
	int		i;

	if (g_bOpen && (key & (KEY_JUMP | KEY_FIRE)))
	{
		g_bOpen = FALSE;
		g_bDone = TRUE;
	}
	if (stick == 0)
	{
		g_stick = 0;
		return key;
	}
	if (!g_bOpen) return (g_stick != 0) ? key & ~stick : key;

	if (stick != g_stick || (int)(GetTickCount() - g_stickTime) >= 0)
	{
		g_stickTime = GetTickCount() + ((stick != g_stick) ? 400 : 120);
		g_stick = stick;
		for (i = 0; i < 4; i++)
		{
			if (stick & way[i])
			{
				Move(i);
				break;
			}
		}
	}
	return key & ~stick;
}
