// Event.h
#ifndef EVENT_H
#define EVENT_H

/////////////////////////////////////////////////////////////////////////////

#include "movie.h"
#include "menu.h"
#include "button.h"
#include "text.h"
#include "coop.h"

typedef struct
{
	UINT	message;
	int		type;
	int		iconMenu[20];
	int		x, y;
	int		toolTips[20];
}
Button;

typedef struct
{
	UINT	phase;
	char	backName[36];
	BOOL	bCDrom;
	BOOL	bLocked;
	Button	buttons[MAXBUTTON];
}
Phase;

typedef struct
{
	short	majRev;
	short	minRev;
	short	reserve[100];
}
DemoHeader;

typedef struct
{
	short	time;
	short	input;
}
DemoEvent;


typedef struct			// a save, data\info001.blp...
{
	short majRev;
	short minRev;
	short reserve1[9];
	char name[100];
	short mission;
	short speed;
	short bMovie;
	short bHiliInfoButton;
	short audioVolume;
	short midiVolume;
	short bBuildOfficialMissions;
	short prive;
	short skillUnused;
	short multi;
	short reserve2[92];
	short nbVies;
	BYTE doors[200];
}
DescInfo;


extern BOOL IsRealName(const char* pName); // not in the original, in evcoop.cpp

#define CHATLINE	200		// GetChatLine, not in the original

class CEvent
{
	friend class AiHelper;		// not in the original, see aibuild.h

public:
	CEvent();
	~CEvent();


	void	OutputNetDebug(const char* str);
	POINT	GetMousePos();
	BOOL	RecVideoIsRunning();	// not in the original, like the next ones: see evvideo.cpp
	BOOL	RecVideoIsBusy();
	void	RecVideoStep();
	void	RecVideoTimer();
	void	RecVideoStop();
	void	AdaptView();
	void	UseSettings();
	void	ListJoysticks();
	void	Create(HINSTANCE hInstance, HWND hWnd, CPixmap *pPixmap, CDecor *pDecor, CSound *pSound, CNetwork *pNetwork, CMovie *pMovie );
	void	SetFullScreen(BOOL bFullScreen);
	void	SetMouseType(int mouseType);
	int		GetWorld();
	int		GetWorldGroup();
	void	SetMission(int index);
	BOOL	ChangePhase(UINT phase);
	BOOL	LoadImageFromDisc();
	UINT    GetPhase();
	void	MovieToStart();
	void	ReadInput();
	void	TryInsert();
	//void	SomethingUserMissions(LPCSTR lpFileName, LPCSTR thing);
	BOOL	CopyMission(char* pMission, char* pFile);
	void	RestoreGame();
	void	JointFlush();			// not in the original: the program ends

	int		GetButtonIndex(int button);
	int		GetState(int button);
	void	SetState(int button, int state);
	BOOL	GetEnable(int button);
	void	SetEnable(int button, BOOL bEnable);
	BOOL	GetDemo(int button);
	void	SetDemo(int button, BOOL bDemo);
	void	SetIconMenu(int button, int* pIcons, int nbMenu);
	BOOL	GetHide(int button);
	void	SetHide(int button, BOOL bHide);
	int		GetMenu(int button);
	void	SetMenu(int button, int menu);
	BOOL	IsMouseRelease();
	void	AddUserExportPath(char* dst, char* pFileName);

	void	ChangePause(BOOL bPause);
	void	DrawMap();

	BOOL	DrawButtons();
	int		MousePosToSprite(POINT pos);
	void	MouseSprite(POINT pos);
	void	WaitMouse(BOOL bWait);
	void	HideMouse(BOOL bHide);
	void	DisableMouse(int bFill);
	POINT	GetLastMousePos();
	BOOL	TreatEvent(UINT message, WPARAM wParam, LPARAM lParam);
	BOOL	TreatEventBase(UINT message, WPARAM wParam, LPARAM lParam);
	
	BOOL	StartMovie(char *pFilename);
	void	StopMovie();
	BOOL	IsMovie();

	void	FlushInput();
	void	BuildLost();

	void	NetStep();			// not in the original, like the next ones
	void	LevelsStep();
	void	HubsStep();
	void	MapsStep();
	void	AiStep();				// aipanel.cpp
	void	DropFiles(void* hDrop);	// see evdrop.cpp
	void	TourStep();				// buildtour.cpp, like the next ones
	void	TourAsk();
	void	TourPlay();
	BOOL	TourBegin();
	void	TourEnd();
	BOOL	TourEvent(UINT message, WPARAM wParam, LPARAM lParam);
	void	TourPress(int key);
	void	TourMouse(UINT message, POINT pos, int fwKeys);
	void	TourKey(int key);
	void	TourMove(double x, double y);
	BOOL	TourGetPlace(const struct TourOp* pOp, POINT* pPos);
	BOOL	TourDo(const struct TourOp* pOp);
	void	TourPut(const struct TourItem* pItem);
	void	TourScene();
	void	TourDrawFrame(int message, int time);
	void	TourDraw();
	void	BuildTour(int what);	// evbuild.cpp
	BOOL	ItemsGetPlace(int item, POINT* pPos);	// builditem.cpp
	void	BattleEnd();
	BOOL	IsLevelRunning();
	BOOL	IsTalking();

