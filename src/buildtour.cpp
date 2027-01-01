// BuildTour.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "buildbox.h"
#include "buildside.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "joint.h"
#include "keys.h"
#include "misc.h"
#include "paint.h"
#include "pixmap.h"
#include "resource.h"
#include "settings.h"
#include "text.h"
#include "view.h"

// Not in the original: the tutorial of the editor. It comes when somebody opens a level in the editor for the first time, and
// a button plays it again.
//
// It isn't a film: a second pointer uses the editor itself, with the same functions as the mouse and the keys of the player
// (TourMouse, TourKey). It does this on a practice level, which is never written to a file. Each step begins with a new one
// (TOUR_CLEAN), so the player can go back and forth.
//
// The player only has the buttons of the box at the lower edge, and some keys. Everything else waits until the tutorial is over.
// Then the level, the undo steps and the tools of the player are there again (TOUR_BACK).

#define STAGECELX		40			// the practice level: here is the left upper cell of what is shown
#define STAGECELY		40
#define STAGEDX			7			// so many cells can always be seen between the buttons
#define STAGEDY			5
#define GROUND			4			// this row and the ones below it are the ground
#define STAGELEFT		56			// between the menus...
#define STAGERIGHT		138			// ...and the buttons at the lower right
#define STAGETOP		52			// below the buttons at the top
#define TOURZOOM		4			// close enough that everything can be seen well

#define BOXDX			436			// what is said
#define BOXDY			105
#define BOXBELOW		4
#define BOXSIDE			10
#define LINEDY			16
#define NBLINE			4
#define BARDY			5			// one part for each step
#define KEYDY			18			// the buttons in the box
#define KEYDX			22
#define ENDDX			72

#define WAITBEGIN		1500		// ms: first one looks what this step is about
#define WAITEND			1600		// after the last thing that is done
#define READBASE		2500		// so long a step takes at least...
#define READCHAR		45			// ...and this for each letter
#define MOVEBASE		280			// the pointer needs this for each way...
#define MOVEMOST		900			// ...up to this
#define MOVEPART		24			// a long way is done in parts of so many pixels
#define PRESSTIME		130			// a button of the mouse is down
#define RESTTIME		260			// after a click
#define KEYBEFORE		350			// a key is shown before it is pressed...
#define KEYAFTER		550			// ...and after it
#define WHEELTIME		330
#define TYPETIME		170
#define RINGTIME		380			// of a click
#define MISSTIME		2500		// if a place isn't there for so long, the step goes on without it
#define HINTTIME		6000		// in the end, the button that plays it again is shown

enum
{
	OP_END,
	OP_GO,			// to this place on the stage, in cells
	OP_SCREEN,		// the same, but where it was at the beginning: the level moves
	OP_BUTTON,		// to a button of the editor
	OP_TILE,		// to an item of the open menu
	OP_SPOT,		// to a place in a box or a panel (SPOT_...)
	OP_DOWN,		// a button of the mouse (MK_...)
	OP_UP,
	OP_HOLD,		// Shift or Ctrl
	OP_FREE,
	OP_KEY,
	OP_CTRL,		// a key with Ctrl
	OP_SHOWKEY,		// the same, but nobody presses it
	OP_WHEEL,
	OP_TYPE,
	OP_WAIT,
	OP_FRAME		// around a button, until the next one (0: none)
};

struct TourOp
{
	int			op;
	double		x, y;
	int			value;
	const char*	pText;
};

#define GO(x, y)		{ OP_GO, x, y }
#define SCREEN(x, y)	{ OP_SCREEN, x, y }
#define BUTTON(m)		{ OP_BUTTON, 0, 0, m }
#define TILE(item)		{ OP_TILE, 0, 0, item }
#define TOOL(m)			BUTTON(WM_BUILDTOOLS), CLICK, WAIT(300), { OP_SPOT, m, 0, SPOT_TOOL }, WAIT(200)
#define OPTION(m)		{ OP_SPOT, m, 0, SPOT_TOOL }		// they stay open
#define SPOT(s, i)		{ OP_SPOT, i, 0, s }
#define MAPAT(x, y)		{ OP_SPOT, x, y, SPOT_MAP }
#define CORNERAT(x, y)	{ OP_SPOT, x, y, SPOT_CORNER }
#define SIDE(hit, i)	{ OP_SPOT, (hit)*100+(i), 0, SPOT_SIDE }		// in the window at the right
#define LDOWN			{ OP_DOWN, 0, 0, MK_LBUTTON }
#define LUP				{ OP_UP, 0, 0, MK_LBUTTON }
#define RDOWN			{ OP_DOWN, 0, 0, MK_RBUTTON }
#define RUP				{ OP_UP, 0, 0, MK_RBUTTON }
#define MDOWN			{ OP_DOWN, 0, 0, MK_MBUTTON }
#define MUP				{ OP_UP, 0, 0, MK_MBUTTON }
#define CLICK			LDOWN, LUP
#define RCLICK			RDOWN, RUP
#define MCLICK			MDOWN, MUP
#define HOLD(key)		{ OP_HOLD, 0, 0, key }
#define FREE			{ OP_FREE }
#define KEY(key)		{ OP_KEY, 0, 0, key }
#define CTRL(key)		{ OP_CTRL, 0, 0, key }
#define WHEEL(way)		{ OP_WHEEL, 0, 0, way }
#define WAIT(ms)		{ OP_WAIT, 0, 0, ms }
#define FRAME(m)		{ OP_FRAME, 0, 0, m }

// What is there at the beginning of a step, besides the ground. dx, dy: a rectangle of cells. toX, toY: it goes there and back
// (only if it isn't the same place).

struct TourItem
{
	int		menu, index;
	int		x, y, dx, dy;
	int		toX, toY;
	DWORD	paint;			// its color (see paint.h), or 0
};

#define THING(item, x, y)				{ item, x, y, 1, 1, x, y }
#define FIELD(item, x, y, dx, dy)		{ item, x, y, dx, dy, x, y }
#define WAY(item, x, y, toX, toY)		{ item, x, y, 1, 1, toX, toY }
#define COLORED(item, x, y, color)		{ item, x, y, 1, 1, x, y, PAINT_ON|color }
#define NOTHING								{ -1 }

#define MENUSTART	10

#define TECH		2, 0
#define ROCK		3, 0
#define PALM		1, 1
#define TREE		1, 0
#define LIFT		6, 1
#define CHEST		7, 0
#define CRATE		8, 8
#define BOMB		5, 0
#define GOAL		MENUSTART, 0
#define START		MENUSTART, 1		// this and the next ones: of each color
#define START2		MENUSTART, 2
#define START3		MENUSTART, 3
#define START4		MENUSTART, 4
#define SIGN		MENUCUSTOM, CUSTOM_SIGN
#define TIMED		MENUCUSTOM, CUSTOM_TIMED
#define HEAVY		MENUCUSTOM, CUSTOM_HEAVY
#define WATER		3, 9
#define TELEPORTER	8, 3
#define LIGHTNING	5, 10
#define NPC			MENUCUSTOM, CUSTOM_NPC
#define KEYDOOR		MENUCUSTOM, CUSTOM_KEYDOOR

static const TourItem	scene_none[] = { NOTHING };
static const TourItem	scene_first[] = { THING(PALM, 0, 2), THING(CHEST, 2, 3), FIELD(TECH, 3, 3, 1, 1), THING(CRATE, 4, 3), THING(CHEST, 3, 2), WAY(LIFT, 5, 1, 5, 3), NOTHING };
static const TourItem	scene_pick[] = { COLORED(TECH, 1, 3, 0xE040C0), THING(CHEST, 2, 3), NOTHING };
static const TourItem	scene_area[] = { FIELD(TECH, 1, 3, 2, 1), THING(CHEST, 1, 2), THING(CRATE, 2, 2), NOTHING };
static const TourItem	scene_turn[] = { FIELD(TECH, 1, 1, 1, 3), FIELD(TECH, 2, 3, 1, 1), THING(CHEST, 2, 2), NOTHING };
static const TourItem	scene_move[] =
{
	WAY(LIFT, 8, 3, 8, -3),
	FIELD(TECH, 2, 3, 3, 1), THING(CHEST, 3, 2), THING(PALM, 5, 2), THING(TREE, -4, 2), THING(CRATE, -2, 3), FIELD(ROCK, 9, 2, 4, 2), THING(CHEST, 10, 1),
	FIELD(TECH, 1, -3, 5, 1), THING(CHEST, 2, -4), THING(PALM, 4, -5), FIELD(ROCK, -9, 0, 3, 4), FIELD(TECH, 14, -4, 6, 1), THING(CHEST, 17, -5), NOTHING
};
static const TourItem	scene_time[] = { WAY(LIFT, 1, 3, 4, 3), NOTHING };
static const TourItem	scene_way[] = { THING(CHEST, 1, 3), THING(BOMB, 1, 1), NOTHING };
static const TourItem	scene_free[] = { THING(CRATE, 4, 3), NOTHING };
static const TourItem	scene_color[] = { FIELD(TECH, 1, 3, 3, 1), NOTHING };
static const TourItem	scene_pencil[] = { FIELD(TECH, 0, 1, 3, 1), FIELD(TECH, 1, 2, 1, 1), FIELD(ROCK, 3, 1, 3, 1), THING(CHEST, 4, 0), NOTHING };
static const TourItem	scene_ghost[] = { FIELD(ROCK, 1, 2, 5, 2), THING(CHEST, 5, 1), NOTHING };
static const TourItem	scene_room[] = { FIELD(TECH, 1, 1, 5, 1), FIELD(TECH, 1, 2, 1, 2), FIELD(TECH, 5, 2, 1, 2), NOTHING };
static const TourItem	scene_field[] = { THING(TIMED, 1, 3), NOTHING };
static const TourItem	scene_light[] = { FIELD(TECH, 1, 0, 5, 1), NOTHING };
static const TourItem	scene_gravity[] = { FIELD(TECH, 0, 0, 6, 1), NOTHING };
static const TourItem	scene_sign[] = { THING(SIGN, 1, 3), THING(TIMED, 5, 3), NOTHING };
static const TourItem	scene_exact[] = { THING(CHEST, 1, 3), THING(CRATE, 4, 3), NOTHING };
static const TourItem	scene_layer[] = { FIELD(TECH, 1, 3, 4, 1), THING(CHEST, 1, 2), THING(PALM, 3, 2), THING(CRATE, 4, 2), NOTHING };
static const TourItem	scene_talk[] = { THING(PALM, 0, 2), THING(NPC, 2, 3), NOTHING };
static const TourItem	scene_check[] = { THING(CHEST, 0, 3), FIELD(TECH, 1, 2, 1, 2), THING(KEYDOOR, 2, 3), THING(BOMB, 4, 1), THING(START, 5, 3), NOTHING };
static const TourItem	scene_test[] = { THING(PALM, 0, 2), THING(CHEST, 2, 3), THING(CRATE, 3, 3), WAY(LIFT, 4, 3, 4, 1), THING(START, 1, 3), THING(GOAL, 5, 3), NOTHING };
static const TourItem	scene_friends[] = { THING(START, 0, 3), THING(START2, 1, 3), THING(START3, 2, 3), THING(START4, 3, 3), THING(HEAVY, 4, 3), THING(GOAL, 5, 3), NOTHING };

