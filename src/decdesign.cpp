// DecDesign.cpp
//

#include "chestdoor.h"
#include "def.h"
#include "buildbox.h"
#include "deccustom.h"
#include "decor.h"
#include "build.h"
#include "cannon.h"
#include "custom.h"
#include "misc.h"
#include "dectables.h"
#include "game.h"

POINT CDecor::ScreenPosToCelPos(POINT pos)
{
	if (ViewHasPos(pos)) { // original: only in the view, here also in the level
		return POINT(
			(GetPosView().x + m_dimCelHili.x * -32 + 32 + pos.x) / DIMOBJX,
			(GetPosView().y + m_dimCelHili.y * -32 + 32 + pos.y) / DIMOBJY
		);
	}
	else return POINT( -1, -1 );
}

void CDecor::SetCelHiliFromScreenPos(POINT pos)
{
	m_posCelHili = ScreenPosToCelPos(pos);
}

// set m_iconLift and m_dimCelHili based on the selected menu
void CDecor::SetIconLiftAndStuff(int menu, int index)
{
	m_dimCelHili.x = 1;
	m_dimCelHili.y = 1;
	if (menu == 2 && index != 3 && index != 9 && index != 10)
	{
		m_dimCelHili.x = 2;
		m_dimCelHili.y = 2;
	}
	if (menu == 3) m_iconLift = index;
	if (menu == 4) m_iconLift = index + 20;
	if (menu == 5) m_iconLift = index + 40;
	m_liftEnd = -1;
	BuildReset(); // not in the original
}

// The blocks that a lift can be made of. They are those of the last block menu. In the original, this is at the beginning of
// CDecor::PlaceDecor6.

int* GetLiftTable(int iconLift)
{
	int* pTable = table_368f8;

	if (iconLift == 0) pTable = table_36848;
	if (iconLift == 1) pTable = table_36888;
	if (iconLift == 2) pTable = table_368a8;
	if (iconLift == 3) pTable = table_36848;
	if (iconLift == 4) pTable = table_368c0;
	if (iconLift == 5) pTable = table_368e0;
	if (iconLift == 6) pTable = table_368c0;
	if (iconLift == 7) pTable = table_369a0;
	if (iconLift == 20) pTable = table_368f8;
	if (iconLift == 21) pTable = table_368f8;
	if (iconLift == 22) pTable = table_368f8;
	if (iconLift == 23) pTable = table_36980;
	if (iconLift == 24) pTable = table_36980;
	if (iconLift == 25) pTable = table_369c0;
	if (iconLift == 26) pTable = table_369c0;
	if (iconLift == 27) pTable = table_369c8;
	if (iconLift == 28) pTable = table_36968;
	if (iconLift == 40) pTable = table_369b0;
	if (iconLift == 41) pTable = table_369b0;
	if (iconLift == 42) pTable = table_369e8;
	if (iconLift == 43) pTable = table_369e8;
	if (iconLift == 44) pTable = table_36988;
	if (iconLift == 45) pTable = table_369d0;
	if (iconLift == 46) pTable = table_36908;
	if (iconLift == 47) pTable = table_36928;
	if (iconLift == 48) pTable = table_36950;
	if (iconLift == 50) pTable = table_dream; // not in the original
	return pTable;
}

void CDecor::DeleteCel(POINT cel)
{
	m_liftEnd = -1;

	if (!IsValidCel(cel)) return;

	m_decor[cel.x][cel.y].icon = -1;
	AdaptBorder(cel);
	m_bigDecor[cel.x][cel.y].icon = -1;
	MoveObjectDelete(cel);
	DeleteStart(cel); // not in the original
}

