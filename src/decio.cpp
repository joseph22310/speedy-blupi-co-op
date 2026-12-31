// DecIO.cpp
//

#include "chestdoor.h"
#include "def.h"
#include "decor.h"
#include "hubgame.h"
#include "levels.h"
#include "tune.h"
#include "custom.h"
#include "game.h"
#include "resource.h"
#include "misc.h"
#include "npc.h"
#include "paint.h"
#include "joint.h"
#include <limits.h>

/////////////////////////////////////////////////////////////////////////////
// Not in the original: more objects than OLDOBJECT
//
// The file of a level has OLDOBJECT objects, like in the original. All others come behind them (MoreObjects). A level without
// this has exactly OLDOBJECT places in m_moveObject. When all of them are taken, there is no room for a shot or an explosion:
// the levels of the games must stay like that. A larger one always has some more places than objects.
// For several players, this number must be the same on all computers. So only the file decides it.

#define MOREFREE		50		// with less free places, a level becomes a larger one when the editor writes it
#define LEVELSIZE(p)	((int)(sizeof(DescFile) + 2 * LevelGetNbCell(p) * sizeof(FileCell) + OLDOBJECT * sizeof(MoveObject)))

int		g_nbPlace = OLDOBJECT;

// pObject has MAXMOVEOBJECT places. The free ones at the beginning are filled first. Returns how many objects come behind the
// usual end of the file, or -1 if it is a level like in the original.

int ObjectsPack(MoveObject* pObject)
{
	int		i, to = 0, dest, nb = 0, nbMore = 0;

	for (i = 0; i < OLDOBJECT; i++) nb += (pObject[i].type != 0);
	for (i = OLDOBJECT; i < MAXMOVEOBJECT; i++)
	{
		if (pObject[i].type == 0) continue;
		while (to < OLDOBJECT && pObject[to].type != 0) to++;
		dest = (to < OLDOBJECT) ? to : OLDOBJECT + nbMore++;
		nb++;
		if (dest == i) continue;
		pObject[dest] = pObject[i];
		ZeroMemory(&pObject[i], sizeof(MoveObject));
	}
	return (nb > OLDOBJECT - MOREFREE) ? nbMore : -1;
}

int ObjectsPlaces(int nbMore)
{
	return (nbMore < 0) ? OLDOBJECT : min(OLDOBJECT + nbMore + MOREPLACES, MAXMOVEOBJECT);
}

void CDecor::SetPlaces(int nb)
{
	g_nbPlace = min(max(nb, OLDOBJECT), MAXMOVEOBJECT);
	ZeroMemory(&m_moveObject[g_nbPlace], (MAXMOVEOBJECT - g_nbPlace) * sizeof(MoveObject));
}

// The editor always gets more places, unless the host of a level that is built together has an older version.

BOOL CDecor::MorePlaces()
{
	int		limit = JointGetMost();

	if (g_nbPlace >= limit) return FALSE;
	SetPlaces(min(g_nbPlace + MOREPLACES, limit));
	return TRUE;
}

// The level of the editor is played: like when it comes from its file.

void CDecor::PlayPlaces()
{
	SetPlaces(ObjectsPlaces(ObjectsPack(m_moveObject)));
}

// Where all of its objects end.

static int GetEnd(const void* pLevel, int size)
{
	int					usual = (size == 0 || size >= (int)sizeof(DescFile)) ? LEVELSIZE(pLevel) : INT_MAX;
	const MoreObjects*	pMore = (const MoreObjects*)((const BYTE*)pLevel + usual);

	if (size < (int)sizeof(MoreObjects) || size - (int)sizeof(MoreObjects) < usual) return usual;
	if (pMore->magic != MORE_MAGIC || pMore->nb < 0 || pMore->nb > MAXMOVEOBJECT - OLDOBJECT) return usual;
	if (size < (int)(usual + sizeof(MoreObjects) + pMore->nb * sizeof(MoveObject))) return usual;
	return usual + sizeof(MoreObjects) + pMore->nb * sizeof(MoveObject);
}

// The colors of its blocks come behind the objects.

int LevelGetPaint(const void* pLevel, int size)
{
	int		end = GetEnd(pLevel, size);

	return (size > end && PaintGetSize((const BYTE*)pLevel + end, size - end) > 0) ? end : 0;
}

// How much of it is a level? Shorter than that, it is damaged.

int LevelGetSize(const void* pLevel, int size)
{
	int		end = GetEnd(pLevel, size);

	if (size > end) end += PaintGetSize((const BYTE*)pLevel + end, size - end);
	if (size > end) end += LevelCheckTail((const BYTE*)pLevel + end, size - end);
	return end;
}

// What is behind everything else: what its Blupis say, and its own music.

int LevelCheckTail(const void* pTail, int size)
{
	int		end = NpcCheckPart(pTail, size);

	if (size > end) end += TuneCheck((const BYTE*)pTail + end, size - end);
	return end;
}

int LevelGetTail(const void* pLevel, int size)
{
	int		end = GetEnd(pLevel, size);

	if (size > end) end += PaintGetSize((const BYTE*)pLevel + end, size - end);
	return (size > end) ? LevelCheckTail((const BYTE*)pLevel + end, size - end) : 0;
}

// Returns the number of the music.

static int TakeTail(const BYTE* pTail, int size)
{
	int		end = NpcCheckPart(pTail, size);

	NpcReadPart(pTail, size);
	return (size > end) ? TuneRead(pTail + end, size - end) : 0;
}

BOOL LevelIsLarge(const void* pLevel, int size)
{
	return GetEnd(pLevel, size) > LEVELSIZE(pLevel);
}

int LevelGetNbObject(const void* pLevel, int size)
{
	return OLDOBJECT + (LevelIsLarge(pLevel, size) ? ((const MoreObjects*)((const BYTE*)pLevel + LEVELSIZE(pLevel)))->nb : 0);
}

int LevelGetPlaces(const void* pLevel, int size)
{
	return ObjectsPlaces(LevelIsLarge(pLevel, size) ? LevelGetNbObject(pLevel, size) - OLDOBJECT : -1);
}

MoveObject* LevelGetObject(void* pLevel, int number)
{
	return (MoveObject*)((BYTE*)pLevel + LEVELSIZE(pLevel) + ((number < OLDOBJECT) ? 0 : sizeof(MoreObjects))) + number - OLDOBJECT;
}

/////////////////////////////////////////////////////////////////////////////

// The level gets another size, and keeps what is in it. What would be outside is lost: see GetNeed. dim: 0 is as large as the
// screen, like in m_dimDecor.

void CDecor::Resize(POINT dim)
{
	static Grid<Cellule>	decor, bigDecor;
	int		x, y;

	if (dim.x == m_dimDecor.x && dim.y == m_dimDecor.y) return;
	decor.Copy(m_decor);
	bigDecor.Copy(m_bigDecor);
	m_dimDecor = dim;
	SetCells(POINT((dim.x == 0) ? g_celX : dim.x, (dim.y == 0) ? g_celY : dim.y));
	CellClear(m_decor.cell, m_decor.GetNb());
	CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
	for (x = 0; x < min(g_celX, decor.dimX); x++)
	{
		for (y = 0; y < min(g_celY, decor.dimY); y++)
		{
			m_decor[x][y] = decor[x][y];
			m_bigDecor[x][y] = bigDecor[x][y];
		}
	}
	m_posDecor.x = min(m_posDecor.x, max(g_celX * DIMOBJX - LXIMAGE, 0));
	m_posDecor.y = min(m_posDecor.y, max(g_celY * DIMOBJY - LYIMAGE, 0));
	if (dim.x == 0) m_posDecor.x = 0;
	if (dim.y == 0) m_posDecor.y = 0;
}