// What the second pointer does.

static const TourOp	do_first[] = { WAIT(1500), GO(1.5, 1.5), GO(4.5, 2.0), BUTTON(WM_DECOR3), WAIT(600), BUTTON(WM_BUILDREDO), WAIT(600), GO(3.5, 2.8), { OP_END } };
static const TourOp	do_choose[] =
{
	BUTTON(WM_DECOR3), CLICK, WAIT(500), TILE(2), WAIT(500), WHEEL(-1), WAIT(800), WHEEL(-1), WAIT(800), WHEEL(1), WAIT(500), WHEEL(1), WAIT(500), TILE(0), WAIT(200), CLICK,
	GO(1.5, 3.5), CLICK, GO(2.5, 3.5), CLICK, KEY('E'), WAIT(500), BUTTON(WM_DECOR8), CLICK, WAIT(400), TILE(0), CLICK, GO(4.5, 3.5), CLICK, { OP_END }
};
static const TourOp	do_place[] =
{
	GO(1.5, 3.5), CLICK, WAIT(300), GO(2.5, 3.5), LDOWN, GO(5.5, 3.5), LUP, WAIT(500), GO(3.5, 3.5), CLICK, WAIT(350), CLICK, WAIT(350), CLICK, WAIT(500),
	GO(5.5, 3.5), RCLICK, GO(4.5, 3.5), RCLICK, { OP_END }
};
static const TourOp	do_undo[] =
{
	GO(1.5, 3.5), CLICK, GO(2.5, 3.5), CLICK, GO(3.5, 3.5), CLICK, GO(4.5, 2.5), WAIT(200), CTRL('Z'), CTRL('Z'), CTRL('Z'), WAIT(300), CTRL('Y'), CTRL('Y'), CTRL('Y'), WAIT(200),
	BUTTON(WM_BUILDUNDO), CLICK, WAIT(300), CLICK, WAIT(200), BUTTON(WM_BUILDREDO), CLICK, WAIT(300), CLICK, GO(4.5, 2.5), { OP_END }
};
static const TourOp	do_tools[] =
{
	FRAME(WM_BUILDTOOLS), BUTTON(WM_BUILDTOOLS), WAIT(400), CLICK, WAIT(500), { OP_SPOT, WM_BUILDPICK, 0, SPOT_TOOL }, WAIT(700), { OP_SPOT, WM_BUILDFILL, 0, SPOT_TOOL }, WAIT(700), { OP_SPOT, WM_BUILDMAP, 0, SPOT_TOOL }, WAIT(900),
	FRAME(WM_BUILDOPTIONS), BUTTON(WM_BUILDOPTIONS), WAIT(300), CLICK, WAIT(500), OPTION(WM_BUILDLOCK), WAIT(900), OPTION(WM_BUILDSPEED), WAIT(900), FRAME(0), KEY(VK_ESCAPE), WAIT(300), { OP_END }
};
static const TourOp	do_looks[] =
{
	BUTTON(WM_DECOR3), CLICK, WAIT(300), TILE(0), WAIT(400), RCLICK, WAIT(700), SPOT(SPOT_LOOK, 3), WAIT(400), SPOT(SPOT_LOOK, 9), WAIT(400), CLICK, GO(1.5, 3.5), CLICK, WAIT(400), KEY('L'), WAIT(300), CLICK, WAIT(300),
	GO(3.5, 3.5), CLICK, WAIT(300), CLICK, WAIT(300), KEY('V'), WAIT(500), SPOT(SPOT_LOOK, 6), WAIT(300), CLICK, GO(5.5, 3.5), CLICK, WAIT(300), { OP_END }
};
static const TourOp	do_pipette[] =
{
	KEY('I'), GO(1.5, 3.5), WAIT(600), CLICK, WAIT(500), GO(3.5, 3.5), CLICK, WAIT(400), KEY('I'), GO(1.5, 3.5), WAIT(300), RCLICK, WAIT(700), GO(2.5, 3.5), CLICK, WAIT(900), { OP_END }
};
static const TourOp	do_fill[] = { GO(1.3, 1.3), HOLD(VK_SHIFT), LDOWN, GO(5.7, 3.7), LUP, WAIT(700), GO(2.3, 2.3), RDOWN, GO(4.7, 3.7), RUP, FREE, { OP_END } };
static const TourOp	do_room[] = { TOOL(WM_BUILDFILL), CLICK, GO(3.5, 2.6), WAIT(700), CLICK, WAIT(1000), RCLICK, WAIT(700), CLICK, WAIT(500), { OP_END } };
static const TourOp	do_line[] =
{
	KEY('D'), WAIT(300), GO(0.5, 3.5), LDOWN, GO(5.5, 1.5), WAIT(300), LUP, WAIT(700), GO(0.5, 0.5), HOLD(VK_SHIFT), LDOWN, GO(5.5, 0.9), WAIT(300), LUP, FREE, WAIT(400), { OP_END }
};
static const TourOp	do_exact[] =
{
	GO(1.5, 3.5), WAIT(500), HOLD(VK_SHIFT), CTRL(VK_UP), CTRL(VK_UP), CTRL(VK_RIGHT), CTRL(VK_RIGHT), CTRL(VK_RIGHT), FREE, WAIT(600), KEY('X'), WAIT(700), SPOT(SPOT_PLUS, 0), WAIT(200), CLICK, CLICK, CLICK, WAIT(300), SPOT(SPOT_MINUS, 1), CLICK, CLICK, WAIT(300),
	{ OP_TYPE, 0, 0, 0, "2700" }, WAIT(1000), { OP_END }
};
static const TourOp	do_view[] =
{
	KEY('U'), GO(3.5, 2.6), WAIT(900), GO(2.5, 3.5), WAIT(700), SPOT(SPOT_ZOOM, 0), WAIT(1200), GO(4.5, 1.5), KEY('N'), WAIT(500), CORNERAT(44, 39), WAIT(400), LDOWN, CORNERAT(56, 37), CORNERAT(60, 36), LUP, WAIT(700), { OP_END }
};
static const TourOp	do_layer[] =
{
	KEY('Y'), WAIT(700), SIDE(HIT_LOCK, 0), WAIT(200), CLICK, WAIT(300), GO(1.5, 2.5), RCLICK, WAIT(900), GO(2.5, 3.5), RCLICK, WAIT(500), SIDE(HIT_SHOW, 1), WAIT(200), CLICK, WAIT(1300), CLICK, WAIT(300), KEY('Y'), WAIT(300), { OP_END }
};
static const TourOp	do_talk[] =
{
	GO(2.5, 3.5), WAIT(900), SPOT(SPOT_TALK, 0), WAIT(1500), SPOT(SPOT_PLUS, 0), CLICK, WAIT(300), CLICK, WAIT(300), CLICK, WAIT(700), SPOT(SPOT_CHIP, 0), WAIT(300), CLICK, SPOT(SPOT_SWATCH, 4), WAIT(300), CLICK, WAIT(900), { OP_END }
};
static const TourOp	do_check[] =
{
	KEY('K'), WAIT(1200), SIDE(HIT_ROW, 3), WAIT(300), CLICK, WAIT(1000), SIDE(HIT_ROW, 2), WAIT(300), CLICK, WAIT(1200), KEY('A'), WAIT(900), SIDE(HIT_ROW, 1), WAIT(300), CLICK, WAIT(1200), KEY('A'), WAIT(300), { OP_END }
};
static const TourOp	do_save[] =
{
	FRAME(WM_BUILDTOOLS), TOOL(WM_BUILDVERSIONS), WAIT(2200), OPTION(WM_BUILDPICTURE), WAIT(2200), FRAME(0), KEY(VK_ESCAPE), WAIT(300), { OP_END }
};
static const TourOp	do_pick[] =
{
	GO(1.5, 3.5), WAIT(200), MCLICK, WAIT(500), GO(3.5, 3.5), CLICK, GO(2.5, 3.5), WAIT(200), KEY('Q'), WAIT(500), GO(4.5, 3.5), CLICK, KEY('1'), GO(3.5, 2.5), CLICK,
	BUTTON(WM_BUILDITEM2), CLICK, GO(4.5, 2.5), CLICK, { OP_END }
};
static const TourOp	do_area[] =
{
	TOOL(WM_BUILDAREA), CLICK, GO(1.2, 2.2), LDOWN, GO(2.8, 3.8), LUP, WAIT(700), GO(2.5, 3.2), LDOWN, GO(5.5, 3.2), LUP, WAIT(600), LDOWN, GO(4.5, 2.2), LUP, WAIT(700), RCLICK, { OP_END }
};
static const TourOp	do_copy[] =
{
	TOOL(WM_BUILDAREA), CLICK, GO(1.2, 2.2), LDOWN, GO(2.8, 3.8), LUP, WAIT(400), CTRL('C'), GO(4.5, 3.5), CLICK, GO(6.4, 3.5), CLICK, WAIT(300), RCLICK, WAIT(600),
	CTRL('V'), GO(4.5, 1.5), CLICK, WAIT(300), RCLICK, { OP_END }
};
static const TourOp	do_cut[] =
{
	TOOL(WM_BUILDAREA), CLICK, GO(1.2, 2.2), LDOWN, GO(2.8, 3.8), LUP, WAIT(400), CTRL('X'), GO(5.5, 3.5), CLICK, RCLICK, WAIT(400),
	TOOL(WM_BUILDAREA), CLICK, GO(4.2, 2.2), LDOWN, GO(5.8, 2.8), LUP, WAIT(400), KEY(VK_DELETE), { OP_END }
};
static const TourOp	do_turn[] =
{
	TOOL(WM_BUILDAREA), CLICK, GO(1.2, 1.2), LDOWN, GO(3.8, 3.8), LUP, WAIT(300), CTRL('M'), WAIT(300), CTRL('R'), WAIT(200), CTRL('R'), WAIT(300),
	CTRL('C'), GO(5.5, 2.5), CTRL('R'), CLICK, { OP_END }
};
static const TourOp	do_piece[] =
{
	TOOL(WM_BUILDAREA), CLICK, GO(1.2, 2.2), LDOWN, GO(2.8, 3.8), LUP, WAIT(300), BUTTON(WM_BUILDKEEP), WAIT(300), CLICK, WAIT(700), TOOL(WM_BUILDPIECES), CLICK, WAIT(600),
	SPOT(SPOT_PIECE, 0), WAIT(300), CLICK, GO(4.5, 3.5), CLICK, GO(6.4, 3.5), CLICK, RCLICK, { OP_END }
};
static const TourOp	do_move[] =
{
	SCREEN(3.5, 1.5), WHEEL(1), WHEEL(1), WHEEL(1), WHEEL(-1), WHEEL(-1), WHEEL(-1), HOLD(VK_SHIFT), WHEEL(-1), WHEEL(-1), WHEEL(1), WHEEL(1), FREE,
	MDOWN, SCREEN(1.5, 2.5), SCREEN(4.5, 3.5), SCREEN(3.5, 1.5), MUP, WAIT(200), HOLD(VK_CONTROL), WHEEL(-1), WAIT(500), WHEEL(-1), WAIT(700), WHEEL(1), WAIT(500), WHEEL(1), FREE, WAIT(200),
	KEY(VK_TAB), WAIT(900), MAPAT(56, 37), WAIT(300), CLICK, { OP_END }
};
static const TourOp	do_speed[] =
{
	BUTTON(WM_BUILDOPTIONS), CLICK, WAIT(300), OPTION(WM_BUILDSPEED), WAIT(500), CLICK, WAIT(300), BUTTON(WM_BUILDOPTIONS), CLICK, SCREEN(3.5, 1.5), WHEEL(1), WHEEL(1), WAIT(300), WHEEL(-1), WHEEL(-1), WAIT(300),
	BUTTON(WM_BUILDOPTIONS), CLICK, WAIT(200), OPTION(WM_BUILDSPEED), CLICK, WAIT(300), BUTTON(WM_BUILDOPTIONS), CLICK, SCREEN(3.5, 1.5), WHEEL(1), WHEEL(1), WAIT(300), WHEEL(-1), WHEEL(-1), { OP_END }
};
static const TourOp	do_lift[] = { GO(1.5, 3.5), CLICK, WAIT(400), GO(4.5, 3.5), CLICK, WAIT(1300), LDOWN, GO(5.5, 1.5), LUP, WAIT(1500), { OP_END } };
static const TourOp	do_time[] =
{
	GO(1.5, 3.5), WAIT(900), SPOT(SPOT_PLUS, 0), CLICK, WAIT(200), CLICK, WAIT(200), CLICK, WAIT(400), SPOT(SPOT_PLUS, 1), WAIT(400), { OP_TYPE, 0, 0, 0, "1.5" }, WAIT(700), GO(5.8, 1.2), WAIT(1200), { OP_END }
};
static const TourOp	do_way[] = { GO(1.5, 3.5), CLICK, WAIT(400), GO(4.5, 3.5), CLICK, WAIT(700), GO(1.5, 1.5), CLICK, GO(5.5, 2.5), CLICK, WAIT(1200), { OP_END } };
static const TourOp	do_free[] =
{
	BUTTON(WM_BUILDOPTIONS), CLICK, WAIT(400), OPTION(WM_BUILDGRID), WAIT(200), CLICK, WAIT(300), OPTION(WM_BUILDFREE), WAIT(200), CLICK, WAIT(300), OPTION(WM_BUILDSTACK), WAIT(200), CLICK, WAIT(400),
	BUTTON(WM_BUILDOPTIONS), CLICK, GO(0.5, 3.5), CLICK, GO(1.5, 3.2), CLICK, GO(2.5, 2.8), CLICK, GO(0.5, 3.5), MDOWN, GO(5.3, 1.9), MUP, WAIT(300), GO(4.5, 3.5), CLICK, { OP_END }
};
static const TourOp	do_color[] =
{
	GO(2.4, 3.5), WAIT(900), SPOT(SPOT_CHIP, 0), WAIT(300), CLICK, WAIT(300), SPOT(SPOT_SWATCH, 1), CLICK, WAIT(400), SPOT(SPOT_SWATCH, 4), CLICK, WAIT(400), SPOT(SPOT_SWATCH, 6), CLICK, WAIT(400),
	GO(5.8, 1.5), WAIT(500), GO(4.5, 3.5), CLICK, GO(5.5, 3.5), CLICK, { OP_END }
};
static const TourOp	do_pencil[] =
{
	TOOL(WM_BUILDPENCIL), CLICK, WAIT(300), SPOT(SPOT_PENCILTURN, 0), CLICK, WAIT(200), SPOT(SPOT_SWATCH, 6), CLICK, WAIT(200), SPOT(SPOT_PENCILTURN, 0), CLICK,
	GO(0.5, 1.5), CLICK, GO(4.5, 0.5), CLICK, SPOT(SPOT_PENCILMODE, 1), CLICK, GO(1.5, 1.5), WAIT(400), CLICK, WAIT(500), GO(3.5, 1.5), WAIT(300), CLICK, WAIT(600), RCLICK, { OP_END }
};
static const TourOp	do_new[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(400), TILE(CUSTOM_WATER), WAIT(800), TILE(CUSTOM_NESTBIRD), WAIT(800), TILE(CUSTOM_KEY), WAIT(800), TILE(CUSTOM_ONEWAY), WAIT(300), CLICK,
	GO(1.5, 3.5), CLICK, WAIT(400), CLICK, WAIT(400), BUTTON(WM_DECOR12), CLICK, TILE(CUSTOM_ICE), WAIT(300), CLICK, GO(3.5, 3.5), LDOWN, GO(5.5, 3.5), LUP, { OP_END }
};
static const TourOp	do_field[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(300), TILE(CUSTOM_FIELD), WAIT(400), CLICK, GO(3.5, 1.5), LDOWN, GO(3.5, 3.5), LUP, WAIT(700), BUTTON(WM_DECOR12), CLICK, WAIT(200), TILE(CUSTOM_SLIMEBOMB), WAIT(300), CLICK,
	GO(5.5, 3.5), CLICK, BUTTON(WM_DECOR12), CLICK, WAIT(200), TILE(CUSTOM_ELECBOMB), WAIT(300), CLICK, GO(6.4, 3.5), CLICK, WAIT(500), { OP_END }
};
static const TourOp	do_gravity[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(300), TILE(CUSTOM_GRAVITY), WAIT(500), CLICK, GO(1.5, 3.5), CLICK, GO(2.5, 3.5), CLICK, WAIT(1200), GO(4.5, 3.5), CLICK, WAIT(700), { OP_TYPE, 0, 0, 0, "2" }, WAIT(900),
	SPOT(SPOT_SWATCH, 3), WAIT(300), CLICK, WAIT(1500), { OP_END }
};
static const TourOp	do_cannon[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(300), TILE(CUSTOM_CANNON), WAIT(500), CLICK, GO(1.5, 3.5), CLICK, WAIT(900), SPOT(SPOT_MINUS, 0), WAIT(200), CLICK, CLICK, CLICK, WAIT(600), SPOT(SPOT_PLUS, 1), WAIT(300), CLICK, WAIT(700), SPOT(SPOT_MINUS, 2), WAIT(300), CLICK, WAIT(200), CLICK, WAIT(200), CLICK, WAIT(900),
	BUTTON(WM_DECOR7), CLICK, WAIT(300), TILE(12), WAIT(300), CLICK, GO(3.5, 3.5), CLICK, GO(5.5, 3.5), CLICK, GO(3.5, 3.5), WAIT(900), SPOT(SPOT_MINUS, 4), SPOT(SPOT_PLUS, 4), WAIT(300), CLICK, WAIT(300), SPOT(SPOT_MINUS, 4), CLICK, CLICK, WAIT(900), { OP_END }
};
static const TourOp	do_light[] =
{
	GO(1.5, 1.5), CLICK, WAIT(900), { OP_TYPE, 0, 0, 0, "1" }, WAIT(900), GO(4.5, 1.5), CLICK, WAIT(900), SPOT(SPOT_PLUS, 0), WAIT(300), CLICK, WAIT(900), { OP_END }
};
static const TourOp	do_chest[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(300), TILE(CUSTOM_CHEST), WAIT(400), CLICK, GO(0.5, 3.5), CLICK, GO(2.5, 3.5), CLICK, WAIT(900), BUTTON(WM_DECOR9), CLICK, WAIT(300), TILE(2), WAIT(300), CLICK,
	GO(5.5, 3.5), CLICK, WAIT(900), { OP_TYPE, 0, 0, 0, "25" }, WAIT(900), { OP_END }
};
static const TourOp	do_tele[] =
{
	GO(1.5, 2.5), CLICK, WAIT(900), SPOT(SPOT_CHIP, 0), WAIT(200), CLICK, WAIT(300), SPOT(SPOT_SWATCH, 6), CLICK, WAIT(400), GO(0.4, 3.5), WAIT(600), GO(5.5, 2.5), CLICK, WAIT(900), SPOT(SPOT_JUMP, 0), WAIT(900), CLICK, WAIT(1200), CLICK, WAIT(700), GO(5.5, 2.5), WAIT(700), { OP_TYPE, 0, 0, 0, "5" }, WAIT(1200), { OP_END }
};
static const TourOp	do_ghost[] =
{
	BUTTON(WM_DECOR12), CLICK, WAIT(300), TILE(CUSTOM_GHOST), WAIT(500), CLICK, GO(1.5, 3.5), LDOWN, GO(4.5, 3.5), LUP, WAIT(900), RCLICK, { OP_END }
};
static const TourOp	do_sign[] =
{
	GO(1.5, 3.5), WAIT(700), { OP_TYPE, 0, 0, 0, "Mind the gap!" }, WAIT(400), KEY(VK_RETURN), GO(5.5, 3.5), WAIT(700), { OP_TYPE, 0, 0, 0, "15" }, WAIT(700), { OP_END }
};
static const TourOp	do_start[] =
{
	BUTTON(WM_DECOR11), CLICK, WAIT(300), TILE(1), CLICK, GO(0.5, 3.5), CLICK, BUTTON(WM_DECOR8), CLICK, WAIT(300), TILE(0), CLICK, GO(2.5, 3.5), CLICK, GO(3.5, 3.5), CLICK,
	BUTTON(WM_DECOR11), CLICK, WAIT(300), TILE(0), CLICK, GO(5.5, 3.5), CLICK, { OP_END }
};
static const TourOp	do_hub[] =
{
	FRAME(WM_BUILDTOOLS), TOOL(WM_BUILDHUB), WAIT(1200), CLICK, FRAME(0), WAIT(900),
	SIDE(HIT_ROW, 0), WAIT(300), LDOWN, GO(1.5, 3.5), WAIT(300), LUP, WAIT(900), SIDE(HIT_ROW, 1), WAIT(300), LDOWN, GO(4.5, 3.5), WAIT(300), LUP, WAIT(900),
	SIDE(HIT_DOOR, 2), WAIT(1500), CLICK, GO(3.5, 3.5), WAIT(200), CLICK, WAIT(1800), SIDE(HIT_DOOR, 1), WAIT(1800), GO(2.5, 2.5), WAIT(300), { OP_END }
};
static const TourOp	do_test[] =
{
	FRAME(WM_PHASE_PLAYTEST), BUTTON(WM_PHASE_PLAYTEST), WAIT(3000), FRAME(WM_BUILDTOOLS), TOOL(WM_BUILDHERE), WAIT(2000), BUTTON(WM_BUILDTOOLS), CLICK, FRAME(0), GO(2.5, 2.5), { OP_SHOWKEY, 0, 0, 'T' }, WAIT(500), { OP_END }
};
static const TourOp	do_page[] = { FRAME(WM_PHASE_INFO), BUTTON(WM_PHASE_INFO), WAIT(3000), { OP_END } };
static const TourOp	do_friends[] = { GO(0.5, 2.6), WAIT(300), GO(3.5, 2.6), WAIT(500), GO(4.5, 2.6), WAIT(500), { OP_END } };
static const TourOp	do_last[] =
{
	KEY('H'), WAIT(700), KEY('H'), WAIT(400), KEY(VK_F1), WAIT(1800), KEY(VK_F1), WAIT(200), FRAME(WM_BUILDTOOLS), TOOL(WM_BUILDTOUR), WAIT(2500), { OP_END }
};