void CDecor::PlaceDecor(short *pCel, int *pTable, int *pLastIndex, int fwKeys, BOOL bMix, BOOL bRand)
{
	if (fwKeys & MK_CONTROL) {
		if (bRand) *pCel = pTable[Chance() % pTable[0] + 1];
		else *pCel = pTable[*pLastIndex + 1];
	}
	else if (fwKeys & MK_LBUTTON) {
		if (*pCel == pTable[*pLastIndex + 1]) {
			if (bMix && !g_bBuildKeep) { // original: without g_bBuildKeep (see build.h), like all of these
				(*pLastIndex)++;
				if (*pLastIndex >= pTable[0]) *pLastIndex = 0;
			}
		}
		*pCel = pTable[*pLastIndex + 1];
	}
}

void CDecor::PlaceDecor1(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	short *pIcon = &m_decor[cel.x][cel.y].icon;
	short *pIconBig = &m_bigDecor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	// Tree
	if (index == 0) PlaceDecor(pIconBig, table_366b0, &m_lastDecorIndexes[0], fwKeys, bMix, TRUE);

	 // Palmtree
	if (index == 1) PlaceDecor(pIconBig, table_366c0, &m_lastDecorIndexes[1], fwKeys, bMix, TRUE);

	// Decorative plant
	if (index == 2) PlaceDecor(pIconBig, table_366d8, &m_lastDecorIndexes[2], fwKeys, bMix, TRUE);

	// Marine plant
	if (index == 3) *pIconBig = Object::Marine_1; // original: 0x4060bc writes m_bigDecor

	// House
	if (index == 4) PlaceDecor(pIconBig, table_366e8, &m_lastDecorIndexes[3], fwKeys, bMix, TRUE);

	// Mechanical background
	if (index == 5) PlaceDecor(pIconBig, table_366f8, &m_lastDecorIndexes[4], fwKeys, bMix, TRUE);

	// Kid's stuff background
	if (index == 6) PlaceDecor(pIconBig, table_36710, &m_lastDecorIndexes[5], fwKeys, bMix, TRUE);

	// Green slime 2
	if (index == 7) PlaceDecor(pIconBig, table_36748, &m_lastDecorIndexes[6], fwKeys, bMix, TRUE);

	// Element for Palace
	if (index == 8) PlaceDecor(pIconBig, table_36520, &m_lastDecorIndexes[7], fwKeys, bMix, TRUE);

	// Support
	if (index == 9) PlaceDecor(pIcon, table_36670, &m_lastDecorIndexes[8], fwKeys, bMix, FALSE); // original: 0x406277 bRand = 0

	// Spider's web
	if (index == 10) PlaceDecor(pIcon, table_366a0, &m_lastDecorIndexes[9], fwKeys, bMix, FALSE); // original: 0x4062c5 bRand = 0
}

void CDecor::PlaceDecor2(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	m_iconLift = index;

	// Square tech-blocks
	if (index == 0) PlaceDecor(pIcon, table_36418, &m_lastDecorIndexes[10], fwKeys, bMix, TRUE);
	
	// Special tech-blocks
	if (index == 1) PlaceDecor(pIcon, table_36458, &m_lastDecorIndexes[11], fwKeys, bMix, TRUE);
	
	// Triangular tech-blocks
	if (index == 2) PlaceDecor(pIcon, table_36488, &m_lastDecorIndexes[12], fwKeys, bMix, FALSE);

	// Secret tech-block
	if (index == 3) PlaceDecor(pIcon, table_364a0, &m_lastDecorIndexes[13], fwKeys, bMix, FALSE);

	// Mechanical square
	if (index == 4) PlaceDecor(pIcon, table_364b0, &m_lastDecorIndexes[14], fwKeys, bMix, TRUE);

	// Special mechanical
	if (index == 5) PlaceDecor(pIcon, table_364d0, &m_lastDecorIndexes[15], fwKeys, bMix, FALSE);

	// Secret mechanical
	if (index == 6) PlaceDecor(pIcon, table_364e8, &m_lastDecorIndexes[16], fwKeys, bMix, FALSE);

	// Pipes
	if (index == 7) *pIcon = Object::Pipes_1;

	AdaptBorder(cel);
}

