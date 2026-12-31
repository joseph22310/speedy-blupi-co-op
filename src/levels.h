// Levels.h

#ifndef LEVELS_H
#define LEVELS_H

// Not in the original: see evlevels.cpp and evimport.cpp.

#define LEVELSY			409		// the buttons below all levels
#define LEVELSPREV		54
#define LEVELSNEXT		94
#define LEVELSFOLDER	242		// a new folder, or another name for this one
#define LEVELSHUB		282		// a new hub
#define LEVELSIMPORT	322
#define LEVELSMAPS		362
#define LEVELSDELETE	402

#define IMPORTROWS	6			// folders and zip files on a page
#define IMPORTTOP	74
#define IMPORTSTEP	43
#define IMPORTDOX	352			// the button that imports them
#define IMPORTDOY	332
#define IMPORTFILESY	244			// the buttons to pick files, and folders
#define IMPORTFOLDERY	288

#define MAPSFOLDER	L"Maps"		// in the folder User: the pictures of levels, see evmaps.cpp

class CDecor;
struct LevelFile;

enum { LEVEL_BAD, LEVEL_USUAL, LEVEL_BATTLE };

struct LevelInfo				// what doesn't change as long as its file is the same
{
	BOOL		bGood;			// it can be played
	ULONGLONG	mark;			// two levels with the same one are the same, except for their titles
	char		title[100];
};

int				LevelGetKind(int gamer, const LevelFile* pFile);			// levelinfo.cpp, like the next ones
BOOL			LevelIsHub(int gamer, const LevelFile* pFile);
BOOL			LevelGetNames(int gamer, const LevelFile* pFile, const char** ppTitle, const char** ppMaker);	// FALSE: it's damaged
const LevelInfo*	LevelGetInfo(CDecor* pDecor, int gamer, const LevelFile* pFile);
void			LevelsForget();										// they have other numbers now
ULONGLONG		LevelGetMark(const void* pLevel, int size);
BOOL			LevelGetMaker(const void* pLevel, char* pName);				// FALSE: it doesn't tell
void			LevelSetMaker(void* pLevel, const char* pName);
BOOL			LevelPutMaker(const char* pPath, const char* pName);		// for a file, only if it doesn't tell

const WCHAR*	GetUserFolder();
void			GetFolderText(char* pText);		// "C:\\User"
int				LevelsGetChosen(int* pList);	// what is selected on the page of all levels. pList can be NULL
int				LevelsGetFolder();				// the folder that is open there, or 0

#endif
