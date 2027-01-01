// Decor.h
#ifndef DECOR_H
#define DECOR_H

#include <vector>
#include "DEF.H"
#include "coop.h"
#include "jauge.h"
#include "sound.h"
#include "pixmap.h"
#include "network.h"
#include "share.h"
#include "step.h"
#include "solo.h"

/////////////////////////////////////////////////////////////////////////////

#define MAXQUART		595 // original: 441. The last ones are only in own levels, see custom.h (ICON_BLOCKEND)
#define MAXLIVES		10
#define SCROLL_SPEED	8
#define SCROLL_MARGX	80
#define SCROLL_MARGY	40

#define BLUPIFLOOR		2
#define BLUPIOFFY		4 + BLUPIFLOOR
#define BLUPISURF		12
#define RISK_SWIM		-2			// for BattleGetRisk
#define BLUPISUSPEND	12
#define OVERHEIGHT		80

#define TEXTDELAY	   10 // tooltip popup delay
#define NOTIFDELAY		200

typedef struct
{
	short	icon;
	BYTE	flag, red, green, blue;	// not in the original: another color, or nobody touches it. See paint.h
}
Cellule;

extern int*		SecretCrates();	// not in the original: the pictures of crates that look like a block. See decbuild.cpp

typedef struct						// not in the original: the same in a file, or in a message
{
	short	icon;
}
FileCell;

typedef struct
{
	short   type;
	short   stepAdvance;
	short   stepRecede;
	short   timeStopStart;
	short	timeStopEnd;
	short	depth;			// original: not used. In the editor, how far behind other objects it is (see ObjectGetDepth)
	POINT	posStart;
	POINT	posEnd;
	POINT	posCurrent;
	short	step;
	short	time;
	short	phase;
	short	channel;
	short	icon;
	short	unknown2;
}
MoveObject;

typedef struct
{
	char type;
	union {
		char data1;
		char moveObjectSpeed;
	};
	union {
		short data2;
		short posX;
	};
	union {
		short data3;
		short posY;
	};
	union {
		short data4;
		short moveObjectType;
		short soundChannel;
		short ascenseurRank;
		short cloudTeam;
		short decorIcon;
	};
}
NetMessage;

typedef struct
{
	char size;
	char type;
	union {
		short data1;
		short bPause;
		short nbVies;
		short keyPress;
	};
	int time;
	short blupiPosX;
	short blupiPosY;
	short blupiIcon;
	short blupiSec;
	char blupiChannel;
	char blupiTransport;
	char flag;
	char nbMessages;
	NetMessage messages[MAXMESSAGEPERPACKET];
}
NetPacket;

// Not in the original: how large the level is, in cells. It has at least OLDCELX x OLDCELY of them, also if it only is as large
// as the screen (then the width or the height of CDecor::m_dimDecor is 0). See CDecor::SetCells.

extern int		g_celX, g_celY;

// A table with a value for each cell of a level. There are no gaps between its columns: with the usual size, it is exactly like
// the one of the original.

template<class T> struct Grid
{
	int		dimX, dimY;
	T		cell[(MAXCELX + 2) * MAXCELY];	// with some room behind the last column, see CDecor::SetCells

	T*			operator[](int x)		{ return cell + x * dimY; }
	const T*	operator[](int x) const	{ return cell + x * dimY; }
	int			GetNb() const			{ return dimX * dimY; }
	int			GetSize() const			{ return dimX * dimY * sizeof(T); }
	BOOL		IsSameDim(const Grid& other) const	{ return dimX == other.dimX && dimY == other.dimY; }

	void SetDim(int x, int y)
	{
		dimX = x;
		dimY = y;
	}

	void Copy(const Grid& from)
	{
		dimX = from.dimX;
		dimY = from.dimY;
		memcpy(cell, from.cell, GetSize());
	}
};

typedef struct
{
	short majRev;
	short minRev;
	short reserve1[100];
	POINT posDecor;
	POINT dimDecor;
	short world;
	short music;
	short region;
	short reserve2[51];
	POINT blupiPos[4];
	int blupiDir[4];
	char name[100];
	short reserve3[196];
}
DescFile;

#define LEVELDIMX		reserve2[2]	// not in the original: how many cells it has, if it is a large one. Never in a file, see levelbig.cpp
#define LEVELDIMY		reserve2[3]
#define LEVELHUB		reserve2[6]	// not in the original: has it doors to other levels? See hub.h
#define LEVELPLACE		reserve2[7]	// not in the original: only in a file that is exported with its hub, the number that it had. See hubzip.cpp
#define LEVELNUMBER		reserve2[4]	// not in the original: and [5], a number that only this level has, or 0. See buildsave.cpp

#define LEVELMAKER		reserve1[2]	// not in the original: and what follows, who has made it. See levelinfo.cpp

#define FILE_BATTLE		1		// not in the original, in reserve2[1]: a level of the player that is made for battles

// Not in the original: a level for battles can have start places and personal bombs for the teams 5 to 8 too. They are at
// the beginning of DescFile::reserve3, where the original has nothing. It doesn't look at them, and neither does an older
// version: for these, such a bomb is one of the team that shares its place (team 1 for team 5, and so on).

#define TEAMS_MAGIC		0x3853

typedef struct
{
	short magic;			// TEAMS_MAGIC, or nothing of this is there
	short bUse;				// in a level that comes from the host: do all players know this?
	short starts;			// which teams have a place of their own: bit 4 is for team 5, bit 7 for team 8
	short coop;				// not for a battle: which players have a start place of their own in co-op, bit 1 is for the second color. See StartChoose
	POINT blupiPos[NBTEAM - MAXTEAM];
	int blupiDir[NBTEAM - MAXTEAM];
	BYTE bomb[OLDOBJECT / 8 + 1];	// a bit for each object: it is a bomb of the other team, 4 numbers higher
}
LevelTeams;

// Not in the original: a level can have more than OLDOBJECT objects. The others come behind the usual end of its file, after
// this. The original doesn't look at them, and neither does an older version: these only show the first ones.

#define MORE_MAGIC		0x65726F4D

typedef struct
{
	DWORD magic;
	int nb;					// 0: only some more places in m_moveObject, see ObjectsPack
	int reserve[2];
}
MoreObjects;

typedef struct
{
	int lg;
	int majRev;
	int minRev;

	short reseve1[100];

	short decor[OLDCELX][OLDCELY];
	short bigDecor[OLDCELX][OLDCELY];
	char balleTraj[OLDTRAJ];
	char moveTraj[OLDTRAJ];
	MoveObject moveObject[OLDOBJECT];

	short reseve2[100];

	POINT posDecor;
	POINT dimDecor;
	int phase;
	int term;
	int music;
	int region;
	int time;
	char missionTitle[100];

	short reseve3[100];

	int nbRankCaisse;
	int rankCaisse[OLDOBJECT];
	int nbLinkCaisse;
	int linkCaisse[OLDOBJECT];

	short reseve4[100];

	POINT blupiPos;
	POINT blupiValidPos;
	int blupiAction;
	int blupiDir;
	int blupiPhase;
	POINT blupiVitesse;
	int blupiIcon;
	int blupiSec;
	int blupiChannel;
	POINT blupiVector;
	int blupiTransport;
	BOOL blupiFocus;
	BOOL blupiAir;
	BOOL blupiHelico;
	BOOL blupiJeep;
	BOOL blupiTank;
	BOOL blupiSkate;
	BOOL blupiNage;
	BOOL blupiSurf;
	BOOL blupiVent;
	BOOL blupiSuspend;
	BOOL blupiJumpAie;
	BOOL blupiShield;
	BOOL blupiPower;
	BOOL blupiCloud;
	BOOL blupiHide;
	POINT blupiPosHelico;
	POINT blupiPosMagic;
	BOOL blupiRestart;
	BOOL blupiFront;
	int blupiBullet;
	int blupiCle;
	int blupiPerso;
	int blupiNoBarre;
	int blupiTimeShield;
	int blupiTimeFire;
	int blupiTimeOuf;
	int blupiActionOuf;
	int blupiFifoNb;
	POINT blupiFifoPos[MAXFIFOPOS];
	BOOL blupiInvert;
	BOOL blupiBalloon;
	BOOL blupiOver;
	BOOL blupiEcrase;
	int blupiTimeNoAsc;
	int blupiDynamite;

	short reseve5[82];

	POINT blupiStartPos[MAXTEAM];
	int blupiStartDir[MAXTEAM];

	short reseve6[100];

	BOOL jaugeHide[2];
	BOOL jaugeType[2];
	BOOL jaugeLevel[2];
	int blupiLevel;
	int energyUnused;

	short reseve7[100];

	BOOL playHelicoHigh;
	BOOL playHelicoLow;
	BOOL playJeepHigh;
	BOOL playJeepLow;

	short reseve8[100];

	BOOL bFoundCle;
	BOOL bPrivate;
	BOOL bCheatDoors;
	BOOL bSuperBlupi;
	BOOL bDrawSecret;
	BOOL bJoystick;
	BOOL bDemoPlay;
	int mission;
	char doors[200];
	int nbVies;
	int nbTresor;
	int totalTresor;
	int goalPhase;

	short reseve9[100];

	BOOL scrollFollow;
	POINT scrollPoint;
	POINT scrollAdd;

	short reseve10[100];

	int voyageIcon;
	int voyageChannel;
	int voyagePhase;
	int voyageTotal;
	POINT voyageStart;
	POINT voyageEnd;

	short reseve11[100];

	int decorAction;
	int decorPhase;

	short reseve12[100];
}
DescGameFile;