// The smallest size where everything still has its place.

POINT CDecor::GetNeed()
{
	POINT	need = POINT(OLDCELX, OLDCELY);
	int		x, y, i;

	for (x = 0; x < g_celX; x++)
	{
		for (y = 0; y < g_celY; y++)
		{
			if (m_decor[x][y].icon == -1 && m_bigDecor[x][y].icon == -1) continue;
			need.x = max(need.x, x + 1);
			need.y = max(need.y, y + 1);
		}
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_moveObject[i].type == 0) continue;
		need.x = max(need.x, max(m_moveObject[i].posStart.x, m_moveObject[i].posEnd.x) / DIMOBJX + 1);
		need.y = max(need.y, max(m_moveObject[i].posStart.y, m_moveObject[i].posEnd.y) / DIMOBJY + 1);
	}
	for (i = 0; i < NBTEAM; i++)
	{
		if (i >= MAXTEAM && !((m_startTeams | m_startCoop) & 1 << i)) continue;
		need.x = max(need.x, m_blupiStartPos[i].x / DIMOBJX + 1);
		need.y = max(need.y, m_blupiStartPos[i].y / DIMOBJY + 1);
	}
	return need;
}

void CDecor::GetMissionPath(char* str, int user, int mission, BOOL bUser)
{
	if (bUser)
	{
		sprintf(str, "data\\u%.3d-%.3d.blp", user, mission);
		AddUserPath(str);
	}
	else
	{
		GetWorldCopyPath(str, mission); // original: data\world%.3d.blp, the level of the game
		AddUserPath(str);
	}
}

// Not in the original: the same for a level that is only read. It is the level of the game as long as
// it has not been changed.

void CDecor::GetMissionReadPath(char* str, int user, int mission, BOOL bUser)
{
	GetMissionPath(str, user, mission, bUser);
	if (!bUser && !IsFile(str)) GetWorldPath(str, mission);
}

// Not in the original: a level has just been imported. Both games write the same kind of file, but the
// first one has another lava, other backgrounds and other rules. If the level comes from it, the file
// gets the background of the first game, which stands for all of this (see game.h).
// The levels on its CD have an older version number. Those from its editor have the same number as in the
// second game: they are known by their Dream blocks, or by lava without anything that only the second
// game has. If nothing tells the game, the level stays as it is.

#define VERSION_FIRST	2		// the levels on the CD of the first game are 1.2, those of the second one 1.3
#define MAXCEL_FIRST	237		// number of different cells in the first game
#define FILE_GAME		1		// in DescFile::reserve2[0]: the background already tells the game

static BOOL IsFromFirst(const BYTE* pData, int size)
{
	const DescFile*		pDesc = (const DescFile*)pData;
	const FileCell*		pCell = (const FileCell*)(pDesc + 1);
	const MoveObject*	pObject = (const MoveObject*)(pCell + 2 * OLDCELX * OLDCELY);	// m_bigDecor is before them
	BOOL	bFirst = FALSE;
	int		i, icon;

	if (!HasFirstGame() || size < (int)sizeof(DescFile) || pDesc->majRev != 1) return FALSE;
	if (pDesc->reserve2[0] == FILE_GAME || pDesc->region < 0 || pDesc->region >= NBREGION_FIRST) return FALSE;
	if (pDesc->minRev <= VERSION_FIRST) return TRUE;
	if ((const BYTE*)(pObject + OLDOBJECT) > pData + size) return FALSE;	// a larger level always has FILE_GAME

	for (i = 0; i < OLDCELX * OLDCELY; i++)
	{
		icon = pCell[i].icon;
		if (icon >= Object::Dream_1 && icon <= Object::Dream_20) bFirst = TRUE;
		if (icon == Object::Lava_1) bFirst = TRUE;
		if (icon >= MAXCEL_FIRST || icon == CEL_LAVAFIRST) return FALSE;
	}
	for (i = 0; i < OLDOBJECT; i++)
	{
		// from here on, the types up to those of the bombs of several players are new
		if (pObject[i].type >= TYPE_INVERT && pObject[i].type < TYPE_BOMBEPERSO1) return FALSE;
	}
	return bFirst;
}

void CDecor::ImportLevel(BYTE* pData, int size)
{
	if (IsFromFirst(pData, size)) ((DescFile*)pData)->region += REGION_FIRST;
}

void CDecor::ImportMission(char* filename)
{
	static BYTE	data[sizeof(DescFile) + 2 * OLDCELX * OLDCELY * sizeof(FileCell) + OLDOBJECT * sizeof(MoveObject)];
	FILE*	file;
	int		size;

	file = fopen(filename, "r+b");
	if (file == NULL) return;
	size = fread(data, 1, sizeof(data), file);
	if (IsFromFirst(data, size))
	{
		((DescFile*)data)->region += REGION_FIRST;
		fseek(file, 0, SEEK_SET);
		fwrite(data, sizeof(DescFile), 1, file);
	}
	fclose(file);
}

// The beginning of the file.

void CDecor::FillDesc(DescFile* pBuffer)
{
	int i;

	memset(pBuffer, 0, sizeof(DescFile));

	pBuffer->majRev = 1;
	pBuffer->minRev = 3;
	*pBuffer->reserve1 = 0;
	pBuffer->posDecor = m_posDecor;
	pBuffer->dimDecor = m_dimDecor;
	pBuffer->music = m_music;
	pBuffer->region = m_region;
	pBuffer->reserve2[0] = FILE_GAME; // not in the original, see ImportMission
	pBuffer->reserve2[1] = m_bBattleLevel ? FILE_BATTLE : 0;
	pBuffer->LEVELHUB = HubIs();
	LevelSetNumber(pBuffer, m_levelNumber);
	LevelSetMaker(pBuffer, m_maker);
	LevelSetDim(pBuffer, POINT(g_celX, g_celY));
	strcpy(pBuffer->name, m_missionTitle);

	for (i = 0; i < MAXTEAM; i++)
	{
		pBuffer->blupiPos[i] = m_blupiStartPos[i];
	}

	for (i = 0; i < MAXTEAM; i++)
	{
		pBuffer->blupiDir[i] = m_blupiStartDir[i];
	}
}

BOOL CDecor::Write(int gamer, int mission, BOOL bUser)
{
	char	filename[FILENAME_MAX];
	BYTE*	pLevel;
	int		size;
	BOOL	bOK;

	GetMissionPath(filename, gamer, mission, bUser);
	pLevel = MakeLevel(&size);
	if (pLevel == NULL) return FALSE;
	bOK = LevelWriteFile(filename, pLevel, size); // original: one part after the other with fwrite
	free(pLevel);
	return bOK;
}

// Not in the original: the level as it is in a file. It must be freed with free.

