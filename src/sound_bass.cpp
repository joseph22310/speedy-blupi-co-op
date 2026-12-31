// sound.cpp
//

#include "def.h"

#if USE_BASS && !LEGACY_CODE
#include <dsound.h>
#include <math.h>
#include <stdio.h>
#include "sound.h"
#include "misc.h"
#include "resource.h"
#include "tune.h"
#include "bass.h"
#include "bassmidi.h"
#include "videofile.h"
#include "videosound.h"
#include "winfont.h"

/////////////////////////////////////////////////////////////////////////////

// The following macro are used for proper error handling for DirectSound.
#define TRY_DS(exp) { { HRESULT rval = exp; if (rval != DS_OK) { TraceErrorDS(rval, __FILE__, __LINE__); return FALSE; } } }

static const float table[21] =
{
	(float)0x00000000 / 0xFFFFFFFF,
	(float)0x11111111 / 0xFFFFFFFF,
	(float)0x22222222 / 0xFFFFFFFF,
	(float)0x33333333 / 0xFFFFFFFF,
	(float)0x44444444 / 0xFFFFFFFF,
	(float)0x55555555 / 0xFFFFFFFF,
	(float)0x66666666 / 0xFFFFFFFF,
	(float)0x77777777 / 0xFFFFFFFF,
	(float)0x88888888 / 0xFFFFFFFF,
	(float)0x99999999 / 0xFFFFFFFF,
	(float)0xAAAAAAAA / 0xFFFFFFFF,
	(float)0xBBBBBBBB / 0xFFFFFFFF,
	(float)0xCCCCCCCC / 0xFFFFFFFF,
	(float)0xDDDDDDDD / 0xFFFFFFFF,
	(float)0xEEEEEEEE / 0xFFFFFFFF,
	(float)0xF222F222 / 0xFFFFFFFF,
	(float)0xF555F555 / 0xFFFFFFFF,
	(float)0xF777F777 / 0xFFFFFFFF,
	(float)0xFAAAFAAA / 0xFFFFFFFF,
	(float)0xFDDDFDDD / 0xFFFFFFFF,
	(float)0xFFFFFFFF / 0xFFFFFFFF,
};


struct WaveHeader
{
	BYTE        RIFF[4];          // "RIFF"
	DWORD       dwSize;           // Size of data to follow
	BYTE        WAVE[4];          // "WAVE"
	BYTE        fmt_[4];          // "fmt "
	DWORD       dw16;             // 16
	WORD        wOne_0;           // 1
	WORD        wChnls;           // Number of Channels
	DWORD       dwSRate;          // Sample Rate
	DWORD       BytesPerSec;      // Sample Rate
	WORD        wBlkAlign;        // 1
	WORD        BitsPerSample;    // Sample size
	BYTE        DATA[4];          // "DATA"
	DWORD       dwDSize;          // Number of Samples
};




// Creates a DirectSound buffer.

BOOL CSound::CreateSoundBuffer(int dwBuf, DWORD dwBufSize, DWORD dwFreq, DWORD dwBitsPerSample, DWORD dwBlkAlign, BOOL bStereo)
{
	PCMWAVEFORMAT	pcmwf;
	DSBUFFERDESC	dsbdesc;

	// Set up wave format structure.
	memset(&pcmwf, 0, sizeof(PCMWAVEFORMAT));
	pcmwf.wf.wFormatTag = WAVE_FORMAT_PCM;
	pcmwf.wf.nChannels = bStereo ? 2 : 1;
	pcmwf.wf.nSamplesPerSec = dwFreq;
	pcmwf.wf.nBlockAlign = (WORD)dwBlkAlign;
	pcmwf.wf.nAvgBytesPerSec = pcmwf.wf.nSamplesPerSec * pcmwf.wf.nBlockAlign;
	pcmwf.wBitsPerSample = (WORD)dwBitsPerSample;

	// Set up DSBUFFERDESC structure.
	memset(&dsbdesc, 0, sizeof(DSBUFFERDESC));  // Zero it out. 
	dsbdesc.dwSize = sizeof(DSBUFFERDESC);
	dsbdesc.dwFlags = DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME;
	dsbdesc.dwBufferBytes = dwBufSize;
	dsbdesc.lpwfxFormat = (LPWAVEFORMATEX)&pcmwf;

	TRY_DS(m_lpDS->CreateSoundBuffer(&dsbdesc, &m_lpDSB[dwBuf], NULL), 63)
		return TRUE;
}

// Reads in data from a wave file.

BOOL CSound::ReadData(LPDIRECTSOUNDBUFFER lpDSB, FILE* pFile, DWORD dwSize, DWORD dwPos)
{
	// Seek to correct position in file (if necessary)
	if (dwPos != 0xffffffff)
	{
		if (fseek(pFile, dwPos, SEEK_SET) != 0)
		{
			return FALSE;
		}
	}

	// Lock data in buffer for writing
	LPVOID	pData1;
	DWORD	dwData1Size;
	LPVOID	pData2;
	DWORD	dwData2Size;
	HRESULT	rval;

	rval = lpDSB->Lock(0, dwSize, &pData1, &dwData1Size, &pData2, &dwData2Size, DSBLOCK_FROMWRITECURSOR);
	if (rval != DS_OK)
	{
		return FALSE;
	}

	// Read in first chunk of data
	if (dwData1Size > 0)
	{
		if (fread(pData1, dwData1Size, 1, pFile) != 1)
		{
			char holder[256];
			wsprintfA(holder, "Data1 : %d, dwdata: %d, pFile: %d", pData1, dwData1Size, pFile);
			OutputDebug(holder);
			return FALSE;
		}
	}

	// read in second chunk if necessary
	if (dwData2Size > 0)
	{
		if (fread(pData2, dwData2Size, 1, pFile) != 1)
		{
			return FALSE;
		}
	}

	// Unlock data in buffer
	rval = lpDSB->Unlock(pData1, dwData1Size, pData2, dwData2Size);
	if (rval != DS_OK)
	{
		return FALSE;
	}

	return TRUE;
}

// Creates a DirectSound buffer from a wave file.

