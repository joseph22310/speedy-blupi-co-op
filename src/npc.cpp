// Npc.cpp
//

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "def.h"
#include "emote.h"
#include "npc.h"
#include "unzip.h"

#define NPCVERSION		1
#define MAXRECORD		(64+MAXNPCBOX*(NPCTEXT+MAXNPCANSWER*(NPCANSWER+4)+16))
#define NPCPART_MAGIC	0x6B6C6154		// "Talk"
#define MAXPART			4000000			// bytes of the records in one level
#define NBPLACE			1024
#define KEYBITS			14				// in each of four numbers, like in the text of a sign

struct Record
{
	DWORD64		key;
	Record*		pNext;
	int			size;
	BYTE		data[1];
};

struct NpcPart
{
	DWORD	magic;
	int		packed;			// so many bytes come behind this
	int		size;			// and so many are in it: for each record its size, then the record
	DWORD	sum;
};

static Record*	g_record[NBPLACE] = { NULL };

/////////////////////////////////////////////////////////////////////////////
// What is in a record

void NpcClear(NpcBox* pBox)
{
	int		i;

	ZeroMemory(pBox, sizeof(*pBox));
	pBox->next = NPC_END;
	for ( i=0 ; i<MAXNPCANSWER ; i++ )  pBox->answer[i].next = NPC_END;
}

void NpcNew(Npc* pNpc)
{
	int		i;

	ZeroMemory(pNpc, sizeof(*pNpc));
	pNpc->size  = 100;
	pNpc->nbBox = 1;
	for ( i=0 ; i<MAXNPCBOX ; i++ )  NpcClear(&pNpc->box[i]);
}

static BYTE* PutText(BYTE* p, const char* pText)
{
	int		lg = strlen(pText);

	*p++ = (BYTE)lg;
	memcpy(p, pText, lg);
	return p+lg;
}

static BYTE* PutShort(BYTE* p, int value)
{
	*p++ = (BYTE)value;
	*p++ = (BYTE)(value >> 8);
	return p;
}

static int Pack(const Npc* pNpc, BYTE* pData)
{
	const NpcBox*	pBox;
	BYTE*			p = pData;
	int				i, j;

	*p++ = NPCVERSION;
	p    = PutText(p, pNpc->name);
	p    = PutShort(p, pNpc->size);
	*p++ = (BYTE)pNpc->come;
	*p++ = (BYTE)pNpc->go;
	*p++ = (BYTE)pNpc->nbBox;
	for ( i=0 ; i<pNpc->nbBox ; i++ )
	{
		pBox = &pNpc->box[i];
		p    = PutText(p, pBox->text);
		*p++ = (BYTE)pBox->emote;
		p    = PutShort(p, pBox->x);
		p    = PutShort(p, pBox->y);
		*p++ = (BYTE)pBox->next;
		*p++ = (BYTE)pBox->nbAnswer;
		for ( j=0 ; j<pBox->nbAnswer ; j++ )
		{
			p    = PutText(p, pBox->answer[j].text);
			*p++ = (BYTE)pBox->answer[j].next;
		}
	}
	return p-pData;
}

// It can come from anywhere, so everything is checked: it never reads behind its end, and no number is out of range.

struct Reader
{
	const BYTE*	p;
	const BYTE*	pEnd;
	BOOL		bBad;

	int Byte()
	{
		if ( p >= pEnd )  bBad = TRUE;
		return bBad ? 0 : *p++;
	}

	int Short()
	{
		int		low = Byte();

		return (short)(low | Byte()<<8);
	}

	void Text(char* pText, int most)
	{
		int		i, lg = Byte();

		if ( lg > most || lg > pEnd-p )  bBad = TRUE;
		for ( i=0 ; i<lg && !bBad ; i++ )
		{
			pText[i] = (*p < ' ' || *p == 127) ? ' ' : (char)*p;
			p ++;
		}
		pText[bBad ? 0 : lg] = 0;
	}

	int Number(int least, int most)			// of a byte
	{
		int		value = Byte();				// min and max are macros: they would read it more than once

		return min(max(value, least), most);
	}

	int Large(int least, int most)
	{
		int		value = Short();

		return min(max(value, least), most);
	}

	int Next(int nb)
	{
		int		next = Byte();

		return (next < nb) ? next : NPC_END;
	}
};