// Size of the part of the level that is drawn (LXIMAGE x LYIMAGE in the original).
extern POINT g_viewDim;
extern int GetSign(int icon); // the number of the door that has this sign, or -1 (DecBlock.cpp)

struct BattleWalk; // not in the original, see decbattle.cpp
// What the box above an item in the editor is for, see buildcustom.cpp.

struct BoxItem
{
	int		kind;			// BOX_...
	POINT	cel;			// a block is there
	BOOL	bBig;			// in m_bigDecor
	int		type;			// or this object, which begins there
	POINT	pos;
	BOOL	bSlime;			// the color is that of its slime, for what also has its own one
};

struct BuildState;
struct BuildItem; // not in the original, see build.h, like the next ones
struct BuildLook;
struct BuildPiece;

struct NestSwarm;	// deccustom.h

class CDecor
{
	friend class AiHelper;		// not in the original, see aibuild.h

public:
	CDecor();
	~CDecor();

	// Decor.cpp
	void	Create(HWND hWnd, CSound *pSound, CPixmap *pPixmap,
		CNetwork *pNetwork);
	BOOL	LoadImages();
	void	InitGamer();
	void	InitDecor();
	void	SetTime(int time);
	int	    GetTime();
	void	PlayPrepare(BOOL bTest);
	void	BuildPrepare();
	void	UndoOpen(int level);	// decundo.cpp, not in the original
	void		UndoForget();
	void	UndoClose();
	void	SetPlaces(int nb);
	BOOL	MorePlaces();
	void	PlayPlaces();
	void	UndoKeep(BuildState* pState);
	void	PaintClean();
	void	UndoTake(const BuildState* pLevel);
	void	UndoLook(RECT area);
	void	UndoStroke();
	void	UndoBefore();
	void	UndoAfter(BOOL bDelete, BOOL bEdges = TRUE);	// bEdges: see EdgeFollow
	BOOL	UndoIsPossible(BOOL bRedo);
	BOOL	Undo(BOOL bRedo);
	void	UndoCancel();
	int		UndoGetStep();
	int		UndoGetChange();
	void	TurnBegin();		// for CEvent::BuildTurn
	void	TurnEnd();
	BOOL	TurnIsLast();
	void	TurnBack();
	BOOL	LevelTour(int what);	// for the tutorial, see buildtour.h
	BOOL	BuildPick(POINT pos, BuildItem* pItem);	// decbuild.cpp, not in the original
	void	BuildUse(const BuildItem* pItem);
	void	BuildGetNext(int menu, int index, BuildItem* pItem);
	int		BuildGetLooks(int menu, int index, BuildLook* pLook);	// buildlook.cpp
	BOOL	BuildHasStart(int team);
	int		BuildCount();
	int		ChestCount();						// chest.cpp, like the next ones
	void	ChestTakeOthers(int rank);
	void	ChestDrawLines();
	BOOL	IsField(POINT pos, BOOL bAlways);	// electric.cpp, like the next ones. bAlways: also if it is off
	void	FieldGetArea(POINT cel, std::vector<POINT>* pList, std::vector<BYTE>* pSeen);
	BOOL	FieldIsHeld(const std::vector<POINT>* pList);
	void	FieldSwitch(BOOL bOn, POINT cel, BOOL bTimed);
	void	FieldDraw(int x, int y, POINT pos);
	void	FieldAdapt(POINT cel);
	void	PlaceBomb(POINT cel, int kind, BOOL bMix);
	void	ElectricDie(BOOL bBomb);
	void	SlimeDie();
	BOOL	SubIsWater(POINT pos);				// submarine.cpp, like the next ones
	BOOL	SubIsPlace(POINT pos);
	BOOL	SubIsFree(POINT pos);
	void	SubAdapt(MoveObject* pObject);
	void	SubEnter(int num);
	void	SubLeave();
	void	SubExplode();
	void	SubDie(int stat);
	void	SubTouch();
	BOOL	SubIsNear(int num);
	void	SubMove(POINT* pEnd, BOOL bSpeed);
	void	SubShoot();
	void	SubLimit(POINT wanted, POINT* pEnd);
	void	SubDraw(CPixmap* pPixmap, int dest, int channel, int icon, POINT pos);
	int		BuildCellDim();
	BOOL	BuildIsLift();
	void	BuildNoLift();
	RECT	BuildGetAll();
	RECT	BuildGetView();
	void	BuildLookAt(POINT cel);
	BOOL	BuildCanScroll(BOOL bVertical);
	void	BuildCopy(RECT area, BuildPiece* pPiece, BOOL bAll = FALSE);
	void	BuildLightning(RECT area);		// lightning.cpp, like the next ones
	int		LightningGetLength(POINT cel);
	void	LightningSetLength(POINT cel, int length);
	void	LightningPlace(POINT cel, int length);
	void	LightningRemove(POINT cel, int icon);
	void	LightningFill(POINT cel);
	void	LightningAdapt(POINT cel);
	BOOL	LightningIsNear(POINT cel, POINT blupi, BOOL* pbSound);
	BOOL	LightningIsAcross(POINT pos, BOOL bAlways);
	void	BuildEdges(RECT area);
	void	BuildErase(RECT area, BOOL bEnds);
	void	BuildClear(RECT area);
	BOOL	BuildPaste(const BuildPiece* pPiece, POINT cel, BOOL bAll, BOOL bStarts);
	int		BuildFindLift(POINT pos, BOOL* pbEnd);
	BOOL	BuildIsMoving(int rank);
	void	BuildMoveLift(int rank, BOOL bEnd, POINT place);
	int		BuildFindAt(POINT pos, int* pPart);	// buildfree.cpp, like the next ones
	int		BuildFindStart(POINT pos);
	BOOL	PickGetOwn(POINT pos, DWORD* pRgb);		// buildpick.cpp
	BOOL	PickGetRect(POINT pos, RECT* pRect);
	void	PickDraw();
	int		BuildFindStill(POINT pos);
	BOOL	BuildIsCrate(POINT pos);
	int		BuildFindSlime(POINT pos);
	POINT	GetObjectPlace(int rank)	{ return m_moveObject[rank].posStart; }
	void	BuildSetLift(int rank);
	BOOL	BuildPlaceWay(POINT place, int menu, int index);
	POINT	BuildSnap(POINT pos, int grid);
	void	BuildPlaceBegin(POINT place, int grid, int menu, int index);
	void	BuildPlaceEnd(POINT place);
	void	BlockDelete(POINT cel);
	BOOL	BlockIsWall(POINT cel);
	BOOL	WaterHasSurface(POINT cel);
	void	ObjectMoveTo(int rank, POINT pos);
	void	ObjectRemove(int rank);
	BOOL	BuildDeleteFirst(POINT pos);
	void	BuildDeleteNear(POINT pos);
	BOOL	BuildDragBegin(POINT pos);
	void	BuildDragDrop();
	int		BuildDragFind();
	BOOL	BuildDragHides(int rank);
	POINT	BuildGetDragPos();
	void	BuildDrawDrag();
	void	BuildGetEnds(int rank, POINT* pStart, POINT* pEnd);
	void	BuildDrawPaths(POINT posDecor);
	RECT	BuildToScreen(RECT area);
	void	BuildDrawPiece(const BuildPiece* pPiece, POINT origin, BOOL bThumb);
	POINT	BuildThumb(int thumb, const BuildPiece* pPiece, double cell);
	int		BuildFindAll(POINT pos, int* pRank, int max);	// buildfree.cpp
	BOOL	BuildTakeObject(int rank, BuildItem* pItem);
	BOOL	BuildTakeBlock(BOOL bBig, POINT cel, BuildItem* pItem);
	int		BuildPickAll(POINT pos, struct PileItem* pItem, int max);
	BOOL	LayerHides(int layer);	// buildlayer.cpp
	BOOL	LayersKeep();			// decundo.cpp
	void	TraceStep();			// buildtrace.cpp, like the next one
	void	TraceDraw();
	BOOL	BuildDraw();
	void	BuildTestAt(POINT cel);
	void	BuildTestBegin();
	int		IsTerminated();
	void	MoveStep();
	void	MoveStepDemo();
	void	MoveStepSolo();			// solo.cpp, not in the original, like the next ones
	void	StateList(StateMove move);
	void	StateHold();
	void	StateRelease();
	void	StateLimit();
	void*	StateTake(int* pNb);
	BOOL	StatePut(const void* pData, int nb);
	void	SoloBegin();
	void	SoloCount();
	void	PutLevel(int gamer, int mission);
	void	PutDress();
	void	GhostBegin(int gamer, const char* pName, BOOL bSaved);	// see ghost.h
	void	GhostGetPlace(Place16* pX, Place16* pY, short* pIcon, BYTE* pChannel, BOOL* pbFront);
	void	GhostDraw(POINT posDecor, BOOL bFront);
	int		GetSoloMission();
	int		GetKeys();
	void	SoloDress();
	void	SoloRewind();
	void	SoloState(const void* pState);
	void	SoloDifferent(const DWORD* pNow, const DWORD* pThen);
	void	SoloPrepare();
	void	SoloRun();
	void	SoloKeep();
	void	SoloWhole();
	void	SoloSeek(int step);
	void	SoloSounds(BOOL bOn);
	int		GetBlupiChannelStandard();
	int		GetBlupiChannelActual();
	int		GetIconPerso();
	int		GetChannelColor(int channel);
	int		GetIconColor();
	void	GetIconPerso(int* pChannel, int* pIcon);
	int		GetVoyageIcon();
	int		GetVoyageChannel();
	void	Build(RECT rect);
	void	DrawInfo();
	POINT	DecorNextAction();
	void	DecorEndAction();
	void	PictureNext();
	void	PictureBegin();
	void	PictureEnd();
	void	PictureReset();
	int		PictureTime();
	void	VoyageSmoke();
	void	VoyageSmokeAt(POINT pos, int phase);
	void	KeyChange(int keys);
	void	SetJoystickEnable(BOOL bJoystick);
	void	SetDemoPlay(BOOL param_1);
	void	PlaySound(int sound, POINT pos, BOOL bLocal);
	void	PlaySound(int sound, POINT pos); // hack
	void	StopSound(int sound);
	void	AdaptMotorVehicleSound(POINT pos);
	void	ChangePhase(int phase);

