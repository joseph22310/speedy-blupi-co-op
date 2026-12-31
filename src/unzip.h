// Unzip.h

#ifndef UNZIP_H
#define UNZIP_H

#include <windows.h>
#include <stdio.h>

// Not in the original: reads the files in a zip file, to import levels from it. See evimport.cpp.

typedef struct
{
	WCHAR	name[MAX_PATH];		// with its folders
	DWORD	offset;
	DWORD	packed;				// size in the zip file
	DWORD	size;
	DWORD	crc;
	WORD	method;
	WORD	flags;
}
ZipEntry;

extern int		ZipCount(FILE* pFile, BOOL (*pUse)(const ZipEntry* pEntry, void* pData), void* pData);
extern BYTE*	ZipRead(FILE* pFile, const ZipEntry* pEntry, DWORD max);
extern DWORD	GetZipCrc(const BYTE* pData, DWORD size);
extern BOOL		Inflate(const BYTE* pIn, DWORD packed, BYTE* pOut, DWORD size);	// FALSE if there isn't exactly so much in it
extern BYTE*	Deflate(const BYTE* pIn, DWORD size, DWORD* pSize, BOOL bLast = TRUE);	// deflate.cpp: the other direction. Free it

#endif