void CDecor::PlaceDecor3(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	m_iconLift = index + 20;

	// Square rock
	if (index == 0) PlaceDecor(pIcon, table_36530, &m_lastDecorIndexes[20], fwKeys, bMix, FALSE);

	// Triangular rock
	if (index == 1) PlaceDecor(pIcon, table_36538, &m_lastDecorIndexes[21], fwKeys, bMix, FALSE);

	// Secret rock
	if (index == 2) PlaceDecor(pIcon, table_36548, &m_lastDecorIndexes[22], fwKeys, bMix, FALSE);

	// Cave
	if (index == 3) *pIcon = Chance() % 2 ? Object::Cave_1 : Object::Cave_2;

	// Secret cave
	if (index == 4) *pIcon = Object::CaveSecret;

	// Cheese
	if (index == 5) *pIcon = Random(Object::CheeseSquare_1, Object::CheeseSquare_4);

	// Secret cheese
	if (index == 6) *pIcon = Object::CheeseSecret;

	// Green slime 2
	if (index == 7) *pIcon = Object::Slime_1;

	// Grass
	if (index == 8) PlaceDecor(pIcon, table_365d0, &m_lastDecorIndexes[23], fwKeys, bMix, FALSE);

	// Water
	if (index == 9) PlaceDecor(pIcon, table_36630, &m_lastDecorIndexes[24], fwKeys, bMix, FALSE);

	AdaptBorder(cel);
}

void CDecor::PlaceDecor4(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	m_iconLift = index + 40;

	// Palace
	if (index == 0)
	{
		if (*pIcon == 0x182 ||
		    *pIcon == 0x183 ||
		    (*pIcon >= 0x188 && *pIcon <= 0x18d))
		{
			*pIcon = 0x18c;
		}
		PlaceDecor(pIcon, table_364f8, &m_lastDecorIndexes[30], fwKeys, bMix, FALSE);
	}

	// Element for Palace
	if (index == 1) PlaceDecor(pIcon, table_36510, &m_lastDecorIndexes[31], fwKeys, bMix, FALSE);

	// Building facade
	if (index == 2) PlaceDecor(pIcon, table_365f0, &m_lastDecorIndexes[32], fwKeys, bMix, TRUE);

	// Roof
	if (index == 3) PlaceDecor(pIcon, table_36610, &m_lastDecorIndexes[33], fwKeys, bMix, TRUE);

	// Bricks
	if (index == 4) *pIcon = 0x105;

	// Furniture
	if (index == 5) PlaceDecor(pIcon, table_365d8, &m_lastDecorIndexes[34], fwKeys, bMix, TRUE);

	// Wooden wall
	if (index == 6) PlaceDecor(pIcon, table_36550, &m_lastDecorIndexes[35], fwKeys, bMix, FALSE);

	// Kid's stuff square
	if (index == 7) PlaceDecor(pIcon, table_36570, &m_lastDecorIndexes[37], fwKeys, bMix, TRUE); // original: 0x406ab9 (this+0xd9c8)

	// Special Kid's stuff
	if (index == 8) PlaceDecor(pIcon, table_365a8, &m_lastDecorIndexes[38], fwKeys, bMix, TRUE); // original: 0x406b07 (this+0xd9cc)

	// Invisible block
	if (index == 9) *pIcon = 0xd6;

	// Dream (not in the original, it only is in the editor of the first game)
	if (index == 10) PlaceDecor(pIcon, table_dream, &m_lastDecorIndexes[39], fwKeys, bMix, TRUE);

	AdaptBorder(cel);
}

