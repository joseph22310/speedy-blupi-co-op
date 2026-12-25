// DecCoop.cpp
//

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "colors.h"
#include "coop.h"
#include "decor.h"
#include "dectables.h"
#include "game.h"
#include "misc.h"
#include "notice.h"
#include "resource.h"
#include "share.h"
#include "step.h"
#include "text.h"
#include "view.h"

// Not in the original: the other players in the levels for one player, and in the battles. See coop.h.

// Reads the file of a level, for all players. It must be freed with free.

BYTE* CDecor::CoopReadLevel(int gamer, int mission, int* pSize, BOOL* pbOriginal)
{
	char	filename[MAX_PATH], world[MAX_PATH];
	FILE*	file;
	BYTE*	pData;

	GetMissionReadPath(filename, gamer, mission, FALSE);
	GetWorldPath(world, mission);
	*pbOriginal = (strcmp(filename, world) == 0);

	file = fopen(filename, "rb");
	if (file == NULL) return NULL;
	fseek(file, 0, SEEK_END);
	*pSize = ftell(file);
	fseek(file, 0, SEEK_SET);
	pData = (*pSize > 0 && *pSize < LINK_MAXSURE) ? (BYTE*)malloc(*pSize) : NULL;
	if (pData != NULL && fread(pData, *pSize, 1, file) != 1)
	{
		free(pData);
		pData = NULL;
	}
	fclose(file);
	return pData;
}

// Can this level be finished? Otherwise there are only doors to others in it, or it doesn't exist.

BOOL CDecor::CoopIsLevel(int gamer, int mission)
{
	BYTE*		pData;
	MoveObject*	pObject;
	int			i, size;
	BOOL		bOriginal, bLevel = FALSE;

	pData = CoopReadLevel(gamer, mission, &size, &bOriginal);
	if (pData == NULL) return FALSE;
	if (CoopCheckLevel(pData, size))
	{
		pObject = (MoveObject*)(pData + size) - MAXMOVEOBJECT;
		for (i = 0; i < MAXMOVEOBJECT; i++)
		{
			if (pObject[i].type == TYPE_GOAL || pObject[i].type == TYPE_CLE) bLevel = TRUE;
		}
	}
	free(pData);
	return bLevel;
}

// The level has made a step: tells the others where Blupi is now.

void CDecor::CoopStep()
{
	CoopSample	sample;
	POINT		pos;

	if (!m_bMulti) m_nbVies = COOP_LIVES;

	if (!CoopIsSampleTime())
	{
		CoopStepDone(NULL);
		return;
	}
	if (CoopIsWatching()) // he isn't there any more
	{
		CoopStepDone(NULL);
		return;
	}

	ZeroMemory(&sample, sizeof(sample));
	sample.x = (short)m_blupiPos.x;
	sample.y = (short)m_blupiPos.y;
	sample.icon = (short)m_blupiIcon;
	sample.channel = (BYTE)m_blupiChannel;
	sample.lift = -1;
	sample.validX = (short)m_blupiValidPos.x;
	sample.validY = (short)m_blupiValidPos.y;

	// What is around him blinks when it is almost over, like in Build. In a battle, only he sees this: an
	// invisible player must stay invisible.
	if (m_blupiTimeShield > 25 || m_time % 4 < 2 || m_bMulti)
	{
		if (m_blupiShield)     sample.sec = SEC_SHIELD;
		else if (m_blupiPower) sample.sec = SEC_POWER;
		else if (m_blupiCloud) sample.sec = SEC_CLOUD;
		else if (m_blupiHide)  sample.sec = SEC_HIDE;
	}
	if (m_blupiFront) sample.flags |= COOPFLAG_FRONT;
	sample.flags |= COOPFLAG_SAFE;
	if (m_bHelicoMarch) sample.flags |= COOPFLAG_ENGINE;
	if (m_bHelicoStop) sample.flags |= COOPFLAG_ENGINE << 1;
	if (m_bJeepMarch) sample.flags |= COOPFLAG_ENGINE << 2;
	if (m_bJeepStop) sample.flags |= COOPFLAG_ENGINE << 3;

	sample.crate = ShareGetCrate(&sample.crateX);
	sample.lives = (BYTE)max(m_nbVies, 0);

	if (ShareGetId(m_blupiTransport) != -1)
	{
		pos = m_moveObject[m_blupiTransport].posCurrent;
		if (abs(m_blupiPos.x - pos.x) < 1000 && abs(m_blupiPos.y - pos.y) < 1000)
		{
			sample.lift = (short)ShareGetId(m_blupiTransport);
			sample.liftX = (short)(m_blupiPos.x - pos.x);
			sample.liftY = (short)(m_blupiPos.y - pos.y);
		}
	}
	CoopStepDone(&sample);
}

