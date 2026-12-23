// Screen.cpp
//

#include <windows.h>
#include <d3d11.h>
#include "def.h"
#include "surface.h"
#include "screen.h"
#include "misc.h"

#include "screen_vs.h"
#include "screen_ps.h"

#define RELEASE(p)	{ if ( (p) != NULL ) { (p)->Release(); (p) = NULL; } }

#define WINDOW_STYLE	(WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN)
#define FULL_STYLE		(WS_POPUP | WS_CLIPCHILDREN)

static HWND		g_hWndPicture = NULL;
static POINT	g_dimPicture = { LXIMAGE, LYIMAGE };

/////////////////////////////////////////////////////////////////////////////

// Returns where the picture is in the client area: as large as possible, in the middle.

static RECT FitPicture(POINT dim)
{
	RECT	rect;
	int		dx, dy;

	dx = dim.x;
	dy = MulDiv(dx, g_dimPicture.y, g_dimPicture.x);
	if ( dy > dim.y )
	{
		dy = dim.y;
		dx = MulDiv(dy, g_dimPicture.x, g_dimPicture.y);
	}
	if ( dx < 1 )  dx = 1;
	if ( dy < 1 )  dy = 1;

	rect.left   = (dim.x - dx) / 2;
	rect.top    = (dim.y - dy) / 2;
	rect.right  = rect.left + dx;
	rect.bottom = rect.top + dy;
	return rect;
}

RECT GetPictureRect()
{
	RECT	rect;
	POINT	dim = g_dimPicture;

	if ( g_hWndPicture != NULL && GetClientRect(g_hWndPicture, &rect) && rect.right > 0 && rect.bottom > 0 )
	{
		dim.x = rect.right;
		dim.y = rect.bottom;
	}
	return FitPicture(dim);
}

BOOL IsInPicture(POINT pos)
{
	RECT	rect = GetPictureRect();

	return PtInRect(&rect, pos);
}

// Beside the picture, the result is the nearest pixel of the picture.

POINT ClientToPicture(POINT pos)
{
	RECT	rect = GetPictureRect();

	pos.x = min(max(pos.x, rect.left), rect.right -1) - rect.left;
	pos.y = min(max(pos.y, rect.top ), rect.bottom-1) - rect.top;
	pos.x = (2*pos.x + 1) * g_dimPicture.x / (2*(rect.right - rect.left));
	pos.y = (2*pos.y + 1) * g_dimPicture.y / (2*(rect.bottom - rect.top));
	return pos;
}

POINT PictureToClient(POINT pos)
{
	RECT	rect = GetPictureRect();

	pos.x = rect.left + (2*pos.x + 1) * (rect.right - rect.left) / (2*g_dimPicture.x);
	pos.y = rect.top  + (2*pos.y + 1) * (rect.bottom - rect.top) / (2*g_dimPicture.y);
	return pos;
}

/////////////////////////////////////////////////////////////////////////////

// Asks Windows for the real pixels of the screen. Otherwise it enlarges the window itself on
// screens with a scale of more than 100%, and the picture is blurred.

void InitWindowDpi()
{
	typedef BOOL (WINAPI *SETCONTEXT)(HANDLE);
	typedef BOOL (WINAPI *SETAWARE)();
	HMODULE		hUser = GetModuleHandleA("user32.dll");
	SETCONTEXT	pSetContext = (SETCONTEXT)GetProcAddress(hUser, "SetProcessDpiAwarenessContext");
	SETAWARE	pSetAware   = (SETAWARE)GetProcAddress(hUser, "SetProcessDPIAware");

	if ( pSetContext != NULL && pSetContext((HANDLE)-4) )  return;  // per monitor, version 2
	if ( pSetAware != NULL )  pSetAware();
}

// Creates the window, in the middle of the main screen. The picture has its original size, or
// two or more times this size with a high resolution screen.

HWND CreateGameWindow(HINSTANCE hInstance, const char* pName, const char* pTitle)
{
	RECT	work, rect;
	HDC		hdc;
	int		scale, dx, dy;

	hdc = GetDC(NULL);
	scale = (GetDeviceCaps(hdc, LOGPIXELSY) + 95) / 96;
	ReleaseDC(NULL, hdc);

	SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
	for ( ; ; scale-- )
	{
		SetRect(&rect, 0, 0, LXIMAGE*scale, LYIMAGE*scale);
		AdjustWindowRect(&rect, WINDOW_STYLE, FALSE);
		dx = rect.right - rect.left;
		dy = rect.bottom - rect.top;
		if ( scale <= 1 || (dx <= work.right-work.left && dy <= work.bottom-work.top) )  break;
	}

	return CreateWindowA(pName, pTitle, WINDOW_STYLE,
						 work.left + (work.right-work.left-dx)/2,
						 work.top + max((work.bottom-work.top-dy)/2, 0),
						 dx, dy, HWND_DESKTOP, NULL, hInstance, NULL);
}

