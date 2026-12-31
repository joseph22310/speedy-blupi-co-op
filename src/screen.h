// screen.h
//
#ifndef SCREEN_H
#define SCREEN_H

#include <windows.h>

#include "fine.h"

class CSurface;

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;
struct ID3D11Texture2D;
struct ID3D11ShaderResourceView;
struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11SamplerState;
struct ID3D11Buffer;
struct ID3D11BlendState;

// A texture with a picture. The new pixels go to it through some others, which are always the same.

#define NBSTAGING	3

typedef struct
{
	POINT						dim;
	ID3D11Texture2D*			pTexture;
	ID3D11ShaderResourceView*	pView;
	ID3D11Texture2D*			pStaging[NBSTAGING];
	int							nbStaging;
	int							staging;		// this one is next
}
ScreenTexture;

// Not in the original: shows the picture of the game in the window, as large as possible.
// It uses Direct3D 11, or GDI if there is no Direct3D. The counters of a wide view are a second
// picture above the first one, and the mouse of the editor is a third one.

class CScreen
{
public:
	CScreen();
	~CScreen();

	void	Create(HWND hWnd, POINT dim);
	void	SetDim(POINT dim);
	void	SetMouse(CSurface* pMouse, RECT rect);
	BOOL	Display(CSurface* pPicture, RECT rect, CSurface* pHud);
	BOOL	WaitTurn();
	void	SetFilm(BOOL bFilm);

protected:
	BOOL	CreateDevice();
	void	ReleaseDevice();
	BOOL	CreateShow(POINT dim);
	void	ReleaseShow();
	void	SetLatency();
	BOOL	CreateTexture(ScreenTexture* pTexture, POINT dim, BOOL bAlpha);
	void	ReleaseTexture(ScreenTexture* pTexture);
	BOOL	UpdateTexture(ScreenTexture* pTexture, CSurface* pPicture, RECT rect, BOOL bAlpha);
	BOOL	CreateTarget(POINT dim);
	RECT	FitMouse(RECT picture);
	CSurface* Halve(CSurface* pPicture, RECT* pRect, POINT dim);
	void	DrawTexture(const ScreenTexture& texture, RECT dest);
	BOOL	DisplayDirect3D(CSurface* pPicture, RECT rect, CSurface* pHud, POINT dim);
	BOOL	DisplayGDI(CSurface* pPicture, CSurface* pHud, POINT dim);
	CSurface* Mix(CSurface* pPicture, CSurface* pHud, POINT dim);

protected:
	HWND						m_hWnd;
	HWND						m_hWndShow;		// the pictures of Direct3D are shown here, in m_hWnd. NULL: directly in m_hWnd
	BOOL						m_bShow;		// it is visible
	BOOL						m_bFilm;		// a film is shown
	HANDLE						m_hTurn;		// the screen can take the next picture, or NULL
	BOOL						m_bTurn;		// WaitTurn has waited for it
	BOOL						m_bNoTurn;		// it has waited in vain
	int							m_latency;		// so many pictures may wait for the screen
	HMONITOR					m_hMonitor;		// which screen that is for
	int							m_nbFast;		// so many pictures were taken without waiting
	LONGLONG					m_timeTurn;		// when WaitTurn was ready
	POINT						m_dim;			// size of the picture
	POINT						m_dimTarget;	// size of the window
	BOOL						m_bUpdateAll;	// the texture is empty

	HMODULE						m_hD3D11;
	ID3D11Device*				m_pDevice;
	ID3D11DeviceContext*		m_pContext;
	IDXGISwapChain*				m_pSwapChain;
	ID3D11RenderTargetView*		m_pTarget;
	ScreenTexture				m_picture;
	ScreenTexture				m_hud;
	ScreenTexture				m_mouse;
	ScreenTexture				m_fine[NBFINE];		// between the first two: what is drawn with the pixels of the screen
	POINT						m_dimFine[NBFINE];	// so much of each one has been used the last time
	CSurface*					m_pHalf;		// the picture with half its size, or NULL
	CSurface*					m_pMouse;		// the mouse above both pictures, or NULL
	RECT						m_rectMouse;	// where it is in the first one
	POINT						m_dimPicture;	// size of this one
	ID3D11BlendState*			m_pBlend;
	ID3D11VertexShader*			m_pVertexShader;
	ID3D11PixelShader*			m_pPixelShader;
	ID3D11SamplerState*			m_pSampler;
	ID3D11Buffer*				m_pConstants;
};

// Conversions between the client area of the window and the picture of the game.

extern POINT	ClientToPicture(POINT pos);
extern POINT	PictureToClient(POINT pos);
extern RECT		GetPictureRect();
extern POINT	GetWindowDim();
extern void		SetPictureRect(POINT dimWindow, RECT rect, RECT rectHud);
extern BOOL		IsInPicture(POINT pos);

// The window.

extern void		InitWindowDpi();
extern HWND		CreateGameWindow(HINSTANCE hInstance, const char* pName, const char* pTitle);
extern void		SetWindowFullScreen(HWND hWnd, BOOL bFullScreen);
extern BOOL		WaitScreen();
extern double	GetScreenRate();

#endif