	void	SetSpeed(int speed);
	int		GetSpeed();
	BOOL	GetPause();
	void	GetDoors(int doors);
	BOOL    IsMulti();
	BOOL    IsDemo();
	BOOL	IsPrivate();

	void	DemoStep();
	BOOL	DemoCoopStart(int mission);	// not in the original, like the next two
	void	DemoCoopLevel();
	void	DemoCoopStop();

	void	IntroStep();
	void	SetNbVies(int lives);

	void	ReadAll();
	void	AddUserExportPath(char* lpFilename, LPCSTR fileSomething);

	BOOL	ClearGamer(int gamer);

	// not in the original
	void	SetupJoysticks();
	void	ReplayStep();
	BOOL	BuildCanFill(BOOL bEmpty);
	BOOL	BuildIsChest();
	int		BuildFindMenu(int menu, int index);
	BOOL	BuildIsSnap();			// not in the original, see evbuild.cpp
	BOOL	PlaceSeesMouse();		// buildplace.cpp

	void	BuildZoomBegin();
	void	BuildZoomEnd();
	void	BuildSaveNow();			// buildsave.cpp
	BOOL	HubGetName(int level, char* pText, BOOL bNumber = FALSE);	// buildhub.cpp
	void	HubTerm(int term);			// evhub.cpp
	BOOL	BuildHasTurned();		// evbuild.cpp

protected:
	void	DrawTextCenter(int res, int x, int y, int font=0);
	BOOL	CreateButtons();
	POINT	GetButtonPos(int i);
	BOOL	EventButtons(UINT message, WPARAM wParam, LPARAM lParam);
	BOOL	MouseOnButton(POINT pos);
	int		SearchPhase(UINT phase);

	void	ChangeButtons(int message);
	