BOOL CSound::CreateBufferFromWaveFile(int dwBuf, char* pFileName)
{
	// Open the wave file       
	FILE* pFile = fopen(pFileName, "rb");
	if (pFile == NULL) return FALSE;

	// Read in the wave header          
	WaveHeader wavHdr;
	if (fread(&wavHdr, sizeof(wavHdr), 1, pFile) != 1)
	{
		fclose(pFile);
		return NULL;
	}

	// Figure out the size of the data region
	DWORD dwSize = wavHdr.dwDSize;

	// Is this a stereo or mono file?
	BOOL bStereo = wavHdr.wChnls > 1 ? TRUE : FALSE;

	// Create the sound buffer for the wave file
	if (!CreateSoundBuffer(dwBuf, dwSize, wavHdr.dwSRate,
		wavHdr.BitsPerSample, wavHdr.wBlkAlign, bStereo))
	{
		// Close the file
		fclose(pFile);

		return FALSE;
	}

	// Read the data for the wave file into the sound buffer
	if (!ReadData(m_lpDSB[dwBuf], pFile, dwSize, sizeof(wavHdr)))
	{
		fclose(pFile);
		return FALSE;
	}

	// Close out the wave file
	fclose(pFile);

	return TRUE;
}

// Stops all sounds.

BOOL CSound::StopAllSounds()
{
	// Make sure we have a valid sound buffer
	for (int i = 0; i < MAXSOUND; i++)
	{
		if (m_lpDSB[i])
		{
			DWORD dwStatus;
			TRY_DS(m_lpDSB[i]->GetStatus(&dwStatus));

			if ((dwStatus & DSBSTATUS_PLAYING) == DSBSTATUS_PLAYING)
			{
				TRY_DS(m_lpDSB[i]->Stop())
			}
		}
	}

	return TRUE;
}

// Plays a sound using direct sound.

BOOL CSound::PlaySoundDS(DWORD dwSound, DWORD dwFlags)
{
	// Make sure the sound is valid
	if (dwSound >= MAXSOUND)  return FALSE;

	// Make sure we have a valid sound buffer
	if (m_lpDSB[dwSound])
	{
		DWORD dwStatus;
		TRY_DS(m_lpDSB[dwSound]->GetStatus(&dwStatus));

		if ((dwStatus & DSBSTATUS_PLAYING) != DSBSTATUS_PLAYING)
		{
			// Play the sound
			TRY_DS(m_lpDSB[dwSound]->Play(0, 0, dwFlags));
		}
	}

	return TRUE;
}



/////////////////////////////////////////////////////////////////////////////


// Modifie le volume midi.
// Le volume est compris entre 0 et 20 !

void InitMidiVolume(int volume)
{
	// :)
}

// Writes a copy of a music file that starts with a "master volume" message.
// The original calls midiOutSetVolume (0x42a5b0), but since Windows Vista this changes
// the volume of the whole program: turning the music down would also turn down the sounds.
// The copy also avoids long paths, MCI refuses those of more than about 128 characters.

static BYTE* ReadMusic(int music, long *pSize);

static BOOL WriteMusicMCI(int music, const char *pDst, int volume)
{
	FILE*			file;
	BYTE*			pData;
	BYTE*			pTrack;
	long			size, len;
	BOOL			bOK = FALSE;
	BYTE			message[10] = { 0x00, 0xF0, 0x07, 0x7F, 0x7F, 0x04, 0x01, 0x00, 0x00, 0xF7 };

	if (volume < 0)  volume = 0;
	if (volume > MAXVOLUME)  volume = MAXVOLUME;
	message[8] = (BYTE)(127.0 * sqrt((double)table[volume]) + 0.5);  // the synthesizer squares it

	pData = ReadMusic(music, &size);
	if (pData == NULL || size < 22)
	{
		free(pData);
		return FALSE;
	}

	pTrack = pData + 14;  // the first track follows the 14 bytes of the header
	if (memcmp(pData, "MThd", 4) == 0 && memcmp(pTrack, "MTrk", 4) == 0)
	{
		len = ((long)pTrack[4] << 24) | ((long)pTrack[5] << 16) | ((long)pTrack[6] << 8) | pTrack[7];
		len += sizeof(message);
		pTrack[4] = (BYTE)(len >> 24);
		pTrack[5] = (BYTE)(len >> 16);
		pTrack[6] = (BYTE)(len >> 8);
		pTrack[7] = (BYTE)len;

		file = fopen(pDst, "wb");
		if (file != NULL)
		{
			bOK = (fwrite(pData, 1, 22, file) == 22 &&
				   fwrite(message, 1, sizeof(message), file) == sizeof(message) &&
				   fwrite(pData + 22, 1, size - 22, file) == (size_t)(size - 22));
			if (fclose(file) != 0)  bOK = FALSE;
		}
	}
	free(pData);
	return bOK;
}

// Name of the copy, one for each running game.

static BOOL GetMusicNameMCI(char *pName)
{
	DWORD	len = GetTempPathA(MAX_PATH, pName);

	if (len == 0 || len > MAX_PATH - 30)  return FALSE;
	sprintf(pName + len, "blupi%lu.mid", GetCurrentProcessId());
	return TRUE;
}

// In three of the music files (000, 006 and 009) one track ends about three minutes after all the
// others, and its last note is never stopped. Windows starts 009 again as soon as it is over, but BASS
// waited, and that note went on alone. After the two others, Windows is silent for the three minutes.

static BYTE*	g_pMusic = NULL;	// the music that is played, BASS reads it from here
static DWORD	g_musicFlags = 0;	// for a video, see CSound::VideoBegin

static DWORD MidiNumber(const BYTE *pData, DWORD &pos, DWORD end)
{
	DWORD	value = 0;

	while (pos < end)
	{
		value = (value << 7) | (pData[pos] & 0x7F);
		if ((pData[pos++] & 0x80) == 0)  break;
	}
	return value;
}

// Moves the end of the longest track to the end of the music. Nothing changes if
// something is still played there, or if the file is not as expected.

