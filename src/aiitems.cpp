// AiItems.cpp
//

#include <windows.h>
#include <string.h>
#include "aibuild.h"
#include "build.h"
#include "custom.h"
#include "def.h"

// Not in the original: the items of the editor as an AI knows them, and what it should know about the game (aihelp.h). These
// texts are only for the AI: the player never sees them. So they are only in English.
//
// The names of the items stay: levels are not saved with them, but the player may have texts for his AI with them.

#define B	AIKIND_BLOCK
#define P	AIKIND_BACK
#define O	AIKIND_OBJECT
#define M	AIKIND_MOVE

static const AiItem	table_item[] =
{
	// name, menu, item, kind, what it is, how it can look
	{ NULL, 0, 0, 0, "BLOCKS FOR GROUND AND WALLS (solid if nothing else is said)", NULL },
	{ "rock",				3, 0,	B, "white-grey boulders. Natural ground, mountains", NULL },
	{ "rock_wedge",			3, 1,	B, "half a rock block for the UNDERSIDE of a ledge: flat on top, slanted below. Never a ramp to walk up", "1 beside a wall at its left, 2 beside a wall at its right" },
	{ "earth",				3, 3,	B, "brown earth of caves. Its rough edges appear by themselves in the empty cells around it", NULL },
	{ "grass",				3, 8,	B, "green turf for the top of ground, with rock or earth below it. It is solid. Its lower edge is rough: a narrow strip of the background can be seen there", NULL },
	{ "cheese",				3, 5,	B, "yellow cheese with holes. Its edges appear by themselves around it", NULL },
	{ "slime",				3, 7,	B, "green slime, solid like the others", NULL },
	{ "ice",				11, CUSTOM_ICE,	B, "ice. Blupi slides on it. A full block is 1, 2 or 3; 4 is a thin layer at the top of its cell", "1-3 full blocks, 4 thin layer" },
	{ "wood",				4, 6,	B, "dark brown boards. The thin ones are only solid at the top of their cell: good as planks and bridges", "1-4 wall, 5-6 thinner, 7 thin plank" },
	{ "bricks",				4, 4,	B, "orange-brown brick wall", NULL },
	{ "facade",				4, 2,	B, "wall of a house, sand-colored", "1-4 windows with green shutters, 5-6 grey windows, 7 red door" },
	{ "roof",				4, 3,	B, "blue-grey slates of a roof", "1-3 dormer windows, 4-5 plain" },
	{ "palace",				4, 0,	B, "white marble. Its borders appear by themselves", "1 plain, 2-5 with ornaments and windows" },
	{ "tech_block",			2, 0,	B, "blue machine blocks", "14 kinds, mix them with \"look\":\"random\"" },
	{ "tech_special",		2, 1,	B, "blue machine parts. Some fill only the upper part of their cell", "10 kinds" },
	{ "tech_wedge",			2, 2,	B, "half blue blocks for the UNDERSIDE of a ledge: flat on top", "1-2 beside a wall at its right, 3-4 beside a wall at its left" },
	{ "steel_block",		2, 4,	B, "grey steel machine blocks", "7 kinds, mix them" },
	{ "steel_special",		2, 5,	B, "grey steel parts. A lower corner is missing", "4 kinds" },
	{ "pipes",				2, 7,	B, "blue pipes. How they join is chosen by themselves", NULL },
	{ "toy_block",			4, 7,	B, "colorful children's blocks with balls, stripes and stars", "12 kinds: 1-6 balls, 7-9 stripes..." },
	{ "toy_special",		4, 8,	B, "more toys", "1 stripes, 2-5 balls on stands, 6-7 columns, 8 towers" },
	{ "furniture",			4, 5,	B, "wooden shelves with books and things. Solid: one stands on them", "1-4 shelves, 5 closed cupboard" },
	{ "dream_block",		4, 10,	B, "blocks of the first game's dream levels", "several kinds, mix them" },
	{ "invisible_block",	4, 9,	B, "solid, but the player doesn't see it. Be fair with it", NULL },

	{ NULL, 0, 0, 0, "SECRETS: they look like solid blocks, but one walks through them", NULL },
	{ "rock_secret",		3, 2,	B, "false rock", NULL },
	{ "earth_secret",		3, 4,	B, "false earth", NULL },
	{ "cheese_secret",		3, 6,	B, "false cheese", NULL },
	{ "tech_secret",		2, 3,	B, "false blue machine", "2 kinds" },
	{ "steel_secret",		2, 6,	B, "false steel machine", "2 kinds" },

	{ NULL, 0, 0, 0, "WATER (Blupi can swim in it. His air lasts 25 seconds)", NULL },
	{ "water",				3, 9,	B, "usual water. The waves appear by themselves in the uppermost row", NULL },
	{ "green_water",		11, CUSTOM_WATER+WATER_HALF,	B, "the air only lasts half as long", NULL },
	{ "red_water",			11, CUSTOM_WATER+WATER_QUARTER,	B, "the air only lasts a quarter as long", NULL },
	{ "violet_water",		11, CUSTOM_WATER+WATER_DOUBLE,	B, "the air lasts twice as long", NULL },
	{ "yellow_water",		11, CUSTOM_WATER+WATER_AIR,		B, "Blupi can breathe in it", NULL },
	{ "air_bubbles",		11, CUSTOM_AIR,	O, "gives new air. For the ground of deep water", NULL },

	{ NULL, 0, 0, 0, "DECORATIONS IN THE BACKGROUND. The large ones are 2 x 2 cells: x, y is the upper left one, and they must stand on solid ground in row y+2", NULL },
	{ "tree",				1, 0,	P, "leafy trees, 2 x 2", "1 single, 2-3 groups" },
	{ "palm_tree",			1, 1,	P, "palms, 2 x 2", "1-2 single, 3-4 groups" },
	{ "fern",				1, 2,	P, "low plant, 2 x 2, only at the bottom", "1-3" },
	{ "house",				1, 4,	P, "2 x 2", "1 pink toy house, 2 grey hut" },
	{ "machine",			1, 5,	P, "grey machines, 2 x 2", "1 tower with two balls, 2 dome with two arms, 3 ball on a stand, 4 walking robot" },
	{ "big_toy",			1, 6,	P, "toys and sweets, 2 x 2", "1-3 lollipops, 4-6 cones with balls, 7-8 half balls, 9-11 balls on stands, 12 hill with a striped pole" },
	{ "slime_curtain",		1, 7,	P, "slime that hangs down from a ceiling, 2 x 2: row y-1 must be solid", "1-3 long, 4 a short one at the bottom" },
	{ "palace_pillar",		1, 8,	P, "white palace decoration, 2 x 2", "1-3" },
	{ "seaweed",			1, 3,	P, "a small plant of one cell, for the ground of water", NULL },

	{ NULL, 0, 0, 0, "SUPPORTS AND SMALL DECORATIONS of one cell. One walks in front of them", NULL },
	{ "column",				1, 9,	B, "put several above each other, from the ground up to what they carry (or from the ceiling down)", "1 stone column, 2 wooden fork, 3 wooden trestle, 4 stone arch, 5 two bars, 6 steel frame, 7 green striped pole, 8 orange striped pole, 9 bamboo, 10 rope, 11 chain" },
	{ "palace_part",		4, 1,	B, "white marble", "1 table, 2 column, 3 arch" },
	{ "spider_web",			1, 10,	B, "for the corners of ceilings", "1 whole web, 2 upper right corner, 3 upper left corner" },
	{ "start_sign",			10, 6,	B, "a small board on a post. It only decorates", "1-8 pictures of themes, 9 key, 10-14 more, 15-22 the numbers 1-8, 23 an arrow back" },
	{ "gate_post",			10, 5,	B, "a post beside a door. It stops Blupi like a wall", "1 blue, 2 golden" },
	{ "sign",				11, CUSTOM_SIGN,	O, "a board that shows \"text\" (up to 84 letters) when Blupi is near. Good for hints", NULL },
	{ "talking_blupi",		11, CUSTOM_NPC,	O, "a Blupi who talks to the one who comes to him, on the ground. \"color\" is his own one. He only talks: nothing in the level changes. "
		"\"talk\": {\"name\": \"Sage\" (up to 20 letters), \"size\": 30 to 400 (percent), \"come\": an emote when somebody comes, \"go\": when he goes away, \"texts\": [...]}. "
		"A text is a string (up to 200 letters), or {\"text\": ..., \"emote\": ..., \"next\": 3, \"answers\": [{\"text\": \"Yes!\" (up to 48 letters), \"next\": 2}, ...]}. "
		"The texts have the numbers 1, 2, 3...: \"next\" is the one that comes then, or 0 for the end. Without \"next\" it is the following one, and after an answer it is the end. At most 60 texts and 4 answers for each one. "
		"The emotes: %EMOTES%", NULL },

	{ NULL, 0, 0, 0, "DANGERS", NULL },
	{ "bomb",				5, 0,	O, "lies on the ground. It explodes when Blupi touches it", NULL },
	{ "hanging_bomb",		5, 1,	O, "the same, below a ceiling", NULL },
	{ "wall_bomb",			11, CUSTOM_WALLBOMB,	O, "the same at the side of a wall. It finds the wall by itself", NULL },
	{ "slime_bomb",			11, CUSTOM_SLIMEBOMB,	O, "covers Blupi with slime, and he loses a life, also in a vehicle. It is gone then, without an explosion. On the ground, below a ceiling or at a wall", NULL },
	{ "electric_bomb",		11, CUSTOM_ELECBOMB,	O, "gives Blupi a deadly electric shock and is gone. It only explodes if he is in a vehicle. On the ground, below a ceiling or at a wall", NULL },
	{ "homing_bomb",		5, 2,	O, "wakes up when Blupi is near, and follows him slowly. It explodes at walls", NULL },
	{ "moving_bomb",		6, 10,	M, "goes to and fro", NULL },
	{ "moving_slime_bomb",	11, CUSTOM_SLIMEMOVE,	M, "a slime_bomb that goes to and fro", NULL },
	{ "moving_electric_bomb",	11, CUSTOM_ELECMOVE,	M, "an electric_bomb that goes to and fro", NULL },
	{ "lava",				5, 3,	B, "deadly. It only fills the lower part of its cell, so a lake of lava is a SINGLE row, directly on solid ground, in a hollow with solid sides", NULL },
	{ "lava_first",			5, 12,	B, "lava as it looks in the first game", NULL },
	{ "saw",				5, 8,	B, "a circular saw in the ground: deadly until its switch is off", "1 the saw, 2 the switch for the saws in the same row" },
	{ "moving_saw",			11, CUSTOM_SAW,	M, "a saw that goes to and fro. A switch in its row stops it", NULL },
	{ "electric_field",		11, CUSTOM_FIELD,	B, "deadly like lava. Put several side by side to close a passage, or as a floor: they join. The switch for the saws (saw, look 2) or a timed_switch in the row of one of them turns them all off, and on again", "1 on, 2 off at the beginning" },
	{ "crusher",			5, 11,	B, "hammers down again and again. x, y is the cell in which Blupi walks: the ceiling is directly above it, the ground directly below. It makes Blupi flat for some seconds: then he can hardly jump", NULL },
	{ "lightning",			5, 10,	B, "a machine below a ceiling. Its lightning goes down through up to 4 empty cells, or as many as \"length\" says, off and on", NULL },
	{ "slime_trap",			5, 6,	B, "looks like slime ground, but it holds Blupi and kills him. Not in a hovercraft, jeep or tank", NULL },
	{ "slime_drops",		5, 7,	B, "deadly drops fall from here. Below a ceiling", NULL },
	{ "fan",				5, 4,	B, "a fan. \"wind\": 1-12 puts so many cells of wind in front of it. Wind pushes Blupi; from below it only slows his fall. The first one who touches the fan breaks it", "1 blows left, 2 right, 3 up, 4 down" },
	{ "wind",				5, 5,	B, "a cell of wind without a fan", "1 left, 2 right, 3 up, 4 down" },
	{ "inverter",			5, 9,	O, "exchanges left and right for some seconds", NULL },

	{ NULL, 0, 0, 0, "ENEMIES. They go to and fro between x, y and end_x, end_y. All cells of their way must be free", NULL },
	{ "bulldozer",			6, 5,	M, "drives on the ground. Deadly", NULL },
	{ "fish",				6, 6,	M, "only for water. Deadly", NULL },
	{ "biting_fish",		11, CUSTOM_FISH,	M, "only for water. It has red eyes and bites Blupi in half. A fish is gone after it has caught him, this one stays", NULL },
	{ "bird",				6, 7,	M, "flies. Deadly", NULL },
	{ "wasp",				6, 8,	M, "flies fast. Its sting blows Blupi up like a balloon: he floats up for some seconds", NULL },
	{ "slime_creature",		6, 9,	M, "crawls on the ground. It catches and kills Blupi while it rests at the ends of its way", NULL },
	{ "enemy_helicopter",	6, 11,	M, "flies and shoots slime. Only if it waits long enough at its ends, or if \"shoot_every\" says how many seconds are between two shots. \"color\" is its own one, \"slime_color\" that of its slime", "1-3 another color" },
	{ "enemy_tank",			6, 12,	M, "drives on the ground and shoots slime. \"shoot_every\": seconds between two shots. \"color\" is its own one, \"slime_color\" that of its slime", "1-3 another color" },
	{ "glue_cannon",		11, CUSTOM_CANNON,	O, "stays at its place, in the air or on a block, and shoots slime like the tanks. \"angle\": where to, in degrees (0 up, 90 right, 180 down, 270 left), in steps of 15. It shoots every \"shoot_every\" seconds (usually 2), for the first time after \"first_shot\" seconds. \"turn\": it turns by so many degrees (-165 to 180, negative: to the left) every \"turn_every\" seconds. \"aim\": true instead: it always aims at the closest Blupi, if he is not more than \"aim_cells\" cells away (1 to 39, usually 15.5), also through blocks. Its shots end at blocks: so leave places where he is safe from it", NULL },
	{ "bird_nest",			11, CUSTOM_NESTBIRD,	M, "sends out a bird every \"seconds\". x, y to end_x, end_y is the way of the birds", NULL },
	{ "wasp_nest",			11, CUSTOM_NESTWASP,	M, "the same with wasps. It hangs below a ceiling", NULL },

	{ NULL, 0, 0, 0, "LIFTS. They carry Blupi between x, y and end_x, end_y. \"made_of\" is the name of a block, how the lift looks", NULL },
	{ "lift",				6, 1,	M, "2 cells in a second", "of its made_of" },
	{ "slow_lift",			6, 0,	M, "1 cell in a second", "of its made_of" },
	{ "fast_lift",			6, 2,	M, "3 cells in a second", "of its made_of" },
	{ "falling_lift",		6, 3,	M, "fast to its end, slowly back", "of its made_of" },
	{ "belt_lift",			6, 4,	M, "a conveyor belt that also moves: it carries Blupi sideways. With the same place for its end, it is a belt that stays", "1 to the right, 2 to the left" },

	{ NULL, 0, 0, 0, "TO COLLECT", NULL },
	{ "chest",				7, 0,	O, "a treasure. All chests are needed before the goal lets Blupi leave", NULL },
	{ "connected_chest",	11, CUSTOM_CHEST,	O, "all chests with the same number count as ONE chest: when he takes one of them, he has them all. For a level with several ways: one of these chests on each way, so that one way is enough", "1-99: the number" },
	{ "egg",				7, 1,	O, "one more life", NULL },
	{ "lollipop",			7, 2,	O, "makes Blupi fast and strong for a while", NULL },
	{ "shield",				7, 3,	O, "nothing can hurt him for a while", NULL },
	{ "shield_first",		7, ITEM_SHIELDFIRST,	O, "the same, as it looks in the first game", NULL },
	{ "potion",				7, 4,	O, "invisible for a while: homing bombs don't follow him", NULL },
	{ "glue",				7, 5,	O, "slime balls for the glue tank, to shoot with", NULL },
	{ "recharger",			7, 6,	O, "electricity: for some seconds Blupi destroys the enemies near him. It can be used again and again. On the ground", NULL },
	{ "dynamite",			7, 8,	O, "one can put it down: it blows up blocks and enemies around it", NULL },

	{ NULL, 0, 0, 0, "DOORS, KEYS AND MACHINES", NULL },
	{ "key",				8, 0,	O, "opens one door of the same color. The door must fill the passage from its floor to its ceiling (one cell high)", "1 red, 2 green, 3 blue" },
	{ "door",				8, 1,	B, "a locked door for a key", "1 red, 2 green, 3 blue" },
	{ "key_new",			11, CUSTOM_KEY,	O, "three more keys", "1 purple, 2 pink, 3 white" },
	{ "door_new",			11, CUSTOM_KEYDOOR,	B, "the doors for them", "1 purple, 2 pink, 3 white" },
	{ "chest_door",			8, 2,	B, "opens as soon as so many chests have been found", "1-20000: the number of chests" },
	{ "one_way_door",		11, CUSTOM_ONEWAY,	B, "lets one through in one direction only", "1 right, 2 left, 3 up, 4 down" },
	{ "teleporter",			8, 3,	B, "hangs ONE CELL ABOVE the cell where Blupi stands. Two with the same look belong together. For more pairs, give both the same color: then the color counts, and not the look. With \"chests\", it only works when so many have been found: a pair has the same number", "1-4: four pairs" },
	{ "teleporter_in",		11, CUSTOM_ENTER,	B, "only goes to the teleporter_out with the same look. Also one cell above where he stands. For more pairs, give both the same color: then it counts, and not the look", "1 red, 2 green, 3 blue, 4 yellow" },
	{ "teleporter_out",		11, CUSTOM_EXIT,	B, "where he comes out", "1 red, 2 green, 3 blue, 4 yellow" },
	{ "timed_switch",		11, CUSTOM_TIMED,	O, "stops the saws and electric fields in its row for \"seconds\"", NULL },
	{ "bar",				8, 4,	B, "a bar below a ceiling: Blupi hangs on it and goes along. Put several beside each other to cross a danger. He reaches it with a jump from 2 cells below", NULL },
	{ "spring",				8, 5,	B, "throws him up to about 5 cells high. On solid ground", NULL },
	{ "vanishing_block",	8, 6,	B, "a thin platform that is gone for a moment now and then", NULL },
	{ "fragile_bridge",		8, 7,	B, "breaks some moments after he has stepped on it", NULL },
	{ "gravity_machine",	11, CUSTOM_GRAVITY,	B, "a solid block. In the field in front of it, Blupi falls to where it points: look 1 is for the ground, and there he falls UP and walks on the ceiling with his head down. He jumps down from there and falls up again. With look 2 or 4, he walks on a wall, and look 3 makes him heavier. The field ends at the next block, at lava, or after \"length\" cells (60: no limit). It has no width of its own: put several side by side. Leave 2 cells or more between it and what he walks on. Without a ceiling, he is thrown out at the end and falls back. Dangers hurt him there too. It also pulls him in every vehicle and under water. Crates and enemies don't feel it", "1 up, 2 right, 3 down, 4 left" },
	{ "spring_turned",		11, CUSTOM_SPRING,	B, "a spring for a wall or a ceiling. At a wall, it throws Blupi 3 to 5 cells away when he runs or jumps against it; below a ceiling, it throws him down. In the field of a gravity_machine, this works in the same way. The usual \"spring\" also throws him down if he jumps against it from below", "1 like spring, 2 to the right: with a wall at its left, 3 down: below a ceiling, 4 to the left: with a wall at its right" },
	{ "lightning_turned",	11, CUSTOM_LIGHTNING,	B, "like lightning, but in any direction. Something solid must be behind it. That to the left or right only comes when Blupi is near its row", "1 down, 2 to the left, 3 up, 4 to the right" },
	{ "crate",				8, 8,	O, "a box of one cell that one can push and pull, and climb on. It must stand on something", "1-2 light wood, 3 dark wood" },
	{ "secret_crate",		8, 9,	O, "can be pushed, but it looks like a block", "1-2 tech_block, 3-4 steel, 5 cupboard, 6-7 toys, 8 cheese, 9 slime, 10 palace" },

	{ NULL, 0, 0, 0, "VEHICLES", NULL },
	{ "helicopter",			9, 1,	O, "he can fly with it. It explodes at a ceiling", NULL },
	{ "submarine",			11, CUSTOM_SUBMARINE,	O, "only for water: put it into a cell of water. Blupi drives through the water with it, and his air doesn't run out. With the action key it shoots slime, if he has some (glue supply). Walls don't harm it, but every enemy, bomb and other danger blows it up. He gets out with Down on the ground, or with a jump at the surface", NULL },
	{ "hovercraft",			9, 0,	O, "a vehicle that hovers just above the ground: traps, saws and drops don't hurt in it", NULL },
	{ "skateboard",			9, 2,	O, "fast, and jumps far", NULL },
	{ "jeep",				9, 3,	O, "drives fast. Traps, saws and drops don't hurt in it", NULL },
	{ "glue_tank",			9, 4,	O, "drives and shoots slime balls at enemies", NULL },

	{ NULL, 0, 0, 0, "START AND GOAL", NULL },
	{ "start",				10, 1,	AIKIND_START, "where Blupi begins. There is always exactly one: putting it moves it. \"direction\": left or right. \"player\": 2-8 gives another player of a co-op game a start place of his own", NULL },
	{ "goal",				10, 0,	O, "the red turning end of the level. There can be several: the first one that he touches is the end", NULL },
	{ "golden_key",			10, 7,	O, "an end like in the original special levels, instead of the goal", NULL },

	{ NULL, 0, 0, 0, "LEVEL HUBS: a level with doors to other levels of the player (get_level has their numbers), like the hubs of the games. A hub needs no goal. A door can also lead to another hub. The doors open in the order of their numbers: the next one as soon as the level of the one before is done", NULL },
	{ "hub_door",			11, CUSTOM_HUBLEVEL,	O, "a door with its number on a sign, on the ground, for a level. Blupi goes in when he stands still in front of it. Leave 2 cells or more between two doors. \"door\": {\"number\": 1 to 9999 (without it: the next free one), \"level\": the number of the level, \"open\": true if it is open from the beginning}", NULL },
	{ "world_door",			11, CUSTOM_HUBWORLD,	O, "the same with a picture instead of the number: for another hub, or a special level. Also in \"door\": \"picture\": the name of any item, \"look\": how this item looks. \"color\" is that of the picture", NULL },
	{ "hub_way_back",		11, CUSTOM_HUBBACK,	O, "a sign that leads back to the hub where he came from. For the hubs behind a door", NULL },
	{ "hub_gate",			11, CUSTOM_HUBGATE,	B, "a column that one can't pass, up to 2 cells beside a door in the same row. It goes up when this door is open", "1 blue, 2 golden" },

	{ NULL, 0, 0, 0, "ONLY FOR SEVERAL PLAYERS", NULL },
	{ "team_switch",		11, CUSTOM_TEAMSWITCH,	B, "all team doors of its color open for good as soon as somebody stands at each switch of this color at the same time (or all players, if there are fewer of them). With one switch, one player is enough", "1 red, 2 green, 3 blue, 4 yellow" },
	{ "team_door",			11, CUSTOM_TEAMDOOR,	B, "one cell", "1 red, 2 green, 3 blue, 4 yellow" },
	{ "heavy_crate",		11, CUSTOM_HEAVY,	O, "a crate that needs two players", NULL },
	{ "personal_bomb",		7, 7,	O, "a bomb of one team, for battles", "1-4" },
};