// Goes to or from the full screen. The resolution of the screen does not change.

void SetWindowFullScreen(HWND hWnd, BOOL bFullScreen)
{
	static WINDOWPLACEMENT	place = { 0 };
	MONITORINFO		info;
	DWORD			style = GetWindowLong(hWnd, GWL_STYLE);
	DWORD			keep = style & (WS_VISIBLE | WS_MINIMIZE);

	if ( bFullScreen )
	{
		info.cbSize = sizeof(info);
		GetMonitorInfo(MonitorFromWindow(hWnd, MONITOR_DEFAULTTOPRIMARY), &info);
		if ( style & WS_CAPTION )
		{
			place.length = sizeof(place);
			GetWindowPlacement(hWnd, &place);
		}
		SetWindowLong(hWnd, GWL_STYLE, FULL_STYLE | keep);
		SetWindowPos(hWnd, HWND_TOP, info.rcMonitor.left, info.rcMonitor.top,
					 info.rcMonitor.right - info.rcMonitor.left,
					 info.rcMonitor.bottom - info.rcMonitor.top,
					 SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
	}
	else
	{
		SetWindowLong(hWnd, GWL_STYLE, WINDOW_STYLE | keep);
		if ( place.length != 0 )
		{
			if ( !(style & WS_VISIBLE) )  place.showCmd = SW_HIDE;
			SetWindowPlacement(hWnd, &place);
		}
		SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
					 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
	}
}

/////////////////////////////////////////////////////////////////////////////

// Constructor.

CScreen::CScreen()
{
	m_hWnd = NULL;
	m_dim = g_dimPicture;
	m_dimTarget.x = m_dimTarget.y = 0;
	m_bUpdateAll = TRUE;
	m_hD3D11 = NULL;
	m_pDevice = NULL;
	m_pContext = NULL;
	m_pSwapChain = NULL;
	m_pTarget = NULL;
	m_pTexture = NULL;
	m_pTextureView = NULL;
	m_pVertexShader = NULL;
	m_pPixelShader = NULL;
	m_pSampler = NULL;
	m_pConstants = NULL;
}

// Destructor.

CScreen::~CScreen()
{
	ReleaseDevice();
	if ( m_hD3D11 != NULL )  FreeLibrary(m_hD3D11);
	if ( g_hWndPicture == m_hWnd )  g_hWndPicture = NULL;
}

// Prepares the display of pictures with the given size.

void CScreen::Create(HWND hWnd, POINT dim)
{
	m_hWnd = g_hWndPicture = hWnd;
	m_dim  = g_dimPicture  = dim;

	ReleaseDevice();
	if ( m_hD3D11 == NULL )  m_hD3D11 = LoadLibraryA("d3d11.dll");
	if ( !CreateDevice() )
	{
		OutputDebug("No Direct3D 11: using GDI\n");
		ReleaseDevice();
	}
}

// Creates everything that belongs to Direct3D.

BOOL CScreen::CreateDevice()
{
	static const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
	static const D3D_DRIVER_TYPE drivers[] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };
	PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN	pCreate;
	DXGI_SWAP_CHAIN_DESC	desc;
	D3D11_TEXTURE2D_DESC	texture;
	D3D11_SAMPLER_DESC		sampler;
	D3D11_BUFFER_DESC		buffer;
	IDXGIFactory*			pFactory;
	RECT					rect;
	int						i;

	if ( m_hD3D11 == NULL )  return FALSE;
	pCreate = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(m_hD3D11, "D3D11CreateDeviceAndSwapChain");
	if ( pCreate == NULL )  return FALSE;

	GetClientRect(m_hWnd, &rect);
	m_dimTarget.x = max(rect.right, 1);
	m_dimTarget.y = max(rect.bottom, 1);

	// The picture is copied to the window (DISCARD, not FLIP): the films are played in a child
	// window by an old part of Windows, which needs it.
	ZeroMemory(&desc, sizeof(desc));
	desc.BufferDesc.Width  = m_dimTarget.x;
	desc.BufferDesc.Height = m_dimTarget.y;
	desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count  = 1;
	desc.BufferUsage       = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount       = 1;
	desc.OutputWindow      = m_hWnd;
	desc.Windowed          = TRUE;
	desc.SwapEffect        = DXGI_SWAP_EFFECT_DISCARD;

	for ( i=0 ; i<2 ; i++ )
	{
		if ( SUCCEEDED(pCreate(NULL, drivers[i], NULL, D3D11_CREATE_DEVICE_SINGLETHREADED, levels, 3, D3D11_SDK_VERSION,
							   &desc, &m_pSwapChain, &m_pDevice, NULL, &m_pContext)) )  break;
	}
	if ( i == 2 )  return FALSE;

	// Alt+Enter is handled by the game.
	if ( SUCCEEDED(m_pSwapChain->GetParent(__uuidof(IDXGIFactory), (void**)&pFactory)) )
	{
		pFactory->MakeWindowAssociation(m_hWnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
		pFactory->Release();
	}

	ZeroMemory(&texture, sizeof(texture));
	texture.Width            = m_dim.x;
	texture.Height           = m_dim.y;
	texture.MipLevels        = 1;
	texture.ArraySize        = 1;
	texture.Format           = DXGI_FORMAT_B8G8R8X8_UNORM;
	texture.SampleDesc.Count = 1;
	texture.Usage            = D3D11_USAGE_DEFAULT;
	texture.BindFlags        = D3D11_BIND_SHADER_RESOURCE;
	if ( FAILED(m_pDevice->CreateTexture2D(&texture, NULL, &m_pTexture)) )  return FALSE;
	if ( FAILED(m_pDevice->CreateShaderResourceView(m_pTexture, NULL, &m_pTextureView)) )  return FALSE;

	ZeroMemory(&sampler, sizeof(sampler));
	sampler.Filter   = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
	sampler.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
	if ( FAILED(m_pDevice->CreateSamplerState(&sampler, &m_pSampler)) )  return FALSE;

	ZeroMemory(&buffer, sizeof(buffer));
	buffer.ByteWidth = 4 * sizeof(float);
	buffer.Usage     = D3D11_USAGE_DEFAULT;
	buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	if ( FAILED(m_pDevice->CreateBuffer(&buffer, NULL, &m_pConstants)) )  return FALSE;

	if ( FAILED(m_pDevice->CreateVertexShader(g_screenVS, sizeof(g_screenVS), NULL, &m_pVertexShader)) )  return FALSE;
	if ( FAILED(m_pDevice->CreatePixelShader(g_screenPS, sizeof(g_screenPS), NULL, &m_pPixelShader)) )  return FALSE;

	m_bUpdateAll = TRUE;
	return CreateTarget(m_dimTarget);
}

void CScreen::ReleaseDevice()
{
	if ( m_pContext != NULL )  m_pContext->ClearState();

	RELEASE(m_pConstants);
	RELEASE(m_pSampler);
	RELEASE(m_pPixelShader);
	RELEASE(m_pVertexShader);
	RELEASE(m_pTextureView);
	RELEASE(m_pTexture);
	RELEASE(m_pTarget);
	RELEASE(m_pSwapChain);
	RELEASE(m_pContext);
	RELEASE(m_pDevice);
}

// Gives the size of the window to Direct3D.

BOOL CScreen::CreateTarget(POINT dim)
{
	ID3D11Texture2D*	pBuffer;
	HRESULT				hErr;

	RELEASE(m_pTarget);
	if ( dim.x != m_dimTarget.x || dim.y != m_dimTarget.y )
	{
		m_pContext->ClearState();
		if ( FAILED(m_pSwapChain->ResizeBuffers(0, dim.x, dim.y, DXGI_FORMAT_UNKNOWN, 0)) )  return FALSE;
		m_dimTarget = dim;
	}
	if ( FAILED(m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBuffer)) )  return FALSE;
	hErr = m_pDevice->CreateRenderTargetView(pBuffer, NULL, &m_pTarget);
	pBuffer->Release();
	return SUCCEEDED(hErr);
}

