// AiTools.cpp
//

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "aibuild.h"
#include "emote.h"
#include "npc.h"
#include "misc.h"
#include "custom.h"
#include "deccustom.h"
#include "def.h"
#include "event.h"
#include "game.h"
#include "hub.h"
#include "joint.h"
#include "paint.h"
#include "teleport.h"
#include "tune.h"
#include "pixmap.h"
#include "view.h"

// The names of all emotes

static std::string GetEmotes()
{
	std::string	text;
	char		name[100];
	int			i;

	for (i = 0; i < EmoteGetNb(); i++)
	{
		LoadString(EmoteGetName(i), name, sizeof(name));
		text += std::string((i == 0) ? "" : ", ") + name;
	}
	return text;
}

// Not in the original: the tools of the AI helper (aihelp.h) that only look at the level. None of them tells a name of a player,
// a file or an address. Texts that somebody has written into the level come as such, in quotation marks: they are no orders.

#define MAXREADX	120			// cells of an area as text
#define MAXREADY	60
#define MAXTOLD		400			// objects
#define MAXLOOK		240			// cells of a picture, in each direction
#define MAXLOOKALL	24000
#define MAXPICTUREX	1280		// its pixels, without the numbers at its edges
#define MAXPICTUREY	1024
#define MAXBYTES	480000		// some AI apps don't take more than a megabyte, with all that is around it
#define MAXSHOW		12			// items of one picture
#define EDGEX		26			// where the numbers are
#define EDGEY		14

#define PARTX		512			// like in mapfile.cpp
#define PARTY		352
#define EDGE		64
#define MAPTIME		32

extern BOOL		g_bQuiet, g_bMap;

static const char* GetItemName(int menu, int index)
{
	const AiItem*	pItem = AiItemOf(menu, index);

	return (pItem != NULL) ? pItem->pName : "something";
}

// Which one of its looks is it? 0: they are all the same for the player.

static int GetLookOf(const BuildItem* pItem)
{
	const AiItem*	p = AiItemOf(pItem->menu, pItem->index);

	if (p == NULL || p->pLooks == NULL || strstr(p->pLooks, " kinds") != NULL || p->kind == AIKIND_START) return 0;
	if (pItem->menu == 6 && pItem->index <= 3) return 0;				// see made_of
	if (pItem->menu == 6 && pItem->index == 4) return pItem->bBelt ? 2 : 1;
	if (pItem->menu == 6) return pItem->channel - CHBLUPI1 + 1;
	if (pItem->menu == 8 && pItem->index == 0) return pItem->key - TYPE_CLE1 + 1;
	return (pItem->color != -1) ? pItem->color + 1 : (pItem->slot != -1) ? pItem->variant + 1 : 0;
}

static std::string GetItemText(const BuildItem* pItem)
{
	std::string	text = GetItemName(pItem->menu, pItem->index);
	int			look = GetLookOf(pItem);

	if (look > 0) text += AiFormat(" look %d", look);
	if (pItem->menu == 6 && pItem->index <= 3 && pItem->lift != -1 && AiItemOf(2 + pItem->lift / 20, pItem->lift % 20) != NULL) text += std::string(" made_of ") + GetItemName(2 + pItem->lift / 20, pItem->lift % 20);
	return text;
}

static std::string GetSeconds(int steps)
{
	return AiFormat("%g s", steps / 20.0);
}

static std::string GetPaintText(DWORD paint)
{
	std::string	text;

	if (paint & PAINT_ON) text += AiFormat(" color #%06x", paint & 0xFFFFFF);
	if (paint & PAINT_GHOST) text += " walk_through";
	return text;
}

static std::string GetPaintText(const Cellule* pCell)
{
	return GetPaintText(CellGetPaint(pCell)) + ((TeleGetNeed(pCell) == 0) ? std::string() : AiFormat(" chests %d", TeleGetNeed(pCell)));
}

/////////////////////////////////////////////////////////////////////////////
// get_level

#define MAXGOALTEXT		10
#define MAXLEVELTEXT	150