struct TourPart
{
	const TourItem*	pScene;
	const TourOp*	pOp;
	int				text;			// its name, and the next one is what is said
	int				menu, index;	// this item is chosen at first
};

static const TourPart	table_part[] =
{
	{ scene_first,		do_first,	TX_TOUR1,		TECH },
	{ scene_none,		do_choose,	TX_TOUR3,		TREE },
	{ scene_none,		do_place,	TX_TOUR5,		TECH },
	{ scene_none,		do_undo,	TX_TOUR7,		TECH },
	{ scene_none,		do_tools,	TX_TOURTOOLS1,	TECH },
	{ scene_none,		do_looks,	TX_TOURLOOKS1,	TECH },
	{ scene_none,		do_fill,	TX_TOUR9,		TECH },
	{ scene_room,		do_room,	TX_TOURROOM1,	WATER },
	{ scene_none,		do_line,	TX_TOURLINE1,	TECH },
	{ scene_pick,		do_pick,	TX_TOUR11,	TECH },
	{ scene_area,		do_area,	TX_TOUR13,	TECH },
	{ scene_area,		do_copy,	TX_TOUR15,	TECH },
	{ scene_area,		do_cut,		TX_TOUR17,	TECH },
	{ scene_turn,		do_turn,	TX_TOUR19,	TECH },
	{ scene_area,		do_piece,	TX_TOUR21,	TECH },
	{ scene_move,		do_move,	TX_TOUR23,	TECH },
	{ scene_move,		do_speed,	TX_TOURSPEED1,	TECH },
	{ scene_move,		do_view,	TX_TOURVIEW1,	TECH },
	{ scene_none,		do_lift,	TX_TOUR25,	LIFT },
	{ scene_time,		do_time,	TX_TOUR27,	TECH },
	{ scene_way,		do_way,		TX_TOUR29,	LIFT },
	{ scene_free,		do_free,	TX_TOUR31,	CHEST },
	{ scene_exact,		do_exact,	TX_TOUREXACT1,	CHEST },
	{ scene_layer,		do_layer,	TX_TOURLAYER1,	TECH },
	{ scene_color,		do_color,	TX_TOUR33,	TECH },
	{ scene_pencil,		do_pencil,	TX_TOUR35,	TECH },
	{ scene_pick,		do_pipette,	TX_TOURPICK1,	CRATE },
	{ scene_none,		do_new,		TX_TOUR37,	TECH },
	{ scene_field,		do_field,	TX_TOURFIELD1,	TECH },
	{ scene_gravity,	do_gravity,	TX_TOURGRAVITY1,	TECH },
	{ scene_light,		do_light,	TX_TOURLIGHT1,	LIGHTNING },
	{ scene_none,		do_cannon,	TX_TOURCANNON1,	TECH },
	{ scene_none,		do_chest,	TX_TOURCHEST1,	TECH },
	{ scene_none,		do_tele,	TX_TOURTELE1,	TELEPORTER },
	{ scene_ghost,		do_ghost,	TX_TOUR39,	TECH },
	{ scene_sign,		do_sign,	TX_TOUR41,	TECH },
	{ scene_talk,		do_talk,	TX_TOURTALK1,	TECH },
	{ scene_none,		do_start,	TX_TOUR43,	TECH },
	{ scene_none,		do_hub,		TX_TOURHUB1,	TECH },
	{ scene_test,		do_test,	TX_TOUR45,	TECH },
	{ scene_check,		do_check,	TX_TOURCHECK1,	TECH },
	{ scene_test,		do_save,	TX_TOURSAVE1,	TECH },
	{ scene_test,		do_page,	TX_TOUR47,	TECH },
	{ scene_friends,	do_friends,	TX_TOUR49,	TECH },
	{ scene_test,		do_last,	TX_TOUR51,	TECH },
};
#define NBPART	(int)(sizeof(table_part)/sizeof(table_part[0]))