static BOOL Unpack(const BYTE* pData, int size, Npc* pNpc)
{
	Reader	r = { pData, pData+size, FALSE };
	NpcBox*	pBox;
	int		i, j;

	NpcNew(pNpc);
	if ( r.Byte() != NPCVERSION )  return FALSE;
	r.Text(pNpc->name, NPCNAME);
	pNpc->size  = r.Large(NPCSIZEMIN, NPCSIZEMAX);
	pNpc->come  = r.Number(0, EmoteGetNb());
	pNpc->go    = r.Number(0, EmoteGetNb());
	pNpc->nbBox = r.Number(1, MAXNPCBOX);
	for ( i=0 ; i<pNpc->nbBox && !r.bBad ; i++ )
	{
		pBox = &pNpc->box[i];
		r.Text(pBox->text, NPCTEXT);
		pBox->emote    = r.Number(0, EmoteGetNb());
		pBox->x        = r.Large(0, NPCFAR);
		pBox->y        = r.Large(0, NPCFAR);
		pBox->next     = r.Next(pNpc->nbBox);
		pBox->nbAnswer = r.Number(0, MAXNPCANSWER);
		for ( j=0 ; j<pBox->nbAnswer ; j++ )
		{
			r.Text(pBox->answer[j].text, NPCANSWER);
			pBox->answer[j].next = r.Next(pNpc->nbBox);
		}
	}
	return !r.bBad;
}

/////////////////////////////////////////////////////////////////////////////
// All records

static DWORD64 GetHash(const BYTE* pData, int size)
{
	DWORD64	hash = 14695981039346656037ui64;
	int		i;

	for ( i=0 ; i<size ; i++ )  hash = (hash ^ pData[i])*1099511628211ui64;
	hash = (hash ^ hash >> (4*KEYBITS)) & (((DWORD64)1 << (4*KEYBITS))-1);
	return (hash == 0) ? 1 : hash;
}

static Record* Find(DWORD64 key)
{
	Record*	p = g_record[key%NBPLACE];

	while ( p != NULL && p->key != key )  p = p->pNext;
	return p;
}

static DWORD64 Keep(const BYTE* pData, int size)
{
	DWORD64	key = GetHash(pData, size);
	Record*	p = Find(key);

	if ( p != NULL )  return key;
	p = (Record*)malloc(sizeof(Record)+size);
	if ( p == NULL )  return 0;
	p->key   = key;
	p->size  = size;
	memcpy(p->data, pData, size);
	p->pNext = g_record[key%NBPLACE];
	g_record[key%NBPLACE] = p;
	return key;
}

DWORD64 NpcKeep(const Npc* pNpc)
{
	static BYTE	data[MAXRECORD];

	return Keep(data, Pack(pNpc, data));
}

BOOL NpcRead(DWORD64 key, Npc* pNpc)
{
	Record*	p = Find(key);

	if ( p != NULL && Unpack(p->data, p->size, pNpc) )  return TRUE;
	NpcNew(pNpc);
	return FALSE;
}

// It is behind the name.

int NpcGetSize(DWORD64 key)
{
	Record*	p = Find(key);

	return (p == NULL) ? 100 : p->data[2+p->data[1]] | p->data[3+p->data[1]]<<8;
}

void NpcGetName(DWORD64 key, char* pName)
{
	Record*	p = Find(key);
	int		i, lg = (p == NULL) ? 0 : min(p->data[1], NPCNAME);

	for ( i=0 ; i<lg ; i++ )  pName[i] = (char)p->data[2+i];
	pName[lg] = 0;
}

const BYTE* NpcGetRecord(DWORD64 key, int* pSize)
{
	Record*	p = Find(key);

	*pSize = (p != NULL) ? p->size : 0;
	return (p != NULL) ? p->data : NULL;
}

// Only what is exactly like one of our own ones is kept. So the same key is always the same for everybody.

DWORD64 NpcTakeRecord(const BYTE* pData, int size)
{
	static Npc	npc;
	static BYTE	data[MAXRECORD];
	int			now;

	if ( size <= 0 || size > MAXRECORD || !Unpack(pData, size, &npc) )  return 0;
	now = Pack(&npc, data);
	return (now == size && memcmp(data, pData, size) == 0) ? Keep(data, size) : 0;
}

/////////////////////////////////////////////////////////////////////////////
// The key in its object

DWORD64 NpcGetKey(const MoveObject* pObject)
{
	DWORD64	key;

	key  = (DWORD64)((pObject->stepAdvance-1) & ((1<<KEYBITS)-1));
	key |= (DWORD64)((pObject->stepRecede-1) & ((1<<KEYBITS)-1)) << KEYBITS;
	key |= (DWORD64)(pObject->timeStopStart & ((1<<KEYBITS)-1)) << (2*KEYBITS);
	key |= (DWORD64)(pObject->timeStopEnd & ((1<<KEYBITS)-1)) << (3*KEYBITS);
	return key;
}

