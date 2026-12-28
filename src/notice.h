// notice.h
//
#ifndef NOTICE_H
#define NOTICE_H

#include <windows.h>
#include "coop.h"

class CPixmap;

// Not in the original: what appears above a level for a while in a game with others, and fades out. At the
// bottom right, who has taken a chest or a key. Above the head of a player, what he has said. In the middle, who has
// come into a game that was already running, and how the last level was. On the title page, that there is a newer version.

enum // NoticeTake
{
	NOTICE_CHEST,
	NOTICE_KEY,						// red, green, blue, and the others: see KeyGetRank
	NOTICE_MAX = NOTICE_KEY + 6
};

extern void		NoticeReset(BOOL bSaid);			// a level begins. bSaid: what was said is over, too
extern void		NoticeTake(int player, int what, int step);
extern void		NoticeSay(int player, const char* pText);

extern void		NoticeJoin(int player, BOOL bWatch);

extern void		NoticeResult(const CoopResult* pResult, const char* pTitle);	// pTitle: the name of the level
extern void		NoticeDrawResult(CPixmap* pPixmap, BOOL bLobby);
extern BOOL		NoticeIsOnResult(POINT pos);		// only in the lobby
extern BOOL		NoticeCloseResult();				// was it there?

extern void		NoticeDraw(CPixmap* pPixmap);
extern void		NoticeDrawJoin(CPixmap* pPixmap);
extern RECT		NoticeGetRect();					// where the lines about chests and keys are, or empty

extern BOOL		NoticeGetBubble(int player, POINT* pDim);	// has he said something?
extern int		NoticeMoveBubble(int player, int shift);	// how far it is moved now, on its way to shift
extern void		NoticeDrawBubble(CPixmap* pPixmap, int player, RECT rect, POINT tip);

extern void		NoticeDrawUpdate(CPixmap* pPixmap, const char* pVersion, POINT tip);	// NULL: no newer version
extern BOOL		NoticeIsOnUpdate(POINT pos);

#endif
