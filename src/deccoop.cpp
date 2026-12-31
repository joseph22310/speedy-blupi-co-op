// DecCoop.cpp
//

#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "cheats.h"
#include "colors.h"
#include "custom.h"
#include "coop.h"
#include "keys.h"
#include "decor.h"
#include "dectables.h"
#include "emote.h"
#include "game.h"
#include "gravity.h"
#include "misc.h"
#include "notice.h"
#include "record.h"
#include "resource.h"
#include "share.h"
#include "step.h"
#include "submarine.h"
#include "text.h"
#include "view.h"
#include "watch.h"

// Not in the original: the other players in the levels for one player, and in the battles. See coop.h.

// Reads a level from the editor. Everything that a game for one player can read is also good here: a very old version
// has less in it, and becomes a new one. Returns NULL if a part of it is missing.

#define CELLSIZE	(OLDCELX * OLDCELY * sizeof(FileCell))
#define LEVELSIZE	((int)(sizeof(DescFile) + 2 * CELLSIZE + OLDOBJECT * sizeof(MoveObject)))

static BYTE* MakeCustom(BYTE* pData, int size, int* pSize)
{
	BYTE*	pNew;
	BYTE*	pObject;
	int		need, half = OLDOBJECT / 2 * sizeof(MoveObject);
	short	minRev;

	if (pData == NULL) return NULL;
	if (size < LEVELSIZE) // a very old one can become longer
	{
		pNew = (BYTE*)calloc(LEVELSIZE, 1);
		if (pNew != NULL) memcpy(pNew, pData, size);
		free(pData);
		if (pNew == NULL) return NULL;
		pData = pNew;
	}
	need = *pSize = LevelGetSize(pData, max(size, LEVELSIZE));

	if (size >= (int)sizeof(DescFile) && ((DescFile*)pData)->majRev == 1 && ((DescFile*)pData)->minRev <= 1) // see CDecor::Read
	{
		minRev = ((DescFile*)pData)->minRev;
		((DescFile*)pData)->minRev = 2;
		*pSize = LEVELSIZE;
		pObject = pData + sizeof(DescFile) + (minRev == 0 ? 1 : 2) * CELLSIZE;
		need = pObject + half - pData;
		memmove(pData + LEVELSIZE - 2 * half, pObject, half);
		ZeroMemory(pData + LEVELSIZE - half, half);
		if (minRev == 0) memset(pData + sizeof(DescFile) + CELLSIZE, -1, CELLSIZE);
	}
	if (size >= need) return pData;
	free(pData);
	return NULL;
}

static BYTE* ReadCustom(const char* pFilename, int* pSize)
{
	int		size;
	BYTE*	pData = LevelReadFile(pFilename, MAXLEVELFILE, &size);

	return MakeCustom(pData, size, pSize);
}

// The same for one that has no file yet, see CEvent::ImportAll.

BYTE* LevelReadData(const BYTE* pData, int size, int* pSize)
{
	int		sizeLevel;
	BYTE*	pLevel = LevelUnpack(pData, size, &sizeLevel);

	return MakeCustom(pLevel, sizeLevel, pSize);
}

BYTE* CDecor::ReadLevelData(const BYTE* pData, int size, int* pSize)
{
	return LevelReadData(pData, size, pSize);
}

// Is there a level of the editor with this number, for battles or not?

BOOL CDecor::CoopIsCustom(int gamer, int mission, BOOL bBattle)
{
	static DescFile	desc;
	char	filename[MAX_PATH];
	FILE*	file;
	BOOL	bOK;

	if (mission <= COOP_CUSTOM || mission > COOP_CUSTOM + NBCUSTOM) return FALSE;
	GetMissionPath(filename, gamer, mission - COOP_CUSTOM, TRUE);
	file = fopen(filename, "rb");
	if (file == NULL) return FALSE;
	bOK = (fread(&desc, sizeof(desc), 1, file) == 1);
	fclose(file);
	return IsBattleFile(&desc) == bBattle || !bOK;
}

// Reads the file of a level, for all players. It must be freed with free.

