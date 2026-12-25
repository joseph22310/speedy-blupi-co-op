// DecJoin.cpp
//

#include <windows.h>
#include "coop.h"
#include "decor.h"
#include "share.h"

// Not in the original: a player comes into a level that is already running. See coop.h.

// At the end of a step, after CoopStep. For the host: does somebody wait for the state of the level?

void CDecor::JoinStep()
{
}

BYTE* CDecor::JoinSave(int player, int* pSize)
{
	return NULL;
}

BOOL CDecor::JoinLoad(const BYTE* pData, int size)
{
	return FALSE;
}