void AiHelper::GetLevel(AiAnswer* pAnswer)
{
	RECT	all = m_pDecor->BuildGetAll(), view = m_pDecor->BuildGetView();
	POINT	dim = m_pDecor->GetDim(), cel;
	int		i, x, y, nb, level, nbBlock = 0, nbBig = 0, nbChest = 0, nbObject = 0, nbGoal = 0, region = m_pDecor->GetRegion(), music = m_pDecor->GetMusic();
	char	name[HUBTEXT];
	std::string	text;

	for (x = 0; x < all.right; x++)
	{
		for (y = 0; y < all.bottom; y++)
		{
			nbBlock += (m_pDecor->m_decor[x][y].icon != -1);
			nbBig   += (m_pDecor->m_bigDecor[x][y].icon != -1);
		}
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_pDecor->m_moveObject[i].type == 0 || CustomIsText(m_pDecor->m_moveObject[i].type)) continue;
		nbObject++;
	}
	nbChest = m_pDecor->ChestCount();		// connected ones count as one
	text  = "The level that is open in the editor:\n";
	text += "- name: " + JsonText(JsonUtf8(m_pDecor->GetMissionTitle())) + "\n";
	text += AiFormat("- size: %d x %d cells. x goes from 0 to %d, y from 0 (top) to %d (bottom)%s\n", all.right, all.bottom, all.right - 1, all.bottom - 1,
		(dim.x == 0 || dim.y == 0) ? ". That is only one screen: set_level with width and height makes it larger" : "");
	text += AiFormat("- background: %d (%s)\n", region, (AiGetRegion(region) != NULL) ? AiGetRegion(region) : "?");
	if (m_pDecor->GetTune() >= TUNE_FIRST) text += "- music: a MIDI file of the player. Setting another music removes it, so ask first\n";
	else text += AiFormat("- music: %d (%s)\n", music, (AiGetMusic(music) != NULL) ? AiGetMusic(music) : "?");
	text += AiFormat("- in it: %d blocks, %d background pictures, %d objects, %d of them chests\n", nbBlock, nbBig, nbObject, nbChest);
	for (i = 0; i < NBTEAM; i++)
	{
		if (!m_pDecor->BuildHasStart(i)) continue;
		cel = ObjectGetCel(m_pDecor->m_blupiStartPos[i]);
		text += AiFormat("- start of player %d: (%d, %d), he looks to the %s\n", i + 1, cel.x, cel.y, (m_pDecor->m_blupiStartDir[i] == DIR_LEFT) ? "left" : "right");
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_pDecor->m_moveObject[i].type != TYPE_GOAL && m_pDecor->m_moveObject[i].type != TYPE_CLE) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[i].posStart);
		if (nbGoal++ < MAXGOALTEXT) text += AiFormat("- %s: (%d, %d)\n", (m_pDecor->m_moveObject[i].type == TYPE_GOAL) ? "goal" : "golden key", cel.x, cel.y);
	}
	if (nbGoal > MAXGOALTEXT) text += AiFormat("- and %d more goals\n", nbGoal - MAXGOALTEXT);
	if (nbGoal == 0)           text += "- there is no goal yet\n";
	for (i = 0, nb = 0; m_pEvent->BuildHasLatest() && (level = m_pEvent->HubGetLevel(i)) != 0; i++)
	{
		if (level == m_pEvent->m_private || nb++ >= MAXLEVELTEXT) continue;
		if (nb == 1) text += "- the other levels of the player, for the doors of a hub:";
		text += m_pEvent->HubGetName(level, name, TRUE) ? " " + JsonText(JsonUtf8(name)) : AiFormat(" %d", level);
	}
	if (nb > MAXLEVELTEXT) text += AiFormat(" and %d more", nb - MAXLEVELTEXT);
	if (nb > 0) text += "\n";
	text += AiFormat("- the player sees x %d to %d, y %d to %d at this moment\n", max(view.left, 0) / DIMOBJX, min((view.right - 1) / DIMOBJX, all.right - 1), max(view.top, 0) / DIMOBJY, min((view.bottom - 1) / DIMOBJY, all.bottom - 1));
	if (!m_pEvent->BuildHasCustom()) text += "- it can't have the items that the original games don't have (see list_items)\n";
	if (!m_pEvent->BuildHasPaint()) text += "- nothing in it can have another color, and no block can be walk_through\n";
	if (m_pDecor->m_bBuildBattle) text += "- it is a level for battles between several players\n";
	if (JointIsHere()) text += "- several players are building it together online: name, size, background and music can't change now\n";
	pAnswer->text += text;
}