void CDecor::PlaceDecor5(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	int rank;
	MoveObject* pMob;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	// Bomb
	if (index == 0)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BOMBEDOWN;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x0c;
	}

	// Hanging bomb
	if (index == 1)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BOMBEUP;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x30;
	}

	// Homing bomb
	if (index == 2)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BOMBEFOLLOW1;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x100;
	}

	// Lava
	if (index == 3) PlaceDecor(pIcon, table_36628, &m_lastDecorIndexes[40], fwKeys, bMix, FALSE); // original: 0x436628

	// Fan
	if (index == 4) PlaceDecor(pIcon, table_36640, &m_lastDecorIndexes[41], fwKeys, bMix, FALSE); // original: 0x436640

	// Wind
	if (index == 5) PlaceDecor(pIcon, table_36658, &m_lastDecorIndexes[42], fwKeys, bMix, FALSE); // original: 0x436658

	// Slime trap (floor)
	if (index == 6) *pIcon = Object::SlimeTrapFloor_1;

	// Slime trap (ceiling)
	if (index == 7) *pIcon = Object::SlimeTrapCeiling_1;

	// Circular saw
	if (index == 8) PlaceDecor(pIcon, table_36838, &m_lastDecorIndexes[43], fwKeys, bMix, FALSE); // original: 0x436838

	// Inverter
	if (index == 9)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_INVERT;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 8);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xBB;
	}

	// Lightning
	if (index == 10) *pIcon = Object::LightningMachine;

	// Crusher
	if (index == 11) *pIcon = Object::Crusher_1;

	// Lava of the first game (not in the original)
	if (index == 12) *pIcon = CEL_LAVAFIRST;

	AdaptBorder(cel);
}

