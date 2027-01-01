// HubCopy.cpp
//

#include <windows.h>
#include <deque>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "coop.h"
#include "deccustom.h"
#include "decor.h"
#include "def.h"
#include "folders.h"
#include "hub.h"
#include "hubcopy.h"
#include "hubgame.h"
#include "levels.h"
#include "link.h"
#include "misc.h"
#include "settings.h"
#include "unzip.h"

BOOL WriteWhole(const char* pFilename, const void* pData, int size, BOOL bNew);	// evcopy.cpp
int GetSaveNumber(int gamer);

// Not in the original: the others get a copy of the hub that they play, see hubcopy.h.
//
// The host tells which levels there are, with a mark for each one, and which ones are done. Each of the others asks for those
// that he doesn't have yet, and for those that have changed. They come in small parts between the messages of the game, also in the
// lobby. If he goes away before the last one is there, he keeps what he has, and the rest comes the next time.
//
// The levels have other numbers in his saved game, so the doors change with them. The file data\copied001.blp belongs to the
// saved game 1 and has a line for each level that has come: whose it is (a number for the program of the host, his saved game and the
// level), its number here, the mark that it had there, and one for how it was written here. If that isn't right any more, the
// player has changed it: then it stays as it is.
//
// What is done in one of both is done in the copy. Nothing in it closes again.

#pragma pack(push, 1)

enum { COPY_LIST, COPY_DONE, COPY_WANT, COPY_PART };

struct MsgCopy					// COPY_DONE and COPY_WANT: a bit for each level comes behind it
{
	BYTE	type;				// COOPMSG_COPY
	BYTE	kind;
	DWORD	serial;				// of the list
};

struct MsgCopyList				// the levels come behind it, the main hub is the first one
{
	MsgCopy	head;
	DWORD	host;				// two of them can have the same name
	BYTE	save;				// GetSaveNumber
	BYTE	owner;				// the same for the one with the levels
	WORD	nb;
};

struct HubCopyEntry
{
	WORD		number;			// at the host
	BYTE		flags;			// ENTRY_...
	ULONGLONG	mark;			// 0: it can't be read
};

struct MsgCopyPart				// what is in the file of the level, from offset on. It can be packed
{
	MsgCopy	head;
	WORD	index;
	DWORD	offset;
	DWORD	size;				// of the whole file. 0: it can't be read
	DWORD	packed;				// so much comes behind it
};

#pragma pack(pop)

#define ENTRY_DONE		1
#define ENTRY_HUB		2

#define PARTSIZE		16384
#define PARTSTEP		4			// so many for each picture
#define RATEPLAY		150			// bytes for each millisecond, for all players together. The game needs the line too
#define RATELOBBY		600
#define WAITPLAY		8000		// so many bytes can be on their way to a player
#define WAITLOBBY		60000
#define TIMESTEP		3			// milliseconds for each picture
#define TIMEDONE		250			// looks so often what else is done
#define TIMEWRITE		2000
#define COPYMOST		300000000	// bytes: nobody has so much, but a host could send anything

/////////////////////////////////////////////////////////////////////////////
// Levels

static BOOL IsGood(const BYTE* pLevel, int size)
{
	return pLevel != NULL && size >= (int)sizeof(DescFile) && LevelGetSize(pLevel, size) <= size;
}

static ULONGLONG Mix(ULONGLONG mark, DWORD value)
{
	int		i;

	for ( i=0 ; i<32 ; i+=8 )  mark = (mark ^ (BYTE)(value >> i)) * 1099511628211ULL;
	return mark;
}

// pPlace: what stands for the level behind a door, for NBCUSTOM+1 numbers. Its own number would not be the same everywhere.

static ULONGLONG MakeMark(const BYTE* pLevel, int size, const int* pPlace)
{
	const DescFile*	pDesc = (const DescFile*)pLevel;
	MoveObject*		pObject;
	HubDoor		door;
	ULONGLONG	mark = LevelGetMark(pLevel, size);
	int			i, nb;

	for ( i=0 ; i<(int)sizeof(pDesc->name) && pDesc->name[i] != 0 ; i++ )  mark = Mix(mark, (BYTE)pDesc->name[i]);
	for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
	{
		pObject = LevelGetObject((void*)pLevel, i);
		if ( pObject->type != TYPE_HUBDOOR )  continue;
		HubGetDoor(pObject, &door);
		mark = Mix(mark, door.bBack ? -1 : pPlace[door.level]);
	}
	return (mark != 0) ? mark : 1;
}

static BOOL GetBit(const std::vector<BYTE>* pBit, int i)
{
	return (*pBit)[i/8] >> (i%8) & 1;
}

