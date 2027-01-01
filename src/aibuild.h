// AiBuild.h
//

#ifndef AIBUILD_H
#define AIBUILD_H

#include <string>
#include <vector>
#include "aihelp.h"
#include "json.h"
#include "build.h"
#include "buildbox.h"
#include "cannon.h"
#include "custom.h"

// Not in the original: what the AI helper (aihelp.h) can do with the level in the editor.

#define SHOWX			22		// show_items builds in this part of the level for a moment
#define SHOWY			44
#define VIEWX			40		// the usual size of a look at the level
#define VIEWY			28

class CEvent;
struct AiPicture;

enum
{
	AIKIND_BLOCK,		// in CDecor::m_decor
	AIKIND_BACK,		// in CDecor::m_bigDecor
	AIKIND_OBJECT,
	AIKIND_MOVE,		// an object that needs the end of its way
	AIKIND_START
};

struct AiItem
{
	const char*	pName;			// NULL: only a title
	int			menu, index;	// like BuildItem
	int			kind;
	const char*	pAbout;
	const char*	pLooks;			// NULL: there is only one, or nothing to say about them
};

extern const AiItem*	AiItemGet(int i);				// aiitems.cpp
extern const AiItem*	AiItemFind(const char* pName);
extern const AiItem*	AiItemOf(int menu, int index);
extern const char*		AiGetRegion(int region);
extern const char*		AiGetMusic(int music);

// What one operation puts into the level, or changes there.

struct AiPut
{
	const AiItem*	pItem;
	std::vector<int>	look;	// one of these, from 0 on
	int			lift;			// of what a lift is made, see CDecor::m_iconLift
	int			player;			// a start place, from 1 on
	int			dir;
	int			wind;			// cells in front of a fan
	POINT		shift;			// pixels
	BOOL		bEnd;			// it has a way
	BOOL		bNear;			// its end is counted from its own place
	POINT		end;			// a cell
	double		time[4];		// seconds: waits, goes, waits, comes back. -1: as usual
	double		seconds;
	BOOL		bText;
	std::string	text;			// of a sign
	DWORD64		npc;			// what a talking Blupi says, see npc.h. 0: nothing is given
	BOOL		bPaint;
	DWORD		paint;			// see paint.h
	BOOL		bSlime;
	DWORD		slime;			// the color of its slime
	int			length;			// of lightning, or 0
	int			need;			// so many chests for a teleporter, or -1
	int			ghost;			// 0, 1, or -1: as it is
	BOOL		bDoor;			// of a hub, see hub.h. -1: as it is
	int			door;			// its number
	int			level;
	int			free;
	int			channel, icon;	// its picture
	BOOL		bCannon;		// there is something in the next one
	int			cannon[NBCANNONVALUE];	// see cannon.h. NOTGIVEN: as it is
	int			fire;			// steps from one shot to the next, also for enemies. 0: as usual
};
#define NOTGIVEN	(-10000)

// What the player has chosen in the menus of the editor

struct Chosen
{
	int			look[200];
	int			lift;
	int			key, channel, slime, keyMore, chest, time, lightning, gravity, fire, cannonWay;
	DWORD64		cannon;
	BOOL		bBelt;
	int			kind[NBCUSTOMITEM];
	DWORD		paint[MENUCUSTOM + 1][MAXNEXT];
};

// All of this only happens while the player is in the editor and doesn't do anything at this moment (CEvent::AiStep). CDecor and
// CEvent let this class do what the editor itself does.

class AiHelper
{
public:
	static void		CheckFor(CDecor* pDecor, std::vector<struct LevelProblem>* pList, int time);	// aicheck.cpp
	static void		Do(CEvent* pEvent, const std::string& tool, const Json& argument, AiAnswer* pAnswer);
	static RECT		GetTouched();			// what the last edit_level has changed, in cells

protected:
	static CEvent*	m_pEvent;
	static CDecor*	m_pDecor;
	static BOOL		m_bShow;				// show_items is building