	BOOL	BuildDown(POINT pos, int fwKeys, BOOL bMix=TRUE);
	BOOL	BuildMove(POINT pos, int fwKeys);
	BOOL	BuildUp(POINT pos, int fwKeys);
	void	BuildButtons();
	void	BuildUndo(BOOL bRedo);
	void	BuildCel(POINT cel, int fwKeys, BOOL bMix);	// not in the original, like the next ones
	int		BuildGetItem();
	int		BuildGetLevel();		// buildsave.cpp
	BOOL	BuildSave();
	void	BuildSaved();
	void	BuildSaveStep();
	void	BuildTouch();
	BOOL	BuildIsSaved();
	BOOL	BuildTakeVersion(const struct LevelVersion* pVersion);
	void	BuildInit();
	void	BuildEnter();			// evbuild.cpp
	void	BuildPlace(POINT place, int grid, int fwKeys, BOOL bMix);
	void	BuildDelete(POINT pos, BOOL bMix);
	void	BuildLeave();
	void	BuildFlush();
	void	BuildSetMouse(POINT pos);
	CButton*	BuildGetButton(int message);
	void	BuildSetState(int message, int state);
	void	BuildClick();
	BOOL	BuildIsCovered(int message);
	void	BuildShow();
	void	BuildEnd(BOOL bItem = FALSE);
	void	BuildSetTool(int tool);
	void	BuildPanel(int panel);
	void	BuildButton(int message);
	void	BuildRemember(int menu, int index);
	BOOL	BuildChoose(int menu, int index);
	BOOL	BuildUseRecent(int recent);
	void	BuildPickItem(POINT pos);
	void	BuildFill(RECT area, int fwKeys);
	BOOL	BuildPut(const BuildPiece* pPiece, POINT cel, BOOL bAll, BOOL bStarts, const RECT* pErase);
	void	BuildTakePiece(BuildPiece* pPiece);
	void	BuildCopyArea(BOOL bCut);
	void	BuildMirror();
	void	BuildTurn();			// buildturn.cpp
	void	BuildEraseArea();
	void	BuildKeep();
	void	BuildTest(POINT cel);
	void	BuildDragStart(int drag, int key, POINT pos, int fwKeys);
	void	BuildDragStop();
	void	BuildDragEnd(POINT pos);
	BOOL	BuildPress(POINT pos, int fwKeys);
	BOOL	BuildPressRight(POINT pos, int fwKeys);
	int		BuildHeld(UINT message, int fwKeys);
	void	BuildRelease();
	BOOL	BuildHasMouse(UINT message);
	BOOL	BuildMouse(UINT message, LPARAM lParam, int fwKeys);
	BOOL	ArrowWheel(int turn);
	BOOL	BuildWheel(int turn, int fwKeys);
	BOOL	BuildKey(WPARAM key, LPARAM lParam);
	void	BuildKeyUp(WPARAM key);
	void	BuildMapGo(POINT pos);
	void	BuildListPieces();
	void	BuildPiecePage(int step);
	void	BuildPanelPress(POINT pos, int key);
	void	BuildMapRead(int thumb, int width, int height, double* pCell);
	void	BuildMapMarks(POINT pos, double cell, int size);
	void	BuildDrawMap(POINT origin);
	void	BuildDrawPieces(POINT origin);
	void	BuildDrawHelp(POINT origin);
	BOOL	AiPress(POINT pos);			// aipanel.cpp
	void	AiDraw(POINT origin, POINT mouse);
	void	BuildDrawPanel();
	BOOL	BuildHasCustom();
	BOOL	BuildHasPaint();
	BOOL	BuildHasNewest();
	BOOL	BuildHasLatest();
	BOOL	BuildIsGhost();
	void	BuildGhost(POINT cel, int fwKeys, BOOL bMix);
	int		ItemsGetName(int menu, int item, BOOL bShort);	// builditem.cpp
	void	ItemsShow();
	void	BuildNoButton();
	int		ItemsGetGroupAt(POINT pos);
	void	ItemsPlace();
	int		ItemsGetItem(CButton* pButton, int place);
	int		ItemsGetCurrent();
	void	ItemsOpen(int menu);
	void	ItemsNext(int step);
	void	ItemsChoose(int tile);
	BOOL	ItemsMouse(UINT message, POINT pos, int fwKeys);
	BOOL	ItemsKey(WPARAM key);
	void	ItemsGetPicture(int menu, int item, int* pChannel, int* pIcon, DWORD* pPaint, DWORD* pInk);
	void	ItemsDrawPicture(int menu, int item, RECT rect);
	int		ItemsGetShown();
	void	ItemsDraw();
	int		LooksCount(int menu, int index);	// buildlook.cpp
	void	LooksPlace();
	void	LooksOpen(int menu, int index, BOOL bBack);
	void	LooksClose();
	void	LooksTurn();
	void	LooksChoose(int i);
	BOOL	LooksMouse(UINT message, POINT pos, int fwKeys);
	BOOL	LooksKey(WPARAM key);
	void	LooksDraw();
	BOOL	SideIsPossible(int list);	// buildside.cpp
	void	SideTurn(int list);
	void	SidePlace();
	void	SidePress(const struct SideHit& hit, BOOL bRight);
	BOOL	SideMouse(UINT message, POINT pos, int fwKeys);
	BOOL	SideWheel(int turn);
	void	SideDraw();
	void	CheckMake();				// buildcheck.cpp
	BOOL	CheckStep(BOOL bOpen);
	void	CheckPlace(struct SideLook* pLook);
	void	CheckPress(int what, int value);
	void	CheckDrawRow(int row, RECT rect);
	void	CheckDraw(RECT foot);
	BOOL	CountStep(BOOL bOpen);		// buildcount.cpp
	void	CountPlace(struct SideLook* pLook);
	void	CountGo(int step);
	void	CountJump(int step);
	void	CountSwap();
	void	CountPress(int what, int value, BOOL bRight);
	void	CountDrawRow(int row, RECT rect);
	void	CountDraw(RECT foot);
	void	JumpShow(RECT area);		// buildjump.cpp
	UINT	HubGetPage();				// evhub.cpp: a hub is played, see hubgame.h
	void	HubPhase(UINT* pPhase);
	BOOL	HubRead();
	void	HubTell();
	void	HubsInit();					// evhubs.cpp, like the next ones: the page with the games
	void	HubsBegin(BOOL bAdd);
	void	LevelsNewHub();				// evlevels.cpp, like the next one
	BOOL	LevelsMakeHub();
	void	HubsShow(int list);
	void	HubsPage(int step);
	BOOL	HubsBack();
	BOOL	HubsIsOn(POINT pos);
	BOOL	HubsIsShut(int index);
	void	HubsOpen(int index, int part);
	BOOL	HubsMouse(UINT message, POINT pos);
	void	HubsButton(UINT message);
	BOOL	HubsKey(WPARAM key);
	void	HubsDrawMark(int index, int part);
	void	HubsDrawTile(int index);
	void	HubsDrawLarge();
	void	HubsDraw();
	void	GetDoorsText(BOOL bFirst, char* pText);
	void	HubMake();					// buildhub.cpp: the doors to other own levels, see hub.h
	BOOL	HubHasLevels();
	int		HubStep(int level, int way);
	BOOL	HubStepList(BOOL bOpen);
	void	HubListPlace(struct SideLook* pLook);
	void	HubListPress(int what, int value);
	void	HubListDrawRow(int row, RECT rect);
	void	HubListDraw(RECT head, RECT foot);
	void	HubShowList();
	BOOL	HubCanBeGame();
	BOOL	HubIsGame();
	void	HubDragStop();
	BOOL	HubMouse(UINT message, POINT pos, int fwKeys);
	void	HubDragDraw();
	void	HubPickOpen();
	void	HubPickItem(int menu, int index);
	void	HubPickTake(int channel, int icon, DWORD paint);
	void	LayersPlace(struct SideLook* pLook);	// buildlayer.cpp
	void	LayersPress(int what, int value);
	void	LayersDrawRow(int row, RECT rect);
	void	LayersDraw(RECT foot);
	void	CornerDraw();				// buildview.cpp
	void	HintDraw(RECT* pChip, char* pText, int row);
	void	CornerGo(POINT pos);
	void	StatusDraw();
	void	SlideBegin(POINT pos);
	void	SlideMove(POINT pos);
	void	ViewDraw();
	BOOL	ViewMouse(UINT message, POINT pos, int fwKeys);
	BOOL	ViewWheel(int turn);
	void	PileOpen(POINT pos);		// buildpile.cpp
	void	PileChoose(int row);
	BOOL	PileMouse(UINT message, POINT pos, int fwKeys);
	void	PileDraw();
	void	ToolsShow();			// buildtool.cpp
	void	ToolsPlace();
	void	ToolsTurn(int panel);
	void	ToolsChoose(int tile);
	BOOL	ToolsMouse(UINT message, POINT pos, int fwKeys);
	BOOL	ToolsKey(WPARAM key);
	void	ToolsDraw();
	void	PickTurn();				// buildpick.cpp
	void	PickAsk(POINT pos, BOOL bPencil);
	BOOL	PickPress(POINT pos, int key);
	void	PickItem(POINT pos);
	void	LinePress(POINT pos, int key, int fwKeys);	// buildline.cpp
	void	LineEnd(POINT cel, int fwKeys);
	BOOL	PlaceOpen(POINT pos);						// buildplace.cpp
	void	PlaceTurn();
	void	PlaceNudge(POINT way);
	BOOL	AlignIsPossible();
	void	AlignDo(int how);
	void	PictureDo(int what);	// buildpicture.cpp
	void	PictureStop();
	void	PictureStep();
	BOOL	PictureGetFile(BOOL bArea, BOOL bClear, WCHAR* pPath);
	void	MapsGetFolder(WCHAR* pPath);
	void	MapsAddFile(WCHAR* pPath, char* pName);
	void	MapsShowFolder(const WCHAR* path);
	void	MapsOpenFolder();
	void	PickTake(DWORD rgb);
	void	PickUpdate();
	void	BuildIgnore(BOOL bIgnore = TRUE);
	void	BoxPlace();				// buildcustom.cpp
	void	ChipPlace();
	void	BoxUpdate(BOOL bNow);
	void	BoxSet(int row, int value, const char* pText);
	void	BoxStep(int row, int way);
	BOOL	BoxHasMouse(POINT pos);
	BOOL	BoxPress(POINT pos, int key);
	BOOL	BoxWheel(int turn);
	BOOL	BoxPaint();
	BOOL	BoxKeyNumber(WPARAM key);
	BOOL	BoxKey(WPARAM key, LPARAM lParam);
	BOOL	BoxChar(WPARAM letter);
	void	BoxDraw();
	void	JumpUpdate();			// buildjump.cpp
	BOOL	JumpPress(POINT pos, int key);
	void	JumpDraw();
	void	ColorUpdate();			// buildpaint.cpp
	void	ColorSet(DWORD paint, BOOL bNew);
	void	ColorSetPart(int row, int value, BOOL bNew);
	void	ColorPress(POINT pos);
	void	ColorTake(DWORD rgb);
	BOOL	ColorDrag(POINT pos, BOOL bPressed);
	void	ColorDraw(POINT mouse, BOOL bCursor);
	void	BuildFillCel(POINT cel, int fwKeys, BOOL bMix);
	void	BuildFillOne(POINT cel, int fwKeys);
	BOOL	BuildIsFillItem();
	void	FillPress(POINT pos, int fwKeys, BOOL bErase);
	void	BuildTellGoals(int before);
	BOOL	BuildIsPencil();		// buildpencil.cpp
	void	PencilLine(POINT to);
	void	PencilPress(POINT pos, BOOL bRight);
	void	PencilMove(POINT pos, int fwKeys, BOOL bOutside);
	void	PencilPick(POINT pos);
	void	PencilPlace();
	BOOL	PencilUpdate();
	void	PencilTurn();
	BOOL	PencilPanelPress(POINT pos);
	void	PencilPanelDraw(POINT mouse, BOOL bCursor);

