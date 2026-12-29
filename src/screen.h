// screen.h
//
#ifndef SCREEN_H
#define SCREEN_H

#include <windows.h>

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

protected:
	BOOL	CreateDevice();
	void	ReleaseDevice();
	BOOL	CreateTexture(POINT dim, BOOL bAlpha, ID3D11Texture2D** ppTexture, ID3D11ShaderResourceView** ppView);
	BOOL	CreateTarget(POINT dim);
	BOOL	UpdateLayer(CSurface* pLayer, ID3D11Texture2D** ppTexture, ID3D11ShaderResourceView** ppView, POINT* pDim);
	RECT	FitMouse(RECT picture);
	BOOL	UpdatePicture(CSurface* pPicture, RECT rect);
	void	ReleasePicture();
	CSurface* Halve(CSurface* pPicture, RECT* pRect, POINT dim);
	void	DrawTexture(ID3D11ShaderResourceView* pView, POINT dim, RECT dest);
	BOOL	DisplayDirect3D(CSurface* pPicture, RECT rect, CSurface* pHud, POINT dim);
	BOOL	DisplayGDI(CSurface* pPicture, CSurface* pHud, POINT dim);
	CSurface* Mix(CSurface* pPicture, CSurface* pHud, POINT dim);

protected:
	HWND						m_hWnd;
	POINT						m_dim;			// size of the picture
	POINT						m_dimTarget;	// size of the window
	BOOL						m_bUpdateAll;	// the texture is empty

	HMODULE						m_hD3D11;
	ID3D11Device*				m_pDevice;
	ID3D11DeviceContext*		m_pContext;
	IDXGISwapChain*				m_pSwapChain;
	ID3D11RenderTargetView*		m_pTarget;
	ID3D11Texture2D*			m_pTexture;
	ID3D11ShaderResourceView*	m_pTextureView;
	POINT						m_dimTexture;	// size of m_pTexture
	ID3D11Texture2D*			m_pStaging[2];	// a large picture goes to m_pTexture through one of them
	int							m_staging;		// this one is next
	CSurface*					m_pHalf;		// the picture with half its size, or NULL
	ID3D11Texture2D*			m_pTextureHud;
	ID3D11ShaderResourceView*	m_pTextureHudView;
	POINT						m_dimHud;		// size of m_pTextureHud
	CSurface*					m_pMouse;		// the mouse above both pictures, or NULL
	RECT						m_rectMouse;	// where it is in the first one
	POINT						m_dimPicture;	// size of this one
	ID3D11Texture2D*			m_pTextureMouse;
	ID3D11ShaderResourceView*	m_pTextureMouseView;
	POINT						m_dimMouse;		// size of m_pTextureMouse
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