void CDecor::PlaceDecor6(POINT cel, int index, int fwKeys, BOOL bMix)
{
	int* pTable;
	int nbTable;
	int rank;
	int distX, distY;
	int fire;
	MoveObject* pMob;

	if (!IsValidCel(cel) || !bMix) return;

	pTable = GetLiftTable(m_iconLift);
	nbTable = pTable[0];

	// original: 0x407268
	rank = m_liftEnd;
	if (rank != -1)
	{
		// second click on a moving object that is being placed
		pMob = &m_moveObject[rank];
		if (g_bBuildKeep && pMob->posStart.x == cel.x * DIMOBJX && pMob->posStart.y == cel.y * DIMOBJY) return;
		if ((pMob->type == TYPE_BLUPIHELICO || pMob->type == TYPE_BLUPITANK) &&
			pMob->posStart.x == cel.x * DIMOBJX && pMob->posStart.y == cel.y * DIMOBJY)
		{
			pMob->channel++;
			if (pMob->channel > CHBLUPI3) pMob->channel = CHBLUPI1;
			g_lastChannel = pMob->channel; // not in the original
			if (BodyGet(pMob) != 0) // not in the original: now it has one of these colors again
			{
				BodySet(pMob, 0);
				NextSetPaint(6, index, 0);
			}
		}
		if (pMob->posStart.x == cel.x * DIMOBJX && pMob->posStart.y == cel.y * DIMOBJY)
		{
			// same cel again: next icon of the table
			m_lastDecorIndexes[50]++;
			if (m_lastDecorIndexes[50] >= nbTable) m_lastDecorIndexes[50] = 0;
			fire = FireGet(pMob); // not in the original: it is in the icon
			pMob->icon = pTable[m_lastDecorIndexes[50] + 1];
			FireSet(pMob, fire);
			return;
		}
		// other cel: this is the end position
		pMob->posEnd.x = cel.x * DIMOBJX;
		pMob->posEnd.y = cel.y * DIMOBJY;
		distX = abs(pMob->posStart.x - pMob->posEnd.x);
		distY = abs(pMob->posStart.y - pMob->posEnd.y);
		if (distY < distX) distY = distX;
		distY /= DIMOBJX;
		pMob->stepAdvance *= distY;
		pMob->stepRecede *= distY;
		AscenseurSynchro(rank);
		m_liftEnd = -1;
		return;
	}

	// original: 0x407397
	// Slow lift
	if (index == 0)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		if (m_lastDecorIndexes[50] >= nbTable) m_lastDecorIndexes[50] = 0;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_ASCENSEUR;
		pMob->stepAdvance = 20;
		pMob->stepRecede = 20;
		pMob->timeStopStart = 20;
		pMob->timeStopEnd = 20;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = pTable[m_lastDecorIndexes[50] + 1];
		m_liftEnd = rank;
	}

	// Normal lift
	if (index == 1)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		if (m_lastDecorIndexes[50] >= nbTable) m_lastDecorIndexes[50] = 0;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_ASCENSEUR;
		pMob->stepAdvance = 10;
		pMob->stepRecede = 10;
		pMob->timeStopStart = 10;
		pMob->timeStopEnd = 10;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = pTable[m_lastDecorIndexes[50] + 1];
		m_liftEnd = rank;
	}

	// Fast lift
	if (index == 2)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		if (m_lastDecorIndexes[50] >= nbTable) m_lastDecorIndexes[50] = 0;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_ASCENSEUR;
		pMob->stepAdvance = 6;
		pMob->stepRecede = 6;
		pMob->timeStopStart = 3;
		pMob->timeStopEnd = 3;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = pTable[m_lastDecorIndexes[50] + 1];
		m_liftEnd = rank;
	}

	// Fast/Slow lift
	if (index == 3)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		if (m_lastDecorIndexes[50] >= nbTable) m_lastDecorIndexes[50] = 0;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_ASCENSEUR;
		pMob->stepAdvance = 5;
		pMob->stepRecede = 22;
		pMob->timeStopStart = 2;
		pMob->timeStopEnd = 2;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = pTable[m_lastDecorIndexes[50] + 1];
		m_liftEnd = rank;
	}

	// Lift with conveyor belt (clicking an existing one reverses the belt)
	if (index == 4)
	{
		int type = MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		if (g_bBuildKeep) type = -1;
		if (type == TYPE_ASCENSEURs) type = TYPE_ASCENSEURsi;
		if (type == -1) type = g_buildBelt ? TYPE_ASCENSEURsi : TYPE_ASCENSEURs; // original: always TYPE_ASCENSEURs
		g_lastBelt = (type == TYPE_ASCENSEURsi); // not in the original
		pMob = &m_moveObject[rank];
		pMob->type = type;
		pMob->stepAdvance = 10;
		pMob->stepRecede = 10;
		pMob->timeStopStart = 10;
		pMob->timeStopEnd = 10;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = 0x137;
		m_liftEnd = rank;
	}

	// Bulldozer
	if (index == 5)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BULLDOZER;
		pMob->stepAdvance = 30;
		pMob->stepRecede = 30;
		pMob->timeStopStart = 20;
		pMob->timeStopEnd = 20;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x39;
		m_liftEnd = rank;
	}

	// Fish
	if (index == 6)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_POISSON;
		pMob->stepAdvance = 15;
		pMob->stepRecede = 15;
		pMob->timeStopStart = 47;
		pMob->timeStopEnd = 47;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x4F;
		m_liftEnd = rank;
	}

	// Bird
	if (index == 7)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_OISEAU;
		pMob->stepAdvance = 8;
		pMob->stepRecede = 8;
		pMob->timeStopStart = 8;
		pMob->timeStopEnd = 8;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x5A;
		m_liftEnd = rank;
	}

	// Wasp
	if (index == 8)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_GUEPE;
		pMob->stepAdvance = 6;
		pMob->stepRecede = 6;
		pMob->timeStopStart = 4;
		pMob->timeStopEnd = 4;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xC3;
		m_liftEnd = rank;
	}

	// Slime creature
	if (index == 9)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_CREATURE;
		pMob->stepAdvance = 20;
		pMob->stepRecede = 20;
		pMob->timeStopStart = 200;
		pMob->timeStopEnd = 200;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xF4;
		m_liftEnd = rank;
	}

	// Moving bomb
	if (index == 10)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BOMBEMOVE;
		pMob->stepAdvance = 10;
		pMob->stepRecede = 10;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x45;
		m_liftEnd = rank;
	}

	// Heliported ennemy
	if (index == 11)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BLUPIHELICO;
		pMob->stepAdvance = 8;
		pMob->stepRecede = 8;
		pMob->timeStopStart = 25;
		pMob->timeStopEnd = 25;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = g_lastChannel = g_buildChannel; // original: CHBLUPI2
		pMob->icon = 0x40;
		m_liftEnd = rank;
	}

	// Motorized ennemy
	if (index == 12)
	{
		MoveObjectDelete(cel);
		rank = MoveObjectFree();
		if (rank == -1) return;
		pMob = &m_moveObject[rank];
		pMob->type = TYPE_BLUPITANK;
		pMob->stepAdvance = 10;
		pMob->stepRecede = 10;
		pMob->timeStopStart = 23;
		pMob->timeStopEnd = 23;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = g_lastChannel = g_buildChannel; // original: CHBLUPI2
		pMob->icon = 0xF0;
		m_liftEnd = rank;
	}

}