// The engines of the others. Each one tells together with his place if he hears his own one.

static const int engine[4] = { SOUND_HELICOHIGH, SOUND_HELICOLOW, SOUND_JEEPHIGH, SOUND_JEEPLOW };

void CDecor::CoopSounds()
{
	CoopSample	sample;
	POINT		pos;
	int			i, j, flags;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (i == CoopGetSelf()) continue;
		pos = POINT(0, 0);
		flags = CoopGetBlupi(i, &pos, &sample) ? sample.flags : 0;
		for (j = 0; j < 4; j++) m_pSound->LoopOther(i, engine[j], (flags & (COOPFLAG_ENGINE << j)) != 0, GetPosSound(pos));
	}
}

// Where he was when he told his place. If a lift carries him, he goes with this lift as it is here and
// now, otherwise he would shake on it.

POINT CDecor::CoopGetPos(const CoopSample* pSample)
{
	POINT	pos = { pSample->x, pSample->y };
	int		type, rank = ShareGetRank(pSample->lift);

	if (rank != -1)
	{
		type = m_moveObject[rank].type;
		if (type == TYPE_ASCENSEUR || type == TYPE_ASCENSEURs || type == TYPE_ASCENSEURsi)
		{
			pos.x = m_moveObject[rank].posCurrent.x + pSample->liftX;
			pos.y = m_moveObject[rank].posCurrent.y + pSample->liftY;
		}
	}
	return pos;
}

// Where to draw another player in this moment. Returns FALSE if he can't be seen.

BOOL CDecor::CoopGetBlupi(int player, POINT* pPos, CoopSample* pSample)
{
	CoopSample	to;
	POINT		pos;
	double		part;
	int			gap;

	if (!CoopGetPlace(player, pSample, &to, &part)) return FALSE;

	*pPos = CoopGetPos(pSample);
	if (to.icon == -1) return TRUE;

	// Further than anybody can go in this time: he is somewhere else now.
	pos = CoopGetPos(&to);
	gap = DIMOBJX * max(to.time - pSample->time, 1);
	if (abs(pos.x - pPos->x) > gap || abs(pos.y - pPos->y) > gap) return TRUE;

	pPos->x += (int)floor((pos.x - pPos->x) * part + 0.5);
	pPos->y += (int)floor((pos.y - pPos->y) * part + 0.5);
	return TRUE;
}

// A battle has them where the original has them, so that all the rest is the same.

void CDecor::CoopFillNet()
{
	CoopSample	sample;
	POINT		pos;
	int			i;

	if (!m_bMulti || !CoopIsPlaying()) return; // without a level, DrawMap does it
	for (i = 0; i < MAXNETPLAYER; i++)
	{
		m_netBlupiIcon[i] = -1;
		if (!CoopGetBlupi(i, &pos, &sample)) continue;
		m_netBlupiPos[i] = pos;
		m_netBlupiIcon[i] = sample.icon;
		m_netBlupiSec[i] = sample.sec;
		m_netBlupiTransport[i] = sample.channel; // this is what the original has there
	}
}

// Draws the other players, first those behind the blocks, and at the end those in front of everything.