// Shows the picture in the window. Only the pixels in rect have changed since the last time.

BOOL CScreen::Display(CSurface* pPicture, RECT rect)
{
	RECT	client;
	POINT	dim;

	if ( pPicture == NULL )  return FALSE;
	if ( !GetClientRect(m_hWnd, &client) )  return FALSE;
	dim.x = client.right;
	dim.y = client.bottom;
	if ( dim.x <= 0 || dim.y <= 0 )  return TRUE;  // minimized

	if ( m_pDevice != NULL )
	{
		if ( DisplayDirect3D(pPicture, rect, dim) )  return TRUE;

		// The graphics card was reset, or its driver was changed: starts again.
		OutputDebug("Direct3D 11 device lost\n");
		ReleaseDevice();
		if ( CreateDevice() && DisplayDirect3D(pPicture, rect, dim) )  return TRUE;
		ReleaseDevice();
	}
	return DisplayGDI(pPicture, dim);
}

BOOL CScreen::DisplayDirect3D(CSurface* pPicture, RECT rect, POINT dim)
{
	static const float	black[4] = { 0, 0, 0, 1 };
	RECT				all, dest;
	D3D11_BOX			box;
	D3D11_VIEWPORT		view;
	float				constants[4];

	if ( (m_pTarget == NULL || dim.x != m_dimTarget.x || dim.y != m_dimTarget.y) && !CreateTarget(dim) )  return FALSE;

	SetRect(&all, 0, 0, m_dim.x, m_dim.y);
	if ( m_bUpdateAll )  rect = all;
	if ( IntersectRect(&rect, &rect, &all) )
	{
		box.left   = rect.left;
		box.top    = rect.top;
		box.right  = rect.right;
		box.bottom = rect.bottom;
		box.front  = 0;
		box.back   = 1;
		m_pContext->UpdateSubresource(m_pTexture, 0, &box, pPicture->GetRow(rect.top) + rect.left,
									  pPicture->GetDx() * sizeof(DWORD), 0);
		m_bUpdateAll = FALSE;
	}

	dest = FitPicture(dim);
	view.TopLeftX = (float)dest.left;
	view.TopLeftY = (float)dest.top;
	view.Width    = (float)(dest.right - dest.left);
	view.Height   = (float)(dest.bottom - dest.top);
	view.MinDepth = 0;
	view.MaxDepth = 1;

	constants[0] = (float)m_dim.x;
	constants[1] = (float)m_dim.y;
	constants[2] = max(view.Width / m_dim.x, 1.0f);
	constants[3] = max(view.Height / m_dim.y, 1.0f);
	m_pContext->UpdateSubresource(m_pConstants, 0, NULL, constants, 0, 0);

	m_pContext->OMSetRenderTargets(1, &m_pTarget, NULL);
	m_pContext->ClearRenderTargetView(m_pTarget, black);
	m_pContext->RSSetViewports(1, &view);
	m_pContext->IASetInputLayout(NULL);
	m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_pContext->VSSetShader(m_pVertexShader, NULL, 0);
	m_pContext->PSSetShader(m_pPixelShader, NULL, 0);
	m_pContext->PSSetShaderResources(0, 1, &m_pTextureView);
	m_pContext->PSSetSamplers(0, 1, &m_pSampler);
	m_pContext->PSSetConstantBuffers(0, 1, &m_pConstants);
	m_pContext->Draw(3, 0);

	return SUCCEEDED(m_pSwapChain->Present(0, 0));
}