BYTE* CDecor::CoopReadLevel(int gamer, int mission, int* pSize, BOOL* pbOriginal)
{
	char	filename[MAX_PATH], world[MAX_PATH];

	if (mission > COOP_CUSTOM)
	{
		*pbOriginal = FALSE;
		GetMissionPath(filename, gamer, mission - COOP_CUSTOM, TRUE);
		return ReadCustom(filename, pSize);
	}

	GetMissionReadPath(filename, gamer, mission, FALSE);
	GetWorldPath(world, mission);
	*pbOriginal = (strcmp(filename, world) == 0);

	return LevelReadFile(filename, MAXLEVELFILE, pSize);
}

// Can this level be finished? Otherwise there are only doors to others in it, or it doesn't exist.

BOOL CDecor::CoopIsLevel(int gamer, int mission)
{
	BYTE*		pData;
	FileCell*	pCell;
	MoveObject*	pObject;
	int			i, size;
	BOOL		bOriginal, bLevel = FALSE;

	pData = CoopReadLevel(gamer, mission, &size, &bOriginal);
	if (pData == NULL) return FALSE;
	if (CoopCheckLevel(pData, size))
	{
		if (mission > COOP_CUSTOM && ((DescFile*)pData)->LEVELHUB != 0) bLevel = TRUE; // they play all its levels: see hubgame.h
		for (i = 0; i < LevelGetNbObject(pData, size); i++)
		{
			pObject = LevelGetObject(pData, i);
			if (pObject->type == TYPE_GOAL || pObject->type == TYPE_CLE) bLevel = TRUE;
		}
		// In a level of the editor, a door doesn't lead to another one: who goes through it has won.
		pCell = (FileCell*)(pData + sizeof(DescFile));
		for (i = 0; i < LevelGetNbCell(pData) && mission > COOP_CUSTOM; i++)
		{
			if (GetSign(pCell[i].icon) != -1) bLevel = TRUE;
		}
	}
	free(pData);
	return bLevel;
}

static BOOL		g_bVehicle = FALSE;

// The level has made a step: tells the others where Blupi is now.

void CDecor::CoopStep()
{
	CoopSample	sample;
	POINT		pos;

	if (LivesAreCounted()) LivesKeep(m_nbVies);
	else if (!m_bMulti) m_nbVies = COOP_LIVES;

	RecordChests(m_nbTresor, m_totalTresor);
	if (IsBlupiVehicle() && !g_bVehicle) RecordCount(STAT_VEHICLES);
	g_bVehicle = IsBlupiVehicle();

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
	sample.x = m_blupiPos.x;
	sample.y = m_blupiPos.y;
	sample.icon = (short)m_blupiIcon;
	sample.channel = (BYTE)m_blupiChannel;
	sample.lift = -1;
	sample.validX = m_blupiValidPos.x;
	sample.validY = m_blupiValidPos.y;

	// What is around him blinks when it is almost over, like in Build. In a battle, only he sees this: an
	// invisible player must stay invisible.
	if (m_blupiTimeShield > 25 || m_time % 4 < 2 || m_bMulti)
	{
		if (m_blupiShield)     sample.sec = (m_blupiShield & SHIELD_FIRST) ? SEC_SHIELDFIRST : SEC_SHIELD;
		else if (m_blupiPower) sample.sec = SEC_POWER;
		else if (m_blupiCloud) sample.sec = SEC_CLOUD;
		else if (m_blupiHide)  sample.sec = SEC_HIDE;
	}
	if (BlupiIsFront()) sample.flags |= COOPFLAG_FRONT;
	sample.flags |= COOPFLAG_SAFE;
	if (m_bHelicoMarch) sample.flags |= COOPFLAG_ENGINE;
	if (m_bHelicoStop) sample.flags |= COOPFLAG_ENGINE << 1;
	if (m_bJeepMarch) sample.flags |= COOPFLAG_ENGINE << 2;
	if (m_bJeepStop) sample.flags |= COOPFLAG_ENGINE << 3;
	if (GravityIsTurned(-1)) sample.flags |= COOPFLAG_UP;

	sample.crate = ShareGetCrate(&sample.crateX);
	ShareGetBody(&sample);
	sample.lives = (BYTE)max(m_nbVies, 0);
	EmoteGetSample(&sample.emote, &sample.emoteTime);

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
	HeadTell(&sample);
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
		flags = CoopGetBlupi(i, &pos, &sample) && !GravityIsSample(&sample) ? sample.flags : 0;
		for (j = 0; j < 4; j++) m_pSound->LoopOther(i, engine[j], (flags & (COOPFLAG_ENGINE << j)) != 0, GetPosSound(pos));
	}
}

