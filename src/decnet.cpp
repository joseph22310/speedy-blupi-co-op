// DecNet.cpp
//

#include "coop.h"
#include "def.h"
#include "decor.h"
#include "misc.h"
#include "network.h"

// The original sends here everything that changes in a battle (NetMessagePush, TreatNetData), and guesses where
// the others go until their next message (DoNetSmooth). Now the battles use the same as the levels for one player
// with others: see share.h and coop.h. CoopFillNet writes the places of the others where the original has them.

void CDecor::NetDataFlush()
{
	for (int i = 0; i < MAXNETPLAYER; i++)
	{
		m_netBlupiIcon[i] = -1;
	}
}

void CDecor::NetPlayerCollide(POINT pos, int* out)
{
	int i;
	RECT	rect1;
	RECT	rect2;
	RECT	rect3;

	rect2.left = pos.x + 16;
	rect2.top = pos.y + 11;
	rect2.right = pos.x + DIMBLUPIX - 16;
	rect2.bottom = pos.y + DIMBLUPIY - 2;

	for (i = 0; i < MAXNETPLAYER; i++)
	{
		if (m_netBlupiIcon[i] != -1)
		{
			// original: 0x415f01
			rect1.left = m_netBlupiPos[i].x + 16;
			rect1.top = m_netBlupiPos[i].y + 11;
			rect1.right = m_netBlupiPos[i].x + DIMBLUPIX - 16;
			rect1.bottom = m_netBlupiPos[i].y + DIMBLUPIY - 2;
			if (m_netBlupiSec[i] == SEC_CLOUD)
			{
				rect1.left -= 40;
				rect1.top -= 40;
				rect1.right += 40;
				rect1.bottom += 40;
			}
			if (IntersectRect(&rect3, &rect1, &rect2))
			{
				*out = i;
				return;
			}
		}
	}
	*out = -1;
}

void CDecor::NotifFlush()
{
	for (int i = 0; i < MAXNOTIF; i++)
	{
		m_notifText[i][0] = '\0';
	}

	m_notifTime = 0;
}

void CDecor::NotifPop()
{
	for (int i = 0; i < MAXNOTIF - 1; i++)
	{
		strcpy(m_notifText[i], m_notifText[i + 1]);
	}
	m_notifText[MAXNOTIF - 1][0] = '\0';
	m_notifTime = NOTIFDELAY;
}

void CDecor::NotifPush(char *str)
{
	int i;
	for (i = 0; i < MAXNOTIF; i++)
	{
		if (m_notifText[i][0] == '\0') break;
	}
	if (i >= MAXNOTIF)
	{
		NotifPop();
		i = MAXNOTIF - 1;
	}
	strcpy(m_notifText[i], str);
	m_notifTime = NOTIFDELAY;
	m_pSound->PlayImage(CoopIsTogether() ? SOUND_BLUP : SOUND_TRESOR, POINT( LXIMAGE / 2, LYIMAGE / 2 ), -1);
}

void CDecor::NotifStep()
{
	if (m_notifTime == 0)
	{
		NotifPop();
	}
	else {
		m_notifTime--;
	}
}