static void SetBit(std::vector<BYTE>* pBit, int i, BOOL bSet)
{
	if ( bSet )  (*pBit)[i/8] |= 1 << (i%8);
	else         (*pBit)[i/8] &= ~(1 << (i%8));
}

static void SendList(int player, int kind, DWORD serial, const std::vector<BYTE>* pBit)
{
	std::vector<BYTE>	data(sizeof(MsgCopy)+pBit->size());
	MsgCopy	head = { COOPMSG_COPY, (BYTE)kind, serial };

	memcpy(&data[0], &head, sizeof(head));
	memcpy(&data[sizeof(head)], &(*pBit)[0], pBit->size());
	CoopSendCopy(player, &data[0], (int)data.size());
}

/////////////////////////////////////////////////////////////////////////////
// Host

struct HubSendTo				// one of the others
{
	BOOL	bTold;				// has he got the list?
	std::vector<BYTE>	want;	// or empty
	int		index;				// what he gets now
	DWORD	offset;
};

struct HubSend
{
	BOOL	bOn;
	int		gamer;				// as in HubGame
	int		owner;
	int		root;
	DWORD	serial;
	int		nbReady;			// so many have their mark
	std::vector<HubCopyEntry>	entry;
	std::vector<BYTE>	turned;	// which ones have something that is newer than version 1.73?
	std::vector<int>	place;	// from the number of a level to its place in the list, or -1
	std::vector<BYTE>	done;	// what they know
	DWORD	timeDone;
	HubSendTo	to[MAXCOOP];
	int		turn;				// whose turn it is
	int		room;				// so many bytes may be sent now
	DWORD	timeRoom;
};

static HubSend	g_send;
static BOOL		g_bSendGame = FALSE;	// a hub of the host is played

static DWORD GetHostNumber()
{
	DWORD	number;

	if ( GetSetting(SET_HOSTID) <= 0 )
	{
		LinkRandom(&number, sizeof(number));
		SetSetting(SET_HOSTID, (number & 0x7FFFFFFF) | 1);
	}
	return GetSetting(SET_HOSTID);
}

static void SendBegin()
{
	static DWORD	serial = 0;
	std::vector<int>	level;
	HubCopyEntry	entry = { 0 };
	int		i;

	if ( serial == 0 )  LinkRandom(&serial, sizeof(serial));
	g_send.bOn     = FALSE;
	g_send.gamer   = g_hubGame.gamer;
	g_send.owner   = g_hubGame.owner;
	g_send.root    = g_hubGame.root;
	g_send.serial  = ++serial;
	g_send.nbReady = 0;
	g_send.entry.clear();
	g_send.place.assign(NBCUSTOM+1, -1);
	for ( i=0 ; i<MAXCOOP ; i++ )  HubSendLeft(i);
	if ( !ISCUSTOM(g_send.root) || HubGetAll(g_send.owner, g_send.root, &level) == 0 || level[0] != g_send.root )  return;
	for ( i=0 ; i<(int)level.size() ; i++ )
	{
		if ( !ISCUSTOM(level[i]) )  continue;
		entry.number = (WORD)level[i];
		g_send.place[level[i]] = (int)g_send.entry.size();
		g_send.entry.push_back(entry);
	}
	g_send.done.assign((g_send.entry.size()+7)/8, 0);
	g_send.turned.assign(g_send.entry.size(), FALSE);
	g_send.timeRoom = GetTickCount();
	g_send.bOn = TRUE;
}

void HubSendLeft(int player)
{
	HubSendTo*	pTo = &g_send.to[player];

	pTo->bTold = FALSE;
	pTo->want.clear();
	pTo->index  = 0;
	pTo->offset = 0;
}

static void SendMark(HubCopyEntry* pEntry)
{
	char	path[MAX_PATH];
	BYTE*	pLevel;
	int		size;

	LevelGetPath(g_send.owner, pEntry->number, path);
	pLevel = LevelReadFile(path, MAXLEVELFILE, &size);
	if ( IsGood(pLevel, size) )
	{
		pEntry->mark = MakeMark(pLevel, size, &g_send.place[0]);
		if ( ((DescFile*)pLevel)->LEVELHUB != 0 )  pEntry->flags |= ENTRY_HUB;
		g_send.turned[pEntry-&g_send.entry[0]] = CustomIsTurnedFile(pLevel, size);
	}
	free(pLevel);
}

// Returns TRUE if there is more of it than before.

static BOOL SendFindDone()
{
	const HubSave*	pSave = HubsFind(g_send.gamer, g_send.owner, g_send.root, FALSE);
	int		i;
	BOOL	bMore = FALSE;

	for ( i=0 ; i<(int)g_send.entry.size() ; i++ )
	{
		if ( GetBit(&g_send.done, i) || !HubsIsDone(pSave, g_send.entry[i].number) )  continue;
		SetBit(&g_send.done, i, TRUE);
		g_send.entry[i].flags |= ENTRY_DONE;
		bMore = TRUE;
	}
	return bMore;
}

