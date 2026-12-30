// WinFont.cpp
//
// Not in the original. The music of the game was made for the instruments of Windows, which are in
// the file DRIVERS\GM.DLS of every Windows. BASS can't read this file: MakeWindowsFont makes a
// soundfont (SF2) from it, in memory. The settings are translated in the same way as in the file
// "GM.DLS.sf2" made by the program "dls_cnv", with its peculiarities, so the music sounds the same.
// Except for the banks: "dls_cnv" only counts the variations of an instrument (0, 1, 2...), and then a
// music that selects one of them (for example the bank 8 or 16) gets another one.

#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "winfont.h"

#define DLSMAXSIZE	(32*1024*1024)	// much bigger: not the instruments of Windows
#define SAMPLEGAP	32				// silence after each sample
#define MAXGEN		24				// max generators for one zone

// Data which grows.

struct Grow
{
	BYTE*	pData;
	DWORD	size, max;
	BOOL	bError;

	Grow()  { pData = NULL;  size = max = 0;  bError = FALSE; }
	~Grow() { free(pData); }

	void Add(const void *p, DWORD lg)	// p = NULL: zeros
	{
		if (size + lg > max)
		{
			DWORD	n = max * 2 + lg + 1024;
			BYTE*	pNew = (BYTE*)realloc(pData, n);
			if (pNew == NULL)  { bError = TRUE;  return; }
			pData = pNew;
			max = n;
		}
		if (p != NULL)  memcpy(pData + size, p, lg);
		else  memset(pData + size, 0, lg);
		size += lg;
	}
	void AddWord(int v)		{ WORD w = (WORD)v;  Add(&w, 2); }
	void AddDword(DWORD v)	{ Add(&v, 4); }
	void AddName(const char *pName)
	{
		char	name[20] = "";
		strncpy(name, pName, sizeof(name) - 1);
		Add(name, sizeof(name));
	}
	void AddChunk(const char *pName, const Grow &data)
	{
		Add(pName, 4);
		AddDword(data.size);
		if (data.size != 0)  Add(data.pData, data.size);
		if (data.bError)  bError = TRUE;
	}
};

// A chunk of the file of Windows: its content, without the type for a list.

struct Chunk
{
	const BYTE*	p;
	DWORD		size;

	WORD  Word(DWORD pos) const		{ return pos + 2 <= size ? *(const WORD*)(p + pos) : 0; }
	DWORD Dword(DWORD pos) const	{ return pos + 4 <= size ? *(const DWORD*)(p + pos) : 0; }

	// Takes the next chunk, from the position "pos".
	BOOL Next(DWORD &pos, char *pName, Chunk &sub) const
	{
		if (pos + 8 > size || pos + 8 < pos)  return FALSE;
		DWORD	lg = Dword(pos + 4);
		if (lg > size - pos - 8)  return FALSE;
		sub.p = p + pos + 8;
		sub.size = lg;
		memcpy(pName, p + pos, 4);
		if ((memcmp(pName, "LIST", 4) == 0 || memcmp(pName, "RIFF", 4) == 0) && lg >= 4)
		{
			memcpy(pName, sub.p, 4);
			sub.p += 4;
			sub.size -= 4;
		}
		pos += 8 + lg + (lg & 1);
		return TRUE;
	}

	BOOL Find(const char *pName, Chunk &sub) const
	{
		DWORD	pos = 0;
		char	name[4];

		while (Next(pos, name, sub))  if (memcmp(name, pName, 4) == 0)  return TRUE;
		sub.p = NULL;
		sub.size = 0;
		return FALSE;
	}
};

// The generators of a zone.

struct Zone
{
	int		nb;
	WORD	gen[MAXGEN];
	int		value[MAXGEN];

	Zone()  { nb = 0; }

