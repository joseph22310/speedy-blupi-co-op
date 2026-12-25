// Emote.cpp
//

#include <windows.h>
#include "coop.h"
#include "decor.h"
#include "emote.h"
#include "event.h"

// After BlupiStep, for each part of a step.

void CDecor::EmoteStep()
{
}

void CDecor::EmoteDraw()
{
}

BOOL CEvent::EmoteKey(WPARAM wParam, LPARAM lParam)
{
	return FALSE;
}

void CEvent::EmoteKeyUp(WPARAM wParam)
{
}
