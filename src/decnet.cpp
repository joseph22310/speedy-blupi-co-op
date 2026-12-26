// DecNet.cpp
//

#include "coop.h"
#include "def.h"
#include "decor.h"
#include "misc.h"
#include "network.h"

// The original sends here everything that changes in a battle (NetMessagePush, TreatNetData), and guesses where
// the others go until their next message (DoNetSmooth). Now the battles use the same as the levels for one player
// with others: see share.h and coop.h. CoopFillNet writes the places of the others here, as the original does it with
// m_netBlupiPos, m_netBlupiIcon...: these only have room for MAXNETPLAYER players, and are not used any more.

NetBlupi	g_netBlupi[MAXCOOP];

void CDecor::NetDataFlush()
{
	for (int i = 0; i < MAXCOOP; i++)
	{
		g_netBlupi[i].icon = -1;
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

	for (i = 0; i < MAXCOOP; i++)
	{
		if (g_netBlupi[i].icon != -1)
		{
			// original: 0x415f01
			rect1.left = g_netBlupi[i].pos.x + 16;
			rect1.top = g_netBlupi[i].pos.y + 11;
			rect1.right = g_netBlupi[i].pos.x + DIMBLUPIX - 16;
			rect1.bottom = g_netBlupi[i].pos.y + DIMBLUPIY - 2;
			if (g_netBlupi[i].sec == SEC_CLOUD)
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

// Not in the original: this text is not true any more.

void CDecor::NotifRemove(const char *str)
{
	int i, j;

	for (i = MAXNOTIF - 1; i >= 0; i--)
	{
		if (m_notifText[i][0] == '\0' || strcmp(m_notifText[i], str) != 0) continue;
		for (j = i; j < MAXNOTIF - 1; j++)
		{
			strcpy(m_notifText[j], m_notifText[j + 1]);
		}
		m_notifText[MAXNOTIF - 1][0] = '\0';
	}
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