BYTE* LevelMake(const DescFile* pDesc, const Grid<Cellule>* pDecor, const Grid<Cellule>* pBigDecor, const MoveObject* pObject, int nbMore, int tune, int* pSize)
{
	MoreObjects	more = { MORE_MAGIC, nbMore };
	int			nb = pDecor->GetNb(), cells = nb * sizeof(FileCell);
	int			paint = PaintSize(pDecor->cell, pBigDecor->cell, nb);
	int			sizeNpc;
	BYTE*		pLevel;
	BYTE*		p;
	BYTE*		pNpc = NpcMakePart(pObject, OLDOBJECT + max(nbMore, 0), &sizeNpc);

	*pSize = sizeof(DescFile) + 2 * cells + OLDOBJECT * sizeof(MoveObject) + paint;
	if (nbMore >= 0) *pSize += sizeof(more) + nbMore * sizeof(MoveObject);
	pLevel = p = (BYTE*)malloc(*pSize + sizeNpc + TuneGetSize(tune));
	if (p == NULL)
	{
		free(pNpc);
		return NULL;
	}
	memcpy(p, pDesc, sizeof(DescFile));
	LevelSetDim((DescFile*)p, POINT(pDecor->dimX, pDecor->dimY));
	p += sizeof(DescFile);
	CellWrite((FileCell*)p, pDecor->cell, nb);
	CellWrite((FileCell*)(p + cells), pBigDecor->cell, nb);
	p += 2 * cells;
	memcpy(p, pObject, OLDOBJECT * sizeof(MoveObject));
	p += OLDOBJECT * sizeof(MoveObject);
	if (nbMore >= 0)
	{
		memcpy(p, &more, sizeof(more));
		memcpy(p + sizeof(more), &pObject[OLDOBJECT], nbMore * sizeof(MoveObject));
	}
	if (paint > 0) PaintWrite(pLevel + *pSize - paint, pDecor->cell, pBigDecor->cell, nb);
	if (pNpc != NULL) memcpy(pLevel + *pSize, pNpc, sizeNpc);
	*pSize += sizeNpc;
	free(pNpc);
	TuneWrite(pLevel + *pSize, tune);
	*pSize += TuneGetSize(tune);
	return pLevel;
}

BYTE* CDecor::MakeLevel(int* pSize)
{
	static MoveObject	moveObject[MAXMOVEOBJECT];	// see BattleWriteTeams
	DescFile	desc;
	int			nbMore, i;
	BYTE*		pLevel;

	FillDesc(&desc);
	memcpy(moveObject, m_moveObject, sizeof(moveObject));
	nbMore = ObjectsPack(moveObject);
	BattleWriteTeams(&desc, moveObject);

	// The blocks that nobody touches are always in the file, also if they are hidden now (see GhostHide).
	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (m_ghost.cell[i] != -1 && m_decor.cell[i].icon == -1) m_decor.cell[i].icon = m_ghost.cell[i];
	}
	pLevel = LevelMake(&desc, &m_decor, &m_bigDecor, moveObject, nbMore, m_tune, pSize);
	for (i = 0; i < m_decor.GetNb(); i++)
	{
		if (m_ghost.cell[i] != -1 && m_decor.cell[i].icon == m_ghost.cell[i]) m_decor.cell[i].icon = -1;
	}
	return pLevel;
}

// Not in the original: a level comes from a file, or from the host of a game for several players.

static int ReadPart(void* pDest, int size, int nb, FILE* file, const BYTE** ppLevel, int* pRest)
{
	if (file != NULL) return fread(pDest, size, nb, file);

	nb = min(nb, *pRest / size);
	memcpy(pDest, *ppLevel, nb * size);
	*ppLevel += nb * size;
	*pRest -= nb * size;
	return nb;
}

static BOOL ReadCells(Cellule* pCell, int nb, const BYTE** ppLevel, int* pRest)
{
	int		size = nb * sizeof(FileCell);

	if (*pRest < size) return FALSE;
	CellRead(pCell, (const FileCell*)*ppLevel, nb);
	*ppLevel += size;
	*pRest -= size;
	return TRUE;
}

static const BYTE* g_pReadLevel = NULL;
static int g_readSize;

BOOL CDecor::ReadLevel(const void* pLevel, int size)
{
	BOOL bOK;

	g_pReadLevel = (const BYTE*)pLevel;
	g_readSize = size;
	bOK = Read(0, 0, TRUE);
	g_pReadLevel = NULL;
	return bOK;
}