enum { TOURKEY_BACK, TOURKEY_PAUSE, TOURKEY_NEXT, TOURKEY_END, NBTOURKEY };

struct TourState
{
	BOOL	bOn;
	BOOL	bAsk;			// it begins with the next picture
	BOOL	bEnd;			// it ends with it
	BOOL	bScene;			// the step begins again with it
	BOOL	bPause;
	int		part;
	const TourOp*	pOp;
	BOOL	bBegun;			// of this one
	DWORD	last;			// when TourStep was called
	int		time;			// of this step (ms)
	int		opTime;
	int		length;			// how long the step takes at least
	double	x, y;			// the second pointer, in the picture of the level
	double	fromX, fromY;
	POINT	hud;			// the same in the layer of the counters
	int		keys;			// MK_...
	BOOL	bCtrl;
	int		key[3];			// what is shown next to it (VK_...)
	int		nbKey;
	int		keyTime;		// it stays for so long (-1: as long as it is held)
	int		wheel;			// it shows the wheel (1, -1)...
	int		wheelTime;		// ...for so long
	int		ringTime;		// since the last click
	int		letter;			// OP_TYPE
	int		frame;			// OP_FRAME
	BOOL	bZoom;			// this step zooms
	POINT	view, screen;	// the sizes: the picture, GetScreen()...
	POINT	window;			// ...and the window
	POINT	stage;			// where the stage is in the picture
	int		over;			// the button of the box where the mouse of the player is
	int		overPart;		// or the part of the bar
	int		hint;			// the button that plays it again is shown for so long
};

