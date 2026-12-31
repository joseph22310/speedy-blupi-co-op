// DecNpc.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "dectables.h"
#include "emote.h"
#include "event.h"
#include "keys.h"
#include "mapfile.h"
#include "misc.h"
#include "npc.h"
#include "paint.h"
#include "pixmap.h"
#include "record.h"
#include "resource.h"
#include "sound.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: a Blupi who stands in a level and talks, see npc.h. Everything here is only for the player at this
// computer: what he reads, and what he answers. So nothing of it is a part of the rules, and it has a clock of its own.

#define NPCNEAR			50			// from the middle of Blupi to his, and so much more for each size
#define NPCNEARSIZE		30
#define NPCLEAVE		24			// so much further away, he still talks
#define NPCABOVE		20
#define NPCBELOW		40
#define NPCLOOK			320			// he looks at a player who is not further away
#define NPCTURN			12
#define NPCFADE			120.0		// ms
#define NPCFOOT			(DIMBLUPIY-2)
#define NPCLINE			176			// width of a text
#define NPCX			8			// from the edge of the bubble to the text
#define NPCY			5
#define NPCTIP			7
#define NPCROW			3			// above and below an answer
#define NPCFLOOR		42			// the lives are at the lower edge of the picture
#define NPCSAY			900			// ms: so long is his answer to be seen, and some more for each letter
#define NPCSAYLETTER	25
#define NPCSAYMAX		2200
#define STEPTIME		50			// ms
#define MAXPLAY			12
#define MAXNPCLINE		40

struct NpcPlay							// what one of them shows now
{
	POINT	place;						// posStart
	int		emote;						// 0: nothing
	int		then;						// and this one comes after it
	BOOL	bOnce;						// it has an end in any case
	double	start;
	int		step;						// the sounds are played up to this one
	int		sound;						// a long one that can still be heard, or -1
};

struct NpcTalk
{
	BOOL	bOn;						// somebody is there...
	POINT	place;						// ...at this one
	Npc		npc;
	int		box;						// or NPC_END
	int		shown;						// the same, but it stays while the bubble goes away
	int		answer;						// this one is chosen
	int		said;						// he says this one now, or -1
	double	saidTime;
	double	part;						// 0..1: how much of the bubble can be seen
	BOOL	bHold[2];					// this arrow key has chosen something
};

static NpcPlay	g_play[MAXPLAY];
static NpcTalk	g_talk;
static NpcTold	g_told[MAXCOOP];		// what the others do, see npc.h
static BOOL		g_bFollow;				// the conversation belongs to one of them
static double	g_clock = 0;			// ms, without the pauses
static DWORD	g_last = 0;

static BOOL IsAt(const MoveObject* pObject, POINT place)
{
	return pObject->type == TYPE_NPC && pObject->posStart.x == place.x && pObject->posStart.y == place.y;
}

/////////////////////////////////////////////////////////////////////////////
// What he shows

static NpcPlay* FindPlay(POINT place)
{
	int		i;

	for ( i=0 ; i<MAXPLAY ; i++ )
	{
		if ( g_play[i].emote != 0 && g_play[i].place.x == place.x && g_play[i].place.y == place.y )  return &g_play[i];
	}
	return NULL;
}

void CDecor::NpcQuiet(int play)
{
	NpcPlay*	p = &g_play[play];

	if ( p->emote != 0 && p->sound != -1 )  StopSound(p->sound);
	p->emote = 0;
	p->sound = -1;
}

void CDecor::NpcShow(POINT place, int emote, int then, BOOL bOnce)
{
	NpcPlay*	p = FindPlay(place);
	int			i, best = 0;

	if ( emote == 0 )
	{
		emote = then;
		then  = 0;
	}
	for ( i=0 ; i<MAXPLAY && p == NULL ; i++ )
	{
		if ( g_play[i].emote == 0 )  p = &g_play[i];
		else if ( g_play[i].start < g_play[best].start )  best = i;
	}
	if ( p == NULL )  p = &g_play[best];
	NpcQuiet(p-g_play);
	p->place = place;
	p->emote = emote;
	p->then  = then;
	p->bOnce = bOnce;
	p->start = g_clock;
	p->step  = -1;
}