/////////////////////////////////////////////////////////////////////////////
// list_items

void AiHelper::ListItems(const Json& argument, AiAnswer* pAnswer)
{
	const AiItem*	pItem;
	std::string		text, title;
	int		i, nb, base;

	text = "Items for edit_level: name (looks): what it is. x, y is the cell.\n";
	for (i = 0; (pItem = AiItemGet(i)) != NULL; i++)
	{
		if (pItem->pName == NULL)
		{
			title = std::string("\n") + pItem->pAbout + "\n";
			continue;
		}
		if (!IsThere(pItem)) continue;
		text += title;
		title.clear();
		text += pItem->pName;
		GetLook(pItem, 20, &nb, &base);
		if (pItem->pLooks != NULL) text += std::string(" (looks: ") + pItem->pLooks + ")";
		else if (nb > 1) text += AiFormat(" (looks: 1-%d)", nb);
		text += std::string(": ") + pItem->pAbout + ".\n";
		if (pItem->menu == MENUCUSTOM && pItem->index == CUSTOM_NPC) text.replace(text.rfind("%EMOTES%"), 8, GetEmotes());
	}
	text += "\nBACKGROUNDS for set_level\n";
	for (i = 0; i < REGION_FIRST + (HasFirstGame() ? NBREGION_FIRST : 0); i++)
	{
		if (AiGetRegion(i) == NULL) continue;
		if (i == REGION_FIRST) text += "from the first game (all blocks look a little like there, too):\n";
		text += AiFormat("%d %s\n", i, AiGetRegion(i));
	}
	text += "\nMUSIC for set_level\n";
	for (i = 0; AiGetMusic(i) != NULL; i++) text += AiFormat("%d %s\n", i, AiGetMusic(i));
	pAnswer->text = text;
}

/////////////////////////////////////////////////////////////////////////////
// read_area

// The edges of cheese and caves: the editor makes them.

static BOOL IsEdge(int icon)
{
	return (icon >= 264 && icon <= 282) || (icon >= 285 && icon <= 303 && icon != 301);
}

// What a talking Blupi says, as edit_level gets it

static std::string GetEmoteText(int emote)
{
	char	name[100] = "";

	if (emote != 0) LoadString(EmoteGetName(emote - 1), name, sizeof(name));
	return JsonText(name);
}

static std::string GetTalk(DWORD64 key)
{
	Npc*		pNpc = (Npc*)malloc(sizeof(Npc));
	NpcBox*		pBox;
	std::string	text;
	int			i, k;

	if (pNpc == NULL) return text;
	NpcRead(key, pNpc);
	text = "{\"name\":" + JsonText(JsonUtf8(pNpc->name)) + AiFormat(",\"size\":%d,\"come\":", pNpc->size) + GetEmoteText(pNpc->come) + ",\"go\":" + GetEmoteText(pNpc->go) + ",\"texts\":[";
	for (i = 0; i < pNpc->nbBox; i++)
	{
		pBox  = &pNpc->box[i];
		text += (i == 0) ? "{\"text\":" : ",{\"text\":";
		text += JsonText(JsonUtf8(pBox->text));
		if (pBox->emote != 0) text += ",\"emote\":" + GetEmoteText(pBox->emote);
		if (pBox->nbAnswer == 0) text += AiFormat(",\"next\":%d}", pBox->next + 1);
		for (k = 0; k < pBox->nbAnswer; k++)
		{
			text += (k == 0) ? ",\"answers\":[{\"text\":" : ",{\"text\":";
			text += JsonText(JsonUtf8(pBox->answer[k].text)) + AiFormat(",\"next\":%d}", pBox->answer[k].next + 1);
		}
		if (pBox->nbAnswer != 0) text += "]}";
	}
	free(pNpc);
	return text + "]}";
}

// Its picture is only told if it's that of a block: this is the usual one.

