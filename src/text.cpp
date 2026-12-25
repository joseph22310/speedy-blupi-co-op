// Text.cpp

//#include <windows.h>
//#include <stdlib.h>
//#include <stdio.h>
#include "def.h"
#include "pixmap.h"
#include "text.h"
#include "texttables.h"

/////////////////////////////////////////////////////////////////////////////

// Retourne la longueur d'un caractère.

// original: 0x42b170 (the width is that of the picture used for the letter)

int GetCharWidth(char c, int font)
{
	int		rank = table_char[(unsigned char)c * 6];

	static unsigned char table_width[128] =
	{
		9,10,10,10,10,10,10,10,10,10,10,10,10,10,10,8,
		9,9,8,8,8,8,5,5,8,8,8,9,8,8,10,10,
		5,6,9,13,11,12,12,6,6,6,12,12,5,9,6,9,
		8,8,9,9,8,9,8,8,9,9,6,6,8,9,8,11,
		12,8,9,9,9,8,8,8,9,4,8,9,8,10,9,9,
		8,9,8,9,10,8,9,11,9,8,10,7,10,7,13,13,
		9,9,8,8,8,8,6,8,8,4,6,8,4,12,8,8,
		8,8,7,6,7,8,8,10,8,8,7,6,2,6,10,0,
	};

	static unsigned char table_width_little[128] =
	{
		6,6,6,6,6,6,6,6,6,6,6,6,5,6,6,7,
		6,6,6,6,6,6,3,3,6,6,6,6,6,6,5,5,
		3,3,5,8,5,11,9,3,4,4,6,6,3,4,3,6,
		5,5,5,5,5,5,5,5,5,5,3,3,7,6,7,6,
		9,8,6,7,7,5,5,8,7,2,4,7,5,10,7,8,
		6,8,7,6,6,6,8,12,7,6,6,3,5,3,6,8,
		4,6,6,6,6,6,4,6,6,2,3,5,2,10,6,6,
		6,6,3,5,3,6,6,8,6,6,5,4,6,4,7,0,
	};

	if ( font == FONTLITTLE )
	{
		return table_width_little[rank];
	}
	else
	{
		return table_width[rank]-1;
	}
}

void DrawText(CPixmap* pPixmap, POINT pos, char *pText, int font)
{
	char c;

	c = *pText;
	while (c != '\0') {
		pText ++;
		DrawChar(pPixmap, &pos, c, font);
		c = *pText;
	}
}

void DrawTextLeft(CPixmap* pPixmap, POINT pos, char *pText, int font)
{
	DrawText(pPixmap, pos, pText, font);
}


void DrawChar(CPixmap* pPixmap, POINT* pos, char c, int font)
{
	POINT pos0;
	POINT pos1;
	unsigned index;

	index = (unsigned char)c; // original: 0x42b210
	pos0.y = table_char[index * 6 + 2] + pos->y;
	pos0.x = table_char[index * 6 + 1] + pos->x;
	DrawCharSingle(pPixmap, pos0, table_char[index * 6], font);
	if (table_char[index * 6 + 3] != -1)
	{
		pos1.x = table_char[index * 6 + 4] + pos->x;
		pos1.y = table_char[index * 6 + 5] + pos->y;
		DrawCharSingle(pPixmap, pos1, table_char[index * 6 + 3], font);
	}
	pos->x += GetCharWidth(c, font);
}

void DrawCharSingle(CPixmap* pPixmap, POINT pos, int rank, int font)
{
	if (font == FONTLITTLE)
	{
		pPixmap->DrawIcon(-1, CHLITTLE, rank, pos, 0, FALSE);
		return;
	}
	pPixmap->DrawIcon(-1, CHTEXT, (int)(rank + font * 128), pos, 0, FALSE);
}

// Affiche un texte centré pouvant éventuellement
// contenir plusieurs lignes séparées par des '\n'.

void DrawTextCenter(CPixmap *pPixmap, POINT pos, char *pText, int font)
{
	char		text[100];
	char*		pDest;
	int			itl;
	POINT		start;

	if ( font == FONTLITTLE )  itl = DIMLITTLEY;
	else                       itl = DIMTEXTY;

	while ( *pText != 0 )
	{
		pDest = text;
		while ( *pText != 0 && *pText != '\r' && *pText != '\n' )
		{
			*pDest++ = *pText++;
		}
		*pDest = 0;
		if ( *pText == '\r' )  pText ++;  // saute '\r'
		if ( *pText == '\n' )  pText ++;  // saute '\n'

		pDest = text;
		start.x = pos.x - GetTextWidth(pDest)/2;
		start.y = pos.y;
		DrawText(pPixmap, start, pDest, font);

		if ( pDest[0] == 0 )  // ligne vide ?
		{
			pos.y += itl/2;  // descend de 1/2 ligne
		}
		else
		{
			pos.y += itl;  // passe à la ligne suivante
		}
	}
}

// Retourne la hauteur d'un texte.

int GetTextHeight(char *pText, int font, int part)
{
	char		text[100];
	char*		pDest;
	int			itl;
	int			h=0;

	if ( font == FONTLITTLE )  itl = DIMLITTLEY;
	else                       itl = DIMTEXTY;

	while ( *pText != 0 )
	{
		pDest = text;
		while ( *pText != 0 && *pText != '\r' && *pText != '\n' )
		{
			*pDest++ = *pText++;
		}
		*pDest = 0;
		if ( *pText == '\r' )  pText ++;  // saute '\r'
		if ( *pText == '\n' )  pText ++;  // saute '\n'

		pDest = text;
		if ( text[0] != 0 && text[1] == '|' )  // commence par "n|" ?
		{
			if ( part != -1 && part != text[0]-'0' )  continue;
			pDest += 2;  // saute "n|"
		}
		else
		{
			if ( part != -1 )  continue;
		}

		if ( pDest[0] == 0 )  // ligne vide ?
		{
			h += itl/2;  // descend de 1/2 ligne
		}
		else
		{
			h += itl;  // passe à la ligne suivante
		}
	}

	return h;
}

// Retourne la longueur d'un texte.

int GetTextWidth(char *pText, int font)
{
	int		width = 0;

	while ( *pText != 0 )
	{
		width += GetCharWidth(*pText++, font);
	}

	return width;
}

// Not in the original: takes the next line of a long message, if possible until a space. Returns what remains.

const char* GetTextLine(const char* pText, char* pLine, int width, int font)
{
	int		len, space;

	for (len = 0, space = 0; pText[len] != 0 && len < 99; len++)
	{
		pLine[len] = pText[len];
		pLine[len + 1] = 0;
		if (len > 0 && GetTextWidth(pLine, font) > width) break;
		if (pText[len] == ' ') space = len;
	}
	if (pText[len] != 0 && space > len / 2) len = space;
	pLine[len] = 0;
	pText += len;
	while (*pText == ' ') pText++;
	return pText;
}