static TourState	g_tour = { 0 };

// What the player has chosen

struct TourKept
{
	BuildTool	tool;
	int			zoom;
	int			menuIndex;
	int			menu[NBMENUDECOR];
	int			menuDecor[NBMENUDECOR];
	int			key, channel, slime, keyMore, time;
	BOOL		bBelt;
};

static TourKept		g_kept;

BOOL TourIsOn()
{
	return g_tour.bOn;
}

BOOL TourHasCtrl()
{
	return g_tour.bCtrl;
}

BOOL TourHasShift()
{
	return (g_tour.keys & MK_SHIFT) != 0;
}

/////////////////////////////////////////////////////////////////////////////
// Where the box is, in the layer of the counters

static POINT GetScreen()
{
	return IsHud() ? GetHudDim() : g_viewDim;
}

static RECT GetBox()
{
	POINT	screen = GetScreen();
	int		left = ViewToHud(POINT(STAGELEFT, 0)).x, right = ViewToHud(POINT(g_viewDim.x-STAGERIGHT, 0)).x, x = (left+right-BOXDX)/2, y = screen.y-BOXBELOW-BOXDY;

	return RECT(x, y, x+BOXDX, y+BOXDY);
}

int TourGetRoom(int bottom, BOOL bHud)
{
	int		top;

	if ( !g_tour.bOn )  return bottom;
	top = GetBox().top;
	return min(bottom, bHud ? top : HudToView(POINT(0, top)).y);
}

static RECT GetKey(int key)
{
	static const int	table_left[NBTOURKEY] = { ENDDX+4+3*(KEYDX+3), ENDDX+4+2*(KEYDX+3), ENDDX+4+KEYDX+3, ENDDX };
	RECT	box = GetBox();
	int		x = box.right-BOXSIDE+4-table_left[key];

	return RECT(x, box.top+5, x+((key == TOURKEY_END) ? ENDDX : KEYDX), box.top+5+KEYDY);
}

static RECT GetPart(int part)
{
	RECT	box = GetBox();
	int		width = BOXDX-2*BOXSIDE, x = box.left+BOXSIDE;

	return RECT(x+part*width/NBPART, box.bottom-7-BARDY, x+(part+1)*width/NBPART-1, box.bottom-7);
}

static int GetPartAt(POINT pos)
{
	RECT	rect;
	int		i;

	for ( i=0 ; i<NBPART ; i++ )
	{
		rect = GetPart(i);
		if ( BoxIsInside(RECT(rect.left, rect.top-5, rect.right+1, rect.bottom+6), pos) )  return i;
	}
	return -1;
}

/////////////////////////////////////////////////////////////////////////////
// The second pointer. These are the same functions, in the same order, as in CEvent::TreatEventBase, but the mouse of the
// player stays where it is.

void CEvent::TourMouse(UINT message, POINT pos, int fwKeys)
{
	LPARAM	lParam = MAKELPARAM(pos.x, pos.y);
	BOOL	bDown = (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN), bUp = (message == WM_LBUTTONUP || message == WM_RBUTTONUP);

	if ( message == WM_MBUTTONDOWN || message == WM_MBUTTONUP )
	{
		BuildMouse(message, lParam, fwKeys);
		return;
	}
	if ( bDown )
	{
		m_bMousePress = TRUE;
		m_pDecor->UndoStroke();
	}
	if ( bUp )  m_bMousePress = FALSE;
	if ( bUp && ItemsMouse(message, pos, fwKeys) )  return;
	if ( BuildHasMouse(message) && BuildMouse(message, lParam, fwKeys) )  return;
	if ( !bUp && ItemsMouse(message, pos, fwKeys) )  return;
	if ( EventButtons(message, fwKeys, lParam) )  return;
	if ( BuildMouse(message, lParam, fwKeys) )  return;
	if ( bDown )                          BuildDown(pos, fwKeys);
	else if ( message == WM_MOUSEMOVE )  BuildMove(pos, fwKeys);
}

void CEvent::TourKey(int key)
{
	m_posCheat = 0;
	if ( !g_tour.bCtrl && BoxKey(key, 0) )  return;
	if ( BuildKey(key, 0) || !g_tour.bCtrl || (key != 'Z' && key != 'Y') )  return;
	if ( m_pDecor->UndoIsPossible(key == 'Y') )  BuildClick();
	BuildUndo(key == 'Y');
}

static POINT GetPos()
{
	return POINT((int)floor(g_tour.x+0.5), (int)floor(g_tour.y+0.5));
}

static int GetMouseKeys()
{
	return g_tour.keys | (g_tour.bCtrl ? MK_CONTROL : 0);
}

// Goes there in small parts, so that it passes each cell even if the computer is slow.

void CEvent::TourMove(double x, double y)
{
	int		i, nb = (int)(max(fabs(x-g_tour.x), fabs(y-g_tour.y))/MOVEPART)+1;
	double	fromX = g_tour.x, fromY = g_tour.y;

	for ( i=1 ; i<=nb ; i++ )
	{
		g_tour.x = fromX+(x-fromX)*i/nb;
		g_tour.y = fromY+(y-fromY)*i/nb;
		TourMouse(WM_MOUSEMOVE, GetPos(), GetMouseKeys());
	}
	g_tour.hud = ViewToHud(GetPos());
}

// Where this one goes, in the picture of the level. Returns FALSE if it isn't there (yet).