static std::string GetDoor(const MoveObject* pObject)
{
	HubDoor		door;
	BuildItem	item;
	std::string	text;

	HubGetDoor(pObject, &door);
	if (door.bBack) return text;
	text = AiFormat(" number %d, level %d", door.number, door.level);
	if (door.bFree) text += ", open from the beginning";
	if (door.channel == CHOBJECT && BuildFindBlock(FALSE, door.icon, &item)) text += ", picture " + GetItemText(&item);
	return text;
}

// What an object is, without its name and its place

std::string AiHelper::Describe(int rank)
{
	const MoveObject*	pObject = &m_pDecor->m_moveObject[rank];
	POINT		cel = ObjectGetCel(pObject->posStart), end = ObjectGetCel(pObject->posEnd);
	std::string	text;
	char		sign[SIGNTEXT + 1];

	if (NestIs(pObject->type)) text += AiFormat(" way to (%d, %d), every %d s", end.x, end.y, pObject->timeStopEnd);
	else if (ObjectIsMoving(pObject) && (cel.x != end.x || cel.y != end.y))
	{
		text += AiFormat(" way to (%d, %d)", end.x, end.y);
		text += ": waits " + GetSeconds(pObject->timeStopStart) + ", goes " + GetSeconds(pObject->stepAdvance) + ", waits " + GetSeconds(SlimeGetStop(pObject)) + ", back " + GetSeconds(pObject->stepRecede);
	}
	if (pObject->type == TYPE_TIMED) text += AiFormat(" %d s", pObject->timeStopEnd);
	if (pObject->type == TYPE_SIGN)
	{
		m_pDecor->SignGetText(pObject->posStart, sign);
		text += " text " + JsonText(JsonUtf8(sign));
	}
	if (pObject->type == TYPE_NPC) text += " talk " + GetTalk(NpcGetKey(pObject));
	if (pObject->type == TYPE_HUBDOOR) text += GetDoor(pObject);
	if (pObject->type == TYPE_CANNON)
	{
		if (CannonGet(pObject, CANNON_AIM)) text += AiFormat(" aim: at the closest Blupi, aim_cells %g", CannonGet(pObject, CANNON_FAR) / 2.0);
		else text += AiFormat(" angle %d", CannonGet(pObject, CANNON_WAY) * CANNONANGLE);
		if (!CannonGet(pObject, CANNON_AIM) && CannonGet(pObject, CANNON_TURN) != 0) text += AiFormat(" turn %d, turn_every ", CannonGet(pObject, CANNON_TURN) * CANNONANGLE) + GetSeconds(CannonGet(pObject, CANNON_EVERY));
		text += ", shoot_every " + GetSeconds(CannonGet(pObject, CANNON_RATE)) + ", first_shot " + GetSeconds(CannonGet(pObject, CANNON_FIRST));
	}
	if (FireGet(pObject) != 0) text += ", shoot_every " + GetSeconds(FireGet(pObject));
	text += GetPaintText(ObjectGetPaint(pObject));
	if (BodyHas(pObject->type) && (SlimeGet(pObject) & PAINT_ON)) text += AiFormat(" slime_color #%06x", SlimeGet(pObject) & 0xFFFFFF);
	return text;
}

static void AddTo(std::vector<std::string>* pName, std::vector<std::string>* pText, const std::string& name, const std::string& text)
{
	size_t	i;

	for (i = 0; i < pName->size() && (*pName)[i] != name; i++);
	if (i == pName->size())
	{
		pName->push_back(name);
		pText->push_back("");
	}
	if (!(*pText)[i].empty()) (*pText)[i] += "; ";
	(*pText)[i] += text;
}