// Without an emote, what goes on for ever ends. The others go on until their end.

void CDecor::NpcCalm(POINT place)
{
	NpcPlay*	p = FindPlay(place);
	BOOL		bEndless;

	if ( p == NULL )  return;
	EmoteGetSteps(p->emote-1, &bEndless);
	p->then = 0;
	if ( bEndless )  NpcQuiet(p-g_play);
}

void CDecor::NpcPlayStep()
{
	NpcPlay*	p;
	int			i, k, step, sound, total;
	BOOL		bEndless;

	for ( i=0 ; i<MAXPLAY ; i++ )
	{
		p = &g_play[i];
		if ( p->emote == 0 )  continue;
		for ( k=0 ; k<g_nbPlace && !IsAt(&m_moveObject[k], p->place) ; k++ );
		if ( k == g_nbPlace )
		{
			NpcQuiet(i);
			continue;
		}
		step  = (int)((g_clock-p->start)/STEPTIME);
		total = EmoteGetSteps(p->emote-1, &bEndless);
		if ( step >= total && (!bEndless || p->bOnce || p->then != 0) )
		{
			p->sound = -1;			// its last sound goes on
			k = p->then;
			p->emote = 0;
			if ( k != 0 )  NpcShow(p->place, k, 0, FALSE);
			continue;
		}
		for ( p->step=max(p->step, step-5) ; p->step<step ; )
		{
			sound = EmoteGetCue(p->emote-1, ++p->step);
			if ( sound == 0 )  continue;
			if ( p->sound != -1 && p->sound != sound )  StopSound(p->sound);
			m_pSound->PlayImage(sound, GetPosSound(p->place), -1);
			p->sound = EmoteIsLong(sound) ? sound : -1;
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// The conversation

void CDecor::NpcReset()
{
	ZeroMemory(g_play, sizeof(g_play));
	g_talk.bOn = FALSE;
	g_talk.part = 0;
	g_talk.box = g_talk.shown = NPC_END;
	g_talk.said = -1;
	g_bFollow = FALSE;
	NpcTellNothing();
}

static BOOL IsNear(const MoveObject* pObject, POINT blupi, BOOL bNow)
{
	double	zoom = NpcGetSize(NpcGetKey(pObject))/100.0;
	int		more = bNow ? NPCLEAVE : 0, above = pObject->posStart.y-blupi.y;

	if ( abs(pObject->posStart.x-blupi.x) > NPCNEAR+(int)(NPCNEARSIZE*zoom)+more )  return FALSE;
	return above <= (int)(DIMOBJY*max(zoom, 1))+NPCABOVE+more && above >= -NPCBELOW-more;
}

// In a recording, and when he looks at somebody else, he can't answer.

static BOOL IsOther()
{
	return CoopIsWatching() || CoopIsReplay() || RecIsShown();
}

BOOL CDecor::NpcIsMine()
{
	return !IsOther() && !m_bDemoPlay && !m_bPause && !CoopGetPause();
}

void NpcGetTold(NpcTold* pTold)
{
	ZeroMemory(pTold, sizeof(NpcTold));
	pTold->bKnown = TRUE;
	if ( !g_talk.bOn || IsOther() )  return;
	pTold->bOn    = TRUE;
	pTold->place  = g_talk.place;
	pTold->box    = g_talk.box;
	pTold->answer = g_talk.answer;
	pTold->said   = g_talk.said;
}

void NpcTell(int player, const NpcTold* pTold)
{
	g_told[player] = *pTold;
}

void NpcTellNothing()
{
	ZeroMemory(g_told, sizeof(g_told));
}

// Whose conversation is it?

static int GetSpeaker()
{
	return (CoopIsWatching() || CoopIsReplay()) ? WatchGetPlayer() : 0;
}

static const NpcBox* GetBox()
{
	return (g_talk.box == NPC_END) ? NULL : &g_talk.npc.box[g_talk.box];
}

// Is there more than what one reads at once? Otherwise he is like a sign.

static BOOL HasMore()
{
	return g_talk.npc.nbBox > 1 || g_talk.npc.box[0].nbAnswer > 0;
}

static BOOL HasAnswers()
{
	return g_talk.bOn && g_talk.said == -1 && GetBox() != NULL && GetBox()->nbAnswer > 0;
}

void CDecor::NpcGoTo(int box)
{
	g_talk.box    = box;
	g_talk.answer = 0;
	g_talk.said   = -1;
	if ( box == NPC_END )
	{
		NpcCalm(g_talk.place);
		return;
	}
	g_talk.shown = box;
	if ( g_talk.npc.box[box].emote != 0 )  NpcShow(g_talk.place, g_talk.npc.box[box].emote, 0, FALSE);
	else                                   NpcCalm(g_talk.place);
}

void CDecor::NpcGoOn()
{
	const NpcBox*	pBox = GetBox();

	if ( pBox == NULL )  NpcGoTo(0);			// from the beginning again
	else if ( g_talk.said != -1 )  NpcGoTo(pBox->answer[g_talk.said].next);
	else if ( pBox->nbAnswer == 0 )  NpcGoTo(pBox->next);
	else
	{
		g_talk.said     = min(g_talk.answer, pBox->nbAnswer-1);
		g_talk.saidTime = g_clock;
		if ( pBox->answer[g_talk.said].text[0] == 0 )  NpcGoTo(pBox->answer[g_talk.said].next);
	}
}

void CDecor::NpcBegin(int rank)
{
	g_talk.bOn    = TRUE;
	g_talk.place  = m_moveObject[rank].posStart;
	g_talk.part   = 0;
	NpcRead(NpcGetKey(&m_moveObject[rank]), &g_talk.npc);
	g_talk.box    = g_talk.shown = 0;
	g_talk.answer = 0;
	g_talk.said   = -1;
	g_talk.bHold[0] = g_talk.bHold[1] = FALSE;
	if ( g_talk.npc.come != 0 || g_talk.npc.box[0].emote != 0 )  NpcShow(g_talk.place, g_talk.npc.come, g_talk.npc.box[0].emote, FALSE);
}

void CDecor::NpcLeave(int rank)		// -1: he isn't there any more
{
	g_talk.bOn = FALSE;
	if ( rank != -1 && g_talk.npc.go != 0 )  NpcShow(g_talk.place, g_talk.npc.go, 0, TRUE);
	else  NpcCalm(g_talk.place);
}

// The one who is seen does it, not the player at this computer. FALSE: nobody has told anything about him.

BOOL CDecor::NpcFollow()
{
	const NpcTold*	p;
	int			i, rank = -1, player = GetSpeaker();

	if ( !IsOther() || player == -1 || !g_told[player].bKnown )  return FALSE;
	p = &g_told[player];
	if ( g_talk.bOn && (!p->bOn || p->place.x != g_talk.place.x || p->place.y != g_talk.place.y) )
	{
		for ( i=0 ; i<g_nbPlace && !IsAt(&m_moveObject[i], g_talk.place) ; i++ );
		NpcLeave((i < g_nbPlace) ? i : -1);
	}
	if ( !p->bOn )  return TRUE;
	for ( i=0 ; i<g_nbPlace && !IsAt(&m_moveObject[i], p->place) ; i++ );
	if ( i == g_nbPlace )
	{
		if ( g_talk.bOn )  NpcLeave(-1);
		return TRUE;
	}
	if ( !g_talk.bOn )  NpcBegin(i);
	if ( p->box >= g_talk.npc.nbBox )  return TRUE;
	if ( p->box != g_talk.box || (g_talk.said != -1 && p->said == -1) )  NpcGoTo(p->box);		// also from an answer back to its own box
	if ( GetBox() == NULL )  return TRUE;
	g_talk.answer = min(p->answer, max(GetBox()->nbAnswer-1, 0));
	if ( p->said != g_talk.said && p->said < GetBox()->nbAnswer )
	{
		g_talk.said     = p->said;
		g_talk.saidTime = g_clock;
	}
	return TRUE;
}

// Once for each picture

void CDecor::NpcUpdate()
{
	DWORD		now = (DWORD)(LONGLONG)GameClock();
	POINT		blupi = (CoopIsWatching() || CoopIsReplay()) ? WatchGetPlace() : m_blupiPos;
	BOOL		bStop = (RecIsShown() && RecIsStopped()), bFollow;
	double		move = (m_bPause || CoopGetPause() || bStop) ? 0 : min((int)(now-g_last), 200);
	LONGLONG	dist, best = 0;
	int			i, rank = -1;

	g_last = now;
	g_clock += move;
	bFollow = NpcFollow();
	if ( g_bFollow && !bFollow && g_talk.bOn )		// he plays again himself
	{
		g_talk.bOn = FALSE;
		NpcCalm(g_talk.place);
	}
	g_bFollow = bFollow;
	if ( g_talk.bOn && !bFollow )
	{
		for ( i=0 ; i<g_nbPlace && !IsAt(&m_moveObject[i], g_talk.place) ; i++ );
		if ( i == g_nbPlace || !IsNear(&m_moveObject[i], blupi, TRUE) )  NpcLeave((i < g_nbPlace) ? i : -1);
	}
	if ( !g_talk.bOn && !bFollow )
	{
		for ( i=0 ; i<g_nbPlace ; i++ )
		{
			if ( m_moveObject[i].type != TYPE_NPC || !IsNear(&m_moveObject[i], blupi, FALSE) )  continue;
			dist = GetFar(m_moveObject[i].posStart.x-blupi.x, m_moveObject[i].posStart.y-blupi.y);
			if ( rank != -1 && dist >= best )  continue;
			best = dist;
			rank = i;
		}
		if ( rank != -1 )  NpcBegin(rank);
	}
	if ( g_talk.bOn && !bFollow && g_talk.said != -1 && g_clock-g_talk.saidTime > min(NPCSAY+NPCSAYLETTER*(int)strlen(GetBox()->answer[g_talk.said].text), NPCSAYMAX) )  NpcGoOn();
	if ( g_talk.bOn && g_talk.box != NPC_END && g_talk.said == -1 )  g_talk.part = min(g_talk.part+move/NPCFADE, 1.0);
	else  g_talk.part = max(g_talk.part-move/NPCFADE, 0.0);
	if ( bStop )  g_talk.part = (g_talk.bOn && g_talk.box != NPC_END && g_talk.said == -1) ? 1 : 0;	// the recording stands still, but he can go to another moment of it
	NpcPlayStep();
}

/////////////////////////////////////////////////////////////////////////////
// Keys

BOOL CDecor::NpcKey(WPARAM key, BOOL bRepeat)
{
	int		nb, way = (key == VK_DOWN) ? 1 : 0;

	if ( !g_talk.bOn || !NpcIsMine() || !HasMore() )  return FALSE;
	if ( key == VK_RETURN )
	{
		if ( !bRepeat )  NpcGoOn();
		return TRUE;
	}
	if ( key != VK_UP && key != VK_DOWN && !HasAnswers() )  return FALSE;
	nb = HasAnswers() ? GetBox()->nbAnswer : 0;
	if ( (key >= '1' && key < (WPARAM)('1'+nb)) || (key >= VK_NUMPAD1 && key < (WPARAM)(VK_NUMPAD1+nb)) )
	{
		g_talk.answer = key-((key >= VK_NUMPAD1) ? VK_NUMPAD1 : '1');
		if ( !bRepeat )  NpcGoOn();
		return TRUE;
	}
	if ( key != VK_UP && key != VK_DOWN )  return FALSE;
	if ( !bRepeat )  g_talk.bHold[way] = (nb > 0 && m_keyPress == 0 && EmoteIsFree());
	if ( !g_talk.bHold[way] )  return FALSE;			// it is for Blupi
	if ( nb > 0 )  g_talk.answer = (g_talk.answer+((way == 1) ? 1 : nb-1))%nb;
	return TRUE;
}

// The joystick: it does nothing else until it is in the middle again.

UINT CDecor::NpcStick(UINT key)
{
	static UINT	stick = 0;
	UINT		now = key & (KEY_UP | KEY_DOWN);
	int			nb;

	if ( now == 0 )
	{
		stick = 0;
		return key;
	}
	if ( now == stick )  return key & ~(KEY_UP | KEY_DOWN);
	stick = 0;
	if ( !HasAnswers() || !NpcIsMine() || m_keyPress != 0 || !EmoteIsFree() || key != now )  return key;
	nb = GetBox()->nbAnswer;
	stick = now;
	g_talk.answer = (g_talk.answer+((now & KEY_DOWN) ? 1 : nb-1))%nb;
	return key & ~(KEY_UP | KEY_DOWN);
}

BOOL CEvent::NpcKey(WPARAM wParam, LPARAM lParam)
{
	if ( (m_phase != WM_PHASE_PLAY && m_phase != WM_PHASE_PLAYTEST) || m_bRunMovie )  return FALSE;
	if ( IsTalking() || EmoteIsOpen() || RecIsShown() )  return FALSE;
	if ( m_posCheat != 0 && IsCheatKey((char)KeysReal()) )  return FALSE;		// it goes on with the word of a cheat
	return m_pDecor->NpcKey(wParam, (lParam & 0x40000000) != 0);
}

/////////////////////////////////////////////////////////////////////////////
// The pictures

// He just stands there, and sometimes looks around.

static int GetIdle(POINT place, BOOL bQuiet)
{
	int		i, icon;

	for ( i=0 ; table_blupi[i] != 0 && table_blupi[i] != ACTION_STOP ; i+=table_blupi[i+1]+3 );
	if ( table_blupi[i] == 0 )  return 0;
	icon = table_blupi[i+3+((int)(g_clock/STEPTIME)+place.x*7+place.y*3)%table_blupi[i+1]];
	return (bQuiet && icon >= 133) ? 0 : icon;
}

void CDecor::NpcDraw(int i, POINT pos)
{
	const MoveObject*	pObject = &m_moveObject[i];
	NpcPlay*	p = NULL;
	POINT		blupi, shift = { 0, 0 };
	double		zoom = NpcGetSize(NpcGetKey(pObject))/100.0, time = 0;
	int			channel = CHBLUPI, icon = 0, dx;
	BOOL		bLeft;

	if ( (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST) && !g_bMap )
	{
		blupi = (CoopIsWatching() || CoopIsReplay()) ? WatchGetPlace() : m_blupiPos;
		dx    = blupi.x-pObject->posStart.x;
		bLeft = (dx < -NPCTURN && dx >= -NPCLOOK && abs(blupi.y-pObject->posStart.y) <= NPCLOOK);
		p     = FindPlay(pObject->posStart);
		if ( p != NULL )
		{
			time  = max((g_clock-p->start)/STEPTIME, 0.0);
			icon  = EmoteGetIcon(p->emote-1, (int)time, bLeft, &channel);
			shift = EmoteGetShift(p->emote-1, time);
		}
		else
		{
			icon = GetIdle(pObject->posStart, g_talk.bOn && IsAt(pObject, g_talk.place));
			if ( bLeft )  icon = table_mirror[icon];
		}
	}
	if ( zoom != 1 )  m_pPixmap->SetZoom(zoom, POINT(pos.x+DIMBLUPIX/2, pos.y+NPCFOOT));
	m_pPixmap->PaintIcon(channel, icon, pos+shift, (channel == CHBLUPI) ? ObjectGetPaint(pObject) : 0);
	if ( p != NULL )  EmoteShow(p->emote-1, time, pos);
	m_pPixmap->SetZoom(1, POINT(0, 0));
}

// How large are the texts of one with this size? Always a whole number, so that the letters stay sharp.

static int GetTextZoom(double zoom)
{
	return max((int)floor(1.5+(zoom-1)*0.6), 1);
}

// pos is in the layer of the counters. ink: CLR_INVALID for the usual colors.

static void DrawScaled(CPixmap* pPixmap, POINT pos, char* pText, int zoom, int part, COLORREF ink)
{
	pPixmap->SetInk((zoom == 1) ? part : 256, ink);
	if ( zoom == 1 )  DrawText(pPixmap, pos, pText, FONTLITTLE);
	else if ( pPixmap->LayerBegin(POINT(GetTextWidth(pText, FONTLITTLE)+4, DIMLITTLEY+4)) )
	{
		DrawText(pPixmap, POINT(1, 1), pText, FONTLITTLE);
		pPixmap->LayerEnd(POINT(pos.x-zoom, pos.y-zoom), zoom, part);
	}
	pPixmap->SetInk(256);
}

struct NpcLine
{
	char	text[100];
	int		answer;			// -1: he says it. -2: the last line, with the keys
	BOOL	bFirst;
};

static NpcLine	g_line[MAXNPCLINE];
static int		g_nbLine;

static int AddLines(const char* pText, int answer, int width)
{
	int		nb = g_nbLine;

	while ( *pText == ' ' )  pText ++;
	while ( *pText != 0 && g_nbLine < MAXNPCLINE )
	{
		g_line[g_nbLine].answer = answer;
		g_line[g_nbLine].bFirst = (g_nbLine == nb);
		pText = GetTextLine(pText, g_line[g_nbLine++].text, width, FONTLITTLE);
	}
	return g_nbLine-nb;
}

// A bubble with all lines of g_line. tip and other: the places above and below the one who says it.

static void DrawLines(CPixmap* pPixmap, POINT tip, POINT other, int zoom, int part, COLORREF color, int select)
{
	static const COLORREF	ink = RGB(24, 20, 16);
	POINT	dimHud = IsHud() ? GetHudDim() : POINT(LXIMAGE, LYIMAGE), dim = { 0, 0 }, pos;
	RECT	rect, row;
	int		i, k, y, width, number = GetTextWidth((char*)"4 ", FONTLITTLE);
	char	text[4];

	for ( i=0 ; i<g_nbLine ; i++ )
	{
		width = GetTextWidth(g_line[i].text, FONTLITTLE)+((g_line[i].answer >= 0) ? number+6 : 0);
		dim.x = max(dim.x, width);
		dim.y += DIMLITTLEY;
		if ( g_line[i].answer >= 0 && g_line[i].bFirst )  dim.y += 2*NPCROW+((i > 0 && g_line[i-1].answer == -1) ? 3 : 0);
		if ( g_line[i].answer == -2 )  dim.y += 2;
	}
	if ( g_nbLine == 0 || part <= 0 )  return;
	dim.x += 2*NPCX;
	dim.y += 2*NPCY;
	k = max((int)tip.y-NPCTIP-2, (int)dimHud.y-NPCFLOOR-(int)other.y-NPCTIP);		// so much room is there above or below a giant
	while ( zoom > 1 && (dim.x*zoom > dimHud.x-8 || dim.y*zoom > min(k, (int)dimHud.y-60)) )  zoom --;

	width = dim.x*zoom;
	pos.y = tip.y-NPCTIP-dim.y*zoom;
	if ( pos.y < 2 && (other.y+NPCTIP+dim.y*zoom <= dimHud.y-2 || pos.y < 2-dim.y*zoom/2) )
	{
		tip   = other;
		pos.y = tip.y+NPCTIP;
	}
	pos.y = max(min((int)pos.y, (int)dimHud.y-2-(int)dim.y*zoom), 2);
	tip.x = max(6, min(tip.x, dimHud.x-7));
	pos.x = max(2, min(tip.x-width/2, dimHud.x-width-2));
	rect  = RECT(pos.x, pos.y, pos.x+width, pos.y+dim.y*zoom);
	pPixmap->DrawBubble(rect, tip, color, part);

	y = NPCY;
	for ( i=0 ; i<g_nbLine ; i++ )
	{
		pos.y = rect.top+y*zoom;
		if ( g_line[i].answer < 0 )
		{
			if ( g_line[i].answer == -2 )  pos.y += 2*zoom;
			width = GetTextWidth(g_line[i].text, FONTLITTLE)*zoom;
			DrawScaled(pPixmap, POINT((g_line[i].answer == -2) ? rect.right-NPCX*zoom-width : (rect.left+rect.right-width+1)/2, pos.y), g_line[i].text, zoom, (g_line[i].answer == -2) ? part/2 : part, ink);
			y += DIMLITTLEY;
			continue;
		}
		if ( g_line[i].bFirst )
		{
			for ( k=i+1 ; k<g_nbLine && !g_line[k].bFirst && g_line[k].answer >= 0 ; k++ );
			if ( i > 0 && g_line[i-1].answer == -1 )  y += 3;
			row = RECT(rect.left+NPCX*zoom-3, rect.top+y*zoom, rect.right-NPCX*zoom+3, rect.top+(y+(k-i)*DIMLITTLEY+2*NPCROW-1)*zoom);
			if ( g_line[i].answer == select && part == 256 )  pPixmap->DrawCell(row, color);
			y += NPCROW;
			sprintf(text, "%d", g_line[i].answer+1);
			DrawScaled(pPixmap, POINT(rect.left+(NPCX+3)*zoom, rect.top+y*zoom), text, zoom, part*5/8, ink);
		}
		DrawScaled(pPixmap, POINT(rect.left+(NPCX+3+number)*zoom, rect.top+y*zoom), g_line[i].text, zoom, part, ink);
		y += DIMLITTLEY;
		if ( i+1 == g_nbLine || g_line[i+1].bFirst || g_line[i+1].answer < 0 )  y += NPCROW;
	}
}

// Which key goes on? In the texts, it is Enter.

static void AddHint(const NpcBox* pBox)
{
	char	res[100], key[40], text[160];

	if ( pBox->nbAnswer == 0 && pBox->next == NPC_END )  return;
	if ( !KeysGetHint(KEYS_CHAT, key) || !KeysIsPad() )  strcpy(key, "Enter");
	LoadString((pBox->nbAnswer > 0) ? TX_NPCCHOOSE : TX_NPCNEXT, res, sizeof(res));
	sprintf(text, res, key);
	AddLines(text, -2, 2*NPCLINE);
}

// Around him, and above Blupi what he answers

void CDecor::NpcDrawInfo()
{
	const NpcBox*	pBox;
	POINT		view = GetPosView(), pos, head, foot, dim = IsHud() ? GetHudDim() : POINT(LXIMAGE, LYIMAGE);
	COLORREF	color;
	DWORD		paint;
	double		zoom;
	int			i, k, width, higher, sizeText;
	char		name[NPCNAME+1];
	CoopSample	sample;
	BOOL		bPlay = (m_phase == WM_PHASE_PLAY || m_phase == WM_PHASE_PLAYTEST);

	if ( bPlay )  NpcUpdate();
	for ( i=0 ; i<g_nbPlace ; i++ )
	{
		if ( m_moveObject[i].type != TYPE_NPC )  continue;
		zoom = NpcGetSize(NpcGetKey(&m_moveObject[i]))/100.0;
		pos  = POINT(m_moveObject[i].posCurrent.x+DIMBLUPIX/2-view.x, m_moveObject[i].posCurrent.y+NPCFOOT-view.y);
		if ( pos.x < -(int)(DIMBLUPIX*zoom) || pos.x > g_viewDim.x+(int)(DIMBLUPIX*zoom) || pos.y < 0 || pos.y > g_viewDim.y+(int)(DIMBLUPIY*zoom) )  continue;
		head = ViewToHud(POINT(pos.x, pos.y-(int)(NPCFOOT*zoom)));
		foot = ViewToHud(POINT(pos.x, pos.y+2));
		sizeText = GetTextZoom(zoom);
		NpcGetName(NpcGetKey(&m_moveObject[i]), name);
		if ( name[0] != 0 && !BuildDragHides(i) )
		{
			width  = GetTextWidth(name, FONTLITTLE)*sizeText;
			head.y = max(2, head.y-DIMLITTLEY*sizeText);
			DrawScaled(m_pPixmap, POINT(max(2, min(head.x-width/2, dim.x-width-2)), head.y), name, sizeText, 256, CLR_INVALID);
		}
		if ( !bPlay || !IsAt(&m_moveObject[i], g_talk.place) || g_talk.part <= 0 || g_talk.shown == NPC_END )  continue;
		pBox  = &g_talk.npc.box[g_talk.shown];
		paint = ObjectGetPaint(&m_moveObject[i]);
		color = (paint & PAINT_ON) ? RGB(paint >> 16 & 0xFF, paint >> 8 & 0xFF, paint & 0xFF) : GetBlupiColor(0);
		g_nbLine = 0;
		AddLines(pBox->text, -1, NPCLINE);
		for ( k=0 ; k<pBox->nbAnswer ; k++ )
		{
			if ( AddLines(pBox->answer[k].text, k, NPCLINE-GetTextWidth((char*)"4 ", FONTLITTLE)-6) == 0 )  AddLines("...", k, NPCLINE);
		}
		if ( !IsOther() && !m_bDemoPlay )  AddHint(pBox);
		DrawLines(m_pPixmap, head, foot, sizeText, (int)(g_talk.part*256), color, g_talk.answer);
	}

	if ( !bPlay || !g_talk.bOn || g_talk.said == -1 || GetBox() == NULL )  return;
	if ( CoopIsWatching() || CoopIsReplay() )
	{
		i = GetSpeaker();
		if ( i == -1 || !CoopGetBlupi(i, &pos, &sample) )  return;
		higher = SizeTop(i, sample.channel, sample.icon);
		color  = GetBlupiColor(m_bMulti ? CoopGetTeam(i) : CoopGetColor(i));
	}
	else
	{
		pos    = m_blupiPos;
		higher = SizeTop(CoopGetSelf(), m_blupiChannel, m_blupiIcon);
		color  = GetBlupiColor(m_bMulti ? m_team : CoopIsPlaying() ? CoopGetColor(CoopGetSelf()) : GetIconColor());
	}
	pos  = POINT(pos.x+DIMBLUPIX/2-view.x, pos.y-view.y);
	head = ViewToHud(POINT(pos.x, pos.y-higher));
	foot = ViewToHud(POINT(pos.x, pos.y+DIMBLUPIY));
	g_nbLine = 0;
	AddLines(GetBox()->answer[g_talk.said].text, -1, NPCLINE);
	DrawLines(m_pPixmap, head, foot, 1, (RecIsShown() && RecIsStopped()) ? 256 : (int)(256*min((g_clock-g_talk.saidTime)/NPCFADE, 1.0)), color, -1);
}