void NpcSetKey(MoveObject* pObject, DWORD64 key)
{
	pObject->stepAdvance   = (short)(key & ((1<<KEYBITS)-1))+1;
	pObject->stepRecede    = (short)(key >> KEYBITS & ((1<<KEYBITS)-1))+1;
	pObject->timeStopStart = (short)(key >> (2*KEYBITS) & ((1<<KEYBITS)-1));
	pObject->timeStopEnd   = (short)(key >> (3*KEYBITS) & ((1<<KEYBITS)-1));
}

/////////////////////////////////////////////////////////////////////////////
// The part of a level

static DWORD GetSum(const BYTE* pData, int size)
{
	DWORD	sum = 2166136261u;
	int		i;

	for ( i=0 ; i<size ; i++ )  sum = (sum ^ pData[i])*16777619;
	return sum;
}

static int CompareKeys(const void* pA, const void* pB)
{
	DWORD64	a = *(const DWORD64*)pA, b = *(const DWORD64*)pB;

	return (a < b) ? -1 : (a > b);
}

BYTE* NpcMakePart(const MoveObject* pObject, int nb, int* pSize)
{
	NpcPart		part = { NPCPART_MAGIC };
	DWORD64*	pKey;
	BYTE		*pAll, *pPacked = NULL, *pPart = NULL;
	Record*		p;
	DWORD		packed = 0;
	int			i, count = 0;

	*pSize = 0;
	for ( i=0 ; i<nb ; i++ )  count += (pObject[i].type == TYPE_NPC);
	if ( count == 0 )  return NULL;
	pKey = (DWORD64*)malloc(count*sizeof(DWORD64));
	if ( pKey == NULL )  return NULL;
	for ( i=0, count=0 ; i<nb ; i++ )
	{
		if ( pObject[i].type == TYPE_NPC )  pKey[count++] = NpcGetKey(&pObject[i]);
	}
	qsort(pKey, count, sizeof(DWORD64), CompareKeys);		// always the same order, and each one only once
	for ( i=0 ; i<count ; i++ )
	{
		p = (i > 0 && pKey[i] == pKey[i-1]) ? NULL : Find(pKey[i]);
		if ( p == NULL || part.size+(int)sizeof(int)+p->size > MAXPART )  pKey[i] = (i > 0 && pKey[i] == pKey[i-1]) ? pKey[i] : 0;
		else  part.size += sizeof(int)+p->size;
	}
	pAll = (part.size > 0) ? (BYTE*)malloc(part.size) : NULL;
	if ( pAll != NULL )
	{
		part.size = 0;
		for ( i=0 ; i<count ; i++ )
		{
			p = (i > 0 && pKey[i] == pKey[i-1]) ? NULL : Find(pKey[i]);
			if ( p == NULL )  continue;
			memcpy(pAll+part.size, &p->size, sizeof(int));
			memcpy(pAll+part.size+sizeof(int), p->data, p->size);
			part.size += sizeof(int)+p->size;
		}
		part.sum = GetSum(pAll, part.size);
		pPacked  = Deflate(pAll, part.size, &packed);
	}
	if ( pPacked != NULL )  pPart = (BYTE*)malloc(sizeof(part)+packed);
	if ( pPart != NULL )
	{
		part.packed = packed;
		memcpy(pPart, &part, sizeof(part));
		memcpy(pPart+sizeof(part), pPacked, packed);
		*pSize = sizeof(part)+packed;
	}
	free(pPacked);
	free(pAll);
	free(pKey);
	return pPart;
}

int NpcCheckPart(const void* pPart, int size)
{
	NpcPart	part;

	if ( size < (int)sizeof(part) )  return 0;
	memcpy(&part, pPart, sizeof(part));
	if ( part.magic != NPCPART_MAGIC || part.packed <= 0 || part.packed > size-(int)sizeof(part) )  return 0;
	if ( part.size <= 0 || part.size > MAXPART )  return 0;
	return sizeof(part)+part.packed;
}

void NpcReadPart(const void* pPart, int size)
{
	NpcPart	part;
	BYTE*	pAll;
	int		pos, lg;

	if ( NpcCheckPart(pPart, size) == 0 )  return;
	memcpy(&part, pPart, sizeof(part));
	pAll = (BYTE*)malloc(part.size);
	if ( pAll == NULL )  return;
	if ( Inflate((const BYTE*)pPart+sizeof(part), part.packed, pAll, part.size) && GetSum(pAll, part.size) == part.sum )
	{
		for ( pos=0 ; pos<=part.size-(int)sizeof(int) ; pos+=lg )
		{
			memcpy(&lg, pAll+pos, sizeof(int));
			pos += sizeof(int);
			if ( lg <= 0 || lg > part.size-pos )  break;
			NpcTakeRecord(pAll+pos, lg);
		}
	}
	free(pAll);
}