BOOL CDecor::Read(int gamer, int mission, BOOL bUser)
{
	char filename[FILENAME_MAX];
	FILE* file;
	DescFile* pBuffer;
	short majRev, minRev;
	int nb;
	int i = 4;
	BOOL bGame, bFirstGame;
	char world[MAX_PATH];
	const BYTE* pLevel = NULL;	// not in the original, see ReadPart
	int rest = 0;
	BYTE* pFile = NULL;
	LevelTeams* pTeams;
	BOOL bHost;
	MoreObjects more;
	const BYTE* pAll;
	int all, paint, tail;

	char debug[100];
	sprintf(debug, "CDecor::Read(%d, %d, %d) start\n", gamer, mission, bUser);
	OutputDebug(debug);

	pBuffer = 0;
	InitDecor();
	GetMissionReadPath(filename, gamer, mission, bUser);

	// not in the original: is it a level as it comes with one of the games?
	GetWorldPath(world, mission);
	bGame = !bUser && strcmp(filename, world) == 0;
	if (!bUser && CoopIsPlaying()) pLevel = (const BYTE*)CoopGetLevel(&rest, &bGame);
	if (g_pReadLevel != NULL)
	{
		pLevel = g_pReadLevel;
		rest = g_readSize;
	}
	bFirstGame = bGame && GetWorldGame(mission) == GAME_FIRST;
	bHost = (pLevel != NULL);
	
	file = NULL;
	if (pLevel == NULL)
	{
		pLevel = pFile = LevelReadFile(filename, MAXLEVELFILE, &rest); // original: fopen, then fread for each part
		if (pFile == NULL) goto error;
	}
	
	pBuffer = (DescFile*)malloc(sizeof(DescFile));
	if (pBuffer == NULL) goto error;

	pAll = pLevel;
	all = rest;
	nb = ReadPart(pBuffer, sizeof(DescFile), 1, file, &pLevel, &rest); // original: fread, like the next ones
	if (nb < 1) goto error;
		
	majRev = pBuffer->majRev;
	minRev = pBuffer->minRev;
	m_posDecor = pBuffer->posDecor;
	m_dimDecor = pBuffer->dimDecor;
	SetCells(LevelGetDim(pBuffer)); // not in the original, like the next lines
	if (m_dimDecor.x > 0) m_dimDecor.x = g_celX;
	if (m_dimDecor.y > 0) m_dimDecor.y = g_celY;
	CellClear(m_bigDecor.cell, m_bigDecor.GetNb());
	m_levelNumber = LevelGetNumber(pBuffer);
	LevelGetMaker(pBuffer, m_maker);
	m_music = pBuffer->music;
	m_region = pBuffer->region;
	if (bFirstGame) m_region += REGION_FIRST; // not in the original, see game.h
	if (majRev >= 1 && minRev >= 3)
	{
		strcpy(m_missionTitle, pBuffer->name);
	}

	for (i = 0; i < MAXTEAM; i++)
	{
		m_blupiStartPos[i] = pBuffer->blupiPos[i];
		m_blupiStartDir[i] = pBuffer->blupiDir[i];
		m_blupiStartPos[i].x = min(max(m_blupiStartPos[i].x, 0), g_celX * DIMOBJX - 1); // not in the original: a damaged file
		m_blupiStartPos[i].y = min(max(m_blupiStartPos[i].y, 0), g_celY * DIMOBJY - 1);
	}

	// not in the original: the start places of more teams. All players must have the same ones, so the host decides.
	pTeams = GetLevelTeams(pBuffer);
	m_bBattleLevel = IsBattleFile(pBuffer) || (!bUser && IsBattleWorld(mission));
	if (pTeams != NULL && bHost && !pTeams->bUse) pTeams->starts = 0;
	if (pTeams != NULL) BattleReadTeams(pTeams);
	if (pTeams != NULL && bHost && !pTeams->bUse) pTeams = NULL;

	if (!ReadCells(m_decor.cell, g_celX * g_celY, &pLevel, &rest)) goto error;
	
#if !DREAM_IN_SB2
	// not like the original: when there are pictures for them, the Dream blocks are only converted in
	// the levels that come with the second game
	for (int x = 0; x < g_celX && (!HasFirstGame() || (bGame && !bFirstGame)); x++)
	{
		for (int y = 0; y < g_celY; y++)
		{
			if (m_decor[x][y].icon >= Object::Dream_1 &&
				m_decor[x][y].icon <= Object::Dream_20)
			{
				m_decor[x][y].icon = Object::KidsSquare_1; // original: 0x41b2f1 (215)
			}
		}
	}
#endif

	if (majRev != 1 || minRev != 0)
	{
		if (!ReadCells(m_bigDecor.cell, g_celX * g_celY, &pLevel, &rest)) goto error;
	}

	if (majRev == 1 && minRev <= 1)
	{
		memset(m_moveObject, 0, sizeof(MoveObject) * MAXMOVEOBJECT);
		nb = ReadPart(m_moveObject, sizeof(MoveObject), OLDOBJECT / 2, file, &pLevel, &rest);
		if (nb < OLDOBJECT / 2) goto error;
	}
	else
	{
		nb = ReadPart(m_moveObject, sizeof(MoveObject), OLDOBJECT, file, &pLevel, &rest);
		if (nb < OLDOBJECT) goto error;

		// not in the original. If a part of it is missing, it is as if it weren't there, like in LevelGetSize
		nb = ReadPart(&more, sizeof(more), 1, file, &pLevel, &rest);
		if (nb == 1 && more.magic == MORE_MAGIC && more.nb >= 0 && more.nb <= MAXMOVEOBJECT - OLDOBJECT)
		{
			SetPlaces(ObjectsPlaces(more.nb));
			nb = ReadPart(&m_moveObject[OLDOBJECT], sizeof(MoveObject), more.nb, file, &pLevel, &rest);
			if (nb < more.nb) SetPlaces(OLDOBJECT);
		}
		paint = LevelGetPaint(pAll, all);
		if (paint != 0) PaintRead(pAll + paint, all - paint, m_decor.cell, m_bigDecor.cell, g_celX * g_celY);
		if (paint != 0) TeleAdapt();
		tail = LevelGetTail(pAll, all);
		if (tail != 0) m_tune = TakeTail(pAll + LevelGetSize(pAll, all) - tail, tail);
	}

	if (pTeams != NULL) BattleReadBombs(pTeams);
	else if (bHost) BattleSameBombs();

	// not in the original: the same for a lift that is a Dream block
	for (i = 0; i < g_nbPlace && !HasFirstGame(); i++)
	{
		if (m_moveObject[i].type != 0 && m_moveObject[i].channel == CHOBJECT &&
			m_moveObject[i].icon >= Object::Dream_1 && m_moveObject[i].icon <= Object::Dream_20)
		{
			m_moveObject[i].icon = Object::KidsSquare_1;
		}
	}

	free(pBuffer);
	free(pFile);
	OutputDebug("CDecor::Read awesome\n");
	return TRUE;
error:
	OutputDebug("CDecor::Read error\n");
	if (pBuffer != NULL) free(pBuffer);
	free(pFile);
	InitDecor();
	return FALSE;
}

BOOL CDecor::DeleteMission(int user, int mission, BOOL bUser)
{
	char filename[MAX_PATH];

	GetMissionPath(filename, user, mission, bUser);
	remove(filename);
	return TRUE; 
}

// Not in the original: in a larger level, the objects behind the usual ones come behind the usual file, then the same for the
// two lists of crates. The length at its beginning tells it, so an older version doesn't take the file for one of its own.

#define MOREGAME		(sizeof(MoveObject) + 2 * sizeof(int))

// A level that is larger than usual has its blocks behind all of this: BigGame, both tables of blocks, and where shots and
// enemies have been. What is at their usual places doesn't count then. The length at the beginning is the one without it, but
// less than 0: so an older version doesn't take this file for one of its own either.

#define BIGGAME_MAGIC	0x47676942

typedef struct
{
	DWORD	magic;
	int		dimX, dimY;
}
BigGame;

// How many are there? -1: this is no saved game.

static int GetMoreGame(const DescGameFile* pBuffer)
{
	int		size = abs(pBuffer->lg) - (int)sizeof(DescGameFile);

	if (size == 0) return 0;
	size -= sizeof(MoreObjects);
	if (size <= 0 || size % MOREGAME != 0 || size / MOREGAME > MAXMOVEOBJECT - OLDOBJECT) return -1;
	return size / MOREGAME;
}

BOOL CDecor::IsBig()
{
	return m_decor.GetNb() > OLDCELX * OLDCELY;
}

static BOOL WriteCells(const Cellule* pCell, int nb, FILE* file)
{
	FileCell*	pFile = (FileCell*)malloc(nb * sizeof(FileCell));
	BOOL		bOK = (pFile != NULL);

	if (bOK) CellWrite(pFile, pCell, nb);
	if (bOK) bOK = (fwrite(pFile, nb * sizeof(FileCell), 1, file) == 1);
	free(pFile);
	return bOK;
}

static BOOL ReadCells(Cellule* pCell, int nb, FILE* file)
{
	FileCell*	pFile = (FileCell*)malloc(nb * sizeof(FileCell));
	BOOL		bOK = (pFile != NULL && fread(pFile, nb * sizeof(FileCell), 1, file) == 1);

	if (bOK) CellRead(pCell, pFile, nb);
	free(pFile);
	return bOK;
}

// Behind everything else, there is what older versions don't have: the blocks that nobody touches, and all colors. They don't
// look there.

#define PAINTGAME_MAGIC	0x47746E50

typedef struct
{
	DWORD	magic;
	int		slimeGun, slimeRide, slimeOn;	// see m_slimeGun
	int		nbGhost;		// or 0: there are none. Otherwise there is one number for each cell
	int		size;			// of the colors behind it, see PaintWrite
}
PaintGame;

