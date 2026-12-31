// VideoSound.cpp
//

#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "videofile.h"
#include "videosound.h"

#define FADE			96			// samples: a sound that is stopped doesn't end with a crack
#define TAP				16			// so many samples on each side, to change the rate of a sound
#define PI				3.14159265358979

/////////////////////////////////////////////////////////////////////////////
// What a sound consists of. Several buffers can have the same one.

struct Wave
{
	int			nbUser;
	BYTE*		pData;				// as it is in the file
	DWORD		size;
	int			rate, nbChannel, bits;
	float*		pSample;			// with VIDEO_SOUND per second, always both ears. NULL: not yet
	int			nb;
};

static float GetData(const Wave* pWave, int pos, int channel)
{
	int		i = pos * pWave->nbChannel + (pWave->nbChannel > 1 ? channel : 0);

	if (pWave->bits == 8) return (pWave->pData[i] - 128) / 128.0f;
	return ((const short*)pWave->pData)[i] / 32768.0f;
}

// Most sounds only have 11025 or 22050 samples per second. Those in between are calculated so that there are no other tones in
// it. An engine begins again as soon as it ends, so both ends belong together.

static void MakeSamples(Wave* pWave)
{
	int		nb = pWave->size / (pWave->nbChannel * pWave->bits / 8), i, j, k, first, channel;
	double	pos, part, sum[2], all, away, weight;

	if (pWave->pSample != NULL || nb <= 0) return;
	pWave->nb = (int)((LONGLONG)nb * VIDEO_SOUND / pWave->rate);
	pWave->pSample = (float*)calloc(pWave->nb + 1, 2 * sizeof(float));
	if (pWave->pSample == NULL)
	{
		pWave->nb = 0;
		return;
	}
	for (i = 0; i < pWave->nb; i++)
	{
		pos = (double)i * pWave->rate / VIDEO_SOUND;
		first = (int)pos;
		part = pos - first;
		if (part < 1e-9)
		{
			for (channel = 0; channel < 2; channel++) pWave->pSample[2 * i + channel] = GetData(pWave, first, channel);
			continue;
		}
		sum[0] = sum[1] = all = 0;
		for (j = 1 - TAP; j <= TAP; j++)
		{
			away = j - part;
			weight = sin(PI * away) / (PI * away) * (0.5 + 0.5 * cos(PI * away / (TAP + 1)));
			k = ((first + j) % nb + nb) % nb;
			all += weight;
			for (channel = 0; channel < 2; channel++) sum[channel] += weight * GetData(pWave, k, channel);
		}
		for (channel = 0; channel < 2; channel++) pWave->pSample[2 * i + channel] = (float)(sum[channel] / all);
	}
}

static void FreeWave(Wave* pWave)
{
	if (pWave == NULL || --pWave->nbUser > 0) return;
	free(pWave->pData);
	free(pWave->pSample);
	free(pWave);
}

/////////////////////////////////////////////////////////////////////////////
// A buffer, with only what the game needs

class MixBuffer : public IDirectSoundBuffer
{
public:
	MixBuffer(Wave* pWave);
	virtual ~MixBuffer();

	void	Add(float* pSample, int nb);
	void	End();
	void	GetGain(float* pGain);