static void FixMusicEnd(BYTE *pData, DWORD size)
{
	DWORD	pos, end, start, time, last, delta;
	DWORD	length = 0;			// end of the music without the longest track
	DWORD	longest = 0;		// end of the longest track
	DWORD	longestLast = 0;	// its last event
	DWORD	longestPos = 0;		// where the time between both is in the file
	DWORD	nb = 0;
	BYTE	status, type;

	if (size < 14 || memcmp(pData, "MThd", 4) != 0)  return;

	for (pos = 14; pos + 8 <= size && memcmp(pData + pos, "MTrk", 4) == 0; pos = end)
	{
		end = ((DWORD)pData[pos + 4] << 24) | (pData[pos + 5] << 16) | (pData[pos + 6] << 8) | pData[pos + 7];
		if (end > size - pos - 8)  return;
		end += pos + 8;
		pos += 8;

		for (time = last = 0, status = 0; ; last = time)
		{
			start = pos;
			time += MidiNumber(pData, pos, end);
			if (pos + 2 > end)  return;
			if (pData[pos] & 0x80)  status = pData[pos++];

			if (status == 0xFF)
			{
				type = pData[pos++];
				if (type == 0x2F)  break;	// end of the track
				delta = MidiNumber(pData, pos, end);
			}
			else if (status == 0xF0 || status == 0xF7)
			{
				delta = MidiNumber(pData, pos, end);
			}
			else
			{
				if (status < 0x80)  return;
				delta = (status >= 0xC0 && status < 0xE0) ? 1 : 2;
			}
			if (delta > end - pos)  return;
			pos += delta;
		}

		if (last > length)  length = last;
		if (time > longest)
		{
			if (longest > length)  length = longest;
			longest = time;
			longestLast = last;
			longestPos = start;
		}
		else if (time > length)
		{
			length = time;
		}
		nb++;
	}
	if (nb < 2 || longest <= length)  return;

	// Writes the shorter time with as many bytes as before.
	delta = length - longestLast;
	for (pos = longestPos; pData[pos] & 0x80; pos++);
	pData[pos] = (BYTE)(delta & 0x7F);
	while (pos > longestPos)
	{
		delta >>= 7;
		pData[--pos] = (BYTE)(0x80 | (delta & 0x7F));
	}
}

static void GetMusicName(int music, char *pName)
{
	GetCurrentDir(pName, MAX_PATH - 30);
	sprintf(pName + strlen(pName), "sound\\music%.3d.blp", music - 1);
}

// One of the game, or the own music of a level (tune.h). It must be freed with free.

static BYTE* ReadMusic(int music, long *pSize)
{
	char	name[MAX_PATH];
	const BYTE*	pTune;
	BYTE*	pData = NULL;
	FILE*	file;
	int		size;

	if (music >= TUNE_FIRST)
	{
		pTune = TuneGet(music, &size);
		if (pTune != NULL)  pData = (BYTE*)malloc(size);
		if (pData != NULL)  memcpy(pData, pTune, size);
		*pSize = size;
		return pData;
	}
	GetMusicName(music, name);
	file = fopen(name, "rb");
	if (file == NULL)  return NULL;
	fseek(file, 0, SEEK_END);
	*pSize = ftell(file);
	fseek(file, 0, SEEK_SET);
	if (*pSize > 0)  pData = (BYTE*)malloc(*pSize);
	if (pData != NULL && fread(pData, 1, *pSize, file) != (size_t)*pSize)
	{
		free(pData);
		pData = NULL;
	}
	fclose(file);
	return pData;
}

// The ten musics of both games. The players can replace the files with their own ones.

static const struct { long size; DWORD sum; } table_music[] =
{
	{ 43037, 0x3A0F1813 },
	{ 26359, 0xE4FCFDAE },
	{ 30299, 0x3250D8BB },
	{ 51786, 0xD2D26EC5 },
	{ 58074, 0x6E493F44 },
	{ 37807, 0x1A21CDF7 },
	{ 19828, 0xC6AC93C5 },
	{ 36549, 0x707AE858 },
	{ 42791, 0xA985862D },
	{ 24582, 0x954AEC0E },
};

static BOOL IsUsualMusic(const BYTE* pData, long size)
{
	DWORD	sum = 2166136261;
	long	i;

	for (i = 0; i < size; i++)  sum = (sum ^ pData[i]) * 16777619;
	for (i = 0; i < sizeof(table_music) / sizeof(table_music[0]); i++)
	{
		if (size == table_music[i].size && sum == table_music[i].sum)  return TRUE;
	}
	return FALSE;
}

// Opens a music, without starting it. The synthesizer of Windows has no reverb, so the musics of the game have none
// here. But the ones that the players have made for other synthesizers need it.

static HSTREAM OpenMusic(int music)
{
	DWORD	flags = BASS_SAMPLE_LOOP | BASS_MIDI_DECAYEND | BASS_MIDI_NOCROP;
	HSTREAM	hStream;
	long	size;
	BOOL	bUsual;

	free(g_pMusic);
	g_pMusic = ReadMusic(music, &size);
	if (g_pMusic == NULL)  return 0;
	flags |= g_musicFlags;

	bUsual = IsUsualMusic(g_pMusic, size);
	if (bUsual)  FixMusicEnd(g_pMusic, size);
	hStream = BASS_MIDI_StreamCreateFile(TRUE, g_pMusic, 0, size, flags, 0);
	if (hStream != 0 && bUsual)  BASS_ChannelSetAttribute(hStream, BASS_ATTRIB_MIDI_REVERB, 0);
	return hStream;
}

// The soundfont "GM.DLS.sf2" has the instruments of Windows, but it lost the links between the drums
// which silence each other: with Windows, a closed hi-hat stops an open one. Without the links the
// open hi-hats ring much too long. These are the links of the drum kits in Windows' own DRIVERS\GM.DLS.

#define FONTNAME		"data\\GM.DLS.sf2"
#define FONTMAXSIZE		(32*1024*1024)	// much bigger: not this soundfont
#define FONTMAXKIT		40				// the kits after this one (orchestra, effects) have other links
#define WINFONTVOLUME	1.45f			// the instruments of Windows: the music is as loud as up to version 1.72

#define GEN_INSTRUMENT	41
#define GEN_KEYRANGE	43
#define GEN_SAMPLEID	53		// always the last one of its zone
#define GEN_EXCLUSIVE	57

static const BYTE drumLinks[][2] =	// key, group
{
	{ 29, 7 }, { 30, 7 },				// scratches
	{ 42, 1 }, { 44, 1 }, { 46, 1 },	// hi-hats: closed, pedal, open
	{ 71, 2 }, { 72, 2 },				// whistles
	{ 73, 3 }, { 74, 3 },				// guiros
	{ 78, 4 }, { 79, 4 },				// cuicas
	{ 80, 5 }, { 81, 5 },				// triangles
	{ 86, 6 }, { 87, 6 },				// surdos
};

struct FontFile
{
	BYTE*	pData;
	DWORD	size;
	DWORD	pos;
};

static FontFile g_fontFile;

static void CALLBACK FontClose(void *user)
{
	free(g_fontFile.pData);
	g_fontFile.pData = NULL;
}