void CDecor::PlaceDecor7(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	MoveObject* pMob;
	int mobId;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	BOOL bShieldFirst = (index == ITEM_SHIELDFIRST); // not in the original
	if (bShieldFirst) index = 3;

	// Chest
	if (index == 0)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_TRESOR;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x00;
	}

	// Egg
	if (index == 1)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_EGG;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 8);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x15;
	}

	// Lollipop
	if (index == 2)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_POWER;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 8);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x88;
	}

	// Shield
	if (index == 3)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_SHIELD;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 8);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = bShieldFirst ? ICON_SHIELDFIRST : 0x90; // original: 0x90
	}

	// Invisibility potion
	if (index == 4)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_DRINK;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xB2;
	}

	// Glue supply
	if (index == 5)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_BULLET;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6); // original: 0x407f40, y + 6
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xB1;
	}

	// Recharging device
	if (index == 6)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_CHARGE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY); // original: 0x407f40, no offset
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT; // original: channel 1
		pMob->icon = 0xEE;
	}

	// Personal bomb
	if (index == 7)
	{
		int type;
		// original: 0x407f40, searches at the object position and steps to the next colour
		mobId = MoveObjectSearch(POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6), -1);
		if (mobId != -1 && bMix && !g_bBuildKeep && (!m_bBuildBattle || IsBombePerso(m_moveObject[mobId].type))) // original: any object
		{
			type = m_moveObject[mobId].type + 1;
			if (type > TYPE_BOMBEPERSO8) type = TYPE_BOMBEPERSO1; // original: always TYPE_BOMBEPERSO4
			m_lastDecorIndexes[60] = type - TYPE_BOMBEPERSO1;
		}
		type = m_lastDecorIndexes[60] + TYPE_BOMBEPERSO1;
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = type;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		switch (type) {
		default:
		case TYPE_BOMBEPERSO1:
			pMob->channel = CHBLUPI;
			break;
		case TYPE_BOMBEPERSO2:
			pMob->channel = CHBLUPI1;
			break;
		case TYPE_BOMBEPERSO3:
			pMob->channel = CHBLUPI2;
			break;
		case TYPE_BOMBEPERSO4:
			pMob->channel = CHBLUPI3;
			break;
		case TYPE_BOMBEPERSO4 + 1: // not in the original
		case TYPE_BOMBEPERSO4 + 2:
		case TYPE_BOMBEPERSO4 + 3:
		case TYPE_BOMBEPERSO8:
			pMob->channel = GetPersoChannel(type);
			break;
		}
		pMob->icon = 0x101;
	}

	// Dynamite
	if (index == 8)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_DYNAMITE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT( cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6 );
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xFC;
	}

	AdaptBorder(cel);
}