	int		GetRegion();
	void	SetRegion(int region);
	int		GetMusic();
	void	SetMusic(int music);
	int		GetTune();			// not in the original: what is really played, also an own one (tune.h)
	void	SetTune(int tune);
	DWORD	GetLevelNumber();
	void	SetLevelNumber(DWORD number);
	const char*	GetMaker();
	void	SetMaker(const char* pName);
	POINT	GetCamera();
	void	SetCamera(POINT pos);
	POINT	GetDim();
	void	SetDim(POINT dim);
	int		GetNbVies();
	void	SetNbVies(int nbVies);
	BOOL	GetPause();
	void	ChangePause(BOOL bPause);
	void	GetDoors(BYTE *doors);
	void	SetDoors(BYTE* doors);
	void	SetAllMissions(BOOL bAllMissions);
	void	CheatAction(int cheat);
	int		GetCheatState(int cheat);
	BOOL	GetSuperBlupi();
	void	SetSuperBlupi(BOOL bSuperBlupi);
	BOOL	GetDrawSecret();
	void	SetDrawSecret(BOOL bDrawSecret);
	void	SetBuildOfficialMissions(BOOL bBuildOfficialMissions);
	BOOL	GetNetDebug();
	void	SetNetDebug(BOOL bNetDebug);
	void	SetMulti(BOOL bMulti);
	void	SetTeam(int team);
	POINT	VoyageGetPosVie(int nbVies);
	void	VoyageInit(POINT start, POINT end, int icon, int channel);
	int		LivesComing();
	void	VoyageStep();
	void	VoyageDraw();
	BOOL	DrawMap(BOOL bPlay, int team);

	// DecBlock.cpp
	BOOL	BlitzActif(POINT cel);
	int		SoundEnviron(int sound, int obstacle);
	int		IsWorld(POINT pos);
	void	ActiveSwitch(BOOL bState, POINT cel, int late = 0);
	int	GetTypeBarre(POINT pos);
	BOOL	IsLave(POINT pos);
	BOOL	IsPiege(POINT pos);
	BOOL	IsGoutte(POINT pos, BOOL bAlways);
	BOOL	IsScie(POINT pos);
	BOOL	IsSwitch(POINT pos, POINT *outCelSwitch);
	BOOL	IsEcraseur(POINT pos);
	BOOL	IsBlitz(POINT pos, BOOL bAlways);
	BOOL	IsRessort(POINT pos);
	BOOL	IsTemp(POINT pos);
	BOOL	IsBridge(POINT pos, POINT *outCelBridge);
	int		IsDoor(POINT pos, POINT *outCelPorte);
	int		IsTeleporte(POINT pos, BOOL bAlways = FALSE);	// bAlways: also if there are not enough chests yet
	BOOL	SearchTeleporte(POINT pos, POINT *newpos);
	BOOL	IsSurfWater(POINT pos);
	BOOL	IsDeepWater(POINT pos);
	BOOL	IsOutWater(POINT pos);
	BOOL	IsPassIcon(int icon);
	BOOL	IsBlocIcon(int icon);
	BOOL	IsVentillo(POINT pos);
	void	ModifDecor(POINT pos, int icon, BOOL bMulti=TRUE);
	BOOL	IsRightBorder(int x, int y, int dx, int dy);
	BOOL	IsFromage(POINT cel);
	BOOL	IsGrotte(POINT cel);
	void	AdaptMidBorder(POINT cel);
	void	AdaptBorder(POINT cel);