static QWORD CALLBACK FontLength(void *user)
{
	return g_fontFile.size;
}

static DWORD CALLBACK FontRead(void *buffer, DWORD length, void *user)
{
	if (length > g_fontFile.size - g_fontFile.pos)  length = g_fontFile.size - g_fontFile.pos;
	memcpy(buffer, g_fontFile.pData + g_fontFile.pos, length);
	g_fontFile.pos += length;
	return length;
}

static BOOL CALLBACK FontSeek(QWORD offset, void *user)
{
	if (offset > g_fontFile.size)  return FALSE;
	g_fontFile.pos = (DWORD)offset;
	return TRUE;
}

static WORD FontWord(DWORD pos)
{
	return *(WORD*)(g_fontFile.pData + pos);
}

// Finds a chunk between two positions. Returns the position of its content, or 0.

static DWORD FontChunk(DWORD pos, DWORD end, const char *pName, const char *pType, DWORD &size)
{
	BYTE*	pData = g_fontFile.pData;

	while (pos + 8 <= end)
	{
		size = *(DWORD*)(pData + pos + 4);
		if (size > end - pos - 8)  return 0;
		if (memcmp(pData + pos, pName, 4) == 0 &&
			(pType == NULL || (size >= 4 && memcmp(pData + pos + 8, pType, 4) == 0)))  return pos + 8;
		pos += 8 + size + (size & 1);
	}
	return 0;
}

// Adds the links to the soundfont in memory. Returns FALSE, with nothing changed,
// if this is not possible or if the soundfont has links already.

static BOOL FontLinkDrums()
{
	BYTE*	pData = g_fontFile.pData;
	DWORD	list, listSize, end, phdr, pbag, pgen, inst, ibag, igen;
	DWORD	nPhdr, nPbag, nPgen, nInst, nIbag, nIgen;
	DWORD	p, b, g, i, z, k, nb, size;

	if (g_fontFile.size < 12 || memcmp(pData, "RIFF", 4) != 0 || memcmp(pData + 8, "sfbk", 4) != 0)  return FALSE;
	list = FontChunk(12, g_fontFile.size, "LIST", "pdta", listSize);
	if (list == 0)  return FALSE;
	end = list + listSize;
	if ((phdr = FontChunk(list + 4, end, "phdr", NULL, nPhdr)) == 0)  return FALSE;
	if ((pbag = FontChunk(list + 4, end, "pbag", NULL, nPbag)) == 0)  return FALSE;
	if ((pgen = FontChunk(list + 4, end, "pgen", NULL, nPgen)) == 0)  return FALSE;
	if ((inst = FontChunk(list + 4, end, "inst", NULL, nInst)) == 0)  return FALSE;
	if ((ibag = FontChunk(list + 4, end, "ibag", NULL, nIbag)) == 0)  return FALSE;
	if ((igen = FontChunk(list + 4, end, "igen", NULL, nIgen)) == 0)  return FALSE;
	nPhdr /= 38;  nPbag /= 4;  nPgen /= 4;  nInst /= 22;  nIbag /= 4;  nIgen /= 4;

	for (g = 0; g < nIgen; g++)
	{
		if (FontWord(igen + g * 4) == GEN_EXCLUSIVE)  return FALSE;
	}
	for (z = 0; z < nIbag; z++)
	{
		if (FontWord(ibag + z * 4) > nIgen || (z > 0 && FontWord(ibag + z * 4) < FontWord(ibag + z * 4 - 4)))  return FALSE;
	}

	BYTE*	pLink = (BYTE*)calloc(nIbag + 1, 1);	// group for each zone
	if (pLink == NULL)  return FALSE;
	nb = 0;

	for (p = 0; p + 1 < nPhdr; p++)
	{
		DWORD	preset = phdr + p * 38;
		if (FontWord(preset + 22) != 128 || FontWord(preset + 20) > FONTMAXKIT)  continue;

		for (b = FontWord(preset + 24); b < FontWord(preset + 38 + 24) && b + 1 < nPbag; b++)
		{
			for (g = FontWord(pbag + b * 4); g < FontWord(pbag + b * 4 + 4) && g < nPgen; g++)
			{
				if (FontWord(pgen + g * 4) != GEN_INSTRUMENT)  continue;
				i = FontWord(pgen + g * 4 + 2);
				if (i + 1 >= nInst)  continue;

				for (z = FontWord(inst + i * 22 + 20); z < FontWord(inst + i * 22 + 22 + 20) && z + 1 < nIbag; z++)
				{
					DWORD	first = FontWord(ibag + z * 4), last = FontWord(ibag + z * 4 + 4);
					int		key = -1;

					if (first == last || FontWord(igen + last * 4 - 4) != GEN_SAMPLEID)  continue;
					for (k = first; k < last; k++)
					{
						if (FontWord(igen + k * 4) == GEN_KEYRANGE)  key = FontWord(igen + k * 4 + 2) & 0xFF;
					}
					for (k = 0; k < sizeof(drumLinks) / sizeof(drumLinks[0]); k++)
					{
						if (drumLinks[k][0] == key && pLink[z] == 0)  { pLink[z] = drumLinks[k][1];  nb++; }
					}
				}
			}
		}
	}

	size = g_fontFile.size + nb * 4;
	BYTE*	pNew = (nb == 0 || nIgen + nb > 0xFFFF) ? NULL : (BYTE*)malloc(size);
	if (pNew == NULL)
	{
		free(pLink);
		return FALSE;
	}

	// Copies everything, with one more generator before the last one of each zone to link.
	memcpy(pNew, pData, igen);
	BYTE*	pOut = pNew + igen;
	for (z = 0, g = 0; g < nIgen; g++)
	{
		while (z + 1 < nIbag && FontWord(ibag + z * 4 + 4) <= g)  z++;
		if (z + 1 < nIbag && pLink[z] != 0 && g + 1 == FontWord(ibag + z * 4 + 4))
		{
			*(WORD*)pOut = GEN_EXCLUSIVE;
			*(WORD*)(pOut + 2) = pLink[z];
			pOut += 4;
		}
		memcpy(pOut, pData + igen + g * 4, 4);
		pOut += 4;
	}
	memcpy(pOut, pData + igen + nIgen * 4, g_fontFile.size - igen - nIgen * 4);
	for (z = 0, k = 0; z < nIbag; z++)
	{
		*(WORD*)(pNew + ibag + z * 4) = (WORD)(FontWord(ibag + z * 4) + k);
		if (pLink[z] != 0)  k++;
	}
	*(DWORD*)(pNew + igen - 4) += nb * 4;
	*(DWORD*)(pNew + list - 4) += nb * 4;
	*(DWORD*)(pNew + 4) += nb * 4;

	free(pLink);
	free(pData);
	g_fontFile.pData = pNew;
	g_fontFile.size = size;
	return TRUE;
}

