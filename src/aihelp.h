// AiHelp.h
//

#ifndef AIHELP_H
#define AIHELP_H

#include <windows.h>
#include <string>

struct Json;

// Not in the original: an AI app can build in the level that is open in the editor. The app talks to the game with MCP, the
// Model Context Protocol (modelcontextprotocol.io), which many of them know. This is only possible after the player has
// written BuildAI=1 into data\settings.def: nothing in the game tells him about it, only the README. Without it, the editor
// doesn't show the button of it (aipanel.cpp) either.
//
// - The AI app starts this program once more, with AIOPTION: that one has no window. It reads what the app writes to its
//   standard input, and answers on its standard output (aiserver.cpp). It knows all tools, but can't do anything alone.
// - For each tool that the app uses, it asks the game through a pipe of Windows (aipipe.cpp). Only programs of the same user
//   on the same computer can open it. Nothing goes over the network.
// - The game does it between two pictures, on the level that is open in the editor (aitools.cpp, aibuild.cpp). What the
//   AI app gets to know is this level, and nothing else: no files, no names, no addresses. All that it does to the blocks
//   and objects is a step for undo, as if the player had done it. The file is only written when the player leaves the editor.
// - aiitems.cpp has the items with their names, and what the AI should know about the game. aicheck.cpp looks for mistakes.

#define AIOPTION		"-mcp"
#define AINAME			"speedy-blupi"		// how the AI app calls it
#define WM_AIHELP		(WM_APP + 2)		// for the window of the game: there is something to do

// The program for the AI app. Returns FALSE if this isn't one.

extern BOOL			AiServerRun(const char* pCommand);
extern const char*	AiGetToolName(int i);					// NULL after the last one

// The pipe.

struct AiRequest
{
	std::string	client;			// the name of the AI app
	std::string	tool;			// empty: it only says that it is there
	Json*		pArgument;
};

enum
{
	AI_OFF,
	AI_WAITS,				// nobody has asked for anything yet
	AI_THERE,				// an AI app is there
	AI_WORKS,				// it has just done something
	AI_OTHER				// another window of the game has the pipe
};

extern void			AiPipeSwitch(BOOL bOn, HWND hWnd);
extern int			AiPipeGetState(char* pClient, int size);
extern AiRequest*	AiPipeTake();							// the game does this now, or NULL
extern void			AiPipeAnswer(const std::string& answer);	// the "content" of the result, and "isError"
extern BOOL			AiPipeAsk(const std::string& request, std::string* pAnswer, DWORD wait);	// from the other side

// What the tools of the game give back.

struct AiAnswer
{
	std::string		text;
	std::string		picture;	// base64
	const char*		pKind;		// "image/jpeg"
	BOOL			bError;
};

extern std::string	AiWriteAnswer(const AiAnswer& answer);
extern const char*	AiGetGuide();
extern void			AiBegin(HWND hWnd);						// when the game starts: is it switched on?
extern BOOL			AiIsOn();

#endif