// Where he was when he told his place. If a lift carries him, he goes with this lift as it is here and
// now, otherwise he would shake on it.

POINT CDecor::CoopGetPos(const CoopSample* pSample)
{
	POINT	pos = { pSample->x, pSample->y };
	int		type, rank = ShareGetRank(pSample->lift);

	if (HeadFollow(pSample, &pos)) return pos;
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

// Where to draw another player in this moment. Returns FALSE if he can't be seen. With bHidden, also where he is
// while he comes back after an accident.

BOOL CDecor::CoopGetBlupi(int player, POINT* pPos, CoopSample* pSample, BOOL bHidden)
{
	if (!CoopGetBlupiPos(player, pPos, pSample, bHidden)) return FALSE;
	if (pSample->icon != -1) pPos->x += ShareGetShift(player, *pPos, pSample);
	return TRUE;
}

// The same without a look at the crates, see CDecor::ShareShift.

BOOL CDecor::CoopGetBlupiPos(int player, POINT* pPos, CoopSample* pSample, BOOL bHidden)
{
	CoopSample	to;
	POINT		pos;
	double		part;
	int			gap;

	if (!CoopGetPlace(player, pSample, &to, &part, bHidden)) return FALSE;

	*pPos = CoopGetPos(pSample);
	if (to.icon == -1 || pSample->icon == -1) return TRUE;

	// Further than anybody can go in this time: he is somewhere else now.
	pos = CoopGetPos(&to);
	gap = DIMOBJX * max(to.time - pSample->time, 1);
	if (abs(pos.x - pPos->x) > gap || abs(pos.y - pPos->y) > gap) return TRUE;

	pPos->x += (int)floor((pos.x - pPos->x) * part + 0.5);
	pPos->y += (int)floor((pos.y - pPos->y) * part + 0.5);
	if (to.lift == pSample->lift) pSample->liftX += (short)floor((to.liftX - pSample->liftX) * part + 0.5); // for a crate
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// The angel of another player

// After most accidents, Blupi only has other pictures. But after an explosion he can disappear, and an angel flies up. In
// the lava, he goes up himself, with a lot of smoke. Both belong to BlupiDead and VoyageInit, and only the player himself
// has them. The others know it from the sound, which also comes from the older versions.

#define ANGELTIME	100		// ACTION_CLEAR2 in BlupiStep
#define ANGELWAY	300
#define LAVATIME	70		// ACTION_CLEAR3
#define LAVABEGIN	30		// so long he can still be seen in the lava, see VoyageDraw
#define LAVAWAY		2000

typedef struct
{
	int		time;			// steps, or -1
	BOOL	bLava;
	POINT	pos;
}
Angel;

static Angel	g_angel[MAXCOOP];

void AngelReset()
{
	int		i;

	for (i = 0; i < MAXCOOP; i++) g_angel[i].time = -1;
}

void AngelStart(int player, POINT pos, BOOL bLava)
{
	g_angel[player].time = 0;
	g_angel[player].bLava = bLava;
	g_angel[player].pos = pos;
}

void AngelStep()
{
	int		i;

	for (i = 0; i < MAXCOOP; i++)
	{
		if (g_angel[i].time == -1) continue;
		if (++g_angel[i].time >= (g_angel[i].bLava ? LAVATIME : ANGELTIME)) g_angel[i].time = -1;
	}
}

void CDecor::AngelDraw(POINT posDecor)
{
	POINT	pos;
	int		i, time;

	if (!CoopIsPlaying()) return;
	for (i = 0; i < MAXCOOP; i++)
	{
		time = g_angel[i].time;
		if (time == -1) continue;
		pos = g_angel[i].pos - posDecor;
		if (!g_angel[i].bLava)
		{
			pos.y += StepShown(-ANGELWAY, time, ANGELTIME);
			m_pPixmap->QuickIcon(CHELEMENT, 230 + time / 2 % 12, pos);
		}
		else if (time > LAVABEGIN)
		{
			pos.y += StepShown(-LAVAWAY, time - LAVABEGIN, LAVATIME);
			m_pPixmap->QuickIcon(CHELEMENT, 40, pos);
		}
	}
}

// Once per picture, like VoyageSmoke.

void CDecor::AngelSmoke()
{
	int		i, phase;

	if (!CoopIsPlaying()) return;
	for (i = 0; i < MAXCOOP; i++)
	{
		if (g_angel[i].time == -1 || !g_angel[i].bLava || ShareFindPlace(FALSE) == -1) continue;
		phase = max(g_angel[i].time - LAVABEGIN, 0);
		VoyageSmokeAt(POINT(g_angel[i].pos.x, g_angel[i].pos.y - phase * LAVAWAY / LAVATIME), phase);
	}
}

// In a battle, the others are in g_netBlupi, so that all the rest is like in the original.

void CDecor::CoopFillNet()
{
	CoopSample	sample;
	POINT		pos;
	int			i;

	if (!m_bMulti || !CoopIsPlaying()) return; // without a level, DrawMap does it
	for (i = 0; i < MAXCOOP; i++)
	{
		g_netBlupi[i].icon = -1;
		if (!CoopGetBlupi(i, &pos, &sample)) continue;
		g_netBlupi[i].pos = pos;
		g_netBlupi[i].icon = sample.icon;
		g_netBlupi[i].bSub = SubIsIcon(sample.icon) && SubIsWater(CoopGetPos(&sample));
		g_netBlupi[i].bUp = GravityIsSample(&sample);
		g_netBlupi[i].sec = sample.sec;
		g_netBlupi[i].channel = sample.channel;
	}
}

// Draws the other players, first those behind the blocks, and at the end those in front of everything. In a battle,
// they are in Build, but who only looks at them also sees the invisible ones.

void CDecor::CoopDraw(POINT posDecor, BOOL bFront)
{
	CoopSample	sample;
	POINT		pos;
	int			i, j, channel;

	if (!CoopIsTogether() && !CoopIsWatching()) return;

	for (i = MAXCOOP - 1; i >= 0; i--)
	{
		if (!CoopGetBlupi(i, &pos, &sample)) continue;
		if (m_bMulti && sample.sec != SEC_HIDE) continue;
		if (((sample.flags & COOPFLAG_FRONT) != 0) != (bFront != FALSE)) continue;

		pos = pos - posDecor;
		if (sample.emote == 0 && (pos.x < -2 * DIMOBJX || pos.y < -2 * DIMOBJY || pos.x > g_viewDim.x + DIMOBJX || pos.y > g_viewDim.y + DIMOBJY)) continue;
		pos = EmotePos(i, pos);
		SizeBegin(i, pos, sample.channel, sample.icon);

		if (sample.sec == SEC_SHIELDFIRST || (sample.sec == SEC_SHIELD && HasFirstLook()))
		{
			m_pPixmap->QuickIcon(CHELEMENT, ICON_SHIELDFIRST - 144 + table_first_shield_blupi[m_time / 2 % 4], POINT(pos.x, pos.y + 2));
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
		if (channel == CHBLUPI) channel = GetBlupiChannel(CheatIsDisco(i) ? CheatGetColor(i) : CoopGetLook(i));
		if (sample.sec == SEC_HIDE)
		{
			m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xF5, POINT(0, 0), 0, TRUE);
			m_pPixmap->DrawIcon(CHTEMP, channel, sample.icon, POINT(0, 0), 1, FALSE);
			m_pPixmap->DrawIcon(CHTEMP, CHOBJECT, 0xED, POINT(0, 0), 0, TRUE);
			m_pPixmap->QuickIcon(CHTEMP, 0, pos);
		}
		else if (SubIsIcon(sample.icon) && SubIsWater(CoopGetPos(&sample)))
		{
			SubDraw(m_pPixmap, -1, channel, sample.icon, pos);
		}
		else
		{
			m_pPixmap->SlimeIcon(channel, sample.icon, pos, SlimeGetOn(i, channel, sample.icon));
		}
		m_pPixmap->SetFlip(FALSE);
		EmoteEffect(i, pos);
		SizeEnd();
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
	int			i, j, higher, step, most, best, away[MAXCOOP], player[MAXCOOP], nbBubble = 0;

	if (!IsHud()) dimHud = POINT(LXIMAGE, LYIMAGE);
	memcpy(used, pList, nb * sizeof(RECT));

	for (i = 0; i < MAXCOOP; i++)
	{
		if (!NoticeGetBubble(i, &dim)) continue;
		if (i == CoopGetSelf())
		{
			if (m_bMulti && m_blupiHide) continue; // in a battle, an invisible player stays invisible
			if (CoopIsWatching()) continue;
			pos = m_blupiPos;
			higher = SizeTop(i, m_blupiChannel, m_blupiIcon);
		}
		else
		{
			if (!CoopGetBlupi(i, &pos, &sample)) continue;
			if (m_bMulti && sample.sec == SEC_HIDE && !CoopIsWatching()) continue;
			higher = SizeTop(i, sample.channel, sample.icon);
		}
		pos.x += DIMBLUPIX / 2 - posView.x;
		pos.y += DIMBLUPIY / 2 - posView.y;
		if (pos.x < -DIMBLUPIX / 4 || pos.x > g_viewDim.x + DIMBLUPIX / 4 || pos.y < -DIMBLUPIY / 4 || pos.y > g_viewDim.y + DIMBLUPIY / 4) continue;

		head = ViewToHud(POINT(pos.x, pos.y - DIMBLUPIY / 2 - higher - (m_bMulti ? BUBBLEDISC : 0)));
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

	for (i = 0; i < MAXCOOP && (!m_bMulti || CoopIsWatching()) && !VideoHidesNames(); i++) // in a battle, nobody tells the others where he is
	{
		if (!CoopGetBlupi(i, &pos, &sample)) continue;

		strcpy(text, CoopGetName(i));
		width = GetTextWidth(text, FONTLITTLE);
		pos.x += DIMBLUPIX / 2 - posView.x;
		pos.y += DIMBLUPIY / 2 - posView.y;

		if (pos.x > -DIMBLUPIX / 4 && pos.x < g_viewDim.x + DIMBLUPIX / 4 && pos.y > -DIMBLUPIY / 4 && pos.y < g_viewDim.y + DIMBLUPIY / 4)
		{
			pos.y -= DIMBLUPIY / 2 + SizeTop(i, sample.channel, sample.icon) + (m_bMulti ? BUBBLEDISC : 0);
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

		m_pPixmap->QuickIcon(CHARROW, GetArrowIcon(CoopGetLook(i), dx, dy), POINT(arrow.x - DIMARROW / 2, arrow.y - DIMARROW / 2));
		pos.x = max(2, min(arrow.x - width / 2, dim.x - width - 2));
		pos.y = arrow.y + DIMARROW / 2 + 1;
		DrawText(m_pPixmap, pos, text, FONTLITTLE);
	}

	rect = NoticeGetRect();
	if (!IsRectEmpty(&rect)) name[nbName++] = rect;
	if (!VideoHidesNames())
	{
		CoopDrawBubbles(top, name, nbName);
		NoticeDraw(m_pPixmap);
		if (CoopGetState() == COOP_PLAY) NoticeDrawResult(m_pPixmap, FALSE);
		if (CoopGetState() == COOP_PLAY) NoticeDrawJoin(m_pPixmap);
	}

	// He waits at a door until all are there.
	if ((i = ShareCountDoor(&j)) > 0 && !CoopGetPause())
	{
		char	res[100], str[100];

		LoadString(TX_COOPWAITDOOR, res, 100);
		sprintf(str, res, i, j);
		DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, 150), str, FONTGOLD);
	}

	// The same at the goal.
	if ((i = ShareCountGoal(&j)) > 0 && !CoopGetPause())
	{
		char	res[100], str[100];
		POINT	pos = HudPos(LXIMAGE / 2, 150 + DIMTEXTY + 2);

		LoadString(CoopGetOption(COOPOPTION_ONCE) ? TX_COOPWAITGOAL : TX_COOPWAITDOOR, res, 100);
		sprintf(str, res, i, j);
		DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, 150), str, FONTGOLD);
		LoadString(TX_GOALKEYS, str, 100);
		KeysFix(str);
		pos.x -= GetTextWidth(str, FONTLITTLE) / 2;
		DrawText(m_pPixmap, pos, str, FONTLITTLE);
	}

	// Why does nothing move?
	if ((CoopGetState() == COOP_WAIT || CoopGetPause()) && !CoopIsReplay())
	{
		char	res[100];

		LoadString(CoopIsEntering() ? TX_ENTERING : CoopGetPause() ? TX_COOPPAUSE : TX_COOPWAIT, res, 100);
		DrawTextCenter(m_pPixmap, HudPos(LXIMAGE / 2, 150), res, FONTGOLD);
	}
}

// Writes something in the corner of the level.

void CDecor::CoopTell(int text, const char* pName)
{
	char	res[100], str[100];

	LoadString(text, res, 100);
	if (text == TX_EMOTEHINT) KeysFix(res);
	sprintf(str, res, pName);
	NotifPush(str);
}

// Goes to another player: with each call, to the next one.

void CDecor::CoopWarp()
{
	static int	last = 0;
	CoopSample	sample, to;
	POINT		pos, valid;
	double		part;
	int			i, player, num;

	if (CoopGetState() != COOP_PLAY || CoopGetPause()) return;
	if ((!m_blupiFocus && !ShareIsWaiting()) || IsBlupiVehicle() || m_blupiBalloon || m_blupiEcrase || (m_blupiNage && !FlyIsOn()) || m_blupiSurf)
	{
		CoopTell(TX_COOPNOWARP);
		return;
	}

	for (i = 1; i <= MAXCOOP; i++)
	{
		player = (last + i) % MAXCOOP;
		if (!CoopGetPlace(player, &to, &sample, &part) || !(sample.flags & COOPFLAG_SAFE)) continue;
		num = GoalGet(player);
		if (num != -1 && ShareIsWaiting()) continue; // both are already there
		if (num != -1) pos = m_moveObject[num].posCurrent;
		else if (!BringFindPlayer(player, &sample, &pos, &valid)) continue;
		if (m_mission == 10 && !m_bPrivate && ((m_nbTresor == 0 && pos.x > 212) || (m_nbTresor == 1 && pos.x > 788))) continue; // see DrawInfo
		last = player;

		g_bShareMine = TRUE;
		GoalLeave();
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, 20);
		ObjectStart(m_blupiPos, TYPE_MAGICTRACK, -20);
		m_blupiPos = pos;
		if (num == -1) m_blupiValidPos = valid;
		m_blupiFifoNb = 0;
		m_blupiVitesse = POINT(0, 0);
		m_blupiAir = FALSE;
		m_blupiSuspend = FALSE;
		m_blupiJumpAie = FALSE;
		m_blupiTransport = -1;
		m_blupiPosHelico = pos; // a teleporter there does not take him away at once
		StopBlupi(TRUE);
		if (num != -1) GoalWait(num);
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
// there: he comes back like after any other accident, if he has a life left.

void CDecor::CoopFall()
{
	POINT	pos, posDecor;

	BlupiDead(ACTION_HIDE, -1);
	RecordDied(STAT_DIEDFALL);
	RecordLost();
	StopVehicleSound();
	m_blupiAction = ACTION_HIDE;
	m_blupiIcon = -1;
	m_blupiPhase = 0;
	m_blupiFront = FALSE;
	BackPlace(TRUE);
	CoopDied();
	if (!LivesLeft())
	{
		m_nbVies = 0;
		m_term = -1; // see UpdateFrame
		return;
	}
	posDecor = GetPosDecor(m_blupiPos);
	pos.x = m_blupiPos.x - posDecor.x;
	pos.y = m_blupiPos.y - posDecor.y;
	VoyageInit(VoyageGetPosVie(m_nbVies), pos, 48, GetBlupiChannelStandard());
}
