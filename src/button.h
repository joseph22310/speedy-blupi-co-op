#ifndef BUTTON_H
#define BUTTON_H

#include <windows.h>

#include "decor.h"
#include "pixmap.h"
#include "sound.h"

// Not in the original: from this number on, an icon of a menu is one of CHCOLOR (colors.h).

#define MENU_COLOR		1000
#define MENU_CUSTOM		2000	// and one of CHCUSTOMMENU (custom.h)

class CButton
{
public:
	CButton();
	~CButton();

	BOOL	Create(HWND hWnd, CPixmap *pPixmap, CSound *pSound,
				   POINT pos, int type, BOOL bMinimizeRedraw, UINT message);
	void	SetIconMenu(int* pIcons, int nbIcons);
	void	SetToolTips(int* pToolTips, int nbTooltips);
	void	Draw();
	void	Redraw();

	void	SetPos(POINT pos);
	void	SetRows(const int* pRows, const int* pHeads, int nb);	// not in the original, like the next three
	RECT	GetRowsRect();
	POINT	GetRowsPos(int menu);
	void	DrawRows();
	void	DrawMenuIcon(int icon, POINT pos);	// not in the original

	int		GetState();
	void	SetState(int state);

	int		GetMenu();
	void	SetMenu(int menu);
	int		GetNbMenu();			// not in the original, like the next ones
	int		GetIcon(int menu);
	int		GetTip(int menu);

	BOOL	GetEnable();
	void	SetEnable(BOOL bEnable);

	BOOL	GetDemo();
	void	SetDemo(BOOL bDemo);

	BOOL	GetHide();
	void	SetHide(BOOL bHide);

	BOOL	TreatEvent(UINT message, WPARAM wParam, LPARAM lParam);
	BOOL	MouseOnButton(POINT pos);
	int		GetToolTips(POINT pos);

	
protected:
	BOOL	Detect(POINT pos);
	BOOL	MouseDown(POINT pos);
	BOOL	MouseMove(POINT pos);
	BOOL	MouseUp(POINT pos);

protected:
	HWND		m_hWnd;
	CPixmap*	m_pPixmap;
	CDecor*		m_pDecor;
	CSound*		m_pSound;
	int			m_type;			// type de bouton
	BOOL		m_bEnable;		// TRUE si bouton actif
	BOOL		m_bDemo;
	BOOL		m_bHide;		// TRUE si bouton caché
	UINT		m_message;		// message envoyé si bouton actionné
	POINT		m_pos;			// coin sup/gauche
	POINT		m_dim;			// dimensions
	int			m_state;		
	int			m_mouseState;	
	int			m_iconMenu[20];	// icônes du sous-menu
	int			m_toolTips[20];	// info-bulles
	int			m_nbMenu;		// nb de case du sous-menu
	int			m_nbToolTips;	// nb d'info-bulles
	int			m_selMenu;	
	BOOL		m_bMousePress;	// TRUE -> bouton souris pressé
	BOOL		m_bMinimizeRedraw;
	BOOL		m_bRedraw;		
	int			m_nbRow;		// not in the original, like the next two: a menu with several rows
	int			m_row[4];		// so many items are in each one
	int			m_head[4];		// its title
};

#endif