BOOL CScreen::DisplayGDI(CSurface* pPicture, POINT dim)
{
	BITMAPINFO	bi;
	RECT		dest;
	HDC			hdc;
	int			lines;

	hdc = GetDC(m_hWnd);
	if ( hdc == NULL )  return FALSE;

	ZeroMemory(&bi, sizeof(bi));
	bi.bmiHeader.biSize        = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth       = pPicture->GetDx();
	bi.bmiHeader.biHeight      = -pPicture->GetDy();
	bi.bmiHeader.biPlanes      = 1;
	bi.bmiHeader.biBitCount    = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	dest = FitPicture(dim);
	SetStretchBltMode(hdc, COLORONCOLOR);
	lines = StretchDIBits(hdc, dest.left, dest.top, dest.right-dest.left, dest.bottom-dest.top,
						  0, 0, pPicture->GetDx(), pPicture->GetDy(), pPicture->GetRow(0), &bi, DIB_RGB_COLORS, SRCCOPY);

	// The black bars.
	PatBlt(hdc, 0, 0, dest.left, dim.y, BLACKNESS);
	PatBlt(hdc, dest.right, 0, dim.x-dest.right, dim.y, BLACKNESS);
	PatBlt(hdc, 0, 0, dim.x, dest.top, BLACKNESS);
	PatBlt(hdc, 0, dest.bottom, dim.x, dim.y-dest.bottom, BLACKNESS);

	ReleaseDC(m_hWnd, hdc);
	return lines != 0;
}