BOOL CEvent::TourGetPlace(const TourOp* pOp, POINT* pPos)
{
	POINT	view = m_pDecor->GetPosView();
	int		index;

	switch ( pOp->op )
	{
		case OP_GO:
			*pPos = POINT((int)((STAGECELX+pOp->x)*DIMOBJX)-view.x, (int)((STAGECELY+pOp->y)*DIMOBJY)-view.y);
			return TRUE;

		case OP_SCREEN:
			*pPos = g_tour.stage+POINT((int)(pOp->x*DIMOBJX), (int)(pOp->y*DIMOBJY));
			return TRUE;

		case OP_BUTTON:
			index = GetButtonIndex(pOp->value);
			if ( index < 0 || m_buttons[index].GetHide() )  return FALSE;
			*pPos = ToolsToView(GetButtonPos(index)+POINT(DIMBUTTONX/2, DIMBUTTONY/2));
			return TRUE;

		case OP_TILE:
			return ItemsGetPlace(pOp->value, pPos);

		case OP_SPOT:
			if ( !PanelGetSpot(pOp->value, POINT((int)pOp->x, (int)pOp->y), pPos) && !BoxGetSpot(pOp->value, (int)pOp->x, pPos) && !JumpGetSpot(pOp->value, pPos) &&
				 !LooksGetSpot(pOp->value, (int)pOp->x, pPos) && !ToolsGetSpot(pOp->value, (int)pOp->x, pPos) && !SideGetSpot(pOp->value, (int)pOp->x, pPos) &&
				 !ViewGetSpot(pOp->value, POINT((int)pOp->x, (int)pOp->y), pPos) )  return FALSE;
			*pPos = HudToView(*pPos);
			return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// The steps

void CEvent::TourPut(const TourItem* pItem)
{
	int		x, y;

	if ( !BuildChoose(pItem->menu, pItem->index) )  return;
	NextSetPaint(pItem->menu, pItem->index, pItem->paint);
	if ( pItem->toX != pItem->x || pItem->toY != pItem->y )
	{
		BuildCel(POINT(STAGECELX+pItem->x, STAGECELY+pItem->y), MK_LBUTTON, TRUE);
		BuildCel(POINT(STAGECELX+pItem->toX, STAGECELY+pItem->toY), MK_LBUTTON, TRUE);
		return;
	}
	for ( y=0 ; y<pItem->dy ; y++ )
	{
		for ( x=0 ; x<pItem->dx ; x++ )  BuildCel(POINT(STAGECELX+pItem->x+x, STAGECELY+pItem->y+y), MK_LBUTTON, pItem->menu == MENUSTART);
	}
}

// Everything is like at the beginning of this step.

void CEvent::TourScene()
{
	static const TourItem	ground = FIELD(ROCK, -STAGECELX, GROUND, OLDCELX, 16);
	const TourPart*	pPart = &table_part[g_tour.part];
	const TourItem*	pItem;
	char	text[400];
	POINT	pos, view;
	int		room;

	BuildDragStop();
	m_bMousePress = FALSE;
	CustomTour(TOUR_CLEAN);
	PaintTour(TOUR_CLEAN);
	PencilTour(TOUR_CLEAN);
	PieceTour(TOUR_CLEAN);
	BuildTour(TOUR_CLEAN);
	SetSetting(SET_BUILDFREE, NOSETTING);
	SetSetting(SET_BUILDGRID, NOSETTING);
	SetSetting(SET_BUILDSTACK, NOSETTING);
	SetSetting(SET_BUILDLOCK, NOSETTING);
	SetSetting(SET_BUILDCORNER, NOSETTING);
	SetSetting(SET_BUILDSTATUS, NOSETTING);
	SetSetting(SET_BUILDTRACE, NOSETTING);
	SetSetting(SET_BUILDSPEED, NOSETTING);
	g_buildSlime   = 1;
	g_buildKeyMore = 0;
	g_buildTime    = TIMEDUSUAL;
	BuildInit();
	ShowNote(0);
	m_pDecor->LevelTour(TOUR_CLEAN);

	g_tour.keys    = 0;
	g_tour.bCtrl   = FALSE;
	g_tour.pOp     = pPart->pOp;
	g_tour.bBegun  = FALSE;
	g_tour.time    = 0;
	g_tour.opTime  = 0;
	g_tour.nbKey   = 0;
	g_tour.keyTime = 0;
	g_tour.wheelTime = 0;
	g_tour.ringTime  = RINGTIME;
	g_tour.frame   = 0;
	g_tour.bZoom   = FALSE;
	g_tour.bScene  = FALSE;
	LoadString(table_part[g_tour.part].text+1, text, sizeof(text));
	g_tour.length = READBASE+READCHAR*strlen(text);

	TourPut(&ground);
	BuildChoose(TECH);		// a lift looks like the last blocks
	for ( pItem=pPart->pScene ; pItem->menu!=-1 ; pItem++ )  TourPut(pItem);
	BuildChoose(TECH);
	BuildChoose(pPart->menu, pPart->index);
	m_pDecor->UndoForget();

	// The stage is in the middle of what is free.
	view = m_pDecor->GetPosView();
	room = TourGetRoom(g_viewDim.y, FALSE)-STAGETOP-STAGEDY*DIMOBJY;
	pos.x = STAGELEFT+max((g_viewDim.x-STAGERIGHT-STAGELEFT-STAGEDX*DIMOBJX)/2, -1);
	pos.y = STAGETOP+max(room/2, min(room, 0));
	m_pDecor->ScrollView(STAGECELX*DIMOBJX-pos.x-view.x, STAGECELY*DIMOBJY-pos.y-view.y);
	g_tour.stage = pos;

	pos = HudToView(g_tour.hud);
	g_tour.x = min(max(pos.x, STAGELEFT), g_viewDim.x-20);
	g_tour.y = min(max(pos.y, 8), TourGetRoom(g_viewDim.y, FALSE)-20);
	TourMove(g_tour.x, g_tour.y);
	BuildButtons();
}

// Shows a key next to the pointer.

static void ShowKey(int key, BOOL bCtrl, int time)
{
	g_tour.nbKey = 0;
	if ( bCtrl )  g_tour.key[g_tour.nbKey++] = VK_CONTROL;
	if ( key != 0 )  g_tour.key[g_tour.nbKey++] = key;
	g_tour.keyTime = time;
}

// Goes on with what is done now. Returns TRUE if it is ready.

BOOL CEvent::TourDo(const TourOp* pOp)
{
	POINT	pos, from;
	double	part;
	int		time = g_tour.opTime, length;
	BOOL	bFirst = !g_tour.bBegun;

	g_tour.bBegun = TRUE;
	switch ( pOp->op )
	{
		case OP_GO:
		case OP_SCREEN:
		case OP_BUTTON:
		case OP_TILE:
		case OP_SPOT:
			if ( bFirst )
			{
				g_tour.fromX = g_tour.x;
				g_tour.fromY = g_tour.y;
			}
			if ( !TourGetPlace(pOp, &pos) )
			{
				if ( time < MISSTIME )
				{
					g_tour.bBegun = FALSE;		// the way begins when it is there
					return FALSE;
				}
				return TRUE;
			}
			if ( bFirst )  g_tour.opTime = time = 0;
			from   = ViewToHud(POINT((int)g_tour.fromX, (int)g_tour.fromY))-ViewToHud(pos);
			length = min(MOVEBASE+(int)(1.3*sqrt((double)from.x*from.x+from.y*from.y)), MOVEMOST);
			part   = min((double)time/length, 1.0);
			part   = part*part*(3-2*part);
			TourMove(g_tour.fromX+(pos.x-g_tour.fromX)*part, g_tour.fromY+(pos.y-g_tour.fromY)*part);
			return time >= length;

		case OP_DOWN:
			if ( bFirst )
			{
				g_tour.keys |= pOp->value;
				g_tour.ringTime = 0;
				TourMouse((pOp->value == MK_LBUTTON) ? WM_LBUTTONDOWN : (pOp->value == MK_RBUTTON) ? WM_RBUTTONDOWN : WM_MBUTTONDOWN, GetPos(), GetMouseKeys());
			}
			return time >= PRESSTIME;

		case OP_UP:
			if ( bFirst )
			{
				g_tour.keys &= ~pOp->value;
				TourMouse((pOp->value == MK_LBUTTON) ? WM_LBUTTONUP : (pOp->value == MK_RBUTTON) ? WM_RBUTTONUP : WM_MBUTTONUP, GetPos(), GetMouseKeys());
			}
			return time >= RESTTIME;

		case OP_HOLD:
			if ( bFirst )
			{
				ShowKey(pOp->value, FALSE, -1);
				if ( pOp->value == VK_SHIFT )  g_tour.keys |= MK_SHIFT;
				else                            g_tour.bCtrl = TRUE;
			}
			return time >= KEYBEFORE;

		case OP_FREE:
			g_tour.keys &= ~MK_SHIFT;
			g_tour.bCtrl = FALSE;
			g_tour.nbKey = 0;
			return TRUE;

		case OP_KEY:
		case OP_CTRL:
		case OP_SHOWKEY:
			if ( bFirst )
			{
				ShowKey(pOp->value, pOp->op != OP_KEY, KEYBEFORE+KEYAFTER);
				g_tour.letter = 0;
			}
			if ( time >= KEYBEFORE && g_tour.letter == 0 && pOp->op != OP_SHOWKEY )
			{
				g_tour.letter = 1;
				g_tour.bCtrl  = (pOp->op == OP_CTRL);
				TourKey(pOp->value);
				g_tour.bCtrl  = FALSE;
			}
			return time >= KEYBEFORE+KEYAFTER;

		case OP_WHEEL:
			if ( bFirst )
			{
				g_tour.wheel     = pOp->value;
				g_tour.wheelTime = WHEELTIME+100;
				if ( g_tour.bCtrl )  g_tour.bZoom = TRUE;
				BuildWheel(pOp->value*WHEEL_DELTA, GetMouseKeys());
			}
			return time >= WHEELTIME;

		case OP_TYPE:
			if ( bFirst )  g_tour.letter = 0;
			while ( pOp->pText[g_tour.letter] != 0 && time >= g_tour.letter*TYPETIME )
			{
				length = pOp->pText[g_tour.letter++];
				if ( g_box.item.kind == BOX_TEXT )  BoxChar(length);
				else  BoxKey((length == '.') ? VK_DECIMAL : length, 0);
			}
			return pOp->pText[g_tour.letter] == 0 && time >= g_tour.letter*TYPETIME;

		case OP_WAIT:
			return time >= pOp->value;

		case OP_FRAME:
			g_tour.frame = pOp->value;
			return TRUE;
	}
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// Its beginning and its end

extern void		UpdateView();		// blupi.cpp

// The player has come to the editor.

void CEvent::TourAsk()
{
	g_tour.hint = 0;
	g_tour.bAsk = (GetSetting(SET_TOURSEEN) != TRUE);
}

BOOL CEvent::TourBegin()
{
	int		i;

	g_tour.bAsk = FALSE;
	if ( g_tour.bOn || m_phase != WM_PHASE_BUILD || JointIsHere() )  return FALSE;
	BuildDragStop();
	BuildPanel(PANEL_NONE);
	BoxClose();
	BuildSaveNow();
	if ( !m_pDecor->LevelTour(TOUR_KEEP) )  return FALSE;		// not enough memory
	g_kept.tool = g_build;
	g_kept.zoom = GetZoom();
	g_kept.menuIndex = m_menuIndex;
	for ( i=0 ; i<NBMENUDECOR ; i++ )  g_kept.menu[i] = GetMenu(WM_DECOR1+i);
	memcpy(g_kept.menuDecor, m_menuDecor, sizeof(g_kept.menuDecor));
	g_kept.key     = g_buildKey;
	g_kept.channel = g_buildChannel;
	g_kept.bBelt   = g_buildBelt;
	g_kept.slime   = g_buildSlime;
	g_kept.keyMore = g_buildKeyMore;
	g_kept.time    = g_buildTime;
	CustomTour(TOUR_KEEP);
	PaintTour(TOUR_KEEP);
	PencilTour(TOUR_KEEP);
	PieceTour(TOUR_KEEP);
	BuildTour(TOUR_KEEP);
	SetSetting(SET_TOURSEEN, TRUE);
	SettingsLend(TRUE);

	ZeroMemory(&g_tour, sizeof(g_tour));
	g_tour.bOn    = TRUE;
	g_tour.bScene = TRUE;
	g_tour.over   = g_tour.overPart = -1;
	g_tour.last   = GetTickCount();
	g_tour.view   = g_viewDim;
	g_tour.screen = GetScreen();
	g_tour.hud    = POINT(g_tour.screen.x/2, g_tour.screen.y/2);
	m_keyPress = 0;
	SetZoom(TOURZOOM);
	m_pDecor->LevelTour(TOUR_CLEAN);
	return TRUE;
}

// Also when the player leaves the editor.

void CEvent::TourEnd()
{
	int		i;

	g_tour.bAsk = FALSE;
	g_tour.hint = 0;
	if ( !g_tour.bOn )  return;
	BuildDragStop();
	BoxClose();
	BuildInit();
	g_tour.bOn = FALSE;
	SetZoom(g_kept.zoom);
	SettingsLend(FALSE);
	CustomTour(TOUR_BACK);
	PaintTour(TOUR_BACK);
	PencilTour(TOUR_BACK);
	PieceTour(TOUR_BACK);
	BuildTour(TOUR_BACK);
	for ( i=0 ; i<NBMENUDECOR ; i++ )  SetMenu(WM_DECOR1+i, g_kept.menu[i]);
	memcpy(m_menuDecor, g_kept.menuDecor, sizeof(g_kept.menuDecor));
	m_menuIndex = g_kept.menuIndex;
	m_pDecor->LevelTour(TOUR_BACK);
	g_build        = g_kept.tool;
	g_build.mouse  = m_oldMousePos;
	g_buildKey     = g_kept.key;
	g_buildChannel = g_kept.channel;
	g_buildBelt    = g_kept.bBelt;
	g_buildSlime   = g_kept.slime;
	g_buildKeyMore = g_kept.keyMore;
	g_buildTime    = g_kept.time;
	BuildSetLast();
	m_keyPress     = 0;
	m_bMousePress  = FALSE;
	m_posCheat     = 0;
	m_textToolTips[0] = m_textToolTips2[0] = 0;
	ShowNote(0);
	BuildButtons();
}

static void SetPart(int part)
{
	g_tour.part   = part;
	g_tour.bScene = TRUE;
}

// The button

void CEvent::TourPlay()
{
	if ( m_phase == WM_PHASE_BUILD && !JointIsHere() )  g_tour.bAsk = TRUE;
}

// Something has changed that this step needs: it begins again.

void TourAgain()
{
	if ( g_tour.bOn )  g_tour.bScene = TRUE;
}

// Before each picture

void CEvent::TourStep()
{
	DWORD	now = GetTickCount();
	POINT	screen, pos;
	RECT	window;
	int		time = min((int)(now-g_tour.last), 100);

	g_tour.last = now;
	if ( m_phase != WM_PHASE_BUILD )  return;
	if ( g_tour.bAsk && TourBegin() )
	{
		UpdateView();
		time = 0;
	}
	if ( !g_tour.bOn )
	{
		g_tour.hint = max(g_tour.hint-time, 0);
		return;
	}
	if ( g_tour.bEnd )
	{
		TourEnd();
		UpdateView();
		g_tour.hint = HINTTIME;
		ShowNote(TX_TOURAGAIN);
		return;
	}

	screen = GetScreen();
	GetClientRect(m_hWnd, &window);
	if ( window.right != g_tour.window.x || window.bottom != g_tour.window.y )  g_tour.bScene = TRUE;
	if ( g_viewDim.x != g_tour.view.x || g_viewDim.y != g_tour.view.y )
	{
		if ( !g_tour.bZoom )  g_tour.bScene = TRUE;
		g_tour.hud.x = g_tour.hud.x*screen.x/max(g_tour.screen.x, 1);		// the pointer stays at its place
		g_tour.hud.y = g_tour.hud.y*screen.y/max(g_tour.screen.y, 1);
		pos = HudToView(g_tour.hud);
		g_tour.x = g_tour.fromX = pos.x;
		g_tour.y = g_tour.fromY = pos.y;
	}
	if ( g_tour.bScene )
	{
		if ( GetZoom() != TOURZOOM )
		{
			SetZoom(TOURZOOM);
			UpdateView();
		}
		TourScene();
		time = 0;
	}
	g_tour.view   = g_viewDim;
	g_tour.screen = GetScreen();
	g_tour.window = POINT(window.right, window.bottom);

	if ( g_tour.bPause )  return;
	g_tour.time     += time;
	g_tour.opTime   += time;
	g_tour.ringTime += time;
	g_tour.wheelTime = max(g_tour.wheelTime-time, 0);
	if ( g_tour.keyTime > 0 )
	{
		g_tour.keyTime = max(g_tour.keyTime-time, 0);
		if ( g_tour.keyTime == 0 )  g_tour.nbKey = 0;
	}
	if ( g_tour.time < WAITBEGIN )
	{
		g_tour.opTime = 0;
		return;
	}
	if ( g_tour.pOp->op != OP_END )
	{
		if ( TourDo(g_tour.pOp) )
		{
			g_tour.pOp ++;
			g_tour.opTime = 0;
			g_tour.bBegun = FALSE;
		}
		return;
	}
	if ( g_tour.opTime < WAITEND || g_tour.time < g_tour.length )  return;
	if ( g_tour.part < NBPART-1 )  SetPart(g_tour.part+1);
	else                            g_tour.bEnd = TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// What the player does. Returns TRUE if it is only for the tutorial.

void CEvent::TourPress(int key)
{
	BuildClick();
	switch ( key )
	{
		case TOURKEY_BACK:
			SetPart((g_tour.time > WAITBEGIN+1500 || g_tour.part == 0) ? g_tour.part : g_tour.part-1);		// first to the beginning of this one
			break;
		case TOURKEY_PAUSE:
			g_tour.bPause = !g_tour.bPause;
			break;
		case TOURKEY_NEXT:
			if ( g_tour.part < NBPART-1 )  SetPart(g_tour.part+1);
			else                            g_tour.bEnd = TRUE;
			break;
		case TOURKEY_END:
			g_tour.bEnd = TRUE;
			break;
	}
}

BOOL CEvent::TourEvent(UINT message, WPARAM wParam, LPARAM lParam)
{
	POINT	pos = POINT((short)LOWORD(lParam), (short)HIWORD(lParam)), hud = ViewToHud(pos);
	int		i;

	if ( !g_tour.bOn )  return FALSE;
	switch ( message )
	{
		case WM_KEYDOWN:
			if ( (lParam & 0x40000000) && wParam != VK_LEFT && wParam != VK_RIGHT )  return TRUE;
			if ( wParam == VK_LEFT || wParam == VK_PRIOR )                           TourPress(TOURKEY_BACK);
			if ( wParam == VK_RIGHT || wParam == VK_NEXT || wParam == VK_RETURN )  TourPress(TOURKEY_NEXT);
			if ( wParam == VK_SPACE || wParam == VK_PAUSE )                          TourPress(TOURKEY_PAUSE);
			if ( wParam == VK_ESCAPE )                                               TourPress(TOURKEY_END);
			return TRUE;

		case WM_KEYUP:
			KeysUp(wParam);
			return TRUE;

		case WM_MOUSEMOVE:
			if ( m_mouseType == MOUSETYPEGRA && m_bShowMouse )
			{
				m_pPixmap->MouseShow(TRUE);
				m_bShowMouse = FALSE;
			}
			m_oldMousePos = pos;
			MouseSprite(pos);
			for ( i=0 ; i<NBTOURKEY && !BoxIsInside(GetKey(i), hud) ; i++ );
			g_tour.over     = (i < NBTOURKEY) ? i : -1;
			g_tour.overPart = GetPartAt(hud);
			return TRUE;

		case WM_LBUTTONDOWN:
			for ( i=0 ; i<NBTOURKEY ; i++ )
			{
				if ( BoxIsInside(GetKey(i), hud) )  TourPress(i);
			}
			i = GetPartAt(hud);
			if ( i != -1 )
			{
				BuildClick();
				SetPart(i);
			}
			return TRUE;

		case WM_LBUTTONUP:
		case WM_RBUTTONDOWN:
		case WM_RBUTTONUP:
		case WM_MBUTTONDOWN:
		case WM_MBUTTONUP:
		case WM_MOUSEWHEEL:
		case WM_CHAR:
			return TRUE;
	}
	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// What is drawn

#define COLORPOINTER	RGB(255, 220, 40)

static void DrawBox(CPixmap* pPixmap, RECT rect, COLORREF edge, COLORREF color)
{
	pPixmap->FillPart(rect, edge);
	InflateRect(&rect, -1, -1);
	pPixmap->FillPart(rect, color);
}

// A pointer that nobody takes for his own one: it is yellow.

static void DrawPointer(CPixmap* pPixmap, POINT pos)
{
	static const char*	table_pointer[] =
	{
		"#",
		"##",
		"#o#",
		"#oo#",
		"#ooo#",
		"#oooo#",
		"#ooooo#",
		"#oooooo#",
		"#ooooooo#",
		"#oooooooo#",
		"#ooooooooo#",
		"#oooooooooo#",
		"#oooooo#####",
		"#ooo#oo#",
		"#oo##ooo#",
		"#o#  #oo#",
		"##   #ooo#",
		"#     #oo#",
		"      #oo#",
		"       ##",
	};
	const char*	pLine;
	int		x, y, from;

	for ( y=0 ; y<(int)(sizeof(table_pointer)/sizeof(table_pointer[0])) ; y++ )
	{
		pLine = table_pointer[y];
		for ( x=0 ; pLine[x]!=0 ; x++ )
		{
			for ( from=x ; pLine[x+1] == pLine[from] ; x++ );
			if ( pLine[from] != ' ' )  pPixmap->FillPart(RECT(pos.x+from, pos.y+y, pos.x+x+1, pos.y+y+1), (pLine[from] == '#') ? RGB(0, 0, 0) : COLORPOINTER);
		}
	}
}

// A circle that is so thick

static void DrawRing(CPixmap* pPixmap, POINT pos, int radius, int thick, COLORREF color, int part)
{
	int		y, out, in;

	for ( y=-radius ; y<=radius ; y++ )
	{
		out = (int)sqrt((double)radius*radius-y*y);
		in  = (abs(y) >= radius-thick) ? 0 : (int)sqrt((double)(radius-thick)*(radius-thick)-y*y);
		if ( in == 0 )
		{
			pPixmap->FillPart(RECT(pos.x-out, pos.y+y, pos.x+out+1, pos.y+y+1), color, part);
			continue;
		}
		pPixmap->FillPart(RECT(pos.x-out, pos.y+y, pos.x-in, pos.y+y+1), color, part);
		pPixmap->FillPart(RECT(pos.x+in+1, pos.y+y, pos.x+out+1, pos.y+y+1), color, part);
	}
}

static void GetKeyName(int key, char* pText)
{
	switch ( key )
	{
		case VK_CONTROL:	strcpy(pText, "Ctrl");	break;
		case VK_SHIFT:		strcpy(pText, "Shift");	break;
		case VK_TAB:		strcpy(pText, "Tab");	break;
		case VK_RETURN:		strcpy(pText, "Enter");	break;
		case VK_DELETE:		strcpy(pText, "Del");	break;
		case VK_F1:			strcpy(pText, "F1");	break;
		case VK_LEFT:		strcpy(pText, "Left");	break;
		case VK_RIGHT:		strcpy(pText, "Right");	break;
		case VK_UP:			strcpy(pText, "Up");	break;
		case VK_DOWN:		strcpy(pText, "Down");	break;
		default:			sprintf(pText, "%c", key);
	}
}

// The mouse with the button that is pressed, or with its wheel

static int DrawMouse(CPixmap* pPixmap, POINT pos)
{
	int		x = pos.x, y = pos.y;
	BOOL	bWheel = (g_tour.wheelTime > 0);

	DrawBox(pPixmap, RECT(x, y, x+19, y+24), RGB(0, 0, 0), RGB(240, 240, 235));
	pPixmap->FillPart(RECT(x+1, y+1, x+9, y+10), (g_tour.keys & MK_LBUTTON) ? RGB(240, 70, 40) : RGB(240, 240, 235));
	pPixmap->FillPart(RECT(x+10, y+1, x+18, y+10), (g_tour.keys & MK_RBUTTON) ? RGB(240, 70, 40) : RGB(240, 240, 235));
	pPixmap->FillPart(RECT(x+1, y+10, x+18, y+11), RGB(0, 0, 0));
	pPixmap->FillPart(RECT(x+9, y+1, x+10, y+10), RGB(0, 0, 0));
	DrawBox(pPixmap, RECT(x+7, y+2, x+12, y+10), RGB(0, 0, 0), (bWheel || (g_tour.keys & MK_MBUTTON)) ? RGB(240, 70, 40) : RGB(150, 150, 145));
	return 19;
}

// To the left or to the right, up or down

static void DrawTriangle(CPixmap* pPixmap, POINT pos, int wayX, int wayY, int dim, COLORREF color)
{
	int		i;

	for ( i=0 ; i<dim ; i++ )
	{
		if ( wayX != 0 )  pPixmap->FillPart(RECT(pos.x+wayX*(dim/2-i), pos.y-i, pos.x+wayX*(dim/2-i)+1, pos.y+i+1), color);
		else              pPixmap->FillPart(RECT(pos.x-i, pos.y+wayY*(dim/2-i), pos.x+i+1, pos.y+wayY*(dim/2-i)+1), color);
	}
}

// Next to the pointer: the keys and the buttons of the mouse that are pressed

static void DrawKeys(CPixmap* pPixmap)
{
	char	text[3][20];
	POINT	pos, screen = GetScreen();
	RECT	rect;
	BOOL	bMouse = (g_tour.keys & (MK_LBUTTON|MK_RBUTTON|MK_MBUTTON)) || g_tour.wheelTime > 0;
	int		i, width = 0;

	for ( i=0 ; i<g_tour.nbKey ; i++ )
	{
		GetKeyName(g_tour.key[i], text[i]);
		width += max(GetTextWidth(text[i])+12, 22)+3;
	}
	if ( bMouse )  width += (g_tour.wheelTime > 0) ? 34 : 19;
	if ( width == 0 )  return;
	pos.x = (g_tour.hud.x+18+width > screen.x-4) ? g_tour.hud.x-8-width : g_tour.hud.x+18;
	pos.y = (g_tour.hud.y+14+24 > GetBox().top-2) ? g_tour.hud.y-26 : g_tour.hud.y+14;
	for ( i=0 ; i<g_tour.nbKey ; i++ )
	{
		width = max(GetTextWidth(text[i])+12, 22);
		rect  = RECT(pos.x, pos.y, pos.x+width, pos.y+24);
		DrawBox(pPixmap, rect, RGB(0, 0, 0), RGB(150, 140, 120));
		rect.bottom -= 3;
		DrawBox(pPixmap, rect, RGB(0, 0, 0), RGB(66, 60, 48));
		BoxDrawMiddle(pPixmap, pos.x+width/2, pos.y+4, text[i], FONTGOLD);
		pos.x += width+3;
	}
	if ( !bMouse )  return;
	pos.x += DrawMouse(pPixmap, pos);
	if ( g_tour.wheelTime == 0 )  return;
	DrawTriangle(pPixmap, POINT(pos.x+8, pos.y+12), 0, (g_tour.wheel > 0) ? -1 : 1, 8, RGB(0, 0, 0));
	DrawTriangle(pPixmap, POINT(pos.x+8, pos.y+12), 0, (g_tour.wheel > 0) ? -1 : 1, 6, COLORPOINTER);
}

void CEvent::TourDrawFrame(int message, int time)
{
	int		index = GetButtonIndex(message), i;
	POINT	pos, end;

	if ( index < 0 || m_buttons[index].GetHide() )  return;
	pos = ViewToHud(ToolsToView(GetButtonPos(index)));
	end = ViewToHud(ToolsToView(GetButtonPos(index)+POINT(DIMBUTTONX, DIMBUTTONY)));
	for ( i=0 ; i<3 ; i++ )
	{
		index = 2+i+(int)(2*sin(time/160.0)+2);
		m_pPixmap->DrawFrame(RECT(pos.x-index, pos.y-index, end.x+index, end.y+index), COLORPOINTER);
	}
}

void CEvent::TourDraw()
{
	char		text[400], line[100], name[60];
	const char*	pText = text;
	RECT		box, rect;
	POINT		mid;
	int			i, shown = (g_tour.overPart != -1) ? g_tour.overPart : g_tour.part, value;

	if ( m_phase != WM_PHASE_BUILD )  return;
	if ( !g_tour.bOn )
	{
		if ( g_tour.hint == 0 )  return;
		m_pPixmap->HudBegin();
		TourDrawFrame(WM_BUILDTOOLS, g_tour.hint);
		m_pPixmap->HudEnd();
		return;
	}

	m_pPixmap->HudBegin();
	if ( g_tour.frame != 0 )  TourDrawFrame(g_tour.frame, g_tour.time);

	box = GetBox();
	m_pPixmap->DrawPanel(box, COLOREDGE, 256);
	LoadString(table_part[shown].text, name, sizeof(name));
	sprintf(line, "%d/%d", shown+1, NBPART);
	DrawText(m_pPixmap, POINT(box.left+BOXSIDE, box.top+6), line, (shown == g_tour.part) ? FONTWHITE : FONTGOLD);
	DrawText(m_pPixmap, POINT(box.left+BOXSIDE+46, box.top+6), name, (shown == g_tour.part) ? FONTGOLD : FONTWHITE);
	LoadString(table_part[g_tour.part].text+1, text, sizeof(text));
	for ( i=0 ; i<NBLINE && *pText!=0 ; i++ )
	{
		pText = GetTextLine(pText, line, BOXDX-2*BOXSIDE, FONTWHITE);
		DrawText(m_pPixmap, POINT(box.left+BOXSIDE, box.top+27+i*LINEDY), line, FONTWHITE);
	}

	for ( i=0 ; i<NBTOURKEY ; i++ )
	{
		rect = GetKey(i);
		DrawBox(m_pPixmap, rect, (i == g_tour.over || (i == TOURKEY_PAUSE && g_tour.bPause)) ? COLOREDGE : RGB(120, 110, 90), (i == g_tour.over) ? RGB(96, 86, 66) : RGB(56, 51, 42));
		mid = POINT((rect.left+rect.right)/2, (rect.top+rect.bottom)/2);
		if ( i == TOURKEY_BACK )  DrawTriangle(m_pPixmap, mid, -1, 0, 6, RGB(255, 255, 255));
		if ( i == TOURKEY_NEXT )  DrawTriangle(m_pPixmap, mid, 1, 0, 6, RGB(255, 255, 255));
		if ( i == TOURKEY_PAUSE && !g_tour.bPause )
		{
			m_pPixmap->FillPart(RECT(mid.x-4, mid.y-5, mid.x-1, mid.y+5), RGB(255, 255, 255));
			m_pPixmap->FillPart(RECT(mid.x+1, mid.y-5, mid.x+4, mid.y+5), RGB(255, 255, 255));
		}
		if ( i == TOURKEY_PAUSE && g_tour.bPause )  DrawTriangle(m_pPixmap, POINT(mid.x+1, mid.y), 1, 0, 6, COLORPOINTER);
		if ( i == TOURKEY_END )
		{
			LoadString(TX_TOUREND, line, sizeof(line));
			BoxDrawMiddle(m_pPixmap, mid.x, rect.top+2, line, FONTWHITE);
		}
	}
	for ( i=0 ; i<NBPART ; i++ )
	{
		rect = GetPart(i);
		m_pPixmap->FillPart(rect, (i == g_tour.overPart) ? RGB(255, 255, 255) : (i < g_tour.part) ? RGB(190, 158, 50) : RGB(84, 77, 62));
		if ( i != g_tour.part || i == g_tour.overPart )  continue;
		value = min(g_tour.time, g_tour.length)*(rect.right-rect.left)/max(g_tour.length, 1);
		rect.right = rect.left+max(value, 2);
		m_pPixmap->FillPart(rect, COLORPOINTER);
	}

	if ( g_tour.ringTime < RINGTIME )
	{
		value = g_tour.ringTime;
		DrawRing(m_pPixmap, g_tour.hud, 7+value*15/RINGTIME, 3, COLORPOINTER, 230-value*200/RINGTIME);
	}
	DrawPointer(m_pPixmap, g_tour.hud);
	DrawKeys(m_pPixmap);
	m_pPixmap->HudEnd();
}