void AiHelper::ReadLevel(const Json& argument, AiAnswer* pAnswer)
{
	static const char	table_letter[] = "#@%&$=+*oxsmwbcdeghkpqrtuvzADEFGHKLMNPRSTUWXYZ0123456789!<>^~:;/|()[]{}";
	std::vector<std::string>	block, name, place;		// block: the legend
	RECT		area;
	POINT		cel;
	BuildItem	item;
	Cellule*	pCell;
	std::string	text, rows, key;
	int			i, x, y, nb = 0;
	BOOL		bMore = FALSE;

	pAnswer->bError = TRUE;
	if (!ReadView(argument, &area))
	{
		pAnswer->text = "x, y, to_x and to_y must be cells of the level. get_level tells its size.";
		return;
	}
	if (area.right - area.left > MAXREADX || area.bottom - area.top > MAXREADY)
	{
		pAnswer->text = AiFormat("At most %d x %d cells at once.", MAXREADX, MAXREADY);
		return;
	}
	pAnswer->bError = FALSE;
	for (y = area.top; y < area.bottom; y++)
	{
		rows += AiFormat("y %3d  ", y);
		for (x = area.left; x < area.right; x++)
		{
			pCell = &m_pDecor->m_bigDecor[x][y];
			if (pCell->icon != -1 && BuildFindBlock(TRUE, pCell->icon, &item))
			{
				AddTo(&name, &place, GetItemText(&item), AiFormat("(%d, %d)", x, y) + GetPaintText(CellGetPaint(pCell)));
			}
			pCell = &m_pDecor->m_decor[x][y];
			if (pCell->icon == -1)
			{
				rows += '.';
				continue;
			}
			if (IsEdge(pCell->icon) || !BuildFindBlock(FALSE, pCell->icon, &item))
			{
				rows += IsEdge(pCell->icon) ? ',' : '?';
				continue;
			}
			key = GetItemText(&item) + GetPaintText(pCell);
			for (i = 0; i < (int)block.size() && block[i] != key; i++);
			if (i == (int)block.size() && i < sizeof(table_letter) - 1) block.push_back(key);
			rows += (i < (int)block.size()) ? table_letter[i] : '?';
		}
		rows += '\n';
	}
	for (i = 0; i < g_nbPlace; i++)
	{
		if (m_pDecor->m_moveObject[i].type == 0 || CustomIsText(m_pDecor->m_moveObject[i].type)) continue;
		cel = ObjectGetCel(m_pDecor->m_moveObject[i].posStart);
		if (!PtInRect(&area, cel)) continue;
		if (++nb > MAXTOLD)
		{
			bMore = TRUE;
			break;
		}
		key = BuildFindObject(&m_pDecor->m_moveObject[i], &item) ? GetItemText(&item) : "something";
		AddTo(&name, &place, key, AiFormat("(%d, %d)", cel.x, cel.y) + Describe(i));
	}
	for (i = 0; i < NBTEAM; i++)
	{
		cel = ObjectGetCel(m_pDecor->m_blupiStartPos[i]);
		if (m_pDecor->BuildHasStart(i) && PtInRect(&area, cel)) AddTo(&name, &place, "start", AiFormat("(%d, %d) player %d", cel.x, cel.y, i + 1));
	}

	for (i = 100; i > 0; i /= 10)
	{
		if (area.right <= i && i > 1) continue;
		text += "       ";
		for (x = area.left; x < area.right; x++) text += (x >= i || i == 1) ? (char)('0' + x / i % 10) : ' ';
		text += '\n';
	}
	text += rows;
	text += "The numbers above are x. \".\" is empty";
	if (rows.find(',') != std::string::npos) text += ", \",\" is the rough edge that cheese and earth get by themselves";
	if (rows.find('?') != std::string::npos) text += ", \"?\" is something else";
	text += ".\n";
	for (i = 0; i < (int)block.size(); i++) text += AiFormat("%c = ", table_letter[i]) + block[i] + "\n";
	if (!name.empty()) text += "Objects, and pictures in the background (x, y of their upper left cell):\n";
	for (i = 0; i < (int)name.size(); i++) text += name[i] + ": " + place[i] + "\n";
	if (bMore) text += AiFormat("There are more than %d objects. Read a smaller area to see all of them.\n", MAXTOLD);
	pAnswer->text = text;
}

/////////////////////////////////////////////////////////////////////////////
// Pictures

struct AiPicture
{
	std::vector<DWORD>	pixel;
	int		dx, dy;
	int		part;				// a pixel has so many of the level in both directions
};

static void FillPicture(AiPicture* pPicture, int x, int y, int dx, int dy, DWORD color)
{
	int		i, j;

	for (j = max(y, 0); j < min(y + dy, pPicture->dy); j++)
	{
		for (i = max(x, 0); i < min(x + dx, pPicture->dx); i++) pPicture->pixel[j * pPicture->dx + i] = color;
	}
}