BOOL CDecor::WritePaintGame(FILE* file)
{
	PaintGame	game = { PAINTGAME_MAGIC, m_slimeGun, m_slimeRide, m_slimeOn };
	BYTE*		pPaint = NULL;
	int			i;
	BOOL		bOK = TRUE;

	for (i = 0; i < m_ghost.GetNb() && m_ghost.cell[i] == -1; i++);
	if (i < m_ghost.GetNb()) game.nbGhost = m_ghost.GetNb();
	game.size = PaintSize(m_decor.cell, m_bigDecor.cell, m_decor.GetNb());
	if (game.nbGhost == 0 && game.size == 0 && !((m_slimeGun | m_slimeRide | m_slimeOn) & PAINT_ON)) return TRUE;
	if (game.size != 0)
	{
		pPaint = (BYTE*)malloc(game.size);
		if (pPaint == NULL) return FALSE;
		PaintWrite(pPaint, m_decor.cell, m_bigDecor.cell, m_decor.GetNb());
	}
	bOK = fwrite(&game, sizeof(game), 1, file) == 1;
	if (bOK && game.nbGhost != 0) bOK = fwrite(m_ghost.cell, m_ghost.GetSize(), 1, file) == 1;
	if (bOK && game.size != 0) bOK = fwrite(pPaint, game.size, 1, file) == 1;
	free(pPaint);
	return bOK;
}

void CDecor::ReadPaintGame(FILE* file)
{
	PaintGame	game;
	BYTE*		pPaint;
	int			i;

	memset(m_ghost.cell, -1, m_ghost.GetSize());
	if (fread(&game, sizeof(game), 1, file) != 1 || game.magic != PAINTGAME_MAGIC) return;
	if (game.slimeGun & PAINT_ON) m_slimeGun = game.slimeGun & (PAINT_ON | 0xFFFFFF);
	if (game.slimeRide & PAINT_ON) m_slimeRide = game.slimeRide & (PAINT_ON | 0xFFFFFF);
	if (game.slimeOn & PAINT_ON) m_slimeOn = game.slimeOn & (PAINT_ON | 0xFFFFFF);
	if (game.nbGhost == m_ghost.GetNb())
	{
		if (fread(m_ghost.cell, m_ghost.GetSize(), 1, file) != 1) memset(m_ghost.cell, -1, m_ghost.GetSize());
		for (i = 0; i < m_ghost.GetNb(); i++)
		{
			if (!BlockIsKnown(m_ghost.cell[i])) m_ghost.cell[i] = -1;
		}
	}
	if (game.size <= 0 || game.size > m_decor.GetNb() * 12 + 16) return;
	pPaint = (BYTE*)malloc(game.size);
	if (pPaint != NULL && fread(pPaint, game.size, 1, file) == 1) PaintRead(pPaint, game.size, m_decor.cell, m_bigDecor.cell, m_decor.GetNb(), TRUE);
	free(pPaint);
}

// What the Blupis of the level say, and its own music, are at the end of the file, and their size behind them.

BOOL CDecor::WriteTuneGame(FILE* file)
{
	int		sizeNpc, size;
	BYTE*	pNpc = NpcMakePart(m_moveObject, g_nbPlace, &sizeNpc);
	BYTE*	pPart;
	BOOL	bOK;

	size = sizeNpc + TuneGetSize(m_tune);
	if (size == 0) return TRUE;
	pPart = (BYTE*)malloc(size);
	if (pPart != NULL && pNpc != NULL) memcpy(pPart, pNpc, sizeNpc);
	free(pNpc);
	if (pPart == NULL) return FALSE;
	TuneWrite(pPart + sizeNpc, m_tune);
	bOK = fwrite(pPart, size, 1, file) == 1 && fwrite(&size, sizeof(size), 1, file) == 1;
	free(pPart);
	return bOK;
}

void CDecor::ReadTuneGame(FILE* file)
{
	int		size, begin = ftell(file);
	BYTE*	pPart;

	m_tune = 0;
	if (fseek(file, -(int)sizeof(size), SEEK_END) != 0 || fread(&size, sizeof(size), 1, file) != 1) return;
	if (size <= 0 || size > ftell(file) - (int)sizeof(size) - (int)sizeof(DescGameFile)) return;
	if (fseek(file, -size - (int)sizeof(size), SEEK_END) != 0) return;
	pPart = (BYTE*)malloc(size);
	if (pPart != NULL && fread(pPart, size, 1, file) == 1 && LevelCheckTail(pPart, size) == size) m_tune = TakeTail(pPart, size);
	free(pPart);
	fseek(file, begin, SEEK_SET);
}

BOOL CDecor::WriteBigGame(FILE* file)
{
	BigGame	big = { BIGGAME_MAGIC, g_celX, g_celY };

	if (!IsBig()) return TRUE;
	return fwrite(&big, sizeof(big), 1, file) == 1 && WriteCells(m_decor.cell, m_decor.GetNb(), file) && WriteCells(m_bigDecor.cell, m_bigDecor.GetNb(), file) &&
		fwrite(m_balleTraj, TRAJBYTEX * g_celY, 1, file) == 1 && fwrite(m_moveTraj, TRAJBYTEX * g_celY, 1, file) == 1;
}

// Nothing has changed yet if it returns FALSE because the file is no good one.

BOOL CDecor::ReadBigGame(FILE* file)
{
	BigGame	big;

	if (fread(&big, sizeof(big), 1, file) != 1 || big.magic != BIGGAME_MAGIC) return FALSE;
	if (!LevelIsDim(POINT(big.dimX, big.dimY))) return FALSE;
	SetCells(POINT(big.dimX, big.dimY));
	return ReadCells(m_decor.cell, m_decor.GetNb(), file) && ReadCells(m_bigDecor.cell, m_bigDecor.GetNb(), file) &&
		fread(m_balleTraj, TRAJBYTEX * g_celY, 1, file) == 1 && fread(m_moveTraj, TRAJBYTEX * g_celY, 1, file) == 1;
}

