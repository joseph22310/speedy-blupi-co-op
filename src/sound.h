// sound.h
//
#ifndef SOUND_H
#define SOUND_H

#include "dsound.h"
#include "tune.h"
#include <stdio.h>

#if USE_BASS && !LEGACY_CODE
#include "bass.h"
#include "bassmidi.h"
#endif

///////////////////////////////////////////////////////////////////////////

#define MAXSOUND    100
#define MAXVOLUME   20
#define MIDIVOLUME		15		// music, until the player changes it (original: 10)
#define MIDIVOLUMEOLD	10		// the same up to version 1.72
#define MAXBLUPI    100
#define WIN32_LEAN_AND_MEAN

class CSound
{
public:
	CSound();
	~CSound();

	BOOL ErrorSomething();
	BOOL Create(HWND hWnd);
	void SetState(BOOL bState);
	BOOL GetEnable();

	void SetAudioVolume(int volume);
	int  GetAudioVolume();
	void SetMidiVolume(int volume);
	int  GetMidiVolume();
	void SetCDAudio(BOOL bCDAudio);

	void CacheAll();
	BOOL Cache(int channel, char *pFilename);
	void Flush(int channel);

	BOOL Play(int channel, int volume = 0, int pan = 0, BOOL bLoop = FALSE);
	BOOL SetVolumePan(int channel, int volume, int pan);
	BOOL StopSound(int channel);
	BOOL PlayImage(int channel, POINT pos, int rank = -1, BOOL bLoop = FALSE);
	BOOL PosImage(int channel, POINT pos);

	// Not in the original, see soundcoop.cpp.
	void PlayOther(int player, int channel, POINT pos);
	void LoopOther(int player, int channel, BOOL bOn, POINT pos);
	void StopOther(int player, int channel);
	void StopAllOther(BOOL bExit);

	// Not in the original: a video is made, see evvideo.cpp and videosound.h.
	void SetQuiet(BOOL bQuiet) { m_bQuiet = bQuiet; }	// nothing begins
	void VideoBegin(BOOL bMusic);
	void VideoMix(short* pSample, int nb);
	void VideoEnd();

	BOOL PlayMusic(HWND hWnd, int music);
	BOOL RestartMusic();
	void SuspendMusic();
	void StopMusic();
	BOOL IsPlayingMusic();
	BOOL IsOtherTune(int music) { return m_music != 0 && m_music != music && (m_music >= TUNE_FIRST || music >= TUNE_FIRST); }	// not in the original: the own music of another level is still heard, or not yet the one of this level
	void AdaptVolumeMusic();
	void SetSuspendSkip(int nb);

	BOOL PlayCDAudio(HWND hWnd, int track);
	BOOL StopAllSounds();		// original: protected

protected:
	BOOL CreateSoundBuffer(int dwBuf, DWORD dwBufSize, DWORD dwFreq, DWORD dwBitsPerSample, DWORD dwBlkAlign, BOOL bStereo);
	BOOL ReadData(LPDIRECTSOUNDBUFFER lpDSB, FILE* pFile, DWORD dwSize, DWORD dwPos);
	BOOL CreateBufferFromWaveFile(int dwBuf, char *pFileName);
	BOOL PlaySoundDS(DWORD dwSound, DWORD dwFlags);
	BOOL GetOther(POINT pos, int* pVolume, int* pPan);
	void StartOther(int player, int channel, int volume, int pan, BOOL bLoop);

protected:
	HWND                    m_hWnd;
	BOOL                    m_bEnable;
	BOOL                    m_bState;
	BOOL                    m_bCDAudio;
	LPDIRECTSOUND           m_lpDS;
	LPDIRECTSOUNDBUFFER     m_lpDSB[MAXSOUND];
	short                   m_channelBlupi[MAXBLUPI];
#if USE_BASS && !LEGACY_CODE
	HSTREAM					m_hBassStream;
	BOOL					m_bSoundFont;	// FALSE: no soundfont for BASS, music is played by Windows (MCI)
	BOOL PlayMusicMCI(HWND hWnd, int music);
	void CloseMusicMCI();
#endif
	UINT                    m_MidiDeviceID;
	int						m_music;
	int                     m_audioVolume;
	int                     m_midiVolume;
	int                     m_lastMidiVolume;
	int                     m_nbSuspendSkip;
	BOOL					m_bQuiet;
	BOOL					m_bVideo;		// nothing is heard, all goes into the video
	BOOL					m_bVideoMusic;	// also its music
	BOOL VideoMusic(int music);
	
};

#endif