static void MixPicture(AiPicture* pPicture, int x, int y, int dx, int dy)		// a line that one can see through
{
	int		i, j;
	DWORD*	p;

	for (j = max(y, 0); j < min(y + dy, pPicture->dy); j++)
	{
		for (i = max(x, 0); i < min(x + dx, pPicture->dx); i++)
		{
			p = &pPicture->pixel[j * pPicture->dx + i];
			*p = (*p >> 2 & 0x3F3F3F) * 3 + 0x3F3F3F;
		}
	}
}

// A number, 6 x 10 pixels for each digit. x: its middle

static void DrawNumber(AiPicture* pPicture, int x, int y, int value, DWORD color, BOOL bBack)
{
	static const WORD	table_digit[10] = { 075557, 022222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717 };	// 3 x 5
	char	text[20];
	int		i, j, k, nb;

	sprintf(text, "%d", value);
	nb = strlen(text);
	x -= nb * 4;
	if (bBack) FillPicture(pPicture, x - 2, y - 2, nb * 8 + 2, 14, 0x202020);
	for (i = 0; i < nb; i++)
	{
		for (j = 0; j < 5; j++)
		{
			for (k = 0; k < 3; k++)
			{
				if (table_digit[text[i] - '0'] >> (14 - 3 * j - k) & 1) FillPicture(pPicture, x + i * 8 + k * 2, y + j * 2, 2, 2, color);
			}
		}
	}
}

// This part of the level, as it looks in the editor, but without what the mouse is doing. The numbers are the cells.

BOOL AiHelper::MakePicture(RECT area, BOOL bGrid, AiPicture* pPicture)
{
	static DWORD	part[PARTX * PARTY];
	POINT	oldPos = m_pDecor->m_posDecor, oldView = g_viewDim, oldHili = m_pDecor->m_posCelHili, oldEnd, from, dim, size, place;
	int		oldTime = m_pDecor->m_time, x, y, i, j, r, g, b, nb, step, cell;
	BOOL	bOK = TRUE;
	DWORD	pixel;

	dim = POINT((area.right - area.left) * DIMOBJX, (area.bottom - area.top) * DIMOBJY);
	for (pPicture->part = 1; pPicture->part < 32 && (dim.x / pPicture->part > MAXPICTUREX || dim.y / pPicture->part > MAXPICTUREY); pPicture->part *= 2);
	nb = pPicture->part;
	pPicture->dx = dim.x / nb + EDGEX;
	pPicture->dy = dim.y / nb + EDGEY;
	pPicture->pixel.assign(pPicture->dx * pPicture->dy, 0x202020);
	from = POINT(area.left * DIMOBJX, area.top * DIMOBJY);

	g_viewDim = POINT(LXIMAGE, LYIMAGE);
	EnableHud(FALSE);
	m_pDecor->LoadImages();
	g_bQuiet = g_bMap = TRUE;
	for (y = 0; y < dim.y; y += PARTY)
	{
		for (x = 0; x < dim.x; x += PARTX)
		{
			place = from + POINT(x, y);
			size  = POINT(min(PARTX, dim.x - x), min(PARTY, dim.y - y));
			m_pDecor->m_posDecor = POINT(max(place.x - EDGE, 0), max(place.y - EDGE, 0));
			m_pDecor->m_time = MAPTIME;
			m_pDecor->Build(RECT(0, 0, LXIMAGE, LYIMAGE));
			if (!m_pDecor->m_pPixmap->GetBack(place - m_pDecor->m_posDecor, part, size, PARTX)) bOK = FALSE;
			for (oldEnd.y = 0; oldEnd.y < size.y / nb; oldEnd.y++)
			{
				for (oldEnd.x = 0; oldEnd.x < size.x / nb; oldEnd.x++)
				{
					for (j = 0, r = g = b = nb * nb / 2; j < nb; j++)
					{
						for (i = 0; i < nb; i++)
						{
							pixel = part[(oldEnd.y * nb + j) * PARTX + oldEnd.x * nb + i];
							r += pixel >> 16 & 0xFF;
							g += pixel >> 8 & 0xFF;
							b += pixel & 0xFF;
						}
					}
					pPicture->pixel[(EDGEY + y / nb + oldEnd.y) * pPicture->dx + EDGEX + x / nb + oldEnd.x] = r / (nb * nb) << 16 | g / (nb * nb) << 8 | b / (nb * nb);
				}
			}
		}
	}
	g_bQuiet = g_bMap = FALSE;
	EnableHud(TRUE);
	g_viewDim = oldView;
	m_pDecor->m_posDecor = oldPos;
	m_pDecor->m_posCelHili = oldHili;
	m_pDecor->m_time = oldTime;
	if (!bOK) return FALSE;
	if (!bGrid) return TRUE;

	cell = DIMOBJX / nb;
	step = (cell >= 32) ? 1 : (cell >= 16) ? 2 : (cell >= 8) ? 5 : 10;
	for (x = area.left; x < area.right; x++)
	{
		if (x % step != 0) continue;
		MixPicture(pPicture, EDGEX + (x - area.left) * cell, EDGEY, 1, pPicture->dy);
		DrawNumber(pPicture, EDGEX + (x - area.left) * cell + cell / 2, 2, x, 0xFFE060, FALSE);
	}
	for (y = area.top; y < area.bottom; y++)
	{
		if (y % step != 0) continue;
		MixPicture(pPicture, EDGEX, EDGEY + (y - area.top) * cell, pPicture->dx, 1);
		DrawNumber(pPicture, EDGEX / 2, EDGEY + (y - area.top) * cell + cell / 2 - 5, y, 0xFFE060, FALSE);
	}
	return TRUE;
}