#undef B
#undef P
#undef O
#undef M

#define NBITEM	(sizeof(table_item) / sizeof(table_item[0]))

// The number of an entry, or NULL after the last one. An entry without a name is a title.

const AiItem* AiItemGet(int i)
{
	return (i >= 0 && i < NBITEM) ? &table_item[i] : NULL;
}

const AiItem* AiItemFind(const char* pName)
{
	int		i;

	for (i = 0; i < NBITEM; i++)
	{
		if (table_item[i].pName != NULL && _stricmp(table_item[i].pName, pName) == 0) return &table_item[i];
	}
	return NULL;
}

const AiItem* AiItemOf(int menu, int index)
{
	int		i;

	for (i = 0; i < NBITEM; i++)
	{
		if (table_item[i].pName != NULL && table_item[i].menu == menu && table_item[i].index == index) return &table_item[i];
	}
	return NULL;
}

/////////////////////////////////////////////////////////////////////////////
// Backgrounds and music

static const char* const	table_region[] =
{
	"blue machines", "orange-red molten stripes", "dark stones with spots of light", "dark red wood", "dark green wood with a bright star of light",
	"blue circuits", "cracked grey rock", "night sky with stars", "green grass", "yellow cheese", "blue-grey slates", "under water, teal",
	"blurred colored spots on black", "red machines", "teal machines", "grey fog", "stormy clouds at sunset", "white clouds in a grey-violet sky",
	"cave with blue light", "cave of brown rock", "burst of red rays", "cave with the light of a fire", "dark golden stripes", "mosaic of colored hexagons",
	"brick wall with two spotlights", "colorful children's pattern", "icy light blue", "dark glowing embers", "grey slates with warm light",
	"factory machines, orange and grey", "leaves of a jungle", "green slime",
	"blue machines", "orange-red", "dark pebbles", "dark red wood", "electronic parts", "blue circuits", "colored tiles (dream levels)", "starry night", "grass",
	"fir trees", "light blue sky", "under water", "colored spots", "red machines", "teal machines", "grey fog", "clouds at sunset", "clouds", "bark of a tree",
	"brown-red rock", "red rock", "sandy stone", "dark golden stripes", "rough bark",
};