// Uses the soundfont in memory for all the music.

static BOOL UseFontFile(float volume)
{
	BASS_FILEPROCS	procs = { FontClose, FontLength, FontRead, FontSeek };
	BASS_MIDI_FONT	font = { 0, -1, 0 };

	g_fontFile.pos = 0;
	font.font = BASS_MIDI_FontInitUser(&procs, NULL, 0);
	if (font.font != 0)  BASS_MIDI_FontSetVolume(font.font, volume);
	if (font.font != 0 && BASS_MIDI_StreamSetFonts(0, &font, 1))  return TRUE;
	if (font.font != 0)  BASS_MIDI_FontFree(font.font);
	FontClose(NULL);
	return FALSE;
}

static BOOL UseWindowsFont();

// Uses the soundfont with the links added. The file itself is not changed.

static BOOL UseLinkedFont()
{
	BOOL	bOK = FALSE;
	long	size;

	FILE*	file = fopen(FONTNAME, "rb");
	if (file == NULL)  return FALSE;
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	if (size > 0 && size <= FONTMAXSIZE && (g_fontFile.pData = (BYTE*)malloc(size)) != NULL)
	{
		g_fontFile.size = size;
		bOK = (fread(g_fontFile.pData, 1, size, file) == (size_t)size && FontLinkDrums());
	}
	fclose(file);

	if (bOK)		// Windows has the same instruments, with the right banks and volumes: see winfont.cpp
	{
		FontFile	font = g_fontFile;
		if (UseWindowsFont())
		{
			free(font.pData);
			return TRUE;
		}
		g_fontFile = font;
	}

	if (bOK)  return UseFontFile(1.0f);
	FontClose(NULL);
	return FALSE;
}

// Without the file: uses the instruments of this Windows, which are the same ones.

static BOOL UseWindowsFont()
{
	g_fontFile.pData = MakeWindowsFont(g_fontFile.size);
	if (g_fontFile.pData == NULL)  return FALSE;
	return UseFontFile(WINFONTVOLUME);
}

// Constructeur.

CSound::CSound()
{
	int		i;

	m_bEnable = FALSE;
	m_bState = FALSE;
	m_hBassStream = NULL;
	m_MidiDeviceID = 0;
	m_music = 0;
	m_audioVolume = 20;
	m_midiVolume = MIDIVOLUME;	// original: 10 (0x42a660)
	m_lastMidiVolume = 0;
	m_nbSuspendSkip = 0;
	m_bQuiet = m_bVideo = m_bVideoMusic = FALSE;
	BASS_Init(-1, 44100, BASS_DEVICE_FREQ, m_hWnd, NULL);	// up to version 1.64: 22050, and the cymbals were duller
	// BASS has no instruments of its own. Without this file it gets those of Windows, and
	// if there are none, Windows plays the music (MCI).
	HSOUNDFONT font = BASS_MIDI_FontInit(FONTNAME, 0);
	m_bSoundFont = (font != 0);
	if (m_bSoundFont)
	{
		BASS_MIDI_FontFree(font);
		if (!UseLinkedFont())  BASS_SetConfigPtr(BASS_CONFIG_MIDI_DEFFONT, FONTNAME);
	}
	else
	{
		m_bSoundFont = UseWindowsFont();
	}

	m_lpDS = NULL;

	for (i = 0; i < MAXSOUND; i++)
	{
		m_lpDSB[i] = NULL;
	}

	for (i = 0; i < MAXBLUPI; i++)
	{
		m_channelBlupi[i] = -1;
	}
}

// Destructeur.

CSound::~CSound()
{
	int		i;

	if (m_bEnable)
	{
		InitMidiVolume(15);  // remet un volume moyen !
	}
	CloseMusicMCI();
	StopAllOther(TRUE); // not in the original

	for (i = 0; i < MAXSOUND; i++)
	{
		if (m_lpDSB[i] != NULL)
		{
			//?			m_lpDSB[i]->Release();
			m_lpDSB[i] = NULL;
		}
	}

	if (m_lpDS != NULL)
	{
		m_lpDS->Release();
		m_lpDS = NULL;
	}
}


// Initialisation de DirectSound.

BOOL CSound::Create(HWND hWnd)
{
	if (!DirectSoundCreate(NULL, &m_lpDS, NULL) == DS_OK)
	{
		OutputDebug("Fatal error: DirectSoundCreate\n");
		m_bEnable = FALSE;
		return FALSE;
	}

	m_lpDS->SetCooperativeLevel(hWnd, DSSCL_NORMAL);
	m_bEnable = TRUE;
	m_hWnd = hWnd;
	return TRUE;
}


// Retourne l'état de DirectSound.

BOOL CSound::GetEnable()
{
	return m_bEnable;
}


// Enclenche ou déclenche le son.

void CSound::SetState(BOOL bState)
{
	m_bState = bState;
}


// Gestion des volumes audio (.wav) et midi (.mid).

static struct		// while a video is made: what the player has
{
	LPDIRECTSOUND		lpDS;
	LPDIRECTSOUNDBUFFER	lpDSB[MAXSOUND];
	BOOL				bEnable;
	BOOL				bState;
	int					audioVolume;
	int					midiVolume;
}
g_keep;

void CSound::SetAudioVolume(int volume)
{
	if (m_bVideo)
	{
		g_keep.audioVolume = volume;
		return;
	}
	m_audioVolume = volume;
}

int CSound::GetAudioVolume()
{
	if (m_bVideo)  return g_keep.bEnable ? g_keep.audioVolume : 0; // it is saved
	if (!m_bEnable)  return 0;
	return m_audioVolume;
}

void CSound::SetMidiVolume(int volume)
{
	if (m_bVideo)
	{
		g_keep.midiVolume = volume;
		return;
	}
	m_midiVolume = volume;
}

int CSound::GetMidiVolume()
{
	if (m_bVideo)  return g_keep.bEnable ? g_keep.midiVolume : 0;
	if (!m_bEnable)  return 0;
	return m_midiVolume;
}


