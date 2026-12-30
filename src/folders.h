// Folders.h

#ifndef FOLDERS_H
#define FOLDERS_H

// Not in the original: the folders with own levels, see folders.cpp.

#define MAXFOLDER		99
#define MAXFOLDERNAME	40			// letters

void		FoldersRead(int gamer);
void		FoldersNeed(int gamer);					// only if they are not those of this save
void		FoldersForget();
BOOL		FoldersWrite();
int			FoldersGetNb();							// they have the numbers 1..FoldersGetNb()
const char*	FoldersGetName(int folder);
void		FoldersSetName(int folder, const char* pName);
int			FoldersFind(const char* pName);			// 0: there is none
int			FoldersAdd(const char* pName);			// returns its number, or 0 if there are too many
void		FoldersRemove(int folder);				// its levels are in none then
void		FoldersMove(int from, int to);			// it gets this number
int			FoldersGet(int level);					// in which folder is this level? 0: in none
void		FoldersPut(int level, int folder);
void		FoldersChange(const int* pNew);			// the levels have other numbers now

struct LevelFile				// of an own level
{
	int			number;
	DWORD		size;
	FILETIME	time;
};

int			LevelsFind(int gamer, LevelFile** ppList);	// all of a save, in the order of their numbers. The list must be freed with free
int			LevelsFindNext(int gamer, int number);		// the first number from this one on that has no file, or 0
void		LevelGetPath(int gamer, int level, char* pPath);
BOOL		LevelIsThere(int gamer, int level);
int			LevelsRecycle(int gamer, const int* pList, int nb);	// into the recycle bin. Returns how many are gone
BOOL		LevelsRename(int gamer, const int* pList, int nb, int* pNew);
void		LevelsRepair(int gamer);

#endif