void CDecor::CoopDraw(POINT posDecor, BOOL bFront)
{
	CoopSample	sample;
	POINT		pos;
	int			i, j, channel;

	if (!CoopIsTogether()) return;

	for (i = MAXCOOP - 1; i >= 0; i--)
	{
		if (!CoopGetBlupi(i, &pos, &sample)) continue;
		if (((sample.flags & COOPFLAG_FRONT) != 0) != (bFront != FALSE)) continue;

		pos = pos - posDecor;
		if (pos.x < -2 * DIMOBJX || pos.y < -2 * DIMOBJY || pos.x > g_viewDim.x + DIMOBJX || pos.y > g_viewDim.y + DIMOBJY) continue;

		if (sample.sec == SEC_SHIELD && HasFirstLook())
		{
			m_pPixmap->QuickIcon(CHELEMENT, table_first_shield_blupi[m_time / 2 % 4], POINT(pos.x, pos.y + 2));
		}
		else if (sample.sec == SEC_SHIELD)
		{
			m_pPixmap->QuickIcon(CHELEMENT, table_shield_blupi[m_time / 2 % 16], POINT(pos.x, pos.y - 2));
			m_pPixmap->QuickIcon(CHELEMENT, table_shieldloop[m_time / 2 % 5], pos);
		}
		if (sample.sec == SEC_POWER)
		{
			m_pPixmap->QuickIcon(CHELEMENT, table_magicloop[m_time / 2 % 5], pos);
		}
		if (sample.sec == SEC_CLOUD)
		{
			for (j = 0; j < 3; j++)
			{
				m_pPixmap->QuickIcon(CHEXPLO, 48 + (m_time + i + j) % 6, POINT(pos.x - 34, pos.y - 34));
			}
		}

		channel = sample.channel;
		if (channel == CHBLUPI) channel = GetBlupiChannel(CoopGetColor(i));
		if (sample.sec == SEC_HIDE)
		{
			m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xF5, POINT(0, 0), 0, TRUE);
			m_pPixmap->DrawIcon(CHTEMP, channel, sample.icon, POINT(0, 0), 1, FALSE);
			m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xED, POINT(0, 0), 0, TRUE);
			m_pPixmap->QuickIcon(CHTEMP, 0, pos);
		}
		else
		{
			m_pPixmap->QuickIcon(channel, sample.icon, pos);
		}
	}
}

// Draws the names above the heads of the others. Those who are out of sight have an arrow at the edge of
// the picture, which shows where they are.

// Returns the place of an arrow with the name below it.

static RECT GetArrowRect(POINT arrow, int width, int dimX)
{
	RECT	rect;
	int		x = max(2, min(arrow.x - width / 2, dimX - width - 2));

	rect.left = min(x, arrow.x - DIMARROW / 2);
	rect.right = max(x + width, arrow.x + DIMARROW / 2);
	rect.top = arrow.y - DIMARROW / 2;
	rect.bottom = arrow.y + DIMARROW / 2 + 1 + DIMLITTLEY;
	return rect;
}

static BOOL IsFree(const RECT* pRect, const RECT* pList, int nb)
{
	int		i;

	for (i = 0; i < nb; i++)
	{
		if (pRect->left < pList[i].right && pRect->right > pList[i].left && pRect->top < pList[i].bottom && pRect->bottom > pList[i].top) return FALSE;
	}
	return TRUE;
}

// Draws what the players say, above their heads: pTop is where their names begin, or 0. At the top of the picture, it
// is below them. If another bubble or one of the nb places in pList is there, it is above that.

#define BUBBLEAWAY		7		// from the bubble to the end of its tip
#define BUBBLEDISC		8		// in a battle, a disc with a number is above the head