static void SendLevels(int player)
{
	std::vector<BYTE>	data(sizeof(MsgCopyList)+g_send.entry.size()*sizeof(HubCopyEntry));
	MsgCopyList	list = { { COOPMSG_COPY, COPY_LIST, g_send.serial } };

	list.host  = GetHostNumber();
	list.save  = GetSaveNumber(g_send.gamer);
	list.owner = GetSaveNumber(g_send.owner);
	list.nb    = (WORD)g_send.entry.size();
	memcpy(&data[0], &list, sizeof(list));
	memcpy(&data[sizeof(list)], &g_send.entry[0], g_send.entry.size()*sizeof(HubCopyEntry));
	CoopSendCopy(player, &data[0], (int)data.size());
}

// Returns FALSE if there is nothing for him.

static BOOL SendPart(int player)
{
	HubSendTo*	pTo = &g_send.to[player];
	MsgCopyPart	part = { { COOPMSG_COPY, COPY_PART, g_send.serial } };
	static BYTE	data[sizeof(MsgCopyPart)+PARTSIZE], raw[PARTSIZE];
	char		path[MAX_PATH];
	BYTE*		pPacked = NULL;
	FILE*		file;
	DWORD		packed;
	int			size = 0, lg;

	if ( pTo->want.empty() )  return FALSE;
	for ( ; pTo->index<(int)g_send.entry.size() && !GetBit(&pTo->want, pTo->index) ; pTo->index++, pTo->offset=0 );
	if ( pTo->index == (int)g_send.entry.size() )
	{
		pTo->want.clear();
		return FALSE;
	}

	part.index  = (WORD)pTo->index;
	part.offset = pTo->offset;
	LevelGetPath(g_send.owner, g_send.entry[pTo->index].number, path);
	file = (g_send.turned[pTo->index] && !CoopKnowsTurned(player)) ? NULL : fopen(path, "rb");		// his version can't have it: he goes on without it
	if ( file != NULL )
	{
		fseek(file, 0, SEEK_END);
		lg = ftell(file);
		part.size = min(max(lg, 0), MAXLEVELFILE);
		size = (int)min(part.size-min(part.size, part.offset), PARTSIZE);
		fseek(file, part.offset, SEEK_SET);
		if ( size <= 0 || fread(raw, size, 1, file) != 1 )  size = 0;
		fclose(file);
	}
	if ( size == 0 )  part.size = 0;
	else
	{
		pPacked = Deflate(raw, size, &packed);
		part.packed = (pPacked != NULL && packed < (DWORD)size) ? packed : size;
	}
	memcpy(data, &part, sizeof(part));
	memcpy(data+sizeof(part), (part.packed < (DWORD)size) ? pPacked : raw, part.packed);
	free(pPacked);
	CoopSendCopy(player, data, sizeof(part)+part.packed);
	g_send.room -= sizeof(part)+part.packed;

	pTo->offset += size;
	if ( part.size == 0 || pTo->offset >= part.size )
	{
		pTo->index ++;
		pTo->offset = 0;
	}
	return TRUE;
}

void HubSendStep()
{
	BOOL	bGame = (CoopIsHost() && HubGameIsCoop()), bMore = FALSE;
	DWORD	time = GetTickCount();
	int		i, player, rate;

	if ( bGame && (!g_bSendGame || g_send.gamer != g_hubGame.gamer || g_send.owner != g_hubGame.owner || g_send.root != g_hubGame.root) )  SendBegin();
	g_bSendGame = bGame;
	if ( !g_send.bOn || !CoopIsHost() || !CoopMayKeep() )  return;

	while ( g_send.nbReady < (int)g_send.entry.size() )
	{
		SendMark(&g_send.entry[g_send.nbReady++]);
		if ( GetTickCount()-time >= TIMESTEP )  return;
	}
	if ( time-g_send.timeDone >= TIMEDONE )
	{
		g_send.timeDone = time;
		bMore = SendFindDone();
	}
	for ( i=1 ; i<MAXCOOP ; i++ )
	{
		if ( !CoopIsPlayer(i) || !CoopKnowsLatest(i) )  continue;
		if ( !g_send.to[i].bTold )  SendLevels(i);
		else if ( bMore )           SendList(i, COPY_DONE, g_send.serial, &g_send.done);
		g_send.to[i].bTold = TRUE;
	}

	rate = CoopIsRunning() ? RATEPLAY : RATELOBBY;
	g_send.room = min(g_send.room+(int)min(time-g_send.timeRoom, 1000)*rate, rate*50);
	g_send.timeRoom = time;
	for ( i=0, player=0 ; i<PARTSTEP && player<MAXCOOP && g_send.room>0 ; player++ )
	{
		g_send.turn = (g_send.turn+1) % MAXCOOP;
		if ( g_send.turn == 0 || !CoopIsPlayer(g_send.turn) || CoopGetBacklog(g_send.turn) > (CoopIsRunning() ? WAITPLAY : WAITLOBBY) )  continue;
		if ( !SendPart(g_send.turn) )  continue;
		i ++;
		player = -1;
	}
}