// Cache tous les ficheirs son (.wav).

void CSound::CacheAll()
{
	int			i;
	char		name[50];

	if (!m_bEnable)  return;

	for (i = 0; i < MAXSOUND; i++)
	{
		sprintf(name, "sound\\sound%.3d.blp", i);
		if (!Cache(i, name))  break;
	}
}

// Charge un fichier son (.wav).

BOOL CSound::Cache(int channel, char* pFilename)
{
	if (!m_bEnable)  return FALSE;
	if (channel < 0 || channel >= MAXSOUND)  return FALSE;

	if (m_lpDSB[channel] != NULL)
	{
		Flush(channel);
	}

	return CreateBufferFromWaveFile(channel, pFilename);
}

// Décharge un son.

void CSound::Flush(int channel)
{
	if (!m_bEnable)  return;
	if (channel < 0 || channel >= MAXSOUND)  return;

	if (m_lpDSB[channel] != NULL)
	{
		m_lpDSB[channel]->Release();
		m_lpDSB[channel] = NULL;
	}
}

// Fait entendre un son.
// Le volume est compris entre 0 (max) et -10000 (silence).
// Le panoramique est compris entre -10000 (gauche), 0 (centre)
// et +10000 (droite).

// original: 0x42a860, the last argument selects DSBPLAY_LOOPING (vehicle motors)
BOOL CSound::Play(int channel, int volume, int pan, BOOL bLoop)
{
	if (!m_bEnable || m_bQuiet)  return TRUE;
	if (!m_bState || m_audioVolume == 0)  return TRUE;

	volume -= (MAXVOLUME - m_audioVolume) * ((10000 / 4) / MAXVOLUME);

	//?	if ( volume == -10000 )  return TRUE;
	if (volume <= -10000 / 4)  return TRUE;

	if (channel < 0 || channel >= MAXSOUND)  return FALSE;
	if (m_lpDSB[channel] == NULL)            return FALSE;

	m_lpDSB[channel]->SetVolume(volume);
	m_lpDSB[channel]->SetPan(pan);
	m_lpDSB[channel]->Play(0, 0, bLoop ? DSBPLAY_LOOPING : 0);

	return TRUE;
}

// Changes the volume and the pan of a sound without (re)starting it.
// original: 0x42a920

BOOL CSound::SetVolumePan(int channel, int volume, int pan)
{
	if (!m_bEnable)  return TRUE;
	if (!m_bState || m_audioVolume == 0)  return TRUE;

	volume -= (MAXVOLUME - m_audioVolume) * ((10000 / 4) / MAXVOLUME);

	if (volume <= -10000 / 4)  return TRUE;

	if (channel < 0 || channel >= MAXSOUND)  return FALSE;
	if (m_lpDSB[channel] == NULL)            return FALSE;

	m_lpDSB[channel]->SetVolume(volume);
	m_lpDSB[channel]->SetPan(pan);

	return TRUE;
}

// original: 0x42a9b0
BOOL CSound::StopSound(int channel)
{
	if (!m_bEnable)  return TRUE;
	if (!m_bState || m_audioVolume == 0)  return TRUE;

	if (channel < 0 || channel >= MAXSOUND)  return FALSE;
	if (m_lpDSB[channel] == NULL)            return FALSE;

	m_lpDSB[channel]->Stop();
	m_lpDSB[channel]->SetCurrentPosition(0);
	return TRUE;
}

// Fait entendre un son dans une image.
// Si rank != -1, il indique le rang du blupi dont il faudra
// éventuellement stopper le dernier son en cours !

BOOL CSound::PlayImage(int channel, POINT pos, int rank, BOOL bLoop)
{
	int		stopCh, volumex, volumey, volume, pan;

	if (rank >= 0 && rank < MAXBLUPI)
	{
		stopCh = m_channelBlupi[rank];
		if (stopCh >= 0 && m_lpDSB[stopCh] != NULL)
		{
			m_lpDSB[stopCh]->Stop();  // stoppe le son précédent
			m_lpDSB[stopCh]->SetCurrentPosition(0);
		}

		m_channelBlupi[rank] = channel;
	}

	//?	pan = (int)(((long)pos.x*20000L)/LXIMAGE)-10000L;
	//?	pan = (int)(((long)pos.x*10000L)/LXIMAGE)-5000L;
	pan = (int)(((long)pos.x * 5000L) / LXIMAGE) - 2500L;

	volumex = 0;  // volume maximum
	if (pos.x < 0)
	{
		volumex = (pos.x * 2500) / LXIMAGE;
	}
	if (pos.x > LXIMAGE)
	{
		pos.x -= LXIMAGE;
		volumex = (-pos.x * 2500) / LXIMAGE;
	}
	if (volumex < -10000)  volumex = -10000;

	volumey = 0;  // volume maximum
	if (pos.y < 0)
	{
		volumey = (pos.y * 2500) / LYIMAGE;
	}
	if (pos.y > LYIMAGE)
	{
		pos.y -= LYIMAGE;
		volumey = (-pos.y * 2500) / LYIMAGE;
	}
	if (volumey < -10000)  volumey = -10000;

	if (volumex < volumey)  volume = volumex;
	else                      volume = volumey;

	return Play(channel, volume, pan, bLoop);
}

// Adapts the volume and the pan of a sound that is already playing
// to a new position in the image (moving vehicles).
// original: 0x42ab80

BOOL CSound::PosImage(int channel, POINT pos)
{
	int		volumex, volumey, volume, pan;

	pan = (int)(((long)pos.x * 5000L) / LXIMAGE) - 2500L;

	volumex = 0;  // volume maximum
	if (pos.x < 0)
	{
		volumex = (pos.x * 2500) / LXIMAGE;
	}
	if (pos.x > LXIMAGE)
	{
		pos.x -= LXIMAGE;
		volumex = (-pos.x * 2500) / LXIMAGE;
	}
	if (volumex < -10000)  volumex = -10000;

	volumey = 0;  // volume maximum
	if (pos.y < 0)
	{
		volumey = (pos.y * 2500) / LYIMAGE;
	}
	if (pos.y > LYIMAGE)
	{
		pos.y -= LYIMAGE;
		volumey = (-pos.y * 2500) / LYIMAGE;
	}
	if (volumey < -10000)  volumey = -10000;

	if (volumex < volumey)  volume = volumex;
	else                      volume = volumey;

	return SetVolumePan(channel, volume, pan);
}