const char* AiGetRegion(int region)
{
	return (region >= 0 && region < sizeof(table_region) / sizeof(table_region[0])) ? table_region[region] : NULL;
}

static const char* const	table_music[] =
{
	"no music", "lively, bass and guitar", "with strings", "slow and funky", "busy, synthesizer and strings", "guitars", "choir and synthesizer",
	"calm, with few notes", "harpsichord and strings", "synthesizer, strings and flute", "calm, brass and synthesizer",
};

const char* AiGetMusic(int music)
{
	return (music >= 0 && music < sizeof(table_music) / sizeof(table_music[0])) ? table_music[music] : NULL;
}

/////////////////////////////////////////////////////////////////////////////
// What the AI should know

const char* AiGetGuide()
{
	return
	"HOW TO BUILD A GOOD LEVEL FOR SPEEDY BLUPI\n"
	"\n"
	"THE GAME. Speedy Blupi is a side-view platform game. Blupi runs, jumps, swims and drives. He collects all chests, and then goes to the goal. "
	"You build in the level that the player has open in the editor, and he watches it live. Every edit_level call is one step that he can undo.\n"
	"\n"
	"COORDINATES. The level is a grid of cells. x goes to the right, y goes DOWN, both begin with 0 at the upper left. Blupi is one cell large. "
	"To stand somewhere, he needs an empty cell with something solid in the cell below. So an object on the ground at row 40 is in row 39.\n"
	"\n"
	"WHAT BLUPI CAN DO (measured):\n"
	"- Jump up onto something 1 or 2 cells higher: easy. 3 cells higher: with the high jump. 4: only just, when he stands right in front of it. 5: impossible. So walls that he must climb are at most 3 high.\n"
	"- Jump across a gap of 1 empty cell: easy. 2 empty cells: with the high jump, and the other side can be up to 2 cells higher. 3: only just, and only to the same height or down: use it rarely. 4 or 5: only when he lands at least 8 or 12 cells lower. For more, put platforms, lifts, bars or a vehicle.\n"
	"- Go through a passage that is 1 cell high, but he can't jump in it. Give 3 or 4 empty rows where he should jump.\n"
	"- Fall from any height without harm. But a deep drop is a one-way road: always give a way back up if something is needed above.\n"
	"- Swim up, down and sideways in water, and jump out of it at a bank whose top is in the same row as the surface. A bank that is only one row higher is already too high for that.\n"
	"\n"
	"RULES THAT MAKE IT LOOK RIGHT AND PLAY WELL:\n"
	"1. Nothing floats. Trees and other decorations stand on the ground. Ledges grow out of a wall, or have columns down to the ground or ropes up to the ceiling. Only lifts, clouds in a dream level and the like may hang in the air.\n"
	"2. Ground is thick: fill it down to the bottom of the level, or make real caves in it. The bottom row and the sides of the level are closed, otherwise Blupi falls out.\n"
	"3. The ground goes up and down, every few cells by one or two. No endless flat floor, no endless staircase. Vary heights, caves, shafts, water, lookouts.\n"
	"4. No bare rooms. Each screen (about 15 x 10 cells) has something to look at and something to do: a jump, an enemy, a chest, a secret.\n"
	"5. One theme: a background, music, 2-4 kinds of blocks, decorations and dangers that belong together. Change it slowly from area to area.\n"
	"6. Fair dangers: the player sees them before they can hurt him. No enemy at the start, none exactly where he lands. Leave 2-3 calm cells between two dangers. Easy first, then harder, a calm place before the goal.\n"
	"7. Chests lead through the level: 5-15 of them, some easy to see, some at the end of a side way. All must be reachable, and he must be able to come back from each one.\n"
	"8. Each key is reachable before its door. A door fills a passage that is one cell high, otherwise he jumps over it.\n"
	"9. Lifts need a free way, also one row above it for Blupi. Let them wait about a second at both ends, close to where he stands (at most 1 cell away).\n"
	"10. Hollows with lava or water have solid sides and ground. The surface of a lake is in the same row as the top of its bank. If it is lower, he can't get out there: then put a step into the water, whose top is in the row of the surface. Water fills all rows down to the ground, lava is one row only. If one can fall into water, there is a way out.\n"
	"11. Extra lives (eggs) in side ways and secrets: about one for 40 cells of a hard way.\n"
	"\n"
	"HOW TO WORK:\n"
	"1. get_level, then list_items once. Look at items you don't know with show_items.\n"
	"2. Plan on paper first: theme, size, a route with 5-8 areas, each one with an idea of its own, and where the chests, the start and the goal are.\n"
	"3. set_level: name, background, music and size. Ask the player before you erase a level that isn't empty.\n"
	"4. Build with edit_level, area by area. First the ground (large rectangles, then \"map\" rows for the details), then what one can stand on, dangers, objects, and decorations at last. \"map\" is the best way to draw: you see what you do.\n"
	"5. After each area, use look_at_level and look at the picture carefully: is something floating, bare, blocked, or inside of a block? Repair it.\n"
	"6. At the end, use check_level, and repair what it finds. Then tell the player what the level is about. He tries it out with the play button.\n";
}