	STDMETHOD(QueryInterface)(REFIID, LPVOID* ppObject)		{ *ppObject = NULL; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, AddRef)()								{ return ++m_nbUser; }
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(GetCaps)(LPDSBCAPS)							{ return DSERR_UNSUPPORTED; }
	STDMETHOD(GetCurrentPosition)(LPDWORD pPlay, LPDWORD pWrite);
	STDMETHOD(GetFormat)(LPWAVEFORMATEX, DWORD, LPDWORD)	{ return DSERR_UNSUPPORTED; }
	STDMETHOD(GetVolume)(LPLONG pVolume)					{ *pVolume = m_volume; return DS_OK; }
	STDMETHOD(GetPan)(LPLONG pPan)							{ *pPan = m_pan; return DS_OK; }
	STDMETHOD(GetFrequency)(LPDWORD pRate)					{ *pRate = m_pWave->rate; return DS_OK; }
	STDMETHOD(GetStatus)(LPDWORD pStatus);
	STDMETHOD(Initialize)(LPDIRECTSOUND, LPDSBUFFERDESC)	{ return DSERR_ALREADYINITIALIZED; }
	STDMETHOD(Lock)(DWORD pos, DWORD size, LPVOID ppFirst, LPDWORD pFirst, LPVOID ppSecond, LPDWORD pSecond, DWORD flags);
	STDMETHOD(Play)(DWORD, DWORD, DWORD flags);
	STDMETHOD(SetCurrentPosition)(DWORD pos);
	STDMETHOD(SetFormat)(LPWAVEFORMATEX)					{ return DSERR_UNSUPPORTED; }
	STDMETHOD(SetVolume)(LONG volume)						{ m_volume = volume; return DS_OK; }
	STDMETHOD(SetPan)(LONG pan)								{ m_pan = pan; return DS_OK; }
	STDMETHOD(SetFrequency)(DWORD)							{ return DSERR_UNSUPPORTED; }
	STDMETHOD(Stop)();
	STDMETHOD(Unlock)(LPVOID, DWORD, LPVOID, DWORD)			{ return DS_OK; }
	STDMETHOD(Restore)()									{ return DS_OK; }

	MixBuffer*	m_pNext;			// all of them are in a list
	Wave*		m_pWave;

protected:
	int			m_nbUser;
	int			m_pos;				// the next sample
	BOOL		m_bPlay, m_bLoop, m_bNew;
	LONG		m_volume, m_pan;	// hundredths of a decibel
	float		m_gain[2];			// at the end of the last picture
};

static MixBuffer*	g_pFirst = NULL;
static float		g_tail[2 * FADE];		// the end of those that were stopped

MixBuffer::MixBuffer(Wave* pWave)
{
	m_pNext = g_pFirst;
	g_pFirst = this;
	m_pWave = pWave;
	pWave->nbUser++;
	m_nbUser = 1;
	m_pos = 0;
	m_bPlay = m_bLoop = m_bNew = FALSE;
	m_volume = m_pan = 0;
	m_gain[0] = m_gain[1] = 0;
}

MixBuffer::~MixBuffer()
{
	MixBuffer**	pp;

	for (pp = &g_pFirst; *pp != NULL; pp = &(*pp)->m_pNext)
	{
		if (*pp != this) continue;
		*pp = m_pNext;
		break;
	}
	FreeWave(m_pWave);
}

ULONG MixBuffer::Release()
{
	int		nb = --m_nbUser;

	if (nb == 0)
	{
		End();
		delete this;
	}
	return nb;
}

// With DirectSound, a sound at one side is less loud at the other side, but not louder at its own one.

void MixBuffer::GetGain(float* pGain)
{
	pGain[0] = (float)pow(10.0, (m_volume - max(m_pan, 0)) / 2000.0);
	pGain[1] = (float)pow(10.0, (m_volume + min(m_pan, 0)) / 2000.0);
	if (m_volume <= -10000) pGain[0] = pGain[1] = 0;
}

// While it goes on, it gets louder or less loud step by step.

void MixBuffer::Add(float* pSample, int nb)
{
	float	gain[2], add[2];
	int		i;

	if (!m_bPlay || nb <= 0) return;
	MakeSamples(m_pWave);
	GetGain(gain);
	if (m_bNew)
	{
		m_gain[0] = gain[0];
		m_gain[1] = gain[1];
	}
	m_bNew = FALSE;
	add[0] = (gain[0] - m_gain[0]) / nb;
	add[1] = (gain[1] - m_gain[1]) / nb;
	for (i = 0; i < nb; i++)
	{
		if (m_pos >= m_pWave->nb)
		{
			m_pos = 0;
			if (!m_bLoop || m_pWave->nb == 0)
			{
				m_bPlay = FALSE;
				break;
			}
		}
		m_gain[0] += add[0];
		m_gain[1] += add[1];
		pSample[2 * i] += m_pWave->pSample[2 * m_pos] * m_gain[0];
		pSample[2 * i + 1] += m_pWave->pSample[2 * m_pos + 1] * m_gain[1];
		m_pos++;
	}
	m_gain[0] = gain[0];
	m_gain[1] = gain[1];
}