static void ReceiveWant(int player, const BYTE* pData, int size)
{
	HubSendTo*	pTo = &g_send.to[player];
	MsgCopy		head;

	if ( size < (int)sizeof(head) )  return;
	memcpy(&head, pData, sizeof(head));
	if ( !g_send.bOn || head.kind != COPY_WANT || head.serial != g_send.serial || size != (int)(sizeof(head)+g_send.done.size()) )  return;
	pTo->want.assign(pData+sizeof(head), pData+size);
	pTo->index  = 0;
	pTo->offset = 0;
}

/////////////////////////////////////////////////////////////////////////////
// The levels that have come from a host

struct HubCopyLine					// data\copied001.blp. Its place in the list never changes
{
	DWORD		host;
	int			owner;
	int			number;				// at the host
	int			own;				// here. 0: this place in the list is free
	ULONGLONG	mark;				// what has come. 0: it must come again
	ULONGLONG	sign;				// what was written. 0: nothing yet
};

typedef std::vector<HubCopyLine>	HubCopyLines;

static void GetPath(char* pPath, int gamer)
{
	sprintf(pPath, "data\\copied%.3d.blp", gamer);
	AddUserPath(pPath);
}

static void ReadLines(int gamer, HubCopyLines* pList)
{
	char	path[MAX_PATH], text[200];
	FILE*	file;
	HubCopyLine	line;
	std::vector<BYTE>	used(NBCUSTOM+1, 0);

	pList->clear();
	GetPath(path, gamer);
	file = fopen(path, "rb");
	if ( file == NULL )  return;
	while ( fgets(text, sizeof(text), file) != NULL && pList->size() < 1000000 )
	{
		ZeroMemory(&line, sizeof(line));
		if ( sscanf(text, "%lu:%d:%d\t%d\t%I64x\t%I64x", &line.host, &line.owner, &line.number, &line.own, &line.mark, &line.sign) != 6 ||
			 !ISCUSTOM(line.number) || !ISCUSTOM(line.own) || line.sign == 0 || used[line.own] )  ZeroMemory(&line, sizeof(line));
		if ( line.own != 0 )  used[line.own] = TRUE;
		pList->push_back(line);
	}
	fclose(file);
}

static BOOL WriteLines(int gamer, const HubCopyLines* pList)
{
	std::vector<char>	all;
	char	path[MAX_PATH], text[200];
	int		i, lg;

	for ( i=0 ; i<(int)pList->size() ; i++ )
	{
		const HubCopyLine*	p = &(*pList)[i];

		lg = sprintf(text, "%lu:%d:%d\t%d\t%I64x\t%I64x\r\n", p->host, p->owner, p->number, p->own, p->mark, p->sign);
		all.insert(all.end(), text, text+lg);
	}
	if ( all.empty() )  return TRUE;
	GetPath(path, gamer);
	return WriteWhole(path, &all[0], (int)all.size(), FALSE);
}

// A level that is gone keeps its line: the doors still have its number, so it can come back.

void HubCopyRenumber(int gamer, const int* pNew)
{
	HubCopyLines	list;
	int		i;
	BOOL	bChange = FALSE;

	ReadLines(gamer, &list);
	for ( i=0 ; i<(int)list.size() ; i++ )
	{
		if ( list[i].own == 0 || pNew[list[i].own] == 0 || pNew[list[i].own] == list[i].own )  continue;
		list[i].own = pNew[list[i].own];
		bChange = TRUE;
	}
	if ( bChange )  WriteLines(gamer, &list);
}

/////////////////////////////////////////////////////////////////////////////
// The others

enum { PHASE_OFF, PHASE_WAIT, PHASE_CHECK, PHASE_LOAD, PHASE_READY };

struct HubCopyLevel
{
	int		index;
	std::vector<BYTE>	data;
};

struct HubTake
{
	int		phase;
	DWORD	serial;
	DWORD	host;
	int		save;
	int		owner;
	char	name[COOP_NAME+1];		// of the host
	std::vector<HubCopyEntry>	entry;
	std::vector<int>	place;		// from the number of a level at the host to its place in the list, or -1
	int		gamer;					// the saved game with the copy
	HubCopyLines		list;
	std::vector<int>	line;		// for each level of the list, or -1
	std::vector<int>	own;		// from the number here to the line, or -1
	std::vector<BYTE>	want;
	std::vector<BYTE>	fresh;		// written in this game
	int		nbLeft;
	int		at;
	int		next;					// no smaller number is free
	DWORD	all;					// bytes that have come
	HubCopyLevel	now;			// the one that is coming
	std::deque<HubCopyLevel>	ready;
	BOOL	bWrite;					// the list has changed
	DWORD	timeWrite;
	BOOL	bDone;					// more is done
};

