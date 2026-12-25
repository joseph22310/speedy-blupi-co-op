// notice.h
//
#ifndef NOTICE_H
#define NOTICE_H

#include <windows.h>

class CPixmap;

// Not in the original: what appears above a level for a while in a game with others, and fades out. At the
// bottom right, who has taken a chest. Above the head of a player, what he has said.

extern void		NoticeReset(BOOL bSaid);			// a level begins. bSaid: what was said is over, too
extern void		NoticeChest(int player, int step);
extern void		NoticeSay(int player, const char* pText);

extern void		NoticeDraw(CPixmap* pPixmap);
extern RECT		NoticeGetRect();					// where the chests are, or empty

extern BOOL		NoticeGetBubble(int player, POINT* pDim);	// has he said something?
extern int		NoticeMoveBubble(int player, int shift);	// how far it is moved now, on its way to shift
extern void		NoticeDrawBubble(CPixmap* pPixmap, int player, RECT rect, POINT tip);

#endif
