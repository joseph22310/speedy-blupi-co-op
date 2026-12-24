// GameFile.cpp
//
// Not in the original: finds and copies the files of the two games, see gamefile.h.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gamefile.h"

#define BLOCK			2048				// of a disc
#define MAXDIR			(256*1024)			// max size of a folder of the disc
#define MAXFILES		5000
#define QUICKLOOK		(1024*1024)			// the folders are at the start of the discs
#define MAXIMAGE		(900*1024*1024)		// bigger than a CD: not one of the games
#define MAXARCHIVE		200					// files to look at next to the program
#define COPYSIZE		(256*1024)

// The files of the two discs which the game uses. The first game is in a folder of its own.

struct GameFolder
{
	int			game;
	const char*	pFolder;
	const char*	pNames;		// without ".blp"
};

static const GameFolder g_folders[] =
{
	{ 0, "data",
		"config.def demo200 demo201 demo202 demo203 demo204 demo205 demo206 world001 world010 "
		"world020 world021 world022 world023 world024 world025 world030 world031 world032 world033 "
		"world034 world040 world041 world042 world043 world044 world045 world050 world051 world052 "
		"world053 world054 world055 world056 world057 world058 world060 world061 world062 world063 "
		"world064 world065 world066 world070 world071 world072 world073 world074 world075 world099 "
		"world101 world102 world103 world104 world105 world106 world107 world108 world109 world110 "
		"world200 world201 world202 world203 world204 world205 world206 " },
	{ 0, "image08",
		"blupi000 blupi001 blupi002 blupi003 button00 bye clear create decor000 decor001 decor002 "
		"decor003 decor004 decor005 decor006 decor007 decor008 decor009 decor010 decor011 decor012 "
		"decor013 decor014 decor015 decor016 decor017 decor018 decor019 decor020 decor021 decor022 "
		"decor023 element explo gamer gread gwrite help info init insert jauge little lost map movie "
		"multi music name object read region service session setup stop temp text win write " },
	{ 0, "image16",
		"bye clear create decor000 decor001 decor002 decor003 decor004 decor005 decor006 decor008 "
		"decor010 decor011 decor012 decor013 decor014 decor015 decor016 decor017 decor018 decor019 "
		"decor020 decor021 decor022 decor023 gamer gread gwrite help info init insert lost multi "
		"music name read region service session setup stop win write " },
	{ 1, "data",
		"config.def demo300 demo301 demo302 demo303 demo304 demo305 demo306 demo307 demo308 demo309 "
		"world001 world010 world020 world021 world022 world023 world024 world025 world030 world031 "
		"world032 world033 world034 world040 world041 world042 world043 world044 world045 world046 "
		"world050 world051 world052 world053 world054 world055 world056 world057 world058 world060 "
		"world061 world062 world063 world064 world065 world066 world070 world071 world072 world073 "
		"world074 world075 world080 world081 world082 world083 world084 world090 world091 world092 "
		"world093 world094 world095 world100 world101 world102 world103 world104 world105 world106 "
		"world107 world110 world111 world112 world113 world114 world115 world120 world121 world122 "
		"world123 world124 world125 world199 world201 world202 world203 world204 world205 world206 "
		"world207 world208 world209 world210 world211 world212 world300 world301 world302 world303 "
		"world304 world305 world306 world307 world308 world309 " },
	{ 1, "image08",
		"blupi000 blupi001 blupi002 blupi003 button00 bye clear create decor000 decor001 decor002 "
		"decor003 decor004 decor005 decor006 decor007 decor008 decor009 decor010 decor011 decor012 "
		"decor013 decor014 decor015 decor016 decor017 decor018 decor019 decor020 decor021 decor022 "
		"decor023 decor024 decor025 decor026 decor027 decor028 decor029 decor030 decor031 element "
		"explo gamer gread gwrite help info init insert jauge little lost map movie multi music name "
		"object read region service session setup stop temp text win write " },
	{ 1, "image16",
		"button00 bye clear create decor000 decor001 decor002 decor003 decor004 decor005 decor006 "
		"decor008 decor009 decor010 decor011 decor012 decor013 decor014 decor015 decor016 decor017 "
		"decor018 decor019 decor020 decor021 decor022 decor023 decor024 decor025 decor026 decor027 "
		"decor028 decor029 decor030 decor031 element explo gamer gread gwrite help info init insert "
		"lost multi music name object read region service session setup stop win write " },
	{ 1, "sound",
		"music000 music001 music002 music003 music004 music005 music006 music007 music008 music009 "
		"sound000 sound001 sound002 sound003 sound004 sound005 sound006 sound007 sound008 sound009 "
		"sound010 sound011 sound012 sound013 sound014 sound015 sound016 sound017 sound018 sound019 "
		"sound020 sound021 sound022 sound023 sound024 sound025 sound026 sound027 sound028 sound029 "
		"sound030 sound031 sound032 sound033 sound034 sound035 sound036 sound037 sound038 sound039 "
		"sound040 sound041 sound042 sound043 sound044 sound045 sound046 sound047 sound048 sound049 "
		"sound050 sound051 sound052 sound053 sound054 sound055 sound056 sound057 sound058 sound059 "
		"sound060 sound061 sound062 sound063 sound064 sound065 sound066 sound067 sound068 sound069 "
		"sound070 sound071 sound072 sound073 sound074 sound075 sound076 sound077 sound078 sound079 "
		"sound080 sound081 sound082 sound083 sound084 sound085 sound086 sound087 sound088 sound089 "
		"sound090 sound091 sound092 " },
};

