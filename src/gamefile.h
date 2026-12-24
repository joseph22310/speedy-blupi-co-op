// GameFile.h
//
// Not in the original. The files of the two games are not part of this program. This part checks
// which ones are missing in the folder of the game, finds them in a disc image, in a download of
// blupi.org or in the folder of an installed game, and copies them.

#pragma once

#define SETUP_GAMES		2		// GAME_FIRST and GAME_SECOND, see game.h

enum SETUPERR
{
	SETUP_OK = 0,
	SETUP_NOREAD,		// can't be opened or read
	SETUP_NOGAME,		// something else
	SETUP_ARCHIVE,		// packed in a way which can't be read here
	SETUP_DAMAGED,
	SETUP_MEMORY,
	SETUP_WRITE,		// can't write the files
	SETUP_SPACE,		// disc full
	SETUP_CANCEL
};

struct SetupProgress	// read by the window while another thread works
{
	volatile LONG	done, total;	// in KB
	volatile LONG	bCancel;
};

struct ImageFile		// a file of a disc image
{
	char	name[40];	// lower case, "english\\sound\\sound000.blp"
	DWORD	block, size;
};

struct Packed;			// a disc image in a 7z file

class CGameSource
{
public:
	CGameSource();
	~CGameSource();

	int		Open(const WCHAR *path);		// file or folder: SETUPERR
	int		Look(int game, char *pMissing = NULL);	// number of the files of this game which it hasn't
	int		GetGame();						// game which it has, or most of it (-1 = none)
	int		Copy(int game, SetupProgress &progress);	// the missing files
	const WCHAR* GetPath()  { return m_path; }

protected:
	int		OpenImage();
	int		ReadImage();
	int		Unpack(DWORD max, SetupProgress *pProgress);
	int		AddDir(DWORD block, DWORD size, const char *pPrefix, int level);
	BOOL	Read(DWORD block, DWORD pos, void *pData, DWORD size);
	BOOL	Find(int game, const char *pFolder, const char *pName, ImageFile &file, WCHAR *path);
	int		CopyOne(const ImageFile &file, const WCHAR *path, const char *pDest, SetupProgress &progress);

protected:
	WCHAR		m_path[MAX_PATH * 2];
	BOOL		m_bFolder;
	HANDLE		m_hFile;
	DWORD		m_sector, m_header;			// 2048 and 0, or a copy with all the bytes of the disc
	Packed*		m_pPacked;
	BYTE*		m_pImage;					// unpacked image, or the start of it
	DWORD		m_imageSize;
	ImageFile*	m_pFiles;
	int			m_nbFiles, m_maxFiles;
};

int  GameFilesMissing(int game, char *pMissing = NULL);	// in the folder of the game
int  GameFilesTotal(int game);
void FindGameSources(const WCHAR *folder, CGameSource *pSource[SETUP_GAMES], const BOOL bNeed[SETUP_GAMES]);