// original: 0x408760
void CDecor::PlaceDecor8(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	MoveObject* pMob;
	int mobId;
	int type;
	int icon;
	int i;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	// Key (cycles red -> green -> blue)
	if (index == 0)
	{
		type = MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		if (g_bBuildKeep) type = -1;
		if (type == TYPE_CLE1) type = TYPE_CLE2;
		else if (type == TYPE_CLE2) type = TYPE_CLE3;
		else type = (type == TYPE_CLE3) ? TYPE_CLE1 : g_buildKey; // original: always TYPE_CLE1
		g_lastKey = type; // not in the original
		pMob = &m_moveObject[mobId];
		pMob->type = type;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x7D;
	}

	// Door
	if (index == 1) PlaceDecor(pIcon, table_367d0, &m_lastDecorIndexes[70], fwKeys, bMix, FALSE);

	// Closed while not all chests have been found
	if (index == 2) // original: PlaceDecor with table_367e0, up to 20 chests
	{
		i = m_lastDecorIndexes[SLOTCHESTDOOR] + 1;
		if (ChestDoorGet(*pIcon) == i && bMix && !g_bBuildKeep && !(fwKeys & MK_CONTROL) && (fwKeys & MK_LBUTTON)) i = (i == NBDOORCHEST || i == MAXCHESTDOOR) ? 1 : i + 1;
		*pIcon = ChestDoorIcon(i);
		m_lastDecorIndexes[SLOTCHESTDOOR] = i - 1;
	}

	// Teleporter
	if (index == 3) PlaceDecor(pIcon, table_36a48, &m_lastDecorIndexes[72], fwKeys, bMix, FALSE);

	// Bar to hang from
	if (index == 4) *pIcon = Object::Bar_1;

	// Spring
	if (index == 5) *pIcon = Object::Spring_3;

	// Vanishing bloc
	if (index == 6) *pIcon = Object::Vanish_1;

	// Fragile bridge
	if (index == 7) *pIcon = Object::FragileBridge_1;

	// Wooden case
	if (index == 8)
	{
		mobId = MoveObjectSearch(POINT(cel.x * DIMOBJX, cel.y * DIMOBJY), -1);
		if (mobId != -1 && !g_bBuildKeep)
		{
			icon = m_moveObject[mobId].icon;
			for (i = 0; i < table_36a08[0]; i++)
			{
				if (icon == table_36a08[i + 1]) m_lastDecorIndexes[73] = i;
			}
			m_lastDecorIndexes[73]++;
			if (m_lastDecorIndexes[73] >= table_36a08[0]) m_lastDecorIndexes[73] = 0;
		}
		if (m_lastDecorIndexes[73] >= table_36a08[0]) m_lastDecorIndexes[73] = 0; // not in the original: it can be the number of the other crate
		icon = table_36a08[m_lastDecorIndexes[73] + 1];
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_CAISSE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = icon;
	}

	// Secret wooden case
	if (index == 9)
	{
		int* pTable = SecretCrates(); // original: table_36a18
		mobId = MoveObjectSearch(POINT(cel.x * DIMOBJX, cel.y * DIMOBJY), -1);
		if (mobId != -1 && !g_bBuildKeep)
		{
			icon = m_moveObject[mobId].icon;
			for (i = 0; i < pTable[0]; i++)
			{
				if (icon == pTable[i + 1]) m_lastDecorIndexes[73] = i;
			}
			m_lastDecorIndexes[73]++;
			if (m_lastDecorIndexes[73] >= pTable[0]) m_lastDecorIndexes[73] = 0;
		}
		if (m_lastDecorIndexes[73] >= pTable[0]) m_lastDecorIndexes[73] = 0; // not in the original: it can be the number of the other crate
		icon = pTable[m_lastDecorIndexes[73] + 1];
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_CAISSE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX, cel.y * DIMOBJY);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHOBJECT;
		pMob->icon = icon;
	}

	AdaptBorder(cel);
}

// original: 0x408c90
void CDecor::PlaceDecor9(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	MoveObject* pMob;
	int mobId;

	if (!IsValidCel(cel)) return;

	// Hovercraft
	if (index == 0)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_OVER;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xD0;
	}

	// Helicopter
	if (index == 1)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_HELICO;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x44;
	}

	// Skateboard
	if (index == 2)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_SKATE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 5);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x81;
	}

	// Jeep
	if (index == 3)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_JEEP;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x59;
	}

	// Glue tank
	if (index == 4)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_TANK;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0xA7;
	}

	AdaptBorder(cel);
}