// Uses MCI to play a MIDI file. The window procedure
// is notified when playback is complete.

BOOL CSound::PlayMusic(HWND hWnd, int music)
{
	MCI_OPEN_PARMS	mciOpenParms;
	MCI_PLAY_PARMS	mciPlayParms;
	DWORD			dwReturn;
	char			string[MAX_PATH];
	char			buf[100];

	if (m_bQuiet)  return TRUE; // not in the original, like the next one
	if (m_bVideo)  return VideoMusic(music);

	if (m_bCDAudio && music < TUNE_FIRST)
	{
		return PlayCDAudio(hWnd, music);
	}

	if (!m_bEnable)  return TRUE;
	if (m_midiVolume == 0)  return TRUE;

	if (!m_bSoundFont)  return PlayMusicMCI(hWnd, music);

	if (music != m_music || !m_hBassStream)
	{
		if (m_hBassStream) BASS_ChannelFree(m_hBassStream);

		m_hBassStream = OpenMusic(music);
	}

	// The volume belongs to the stream, and it can have changed since the stream was created.
	// The original sets it each time too (0x42acf1).
	BASS_ChannelSetAttribute(m_hBassStream, BASS_ATTRIB_VOL, table[m_midiVolume]);
	m_lastMidiVolume = m_midiVolume;
	BASS_ChannelStart(m_hBassStream);

	m_music = music;

	return TRUE;
}

// Plays the music with the MIDI synthesizer of Windows, like the original game.
// The window procedure is notified when playback is complete.
// original: 0x42aca0

BOOL CSound::PlayMusicMCI(HWND hWnd, int music)
{
	MCI_OPEN_PARMS	mciOpenParms;
	MCI_PLAY_PARMS	mciPlayParms;
	DWORD			dwReturn;
	char			string[MAX_PATH];
	char			temp[MAX_PATH];
	char			buf[100];

	CloseMusicMCI();
	m_lastMidiVolume = m_midiVolume;

	GetMusicName(music, string);

	ZeroMemory(&mciOpenParms, sizeof(mciOpenParms));
	mciOpenParms.lpstrDeviceType = "sequencer";
	mciOpenParms.lpstrElementName = string;
	if (GetMusicNameMCI(temp) && WriteMusicMCI(music, temp, m_midiVolume))
	{
		mciOpenParms.lpstrElementName = temp;
	}
	dwReturn = mciSendCommand(NULL,
		MCI_OPEN,
		MCI_OPEN_TYPE | MCI_OPEN_ELEMENT,
		(DWORD)(LPVOID)&mciOpenParms);
	if (dwReturn != 0)
	{
		OutputDebug("PlayMusic-1\n");
		mciGetErrorStringA(dwReturn, string, 128);
		OutputDebug(string);
		return FALSE;
	}
	m_MidiDeviceID = mciOpenParms.wDeviceID;

	ZeroMemory(&mciPlayParms, sizeof(mciPlayParms));
	mciPlayParms.dwCallback = (DWORD)hWnd;
	dwReturn = mciSendCommand(m_MidiDeviceID,
		MCI_PLAY,
		MCI_NOTIFY,
		(DWORD)(LPVOID)&mciPlayParms);
	if (dwReturn != 0)
	{
		OutputDebug("PlayMusic-2\n");
		mciGetErrorStringA(dwReturn, string, 128);
		OutputDebug(string);
		CloseMusicMCI();
		m_music = 0;
		return FALSE;
	}

	m_music = music;

	return TRUE;
}

// original: 0x42b0a8, stop then close

void CSound::CloseMusicMCI()
{
	char	temp[MAX_PATH];

	if (m_MidiDeviceID == 0)  return;

	mciSendCommand(m_MidiDeviceID, MCI_STOP, 0, NULL);
	mciSendCommand(m_MidiDeviceID, MCI_CLOSE, 0, NULL);
	m_MidiDeviceID = 0;
	if (GetMusicNameMCI(temp))  remove(temp);
}

// Restart the MIDI player.

BOOL CSound::RestartMusic()
{
	OutputDebug("RestartMusic\n");
	if (!m_bEnable)  return TRUE;
	if (m_midiVolume == 0)  return TRUE;
	if (m_music == 0)  return FALSE;

	return PlayMusic(m_hWnd, m_music);
}

// Shuts down the MIDI player.

void CSound::SuspendMusic()
{
	if (!m_bEnable)  return;

	if (m_nbSuspendSkip != 0)
	{
		m_nbSuspendSkip--;
		return;
	}
	if (m_bVideo) // not in the original
	{
		m_bVideoMusic = FALSE;
		return;
	}

	CloseMusicMCI();

	// The original does nothing at volume 0 (0x42b0a1): it has silenced the MIDI device by then.
	// A BASS stream keeps its old volume, so it must be paused.
	if (m_hBassStream)
	{
		BASS_ChannelPause(m_hBassStream);
	}
}

// Shuts down the MIDI player.

void CSound::StopMusic()
{
	SuspendMusic();
	m_music = 0;
}

// Retourne TRUE si une musique est en cours.

BOOL CSound::IsPlayingMusic()
{
	return (m_music != 0);
}

// Adapte le volume de la musique en cours, si nécessaire.

void CSound::AdaptVolumeMusic()
{
	BOOL	bPlaying;

	if (m_bVideo) // not in the original
	{
		if (!m_bVideoMusic)  RestartMusic();
		return;
	}
	if (m_bSoundFont)  bPlaying = (BASS_ChannelIsActive(m_hBassStream) == BASS_ACTIVE_PLAYING);
	else               bPlaying = (m_MidiDeviceID != 0);

	// The volume buttons and the pause key stop the music. The original only restarts it here if
	// the volume has changed (0x42b12f), so it stayed off when the volume was put back.
	if (m_midiVolume != m_lastMidiVolume || !bPlaying)
	{
		InitMidiVolume(m_midiVolume);
		m_lastMidiVolume = m_midiVolume;
		RestartMusic();
	}
}

/////////////////////////////////////////////////////////////////////////////
// Not in the original: a video is made (see evvideo.cpp). Nothing is heard meanwhile. The game plays its sounds as usual, but
// with other buffers (videosound.cpp), and the music is only decoded. VideoMix takes what would be heard in this time.
// It is as loud as with the usual volumes, whatever the player has chosen for himself.

#define VIDEOVOLUME		MAXVOLUME
#define VIDEOMIDI		MIDIVOLUME

