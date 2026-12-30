// buildcheck.h
//
#ifndef BUILDCHECK_H
#define BUILDCHECK_H

#include <vector>
#include "build.h"

// Not in the original: what the level check of the editor has found (buildcheck.cpp). aicheck.cpp looks for it, for the player and
// for the AI helper.

struct LevelProblem
{
	int			text;				// what is wrong. It can have two numbers
	int			value, value2;
	int			menu, index;		// this item of the menus, or 0. Its name is above the text
	int			channel, icon;		// its picture
	DWORD		paint;
	RECT		area;				// where it is, in cells. Empty: nowhere
};

#define MAXPROBLEM		200

// time: ms for the ways of Blupi. In a very large level, they aren't looked at to the end then.

extern void		LevelCheck(CDecor* pDecor, std::vector<LevelProblem>* pList, int time);

#endif
