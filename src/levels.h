// Levels.h

#ifndef LEVELS_H
#define LEVELS_H

// Not in the original: see evlevels.cpp and evimport.cpp.

#define LEVELSY			409		// the buttons below all levels
#define LEVELSPREV		54
#define LEVELSNEXT		94
#define LEVELSFOLDER	242		// a new folder, or another name for this one
#define LEVELSIMPORT	282
#define LEVELSMAPS		322
#define LEVELSDELETE	362

#define IMPORTROWS	6			// folders and zip files on a page
#define IMPORTTOP	74
#define IMPORTSTEP	43
#define IMPORTDOX	352			// the button that imports them
#define IMPORTDOY	332
#define IMPORTFILESY	244			// the buttons to pick files, and folders
#define IMPORTFOLDERY	288

#define MAPSFOLDER	L"Maps"		// in the folder User: the pictures of levels, see evmaps.cpp

const WCHAR*	GetUserFolder();
void			GetFolderText(char* pText);		// "C:\\User"
int				LevelsGetChosen(int* pList);	// what is selected on the page of all levels. pList can be NULL
int				LevelsGetFolder();				// the folder that is open there, or 0

#endif