void CSound::VideoBegin(BOOL bMusic)
{
	int		i;

	if (m_bVideo)  return;
	StopAllOther(TRUE);
	StopAllSounds();
	m_nbSuspendSkip = 0;
	StopMusic();
	if (m_hBassStream)  BASS_ChannelFree(m_hBassStream);
	m_hBassStream = 0;

	g_keep.lpDS          = m_lpDS;
	g_keep.bEnable       = m_bEnable;
	g_keep.bState        = m_bState;
	g_keep.audioVolume   = m_audioVolume;
	g_keep.midiVolume    = m_midiVolume;
	for (i = 0; i < MAXSOUND; i++)
	{
		g_keep.lpDSB[i] = m_lpDSB[i];
		m_lpDSB[i] = NULL;
	}

	m_lpDS = MixCreate();
	m_bVideo = TRUE;
	m_bVideoMusic = FALSE;
	m_bEnable = TRUE;
	m_bState = TRUE;
	m_audioVolume = VIDEOVOLUME;
	m_midiVolume = bMusic ? VIDEOMIDI : 0;
	g_musicFlags = BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT;
	if (BASS_GetDevice() == (DWORD)-1)  BASS_Init(0, VIDEO_SOUND, 0, NULL, NULL); // this computer has nothing to play sounds with
	CacheAll();
}

BOOL CSound::VideoMusic(int music)
{
	if (m_midiVolume == 0 || !m_bSoundFont)  return TRUE;
	if (music != m_music || !m_hBassStream)
	{
		if (m_hBassStream)  BASS_ChannelFree(m_hBassStream);
		m_hBassStream = OpenMusic(music);
	}
	m_bVideoMusic = TRUE;
	m_music = music;
	return TRUE;
}

// So many samples for each ear, VIDEO_SOUND of them are one second.

void CSound::VideoMix(short* pSample, int nb)
{
	static float	mix[2 * VIDEO_SOUND / 10], tune[2 * VIDEO_SOUND / 10];
	int		i, got;

	nb = min(nb, VIDEO_SOUND / 10);
	ZeroMemory(mix, nb * 2 * sizeof(float));
	MixAdd(mix, nb);
	if (m_bVideoMusic && m_hBassStream)
	{
		got = (int)BASS_ChannelGetData(m_hBassStream, tune, (nb * 2 * sizeof(float)) | BASS_DATA_FLOAT);
		for (i = 0; i < got / (int)sizeof(float); i++)  mix[i] += tune[i] * table[m_midiVolume];
	}
	MixLimit(mix, nb, pSample);
}

// It is as before.

void CSound::VideoEnd()
{
	int		i;

	if (!m_bVideo)  return;
	StopAllOther(TRUE);
	if (m_hBassStream)  BASS_ChannelFree(m_hBassStream);
	m_hBassStream = 0;
	m_music = 0;
	g_musicFlags = 0;
	for (i = 0; i < MAXSOUND; i++)
	{
		if (m_lpDSB[i] != NULL)  m_lpDSB[i]->Release();
		m_lpDSB[i] = g_keep.lpDSB[i];
	}
	m_lpDS->Release();
	MixReset();

	m_bVideo = m_bVideoMusic = FALSE;
	m_lpDS        = g_keep.lpDS;
	m_bEnable     = g_keep.bEnable;
	m_bState      = g_keep.bState;
	m_audioVolume = g_keep.audioVolume;
	m_midiVolume  = g_keep.midiVolume;
}

/////////////////////////////////////////////////////////////////////////////

// Indique le nombre de suspend à sauter.

void CSound::SetSuspendSkip(int nb)
{
	m_nbSuspendSkip = nb;
}

void CSound::SetCDAudio(BOOL bCDAudio)
{
	m_bCDAudio = bCDAudio;
}

BOOL CSound::PlayCDAudio(HWND hWnd, int track)
{
	/*
	MCIERROR dwReturn;
	MCI_PLAY_PARMS mciPlayParms;
	MCI_SET_PARMS mciSetParms;
	MCI_OPEN_PARMS mciOpenParms;
	char string[MAX_PATH];

	if (!m_bEnable) return TRUE;
	if (m_midiVolume == 0) return TRUE;
	InitMidiVolume(m_midiVolume);
	m_lastMidiVolume = m_midiVolume;
	mciOpenParms.dwCallback = 0;
	mciOpenParms.wDeviceID = 0;
	mciOpenParms.lpstrAlias = NULL;
	mciOpenParms.lpstrDeviceType = "cdaudio";
	dwReturn = mciSendCommand(0,
		MCI_OPEN,
		MCI_OPEN_TYPE_ID | MCI_OPEN_TYPE,
		(DWORD)(LPVOID)&mciOpenParms);
	if (dwReturn != 0)
	{
		OutputDebug("PlayCDAudio-1\n");
		mciGetErrorString(dwReturn, string, 128);
		OutputDebug(string);
		// Failed to open device. Don't close it; just return error.
		return FALSE;
	}

	// The device opened successfully; get the device ID.
	m_MidiDeviceID = mciOpenParms.wDeviceID;

	mciSetParms.dwCallback = 0;
	mciSetParms.dwAudio = 0;
	mciSetParms.dwTimeFormat = MCI_FORMAT_TMSF;

	dwReturn = mciSendCommand(mciOpenParms.wDeviceID,
		MCI_SET,
		MCI_SET_TIME_FORMAT,
		(DWORD)(LPVOID)&mciSetParms);

	if (dwReturn != 0)
	{
		OutputDebug("PlayCDAudio-2\n");
		mciGetErrorString(dwReturn, string, 128);
		OutputDebug(string);
		StopMusic();
		return FALSE;
	}

	mciPlayParms.dwCallback = (DWORD)(LPVOID)hWnd;
	mciPlayParms.dwFrom = track;
	mciPlayParms.dwTo = track + 1;
	dwReturn = mciSendCommand(m_MidiDeviceID,
		MCI_PLAY,
		MCI_TRACK | MCI_NOTIFY | MCI_WAIT,
		(DWORD)(LPVOID)&mciPlayParms);

	if (dwReturn != 0)
	{
		OutputDebug("PlayCDAudio-3\n");
		mciGetErrorString(dwReturn, string, 128);
		OutputDebug(string);
		StopMusic();
		return FALSE;
	}

	m_music = track;

	return TRUE;
	*/
	return FALSE;
}

#endif