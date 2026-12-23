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

// Not in the original: shows the picture of the game in the window, as large as possible.
// It uses Direct3D 11, or GDI if there is no Direct3D.

class CScreen
{
public:
	CScreen();
	~CScreen();

	void	Create(HWND hWnd, POINT dim);
	BOOL	Display(CSurface* pPicture, RECT rect);

protected:
	BOOL	CreateDevice();
	void	ReleaseDevice();
	BOOL	CreateTarget(POINT dim);
	BOOL	DisplayDirect3D(CSurface* pPicture, RECT rect, POINT dim);
	BOOL	DisplayGDI(CSurface* pPicture, POINT dim);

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
	ID3D11VertexShader*			m_pVertexShader;
	ID3D11PixelShader*			m_pPixelShader;
	ID3D11SamplerState*			m_pSampler;
	ID3D11Buffer*				m_pConstants;
};

// Conversions between the client area of the window and the picture of the game.

extern POINT	ClientToPicture(POINT pos);
extern POINT	PictureToClient(POINT pos);
extern RECT		GetPictureRect();
extern BOOL		IsInPicture(POINT pos);

// The window.

extern void		InitWindowDpi();
extern HWND		CreateGameWindow(HINSTANCE hInstance, const char* pName, const char* pTitle);
extern void		SetWindowFullScreen(HWND hWnd, BOOL bFullScreen);

#endif