static HubTake	g_take;

BOOL HubCopyIsTaken(int gamer, int level)
{
	return g_take.phase >= PHASE_CHECK && gamer == g_take.gamer && level >= 1 && level <= NBCUSTOM && g_take.own[level] != -1;
}

int HubCopyGetSave()
{
	return g_take.gamer;
}

static HubCopyLine* GetLine(int index)
{
	return (g_take.line[index] != -1) ? &g_take.list[g_take.line[index]] : NULL;
}

static BOOL IsHere(int index)
{
	HubCopyLine*	pLine = GetLine(index);

	return pLine != NULL && pLine->sign != 0 && LevelIsThere(g_take.gamer, pLine->own);
}

// Is it still as it was written?

static BOOL IsSame(const HubCopyLine* pLine)
{
	char	path[MAX_PATH];
	BYTE*	pLevel;
	int		size;
	BOOL	bSame;

	LevelGetPath(g_take.gamer, pLine->own, path);
	pLevel = LevelReadFile(path, MAXLEVELFILE, &size);
	bSame  = (IsGood(pLevel, size) && MakeMark(pLevel, size, &g_take.own[0]) == pLine->sign);
	free(pLevel);
	return bSame;
}

// It is on the page of his games, until he takes it away from there.

static void TakeDone()
{
	HubSave*	pSave;
	int			i;
	BOOL		bChange = FALSE;

	g_take.bDone = FALSE;
	if ( !IsHere(0) )  return;
	pSave = HubsFind(g_take.gamer, g_take.gamer, GetLine(0)->own, FALSE);
	if ( pSave == NULL )
	{
		pSave = HubsFind(g_take.gamer, g_take.gamer, GetLine(0)->own, TRUE);
		if ( pSave == NULL )  return;
		pSave->bChosen = TRUE;
		bChange = TRUE;
	}
	for ( i=0 ; i<(int)g_take.entry.size() ; i++ )
	{
		if ( !(g_take.entry[i].flags & ENTRY_DONE) || GetLine(i) == NULL || GetLine(i)->sign == 0 || HubsIsDone(pSave, GetLine(i)->own) )  continue;
		HubsSetDone(pSave, GetLine(i)->own, TRUE);
		bChange = TRUE;
	}
	if ( bChange )  HubsWrite();
}

// Which lines are those of these levels? The host can have changed a level, or moved it to another number.

static void TakeMatch()
{
	typedef std::pair<int, ULONGLONG>	Key;
	std::map<Key, int>	same, other;
	std::map<int, int>	number;
	std::vector<BYTE>	used(g_take.list.size(), 0);
	int		i, way, nb = (int)g_take.entry.size(), found;

	for ( i=(int)g_take.list.size()-1 ; i>=0 ; i-- )
	{
		const HubCopyLine*	p = &g_take.list[i];

		if ( p->own == 0 || p->host != g_take.host || p->owner != g_take.owner )  continue;
		same[Key(p->number, p->mark)] = i;
		other[Key(0, p->mark)] = i;
		number[p->number] = i;
	}
	g_take.line.assign(nb, -1);
	for ( way=0 ; way<3 ; way++ )
	{
		for ( i=0 ; i<nb ; i++ )
		{
			const HubCopyEntry*	p = &g_take.entry[i];

			if ( p->mark == 0 || g_take.line[i] != -1 )  continue;
			found = -1;
			if ( way == 0 && same.count(Key(p->number, p->mark)) )  found = same[Key(p->number, p->mark)];
			if ( way == 1 && other.count(Key(0, p->mark)) )         found = other[Key(0, p->mark)];
			if ( way == 2 && number.count(p->number) )              found = number[p->number];
			if ( found == -1 || used[found] )  continue;
			used[found]    = TRUE;
			g_take.line[i] = found;
		}
	}
	for ( i=0 ; i<nb ; i++ )
	{
		if ( g_take.line[i] == -1 || GetLine(i)->number == g_take.entry[i].number )  continue;
		GetLine(i)->number = g_take.entry[i].number;
		g_take.bWrite = TRUE;
	}
}

// A number for a new one: if possible, the same as at the host.

