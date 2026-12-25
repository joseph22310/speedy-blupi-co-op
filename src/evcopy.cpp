// EvCopy.cpp
//

#include <windows.h>
#include "coop.h"
#include "def.h"
#include "event.h"

// Not in the original: a copy of the save of the host, for the other players in a game that begins at the hub.

void CEvent::CopyLobby()
{
	SetHide(WM_BUTTON24, TRUE);
}

void CEvent::CopyButton()
{
}