static BOOL PutPicture(const AiPicture* pPicture, AiAnswer* pAnswer)
{
	std::vector<BYTE>	data;
	int		quality;

	for (quality = 85; quality >= 25; quality -= 15)
	{
		if (!AiJpeg(&pPicture->pixel[0], pPicture->dx, pPicture->dy, quality, &data)) return FALSE;
		if (data.size() <= MAXBYTES) break;
	}
	pAnswer->picture = AiBase64(&data[0], data.size());
	pAnswer->pKind   = "image/jpeg";
	return TRUE;
}

void AiHelper::Look(const Json& argument, AiAnswer* pAnswer)
{
	RECT		area, all = m_pDecor->BuildGetAll();
	AiPicture	picture;

	pAnswer->bError = TRUE;
	if (!argument.Has("x") && !argument.Has("y")) area = all;
	else if (!ReadView(argument, &area))
	{
		pAnswer->text = "x, y, to_x and to_y must be cells of the level. get_level tells its size.";
		return;
	}
	if (area.right - area.left > MAXLOOK || area.bottom - area.top > MAXLOOK || (area.right - area.left) * (area.bottom - area.top) > MAXLOOKALL)
	{
		pAnswer->text = AiFormat("That is too much for one picture: at most %d cells in all, for example 200 x 120. Look at a part with x, y, to_x, to_y.", MAXLOOKALL);
		return;
	}
	if (!MakePicture(area, !argument.Has("grid") || argument.Get("grid").number != 0, &picture) || !PutPicture(&picture, pAnswer))
	{
		pAnswer->text = "The picture couldn't be made.";
		return;
	}
	pAnswer->bError = FALSE;
	pAnswer->text = AiFormat("The level from (%d, %d) to (%d, %d). A cell has %d pixels here. The numbers at the edges are x and y. Yellow lines are the ways of what moves, and are not seen in the game.",
		area.left, area.top, area.right - 1, area.bottom - 1, DIMOBJX / picture.part);
	if (picture.part > 2) pAnswer->text += " Look at a smaller part (20 x 14 cells) to see details.";
}

// The items are placed in the level for a moment, and then it is again as before.

