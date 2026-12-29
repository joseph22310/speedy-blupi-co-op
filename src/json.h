// Json.h
//

#ifndef JSON_H
#define JSON_H

#include <string>
#include <vector>

// Not in the original: JSON, as the AI helper gets and sends it (aihelp.h). The texts are UTF-8 there. JsonAnsi and JsonUtf8
// change them from and to the letters that the game knows.

enum { JSON_NONE, JSON_NULL, JSON_BOOL, JSON_NUMBER, JSON_TEXT, JSON_LIST, JSON_OBJECT };

struct Json
{
	int						kind = JSON_NONE;	// JSON_NONE: there is no such value
	double					number = 0;			// also TRUE and FALSE
	std::string				text;
	std::vector<Json>		item;				// of a list, or of an object
	std::vector<std::string>	name;			// of an object: one for each item

	const Json&	Get(const char* pName) const;	// a part of an object, or one with JSON_NONE
	BOOL		Has(const char* pName) const;
	BOOL		IsText() const		{ return kind == JSON_TEXT; }
	BOOL		IsNumber() const	{ return kind == JSON_NUMBER; }
	BOOL		IsList() const		{ return kind == JSON_LIST; }
	BOOL		IsObject() const	{ return kind == JSON_OBJECT; }
};

extern BOOL			JsonRead(const char* pText, int size, Json* pJson);		// FALSE: it isn't JSON
extern std::string	JsonText(const std::string& text);						// with the quotation marks
extern std::string	JsonWrite(const Json& json);
extern std::string	JsonAnsi(const std::string& text);
extern std::string	JsonUtf8(const char* pText);

#endif
