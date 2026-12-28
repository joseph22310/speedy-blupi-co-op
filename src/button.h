#ifndef BUTTON_H
#define BUTTON_H

#include <windows.h>

#include "decor.h"
#include "pixmap.h"
#include "sound.h"

// Not in the original: from this number on, an icon of a menu is one of CHCOLOR (colors.h).

#define MAXBUTTONMENU	40		// original: 20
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
	void	SetGroup(int icon, int tip);	// not in the original: a group of items of the editor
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
	int			m_iconMenu[MAXBUTTONMENU];	// icônes du sous-menu
	int			m_toolTips[MAXBUTTONMENU];	// info-bulles
	int			m_nbMenu;		// nb de case du sous-menu
	int			m_nbToolTips;	// nb d'info-bulles
	int			m_selMenu;	
	BOOL		m_bMousePress;	// TRUE -> bouton souris pressé
	BOOL		m_bMinimizeRedraw;
	BOOL		m_bRedraw;		
	int			m_groupIcon;	// not in the original, like the next one: see SetGroup
	int			m_groupTip;		// 0: it isn't one
};

#endif