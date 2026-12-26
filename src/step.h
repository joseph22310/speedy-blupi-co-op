// Step.h
//

#ifndef _STEP_H
#define _STEP_H

// Not in the original: the game can run at any number of pictures per second.
//
// The original makes a step every 50 milliseconds: everything goes its way for this time at once. Here a
// step can be made in parts of any length. g_stepFrom and g_stepTo tell which part of the step is made
// now, from 0 to STEPONE. The parts of a step always follow each other without a gap, the first one
// begins at 0 and the last one ends at STEPONE.
//
// - What moves goes StepPart(way), its share of the way for the whole step.
// - What is counted, or happens at a certain moment, is only done once per step: at its end (g_bStepEnd),
//   or at its beginning (g_bStepBegin) if it decides how far something goes in this step.
// - The keys and the collisions are for every part.
//
// So a step in one part is exactly a step of the original, and a step in many parts ends at the same place.

#define STEPONE		50000

// The speed of the level is counted in halves: 2 is the usual one, 3 is x1.5. With such a speed, the level is in the middle
// of a step at the end of every second time.

#define SPEEDONE	2

extern int		g_stepFrom;
extern int		g_stepTo;
extern BOOL		g_bStepBegin;
extern BOOL		g_bStepEnd;
extern int		g_stepClock;	// how much of the step that is being made is already done (0 between two steps)
extern int		g_levelClock;	// the same for the level: it can be stopped in the middle of a step, and then goes on from there
extern int		g_moveClock;	// how much of its last step the level has made: with a faster speed it makes several of them in this time
extern int		g_levelSpeed;	// how many steps the level makes in this time (SPEEDONE for one, or more with a faster speed)
extern int		g_levelBegin;	// how much of its step the level had already made at the beginning of this time
extern int		g_nbReset;		// changes with each StepReset
extern int		g_levelStep;	// counts the steps of the levels
extern BOOL	g_bStepPicture;	// is the next picture the first one of its step?

extern void		StepSet(int from, int to);
extern void		StepReset();
extern int		StepPart(int way);
extern int		StepLevel(int clock);
extern int		StepWay(int way, int time, int total);
extern int		StepShown(int way, int time, int total);
extern BOOL		StepSound();		// in decor.cpp

#endif