	// aibuild.cpp
	static BOOL		IsInside(POINT cel);
	static int		GetIcon(int x, int y);
	static BOOL		IsWall(int icon);
	static BOOL		IsSolid(int x, int y);
	static int		FindIn(POINT cel);
	static BOOL		IsThere(const AiItem* pItem);
	static int*		GetLook(const AiItem* pItem, int lift, int* pNb, int* pBase);
	static int		GetLift(const AiItem* pItem);
	static void		Problem(const char* pText, ...);
	static BOOL		ReadCell(const Json& json, const char* pX, const char* pY, POINT* pCel);
	static BOOL		ReadArea(const Json& json, RECT* pArea);
	static int		CountCells(RECT area);
	static BOOL		ReadView(const Json& json, RECT* pArea);
	static BOOL		ReadCommon(const Json& json, AiPut* pPut);
	static BOOL		ReadPut(const Json& json, AiPut* pPut);
	static void		SetTimes(int rank, const AiPut* pPut);
	static void		SetEnd(int rank, POINT end);
	static void		Shift(int rank, POINT shift);
	static void		TakeText(const Json& json, char* pText, int max);
	static int		TakeEmote(const Json& json);
	static int		TakeNext(const Json& json, int usual, int nb);
	static DWORD64	ReadTalk(const Json& json);
	static void		ReadDoor(const Json& json, AiPut* pPut);
	static void		ReadCannon(const Json& json, AiPut* pPut);
	static void		ChangeCannon(MoveObject* pObject, const AiPut* pPut);
	static void		ChangeDoor(MoveObject* pObject, const AiPut* pPut);
	static void		ChangeObject(int rank, const AiPut* pPut, POINT cel);
	static void		Place(int menu, int index, POINT cel);
	static void		PutStart(const AiPut* pPut, POINT cel);
	static void		PutWind(int look, int nb, POINT cel);
	static BOOL		Put(const AiPut* pPut, POINT cel);
	static void		FixWater(RECT area);
	static void		DoPut(const Json& json);
	static void		DoMap(const Json& json);
	static void		DoErase(const Json& json);
	static void		DoCopy(const Json& json);
	static void		DoSet(const Json& json);
	static void		KeepChosen(Chosen* pChosen, BOOL bBack);
	static void		Edit(const Json& argument, AiAnswer* pAnswer);
	static void		Remember(int step);
	static void		Forget();
	static void		UndoLast(AiAnswer* pAnswer);
	static void		SetLevel(const Json& argument, AiAnswer* pAnswer);

	// aitools.cpp
	static std::string	Describe(int rank);
	static void		GetLevel(AiAnswer* pAnswer);
	static void		ListItems(const Json& argument, AiAnswer* pAnswer);
	static void		ReadLevel(const Json& argument, AiAnswer* pAnswer);
	static BOOL		MakePicture(RECT area, BOOL bGrid, AiPicture* pPicture);
	static void		Look(const Json& argument, AiAnswer* pAnswer);
	static void		ShowItems(const Json& argument, AiAnswer* pAnswer);

	// aicheck.cpp
	static void		Check(AiAnswer* pAnswer);
	static void		Hint(int kind, const char* pText, ...);
	static void		Tell(int text, int menu, int index, int channel, int icon, DWORD paint, RECT area, int value = 0, int value2 = 0);
	static void		TellCell(int text, int x, int y, BOOL bBig = FALSE, int value = 0, int value2 = 0);
	static void		TellObject(int text, int rank, const POINT* pCel = NULL, int value = 0, int value2 = 0);
	static BOOL		HasSwitch(int x, int y);
	static BOOL		IsGround(int x, int y);
	static void		CheckBegin();
	static void		CheckBig();
	static void		CheckBlocks();
	static void		CheckIslands();
	static void		CheckTeleporters(int nbChest);
	static void		CheckObjects();
	static BOOL		IsFree(int x, int y);
	static BOOL		IsStop(int x, int y);
	static void		Fall(int from, int x, int y);
	static void		Walk(int cell);
	static void		Fly(int cell, BOOL bHover);
	static BOOL		WayFind(int rank);
	static void		PrepareWay();
	static void		CheckWay();
};

extern std::string	AiFormat(const char* pText, ...);
extern std::string	AiBase64(const BYTE* pData, int size);
extern BOOL			AiJpeg(const DWORD* pPixel, int dx, int dy, int quality, std::vector<BYTE>* pOut);	// aijpeg.cpp

#endif