// It is going to stop, or to jump to another place: what would come next fades away.

void MixBuffer::End()
{
	int		i, pos = m_pos;
	float	part;

	if (!m_bPlay || m_bNew) return;			// nobody has heard anything of it yet
	for (i = 0; i < FADE; i++, pos++)
	{
		if (pos >= m_pWave->nb)
		{
			if (!m_bLoop || m_pWave->nb == 0) break;
			pos = 0;
		}
		part = (float)(FADE - i) / (FADE + 1);
		g_tail[2 * i] += m_pWave->pSample[2 * pos] * m_gain[0] * part;
		g_tail[2 * i + 1] += m_pWave->pSample[2 * pos + 1] * m_gain[1] * part;
	}
}

HRESULT MixBuffer::GetCurrentPosition(LPDWORD pPlay, LPDWORD pWrite)
{
	DWORD	pos = (DWORD)((LONGLONG)m_pos * m_pWave->rate / VIDEO_SOUND) * (m_pWave->nbChannel * m_pWave->bits / 8);

	if (pPlay != NULL) *pPlay = pos;
	if (pWrite != NULL) *pWrite = pos;
	return DS_OK;
}

HRESULT MixBuffer::GetStatus(LPDWORD pStatus)
{
	*pStatus = m_bPlay ? DSBSTATUS_PLAYING | (m_bLoop ? DSBSTATUS_LOOPING : 0) : 0;
	return DS_OK;
}

HRESULT MixBuffer::Lock(DWORD pos, DWORD size, LPVOID ppFirst, LPDWORD pFirst, LPVOID ppSecond, LPDWORD pSecond, DWORD flags)
{
	if (flags & DSBLOCK_FROMWRITECURSOR) pos = 0;
	if (pos > m_pWave->size || size > m_pWave->size - pos) return DSERR_INVALIDPARAM;
	*(BYTE**)ppFirst = m_pWave->pData + pos;
	*pFirst = size;
	if (ppSecond != NULL) *(BYTE**)ppSecond = NULL;
	if (pSecond != NULL) *pSecond = 0;
	return DS_OK;
}

HRESULT MixBuffer::Play(DWORD, DWORD, DWORD flags)
{
	if (!m_bPlay) m_bNew = TRUE;
	m_bPlay = TRUE;
	m_bLoop = (flags & DSBPLAY_LOOPING) != 0;
	return DS_OK;
}

HRESULT MixBuffer::SetCurrentPosition(DWORD pos)
{
	End();
	m_pos = min((int)((LONGLONG)(pos / (m_pWave->nbChannel * m_pWave->bits / 8)) * VIDEO_SOUND / m_pWave->rate), m_pWave->nb);
	m_bNew = TRUE;
	return DS_OK;
}

HRESULT MixBuffer::Stop()
{
	End();
	m_bPlay = FALSE;
	return DS_OK;
}

/////////////////////////////////////////////////////////////////////////////
// What makes these buffers

class MixSound : public IDirectSound
{
public:
	MixSound()												{ m_nbUser = 1; }
	virtual ~MixSound()										{ }

	STDMETHOD(QueryInterface)(REFIID, LPVOID* ppObject)		{ *ppObject = NULL; return E_NOINTERFACE; }
	STDMETHOD_(ULONG, AddRef)()								{ return ++m_nbUser; }
	STDMETHOD_(ULONG, Release)();
	STDMETHOD(CreateSoundBuffer)(LPDSBUFFERDESC pDesc, LPLPDIRECTSOUNDBUFFER ppBuffer, IUnknown*);
	STDMETHOD(GetCaps)(LPDSCAPS)							{ return DSERR_UNSUPPORTED; }
	STDMETHOD(DuplicateSoundBuffer)(LPDIRECTSOUNDBUFFER pBuffer, LPLPDIRECTSOUNDBUFFER ppCopy);
	STDMETHOD(SetCooperativeLevel)(HWND, DWORD)				{ return DS_OK; }
	STDMETHOD(Compact)()									{ return DS_OK; }
	STDMETHOD(GetSpeakerConfig)(LPDWORD)					{ return DSERR_UNSUPPORTED; }
	STDMETHOD(SetSpeakerConfig)(DWORD)						{ return DSERR_UNSUPPORTED; }
	STDMETHOD(Initialize)(const GUID*)						{ return DSERR_ALREADYINITIALIZED; }

protected:
	int		m_nbUser;
};