static BOOL TakeNumber(int index)
{
	HubCopyLine	line = { g_take.host, g_take.owner, g_take.entry[index].number };
	int		i;

	line.own = line.number;
	if ( LevelIsThere(g_take.gamer, line.own) || g_take.own[line.own] != -1 )
	{
		while ( g_take.next <= NBCUSTOM && (!ISCUSTOM(g_take.next) || g_take.own[g_take.next] != -1 || LevelIsThere(g_take.gamer, g_take.next)) )  g_take.next ++;
		if ( g_take.next > NBCUSTOM )  return FALSE;
		line.own = g_take.next;
	}
	for ( i=0 ; i<(int)g_take.list.size() && g_take.list[i].own != 0 ; i++ );
	if ( i == (int)g_take.list.size() )  g_take.list.push_back(line);
	else                                 g_take.list[i] = line;
	g_take.line[index]    = i;
	g_take.own[line.own]  = i;
	return TRUE;
}

static void TakeCheck(int index)
{
	const HubCopyEntry*	pEntry = &g_take.entry[index];
	HubCopyLine*		pLine = GetLine(index);

	if ( pEntry->mark == 0 )  return;
	if ( pLine == NULL )
	{
		if ( !TakeNumber(index) )  return;
	}
	else if ( LevelIsThere(g_take.gamer, pLine->own) )
	{
		if ( pLine->mark == pEntry->mark )  return;
		if ( !IsSame(pLine) )  return;		// it is his own one now
	}
	SetBit(&g_take.want, index, TRUE);
	g_take.nbLeft ++;
}

BOOL HubCopyWaits(int* pNumber)
{
	*pNumber = g_take.save;
	return g_take.phase == PHASE_WAIT;
}

void HubCopyBegin(int gamer)
{
	int		i;

	g_take.phase = PHASE_OFF;
	if ( gamer < 1 || gamer > MAXGAMER )  return;
	g_take.gamer = gamer;
	ReadLines(gamer, &g_take.list);
	g_take.own.assign(NBCUSTOM+1, -1);
	for ( i=0 ; i<(int)g_take.list.size() ; i++ )
	{
		if ( g_take.list[i].own != 0 )  g_take.own[g_take.list[i].own] = i;
	}
	TakeMatch();
	g_take.want.assign((g_take.entry.size()+7)/8, 0);
	g_take.fresh = g_take.want;
	g_take.at    = 0;
	g_take.next  = 1;
	g_take.phase = PHASE_CHECK;
}

// All doors get the numbers that the levels have here. Those that can't come lead nowhere.

static void MakeDoors(std::vector<int>* pNew)
{
	int		i;

	pNew->assign(NBCUSTOM+1, 0);
	for ( i=0 ; i<(int)g_take.entry.size() ; i++ )
	{
		if ( GetLine(i) != NULL )  (*pNew)[g_take.entry[i].number] = GetLine(i)->own;
	}
}

static BOOL WriteLevel(const HubCopyLevel* pFrom)
{
	static std::vector<int>	doors;
	const HubCopyEntry*	pEntry = &g_take.entry[pFrom->index];
	HubCopyLine*		pLine = GetLine(pFrom->index);
	DescFile*	pDesc;
	char		path[MAX_PATH], maker[COOP_NAME+1];
	BYTE*		pLevel;
	int			size;
	BOOL		bOK;

	if ( pLine == NULL || pFrom->data.empty() )  return FALSE;
	pLevel = LevelUnpack(&pFrom->data[0], (int)pFrom->data.size(), &size);
	bOK    = (IsGood(pLevel, size) && MakeMark(pLevel, size, &g_take.place[0]) == pEntry->mark);	// else the host has just changed it
	free(pLevel);
	if ( !bOK )  return FALSE;
	pLevel = LevelReadData(&pFrom->data[0], (int)pFrom->data.size(), &size);
	if ( pLevel == NULL || !CoopCheckLevel(pLevel, size) || !IsGood(pLevel, size) )
	{
		free(pLevel);
		return FALSE;
	}

	MakeDoors(&doors);
	HubChangeDoors(pLevel, size, &doors[0]);
	HubForget(pLevel, size, FALSE);
	pDesc = (DescFile*)pLevel;
	pDesc->LEVELPLACE = 0;
	LevelSetNumber(pLevel, 0);
	if ( !LevelGetMaker(pLevel, maker) )  LevelSetMaker(pLevel, g_take.name);
	if ( pLine->sign == 0 && LevelIsThere(g_take.gamer, pLine->own) )
	{
		pLine->sign = MakeMark(pLevel, size, &g_take.own[0]);			// another game on this computer has written it too
		bOK = IsSame(pLine);
		if ( !bOK )  pLine->sign = 0;
	}
	else
	{
		LevelGetPath(g_take.gamer, pLine->own, path);
		bOK = LevelWriteFile(path, pLevel, size);
		if ( bOK )  pLine->sign = MakeMark(pLevel, size, &g_take.own[0]);
	}
	free(pLevel);
	pLine->mark = (bOK && !(pEntry->flags & ENTRY_HUB)) ? pEntry->mark : 0;		// a hub: see TakeHub
	if ( bOK )  SetBit(&g_take.fresh, pFrom->index, TRUE);
	return bOK;
}