BOOL CDecor::CurrentWrite(int gamer, int mission, BOOL bUser)
{
	char filename[MAX_PATH];
	FILE* file = NULL;
	DescGameFile* pBuffer = NULL;
	int nb, i, x, y;
	int majRev, minRev;
	MoreObjects more = { MORE_MAGIC, g_nbPlace - OLDOBJECT }; // not in the original

	sprintf(filename, "data\\s%.3d-%.3d.blp", gamer, mission);
	AddUserPath(filename);

	file = fopen(filename, "wb");
	if (file == NULL) goto error;

	pBuffer = (DescGameFile*)malloc(sizeof(DescGameFile));
	if (pBuffer == NULL) goto error;

	memset(pBuffer, 0, sizeof(DescGameFile));
	pBuffer->lg = sizeof(DescGameFile) + ((more.nb > 0) ? sizeof(more) + more.nb * MOREGAME : 0); // original: sizeof(DescGameFile)
	if (IsBig()) pBuffer->lg = -pBuffer->lg;
	pBuffer->majRev = 1;
	pBuffer->minRev = 4;
	pBuffer->reseve1[0] = (GetGame() == GAME_FIRST) ? GAME_FIRST : 0; // original: always 0, like the next ones
	pBuffer->reseve1[1] = (m_slimeGun & PAINT_ON) ? 0 : m_slimeGun; // the others: see WritePaintGame
	pBuffer->reseve1[2] = (m_slimeRide & PAINT_ON) ? 0 : m_slimeRide;
	pBuffer->reseve1[3] = (m_slimeOn & PAINT_ON) ? 0 : m_slimeOn;
	HubGameWrite(&pBuffer->reseve1[HUBKEEPAT]);
	CellWrite((FileCell*)pBuffer->decor, m_decor.cell, OLDCELX * OLDCELY); // original: memcpy, like the next one
	CellWrite((FileCell*)pBuffer->bigDecor, m_bigDecor.cell, OLDCELX * OLDCELY);
	memcpy(pBuffer->balleTraj, m_balleTraj, sizeof(pBuffer->balleTraj));
	memcpy(pBuffer->moveTraj, m_moveTraj, sizeof(pBuffer->moveTraj));
	memcpy(pBuffer->moveObject, m_moveObject, sizeof(pBuffer->moveObject));
	pBuffer->posDecor = m_posDecor;
	pBuffer->dimDecor = m_dimDecor;
	pBuffer->phase = m_phase;
	pBuffer->term = m_term;
	pBuffer->music = m_music;
	pBuffer->region = m_region;
	pBuffer->time = m_time;
	memcpy(pBuffer->missionTitle, m_missionTitle, sizeof(pBuffer->missionTitle));
	pBuffer->nbRankCaisse = m_nbRankCaisse;
	memcpy(pBuffer->rankCaisse, m_rankCaisse, sizeof(pBuffer->rankCaisse));
	pBuffer->nbLinkCaisse = m_nbLinkCaisse;
	memcpy(pBuffer->linkCaisse, m_linkCaisse, sizeof(pBuffer->linkCaisse));
	pBuffer->blupiPos = m_blupiPos;
	pBuffer->blupiValidPos = m_blupiValidPos;
	pBuffer->blupiAction = m_blupiAction;
	pBuffer->blupiDir = m_blupiDir;
	pBuffer->blupiPhase = m_blupiPhase;
	pBuffer->blupiVitesse = m_blupiVitesse;
	pBuffer->blupiIcon = m_blupiIcon;
	pBuffer->blupiSec = m_blupiSec;
	pBuffer->blupiChannel = m_blupiChannel;
	pBuffer->blupiVector = m_blupiVector;
	pBuffer->blupiTransport = m_blupiTransport;
	pBuffer->blupiFocus = m_blupiFocus;
	pBuffer->blupiAir = m_blupiAir;
	pBuffer->blupiHelico = m_blupiHelico;
	pBuffer->blupiOver = m_blupiOver;
	pBuffer->blupiJeep = m_blupiJeep;
	pBuffer->blupiTank = m_blupiTank;
	pBuffer->blupiSkate = m_blupiSkate;
	pBuffer->blupiNage = m_blupiNage;
	pBuffer->blupiSurf = m_blupiSurf;
	if (FlyIsOn()) // not in the original: this is not saved. When the game goes on, he falls, or swims
	{
		pBuffer->blupiPos = FlyGetPlace();
		pBuffer->blupiNage = FALSE;
		pBuffer->blupiAir = TRUE;
		pBuffer->blupiVitesse = POINT(0, 0);
		if (m_blupiFocus) pBuffer->blupiAction = ACTION_AIR;
		if (m_blupiFocus) pBuffer->blupiPhase = 0;
	}
	pBuffer->blupiVent = m_blupiVent;
	pBuffer->blupiSuspend = m_blupiSuspend;
	pBuffer->blupiJumpAie = m_blupiJumpAie;
	pBuffer->blupiShield = m_blupiShield;
	pBuffer->blupiPower = m_blupiPower;
	pBuffer->blupiCloud = m_blupiCloud;
	pBuffer->blupiHide = m_blupiHide;
	pBuffer->blupiInvert = m_blupiInvert;
	pBuffer->blupiBalloon = m_blupiBalloon;
	pBuffer->blupiEcrase = m_blupiEcrase;
	pBuffer->blupiPosHelico = m_blupiPosHelico;
	pBuffer->blupiPosMagic = m_blupiPosMagic;
	pBuffer->blupiRestart = m_blupiRestart;
	pBuffer->blupiFront = m_blupiFront;
	pBuffer->blupiBullet = m_blupiBullet;
	pBuffer->blupiCle = m_blupiCle;
	pBuffer->blupiPerso = m_blupiPerso;
	pBuffer->blupiDynamite = m_blupiDynamite;
	pBuffer->blupiNoBarre = m_blupiNoBarre;
	pBuffer->blupiTimeShield = m_blupiTimeShield;
	pBuffer->blupiTimeFire = m_blupiTimeFire;
	pBuffer->blupiTimeNoAsc = m_blupiTimeNoAsc;
	pBuffer->blupiTimeOuf = m_blupiTimeOuf;
	pBuffer->blupiActionOuf = m_blupiActionOuf;
	pBuffer->blupiFifoNb = m_blupiFifoNb;
	memcpy(pBuffer->blupiFifoPos, m_blupiFifoPos, sizeof(pBuffer->blupiFifoPos));
	memcpy(pBuffer->blupiStartPos, m_blupiStartPos, sizeof(pBuffer->blupiStartPos));
	pBuffer->blupiStartDir[0] = m_blupiStartDir[0];
	pBuffer->blupiStartDir[1] = m_blupiStartDir[1];
	pBuffer->blupiStartDir[2] = m_blupiStartDir[2];
	pBuffer->blupiStartDir[3] = m_blupiStartDir[3];
	pBuffer->jaugeHide[0] = m_jauges[0].GetHide();
	pBuffer->jaugeHide[1] = m_jauges[1].GetHide();
	pBuffer->jaugeType[0] = m_jauges[0].GetType();
	pBuffer->jaugeType[1] = m_jauges[1].GetType();
	pBuffer->jaugeLevel[0] = m_jauges[0].GetLevel();
	pBuffer->jaugeLevel[1] = m_jauges[1].GetLevel();
	pBuffer->blupiLevel = m_blupiLevel;
	pBuffer->energyUnused = m_blupiEnergyUnused;
	pBuffer->playHelicoHigh = m_bHelicoMarch;
	pBuffer->playHelicoLow = m_bHelicoStop;
	pBuffer->playJeepHigh = m_bJeepMarch;
	pBuffer->playJeepLow = m_bJeepStop;
	pBuffer->bFoundCle = m_bFoundCle;
	pBuffer->bPrivate = m_bPrivate;
	pBuffer->bCheatDoors = m_bCheatDoors;
	pBuffer->bSuperBlupi = m_bSuperBlupi;
	pBuffer->bDrawSecret = m_bDrawSecret;
	pBuffer->bJoystick = m_bJoystick;
	pBuffer->mission = m_mission;
	memcpy(pBuffer->doors, m_doors, sizeof(pBuffer->doors));
	pBuffer->nbVies = m_nbVies;
	pBuffer->nbTresor = m_nbTresor;
	pBuffer->totalTresor = m_totalTresor;
	pBuffer->goalPhase = m_goalPhase;
	pBuffer->scrollFollow = m_scrollFollow;
	pBuffer->scrollPoint = m_scrollPoint;
	pBuffer->scrollAdd = m_scrollAdd;
	pBuffer->voyageIcon = m_voyageIcon;
	pBuffer->voyageChannel = m_voyageChannel;
	pBuffer->voyagePhase = m_voyagePhase;
	pBuffer->voyageTotal = m_voyageTotal;
	pBuffer->voyageStart = m_voyageStart;
	pBuffer->voyageEnd = m_voyageEnd;
	pBuffer->decorAction = m_decorAction;
	pBuffer->decorPhase = m_decorPhase;

	if (fwrite(pBuffer, sizeof(DescGameFile), 1, file) >= 1 &&
		(more.nb == 0 || (fwrite(&more, sizeof(more), 1, file) == 1 && // not in the original
			fwrite(&m_moveObject[OLDOBJECT], sizeof(MoveObject), more.nb, file) == more.nb &&
			fwrite(&m_rankCaisse[OLDOBJECT], sizeof(int), more.nb, file) == more.nb &&
			fwrite(&m_linkCaisse[OLDOBJECT], sizeof(int), more.nb, file) == more.nb)) && WriteBigGame(file) && WritePaintGame(file) && WriteTuneGame(file))
	{
		free(pBuffer);
		fclose(file);
		return TRUE;
	}

error:
	if (pBuffer != NULL) free(pBuffer);
	if (file != NULL) fclose(file);
	return FALSE;

}