void CDecor::CoopDrawBubbles(const int* pTop, const RECT* pList, int nb)
{
	CoopSample	sample;
	POINT		pos, head, foot, posView = GetPosView(), dimHud = GetHudDim(), dim, tip[MAXCOOP];
	RECT		used[2 * MAXCOOP + 1], rect[MAXCOOP];
	int			i, j, step, most, best, away[MAXCOOP], player[MAXCOOP], nbBubble = 0;

	if (!IsHud()) dimHud = POINT(LXIMAGE, LYIMAGE);
	memcpy(used, pList, nb * sizeof(RECT));

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!NoticeGetBubble(i, &dim)) continue;
		if (i == CoopGetSelf())
		{
			if (m_bMulti && m_blupiHide) continue; // in a battle, an invisible player stays invisible
			pos = m_blupiPos;
		}
		else
		{
			if (!CoopGetBlupi(i, &pos, &sample)) continue;
			if (m_bMulti && sample.sec == SEC_HIDE) continue;
		}
		pos.x += DIMBLUPIX / 2 - posView.x;
		pos.y += DIMBLUPIY / 2 - posView.y;
		if (pos.x < -DIMBLUPIX / 4 || pos.x > g_viewDim.x + DIMBLUPIX / 4 || pos.y < -DIMBLUPIY / 4 || pos.y > g_viewDim.y + DIMBLUPIY / 4) continue;

		head = ViewToHud(POINT(pos.x, pos.y - DIMBLUPIY / 2 - (m_bMulti ? BUBBLEDISC : 0)));
		foot = ViewToHud(POINT(pos.x, pos.y + DIMBLUPIY / 2));
		if (pTop[i] != 0) head.y = min(head.y, pTop[i]);
		head.x = foot.x = max(6, min(head.x, dimHud.x - 7));
		pos.x = max(2, min(head.x - dim.x / 2, dimHud.x - dim.x - 2));
		pos.y = head.y - BUBBLEAWAY - dim.y;
		step = -2;
		tip[nbBubble] = head;
		if (pos.y < 2)
		{
			pos.y = foot.y + BUBBLEAWAY;
			step = 2;
			tip[nbBubble] = foot;
		}
		for (j = 0; ; j += step)
		{
			used[nb] = RECT(pos.x, pos.y + j, pos.x + dim.x, pos.y + j + dim.y);
			if (IsFree(&used[nb], used, nb)) break;
			if (used[nb].top + step < 2 || used[nb].bottom + step > dimHud.y - 2) break; // there is no place
		}
		nb++;
		pos.y += NoticeMoveBubble(i, j);
		rect[nbBubble] = RECT(pos.x, pos.y, pos.x + dim.x, pos.y + dim.y);
		away[nbBubble] = abs(j);
		player[nbBubble++] = i;
	}

	// The tip of one that is far away goes behind the others.
	for (i = 0; i < nbBubble; i++)
	{
		for (j = 0, most = -1, best = 0; j < nbBubble; j++)
		{
			if (away[j] > most) most = away[j], best = j;
		}
		NoticeDrawBubble(m_pPixmap, player[best], rect[best], tip[best]);
		away[best] = -1;
	}
}

#define COOPEDGE		24		// from the arrow to the edge
#define COOPEDGETOP		34
#define COOPEDGEBOTTOM	84		// the counters are there

