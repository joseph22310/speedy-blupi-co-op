// SoundCoop.cpp
//

#include <windows.h>
#include "coop.h"
#include "def.h"
#include "sound.h"

// Not in the original: the sounds of the other players in a level (see coop.h).
//
// The game has only one buffer for each sound: it begins again when it is needed again. With several players,
// the jump of one of them would end the jump of another. So the others have buffers of their own, which use
// the same data. For each player it is like in the original: his own sounds begin again.
//
// They are as loud as those of the original at the same place: less and less outside of the picture, and
// nothing as soon as they are a whole picture away from it.

#define MAXVOICE	48

typedef struct
{
	LPDIRECTSOUNDBUFFER	pBuffer;	// NULL: free
	int					player;
	int					channel;
	BOOL				bLoop;		// an engine, until it is stopped
	int					age;
}
Voice;

static Voice	g_voice[MAXVOICE];
static int		g_age = 0;

static void FreeVoice(Voice* pVoice)
{
	if (pVoice->pBuffer == NULL) return;
	pVoice->pBuffer->Stop();
	pVoice->pBuffer->Release();
	pVoice->pBuffer = NULL;
}

static Voice* FindVoice(int player, int channel)
{
	int		i;

	for (i = 0; i < MAXVOICE; i++)
	{
		if (g_voice[i].pBuffer != NULL && g_voice[i].player == player && g_voice[i].channel == channel) return &g_voice[i];
	}
	return NULL;
}

// A free one, or one that has ended, or the oldest one.

static Voice* NewVoice()
{
	Voice*	pBest = NULL;
	DWORD	status;
	int		i;

	for (i = 0; i < MAXVOICE; i++)
	{
		if (g_voice[i].pBuffer == NULL) return &g_voice[i];
	}
	for (i = 0; i < MAXVOICE; i++)
	{
		if (g_voice[i].bLoop) continue;
		status = 0;
		g_voice[i].pBuffer->GetStatus(&status);
		if ((status & DSBSTATUS_PLAYING) == 0)
		{
			pBest = &g_voice[i];
			break;
		}
		if (pBest == NULL || g_voice[i].age < pBest->age) pBest = &g_voice[i];
	}
	if (pBest != NULL) FreeVoice(pBest);
	return pBest;
}

static int GetFar(int pos, int dim)
{
	if (pos < 0) return pos * 2500 / dim;
	if (pos > dim) return (dim - pos) * 2500 / dim;
	return 0;
}

// The same volume and direction as with PlayImage and Play. Returns FALSE if nothing can be heard.

BOOL CSound::GetOther(POINT pos, int* pVolume, int* pPan)
{
	*pVolume = min(GetFar(pos.x, LXIMAGE), GetFar(pos.y, LYIMAGE));
	*pVolume -= (MAXVOLUME - m_audioVolume) * ((10000 / 4) / MAXVOLUME);
	*pPan = max(-10000, min(10000, (int)((pos.x * 5000L) / LXIMAGE) - 2500));
	if (m_audioVolume == 0 || *pVolume <= -10000 / 4)
	{
		*pVolume = -10000;
		return FALSE;
	}
	return TRUE;
}

void CSound::PlayOther(int player, int channel, POINT pos)
{
	int		volume, pan;

	if (!m_bEnable || !m_bState || m_bQuiet || !GetOther(pos, &volume, &pan)) return;
	StartOther(player, channel, volume, pan, FALSE);
}

void CSound::StartOther(int player, int channel, int volume, int pan, BOOL bLoop)
{
	Voice*	pVoice = FindVoice(player, channel);

	if (channel < 0 || channel >= MAXSOUND || m_lpDSB[channel] == NULL) return;
	if (pVoice == NULL)
	{
		pVoice = NewVoice();
		if (pVoice == NULL) return;
		if (m_lpDS->DuplicateSoundBuffer(m_lpDSB[channel], &pVoice->pBuffer) != DS_OK)
		{
			pVoice->pBuffer = NULL;
			return;
		}
	}
	pVoice->player = player;
	pVoice->channel = channel;
	pVoice->bLoop = bLoop;
	pVoice->age = g_age++;
	pVoice->pBuffer->SetVolume(volume);
	pVoice->pBuffer->SetPan(pan);
	pVoice->pBuffer->SetCurrentPosition(0);
	pVoice->pBuffer->Play(0, 0, bLoop ? DSBPLAY_LOOPING : 0);
}

// An engine is on or off, for each picture: it goes with the player.

void CSound::LoopOther(int player, int channel, BOOL bOn, POINT pos)
{
	Voice*	pVoice = FindVoice(player, channel);
	int		volume, pan;

	if (!m_bEnable || !m_bState || m_bQuiet) return;
	if (!bOn)
	{
		if (pVoice != NULL) FreeVoice(pVoice);
		return;
	}
	GetOther(pos, &volume, &pan);
	if (pVoice == NULL)
	{
		StartOther(player, channel, volume, pan, TRUE);
		return;
	}
	pVoice->pBuffer->SetVolume(volume);
	pVoice->pBuffer->SetPan(pan);
}

void CSound::StopOther(int player, int channel)
{
	Voice*	pVoice = FindVoice(player, channel);

	if (pVoice != NULL) FreeVoice(pVoice);
}

// The level is over: the engines stop, the other sounds end by themselves, unless the game ends too.

void CSound::StopAllOther(BOOL bExit)
{
	int		i;

	for (i = 0; i < MAXVOICE; i++)
	{
		if (bExit || g_voice[i].bLoop) FreeVoice(&g_voice[i]);
	}
}