static void TakeLevel()
{
	int		index = g_take.ready.front().index;

	if ( WriteLevel(&g_take.ready.front()) )  g_take.bWrite = TRUE;
	g_take.ready.pop_front();
	g_take.nbLeft --;
	if ( index == 0 )  g_take.bDone = TRUE;
}

// The doors of a hub can lead to levels that have not come: they lead nowhere now, and the next time this hub comes again too.

static void TakeHub(int index)
{
	static std::vector<int>	doors;
	HubCopyLine*	pLine = GetLine(index);
	HubDoor		door;
	char		path[MAX_PATH];
	BYTE*		pLevel;
	int			i, nb, size;
	BOOL		bAll = TRUE;

	if ( !GetBit(&g_take.fresh, index) || !(g_take.entry[index].flags & ENTRY_HUB) )  return;
	LevelGetPath(g_take.gamer, pLine->own, path);
	pLevel = LevelReadFile(path, MAXLEVELFILE, &size);
	if ( IsGood(pLevel, size) )
	{
		doors.assign(NBCUSTOM+1, 0);
		for ( i=1 ; i<=NBCUSTOM ; i++ )  doors[i] = (g_take.own[i] != -1 && g_take.list[g_take.own[i]].sign == 0) ? 0 : i;
		if ( HubChangeDoors(pLevel, size, &doors[0]) )  LevelWriteFile(path, pLevel, size);
		for ( i=0, nb=LevelGetNbObject(pLevel, size) ; i<nb ; i++ )
		{
			if ( LevelGetObject(pLevel, i)->type != TYPE_HUBDOOR )  continue;
			HubGetDoor(LevelGetObject(pLevel, i), &door);
			if ( !door.bBack && door.level == 0 )  bAll = FALSE;		// or the host hasn't chosen one yet: then it comes again too, but it is only one
		}
		pLine->sign = MakeMark(pLevel, size, &g_take.own[0]);
		if ( bAll )  pLine->mark = g_take.entry[index].mark;
	}
	free(pLevel);
}

// Everything is there, or the connection ends.

static void TakeEnd()
{
	int		i;

	while ( !g_take.ready.empty() )  TakeLevel();
	for ( i=0 ; i<(int)g_take.entry.size() ; i++ )  TakeHub(i);
	for ( i=0 ; i<(int)g_take.list.size() ; i++ )
	{
		if ( g_take.list[i].own == 0 || g_take.list[i].sign != 0 )  continue;
		g_take.own[g_take.list[i].own] = -1;
		ZeroMemory(&g_take.list[i], sizeof(HubCopyLine));
	}
	for ( i=0 ; i<(int)g_take.entry.size() ; i++ )
	{
		if ( GetLine(i) != NULL && GetLine(i)->own == 0 )  g_take.line[i] = -1;
	}
	if ( g_take.bWrite )
	{
		WriteLines(g_take.gamer, &g_take.list);
		LevelsForget();
	}
	g_take.bWrite = FALSE;
	TakeDone();
	g_take.phase = PHASE_READY;
}

int HubCopyStep()
{
	DWORD	time = GetTickCount();
	int		nb = (int)g_take.entry.size();

	if ( g_take.phase == PHASE_CHECK )
	{
		while ( g_take.at < nb )
		{
			TakeCheck(g_take.at++);
			if ( GetTickCount()-time >= TIMESTEP )  return HUBCOPY_WAIT;
		}
		if ( g_take.nbLeft > 0 )  SendList(0, COPY_WANT, g_take.serial, &g_take.want);
		g_take.phase = PHASE_LOAD;
		g_take.timeWrite = time;
		g_take.bDone = TRUE;
	}
	if ( g_take.phase == PHASE_LOAD )
	{
		while ( !g_take.ready.empty() )
		{
			TakeLevel();
			if ( GetTickCount()-time >= TIMESTEP )  break;
		}
		if ( g_take.nbLeft <= 0 )
		{
			TakeEnd();
			return HUBCOPY_ALL;
		}
		if ( g_take.bWrite && time-g_take.timeWrite >= TIMEWRITE )	// also if the computer stops now
		{
			g_take.timeWrite = time;
			WriteLines(g_take.gamer, &g_take.list);
		}
	}
	if ( g_take.phase >= PHASE_LOAD && g_take.bDone )  TakeDone();
	return HUBCOPY_WAIT;
}

