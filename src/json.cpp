// Json.cpp
//

#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "json.h"

// Not in the original, see json.h.

#define MAXDEEP		64		// lists in lists...
#define LETTERS		1252	// what the fonts of the game have

static const Json	g_none;

const Json& Json::Get(const char* pName) const
{
	size_t	i;

	if (kind != JSON_OBJECT) return g_none;
	for (i = 0; i < name.size(); i++)
	{
		if (name[i] == pName) return item[i];
	}
	return g_none;
}

BOOL Json::Has(const char* pName) const
{
	int		is = Get(pName).kind;

	return is != JSON_NONE && is != JSON_NULL;
}

/////////////////////////////////////////////////////////////////////////////
// Reading

struct Reader
{
	const char*	p;
	const char*	pEnd;

	void	Skip();
	BOOL	Is(const char* pWord);
	BOOL	Text(std::string* pText);
	BOOL	Number(double* pNumber);
	BOOL	Value(Json* pJson, int deep);
};

void Reader::Skip()
{
	while (p < pEnd && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
}

BOOL Reader::Is(const char* pWord)
{
	int		size = strlen(pWord);

	if (pEnd - p < size || memcmp(p, pWord, size) != 0) return FALSE;
	p += size;
	return TRUE;
}

static BOOL ReadHex(const char* p, const char* pEnd, unsigned* pValue)
{
	int		i;
	char	c;

	if (pEnd - p < 4) return FALSE;
	for (i = 0, *pValue = 0; i < 4; i++)
	{
		c = p[i];
		if (c >= '0' && c <= '9') *pValue = *pValue * 16 + c - '0';
		else if (c >= 'a' && c <= 'f') *pValue = *pValue * 16 + c - 'a' + 10;
		else if (c >= 'A' && c <= 'F') *pValue = *pValue * 16 + c - 'A' + 10;
		else return FALSE;
	}
	return TRUE;
}

static void PutLetter(std::string* pText, unsigned c)
{
	if (c < 0x80) *pText += (char)c;
	else if (c < 0x800)
	{
		*pText += (char)(0xC0 | c >> 6);
		*pText += (char)(0x80 | (c & 0x3F));
	}
	else if (c < 0x10000)
	{
		*pText += (char)(0xE0 | c >> 12);
		*pText += (char)(0x80 | (c >> 6 & 0x3F));
		*pText += (char)(0x80 | (c & 0x3F));
	}
	else
	{
		*pText += (char)(0xF0 | c >> 18);
		*pText += (char)(0x80 | (c >> 12 & 0x3F));
		*pText += (char)(0x80 | (c >> 6 & 0x3F));
		*pText += (char)(0x80 | (c & 0x3F));
	}
}

BOOL Reader::Text(std::string* pText)
{
	static const char	from[] = "\"\\/bfnrt", to[] = "\"\\/\b\f\n\r\t";
	const char*	pFound;
	unsigned	c, low;

	if (p >= pEnd || *p != '"') return FALSE;
	pText->clear();
	for (p++; p < pEnd && *p != '"'; p++)
	{
		if ((BYTE)*p < ' ') return FALSE;
		if (*p != '\\')
		{
			*pText += *p;
			continue;
		}
		if (++p >= pEnd || *p == 0) return FALSE;
		pFound = strchr(from, *p);
		if (pFound != NULL)
		{
			*pText += to[pFound - from];
			continue;
		}
		if (*p != 'u' || !ReadHex(p + 1, pEnd, &c)) return FALSE;
		p += 4;
		if (c >= 0xD800 && c < 0xDC00 && pEnd - p > 6 && p[1] == '\\' && p[2] == 'u' && ReadHex(p + 3, pEnd, &low) && low >= 0xDC00 && low < 0xE000)
		{
			c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
			p += 6;
		}
		if (c >= 0xD800 && c < 0xE000) c = '?';		// only a half of a letter
		PutLetter(pText, c);
	}
	if (p >= pEnd) return FALSE;
	p++;
	return TRUE;
}

BOOL Reader::Number(double* pNumber)
{
	char	text[64];
	int		size = 0;
	char*	pStop;

	while (p + size < pEnd && size < (int)sizeof(text) - 1 && p[size] != 0 && strchr("+-0123456789.eE", p[size]) != NULL) size++;
	if (size == 0) return FALSE;
	memcpy(text, p, size);
	text[size] = 0;
	*pNumber = strtod(text, &pStop);
	if (*pStop != 0 || !isfinite(*pNumber)) return FALSE;
	p += size;
	return TRUE;
}

BOOL Reader::Value(Json* pJson, int deep)
{
	std::string	name;
	char		end;

	Skip();
	if (p >= pEnd || deep > MAXDEEP) return FALSE;
	if (*p == '"')
	{
		pJson->kind = JSON_TEXT;
		return Text(&pJson->text);
	}
	if (*p == '{' || *p == '[')
	{
		pJson->kind = (*p == '{') ? JSON_OBJECT : JSON_LIST;
		end = (*p++ == '{') ? '}' : ']';
		Skip();
		if (p < pEnd && *p == end)
		{
			p++;
			return TRUE;
		}
		while (TRUE)
		{
			if (end == '}')
			{
				Skip();
				if (!Text(&name)) return FALSE;
				Skip();
				if (p >= pEnd || *p++ != ':') return FALSE;
				pJson->name.push_back(name);
			}
			pJson->item.push_back(Json());
			if (!Value(&pJson->item.back(), deep + 1)) return FALSE;
			Skip();
			if (p >= pEnd) return FALSE;
			if (*p == end)
			{
				p++;
				return TRUE;
			}
			if (*p++ != ',') return FALSE;
		}
	}
	if (Is("null"))
	{
		pJson->kind = JSON_NULL;
		return TRUE;
	}
	pJson->kind = JSON_BOOL;
	pJson->number = (*p == 't');
	if (Is("true") || Is("false")) return TRUE;
	pJson->kind = JSON_NUMBER;
	return Number(&pJson->number);
}

BOOL JsonRead(const char* pText, int size, Json* pJson)
{
	Reader	reader;

	*pJson = Json();
	reader.p    = pText;
	reader.pEnd = pText + size;
	if (!reader.Value(pJson, 0)) return FALSE;
	reader.Skip();
	return reader.p == reader.pEnd;
}

/////////////////////////////////////////////////////////////////////////////
// Writing

// How many bytes has the letter at p in UTF-8? 0: that isn't a letter.

static int GetLetterSize(const BYTE* p, size_t max)
{
	int		i, size = (p[0] < 0x80) ? 1 : (p[0] >= 0xC2 && p[0] < 0xE0) ? 2 : (p[0] >= 0xE0 && p[0] < 0xF0) ? 3 : (p[0] >= 0xF0 && p[0] < 0xF5) ? 4 : 0;

	if (size == 0 || (size_t)size > max) return 0;
	for (i = 1; i < size; i++) if ((p[i] & 0xC0) != 0x80) return 0;
	if ((p[0] == 0xE0 && p[1] < 0xA0) || (p[0] == 0xED && p[1] >= 0xA0)) return 0;		// too long, or half a letter of UTF-16
	if ((p[0] == 0xF0 && p[1] < 0x90) || (p[0] == 0xF4 && p[1] >= 0x90)) return 0;
	return size;
}

std::string JsonText(const std::string& text)
{
	std::string	out = "\"";
	char		code[8];
	size_t		i;
	int			size;

	for (i = 0; i < text.size(); i++)
	{
		if (text[i] == '"' || text[i] == '\\')
		{
			out += '\\';
			out += text[i];
		}
		else if (text[i] == '\n') out += "\\n";
		else if ((BYTE)text[i] < ' ' || text[i] == 0x7F)
		{
			sprintf(code, "\\u%04x", (BYTE)text[i]);
			out += code;
		}
		else
		{
			size = GetLetterSize((const BYTE*)text.data() + i, text.size() - i);
			if (size == 0) out += '?';
			else out.append(text, i, size);
			i += max(size, 1) - 1;
		}
	}
	return out + "\"";
}

std::string JsonWrite(const Json& json)
{
	std::string	out;
	char		number[40];
	size_t		i;

	switch (json.kind)
	{
	case JSON_BOOL:
		return (json.number != 0) ? "true" : "false";
	case JSON_NUMBER:
		sprintf(number, "%.17g", json.number);
		return number;
	case JSON_TEXT:
		return JsonText(json.text);
	case JSON_LIST:
	case JSON_OBJECT:
		out = (json.kind == JSON_LIST) ? "[" : "{";
		for (i = 0; i < json.item.size(); i++)
		{
			if (i > 0) out += ",";
			if (json.kind == JSON_OBJECT) out += JsonText(json.name[i]) + ":";
			out += JsonWrite(json.item[i]);
		}
		return out + ((json.kind == JSON_LIST) ? "]" : "}");
	}
	return "null";
}

/////////////////////////////////////////////////////////////////////////////
// Letters

static std::string Change(const std::string& text, UINT from, UINT to)
{
	std::vector<WCHAR>	wide(text.size() + 1);
	std::string			out;
	int					nb, size;

	if (text.empty()) return text;
	nb = MultiByteToWideChar(from, 0, text.c_str(), text.size(), &wide[0], wide.size());
	size = WideCharToMultiByte(to, 0, &wide[0], nb, NULL, 0, NULL, NULL);
	if (nb <= 0 || size <= 0) return "";
	out.resize(size);
	WideCharToMultiByte(to, 0, &wide[0], nb, &out[0], size, NULL, NULL);
	return out;
}

std::string JsonAnsi(const std::string& text)
{
	return Change(text, CP_UTF8, LETTERS);
}

std::string JsonUtf8(const char* pText)
{
	return Change(pText, LETTERS, CP_UTF8);
}