void CDecor::CoopDrawNames()
{
	CoopSample	sample;
	POINT		pos, posView = GetPosView(), dim = GetHudDim(), arrow, center;
	RECT		edge, rect, name[MAXCOOP + 1], last[MAXCOOP + 1];
	double		dx, dy, zoom;
	int			i, j, width, nb = 0, nbName = 0;
	int			top[MAXCOOP] = { 0 };
	BOOL		bSide;
	char		text[COOP_NAME + 1];

	if (!CoopIsPlaying()) return;
	if (!IsHud()) dim = POINT(LXIMAGE, LYIMAGE);
	edge = RECT(COOPEDGE, COOPEDGETOP, dim.x - COOPEDGE, dim.y - COOPEDGEBOTTOM);
	rect = NoticeGetRect();
	if (!IsRectEmpty(&rect)) last[nb++] = rect;

	for (i = 0; i < MAXCOOP && !m_bMulti; i++) // in a battle, nobody tells where he is
	{
		if (!CoopGetBlupi(i, &pos, &sample)) continue;

		strcpy(text, CoopGetName(i));
		width = GetTextWidth(text, FONTLITTLE);
		pos.x += DIMBLUPIX / 2 - posView.x;
		pos.y += DIMBLUPIY / 2 - posView.y;

		if (pos.x > -DIMBLUPIX / 4 && pos.x < g_viewDim.x + DIMBLUPIX / 4 && pos.y > -DIMBLUPIY / 4 && pos.y < g_viewDim.y + DIMBLUPIY / 4)
		{
			pos.y -= DIMBLUPIY / 2;
			pos = ViewToHud(pos);
			pos.x = max(2, min(pos.x - width / 2, dim.x - width - 2));
			pos.y = max(2, pos.y - DIMLITTLEY);

			// Several players at the same place: their names are above each other.
			for (j = 0; j < MAXCOOP; j++)
			{
				rect = RECT(pos.x, pos.y, pos.x + width, pos.y + DIMLITTLEY);
				if (IsFree(&rect, name, nbName)) break;
				pos.y -= DIMLITTLEY;
			}
			name[nbName++] = rect;
			top[i] = pos.y;
			DrawText(m_pPixmap, pos, text, FONTLITTLE);
			continue;
		}

		// From the middle of the picture towards him, up to the edge.
		pos = ViewToHud(pos);
		dx = pos.x - dim.x / 2;
		dy = pos.y - dim.y / 2;
		zoom = 1;
		if (dx < 0) zoom = min(zoom, (edge.left - dim.x / 2) / dx);
		if (dx > 0) zoom = min(zoom, (edge.right - dim.x / 2) / dx);
		if (dy < 0) zoom = min(zoom, (edge.top - dim.y / 2) / dy);
		if (dy > 0) zoom = min(zoom, (edge.bottom - dim.y / 2) / dy);
		arrow.x = dim.x / 2 + (int)floor(dx * zoom + 0.5);
		arrow.y = dim.y / 2 + (int)floor(dy * zoom + 0.5);

		// Another arrow is already there: this one takes the nearest free place at the same edge.
		center = arrow;
		bSide = (arrow.x <= edge.left || arrow.x >= edge.right);
		for (j = 0; j < 2 * dim.x; j++)
		{
			arrow = center;
			if (bSide) arrow.y += (j % 2) ? (j + 1) / 2 : -j / 2;
			else arrow.x += (j % 2) ? (j + 1) / 2 : -j / 2;
			if (arrow.x < edge.left || arrow.x > edge.right || arrow.y < edge.top || arrow.y > edge.bottom) continue;
			rect = GetArrowRect(arrow, width, dim.x);
			if (IsFree(&rect, last, nb)) break;
		}
		if (j == 2 * dim.x) arrow = center;
		last[nb++] = GetArrowRect(arrow, width, dim.x);

		m_pPixmap->QuickIcon(CHARROW, GetArrowIcon(CoopGetColor(i), dx, dy), POINT(arrow.x - DIMARROW / 2, arrow.y - DIMARROW / 2));
		pos.x = max(2, min(arrow.x - width / 2, dim.x - width - 2));
		pos.y = arrow.y + DIMARROW / 2 + 1;
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
	}

	rect = NoticeGetRect();
	if (!IsRectEmpty(&rect)) name[nbName++] = rect;
	CoopDrawBubbles(top, name, nbName);
	NoticeDraw(m_pPixmap);

	// He waits at a door until all are there.
	if ((i = ShareCountDoor(&j)) > 0 && !CoopGetPause())
	{
		char	res[100], str[100];

		LoadString(TX_COOPWAITDOOR, res, 100);
		sprintf(str, res, i, j);
		DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, 150), str, FONTGOLD);
	}

	// Why does nothing move?
	if (CoopGetState() == COOP_WAIT || CoopGetPause())
	{
		char	res[100];

		LoadString(CoopGetPause() ? TX_COOPPAUSE : TX_COOPWAIT, res, 100);
		DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, 150), res, FONTGOLD);
	}
}