static void TakeClose()
{
	if ( g_take.phase == PHASE_LOAD )  TakeEnd();
	else if ( g_take.phase == PHASE_READY && g_take.bDone )  TakeDone();
	g_take.phase = PHASE_OFF;
	g_take.now.data.clear();
	g_take.ready.clear();
}

void HubCopyClose()
{
	int		i;

	TakeClose();
	g_send.bOn  = FALSE;
	g_bSendGame = FALSE;
	for ( i=0 ; i<MAXCOOP ; i++ )  HubSendLeft(i);
}

static void ReceiveList(const BYTE* pData, int size)
{
	MsgCopyList	list;
	int			i, number;
	const char*	pName = CoopGetName(0);

	if ( size < (int)sizeof(list) )  return;
	memcpy(&list, pData, sizeof(list));
	if ( list.nb == 0 || size != (int)(sizeof(list)+list.nb*sizeof(HubCopyEntry)) )  return;
	if ( list.save < 1 || list.save > MAXGAMER || list.owner < 1 || list.owner > MAXGAMER )  return;
	TakeClose();
	g_take.entry.resize(list.nb);
	memcpy(&g_take.entry[0], pData+sizeof(list), list.nb*sizeof(HubCopyEntry));
	g_take.place.assign(NBCUSTOM+1, -1);
	for ( i=0 ; i<list.nb ; i++ )
	{
		number = g_take.entry[i].number;
		if ( !ISCUSTOM(number) || g_take.place[number] != -1 )  return;
		g_take.place[number] = i;
	}
	g_take.serial = list.head.serial;
	g_take.host   = list.host;
	g_take.save   = list.save;
	g_take.owner  = list.owner;
	ZeroMemory(g_take.name, sizeof(g_take.name));
	strncpy(g_take.name, pName, COOP_NAME);
	g_take.nbLeft    = 0;
	g_take.all       = 0;
	g_take.now.index = -1;
	g_take.bWrite    = FALSE;
	g_take.bDone     = FALSE;
	g_take.phase     = PHASE_WAIT;
}

static void ReceiveDone(const BYTE* pData, int size)
{
	std::vector<BYTE>	done(pData, pData+size);
	int		i;

	if ( g_take.phase == PHASE_OFF || size != (int)(g_take.entry.size()+7)/8 )  return;
	for ( i=0 ; i<(int)g_take.entry.size() ; i++ )
	{
		if ( GetBit(&done, i) )  g_take.entry[i].flags |= ENTRY_DONE;
	}
	g_take.bDone = TRUE;
}

static void ReceivePart(const BYTE* pData, int size)
{
	MsgCopyPart		part;
	HubCopyLevel*	pNow = &g_take.now;
	int				raw;
	BOOL			bOK;

	if ( g_take.phase != PHASE_LOAD || size < (int)sizeof(part) )  return;
	memcpy(&part, pData, sizeof(part));
	if ( part.index >= g_take.entry.size() || !GetBit(&g_take.want, part.index) || part.packed != (DWORD)(size-sizeof(part)) )  return;
	if ( part.offset == 0 )
	{
		pNow->index = part.index;
		pNow->data.clear();
		if ( part.size <= MAXLEVELFILE && g_take.all+part.size <= COPYMOST )  g_take.all += part.size;
		else  part.size = 0;
	}
	if ( pNow->index != part.index )  return;		// the rest of one that was not good
	raw = (int)min(part.size-min(part.size, part.offset), PARTSIZE);
	bOK = (raw > 0 && part.offset == pNow->data.size() && part.size <= MAXLEVELFILE);
	if ( bOK )
	{
		pNow->data.resize(part.offset+raw);
		pData += sizeof(part);
		if ( part.packed == (DWORD)raw )  memcpy(&pNow->data[part.offset], pData, raw);
		else                              bOK = Inflate(pData, part.packed, &pNow->data[part.offset], raw);
	}
	if ( !bOK )  pNow->data.clear();
	if ( bOK && part.offset+raw < part.size )  return;
	SetBit(&g_take.want, part.index, FALSE);
	g_take.ready.push_back(*pNow);			// without data, it will not come
	pNow->index = -1;
	pNow->data.clear();
}

void HubCopyReceive(int player, const BYTE* pData, int size)
{
	MsgCopy	head;

	if ( size < (int)sizeof(head) )  return;
	memcpy(&head, pData, sizeof(head));
	if ( CoopIsHost() )
	{
		ReceiveWant(player, pData, size);
		return;
	}
	if ( head.kind == COPY_LIST )
	{
		ReceiveList(pData, size);
		return;
	}
	if ( head.serial != g_take.serial )  return;
	if ( head.kind == COPY_DONE )  ReceiveDone(pData+sizeof(head), size-(int)sizeof(head));
	if ( head.kind == COPY_PART )  ReceivePart(pData, size);
}