	BOOL	PlayDown(POINT pos, int fwKeys);
	BOOL	PlayMove(POINT pos, int fwKeys);
	BOOL	PlayUp(POINT pos, int fwKeys);

	BOOL	WriteInfo(int gamer);
	BOOL	ReadInfo(int gamer);

	// not in the original
	void	ChooseGame(int game);
	void	UseCheat(int cheat);
	void	UpdateCheats();
	void	DrawCheats();
	int		GetNbMissions();
	int		GetMenuBlupi();
	void	SetMenuBlupi(int index);
	void	DrawGame(int channel, const char* pFilename, int x, int text, const BYTE* doors);
	const char*	GetMovieFolder();
	BOOL	LoadState(BOOL save);
	void	PutTextInputBox(POINT pos);

	// not in the original, in evcoop.cpp
	UINT	GetLevelPhase();
	void	SessionInit();
	void	SessionStep();
	void	SessionShow();
	void	SessionButton(int message);
	BOOL	SessionEnter();
	void	SessionDraw();
	BOOL	ReadName(int gamer, char* pName);
	BOOL	ReadDoors(int gamer, int game, BYTE* pDoors);
	BOOL	WriteDoors(int gamer, int game, const BYTE* pDoors);
	char*	GetNetName();
	BOOL	SetNetName();
	void	NetNameSetExport(BOOL bExport);
	BOOL	NetNameIsExport();
	void	NetNameInit();
	void	NetNameDraw();
	void	NetNameDrawMenu();
	BOOL	MakerIsMine();
	void	MakerDraw();
	BOOL	AddressJoin();
	void	PortInit();
	void	PortDraw();
	BOOL	PortSet();
	void	LobbyInit();
	void	LobbyInternet();
	void	LobbyTip();
	void	GetLobbyTitle(char* pText);
	void	GetChatLine(int line, char* pText);
	void	SecretButton();
	void	CheatRight();
	void	LobbyDrawTitle();
	void	LobbyMode();
	void	LobbySwitch();
	UINT	GetLobbyPhase();
	BOOL	GameCreate();
	void	BattleRestore();
	void	BattleInit();
	void	BattleChange();
	int		BattleGetPlayer(int button);
	int		BattleGetButton(int player, BOOL bTick);
	BOOL	BattleIsFull();
	POINT	BattleGetPos(int player, BOOL bTick);
	void	BattleDrawPlayers();
	void	BattleSetLevel(int game, int battle);
	void	BattleSetOwn(int index);
	BOOL	BattleIsLevel(int step);
	void	BattleStep(int step);
	void	BattleNextList();
	void	BattleDrawLevel();
	BOOL	BattleBegin();
	void	CoopRestore();
	BOOL	EmoteKey(WPARAM wParam, LPARAM lParam);
	BOOL	EmoteWheel(int turn);
	BOOL	IsBattleInfo();
	void	DrawSetup();
	void	KeepInfo();
	BOOL	SaveIsThere(int gamer);
	int		SaveFree();
	BOOL	SaveIsShown(int gamer);
	int		SaveList(int* pList);
	void	ReadSaves();
	void	SavesChange();
	void	SavePage(int step);
	void	DrawSaves();
	void	DrawSave(POINT pos, const char* pName, char* pDoors);
	int		SaveDetect(POINT pos);
	BOOL	SaveDrag(UINT message, WPARAM wParam, POINT pos);
	BOOL	SaveDragStop();
	BOOL	MoveSave(int from, int to);
	void	EmoteKeyUp(WPARAM wParam);
	void	CustomLobby();
	int		CustomFirst(int gamer);
	int		CustomSave();
	BYTE*	CustomRead(int mission, int* pSize);
	BOOL	CustomShow();
	BOOL	CustomCheck();
	void	CustomStep();
	BOOL	HasFirstItems();		// evjoint.cpp
	BOOL	HasFirstShield();
	void	JointTell(BOOL bLobby, int text, const char* pName = "");
	void	JointLobby();
	void	JointButton();
	BOOL	JointBegin();
	BOOL	JointRead();
	BOOL	JointOpen();
	BOOL	JointPhase(UINT* pPhase);
	void	JointQuit();
	BOOL	JointSave();
	void	JointStep();
	void	JointTreat(CoopEvent* pEvent);
	void	JointDraw();
	void	CoopChoose(int game, int mission);
	void	SaveInit();
	int		SaveFind(int step);
	void	SaveButton(int step);
	void	SaveShow();
	BOOL	IsCopyShown();
	void	CopyLobby();
	void	CopyButton();
	BOOL	IsCopy(int gamer, const char* pHost = NULL, int number = 0);
	void	CopyForget(int gamer);
	void	CopyBegin();
	void	CopyTell(int text, const char* pName = "");
	int		CopyOpen(int number, int game, const BYTE* pDoors, char* pName);
	void	CopySave();
	void	CopyHubStep();
	void	EnterLobby();
	void	EnterDraw();
	void	EnterState();
	void	CoopInternetStep();
	void	CoopCopyCode();
	BOOL	CoopGetTraffic(int line, char* pText);
	void	CoopLogTraffic();
	void	PasteText();
	void	CoopInit();
	void	CoopKeepCheats(BOOL bBegin);
	void	CoopPushChat(const char* pText);
	void	CoopChange();
	int		CoopFindLevel(int step);
	void	CoopStepLevel(int step);
	BOOL	HubCoopBegin();				// several players in a hub of the host
	void	HubCoopGo(BOOL bRefill);
	void	HubCoopNext(int way, int number);
	void	HubChoose(int owner, int root);
	void	CoopDrawLobby();
	BOOL	IsCoopLobby();
	void	CoopShowMap();
	void	SetTip(int button, int tip);
	BOOL	GetOption(int option, char* pName, char* pValue);
	void	CoopDrawMap();
	void	CoopDrawOptions();
	void	CoopSetInit();
	void	CoopSetChange();
	void	CoopSetDraw();
	void	CoopDrawChat();
	void	GetPlayerText(int player, char* pText, BOOL bPing = TRUE);
	void	LobbyTicks();
	void	PlayersInit(UINT from);
	void	PlayersChange();
	void	PlayersDraw();
	void	PlayersButton(int message);
	BOOL	PlayersKey(BOOL bReturn);
	int		ListGet();
	void	ListButton(int step);
	void	CoopSendChat();
	BOOL	IsChatInput();
	BOOL	ChatHasPlace(char letter);
	void	ChatDrawInput(POINT pos, int width, int font, int dy);
	void	LobbyDrawInput();
	void	CoopDrawKeys();
	BOOL	TalkKey(WPARAM wParam, LPARAM lParam);
	BOOL	NpcKey(WPARAM wParam, LPARAM lParam);
	void	NpcEditOpen();		// buildnpc.cpp, like the next ones
	void	NpcEditApply();
	void	NpcEditClose(BOOL bKeep);
	void	NpcEditLeave();
	void	NpcEditStepTo(int step);
	void	NpcEditDraw();
	void	NpcEditShow(int emote);
	void	NpcEditPress(int what, int value, RECT rect);
	BOOL	NpcEditMouse(UINT message, POINT pos, int fwKeys);
	BOOL	NpcEditWheel(int turn);
	void	NpcEditPaste();
	BOOL	NpcEditKey(WPARAM key, LPARAM lParam);
	BOOL	NpcEditChar(WPARAM letter);
	BOOL	IdleKey(WPARAM wParam, LPARAM lParam);
	void	IdleMenu();
	void	IdleButton();
	BOOL	TalkChar(WPARAM wParam, LPARAM lParam);
	void	TalkOpen(BOOL bOpen);
	void	TalkEnter();
	BOOL	TalkIsPossible();
	void	TalkPush(const char* pText);
	void	TalkTell(int text);
	void	TalkDraw();
	BOOL	IsCheatKey(char key);
	void	CoopButton(int message);
	BOOL	HasAllMissions();
	void	CoopTakeSave(int game);
	BOOL	CoopCanSave();
	BOOL	CoopReadSaved(int rank);
	void	CoopTakeSaved();
	BOOL	CoopReadAll();
	BOOL	CoopGo(int mission, BOOL bRefill);
	void	TalkClear();
	BOOL	LevelsAreMine();	// the page of all own levels, see evlevels.cpp
	void	LevelsInit(UINT from);
	void	LevelsAgain();
	void	LevelsPage(int step);
	void	LevelsFolder(int folder);
	BOOL	LevelsBack();
	void	LevelsLookFor(const char* pText);
	void	LevelsPanel(int panel, int folder);
	void	LevelsPanelDone();
	void	LevelsButton(int message);
	void	LevelsOpen(int index);
	void	LevelsDelete();
	void	LevelsMove(const int* pList, int nb, int folder, int before);
	int		LevelsNext(int step);
	BOOL	LevelsIsOn(POINT pos);
	void	LevelsClick(int index);
	void	LevelsDrop(POINT pos);
	BOOL	LevelsMouse(UINT message, WPARAM wParam, POINT pos);
	BOOL	LevelsKey(WPARAM wParam);
	BOOL	LevelsChar(WPARAM wParam);
	BOOL	LevelsGetName(int index, char* pText);
	void	LevelsDrawFind();
	void	LevelsDraw();
	void	LevelsDrawTile(int index, POINT pos, BOOL bFrame);
	void	LevelsDrawFolder(int folder, RECT rect);
	void	LevelsDrawLarge();
	void	LevelsDrawPanel();
	BOOL	ImportPrepare(BYTE* pData, int size, const WCHAR* pName, BOOL* pbTitle);	// many levels at once, see evimport.cpp
	void	ImportAll(BOOL bStay = FALSE);
	int		ImportDrop(WCHAR** ppPath, int nb, BOOL bStay, int* pValue);
	BOOL	DropIsPossible();	// see evdrop.cpp
	void	DropAccept();
	void	DropLevels(WCHAR** ppPath, int nb);
	void	TuneTake(const WCHAR* pPath);
	void	TunePick();
	void	TuneInit(UINT oldPhase);
	void	TuneButton(UINT message);
	void	TuneDraw();
	void	ImportSource(const struct ImportFrom* pSource, struct ImportState* p);
	int		ImportPut(const struct ImportFrom* pSource, struct ImportState* p, const BYTE* pData, int size, const struct ImportMark* pMark, int* pFolder);
	int		HubGetProblem(int level);	// of a door that leads there: a text, or 0
	int		HubGetLevel(int rank);
	void	HubGetPicture(int menu, int index, int* pChannel, int* pIcon, DWORD* pPaint);
	BOOL	HubIsExport();				// this level is exported with all others behind its doors
	BOOL	HubDoExport();
	void	HubDrawExport();
	void	ImportPick(BOOL bFolder);
	void	ImportInit();
	void	ImportShow();
	void	ImportChoose(int choice);
	void	ImportPage(int step);
	void	ImportButton(int message);
	BOOL	ImportKey(WPARAM wParam);
	BOOL	SizeIsPage(); // evsize.cpp
	int		SizeGetRow(POINT pos);
	void	SizeSet(int row, int value);
	void	SizeReady();
	void	SizeReset();
	void	SizeStep(int row, int way, int step);
	BOOL	SizePress(POINT pos);
	BOOL	SizeWheel(int turn);
	BOOL	SizeKey(WPARAM key);
	void	SizeDraw();
	void	ImportDraw();
	void	MapsInit(UINT from);	// pictures of whole levels, see evmaps.cpp
	void	MapsShow();
	void	MapsChoose(int choice);
	void	MapsStop();
	void	MapsLeave();
	int		MapsGetKind();
	BOOL	MapsBegin(int level);
	void	MapsButton(int message);
	BOOL	MapsKey(WPARAM wParam);
	void	MapsDraw();
	void	BestInit();			// the best times, see evbest.cpp
	void	BestPage(int step);
	void	BestButton(int message);
	BOOL	BestKey(WPARAM wParam);
	void	BestDraw();
	int		TakeLevel(BYTE* pLevel, int size, int* pNumber);	// see evkeep.cpp
	void	TakeText(int result, int number, char* pText);
	BOOL	TakeIsShown();
	void	TakeMenu();
	void	TakeButton();
	void	TakeMenuDraw();
	BOOL	TakeIsRecorded(int index);
	void	TakeRecorded(int index, char* pText);
	void	RaceSwitch(int button);
	BOOL	IsKeysPage();		// choosing the keys, see evkeys.cpp
	void	KeysInit();
	void	KeysShow();
	void	KeysWait(int row);
	void	KeysButton(int message);
	void	KeysTake(int key);
	BOOL	KeysKey(WPARAM wParam);
	void	KeysDraw();
	void	KeysHelp(int line, char* pText);
	void	PadKeys();
	UINT	GetPadCross(DWORD angle);
	void	RaceMenu();
	void	RaceMenuDraw();
	void	RecInit();			// the recorded games, see evrecord.cpp
	void	RecChange();
	void	RecPage(int step);
	void	RecButton(int message);
	BOOL	RecKey(WPARAM wParam);
	BOOL	RecEscape();
	void	RecDraw();
	BOOL	RecPlay();
	BOOL	RecLevel(int part);
	BOOL	RecSolo(int part, BOOL bSame);
	void	SoloPhase(UINT oldPhase);
	void	RecStop();
	void	RecStep();
	void	RecSeek(int step);
	void	RecNext();
	void	RecSkip(int step);
	void	RecPause();
	void	RecBarShow();
	void	RecBarStep();
	void	RecBarUse(int item);
	void	RecBarDraw();
	BOOL	RecVideoEnter();		// a video of it: see evvideo.cpp
	void	RecVideoLeave();
	BOOL	RecVideoAdapt();
	void	RecVideoPicture();
	void	RecVideoTakeLook();
	void	RecVideoLook(int step);
	void	RecVideoBegin();
	BOOL	RecVideoNext();
	void	RecVideoEnd(BOOL bCancel);
	void	RecVideoAgain();
	void	RecVideoOpen(BOOL bBar);
	void	RecVideoPage();
	void	RecVideoShow();
	void	RecVideoClose();
	void	RecVideoChange(int row, int step);
	void	RecVideoPull(int step);
	void	RecVideoButton(int message);
	BOOL	RecVideoEvent(UINT message, WPARAM wParam, LPARAM lParam);
	void	RecVideoDraw();
	BOOL	RecEvent(UINT message, WPARAM wParam, LPARAM lParam);
	void	CoopNext(int way, int number);
	void	CoopBack();
	BOOL	CoopBegin();
	BOOL	CoopLeave();
	void	CoopSpeed(int speed);
	void	CoopPause();
	void	TreatCoop(CoopEvent* pEvent);
	

