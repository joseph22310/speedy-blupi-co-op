// Step.cpp
//

#include <windows.h>
#include "step.h"

int		g_stepFrom = 0;
int		g_stepTo = STEPONE;
BOOL	g_bStepBegin = TRUE;
BOOL	g_bStepEnd = TRUE;
int		g_stepClock = 0;
int		g_levelClock = 0;
int		g_moveClock = 0;
int		g_levelSpeed = 1;
BOOL	g_bStepPicture = TRUE;

// Tells which part of the step is made next.

void StepSet(int from, int to)
{
	g_stepFrom = from;
	g_stepTo = to;
	g_bStepBegin = (from == 0);
	g_bStepEnd = (to == STEPONE);
}

// A level begins: the next part is the beginning of a step.

void StepReset()
{
	g_stepClock = g_levelClock = g_moveClock = 0;
}

// Returns how much of a way is gone in this part of the step. All parts together are exactly the way.

int StepPart(int way)
{
	return (int)((LONGLONG)way * g_stepTo / STEPONE) - (int)((LONGLONG)way * g_stepFrom / STEPONE);
}

// Something needs total steps for its way, and has already made time steps. Returns how far it is at the
// end of this part of the step.

int StepWay(int way, int time, int total)
{
	return (int)((LONGLONG)way * ((LONGLONG)time * STEPONE + g_stepTo) / ((LONGLONG)total * STEPONE));
}

// The same for a picture of the level, which can be drawn at any moment. It does not go further than the end.

int StepShown(int way, int time, int total)
{
	LONGLONG all = (LONGLONG)total * STEPONE;

	return (int)(way * min((LONGLONG)time * STEPONE + g_moveClock, all) / all);
}