// Not in the original: in which of the two games a game has been saved.

int CDecor::GetSavedGame(int gamer, int mission)
{
	char filename[MAX_PATH];
	FILE* file;
	DescGameFile* pBuffer;
	int game = GAME_SECOND;

	sprintf(filename, "data\\s%.3d-%.3d.blp", gamer, mission);
	AddUserPath(filename);

	file = fopen(filename, "rb");
	if (file == NULL) return game;

	pBuffer = (DescGameFile*)malloc(sizeof(DescGameFile));
	if (pBuffer != NULL)
	{
		if (fread(pBuffer, sizeof(DescGameFile), 1, file) == 1 && pBuffer->reseve1[0] == GAME_FIRST)
		{
			game = GAME_FIRST;
		}
		free(pBuffer);
	}
	fclose(file);
	return game;
}

BOOL CDecor::CurrentRead(int gamer, int mission, int *pMission, BOOL *pbPrivate)
{
	char filename[MAX_PATH];
	FILE* file = NULL;
	DescGameFile* pBuffer = NULL;
	int majRev, minRev;
	int nb, i, x, y;
	static BYTE more[sizeof(MoreObjects) + (MAXMOVEOBJECT - OLDOBJECT) * MOREGAME]; // not in the original
	int nbMore;

	sprintf(filename, "data\\s%.3d-%.3d.blp", gamer, mission);
	AddUserPath(filename);

	file = fopen(filename, "rb");
	if (file == NULL) goto error;

	pBuffer = (DescGameFile*)malloc(sizeof(DescGameFile));
	if (pBuffer == NULL) goto error;

	nb = fread(pBuffer, sizeof(DescGameFile), 1, file);
	if (nb < 1) goto error; // original: also if lg is not sizeof(DescGameFile)
	nbMore = GetMoreGame(pBuffer);
	if (nbMore == -1) goto error;
	if (nbMore != 0 && (fread(more, sizeof(MoreObjects) + nbMore * MOREGAME, 1, file) != 1 || ((MoreObjects*)more)->nb != nbMore)) goto error;

	majRev = pBuffer->majRev;
	minRev = pBuffer->minRev;
	if (pBuffer->lg < 0) // not in the original
	{
		if (!ReadBigGame(file)) goto error;
	}
	else
	{
		SetCells(POINT(OLDCELX, OLDCELY));
		CellRead(m_decor.cell, (FileCell*)pBuffer->decor, OLDCELX * OLDCELY);
		CellRead(m_bigDecor.cell, (FileCell*)pBuffer->bigDecor, OLDCELX * OLDCELY);
	}

	if (pBuffer->lg < 0); // it has been read just now
	else if (minRev < 3)
	{
		FlushBalleTraj();
	}
	else
	{
		memcpy(m_balleTraj, pBuffer->balleTraj, sizeof(pBuffer->balleTraj));
	}

	if (pBuffer->lg < 0);
	else if (minRev < 4)
	{
		FlushMoveTraj();
	}
	else
	{
		memcpy(m_moveTraj, pBuffer->moveTraj, sizeof(pBuffer->moveTraj));
	}

	SetPlaces(OLDOBJECT + nbMore);
	memcpy(m_moveObject, pBuffer->moveObject, sizeof(pBuffer->moveObject));
	memcpy(&m_moveObject[OLDOBJECT], more + sizeof(MoreObjects), nbMore * sizeof(MoveObject));
	m_posDecor = pBuffer->posDecor;
	m_dimDecor = pBuffer->dimDecor;
	m_phase = pBuffer->phase;
	m_term = pBuffer->term;
	m_music = pBuffer->music;
	m_region = pBuffer->region;
	m_time = pBuffer->time;
	PictureReset();
	memcpy(m_missionTitle, pBuffer->missionTitle, sizeof(m_missionTitle));
	m_nbRankCaisse = pBuffer->nbRankCaisse;
	memcpy(m_rankCaisse, pBuffer->rankCaisse, sizeof(pBuffer->rankCaisse));
	memcpy(&m_rankCaisse[OLDOBJECT], more + sizeof(MoreObjects) + nbMore * sizeof(MoveObject), nbMore * sizeof(int));
	m_nbLinkCaisse = pBuffer->nbLinkCaisse;
	memcpy(m_linkCaisse, pBuffer->linkCaisse, sizeof(pBuffer->linkCaisse));
	memcpy(&m_linkCaisse[OLDOBJECT], more + sizeof(MoreObjects) + nbMore * (sizeof(MoveObject) + sizeof(int)), nbMore * sizeof(int));
	CheatInit(); // not in the original
	m_blupiPos = pBuffer->blupiPos;
	m_blupiValidPos = pBuffer->blupiValidPos;
	m_blupiAction = pBuffer->blupiAction;
	m_blupiDir = pBuffer->blupiDir;
	m_blupiPhase = pBuffer->blupiPhase;
	m_blupiVitesse = pBuffer->blupiVitesse;
	m_blupiIcon = pBuffer->blupiIcon;
	m_blupiSec = pBuffer->blupiSec;
	m_blupiChannel = pBuffer->blupiChannel;
	m_blupiVector = pBuffer->blupiVector;
	m_blupiTransport = pBuffer->blupiTransport;
	m_blupiFocus = pBuffer->blupiFocus;
	m_blupiAir = pBuffer->blupiAir;
	m_blupiHelico = pBuffer->blupiHelico;
	m_blupiOver = pBuffer->blupiOver;
	m_blupiJeep = pBuffer->blupiJeep;
	m_blupiTank = pBuffer->blupiTank;
	m_blupiSkate = pBuffer->blupiSkate;
	m_blupiNage = pBuffer->blupiNage;
	m_blupiSurf = pBuffer->blupiSurf;
	m_blupiVent = pBuffer->blupiVent;
	m_blupiSuspend = pBuffer->blupiSuspend;
	m_blupiJumpAie = pBuffer->blupiJumpAie;
	m_blupiShield = pBuffer->blupiShield;
	m_blupiPower = pBuffer->blupiPower;
	m_blupiCloud = pBuffer->blupiCloud;
	m_blupiHide = pBuffer->blupiHide;
	m_blupiInvert = pBuffer->blupiInvert;
	m_blupiBalloon = pBuffer->blupiBalloon;
	m_blupiEcrase = pBuffer->blupiEcrase;
	m_blupiPosHelico = pBuffer->blupiPosHelico;
	m_blupiPosMagic = pBuffer->blupiPosMagic;
	m_blupiRestart = pBuffer->blupiRestart;
	m_blupiFront = pBuffer->blupiFront;
	m_blupiBullet = pBuffer->blupiBullet;
	CustomInit(); // not in the original, like the next ones
	m_slimeGun = min(max(pBuffer->reseve1[1], 0), NBSLIME - 1);
	m_slimeRide = min(max(pBuffer->reseve1[2], 0), NBSLIME - 1);
	m_slimeOn = min(max(pBuffer->reseve1[3], 0), NBSLIME - 1);
	m_blupiCle = pBuffer->blupiCle;
	m_blupiPerso = pBuffer->blupiPerso;
	m_blupiDynamite = pBuffer->blupiDynamite;
	m_blupiNoBarre = pBuffer->blupiNoBarre;
	m_blupiTimeShield = pBuffer->blupiTimeShield;
	m_blupiTimeFire = pBuffer->blupiTimeFire;
	m_blupiTimeNoAsc = pBuffer->blupiTimeNoAsc;
	m_blupiTimeOuf = pBuffer->blupiTimeOuf;
	m_blupiActionOuf = pBuffer->blupiActionOuf;
	m_blupiFifoNb = pBuffer->blupiFifoNb;
	memcpy(m_blupiFifoPos, pBuffer->blupiFifoPos, sizeof(m_blupiFifoPos));
	memcpy(m_blupiStartPos, pBuffer->blupiStartPos, sizeof(pBuffer->blupiStartPos));
	memcpy(m_blupiStartDir, pBuffer->blupiStartDir, sizeof(pBuffer->blupiStartDir));
	for (int i = 0; i < 2; i++) {
		m_jauges[i].SetHide(pBuffer->jaugeHide[i]);
		m_jauges[i].SetType(pBuffer->jaugeType[i]);
		m_jauges[i].SetLevel(pBuffer->jaugeLevel[i]);
	}
	m_blupiLevel = pBuffer->blupiLevel;
	m_blupiEnergyUnused = pBuffer->energyUnused;
	m_bHelicoMarch = pBuffer->playHelicoHigh;
	m_bHelicoStop = pBuffer->playHelicoLow;
	m_bJeepMarch = pBuffer->playJeepHigh;
	m_bJeepStop = pBuffer->playJeepLow;
	m_bFoundCle = pBuffer->bFoundCle;
	m_bPrivate = pBuffer->bPrivate;
	m_bCheatDoors = pBuffer->bCheatDoors;
	m_bSuperBlupi = pBuffer->bSuperBlupi;
	m_bDrawSecret = pBuffer->bDrawSecret;
	m_bJoystick = pBuffer->bJoystick;
	m_mission = pBuffer->mission;
	memcpy(m_doors, pBuffer->doors, sizeof(m_doors));
	m_nbVies = pBuffer->nbVies;
	m_nbTresor = pBuffer->nbTresor;
	m_totalTresor = pBuffer->totalTresor;
	m_goalPhase = pBuffer->goalPhase;
	m_scrollFollow = pBuffer->scrollFollow;
	m_scrollPoint = pBuffer->scrollPoint;
	m_scrollAdd = pBuffer->scrollAdd;
	m_voyageIcon = pBuffer->voyageIcon;
	m_voyageChannel = pBuffer->voyageChannel;
	m_voyagePhase = pBuffer->voyagePhase;
	m_voyageTotal = pBuffer->voyageTotal;
	m_voyageStart = pBuffer->voyageStart;
	m_voyageEnd = pBuffer->voyageEnd;
	m_decorAction = pBuffer->decorAction;
	m_decorPhase = pBuffer->decorPhase;
	*pbPrivate = m_bPrivate;
	*pMission = m_mission;
	ReadPaintGame(file); // not in the original, like the next one
	ReadTuneGame(file);
	HubGameRead(&pBuffer->reseve1[HUBKEEPAT], gamer);
	if (HubGameIsHub()) HubPrepare(); // something can have been done since then
	HubResume(HubGameIsOn());

	free(pBuffer);
	fclose(file);
	return TRUE;

error:
	if (pBuffer != NULL) free(pBuffer);
	if (file != NULL) fclose(file);
	return FALSE;
}