#define NBFOLDERS	(sizeof(g_folders) / sizeof(g_folders[0]))

// Takes the next name of a list. Returns FALSE at the end.

static BOOL NextName(const char *&p, char *pName, int max)
{
	int		i = 0;

	while (*p == ' ')  p++;
	if (*p == 0)  return FALSE;
	while (*p != 0 && *p != ' ')
	{
		if (i < max - 5)  pName[i++] = *p;
		p++;
	}
	pName[i] = 0;
	if (strchr(pName, '.') == NULL)  strcat(pName, ".blp");
	return TRUE;
}

static void GetDest(int game, const char *pFolder, const char *pName, char *pDest)
{
	sprintf(pDest, "%s%s\\%s", game == 0 ? "game1\\" : "", pFolder, pName);
}

static BOOL IsHere(const char *pName)
{
	WIN32_FILE_ATTRIBUTE_DATA	data;

	if (!GetFileAttributesExA(pName, GetFileExInfoStandard, &data))  return FALSE;
	return !(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (data.nFileSizeLow != 0 || data.nFileSizeHigh != 0);
}

// Counts the files of a game which are not in the folder of the game. "pMissing" (100 characters)
// gets the first one.

int GameFilesMissing(int game, char *pMissing)
{
	char	name[32], dest[100];
	int		nb = 0;

	for (int i = 0; i < NBFOLDERS; i++)
	{
		if (g_folders[i].game != game)  continue;
		const char*	p = g_folders[i].pNames;
		while (NextName(p, name, sizeof(name)))
		{
			GetDest(game, g_folders[i].pFolder, name, dest);
			if (IsHere(dest))  continue;
			if (nb++ == 0 && pMissing != NULL)  strcpy(pMissing, dest);
		}
	}
	return nb;
}

int GameFilesTotal(int game)
{
	char	name[32];
	int		nb = 0;

	for (int i = 0; i < NBFOLDERS; i++)
	{
		if (g_folders[i].game != game)  continue;
		const char*	p = g_folders[i].pNames;
		while (NextName(p, name, sizeof(name)))  nb++;
	}
	return nb;
}


/////////////////////////////////////////////////////////////////////////////
// blupi.org has the disc images packed as 7z files: one file, with the method LZMA. This reads
// only this kind of 7z file.

static DWORD GetCrc(const BYTE *p, DWORD size, DWORD crc = 0)
{
	static DWORD	table[256];
	static BOOL		bTable = FALSE;

	if (!bTable)
	{
		for (DWORD i = 0; i < 256; i++)
		{
			DWORD	c = i;
			for (int j = 0; j < 8; j++)  c = (c >> 1) ^ ((c & 1) ? 0xEDB88320 : 0);
			table[i] = c;
		}
		bTable = TRUE;
	}
	crc = ~crc;
	while (size-- != 0)  crc = (crc >> 8) ^ table[(BYTE)(crc ^ *p++)];
	return ~crc;
}

struct Packed
{
	DWORD	pos, size;		// packed data in the file
	DWORD	imageSize;		// unpacked
	DWORD	crc;			// of the image
	BOOL	bCrc;
	BYTE	props[5];		// settings of LZMA
};

// The table at the end of a 7z file.

struct Header
{
	const BYTE*	p;
	DWORD		pos, size;
	BOOL		bError;

	BYTE Byte()
	{
		if (pos >= size)  { bError = TRUE;  return 0; }
		return p[pos++];
	}
	DWORD Dword()
	{
		DWORD	v = Byte();
		v |= Byte() << 8;
		v |= Byte() << 16;
		return v | (Byte() << 24);
	}
	DWORD Number()		// 1 to 9 bytes; too big: error
	{
		BYTE				first = Byte(), mask = 0x80;
		unsigned __int64	v = 0;

		for (int i = 0; i < 8; i++)
		{
			if ((first & mask) == 0)
			{
				v |= (unsigned __int64)(first & (mask - 1)) << (8 * i);
				break;
			}
			v |= (unsigned __int64)Byte() << (8 * i);
			mask >>= 1;
		}
		if (v > 0x7FFFFFFF)  { bError = TRUE;  return 0; }
		return (DWORD)v;
	}
	void Skip(DWORD nb)
	{
		if (nb > size - pos)  bError = TRUE;
		else  pos += nb;
	}
	BOOL Is(BYTE v)		// this must follow
	{
		if (Byte() != v)  bError = TRUE;
		return !bError;
	}
};

// Reads the CRC of the only file.

static void ReadCrc(Header &h, Packed &packed)
{
	if (h.Byte() != 1)  { h.bError = TRUE;  return; }	// all are there
	packed.crc = h.Dword();
	packed.bCrc = TRUE;
}

static BOOL ReadHeader(Header &h, Packed &packed)
{
	BYTE	type;
	DWORD	nb;

	memset(&packed, 0, sizeof(packed));
	if (!h.Is(0x01) || !h.Is(0x04) || !h.Is(0x06))  return FALSE;
	packed.pos = h.Number();
	if (h.Number() != 1 || !h.Is(0x09))  return FALSE;	// one block of data
	packed.size = h.Number();
	type = h.Byte();
	if (type == 0x0A)  { if (h.Byte() != 1)  return FALSE;  h.Dword();  type = h.Byte(); }
	if (type != 0)  return FALSE;

	if (!h.Is(0x07) || !h.Is(0x0B) || !h.Is(1) || !h.Is(0))  return FALSE;
	if (!h.Is(1) || !h.Is(0x23) || !h.Is(3) || !h.Is(1) || !h.Is(1) || !h.Is(5))  return FALSE;	// LZMA
	for (int i = 0; i < 5; i++)  packed.props[i] = h.Byte();
	if (!h.Is(0x0C))  return FALSE;
	packed.imageSize = h.Number();
	type = h.Byte();
	if (type == 0x0A)  { ReadCrc(h, packed);  type = h.Byte(); }
	if (type != 0 || h.bError)  return FALSE;

	type = h.Byte();
	if (type == 0x08)
	{
		type = h.Byte();
		if (type == 0x0D)  { if (!h.Is(1))  return FALSE;  type = h.Byte(); }
		if (type == 0x0A)  { ReadCrc(h, packed);  type = h.Byte(); }
		if (type != 0)  return FALSE;
		type = h.Byte();
	}
	if (type != 0)  return FALSE;

	if (!h.Is(0x05) || !h.Is(1))  return FALSE;		// one file
	while (!h.bError && (type = h.Byte()) != 0)
	{
		nb = h.Number();
		h.Skip(nb);
	}
	return !h.bError && packed.size > 5 && packed.imageSize > 0;
}

// Reads the packed data, piece by piece.

struct PackedData
{
	HANDLE	hFile;
	DWORD	rest;			// still in the file
	BYTE	buffer[65536];
	DWORD	pos, size;
	BOOL	bError;

	BYTE Byte()
	{
		if (pos == size)
		{
			DWORD	nb = 0;
			pos = size = 0;
			if (rest != 0 && !bError &&
				(!ReadFile(hFile, buffer, min(rest, sizeof(buffer)), &nb, NULL) || nb == 0))  bError = TRUE;
			if (nb == 0)  { bError = TRUE;  return 0; }
			size = nb;
			rest -= nb;
		}
		return buffer[pos++];
	}
};

// LZMA. The unpacked data is itself the dictionary.

#define LZ_STATES	12
#define LZ_POS		16
#define LZ_ALIGN	16
#define LZ_LITERAL	0x300

typedef WORD PROB;

struct LzLength
{
	PROB	choice, choice2;
	PROB	low[LZ_POS][8], mid[LZ_POS][8], high[256];
};

struct Lzma
{
	PackedData	in;
	DWORD		range, code;
	PROB		isMatch[LZ_STATES][LZ_POS], isRep[LZ_STATES], isRep0[LZ_STATES], isRep1[LZ_STATES], isRep2[LZ_STATES];
	PROB		isRep0Long[LZ_STATES][LZ_POS];
	PROB		slot[4][64], special[128], align[LZ_ALIGN];
	LzLength	length, repLength;
	PROB*		pLiteral;

	int Bit(PROB &prob)
	{
		DWORD	bound = (range >> 11) * prob;
		int		bit;

		if (code < bound)
		{
			range = bound;
			prob += (2048 - prob) >> 5;
			bit = 0;
		}
		else
		{
			range -= bound;
			code -= bound;
			prob -= prob >> 5;
			bit = 1;
		}
		if (range < (1 << 24))
		{
			range <<= 8;
			code = (code << 8) | in.Byte();
		}
		return bit;
	}
	DWORD Direct(int nb)
	{
		DWORD	v = 0;
		while (nb-- > 0)
		{
			range >>= 1;
			DWORD	bit = (code >= range);
			if (bit)  code -= range;
			v = (v << 1) | bit;
			if (range < (1 << 24))
			{
				range <<= 8;
				code = (code << 8) | in.Byte();
			}
		}
		return v;
	}
	DWORD Tree(PROB *pProb, int nb)
	{
		DWORD	m = 1;
		for (int i = 0; i < nb; i++)  m = (m << 1) | Bit(pProb[m]);
		return m - (1 << nb);
	}
	DWORD Reverse(PROB *pProb, int nb)
	{
		DWORD	m = 1, v = 0;
		for (int i = 0; i < nb; i++)
		{
			int		bit = Bit(pProb[m]);
			m = (m << 1) | bit;
			v |= bit << i;
		}
		return v;
	}
	DWORD Length(LzLength &l, DWORD posState)
	{
		if (Bit(l.choice) == 0)  return Tree(l.low[posState], 3);
		if (Bit(l.choice2) == 0)  return 8 + Tree(l.mid[posState], 3);
		return 16 + Tree(l.high, 8);
	}
};

static void InitProbs(void *pProb, DWORD size)
{
	for (DWORD i = 0; i < size / sizeof(PROB); i++)  ((PROB*)pProb)[i] = 1024;
}

// Unpacks "max" bytes of the image, or all of it.

static int UnpackLzma(Lzma *z, const Packed &packed, BYTE *pOut, DWORD max, SetupProgress *pProgress)
{
	int		lc = packed.props[0] % 9, lp = packed.props[0] / 9 % 5, pb = packed.props[0] / 45;
	DWORD	dict = packed.props[1] | (packed.props[2] << 8) | (packed.props[3] << 16) | (packed.props[4] << 24);
	DWORD	rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0;
	DWORD	state = 0, pos = 0, tick = 0;

	InitProbs(z->isMatch, (DWORD)((BYTE*)&z->pLiteral - (BYTE*)z->isMatch));
	InitProbs(z->pLiteral, (LZ_LITERAL << (lc + lp)) * sizeof(PROB));
	if (z->in.Byte() != 0)  return SETUP_DAMAGED;
	z->range = 0xFFFFFFFF;
	z->code = 0;
	for (int i = 0; i < 4; i++)  z->code = (z->code << 8) | z->in.Byte();
	if (dict < 4096)  dict = 4096;

	while (pos < max)
	{
		if (pos >= tick)
		{
			if (z->in.bError)  return SETUP_DAMAGED;
			if (pProgress != NULL)
			{
				if (pProgress->bCancel)  return SETUP_CANCEL;
				InterlockedExchangeAdd(&pProgress->done, (tick != 0) ? 256 : 0);
			}
			tick += 256 * 1024;
		}

		DWORD	posState = pos & ((1 << pb) - 1);
		if (z->Bit(z->isMatch[state][posState]) == 0)
		{
			DWORD	prev = (pos == 0) ? 0 : pOut[pos - 1];
			DWORD	ctx = ((pos & ((1 << lp) - 1)) << lc) + (prev >> (8 - lc));
			PROB*	pProb = z->pLiteral + LZ_LITERAL * ctx;
			DWORD	symbol = 1;

			if (state >= 7)		// after a repetition: compares with the byte which follows it
			{
				DWORD	match = pOut[pos - rep0 - 1];
				do
				{
					DWORD	matchBit = (match >> 7) & 1;
					match <<= 1;
					DWORD	bit = z->Bit(pProb[((1 + matchBit) << 8) + symbol]);
					symbol = (symbol << 1) | bit;
					if (matchBit != bit)  break;
				}
				while (symbol < 0x100);
			}
			while (symbol < 0x100)  symbol = (symbol << 1) | z->Bit(pProb[symbol]);
			pOut[pos++] = (BYTE)symbol;
			state = (state < 4) ? 0 : (state < 10) ? state - 3 : state - 6;
			continue;
		}

		DWORD	len;
		if (z->Bit(z->isRep[state]) != 0)
		{
			if (pos == 0)  return SETUP_DAMAGED;
			if (z->Bit(z->isRep0[state]) == 0)
			{
				if (z->Bit(z->isRep0Long[state][posState]) == 0)
				{
					if (rep0 >= pos)  return SETUP_DAMAGED;
					pOut[pos] = pOut[pos - rep0 - 1];
					pos++;
					state = (state < 7) ? 9 : 11;
					continue;
				}
			}
			else
			{
				DWORD	dist;
				if (z->Bit(z->isRep1[state]) == 0)
				{
					dist = rep1;
				}
				else
				{
					if (z->Bit(z->isRep2[state]) == 0)
					{
						dist = rep2;
					}
					else
					{
						dist = rep3;
						rep3 = rep2;
					}
					rep2 = rep1;
				}
				rep1 = rep0;
				rep0 = dist;
			}
			len = z->Length(z->repLength, posState);
			state = (state < 7) ? 8 : 11;
		}
		else
		{
			rep3 = rep2;
			rep2 = rep1;
			rep1 = rep0;
			len = z->Length(z->length, posState);
			state = (state < 7) ? 7 : 10;

			DWORD	slot = z->Tree(z->slot[min(len, 3)], 6);
			if (slot < 4)
			{
				rep0 = slot;
			}
			else
			{
				int		nb = (int)(slot >> 1) - 1;
				rep0 = (2 | (slot & 1)) << nb;
				if (slot < 14)
				{
					rep0 += z->Reverse(z->special + rep0 - slot, nb);
				}
				else
				{
					rep0 += z->Direct(nb - 4) << 4;
					rep0 += z->Reverse(z->align, 4);
				}
			}
			if (rep0 == 0xFFFFFFFF)  return SETUP_DAMAGED;	// end, but too early
		}

		if (rep0 >= pos || rep0 >= dict)  return SETUP_DAMAGED;
		len = min(len + 2, max - pos);
		for (; len > 0; len--, pos++)  pOut[pos] = pOut[pos - rep0 - 1];
	}
	return z->in.bError ? SETUP_DAMAGED : SETUP_OK;
}


/////////////////////////////////////////////////////////////////////////////
// A place with the files of a game.

CGameSource::CGameSource()
{
	m_path[0] = 0;
	m_bFolder = FALSE;
	m_hFile = INVALID_HANDLE_VALUE;
	m_sector = BLOCK;
	m_header = 0;
	m_pPacked = NULL;
	m_pImage = NULL;
	m_imageSize = 0;
	m_pFiles = NULL;
	m_nbFiles = m_maxFiles = 0;
}

CGameSource::~CGameSource()
{
	if (m_hFile != INVALID_HANDLE_VALUE)  CloseHandle(m_hFile);
	free(m_pPacked);
	free(m_pImage);
	free(m_pFiles);
}

// Opens a disc image, a download of blupi.org or a folder. Only for a new object.

int CGameSource::Open(const WCHAR *path)
{
	DWORD	attr;

	if (wcslen(path) >= sizeof(m_path) / sizeof(m_path[0]) - 60)  return SETUP_NOREAD;
	wcscpy(m_path, path);
	attr = GetFileAttributesW(path);
	if (attr == INVALID_FILE_ATTRIBUTES)  return SETUP_NOREAD;
	if (attr & FILE_ATTRIBUTE_DIRECTORY)
	{
		m_bFolder = TRUE;
		return GetGame() < 0 ? SETUP_NOGAME : SETUP_OK;
	}

	m_hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (m_hFile == INVALID_HANDLE_VALUE)  return SETUP_NOREAD;

	int		err = OpenImage();
	if (err != SETUP_OK)  return err;
	return GetGame() < 0 ? SETUP_NOGAME : SETUP_OK;
}

int CGameSource::OpenImage()
{
	static const BYTE	sign7z[6] = { '7', 'z', 0xBC, 0xAF, 0x27, 0x1C };
	static const BYTE	sync[12] = { 0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0 };
	BYTE			start[32];
	LARGE_INTEGER	size;
	DWORD			nb;
	int				err;

	if (!GetFileSizeEx(m_hFile, &size) || !ReadFile(m_hFile, start, sizeof(start), &nb, NULL))  return SETUP_NOREAD;
	if (nb != sizeof(start) || size.QuadPart > MAXIMAGE)  return SETUP_NOGAME;

	if (memcmp(start, sign7z, 6) != 0)
	{
		if (memcmp(start, sync, 12) == 0)	// copy with all the bytes of the disc
		{
			m_sector = 2352;
			m_header = (start[15] == 2) ? 24 : 16;
		}
		return ReadImage();
	}

	// A 7z file: reads its table.
	DWORD	pos = *(DWORD*)(start + 12), lg = *(DWORD*)(start + 20);
	if (GetCrc(start + 12, 20) != *(DWORD*)(start + 8))  return SETUP_DAMAGED;
	if (*(DWORD*)(start + 16) != 0 || *(DWORD*)(start + 24) != 0 || lg == 0 || lg > 1024 * 1024)  return SETUP_ARCHIVE;
	if (32 + (__int64)pos + lg > size.QuadPart)  return SETUP_DAMAGED;	// not all of the file is here

	BYTE*	pHeader = (BYTE*)malloc(lg);
	m_pPacked = (Packed*)malloc(sizeof(Packed));
	if (pHeader == NULL || m_pPacked == NULL)  { free(pHeader);  return SETUP_MEMORY; }
	Header	h = { pHeader, 0, lg, FALSE };
	if (SetFilePointer(m_hFile, 32 + pos, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
		!ReadFile(m_hFile, pHeader, lg, &nb, NULL) || nb != lg)  err = SETUP_NOREAD;
	else if (GetCrc(pHeader, lg) != *(DWORD*)(start + 28))  err = SETUP_DAMAGED;
	else if (!ReadHeader(h, *m_pPacked))  err = SETUP_ARCHIVE;
	else if (m_pPacked->imageSize > MAXIMAGE || m_pPacked->props[0] >= 225)  err = SETUP_ARCHIVE;
	else if (m_pPacked->pos > pos || m_pPacked->size > pos - m_pPacked->pos)  err = SETUP_DAMAGED;
	else  err = SETUP_OK;
	free(pHeader);
	if (err != SETUP_OK)  return err;

	// The start is enough to see what it is.
	err = Unpack(QUICKLOOK, NULL);
	if (err != SETUP_OK)  return err;
	err = ReadImage();
	return (err == SETUP_DAMAGED) ? SETUP_NOGAME : err;		// folders somewhere else: another disc
}

// Unpacks the image into the memory.

int CGameSource::Unpack(DWORD max, SetupProgress *pProgress)
{
	int		lcp = m_pPacked->props[0] % 9 + m_pPacked->props[0] / 9 % 5;
	int		err = SETUP_MEMORY;

	max = min(max, m_pPacked->imageSize);
	free(m_pImage);
	m_imageSize = 0;
	m_pImage = (BYTE*)malloc(max);
	Lzma*	z = (Lzma*)malloc(sizeof(Lzma));
	PROB*	pLiteral = (PROB*)malloc((LZ_LITERAL << lcp) * sizeof(PROB));
	if (m_pImage != NULL && z != NULL && pLiteral != NULL)
	{
		z->pLiteral = pLiteral;
		z->in.hFile = m_hFile;
		z->in.rest = m_pPacked->size;
		z->in.pos = z->in.size = 0;
		z->in.bError = FALSE;
		if (SetFilePointer(m_hFile, 32 + m_pPacked->pos, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER)
		{
			err = SETUP_NOREAD;
		}
		else
		{
			err = UnpackLzma(z, *m_pPacked, m_pImage, max, pProgress);
		}
		if (err == SETUP_OK && max == m_pPacked->imageSize && m_pPacked->bCrc &&
			GetCrc(m_pImage, max) != m_pPacked->crc)  err = SETUP_DAMAGED;
		if (err == SETUP_OK)  m_imageSize = max;
	}
	free(pLiteral);
	free(z);
	return err;
}

// Reads a part of the disc.

BOOL CGameSource::Read(DWORD block, DWORD pos, void *pData, DWORD size)
{
	BYTE*	p = (BYTE*)pData;

	if (m_pPacked != NULL)
	{
		unsigned __int64	start = (unsigned __int64)block * BLOCK + pos;
		if (start > m_imageSize || size > m_imageSize - start)  return FALSE;
		memcpy(p, m_pImage + start, size);
		return TRUE;
	}

	block += pos / BLOCK;
	pos %= BLOCK;
	while (size > 0)
	{
		DWORD	part = (m_sector == BLOCK) ? size : min(size, BLOCK - pos), nb;
		LARGE_INTEGER	offset;
		offset.QuadPart = (__int64)block * m_sector + m_header + pos;
		if (!SetFilePointerEx(m_hFile, offset, NULL, FILE_BEGIN))  return FALSE;
		if (!ReadFile(m_hFile, p, part, &nb, NULL) || nb != part)  return FALSE;
		p += part;
		size -= part;
		block++;
		pos = 0;
	}
	return TRUE;
}

// Reads the folders of the disc (ISO 9660).

int CGameSource::ReadImage()
{
	BYTE	desc[BLOCK];

	if (!Read(16, 0, desc, BLOCK) || desc[0] != 1 || memcmp(desc + 1, "CD001", 5) != 0)  return SETUP_NOGAME;
	return AddDir(*(DWORD*)(desc + 158), *(DWORD*)(desc + 166), "", 0);
}

int CGameSource::AddDir(DWORD block, DWORD size, const char *pPrefix, int level)
{
	static const char*	folders[] = { "data", "image08", "image16", "sound", "english", "us", "francais", "deutsch" };
	BYTE*	pDir;
	DWORD	pos = 0;
	int		err = SETUP_OK;

	if (size == 0 || size > MAXDIR)  return SETUP_DAMAGED;
	pDir = (BYTE*)malloc(size);
	if (pDir == NULL)  return SETUP_MEMORY;
	if (!Read(block, 0, pDir, size))  { free(pDir);  return SETUP_DAMAGED; }

	while (pos < size && err == SETUP_OK)
	{
		BYTE*	p = pDir + pos;
		DWORD	lg = p[0];
		if (lg == 0)	// the rest of the block is empty
		{
			pos = (pos / BLOCK + 1) * BLOCK;
			continue;
		}
		if (lg < 34 || lg > size - pos || 33 + (DWORD)p[32] > lg)  { err = SETUP_DAMAGED;  break; }
		pos += lg;

		char	name[32];
		int		n = 0;
		for (int i = 0; i < p[32] && n < sizeof(name) - 1; i++)
		{
			char	c = p[33 + i];
			if (c == ';')  break;	// version
			if (c >= 'A' && c <= 'Z')  c += 'a' - 'A';
			name[n++] = c;
		}
		name[n] = 0;
		if (n == 0 || name[0] <= 1)  continue;		// this folder and the one above
		if (strlen(pPrefix) + n + 2 > sizeof(m_pFiles->name))  continue;

		DWORD	start = *(DWORD*)(p + 2), fileSize = *(DWORD*)(p + 10);
		if (p[25] & 2)
		{
			char	prefix[40];
			if (level >= 2)  continue;
			for (int i = 0; i < sizeof(folders) / sizeof(folders[0]); i++)
			{
				if (strcmp(name, folders[i]) != 0)  continue;
				sprintf(prefix, "%s%s\\", pPrefix, name);
				err = AddDir(start, fileSize, prefix, level + 1);
			}
			continue;
		}

		if (level == 0)  continue;
		if (m_nbFiles == m_maxFiles)
		{
			if (m_maxFiles >= MAXFILES)  { err = SETUP_DAMAGED;  break; }
			ImageFile*	pNew = (ImageFile*)realloc(m_pFiles, (m_maxFiles + 500) * sizeof(ImageFile));
			if (pNew == NULL)  { err = SETUP_MEMORY;  break; }
			m_pFiles = pNew;
			m_maxFiles += 500;
		}
		ImageFile&	file = m_pFiles[m_nbFiles++];
		sprintf(file.name, "%s%s", pPrefix, name);
		file.block = start;
		file.size = fileSize;
	}
	free(pDir);
	return err;
}

// Finds a file of a game. The sounds are in the folder of a language on the discs, and in "sound"
// when the game is installed. The folder of this program has the first game in "game1".

BOOL CGameSource::Find(int game, const char *pFolder, const char *pName, ImageFile &file, WCHAR *path)
{
	static const char*	prefixes[] = { "game1\\", "", "english\\", "us\\", "francais\\", "deutsch\\" };
	BOOL	bSound = (strcmp(pFolder, "sound") == 0);

	for (int i = (game == 0) ? 0 : 1; i < (bSound ? 6 : 2); i++)
	{
		sprintf(file.name, "%s%s\\%s", prefixes[i], pFolder, pName);
		if (m_bFolder)
		{
			WIN32_FILE_ATTRIBUTE_DATA	data;
			swprintf(path, MAX_PATH * 2, L"%s\\%S", m_path, file.name);
			if (!GetFileAttributesExW(path, GetFileExInfoStandard, &data))  continue;
			if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || data.nFileSizeHigh != 0 || data.nFileSizeLow == 0)  continue;
			file.size = data.nFileSizeLow;
			file.block = 0;
			return TRUE;
		}
		for (int j = 0; j < m_nbFiles; j++)
		{
			if (strcmp(m_pFiles[j].name, file.name) != 0 || m_pFiles[j].size == 0)  continue;
			file = m_pFiles[j];
			return TRUE;
		}
	}
	return FALSE;
}

// Counts the files of a game which are not here, and are missing in the folder of the game too.

int CGameSource::Look(int game, char *pMissing)
{
	WCHAR		path[MAX_PATH * 2];
	ImageFile	file;
	char		name[32], dest[100];
	int			nb = 0;

	for (int i = 0; i < NBFOLDERS; i++)
	{
		if (g_folders[i].game != game)  continue;
		const char*	p = g_folders[i].pNames;
		while (NextName(p, name, sizeof(name)))
		{
			if (Find(game, g_folders[i].pFolder, name, file, path))  continue;
			if (pMissing != NULL)
			{
				GetDest(game, g_folders[i].pFolder, name, dest);
				if (IsHere(dest))  continue;
				if (nb == 0)  sprintf(pMissing, "%s\\%s", g_folders[i].pFolder, name);
			}
			nb++;
		}
	}
	return nb;
}

// Tells which game it is: nearly all the names of the first game are also in the second one.

int CGameSource::GetGame()
{
	int		first = GameFilesTotal(0), second = GameFilesTotal(1);
	int		nbFirst = first - Look(0), nbSecond = second - Look(1);

	if (nbSecond == second)  return 1;
	if (nbFirst == first)  return 0;
	if (nbFirst * second > nbSecond * first)  return (nbFirst * 2 > first) ? 0 : -1;
	return (nbSecond * 2 > second) ? 1 : -1;
}

// Copies a file. The name is only given at the end: a file which is here is always a whole one.

int CGameSource::CopyOne(const ImageFile &file, const WCHAR *path, const char *pDest, SetupProgress &progress)
{
	HANDLE	hIn = INVALID_HANDLE_VALUE, hOut;
	BYTE*	pBuffer;
	char	temp[140];
	DWORD	pos, nb, code;
	int		err = SETUP_OK;

	if (m_bFolder)
	{
		hIn = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
		if (hIn == INVALID_HANDLE_VALUE)  return SETUP_NOREAD;
	}
	sprintf(temp, "%s.%u.tmp", pDest, GetCurrentProcessId());
	hOut = CreateFileA(temp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hOut == INVALID_HANDLE_VALUE)
	{
		code = GetLastError();
		if (hIn != INVALID_HANDLE_VALUE)  CloseHandle(hIn);
		SetLastError(code);
		return SETUP_WRITE;
	}
	pBuffer = (BYTE*)malloc(COPYSIZE);
	if (pBuffer == NULL)  err = SETUP_MEMORY;

	code = 0;
	for (pos = 0; pos < file.size && err == SETUP_OK; )
	{
		DWORD	part = min(file.size - pos, COPYSIZE);
		if (progress.bCancel)  { err = SETUP_CANCEL;  break; }
		if (m_bFolder)
		{
			if (!ReadFile(hIn, pBuffer, part, &nb, NULL) || nb != part)  { err = SETUP_NOREAD;  break; }
		}
		else if (!Read(file.block, pos, pBuffer, part))
		{
			err = SETUP_DAMAGED;
			break;
		}
		if (!WriteFile(hOut, pBuffer, part, &nb, NULL) || nb != part)
		{
			code = GetLastError();
			err = (code == ERROR_DISK_FULL || code == ERROR_HANDLE_DISK_FULL) ? SETUP_SPACE : SETUP_WRITE;
			break;
		}
		pos += part;
		InterlockedExchangeAdd(&progress.done, part / 1024);
	}
	free(pBuffer);
	if (hIn != INVALID_HANDLE_VALUE)  CloseHandle(hIn);
	if (!CloseHandle(hOut) && err == SETUP_OK)  err = SETUP_WRITE;

	if (err == SETUP_OK && !MoveFileExA(temp, pDest, MOVEFILE_REPLACE_EXISTING))
	{
		code = GetLastError();
		if (!IsHere(pDest))  err = SETUP_WRITE;	// otherwise: also started a second time
	}
	if (err != SETUP_OK || code != 0)  DeleteFileA(temp);
	SetLastError(code);
	return err;
}

// Copies the files of a game which are missing in the folder of the game. What is there stays.
// SETUP_WRITE: GetLastError tells the reason.

int CGameSource::Copy(int game, SetupProgress &progress)
{
	WCHAR			path[MAX_PATH * 2];
	ImageFile		file;
	char			name[32], dest[100], folder[60];
	__int64			size = 0;
	ULARGE_INTEGER	space;
	int				step, err;

	for (step = 0; step < 2; step++)	// adds the sizes, copies
	{
		for (int i = 0; i < NBFOLDERS; i++)
		{
			if (g_folders[i].game != game)  continue;
			if (step == 1)
			{
				if (game == 0 && !CreateDirectoryA("game1", NULL) && GetLastError() != ERROR_ALREADY_EXISTS)  return SETUP_WRITE;
				GetDest(game, g_folders[i].pFolder, "", folder);
				folder[strlen(folder) - 1] = 0;
				if (!CreateDirectoryA(folder, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)  return SETUP_WRITE;
			}

			const char*	p = g_folders[i].pNames;
			while (NextName(p, name, sizeof(name)))
			{
				GetDest(game, g_folders[i].pFolder, name, dest);
				if (IsHere(dest))  continue;
				if (!Find(game, g_folders[i].pFolder, name, file, path))  return SETUP_DAMAGED;
				if (step == 0)
				{
					size += file.size + 4096;
					continue;
				}
				err = CopyOne(file, path, dest, progress);
				if (err != SETUP_OK)  return err;
			}
		}

		if (step == 0)
		{
			progress.total = (LONG)(size / 1024) + (m_pPacked != NULL ? m_pPacked->imageSize / 1024 : 0);
			if (GetDiskFreeSpaceExA(NULL, &space, NULL, NULL) && (__int64)space.QuadPart < size)  return SETUP_SPACE;
			if (m_pPacked != NULL && m_imageSize != m_pPacked->imageSize)
			{
				err = Unpack(m_pPacked->imageSize, &progress);
				if (err != SETUP_OK)  return err;
			}
		}
	}

	if (m_pPacked != NULL)	// 100 MB or more: not needed any more
	{
		free(m_pImage);
		m_pImage = NULL;
		m_imageSize = 0;
	}
	return SETUP_OK;
}

// Looks for the discs in a folder: images and downloads, and images in a folder with the name of the
// game (Windows makes one when it unpacks the download). Only for the games which are needed.

static void FindIn(const WCHAR *folder, const WCHAR *pattern, CGameSource *pSource[SETUP_GAMES], const BOOL bNeed[SETUP_GAMES], int &rest)
{
	WCHAR				path[MAX_PATH * 2];
	WIN32_FIND_DATAW	data;
	HANDLE				hFind;

	if (wcslen(folder) > MAX_PATH)  return;
	swprintf(path, MAX_PATH * 2, L"%s\\%s", folder, pattern);
	hFind = FindFirstFileW(path, &data);
	if (hFind == INVALID_HANDLE_VALUE)  return;
	do
	{
		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)  continue;
		if (rest-- <= 0)  break;
		if (wcslen(folder) + wcslen(data.cFileName) + 2 > MAX_PATH * 2)  continue;
		swprintf(path, MAX_PATH * 2, L"%s\\%s", folder, data.cFileName);

		CGameSource*	p = new CGameSource;
		if (p->Open(path) == SETUP_OK)
		{
			int		game = p->GetGame();
			char	missing[100];
			if (bNeed[game] && pSource[game] == NULL && p->Look(game, missing) == 0)
			{
				pSource[game] = p;
				p = NULL;
			}
		}
		delete p;
	}
	while (FindNextFileW(hFind, &data));
	FindClose(hFind);
}

void FindGameSources(const WCHAR *folder, CGameSource *pSource[SETUP_GAMES], const BOOL bNeed[SETUP_GAMES])
{
	static const WCHAR*	patterns[] = { L"*.iso", L"*.img", L"*.bin", L"*.7z" };
	static const WCHAR*	names[] = { L"*blupi*", L"*eggbert*" };
	WCHAR				path[MAX_PATH * 2];
	WIN32_FIND_DATAW	data;
	HANDLE				hFind;
	int					rest = MAXARCHIVE;

	if (wcslen(folder) > MAX_PATH)  return;
	for (int i = 0; i < sizeof(patterns) / sizeof(patterns[0]); i++)  FindIn(folder, patterns[i], pSource, bNeed, rest);

	for (int i = 0; i < sizeof(names) / sizeof(names[0]); i++)
	{
		swprintf(path, MAX_PATH * 2, L"%s\\%s", folder, names[i]);
		hFind = FindFirstFileW(path, &data);
		if (hFind == INVALID_HANDLE_VALUE)  continue;
		do
		{
			if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))  continue;
			if (wcslen(folder) + wcslen(data.cFileName) + 2 > MAX_PATH)  continue;
			swprintf(path, MAX_PATH * 2, L"%s\\%s", folder, data.cFileName);
			FindIn(path, L"*.iso", pSource, bNeed, rest);
		}
		while (FindNextFileW(hFind, &data));
		FindClose(hFind);
	}
}