// original: 0x4090f0
void CDecor::PlaceDecor10(POINT cel, int index, int fwKeys, BOOL bMix)
{
	m_liftEnd = -1;

	MoveObject* pMob;
	int mobId;
	int i;

	short *pIcon = &m_decor[cel.x][cel.y].icon;

	if (!IsValidCel(cel)) return;

	// Goal. original: only one goal or gold key per mission, the other ones were deleted here
	if (index == 0)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_GOAL;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x1D;
	}

	// Yellow, orange, blue and green Blupi (start positions)
	// not in the original: from DESIGN_BLUPI5 on, the other colors. Without a place in the level, they begin next to these.
	// In a level that is not for battles, all but the first one are start places for co-op.
	if (((index >= 1 && index <= 4) || (index >= DESIGN_BLUPI5 && index < DESIGN_BLUPI5 + NBTEAM - MAXTEAM)) && !m_bBuildBattle)
	{
		if (!bMix) return;
		PlaceStart((index >= DESIGN_BLUPI5) ? index - DESIGN_BLUPI5 + MAXTEAM : index - 1, POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6), fwKeys & MK_CONTROL);
	}
	else if ((index >= 1 && index <= 4) || (index >= DESIGN_BLUPI5 && index < DESIGN_BLUPI5 + NBTEAM - MAXTEAM))
	{
		int team;
		POINT pos;

		if (!bMix) return;

		team = (index >= DESIGN_BLUPI5) ? index - DESIGN_BLUPI5 + MAXTEAM : index - 1;
		if (fwKeys & MK_CONTROL) team = 0; // original: also in the levels of the player, see PlaceStart

		pos = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 6);
		if (pos.x == m_blupiStartPos[team].x && pos.y == m_blupiStartPos[team].y && (team < MAXTEAM || m_startTeams & 1 << team))
		{
			// same cel again: turn Blupi around
			if (g_bBuildKeep) return;
			if (m_blupiStartDir[team] == DIR_LEFT) m_blupiStartDir[team] = DIR_RIGHT;
			else m_blupiStartDir[team] = DIR_LEFT;
		}
		else
		{
			m_blupiStartPos[team] = pos;
			if (team >= MAXTEAM && !(m_startTeams & 1 << team))
			{
				m_blupiStartDir[team] = DIR_RIGHT;
				m_startTeams |= 1 << team;
			}
		}

		if (fwKeys & MK_CONTROL)
		{
			for (i = 1; i < MAXTEAM; i++)
			{
				m_blupiStartPos[i] = m_blupiStartPos[0];
				m_blupiStartDir[i] = m_blupiStartDir[0];
			}
			m_startTeams = 0; // not in the original: all begin there
		}
	}

	// Door
	if (index == 5) PlaceDecor(pIcon, table_367c0, &m_lastDecorIndexes[90], fwKeys, bMix, FALSE);

	// Level start
	if (index == 6) PlaceDecor(pIcon, table_36760, &m_lastDecorIndexes[91], fwKeys, bMix, FALSE);

	// Key
	if (index == 7)
	{
		MoveObjectDelete(cel);
		mobId = MoveObjectFree();
		if (mobId == -1) return;
		pMob = &m_moveObject[mobId];
		pMob->type = TYPE_CLE;
		pMob->stepAdvance = 1;
		pMob->stepRecede = 1;
		pMob->timeStopStart = 0;
		pMob->timeStopEnd = 0;
		pMob->posStart = POINT(cel.x * DIMOBJX + 2, cel.y * DIMOBJY + 4);
		pMob->posEnd = pMob->posStart;
		pMob->posCurrent = pMob->posStart;
		pMob->step = STEP_STOPSTART;
		pMob->time = 0;
		pMob->phase = 0;
		pMob->channel = CHELEMENT;
		pMob->icon = 0x7D;
	}

	AdaptBorder(cel);
}

char* CDecor::GetMissionTitle()
{
	return m_missionTitle;
}

void CDecor::SetMissionTitle(char *str)
{
	strcpy(m_missionTitle, str);
}