// Writes something in the corner of the level.

void CDecor::CoopTell(int text, const char* pName)
{
	char	res[100], str[100];

	LoadString(text, res, 100);
	sprintf(str, res, pName);
	NotifPush(str);
}

// Goes to the last safe place of another player: with each call, to the next one.

void CDecor::CoopWarp()
{
	static int	last = 0;
	CoopSample	sample, to;
	POINT		pos;
	double		part;
	int			i, player;

	if (CoopGetState() != COOP_PLAY || CoopGetPause()) return;
	if (!m_blupiFocus || IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase || m_blupiNage || m_blupiSurf)
	{
		CoopTell(TX_COOPNOWARP);
		return;
	}

	for (i = 1; i <= MAXCOOP; i++)
	{
		player = (last + i) % MAXCOOP;
		if (!CoopGetPlace(player, &to, &sample, &part) || !(sample.flags & COOPFLAG_SAFE)) continue;
		pos = POINT(sample.validX, sample.validY);
		if (DecorDetect(BlupiRect(pos))) continue; // this level has something there, he would be stuck
		if (m_mission == 10 && !m_bPrivate && ((m_nbTresor == 0 && pos.x > 212) || (m_nbTresor == 1 && pos.x > 788))) continue; // see DrawInfo
		last = player;

		g_bShareMine = TRUE;
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		m_blupiPos = m_blupiValidPos = pos;
		m_blupiFifoNb = 0;
		m_blupiVitesse = POINT(0, 0);
		m_blupiAir = FALSE;
		m_blupiSuspend = FALSE;
		m_blupiJumpAie = FALSE;
		m_blupiTransport = -1;
		m_blupiPosHelico = pos; // a teleporter there does not take him away at once
		StopBlupi(TRUE);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		PlaySound(SOUND_RESSORT, m_blupiPos);
		g_bShareMine = FALSE;
		return;
	}
	CoopTell(TX_COOPNOPLACE);
}

// How has Blupi left the level? For the host, who looks for the next one.

void CDecor::CoopGetEnd(int* pWay, int* pNumber)
{
	*pNumber = 0;
	if (m_blupiAction == ACTION_BYE)
	{
		*pWay = COOPWAY_DOOR;
		*pNumber = ShareGetDoor(IsWorld(m_blupiPos));
	}
	else
	{
		*pWay = m_bFoundCle ? COOPWAY_KEY : COOPWAY_GOAL;
	}
}

// The small picture in the lobby shows the place where the players begin, and not the one where the editor was.

void CDecor::CoopLookAtStart()
{
	m_posDecor = GetPosDecor(m_blupiStartPos[0]);
}

// The cheat that opens all doors, for the level that comes next (CDecor::SetAllMissions is for the one that runs).

void CDecor::CoopSetAllDoors(BOOL bOpen)
{
	m_bCheatDoors = bOpen;
}

BOOL CDecor::CoopGetAllDoors()
{
	return m_bCheatDoors;
}

// Blupi has fallen out of the level. This is the end of a level for one player, but the others are still
// there: he comes back like after any other accident.

void CDecor::CoopFall()
{
	POINT	pos, posDecor;

	BlupiDead(ACTION_HIDE, -1);
	StopVehicleSound();
	m_blupiAction = ACTION_HIDE;
	m_blupiIcon = -1;
	m_blupiPhase = 0;
	m_blupiFront = FALSE;
	m_blupiPos = m_blupiValidPos;
	posDecor = GetPosDecor(m_blupiPos);
	pos.x = m_blupiPos.x - posDecor.x;
	pos.y = m_blupiPos.y - posDecor.y;
	VoyageInit(VoyageGetPosVie(m_nbVies), pos, 48, GetBlupiChannelStandard());
}