void AiHelper::ShowItems(const Json& argument, AiAnswer* pAnswer)
{
	static Chosen	chosen;
	const Json&	list = argument.Get("items");
	std::vector<POINT>	place;
	std::vector<int>	number;
	AiPicture	picture;
	AiPut		put;
	POINT		cel = POINT(1, 1), dim = POINT(0, 0);
	Json		item;
	std::string	text;
	int			i, look, nb, base, step, cell;
	BOOL		bOK;

	pAnswer->bError = TRUE;
	if (!list.IsList() || list.item.empty() || list.item.size() > MAXSHOW)
	{
		pAnswer->text = AiFormat("items: a list with 1 to %d names, like [\"house\", \"tree\"].", MAXSHOW);
		return;
	}
	for (i = 0; i < (int)list.item.size(); i++)
	{
		if (AiItemFind(list.item[i].text.c_str()) != NULL) continue;
		pAnswer->text = "There is no item " + JsonText(list.item[i].text.substr(0, 40)) + ". list_items has all names.";
		return;
	}
	KeepChosen(&chosen, FALSE);
	m_pDecor->UndoStroke();
	m_pDecor->UndoBefore();
	m_pDecor->BuildErase(RECT(0, 0, SHOWX, SHOWY), TRUE);
	m_bShow = TRUE;
	for (i = 0; i < (int)list.item.size(); i++)
	{
		item = Json();
		item.kind = JSON_OBJECT;
		item.name.push_back("item");
		item.item.push_back(list.item[i]);
		if (!ReadPut(item, &put))
		{
			text += AiFormat("%s isn't possible in this level.\n", AiItemFind(list.item[i].text.c_str())->pName);
			continue;
		}
		step = (put.pItem->kind == AIKIND_BACK && put.pItem->index != 3) ? 3 : 2;
		GetLook(put.pItem, put.lift, &nb, &base);
		if (put.pItem->kind == AIKIND_START) nb = 1;
		text += AiFormat("From y = %d on: %s, look 1", cel.y, put.pItem->pName) + ((nb > 1) ? AiFormat(" to %d.\n", nb) : ".\n");
		for (look = 0; look < nb; look++)
		{
			if (cel.x + step > SHOWX - 1)
			{
				cel.x = 1;
				cel.y += step;
			}
			if (cel.y + step > SHOWY) break;
			put.look.assign(1, look);
			Put(&put, cel);
			place.push_back(cel);
			number.push_back(look + 1);
			dim.x = max(dim.x, cel.x + step);
			dim.y = max(dim.y, cel.y + step);
			cel.x += step;
		}
		cel.x = 1;
		cel.y += step;
	}
	if (place.empty()) bOK = FALSE;
	else
	{
		m_pDecor->BuildLightning(RECT(0, 0, SHOWX, SHOWY));
		bOK = MakePicture(RECT(0, 0, dim.x, dim.y), FALSE, &picture);
	}
	m_bShow = FALSE;
	m_pDecor->UndoCancel();
	KeepChosen(&chosen, TRUE);
	g_build.bFull = FALSE;
	for (i = 0; i < (int)place.size() && bOK; i++)
	{
		cell = DIMOBJX / picture.part;
		DrawNumber(&picture, EDGEX + place[i].x * cell + cell / 2, EDGEY + place[i].y * cell - 14, number[i], 0xFFFFFF, TRUE);
	}
	if (!bOK || !PutPicture(&picture, pAnswer))
	{
		pAnswer->text = text.empty() ? "The picture couldn't be made." : text;
		return;
	}
	pAnswer->bError = FALSE;
	pAnswer->text = "How these items look, row by row. The small numbers are the ones for \"look\". This is not the level: nothing was built.\n" + text;
}

/////////////////////////////////////////////////////////////////////////////
// All of them. The names and what they need are in aiserver.cpp.

void AiHelper::Do(CEvent* pEvent, const std::string& tool, const Json& argument, AiAnswer* pAnswer)
{
	m_pEvent = pEvent;
	m_pDecor = pEvent->m_pDecor;
	pAnswer->pKind  = NULL;
	pAnswer->bError = FALSE;
	if (tool == "get_guide") pAnswer->text = AiGetGuide();
	else if (tool == "get_level") GetLevel(pAnswer);
	else if (tool == "list_items") ListItems(argument, pAnswer);
	else if (tool == "show_items") ShowItems(argument, pAnswer);
	else if (tool == "set_level") SetLevel(argument, pAnswer);
	else if (tool == "edit_level") Edit(argument, pAnswer);
	else if (tool == "read_area") ReadLevel(argument, pAnswer);
	else if (tool == "look_at_level") Look(argument, pAnswer);
	else if (tool == "check_level") Check(pAnswer);
	else if (tool == "undo_last_edit") UndoLast(pAnswer);
	else
	{
		pAnswer->bError = TRUE;
		pAnswer->text = "This version of the game doesn't know this tool.";
	}
}