	void Set(int g, int v)	// in the order of their numbers
	{
		int		i = 0;

		while (i < nb && gen[i] < g)  i++;
		if (i == nb || gen[i] != g)
		{
			if (nb == MAXGEN)  return;
			memmove(gen + i + 1, gen + i, (nb - i) * sizeof(gen[0]));
			memmove(value + i + 1, value + i, (nb - i) * sizeof(value[0]));
			gen[i] = (WORD)g;
			nb++;
		}
		value[i] = v;
	}
	void Write(Grow &bag, Grow &igen, int first, int firstValue, int last, int lastValue)
	{
		bag.AddWord(igen.size / 4);
		bag.AddWord(0);
		if (first >= 0)  { igen.AddWord(first);  igen.AddWord(firstValue); }
		for (int i = 0; i < nb; i++)  { igen.AddWord(gen[i]);  igen.AddWord(value[i]); }
		if (last >= 0)  { igen.AddWord(last);  igen.AddWord(lastValue); }
	}
};

static int Round(double v)
{
	return (int)floor(v + 0.5);
}

static int Time(double v)	// in 1/1200 of an octave: 0 = 1 second
{
	return v < -12000 ? -12000 : Round(v);
}

static int Sustain(double v)	// from 1/1000 of the volume to 1/10 dB
{
	if (v >= 1000)  return 0;
	if (v <= 0)  return 1440;
	return min(Round(-200 * log10(v / 1000)), 1440);
}

// Translates the settings of an instrument or of a region.

static void AddSettings(Zone &zone, const Chunk &from)
{
	static const char	names[2][5] = { "lart", "lar2" };
	Chunk	list, art;
	DWORD	pos, i;
	char	name[4];

	for (int n = 0; n < 2; n++)
	{
		if (!from.Find(names[n], list))  continue;
		pos = 0;
		while (list.Next(pos, name, art))
		{
			DWORD	start = art.Dword(0);
			DWORD	nb = art.Dword(4);
			if (start > art.size || nb > (art.size - start) / 12)  continue;

			for (i = 0; i < nb; i++)
			{
				DWORD	c = start + i * 12;
				double	v = (int)art.Dword(c + 8) / 65536.0;

				if (art.Word(c + 2) != 0)  continue;	// with a controller: standard
				switch (MAKELONG(art.Word(c + 4), art.Word(c)))
				{
				// always
				case MAKELONG(0x004, 0):  zone.Set(17, (int)v);  break;		// pan
				case MAKELONG(0x104, 0):  zone.Set(22, Round(v));  break;	// LFO: frequency
				case MAKELONG(0x105, 0):  zone.Set(21, Time(v));  break;	// LFO: delay
				case MAKELONG(0x206, 0):  zone.Set(34, Time(v));  break;	// volume: attack
				case MAKELONG(0x207, 0):  zone.Set(36, Time(v / 2));  break;	// decay, like dls_cnv
				case MAKELONG(0x209, 0):  zone.Set(38, Time(v));  break;	// release
				case MAKELONG(0x20A, 0):  zone.Set(37, Sustain(v));  break;	// sustain
				case MAKELONG(0x30A, 0):  zone.Set(26, Time(v));  break;	// pitch: attack
				case MAKELONG(0x30B, 0):  zone.Set(28, Time(v));  break;	// decay
				case MAKELONG(0x30D, 0):  zone.Set(30, Time(v));  break;	// release
				case MAKELONG(0x30E, 0):  zone.Set(29, Sustain(v));  break;	// sustain
				// from the LFO
				case MAKELONG(0x003, 1):  zone.Set(5, (int)v);  break;		// to the pitch
				case MAKELONG(0x001, 1):  zone.Set(13, (int)v);  break;		// to the volume
				// from the key
				case MAKELONG(0x207, 3):  zone.Set(40, (int)(-v / 128));  break;	// to the decays
				case MAKELONG(0x30B, 3):  zone.Set(32, (int)(-v / 128));  break;
				// from the second envelope
				case MAKELONG(0x003, 5):  zone.Set(7, (int)v);  break;		// to the pitch
				}
			}
		}
	}
}