ULONG MixSound::Release()
{
	int		nb = --m_nbUser;

	if (nb == 0) delete this;
	return nb;
}

HRESULT MixSound::CreateSoundBuffer(LPDSBUFFERDESC pDesc, LPLPDIRECTSOUNDBUFFER ppBuffer, IUnknown*)
{
	const PCMWAVEFORMAT*	pFormat = (const PCMWAVEFORMAT*)pDesc->lpwfxFormat;
	Wave*					pWave;

	*ppBuffer = NULL;
	if (pFormat == NULL || pFormat->wf.wFormatTag != WAVE_FORMAT_PCM || (pFormat->wBitsPerSample != 8 && pFormat->wBitsPerSample != 16)) return DSERR_BADFORMAT;
	if (pFormat->wf.nChannels < 1 || pFormat->wf.nChannels > 2 || pFormat->wf.nSamplesPerSec < 1000 || pFormat->wf.nSamplesPerSec > 200000) return DSERR_BADFORMAT;
	pWave = (Wave*)calloc(1, sizeof(Wave));
	if (pWave == NULL) return DSERR_OUTOFMEMORY;
	pWave->nbChannel = pFormat->wf.nChannels;
	pWave->bits = pFormat->wBitsPerSample;
	pWave->rate = pFormat->wf.nSamplesPerSec;
	pWave->size = pDesc->dwBufferBytes;
	pWave->pData = (BYTE*)calloc(pWave->size + 4, 1);
	if (pWave->pData == NULL)
	{
		free(pWave);
		return DSERR_OUTOFMEMORY;
	}
	*ppBuffer = new MixBuffer(pWave);
	return DS_OK;
}

HRESULT MixSound::DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER pBuffer, LPLPDIRECTSOUNDBUFFER ppCopy)
{
	*ppCopy = new MixBuffer(((MixBuffer*)pBuffer)->m_pWave);
	return DS_OK;
}

LPDIRECTSOUND MixCreate()
{
	MixReset();
	return new MixSound;
}

/////////////////////////////////////////////////////////////////////////////
// The result

static float	g_limit = 1;

void MixReset()
{
	memset(g_tail, 0, sizeof(g_tail));
	g_limit = 1;
}

void MixAdd(float* pSample, int nb)
{
	MixBuffer*	p;
	int			i, k = min(nb, FADE);

	for (i = 0; i < 2 * k; i++) pSample[i] += g_tail[i];
	memmove(g_tail, g_tail + 2 * k, 2 * (FADE - k) * sizeof(float));
	memset(g_tail + 2 * (FADE - k), 0, 2 * k * sizeof(float));
	for (p = g_pFirst; p != NULL; p = p->m_pNext) p->Add(pSample, nb);
}

// If a lot is heard at once, all of it gets less loud for a moment, as Windows does it too.

#define LOUDEST			0.97f
#define RECOVER			(1 / (0.2f * VIDEO_SOUND))

void MixLimit(float* pSample, int nb, short* pResult)
{
	float	most;
	int		i;

	for (i = 0; i < nb; i++)
	{
		most = max((float)fabs(pSample[2 * i]), (float)fabs(pSample[2 * i + 1]));
		g_limit += (1 - g_limit) * RECOVER;
		if (most * g_limit > LOUDEST) g_limit = LOUDEST / most;
		pResult[2 * i] = (short)floor(pSample[2 * i] * g_limit * 32767 + 0.5f);
		pResult[2 * i + 1] = (short)floor(pSample[2 * i + 1] * g_limit * 32767 + 0.5f);
	}
}