	// DecDesign.cpp
	POINT	ScreenPosToCelPos(POINT pos);
	void	SetCelHiliFromScreenPos(POINT pos);
	void	SetIconLiftAndStuff(int _foo, int _bar);
	void	DeleteCel(POINT cel);
	void	PlaceDecor(short *pCel, int *pTable, int *pLastIndex, int fwKeys, BOOL bMix, BOOL bRand);
	void	PlaceDecor1(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor2(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor3(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor4(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor5(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor6(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor7(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor8(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor9(POINT cel, int index, int fwKeys, BOOL bMix);
	void	PlaceDecor10(POINT cel, int index, int fwKeys, BOOL bMix);
	char*	GetMissionTitle();
	void	SetMissionTitle(char *str);

	// DecBlupi.cpp
	void	BlupiSearchIcon();
	BOOL	BlupiIsGround();
	RECT	BlupiRect(POINT pos);
	int		BlupiOutWater(int dy);	// not in the original
	void	BlupiAdjust();
	BOOL	BlupiBloque(POINT pos, int dir);
	void	BlupiStep();
	void	BlupiDead(int action, int action2);
	POINT	GetPosDecor(POINT pos);
	POINT	GetPosView();
	POINT	GetPosView(POINT pos);
	POINT	GetPosExact(POINT pos);
	void	ViewKeep(POINT place, POINT pos);
	BOOL	ViewHasPos(POINT pos);
	POINT	ViewLimitPos(POINT pos);
	void	ViewDrawEdges(POINT posDecor);
	void	VoyageDrawView(int phase);
	void	ScrollView(int x, int y);
	POINT	GetPosSound(POINT pos);
	void	BlupiAddFifo(POINT pos);
	BOOL	DecorDetect(RECT rect, BOOL bCaisse=TRUE);
	void	GetBlupiInfo(BOOL *pbHelico, BOOL *pbJeep, BOOL *pbSkate,
		BOOL *pbNage);

	// DecMove.cpp
	BOOL	TestPath(RECT rect, POINT start, POINT *end);
	void	MoveObjectPollution();
	void	MoveObjectPlouf(POINT pos);
	void	MoveObjectTiplouf(POINT pos);
	void	MoveObjectBlup(POINT pos);
	void	FlushBalleTraj();
	void	SetBalleTraj(POINT pos);
	BOOL	IsBalleTraj(POINT pos);
	void	FlushMoveTraj();
	void	SetMoveTraj(POINT pos);
	BOOL	IsMoveTraj(POINT pos);
	int		SearchDistRight(POINT pos, POINT dir, int type);
	void	StartSploutchGlu(POINT pos);
	BOOL	ObjectStart(POINT pos, int type, int speed);
	BOOL	ObjectStart(POINT pos, int type, int speed, BOOL bMulti);
	BOOL	ObjectDelete(POINT pos, int type, BOOL bMulti = TRUE);
	void	MoveObjectStep();
	void	MoveObjectStepLine(int i);
	void	MoveObjectStepIcon(int i);
	void	DynamiteStart(int i, int dx, int dy);
	int		AscenseurDetect(RECT rect, POINT oldpos, POINT newpos);
	void	AscenseurVertigo(int i, BOOL *pbVertigoLeft, BOOL *pbVertigoRight);
	BOOL	AscenseurShift(int i);
	BOOL	HasFirstLook();
	BOOL	HasFirstRules();
	void	AscenseurSynchro(int i);
	void	UpdateCaisse();
	BOOL	TestPushCaisse(int i, POINT pos, BOOL bPop);
	BOOL	TestPushOneCaisse(int i, POINT move, int b);
	void	SearchLinkCaisse(int rank, BOOL bPop);
	BOOL	AddLinkCaisse(int rank);
	int		CaisseInFront();
	int		CaisseGetMove(int max);
	BOOL	MockeryDetect(POINT pos);
	BOOL	BlupiElectro(POINT pos);
	void	MoveObjectFollow(POINT pos);
	int		MoveObjectDetect(POINT pos, BOOL *pbNear);
	int		MoveAscenseurDetect(POINT pos, int height);
	int		MoveChargeDetect(POINT pos);
	int		MovePersoDetect(POINT pos);
	int		MoveBalleDetect(POINT pos);
	int		MoveObjectDelete(POINT pos);
	int		MoveObjectFree();
	int		SortGetType(int type);
	void	MoveObjectSort();
	void	MoveObjectPriority(int i);
	int		MoveObjectSearch(POINT pos, int type);

	// DecCustom.cpp (not in the original): the items of custom.h
	BOOL	CustomIsLevel();
	int		KeyGetAll();
	int		GetCellIcon(int x, int y);
	int		IceGetWay(int walk, POINT pos, BOOL bHeld);
	BOOL	IceIsUnder(POINT pos);
	BOOL	IceIsSliding();
	BOOL	OneWayIsOpen(int icon, int x, int y);
	int		OneWayGetPicture(int icon, int x, int y);
	void	CustomInit();
	void	NpcReset();
	void	NpcUpdate();
	void	NpcBegin(int rank);
	void	NpcLeave(int rank);
	BOOL	NpcFollow();
	void	NpcPlayStep();
	void	NpcQuiet(int play);
	void	NpcShow(POINT place, int emote, int then, BOOL bOnce);
	void	NpcCalm(POINT place);
	void	NpcGoTo(int box);
	void	NpcGoOn();
	BOOL	NpcIsMine();
	BOOL	NpcKey(WPARAM key, BOOL bRepeat);
	UINT	NpcStick(UINT key);
	void	NpcDraw(int i, POINT pos);
	void	NpcDrawInfo();
	int		HubGetFree();					// buildhub.cpp, like the next ones: see hub.h
	int		HubFind(int level);
	BOOL	HubIs();
	BOOL	HubGetAt(int rank, struct HubDoor* pDoor);
	BOOL	HubGetKeep();
	void	HubSetKeep(BOOL bKeep);
	int		HubPlace(POINT cel, int index);
	BOOL	HubDrop(POINT pos, int level, int index);
	BOOL	HubSetPicture(const BoxItem* pItem, int channel, int icon, DWORD paint);
	int		HubGetValue(int rank, int row);
	void	HubSetValue(int rank, int row, int value);
	void	HubDrawInfo();
	BOOL	HubGetGateText(POINT cel, char* pText);	// hubplay.cpp
	void	HubBuild(const char* pName, const int* pLevel, const BYTE* pbHub, int nb);	// hubnew.cpp
	int		HubGetRank(POINT pos);			// hubplay.cpp, like the next ones: see hubgame.h
	int		HubAt(POINT pos);
	BOOL	HubHasDoor(int to);
	void	HubPrepare(BOOL bSaved = FALSE);
	void	HubOpenAll(BOOL bAll = FALSE);
	void	HubEnter(BOOL bOn, int from, const BYTE* pPlace = NULL);
	void	HubResume(BOOL bOn);
	int		HubGetGateDoor(POINT cel);
	void	HubGates();
	void	HubStep();
	BOOL	HasFoundKey() { return m_bFoundCle; }
	BOOL	NpcSet(const BoxItem* pItem, DWORD64 key, BOOL bNew);
	void	NpcOpen(const BoxItem* pItem);
	void	EmoteShow(int emote, double time, POINT pos);
	void	CustomPrepare();
	void	CustomStep();
	void	CustomStepIcon(int i);
	void	FireStep(int i);				// cannon.cpp, like the next two
	void	CannonStep(int i);
	BOOL	CannonFind(POINT middle, int most, POINT* pTo);
	void	CannonAim(int i);
	void	CannonShoot(int i, POINT to);
	BOOL	ShotStart(POINT pos, POINT end, int dist);
	void	CustomDraw(int i, int channel, POINT pos);
	void	CustomDrawBack(POINT posDecor);
	void	CustomDrawInfo();
	int		AirGetHeight(POINT cel);
	BOOL	AirIsHere(POINT pos);
	void	AirUse();
	void	AirDraw(POINT posDecor);
	int		SlimeGetShot();
	int		SlimeGetOn(int player, int channel, int icon);
	int		TeamGetSwitch(POINT pos, POINT* pCel);
	BOOL	TeamGetPlayer(int player, POINT* pPos);
	int		TeamCount(int color, int* pNeed);
	BOOL	TeamIsHeld(POINT cel);
	void	TeamStep();
	int		TimedFind(POINT pos);
	int		TimedFindCel(POINT cel);
	BOOL	TimedPress(int rank, int* pLate);
	void	TimedStep(int rank);
	BOOL	TimedIsOff(int x, int y);
	void	SwitchRow(BOOL bState, POINT cel, BOOL bTimed = FALSE);
	void	SawSwitch(int rank, BOOL bOn);
	void	SawShift(int rank, int steps);
	int		SawCount(POINT cel, BOOL bOn, int from, int without, BOOL* pbOn);
	void	SawCorrect(int index);
	BOOL	SawIsHere(POINT pos);
	void	NestStep(int rank);
	void	NestBegin();
	void	NestBreak(int rank, BOOL bMine);
	void	NestRelease();
	void	SwarmChoose(POINT pos, NestSwarm* pSwarm);
	void	SwarmPut(int id, int type, POINT pos, const NestSwarm* pSwarm, int late);
	void	SignGetText(POINT place, char* pText);
	BOOL	SignSetText(POINT place, const char* pText);
	void	CustomRemoveNewest();
	void	CustomRemoveLatest();
	void	CustomRemoveTurned();
	void	CustomRemoveFar();
	void	CustomRemoveAll(BOOL bNew);
	void	GhostHide();
	void	GhostShow();
	int		GetShownCell(int x, int y);
	int		IceGetShape(int x, int y);
	BOOL	PaintIsLevel();
	DWORD	GetPaintOf(const MoveObject* pObject);
	void	DrawBlock(int x, int y, int icon, POINT pos);
	void	GhostDrawFrames(POINT posDecor);
	BOOL	EnterHasExit(POINT cel);
	void	TeleAdapt();		// see teleport.h
	void	TeleSetAll(POINT cel, int need);
	BOOL	TeleportIs(POINT cel);	// buildjump.cpp
	BOOL	TeleportGetOther(POINT cel, POINT* pOther);
	int		CustomFind(POINT cel, int type);	// buildcustom.cpp: the editor
	int		CustomPlace(POINT cel, int type, int icon);
	int		SlimeFind(POINT cel);
	void	PlaceWater(POINT cel, int color, BOOL bMix);
	void	PlaceWay(POINT cel, int index);
	void	PlaceDecor11(POINT cel, int index, int fwKeys, BOOL bMix);
	int		BoxFind(const BoxItem* pItem);
	BOOL	BoxGetAt(POINT pos, BOOL bSlime, BOOL bPaint, BoxItem* pItem, POINT* pAnchor);
	BOOL	BoxGetBlockAt(POINT cel, BOOL bPaint, BoxItem* pItem, POINT* pAnchor);
	int		BoxGetRows(const BoxItem* pItem, int* pRow);
	int		BoxGetCycle(const BoxItem* pItem);
	BOOL	BoxHasSlime(const BoxItem* pItem, BOOL bSlime);
	int		BoxGetValue(const BoxItem* pItem, int row);
	int		BoxGetSwatch(const BoxItem* pItem);
	void	BoxGetTitle(const BoxItem* pItem, char* pText);
	void	BoxSetValue(const BoxItem* pItem, int row, int value, const char* pText, BOOL bNew);
	void	PaintPlaced(POINT cel, int menu, int index, int old, int oldBig);	// buildpaint.cpp
	void	EdgeAppears(POINT cel, int old);
	void	EdgeSet(POINT cel, DWORD paint);
	void	EdgeFollow(const BuildState* pBefore);
	const Cellule*	GetCell(POINT cel, BOOL bBig = FALSE);	// an empty one if it is outside
	Cellule*	BoxGetCell(const BoxItem* pItem);
	BOOL	BoxHasPaint(const BoxItem* pItem);
	DWORD	BoxGetPaint(const BoxItem* pItem);
	void	BoxSetPaint(const BoxItem* pItem, DWORD paint, BOOL bNew);
	DWORD	BoxGetUsual(const BoxItem* pItem);
	BOOL	PencilGetAt(POINT pos, BoxItem* pItem, POINT* pAnchor);	// buildpencil.cpp
	void	PencilPut(const BoxItem* pItem, DWORD paint);
	BOOL	PencilIsIn(const BoxItem* pItem, void* pKind, POINT cel);
	void	PencilConnect(const BoxItem* pItem, int range, BOOL bNow);
	void	PencilPutAll(DWORD paint);
	void	PencilFill(RECT area, DWORD paint);
	void	PencilDraw();
	void	DrawAround(BOOL (*pIsIn)(int x, int y), COLORREF color);
	POINT	FillGetCel(POINT pos);			// buildfill.cpp
	int		FillFind(POINT cel, BOOL bNow);
	void	FillEmpty();
	void	FillDraw();
	void	LineDraw(POINT cel);	// buildline.cpp
	int		PlaceGetRank(const BoxItem* pItem);	// buildplace.cpp, like the next ones
	BOOL	PlaceFollow(BoxItem* pItem);
	int		PlaceGetRows(const BoxItem* pItem, int* pRow);
	int		PlaceGetValue(const BoxItem* pItem, int row);
	void	PlaceSetValue(int row, int value, BOOL bNew);
	BOOL	PlaceGetAt(POINT pos, BoxItem* pItem, POINT* pAnchor);
	void	PlaceDraw();
	void	PlaceDrawMouse();
	BOOL	PlaceIsSame(int rank, const MoveObject* pObject);
	int		PlaceTake(const RECT* pArea, POINT pos);
	void	PlaceMove(POINT way);
	int		PlaceAlign(int how);
	void	BuildDropGoal(POINT place);		// buildfree.cpp
	int		BuildCountGoals();
	void	CountMake();						// all items of the level, see buildcount.cpp
	void	CountFind(int key);
	int		SwapFind(int key, BOOL bWay);
	void	SwapErase();
	void	SwapBegin();
	BOOL	SwapTake(int place, BOOL bWay);
	void	SwapEnd();
	void	SwapOpen(POINT cel, BOOL bOpen);
	void	SignDrawText(POINT cel, int part);
	void	SignDraw();

	// DecCoop.cpp (not in the original)
	BYTE*	CoopReadLevel(int gamer, int mission, int* pSize, BOOL* pbOriginal);
	BOOL	CoopIsLevel(int gamer, int mission);
	BOOL	CoopIsCustom(int gamer, int mission, BOOL bBattle = FALSE);
	BYTE*	ReadLevelData(const BYTE* pData, int size, int* pSize);
	void	CoopStep();
	void	CoopFillNet();
	POINT	CoopGetPos(const CoopSample* pSample);
	BOOL	CoopGetBlupiPos(int player, POINT* pPos, CoopSample* pSample, BOOL bHidden = FALSE);
	BOOL	CoopGetBlupi(int player, POINT* pPos, CoopSample* pSample, BOOL bHidden = FALSE);
	void	CoopDraw(POINT posDecor, BOOL bFront);
	void	CoopSounds();
	void	AngelDraw(POINT posDecor);
	void	AngelSmoke();
	void	CoopDrawNames();
	void	CoopDrawBubbles(const int* pTop, const RECT* pList, int nb);
	void	CoopTell(int text, const char* pName = "");
	void	CoopWarp();
	void	CoopFall();
	void	CoopGetEnd(int* pWay, int* pNumber);
	void	CoopLookAtStart();
	void	CoopSetAllDoors(BOOL bOpen);
	BOOL	CoopGetAllDoors();

	// DecBattle.cpp (not in the original)
	void	BattleReadTeams(const LevelTeams* pTeams);
	void	BattleReadBombs(const LevelTeams* pTeams);
	void	BattleSameBombs();
	void	BattleWriteTeams(DescFile* pDesc, MoveObject* pObject);
	void	FillDesc(DescFile* pBuffer);
	void	SetCells(POINT dim);
	void	Resize(POINT dim);
	POINT	GetNeed();
	BOOL	IsBig();
	BYTE*	MakeLevel(int* pSize);
	BOOL	WriteBigGame(FILE* file);
	BOOL	WritePaintGame(FILE* file);
	BOOL	WriteTuneGame(FILE* file);
	void	ReadTuneGame(FILE* file);
	void	ReadPaintGame(FILE* file);
	BOOL	ReadBigGame(FILE* file);
	void	SetBuildBattle(BOOL bBattle);
	BOOL	IsBattleLevel();
	void	SetBattleLevel(BOOL bBattle);
	BOOL	IsUntouched(BOOL bBattle);
	void	InitBattle();
	void	DeleteStart(POINT cel);
	void	PlaceStart(int color, POINT pos, BOOL bAll);
	void	SameStarts();
	int		GetStart(BOOL* pbOwn = NULL);
	BOOL	MapHasStart(int i);					// a picture of the whole level, see mapfile.cpp
	RECT	MapGetRect();
	BOOL	MapBegin(const WCHAR* pName);
	int		MapStep(int time = 0);
	void	MapDrawStrip(int time);
	BOOL	MapGetPart(POINT place, DWORD* pPixel, POINT dim);
	void	MapTake(const BuildState* pState);
	BOOL	PictureBegin(const WCHAR* pName, const RECT* pCells, BOOL bClear);
	BOOL	PictureIsHere();
	void	MapEnd();
	void	DrawStarts(POINT posDecor);
	void	BattlePrepare(const int* pTeam);
	void	BattleBombs(const int* pHome);
	BOOL	BattleIsSolid(int left, int top, int right, int bottom);
	int		BattleGetRisk(POINT pos, int bomb);
	BOOL	BattleIsWay(BattleWalk* pWalk, int x, int y);
	BOOL	BattleGo(BattleWalk* pWalk, int x, int y);
	BOOL	BattleFind(POINT start, int bomb, int gap, POINT* pPos);
	void	BattleDrawBomb(int rank, POINT pos);

	// CoopSave.cpp (not in the original)
	void	CoopSaveStep();
	BOOL	CoopSaveTake(BOOL bArea);
	BOOL	CoopSaveDraw(int gamer, int rank);
	void	ShareAlone();

	// DecJoin.cpp (not in the original)
	void	JoinStep();
	BYTE*	JoinSave(int player, int* pSize);
	BOOL	JoinLoad(const BYTE* pData, int size, BOOL bKeep = FALSE);
	void	JoinState(CState* pState);
	void	JoinObjects(CState* pState);
	int		JoinPlaces(POINT* pList, BOOL* pValid);
	BOOL	JoinIsPlace(POINT pos, int safe);
	void	JoinAppear();
	POINT	JoinChoose(const POINT* pPlace, const BOOL* pValid, int nb, POINT pos);
	BOOL	BackIsBad(POINT pos);
	BOOL	FishIsWay(POINT pos);
	void	DeadFloat();

	// gravity.cpp (not in the original)
	int		GravityGetLength(POINT cel);
	void	GravitySetLength(POINT cel, int length);
	BOOL	GravityIsAt(POINT pos, int way, POINT* pMachine = NULL);
	int		GravityFindWay(POINT pos, int before);
	int		GravityGetEnd(POINT cel, int way, BOOL* pbWall);
	BOOL	GravityIsPlace(POINT pos);
	POINT	GravityCellThen(POINT pos);
	int		GravityIsTurned(int player);
	BOOL	GravityIsBusy();
	BOOL	GravityCan();
	void	GravityEnter(int way);
	void	GravityExit();
	BOOL	GravityFit(int way);
	void	GravityKeepSpeed(int from, int to);
	void	GravitySound(BOOL bStart);
	void	GravityBegin();
	void	GravityLeave(POINT* pEnd, POINT* pBefore);
	void	GravityEnd();
	void	GravityLand(POINT* pEnd);
	BOOL	GravityIsRoom();
	POINT	GravityGetLook();
	int		GravityGetFan(POINT pos);
	POINT	GravityPull(POINT pos, POINT* pSpeed);
	BOOL	GravityLifts();
	void	GravityFind(const RECT& part, int way, void* pList);
	void	GravityDraw(POINT posDecor);
	BOOL	SpringThrows(int icon, POINT way);	// decterrain.cpp, like the next ones
	BOOL	SpringIsAt(POINT pos, int side);
	BOOL	SpringThrow(POINT pos, BOOL bHead);
	void	FishDrawEyes(POINT posDecor);
	BOOL	BackIsPlace(POINT pos, BOOL bSafe, BOOL bWater);
	BOOL	BackFind(POINT from, BOOL bSafe, POINT* pPos);
	BOOL	BackOutOfWall(POINT* pPos);
	void	BackPlace(BOOL bValid);
	void	JoinAgain();
	void	IdleStates(BOOL** pList);
	void	IdleAsk();
	void	IdleWake();
	void	IdleStep();
	void	IdleBegin(BOOL bNow);
	BOOL	IdleIsPlace(POINT* pPos, BOOL bAir);
	BOOL	IdleFindOld(POINT* pPos);
	BOOL	IdleFindPlayer(int player, POINT* pPos, POINT* pValid, int* pGoal);
	void	IdleEnd();

	// Watch.cpp (not in the original)
	BOOL	LivesLeft();
	POINT	LivesGetPos();
	void	LivesDraw();
	void	WatchHide();
	void	WatchStep();
	void	WatchTakeView();
	void	WatchMove();
	void	WatchMoveTime(double time);
	void	WatchJump();
	void	WatchSetView();
	void	WatchDraw();
	BOOL	WatchKey(UINT key, BOOL bRepeat);
	void	WatchClick(BOOL bRight);
	BOOL	FreeIsOn();
	void	FreeMove();
	void	FreeDraw();

	// Emote.cpp (not in the original)
	void	EmoteStep();
	void	EmoteDraw();
	BOOL	EmoteIsFree();
	void	EmoteStart(int emote);
	void	EmoteStop(BOOL bBefore);
	void	EmoteOpen();
	POINT	EmotePos(int player, POINT pos);
	void	EmoteEffect(int player, POINT pos);

	// Cheats.cpp (not in the original)
	BOOL	StandIsPlace(POINT pos, int safe);
	void	CheatStars();
	BOOL	FlyIsOn();
	BOOL	FlyIsGhost();
	POINT	FlyGetPlace();
	BOOL	BlupiIsFront();
	void	FlyComeOut();
	void	FlyLand();
	void	FlyBegin();
	void	FlyMove(POINT* pEnd);
	void	FlyPath(RECT rect, POINT* pEnd);
	void	FlyEnd();
	int		FallSpeed(int speed);
	BOOL	AirJumpBegins();
	void	SizeSet(int player, int size, BOOL bDisco);
	int		SizeTop(int player, int channel, int icon);
	void	SizeBegin(int player, POINT pos, int channel, int icon);
	void	SizeEnd();
	BOOL	WaterIsFloor(int icon, int x, int y);
	BOOL	HeadGet(int player, POINT* pPos);
	BOOL	HeadIsFree();
	void	HeadBegin();
	int		HeadDetect(POINT from, POINT to);
	int		LiftGetY(int transport);
	void	LiftGetEdges(int transport, int* pLeft, int* pRight);
	void	HeadTell(CoopSample* pSample);
	BOOL	HeadFollow(const CoopSample* pSample, POINT* pPos);
	void	BringAll();
	void	BringAsk(int player, POINT pos, POINT valid);
	BOOL	BringFind(int player, POINT pos, POINT* pPlace);
	BOOL	BringFindPlayer(int player, const CoopSample* pSample, POINT* pPlace, POINT* pValid);
	void	BringStep();
	BOOL	SwitchGet(int cheat);
	void	SwitchSet(int cheat, BOOL bOn);
	void	GivenTell(int before);
	void	GivenSet(int given);
	void	GivenStep();
	void	GivenKeep();
	void	GiftTell(int cheat);
	void	GiftAll(int cheat);
	void	GiftAsk(int cheat);
	void	GiftStep();
	void	CheatInit();
	void	CheatStep();
	int		GetNewCheatState(int cheat);
	BOOL	UseNewCheat(int cheat, BOOL bLevel);

	// DecShare.cpp (not in the original)
	void	ShareInit();
	void	ShareState(CState* pState);
	void	ShareStepBegin();
	void	ShareStepEnd();
	int		ShareNest(int nest, int number, int type, int born, BOOL bReplace);
	void	NestLost(int id, int step);
	BOOL	ShareSwarmIsFirst(int id, int step, int player, int number);
	void	ShareSwarm(const CoopAction* pAction);
	void	ShareLate();
	void	ShareScan();
	void	ShareApply(const CoopAction* pAction);
	void	ShareShow();
	int		ShareFindPlace(BOOL bNeeded);
	void	SharePlace(int rank, POINT pos);
	void	ShareCheat();
	void	ShareLeave();
	void	ShareLeaveIdle();
	void	ShareGetOut(POINT pos, int type);
	void	ShareTakeBlupi();
	void	ShareGoToDoor(int door, int player, POINT pos);
	int		ShareGetNb(int type);
	void	ShareCount();
	BOOL	ShareIsNear(POINT pos);
	void	ShareWatch();
	BOOL	GoalIsPlace(POINT pos, BOOL bGround);
	POINT	GoalPlace(int num, int player, POINT from);
	BOOL	GoalTouches();
	BOOL	GoalIsAir();
	int		GetRuleTime();
	void	GoalWait(int num, BOOL bAgain = FALSE);
	void	GoalLeave();
	void	GoalBegin();
	void	GoalMove();
	void	GoalStepEnd();
	void	GoalAll(int player, BOOL bDance);
	void	GoalDance(BOOL bKey);
	void	GoalGlad();
	int		GoalFind(int player);
	int		GoalGet(int player);
	BOOL	ShareCanPush(int move);
	void	SharePush(int move);
	void	ShareRelease(BOOL bBack);
	void	ShareSetCrate(int id, int x);
	int		ShareMoveCrate(int id, int x);
	BOOL	ShareIntersect(int rank, int most = 0);
	RECT	ShareRect(POINT pos);
	BOOL	ShareHasBody();
	void	ShareGetBody(CoopSample* pSample);
	BOOL	ShareHasRoom(int move);
	int		ShareGetSide(int move, BOOL* pPush, int* pFirst);
	int		ShareGetHelp(int* pMax);
	int		ShareGetFast(int max, int help);
	int		ShareFollow(int rank, int x);
	BOOL	ShareHoldOn(int rank, int x);
	BOOL	ShareIsOnCrate(int rank, int x);
	int		ShareMoveBlupi(const int* pId, int nb, int way);
	void	ShareSetGhost(const int* pId, int nb);
	int		ShareGetWay(RECT rect, int way, BOOL bCaisse);
	int		ShareFindOut(int out);
	void	ShareGetFree();
	int		ShareFindShift(int player, POINT pos, const CoopSample* pSample, BOOL* pHold);
	int		ShareGetShift(int player, POINT pos, const CoopSample* pSample);
	void	ShareShift();

	// DecNet.cpp
	void	NetDataFlush();
	void	NetPlayerCollide(POINT pos, int *out);
	void	NotifFlush();
	void	NotifPop();
	void	NotifPush(char *str);
	void	NotifRemove(const char *str);
	void	NotifStep();

	// DecIO.cpp
	void	GetMissionPath(char *out, int gamer, int mission, BOOL bUser);
	void	GetMissionReadPath(char* str, int user, int mission, BOOL bUser);	// not in the original
	void	ImportLevel(BYTE* pData, int size);	// not in the original
	void	ImportMission(char* filename);
	int		GetSavedGame(int gamer, int mission);								// not in the original
	BOOL	Write(int gamer, int mission, BOOL bUser);
	BOOL	Read(int gamer, int mission, BOOL bUser);
	BOOL	ReadLevel(const void* pLevel, int size); // not in the original

	BOOL	CurrentWrite(int gamer, int mission, BOOL bUser=FALSE);
	BOOL	CurrentRead(int gamer, int mission, int *pMission, BOOL *pbPrivate);
	BOOL	FileExist(int gamer, int mission, char* param3);

	BOOL	SearchWorld(int world, POINT *cel, POINT *newBlupiPos);
	BOOL	SearchDoor(int n, POINT *cel);
	void	AdaptDoors(BOOL bPrivate, int mission);
	void	OpenDoorsTresor();
	void	OpenDoor(POINT cel);
	void	OpenDoorsWin();
	void	OpenGoldsWin();
	void	DoorsLost();

	BOOL DeleteMission(int user, int mission, BOOL bUser);

	inline BOOL IsValidCel(POINT cel);
	inline void MoveObjectCopy(MoveObject *dest, MoveObject *src);
	inline void StopVehicleSound();
	inline BOOL IsDeadAction(int action);
	inline void StopBlupi(BOOL bFocus = FALSE);
	inline BOOL IsBlupiVehicle();
	inline BOOL IsBlupiMotorVehicle();
	inline BOOL IsBlupiStanding();

protected:
	HWND		m_hWnd;
	CSound*		m_pSound;
	CPixmap*	m_pPixmap;
	CNetwork*	m_pNetwork;
	byte		m_balleTraj[MAXTRAJ];
	byte		m_moveTraj[MAXTRAJ];
	MoveObject  m_moveObject[MAXMOVEOBJECT];
	int         m_keyPress;
	int         m_lastKeyPress;
	POINT       m_posDecor;
	POINT       m_dimDecor;
	POINT       m_posCelHili;
	POINT		m_dimCelHili;
	int			m_liftEnd;
	int		    m_phase;
	int         m_term;
	int			m_music;
	int			m_region;
	int			m_lastRegion;
	int			m_iconLift;
	int			m_time;
	char		m_missionTitle[100];
	BOOL		m_bPause;
	int			m_nbRankCaisse;
	int			m_rankCaisse[MAXMOVEOBJECT];
	int			m_nbLinkCaisse;
	int			m_linkCaisse[MAXMOVEOBJECT];
	POINT       m_blupiPos;
	POINT       m_blupiValidPos;
	int			m_blupiAction;
	int         m_blupiDir;
	int         m_blupiPhase;
	POINT       m_blupiVitesse;
	int			m_blupiIcon;
	int			m_blupiSec;
	int			m_blupiChannel;
	POINT		m_blupiVector;
	int			m_blupiTransport;
	BOOL		m_blupiFocus;
	BOOL        m_blupiAir;
	BOOL        m_blupiHelico;
	BOOL        m_blupiOver;
	BOOL        m_blupiJeep;
	BOOL        m_blupiTank;
	BOOL        m_blupiSkate;
	BOOL        m_blupiNage;
	BOOL        m_blupiSurf;
	BOOL        m_blupiVent;
	BOOL        m_blupiSuspend;
	BOOL        m_blupiJumpAie;
	BOOL        m_blupiShield;				// or SHIELD_FIRST
	BOOL        m_blupiPower;
	BOOL        m_blupiCloud;
	BOOL        m_blupiHide;
	BOOL        m_blupiInvert;
	BOOL        m_blupiBalloon;
	BOOL        m_blupiEcrase;
	POINT		m_blupiPosHelico;
	POINT		m_blupiPosMagic;
	BOOL		m_blupiRestart;
	BOOL		m_blupiFront;
	int			m_blupiBullet;
	int			m_blupiCle;
	int			m_blupiPerso;
	int			m_blupiDynamite;
	int			m_blupiNoBarre;
	int			m_blupiTimeShield;
	int			m_blupiTimeFire;
	int			m_blupiTimeNoAsc;
	int			m_blupiTimeMockery;
	int			m_blupiTimeOuf;
	int			m_blupiActionOuf;
	int			m_blupiFifoNb;
	POINT		m_blupiFifoPos[10];
	POINT		m_blupiStartPos[NBTEAM];	// original: [4]. The next ones only count with m_startTeams
	int			m_blupiStartDir[NBTEAM];
	BOOL		m_bMulti;
	int			m_team;
	int			m_netPacketsSent;
	int			m_netPacketsSent2;
	int			m_netPacketsReceived;
	int			m_netPacketsReceived2;
	POINT		m_netBlupiPos[MAXNETPLAYER];
	int			m_netBlupiIcon[MAXNETPLAYER];
	int			m_netBlupiSec[MAXNETPLAYER];
	int			m_netBlupiTransport[MAXNETPLAYER];
	int			m_netTransports[MAXNETPLAYER]; // index of lift ridden by each player, or -1
	int			m_netTimes[MAXNETPLAYER];
	int			m_netPrevTimes[MAXNETPLAYER];
	int			m_netTimeSincePacket[MAXNETPLAYER];
	POINT		m_netVitesses[MAXNETPLAYER];
	POINT		m_netBlupiPrevPos[MAXNETPLAYER];
	POINT		m_netPacketPos;
	int			m_netPacketIcon;
	NetMessage	m_netMessages[MAXNETMESSAGE];
	int			m_netMessageIndex1;
	int			m_netMessageIndex2;
	int			m_netMessageIndex3;
	char		m_notifText[MAXNOTIF][100];
	int			m_notifTime;
	CJauge		m_jauges[2];
	int			m_blupiLevel;
	int			m_blupiEnergyUnused;
	BOOL		m_bHelicoMarch;
	BOOL		m_bHelicoStop;
	BOOL		m_bJeepMarch;
	BOOL		m_bJeepStop;
	BOOL		m_bFoundCle;
	BOOL		m_bPrivate;
	BOOL		m_bCheatDoors;		// opendoors
	BOOL		m_bSuperBlupi;		// megablupi
	BOOL        m_bDrawSecret;  	// showsecret
	BOOL        m_bBuildOfficialMissions; 	// xmission/xnjttjpo
	int			m_tune;						// not in the original: the own music of this level, or 0. See tune.h
	DWORD		m_levelNumber;				// not in the original: see LEVELNUMBER
	char		m_maker[24];				// not in the original: see LEVELMAKER. Empty: the level doesn't tell
	BOOL		m_bBattleLevel;				// not in the original: this level of the player is one for battles, see FILE_BATTLE
	BOOL		m_bBuildBattle;				// not in the original: the editor has a level for battles, with NBTEAM teams
	int			m_startCoop;				// not in the original: the same for co-op, but from the second color on
	int			m_startTeams;				// not in the original: which of the teams from MAXTEAM on have a start place, see LevelTeams
	BOOL        m_bNetPacked;		// netpacked
	BOOL        m_bNetMovePredict;  // ynosmooth
	BOOL        m_bNetDebug;		// znetdebug
	BOOL		m_bJoystick;
	int			m_bDemoPlay;
	int         m_mission;
	BYTE        m_doors[200];
	int         m_nbVies;
	int         m_nbTresor;
	int         m_totalTresor;
	int			m_goalPhase;
	int			m_detectIcon;
	BOOL			m_scrollFollow;
	POINT       m_scrollPoint;
	POINT       m_scrollAdd;
	int         m_voyageIcon;
	int         m_voyageChannel;
	int         m_voyagePhase;
	int         m_voyageTotal;
	POINT       m_voyageStart;
	POINT       m_voyageEnd;
	int 		m_decorAction;
	int 		m_decorPhase;
	int 		m_lastDecorIndexes[200];
	int			m_iceSpeed;					// not in the original, like the next one: see CDecor::IceGetWay
	BOOL		m_iceAir;
	int			m_slimeGun;					// not in the original: the color of what Blupi shoots, see CDecor::SlimeGetShot
	int			m_slimeRide;				// not in the original: the same of his helicopter or tank
	int			m_slimeOn;					// not in the original: the color of what has hit him
	int			m_teamAt;					// not in the original: the team switch where he stands, or -1
	int			reserve[11];
	BYTE 		dummy[100000];
	Grid<Cellule>	m_decor;			// must be the last ones, see MoveStepDemo
	Grid<Cellule>	m_bigDecor;
	Grid<short>		m_ghost;			// blocks that nobody touches, see paint.h. A step doesn't change them
};

// Not in the original: another player in a battle, as he is in this moment. icon is -1 if he can't be seen.
typedef struct
{
	POINT	pos;
	int		icon, sec, channel;
	BOOL	bSub;			// he is in a submarine
	int		turn;			// how he is turned, see gravity.h
}
NetBlupi;

extern NetBlupi	g_netBlupi[MAXCOOP];

// Not in the original: the start places and the personal bombs of up to NBTEAM teams, see decbattle.cpp.
extern BOOL		IsBombePerso(int type);
extern BOOL		IsBombePersoOf(int type, int team);
extern int		GetPersoChannel(int type);
extern LevelTeams*	GetLevelTeams(DescFile* pDesc);

// Not in the original, decio.cpp: more objects than OLDOBJECT.
extern int		g_nbPlace;				// so many places of m_moveObject are in use for this level. Those behind it are empty
extern int		ObjectsPack(MoveObject* pObject);
extern int		ObjectsPlaces(int nbMore);
extern int		LevelGetSize(const void* pLevel, int size);
extern BYTE*	LevelMake(const DescFile* pDesc, const Grid<Cellule>* pDecor, const Grid<Cellule>* pBigDecor, const MoveObject* pObject, int nbMore, int tune, int* pSize);
extern POINT	LevelGetDim(const void* pLevel);		// levelbig.cpp: the size of its tables. Also for a DescFile
extern void		LevelSetDim(DescFile* pDesc, POINT dim);
extern BOOL		LevelIsDim(POINT dim);					// is this a possible size?
#define CELSTEP	10										// the width and the height are multiples of this
extern int		LevelGetNbCell(const void* pLevel);
extern BOOL		LevelIsBig(const void* pLevel);
extern BYTE*	LevelPack(const void* pLevel, int size, int* pSize);	// for a file or a message. Free it
extern BYTE*	LevelUnpack(const void* pData, int size, int* pSize);
extern BYTE*	LevelReadFile(const char* pFilename, int max, int* pSize);
extern BOOL		LevelWriteFile(const char* pFilename, const void* pLevel, int size);
#define MAXLEVELFILE	4000000		// no file of a level is larger
extern DWORD	LevelGetNumber(const void* pLevel);		// buildsave.cpp
extern void		LevelSetNumber(void* pLevel, DWORD number);
extern DWORD	LevelNewNumber();
extern BOOL		LevelPutNumber(const char* pPath, DWORD number);	// the same for a file
extern void		VersionKeep(DWORD number, const char* pPath, const BYTE* pNew, int sizeNew, BOOL bAlways);
extern DWORD	VersionBefore(const char* pPath);
extern BOOL		VersionsRenumber(DWORD number, const int* pNew);	// see HubRenumber
extern int		LevelGetPaint(const void* pLevel, int size);	// where the colors of its blocks begin, or 0: see paint.h
extern int		LevelGetTail(const void* pLevel, int size);	// so many bytes at its end are what its Blupis say (npc.h) and its own music (tune.h). Its packed form ends with them too
extern int		LevelCheckTail(const void* pTail, int size);
extern BOOL		LevelIsLarge(const void* pLevel, int size);
extern int		LevelGetPlaces(const void* pLevel, int size);
extern int		LevelGetNbObject(const void* pLevel, int size);
extern MoveObject*	LevelGetObject(void* pLevel, int number);
extern BOOL			IsBattleFile(DescFile* pDesc);
extern BYTE*		LevelReadData(const BYTE* pData, int size, int* pSize);	// what is in the file of a level of the editor. Free it
extern BOOL		BattleGetStart(int player, POINT* pPos, int* pDir);

POINT GetCel(int x, int y);
POINT GetCel(POINT cel, int x, int y);
POINT GetVector(int direct);

inline BOOL CDecor::IsValidCel(POINT cel)
{
	return cel.x >= 0 && cel.x < g_celX && cel.y >= 0 && cel.y < g_celY;
}

inline void CDecor::MoveObjectCopy(MoveObject *dest, MoveObject *src)
{
	memcpy(dest, src, sizeof(MoveObject)); // original: 0x419933 copies the whole 0x30-byte object (sizeof(dest) was the pointer size)
}

inline void CDecor::StopVehicleSound()
{
	StopSound(SOUND_HELICOHIGH);
	StopSound(SOUND_HELICOLOW);
	StopSound(SOUND_JEEPHIGH);
	StopSound(SOUND_JEEPLOW);
}

inline BOOL CDecor::IsDeadAction(int action)
{
	return action == ACTION_CLEAR1 || (action >= ACTION_CLEAR2 && action <= ACTION_CLEAR8);
}

inline void CDecor::StopBlupi(BOOL bSetFocus)
{
	m_blupiAction = ACTION_STOP;
	m_blupiPhase = 0;
	if (bSetFocus) m_blupiFocus = TRUE;
}

inline BOOL CDecor::IsBlupiVehicle()
{
	return IsBlupiMotorVehicle() || m_blupiSkate;
}

inline BOOL CDecor::IsBlupiMotorVehicle()
{
	return m_blupiHelico || m_blupiOver || m_blupiJeep || m_blupiTank;
}

inline BOOL CDecor::IsBlupiStanding()
{
	return !(m_blupiAction == ACTION_TURN ||
		m_blupiAction == ACTION_JUMP ||
		m_blupiAction == ACTION_AIR ||
		m_blupiAction == ACTION_VERTIGO ||
		m_blupiAction == ACTION_ADVANCE ||
		m_blupiAction == ACTION_RECEDE) &&
		!IsBlupiVehicle() &&
		!(m_blupiAir || m_blupiBalloon || m_blupiEcrase ||
		m_blupiNage || m_blupiSurf || m_blupiSuspend);		
}

// Not in the original: objects between two cells, or behind others, see buildfree.cpp.

#define MAXDEPTH		7
#define ICONBITS		12		// when an object is sent, MoveObject::depth is above its picture
#define STEPMAX			19980	// steps of a way, or of a stop: 999 seconds
#define NESTSTEPMAX		6000	// the same for a nest: 300 seconds, see NestGetPeriod

extern POINT	ObjectGetCel(POINT pos);				// the cell where its middle is
extern int		ObjectGetDepth(const MoveObject* pObject);
extern POINT	ObjectGetRest(int type);				// where it usually is in its cell
extern BOOL		ObjectCanMove(int type);
extern BOOL		ObjectIsMoving(const MoveObject* pObject);
extern int		ObjectGetWay(const MoveObject* pObject);	// in pixels
extern void		ObjectChangeWay(MoveObject* pObject, int oldWay);

#endif