static void GetName(const Chunk &from, char *pName, int lg)
{
	Chunk	info, text;

	memset(pName, 0, lg);
	if (from.Find("INFO", info) && info.Find("INAM", text))
	{
		memcpy(pName, text.p, min(text.size, (DWORD)lg - 1));
	}
}

// Makes the soundfont from the data of GM.DLS. Returns NULL if this is not possible.

static BYTE* MakeFont(const BYTE *pDls, DWORD dlsSize, DWORD &size)
{
	Chunk	file = { pDls, dlsSize }, dls, list, item;
	Grow	smpl, shdr, phdr, pbag, pgen, inst, ibag, igen, zero, out;
	Grow	keys;				// key of each sample
	DWORD	pos, nbSample = 0, nbInst = 0;
	char	name[4], text[24];

	pos = 0;
	if (!file.Next(pos, name, dls) || memcmp(name, "DLS ", 4) != 0)  return NULL;

	// The samples.
	if (!dls.Find("wvpl", list))  return NULL;
	for (pos = 0; list.Next(pos, name, item); nbSample++)
	{
		Chunk	fmt, wsmp, data;
		DWORD	start = smpl.size / 2, nb, loopStart = 0, loopEnd = 0;

		// Only 16 bits mono. They are numbered in the order of the file.
		if (!item.Find("fmt ", fmt) || !item.Find("wsmp", wsmp) || !item.Find("data", data))  return NULL;
		if (fmt.Word(0) != 1 || fmt.Word(2) != 1 || fmt.Word(14) != 16)  return NULL;
		nb = data.size / 2;
		if (wsmp.Dword(16) != 0)
		{
			DWORD	loop = wsmp.Dword(0);
			loopStart = wsmp.Dword(loop + 8);
			loopEnd = loopStart + wsmp.Dword(loop + 12);
			if (loopStart > nb || loopEnd > nb || loopEnd < loopStart)  loopStart = loopEnd = 0;
		}
		smpl.Add(data.p, nb * 2);
		smpl.Add(NULL, SAMPLEGAP * 2);

		GetName(item, text, sizeof(text));
		shdr.AddName(text);
		shdr.AddDword(start);
		shdr.AddDword(start + nb);
		shdr.AddDword(start + loopStart);
		shdr.AddDword(start + loopEnd);
		shdr.AddDword(fmt.Dword(4));
		BYTE	tune[2] = { (BYTE)wsmp.Word(4), (BYTE)max(-128, min((short)wsmp.Word(6), 127)) };
		shdr.Add(tune, 2);
		shdr.AddWord(0);
		shdr.AddWord(1);
		keys.AddWord(wsmp.Word(4));
	}
	shdr.AddName("EOS");
	shdr.Add(NULL, 26);

	// The instruments.
	if (!dls.Find("lins", list))  return NULL;
	for (pos = 0; list.Next(pos, name, item); )
	{
		Chunk	insh, regions, region;
		Zone	global;
		DWORD	p = 0;

		if (memcmp(name, "ins ", 4) != 0)  continue;
		if (!item.Find("insh", insh) || !item.Find("lrgn", regions))  return NULL;
		BOOL	bDrum = (insh.Dword(4) & 0x80000000) != 0;
		int		program = insh.Dword(8) & 0x7F;
		int		bank = (insh.Dword(4) >> 8) & 0x7F;		// what a file selects with the controller 0

		GetName(item, text, sizeof(text));
		phdr.AddName(text);
		phdr.AddWord(program);
		phdr.AddWord(bDrum ? 128 : bank);
		phdr.AddWord(nbInst);
		phdr.Add(NULL, 12);
		pbag.AddWord(nbInst);
		pbag.AddWord(0);
		pgen.AddWord(41);
		pgen.AddWord(nbInst);
		inst.AddName(text);
		inst.AddWord(ibag.size / 4);
		nbInst++;

		AddSettings(global, item);
		if (global.nb != 0)  global.Write(ibag, igen, -1, 0, -1, 0);

		while (regions.Next(p, name, region))
		{
			Chunk	rgnh, wsmp, wlnk;
			Zone	zone;
			DWORD	sample, keyRange;

			if (!region.Find("rgnh", rgnh) || !region.Find("wsmp", wsmp) || !region.Find("wlnk", wlnk))  return NULL;
			sample = wlnk.Dword(8);
			if (sample >= nbSample)  return NULL;
			keyRange = rgnh.Word(0) | (rgnh.Word(2) << 8);

			AddSettings(zone, region);
			int		gain = (int)wsmp.Dword(8) / 655360;
			if (gain != 0)  zone.Set(48, gain);		// in dB instead of 1/10 dB, like dls_cnv
			zone.Set(54, wsmp.Dword(16) != 0 ? 1 : 0);
			if (wsmp.Word(4) != ((WORD*)keys.pData)[sample])  zone.Set(58, wsmp.Word(4));
			zone.Write(ibag, igen, keyRange == 0x7F00 ? -1 : 43, keyRange, 53, sample);
		}
	}
	if (nbInst == 0 || nbSample == 0 || igen.size / 4 > 0xFFFF || ibag.size / 4 > 0xFFFF)  return NULL;

	// The ends of the tables.
	phdr.AddName("EOP");
	phdr.AddWord(0);
	phdr.AddWord(0);
	phdr.AddWord(nbInst);
	phdr.Add(NULL, 12);
	pbag.AddWord(nbInst);
	pbag.AddWord(0);
	pgen.AddDword(0);
	inst.AddName("EOI");
	inst.AddWord(ibag.size / 4);
	ibag.AddWord(igen.size / 4);
	ibag.AddWord(0);
	igen.AddDword(0);
	zero.Add(NULL, 10);

	// The file.
	static const BYTE	version[4] = { 2, 0, 1, 0 };
	Grow	info, sdta, pdta, all;
	info.Add("INFOifil\4\0\0", 12);
	info.Add(version, 4);
	info.Add("INAM\10\0\0\0Windows", 16);
	sdta.Add("sdta", 4);
	sdta.AddChunk("smpl", smpl);
	pdta.Add("pdta", 4);
	pdta.AddChunk("phdr", phdr);
	pdta.AddChunk("pbag", pbag);
	pdta.AddChunk("pmod", zero);
	pdta.AddChunk("pgen", pgen);
	pdta.AddChunk("inst", inst);
	pdta.AddChunk("ibag", ibag);
	pdta.AddChunk("imod", zero);
	pdta.AddChunk("igen", igen);
	pdta.AddChunk("shdr", shdr);
	all.Add("sfbk", 4);
	all.AddChunk("LIST", info);
	all.AddChunk("LIST", sdta);
	all.AddChunk("LIST", pdta);
	out.AddChunk("RIFF", all);
	if (out.bError || keys.bError)  return NULL;

	size = out.size;
	BYTE*	pFont = out.pData;
	out.pData = NULL;	// now to the caller
	return pFont;
}

// Reads the instruments of this Windows and makes the soundfont, to be freed with free().
// Returns NULL if this Windows has no such file.

BYTE* MakeWindowsFont(DWORD &size)
{
	WCHAR	path[MAX_PATH + 20];
	BYTE*	pFont = NULL;
	UINT	lg;

	lg = GetSystemDirectoryW(path, MAX_PATH);
	if (lg == 0 || lg >= MAX_PATH)  return NULL;
	wcscat(path, L"\\drivers\\gm.dls");

	HANDLE	hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (hFile == INVALID_HANDLE_VALUE)  return NULL;

	DWORD	dlsSize = GetFileSize(hFile, NULL), nb;
	if (dlsSize != INVALID_FILE_SIZE && dlsSize <= DLSMAXSIZE)
	{
		BYTE*	pDls = (BYTE*)malloc(dlsSize + 1);
		if (pDls != NULL)
		{
			if (ReadFile(hFile, pDls, dlsSize, &nb, NULL) && nb == dlsSize)  pFont = MakeFont(pDls, dlsSize, size);
			free(pDls);
		}
	}
	CloseHandle(hFile);
	return pFont;
}