BOOL CDecor::FileExist(int gamer, int rank, char* name)
{
	char filename[MAX_PATH];
	char temp[100];
	FILE* file = NULL;
	DescGameFile* pBuffer = NULL;
	int majRev, minRev;
	int nb, i, x, y;
	int open = 0;

	sprintf(filename, "data\\s%.3d-%.3d.blp", gamer, rank);
	AddUserPath(filename);
	file = fopen(filename, "rb");
	if (file == NULL) goto error;

	pBuffer = (DescGameFile*)malloc(sizeof(DescGameFile));
	if (pBuffer == NULL) goto error;

	nb = fread(pBuffer, sizeof(DescGameFile), 1, file);
	if (nb < 1 || GetMoreGame(pBuffer) == -1) goto error; // original: lg must be sizeof(DescGameFile)

	for (int i = 0; i < sizeof(pBuffer->doors); i++)
	{
		if (pBuffer->doors[i] == 0) open++;
	}

	if (pBuffer->bPrivate)
	{
		LoadString(0x111, temp, 100);
		sprintf(name, temp, pBuffer->mission, pBuffer->nbTresor, pBuffer->totalTresor);
	}
	else
	{
		int mission = pBuffer->mission;
		if (mission == 99)
		{
			LoadString(0x11c, temp, 100);
			sprintf(name, temp, open, pBuffer->nbVies, pBuffer->nbTresor, pBuffer->totalTresor); // original: 0x41c2cb
		}
		else if (mission >= 99)
		{
			LoadString(0x11d, temp, 100);
			sprintf(name, temp, pBuffer->mission, open, pBuffer->nbVies, pBuffer->nbTresor, pBuffer->totalTresor);
		}
		else
		{
			LoadString(mission / 10 + 274, temp, 100);
			sprintf(name, temp, pBuffer->mission % 10, open, pBuffer->nbVies, pBuffer->nbTresor, pBuffer->totalTresor);
		}
	}

	// not in the original
	if (HasFirstGame() && !pBuffer->bPrivate)
	{
		char text[256];
		strcpy(text, name);
		LoadString(TX_SAVEDGAME, temp, 100);
		sprintf(name, temp, (pBuffer->reseve1[0] == GAME_FIRST) ? GAME_FIRST : GAME_SECOND);
		strcat(name, text);
	}

	free(pBuffer);
	fclose(file);
	return TRUE;

error:
	if (pBuffer != NULL) free(pBuffer);
	if (file != NULL) fclose(file);
	return FALSE;
}