	void	DemoRecStart();
	void	DemoRecStop();
	BOOL	DemoPlayStart();
	void	DemoPlayStop();
	void	DemoRecEvent();

	void	ChatFlush();
	void	ChatPop();
	void	ChatPush(char* str);
	BOOL	TreatTextInput(UINT message, WPARAM wParam, LPARAM lParam);
	BOOL	TextInputDelete();

	//		Network Functions
	BOOL	NetEnumSessions();

	void	MouseRelease();
	void	MouseCapture();

	BOOL	CheckWorld1();
	void	NetAdjustLobbyButtons();

	BOOL	CurrentRead(BOOL bPrivate);
	BOOL	CurrentWrite(int rank);


protected:
	int m_joyIndex;
	int m_joyID;
	int m_nbJoy;
	char m_joyNames[10][100];
	int m_joyIDList[10];
	int m_gamer;
	int m_textHiliStart;
	int m_textHiliEnd;
	int m_textCursorIndex;
	char m_textInput[100];
	char m_name[100];
	char m_names[SAVEPAGE][100];
	BOOL m_bNamesExist[SAVEPAGE]; // original: 10, like m_names
	char m_filenameBuffer[100][256];
	int m_nbFiles;
	int m_filePageOffset;
	int m_fileIndex;
	int m_saveIndex;
	int m_nbVies;
	int m_speed;
	int m_mission;
	int m_private;
	int m_multi;
	UINT m_phase;
	int m_index;
	int m_6d30;
	BOOL m_bDrawMap;
	BOOL m_bPrivate;
	BOOL m_bMulti;
	BOOL m_bBuildOfficialMissions;
	BOOL m_bFullScreen;
	int m_mouseType;
	HINSTANCE m_hInstance;
	HWND m_hWnd;
	CPixmap* m_pPixmap;
	CDecor* m_pDecor;
	CSound* m_pSound;
	CNetwork* m_pNetwork;
	CMovie* m_pMovie;
	char m_movieToStart[260];
	UINT m_phaseAfterMovie;
	CButton m_buttons[MAXBUTTON]; // original: 40
	BOOL m_bRunMovie;
	int m_keyPress;
	CMenu m_menu;
	BOOL m_96b4;
	byte m_96b8[344];
	int m_menuIndex;
	int m_menuDecor[12]; // original: 11
	byte m_9840[32];
	POINT m_oldMousePos;
	BOOL m_bMousePress;
	BOOL m_bHili;
	int m_fileWorld[10];
	int m_fileTime[10];
	POINT m_posToolTips;
	char m_textToolTips[100];
	char m_textToolTips2[100];
	int m_mouseSprite;
	BOOL m_bWaitMouse;
	BOOL m_bHideMouse;
	BOOL m_bDisableMouse;
	BOOL m_bShowMouse;
	BOOL m_bMouseRelease;
	int m_posCheat;
	BOOL m_bMovie;
	BOOL m_9950;
	BOOL m_bAllMissions;
	BOOL m_bHiliInfoButton;
	UINT m_tryPhase;
	int m_tryInsertCount;
	BOOL m_bDemoRec;
	BOOL m_bDemoPlay;
	DemoEvent* m_pDemoBuffer;
	int m_demoTime;
	int m_demoIndex;
	int m_demoEnd;
	int m_demoNumber;
	int m_introTime;
	BOOL m_bInfoHelp;
	char m_chatZone[6][100];
};

extern int GetSaveNumber(int gamer);	// that the others know it by, see evcopy.cpp
extern void FitText(char* pText, int width);	// cuts the end of a text that is too long
extern BOOL BuildIsPanel();		// is a panel open in the editor? See evbuild.cpp
extern POINT BuildGetMouse();	// in the picture

#endif
