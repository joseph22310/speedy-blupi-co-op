// Screen.cpp
//

#include <windows.h>
#include <emmintrin.h>
#include <math.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <dwmapi.h>
#include "def.h"
#include "surface.h"
#include "screen.h"
#include "misc.h"
#include "view.h"

#include "screen_vs.h"
#include "screen_ps.h"

#define RELEASE(p)	{ if ( (p) != NULL ) { (p)->Release(); (p) = NULL; } }

#define WINDOW_STYLE	(WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN)
#define FULL_STYLE		(WS_POPUP | WS_CLIPCHILDREN)

#define NAMEPICTURE		"SpeedyPicture"		// class of the window in the window

static HWND		g_hWndPicture = NULL;
static POINT	g_dimPicture = { LXIMAGE, LYIMAGE };
static POINT	g_dimFill = { 0, 0 };	// size of the window that the picture fills
static RECT		g_rectFill;
static RECT		g_rectHud;				// place of the counters in this window

/////////////////////////////////////////////////////////////////////////////

// Returns where the picture is in the client area: as large as possible, in the middle. With the
// integer scale, all its pixels have the same size, unless the window is smaller than the picture.

static RECT FitPicture(POINT dim)
{
	RECT	rect;
	int		dx, dy, scale;

	if ( g_dimFill.x == dim.x && g_dimFill.y == dim.y )  return g_rectFill;

	dx = dim.x;
	dy = MulDiv(dx, g_dimPicture.y, g_dimPicture.x);
	if ( dy > dim.y )
	{
		dy = dim.y;
		dx = MulDiv(dy, g_dimPicture.x, g_dimPicture.y);
	}
	scale = min(dim.x / g_dimPicture.x, dim.y / g_dimPicture.y);
	if ( GetIntegerScale() && scale >= 1 )
	{
		dx = g_dimPicture.x * scale;
		dy = g_dimPicture.y * scale;
	}
	if ( dx < 1 )  dx = 1;
	if ( dy < 1 )  dy = 1;

	rect.left   = (dim.x - dx) / 2;
	rect.top    = (dim.y - dy) / 2;
	rect.right  = rect.left + dx;
	rect.bottom = rect.top + dy;
	return rect;
}

// Gives the position of a picture that fills a window with the size dimWindow. When the window
// gets another size, the picture is in the middle again until there is a new one.
// An empty rectangle is for a picture that is always in the middle.

void SetPictureRect(POINT dimWindow, RECT rect, RECT rectHud)
{
	if ( IsRectEmpty(&rect) )  dimWindow.x = dimWindow.y = 0;
	g_dimFill  = dimWindow;
	g_rectFill = rect;
	g_rectHud  = rectHud;
}

// Returns where the counters are, for a picture shown in the rectangle picture.

static RECT FitHud(RECT picture)
{
	int		dx = picture.right - picture.left;
	int		dy = picture.bottom - picture.top;
	int		oldDx = max(g_rectFill.right - g_rectFill.left, 1);
	int		oldDy = max(g_rectFill.bottom - g_rectFill.top, 1);

	SetRect(&picture,
			picture.left + MulDiv(g_rectHud.left   - g_rectFill.left, dx, oldDx),
			picture.top  + MulDiv(g_rectHud.top    - g_rectFill.top , dy, oldDy),
			picture.left + MulDiv(g_rectHud.right  - g_rectFill.left, dx, oldDx),
			picture.top  + MulDiv(g_rectHud.bottom - g_rectFill.top , dy, oldDy));
	return picture;
}

// Returns the size of the client area.

POINT GetWindowDim()
{
	RECT	rect;
	POINT	dim = g_dimPicture;

	if ( g_hWndPicture != NULL && GetClientRect(g_hWndPicture, &rect) && rect.right > 0 && rect.bottom > 0 )
	{
		dim.x = rect.right;
		dim.y = rect.bottom;
	}
	return dim;
}

RECT GetPictureRect()
{
	return FitPicture(GetWindowDim());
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
	m_hWndShow = NULL;
	m_bShow = TRUE;
	m_bFilm = FALSE;
	m_hTurn = NULL;
	m_bTurn = FALSE;
	m_bNoTurn = FALSE;
	m_latency = 0;
	m_hMonitor = NULL;
	m_nbFast = 0;
	m_timeTurn = 0;
	m_dim = g_dimPicture;
	m_dimTarget.x = m_dimTarget.y = 0;
	m_bUpdateAll = TRUE;
	m_hD3D11 = NULL;
	m_pDevice = NULL;
	m_pContext = NULL;
	m_pSwapChain = NULL;
	m_pTarget = NULL;
	ZeroMemory(&m_picture, sizeof(m_picture));
	ZeroMemory(&m_hud, sizeof(m_hud));
	ZeroMemory(&m_mouse, sizeof(m_mouse));
	ZeroMemory(m_fine, sizeof(m_fine));
	ZeroMemory(m_dimFine, sizeof(m_dimFine));
	m_pHalf = NULL;
	m_pMouse = NULL;
	SetRectEmpty(&m_rectMouse);
	m_dimPicture = m_dim;
	m_pBlend = NULL;
	m_pVertexShader = NULL;
	m_pPixelShader = NULL;
	m_pSampler = NULL;
	m_pConstants = NULL;
}

// Destructor.

CScreen::~CScreen()
{
	ReleaseDevice();
	delete m_pHalf;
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

// Changes the size of the picture.

void CScreen::SetDim(POINT dim)
{
	if ( m_dim.x == dim.x && m_dim.y == dim.y )  return;

	m_dim = g_dimPicture = dim;
	delete m_pHalf;
	m_pHalf = NULL;
	ReleaseTexture(&m_picture);
	m_bUpdateAll = TRUE;
}

// The pictures of Direct3D are shown in a window of their own, which always covers the whole game. All that the mouse does
// goes to the window behind it.

static LRESULT CALLBACK PictureProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	if ( message == WM_NCHITTEST )   return HTTRANSPARENT;
	if ( message == WM_ERASEBKGND )  return 1;
	return DefWindowProcA(hWnd, message, wParam, lParam);
}

BOOL CScreen::CreateShow(POINT dim)
{
	HINSTANCE	hInstance = GetModuleHandleA(NULL);
	WNDCLASSA	wc;

	ZeroMemory(&wc, sizeof(wc));
	wc.lpfnWndProc   = PictureProc;
	wc.hInstance     = hInstance;
	wc.lpszClassName = NAMEPICTURE;
	RegisterClassA(&wc);	// fails if it exists already

	m_hWndShow = CreateWindowExA(WS_EX_NOPARENTNOTIFY, NAMEPICTURE, "", WS_CHILD | WS_DISABLED | WS_CLIPSIBLINGS | (m_bFilm ? 0 : WS_VISIBLE),
								 0, 0, dim.x, dim.y, m_hWnd, NULL, hInstance, NULL);
	m_bShow = !m_bFilm;
	return m_hWndShow != NULL;
}

void CScreen::ReleaseShow()
{
	if ( m_hTurn != NULL )  CloseHandle(m_hTurn);
	m_hTurn = NULL;
	m_bTurn = m_bNoTurn = FALSE;
	m_nbFast = 0;
	if ( m_hWndShow != NULL && IsWindow(m_hWndShow) )  DestroyWindow(m_hWndShow);
	m_hWndShow = NULL;
}

// Returns how many pictures may wait for the screen. With a second one, a picture that takes longer than usual is not seen.
// But everything is shown one picture later, which is too much for a slow screen.

static int GetLatency(HMONITOR hMonitor)
{
	MONITORINFOEXA	info;
	DEVMODEA		mode;

	info.cbSize = sizeof(info);
	ZeroMemory(&mode, sizeof(mode));
	mode.dmSize = sizeof(mode);
	if ( !GetMonitorInfoA(hMonitor, &info) || !EnumDisplaySettingsA(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) )  return 1;
	return (mode.dmDisplayFrequency > 100) ? 2 : 1;
}

void CScreen::SetLatency()
{
	IDXGISwapChain2*	pChain;
	int					latency;

	m_hMonitor = MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTOPRIMARY);
	latency = GetLatency(m_hMonitor);
	if ( latency == m_latency )  return;
	if ( FAILED(m_pSwapChain->QueryInterface(__uuidof(IDXGISwapChain2), (void**)&pChain)) )  return;
	if ( SUCCEEDED(pChain->SetMaximumFrameLatency(latency)) )  m_latency = latency;
	if ( m_hTurn == NULL )  m_hTurn = pChain->GetFrameLatencyWaitableObject();
	pChain->Release();
}

// Waits until the screen can take the next picture. After that, it should be made and shown. So every picture of the screen
// gets one, even if there is not much time left between two of them.
// Returns FALSE if this isn't possible (see WaitScreen).

BOOL CScreen::WaitTurn()
{
	LARGE_INTEGER	now, frequency;
	double			time;

	if ( m_hTurn == NULL || m_bTurn || m_bFilm )  return FALSE;		// m_bTurn: nothing has been shown since the last time
	if ( MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTOPRIMARY) != m_hMonitor )  SetLatency();

	if ( WaitForSingleObjectEx(m_hTurn, m_bNoTurn ? 0 : 100, FALSE) != WAIT_OBJECT_0 )
	{
		m_bNoTurn = TRUE;	// the pictures are not taken any more, as long as the window can't be seen
		return FALSE;
	}
	m_bNoTurn = FALSE;
	m_bTurn = TRUE;

	// It is also possible that they are taken at once then, without any waiting.
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&frequency);
	time = (double)(now.QuadPart - m_timeTurn) / frequency.QuadPart;
	m_nbFast = (time < 0.5 / GetScreenRate()) ? m_nbFast+1 : 0;
	if ( m_nbFast > 5 )
	{
		WaitScreen();
		QueryPerformanceCounter(&now);
	}
	m_timeTurn = now.QuadPart;
	return TRUE;
}

// While a film is shown, by an old part of Windows, there must be nothing of Direct3D in the window. The picture around the
// film is drawn by GDI. After the film, the next picture is shown as usual.

void CScreen::SetFilm(BOOL bFilm)
{
	m_bFilm = bFilm;
	if ( !bFilm || m_hWndShow == NULL )  return;
	ShowWindow(m_hWndShow, SW_HIDE);
	m_bShow = FALSE;
}

// Creates everything that belongs to Direct3D.

BOOL CScreen::CreateDevice()
{
	static const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
	static const D3D_DRIVER_TYPE drivers[] = { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP };
	PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN	pCreate;
	DXGI_SWAP_CHAIN_DESC	desc;
	D3D11_SAMPLER_DESC		sampler;
	D3D11_BUFFER_DESC		buffer;
	D3D11_BLEND_DESC		blend;
	IDXGIFactory*			pFactory;
	RECT					rect;
	BOOL					bFlip;
	int						i;

	if ( m_hD3D11 == NULL )  return FALSE;
	pCreate = (PFN_D3D11_CREATE_DEVICE_AND_SWAP_CHAIN)GetProcAddress(m_hD3D11, "D3D11CreateDeviceAndSwapChain");
	if ( pCreate == NULL )  return FALSE;

	GetClientRect(m_hWnd, &rect);
	m_dimTarget.x = max(rect.right, 1);
	m_dimTarget.y = max(rect.bottom, 1);

	ZeroMemory(&desc, sizeof(desc));
	desc.BufferDesc.Width  = m_dimTarget.x;
	desc.BufferDesc.Height = m_dimTarget.y;
	desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count  = 1;
	desc.BufferUsage       = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.Windowed          = TRUE;

	// Since Windows 10, the screen can take the pictures themselves (FLIP), and tells when it is ready for the next one. In older
	// versions, each one is copied to the window (DISCARD).
	for ( i=0 ; i<4 ; i++ )
	{
		bFlip = (i % 2 == 0);
		if ( bFlip && !CreateShow(m_dimTarget) )  continue;
		desc.BufferCount  = bFlip ? 3 : 1;
		desc.OutputWindow = bFlip ? m_hWndShow : m_hWnd;
		desc.SwapEffect   = bFlip ? DXGI_SWAP_EFFECT_FLIP_DISCARD : DXGI_SWAP_EFFECT_DISCARD;
		desc.Flags        = bFlip ? DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT : 0;
		if ( SUCCEEDED(pCreate(NULL, drivers[i/2], NULL, D3D11_CREATE_DEVICE_SINGLETHREADED, levels, 3, D3D11_SDK_VERSION,
							   &desc, &m_pSwapChain, &m_pDevice, NULL, &m_pContext)) )
		{
			m_latency = 0;
			if ( bFlip )  SetLatency();
			if ( !bFlip || m_hTurn != NULL )  break;
			RELEASE(m_pSwapChain);
			RELEASE(m_pContext);
			RELEASE(m_pDevice);
		}
		ReleaseShow();
	}
	if ( i == 4 )  return FALSE;

	// Alt+Enter is handled by the game.
	if ( SUCCEEDED(m_pSwapChain->GetParent(__uuidof(IDXGIFactory), (void**)&pFactory)) )
	{
		pFactory->MakeWindowAssociation(desc.OutputWindow, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
		pFactory->Release();
	}

	m_bUpdateAll = TRUE;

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

	// The counters replace the picture where their alpha is 1.
	ZeroMemory(&blend, sizeof(blend));
	blend.RenderTarget[0].BlendEnable    = TRUE;
	blend.RenderTarget[0].SrcBlend       = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlend      = D3D11_BLEND_INV_SRC_ALPHA;
	blend.RenderTarget[0].BlendOp        = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].SrcBlendAlpha  = D3D11_BLEND_ONE;
	blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	blend.RenderTarget[0].BlendOpAlpha   = D3D11_BLEND_OP_ADD;
	blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	if ( FAILED(m_pDevice->CreateBlendState(&blend, &m_pBlend)) )  return FALSE;

	if ( FAILED(m_pDevice->CreateVertexShader(g_screenVS, sizeof(g_screenVS), NULL, &m_pVertexShader)) )  return FALSE;
	if ( FAILED(m_pDevice->CreatePixelShader(g_screenPS, sizeof(g_screenPS), NULL, &m_pPixelShader)) )  return FALSE;

	return CreateTarget(m_dimTarget);
}

// Creates a texture that contains a picture, with transparent pixels if bAlpha.
//
// UpdateSubresource would need a copy of all new pixels until the graphics card has them, and some drivers keep a lot of these
// copies. With large pictures, that takes all the memory that a program can have. So there are always the same of them: three,
// or two for a very large picture. With less, the game would have to wait for the graphics card.

#define LARGEPICTURE	(1920*1080)

BOOL CScreen::CreateTexture(ScreenTexture* pTexture, POINT dim, BOOL bAlpha)
{
	D3D11_TEXTURE2D_DESC	desc;
	int						i;

	ReleaseTexture(pTexture);

	ZeroMemory(&desc, sizeof(desc));
	desc.Width            = dim.x;
	desc.Height           = dim.y;
	desc.MipLevels        = 1;
	desc.ArraySize        = 1;
	desc.Format           = bAlpha ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_B8G8R8X8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage            = D3D11_USAGE_DEFAULT;
	desc.BindFlags        = D3D11_BIND_SHADER_RESOURCE;
	if ( FAILED(m_pDevice->CreateTexture2D(&desc, NULL, &pTexture->pTexture)) )  return FALSE;

	desc.Usage            = D3D11_USAGE_STAGING;
	desc.BindFlags        = 0;
	desc.CPUAccessFlags   = D3D11_CPU_ACCESS_WRITE;
	pTexture->nbStaging   = (dim.x*dim.y > LARGEPICTURE) ? 2 : NBSTAGING;
	for ( i=0 ; i<pTexture->nbStaging ; i++ )
	{
		if ( FAILED(m_pDevice->CreateTexture2D(&desc, NULL, &pTexture->pStaging[i])) )  return FALSE;
	}

	if ( FAILED(m_pDevice->CreateShaderResourceView(pTexture->pTexture, NULL, &pTexture->pView)) )  return FALSE;
	pTexture->dim = dim;
	return TRUE;
}

void CScreen::ReleaseTexture(ScreenTexture* pTexture)
{
	int		i;

	RELEASE(pTexture->pView);
	RELEASE(pTexture->pTexture);
	for ( i=0 ; i<NBSTAGING ; i++ )  RELEASE(pTexture->pStaging[i]);
	ZeroMemory(pTexture, sizeof(*pTexture));
}

void CScreen::ReleaseDevice()
{
	int		i;

	if ( m_pContext != NULL )  m_pContext->ClearState();

	ReleaseTexture(&m_picture);
	ReleaseTexture(&m_hud);
	ReleaseTexture(&m_mouse);
	for ( i=0 ; i<NBFINE ; i++ )  ReleaseTexture(&m_fine[i]);
	RELEASE(m_pBlend);
	RELEASE(m_pConstants);
	RELEASE(m_pSampler);
	RELEASE(m_pPixelShader);
	RELEASE(m_pVertexShader);
	RELEASE(m_pTarget);
	RELEASE(m_pSwapChain);
	RELEASE(m_pContext);
	RELEASE(m_pDevice);
	ReleaseShow();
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
		if ( m_hWndShow != NULL )  SetWindowPos(m_hWndShow, NULL, 0, 0, dim.x, dim.y, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
		if ( FAILED(m_pSwapChain->ResizeBuffers(0, dim.x, dim.y, DXGI_FORMAT_UNKNOWN,
												(m_hTurn != NULL) ? DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT : 0)) )  return FALSE;
		m_dimTarget = dim;
	}
	if ( FAILED(m_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBuffer)) )  return FALSE;
	hErr = m_pDevice->CreateRenderTargetView(pBuffer, NULL, &m_pTarget);
	pBuffer->Release();
	return SUCCEEDED(hErr);
}

// If each pixel of the window shows exactly 2 x 2 pixels of the picture, this returns a picture with half its size and the
// average of them. It is what the graphics card would show, but it gets only a quarter of the pixels.

CSurface* CScreen::Halve(CSurface* pPicture, RECT* pRect, POINT dim)
{
	RECT	dest = FitPicture(dim);
	POINT	half = POINT(dest.right-dest.left, dest.bottom-dest.top);

	if ( pPicture->GetDx() != 2*half.x || pPicture->GetDy() != 2*half.y )  return pPicture;
	if ( m_pHalf == NULL || m_pHalf->GetDx() != half.x || m_pHalf->GetDy() != half.y )
	{
		delete m_pHalf;
		m_pHalf = new CSurface(half.x, half.y);
		if ( m_pHalf->GetDx() == 0 )	// not enough memory
		{
			delete m_pHalf;
			m_pHalf = NULL;
			return pPicture;
		}
		SetRect(pRect, 0, 0, 2*half.x, 2*half.y);
	}
	SetRect(pRect, max(pRect->left/2, 0), max(pRect->top/2, 0), min((pRect->right+1)/2, half.x), min((pRect->bottom+1)/2, half.y));
	m_pHalf->TakeHalf(pPicture, *pRect);
	return m_pHalf;
}

// The next pictures are shown with this mouse above both layers, or without one (NULL). rect is its place in the picture.

void CScreen::SetMouse(CSurface* pMouse, RECT rect)
{
	m_pMouse    = (pMouse != NULL && pMouse->GetDx() != 0) ? pMouse : NULL;
	m_rectMouse = rect;
}

// Returns where it is in the window. Its size is always the same, whatever its place is.

RECT CScreen::FitMouse(RECT picture)
{
	double	zoomX = (double)(picture.right - picture.left) / max(m_dimPicture.x, 1);
	double	zoomY = (double)(picture.bottom - picture.top) / max(m_dimPicture.y, 1);
	RECT	rect;

	rect.left   = picture.left + (int)floor(m_rectMouse.left * zoomX + 0.5);
	rect.top    = picture.top  + (int)floor(m_rectMouse.top  * zoomY + 0.5);
	rect.right  = rect.left + max((int)floor((m_rectMouse.right - m_rectMouse.left) * zoomX + 0.5), 1);
	rect.bottom = rect.top  + max((int)floor((m_rectMouse.bottom - m_rectMouse.top) * zoomY + 0.5), 1);
	return rect;
}

// Shows the picture in the window. Only the pixels in rect have changed since the last time.
// pHud is the layer of the counters, or NULL. It only changes with the whole picture.

BOOL CScreen::Display(CSurface* pPicture, RECT rect, CSurface* pHud)
{
	RECT	client;
	POINT	dim;

	if ( pPicture == NULL )  return FALSE;
	if ( !GetClientRect(m_hWnd, &client) )  return FALSE;
	dim.x = client.right;
	dim.y = client.bottom;
	if ( dim.x <= 0 || dim.y <= 0 )  return TRUE;  // minimized
	m_dimPicture.x = pPicture->GetDx();
	m_dimPicture.y = pPicture->GetDy();
	pPicture = Halve(pPicture, &rect, dim);

	if ( m_pDevice != NULL && !(m_bFilm && m_hWndShow != NULL) )
	{
		if ( DisplayDirect3D(pPicture, rect, pHud, dim) )  return TRUE;

		// The graphics card was reset, or its driver was changed: starts again.
		OutputDebug("Direct3D 11 device lost\n");
		ReleaseDevice();
		if ( CreateDevice() && DisplayDirect3D(pPicture, rect, pHud, dim) )  return TRUE;
		ReleaseDevice();
	}
	return DisplayGDI(pPicture, pHud, dim);
}

// Returns what is seen of the color below through a pixel of the counters, which can be partly transparent.

static DWORD MixPixel(DWORD below, DWORD hud)
{
	DWORD	result = 0;
	int		c, part = hud >> 24;

	for ( c=0 ; c<24 ; c+=8 )
	{
		result |= (DWORD)((((below >> c) & 0xFF) * part + ((hud >> c) & 0xFF) * (255 - part)) / 255) << c;
	}
	return result;
}

// Copies a part of a picture to a texture: several cores do that, each one takes some rows (see drawjob.h).

#define COPYROWS		64

typedef struct
{
	BYTE*			pDst;
	int				lineDst;		// in bytes
	const DWORD*	pSrc;
	int				lineSrc;		// in pixels
	int				dx, dy;
	BOOL			bAlpha;
}
CopyJob;

static DWORD GetAlphaPixel(DWORD pixel)
{
	int		part = pixel >> 24;

	if ( part == 0 )    return pixel | 0xFF000000;
	if ( part == 255 )  return 0;
	return MixPixel(0, pixel) | ((DWORD)(255 - part) << 24);
}

// The highest byte of a pixel tells how transparent it is. In a texture with bAlpha, it is the contrary, and what can't be
// seen is 0: that is most of a layer. The new pixels don't go through the cache, because nobody reads them here.

static void CopyRows(void* pData, int i)
{
	const CopyJob*	pJob = (const CopyJob*)pData;
	const __m128i	empty = _mm_set1_epi32(NOPIXEL), zero = _mm_setzero_si128();
	const DWORD*	s;
	DWORD			*d, four[4];
	__m128i			pixel;
	int				x, y, k;

	for ( y=i*COPYROWS ; y<min((i+1)*COPYROWS, pJob->dy) ; y++ )
	{
		s = pJob->pSrc + y*pJob->lineSrc;
		d = (DWORD*)(pJob->pDst + y*pJob->lineDst);
		for ( x=0 ; x<pJob->dx && ((DWORD_PTR)(d+x) & 15)!=0 ; x++ )  d[x] = pJob->bAlpha ? GetAlphaPixel(s[x]) : s[x];
		for ( ; x+4<=pJob->dx ; x+=4 )
		{
			pixel = _mm_loadu_si128((const __m128i*)(s+x));
			if ( pJob->bAlpha )
			{
				if ( _mm_movemask_epi8(_mm_cmpeq_epi32(pixel, empty)) == 0xFFFF )  pixel = zero;
				else
				{
					for ( k=0 ; k<4 ; k++ )  four[k] = GetAlphaPixel(s[x+k]);
					pixel = _mm_loadu_si128((const __m128i*)four);
				}
			}
			_mm_stream_si128((__m128i*)(d+x), pixel);
		}
		for ( ; x<pJob->dx ; x++ )  d[x] = pJob->bAlpha ? GetAlphaPixel(s[x]) : s[x];
	}
	_mm_sfence();
}

// Copies the picture, or one of the layers, to its texture. Only rect has changed.

BOOL CScreen::UpdateTexture(ScreenTexture* pTexture, CSurface* pPicture, RECT rect, BOOL bAlpha)
{
	POINT						dim = { pPicture->GetDx(), pPicture->GetDy() };
	RECT						all = { 0, 0, dim.x, dim.y };
	D3D11_BOX					box;
	D3D11_MAPPED_SUBRESOURCE	map;
	ID3D11Texture2D*			pStaging;
	CopyJob						job;

	if ( pTexture->pView == NULL || dim.x != pTexture->dim.x || dim.y != pTexture->dim.y )
	{
		if ( !CreateTexture(pTexture, dim, bAlpha) )  return FALSE;
		rect = all;
	}
	if ( !IntersectRect(&rect, &rect, &all) )  return TRUE;

	job.pSrc     = pPicture->GetRow(rect.top) + rect.left;
	job.lineSrc  = dim.x;
	job.dx       = rect.right-rect.left;
	job.dy       = rect.bottom-rect.top;
	job.bAlpha   = bAlpha;
	pStaging = pTexture->pStaging[pTexture->staging];
	if ( FAILED(m_pContext->Map(pStaging, 0, D3D11_MAP_WRITE, 0, &map)) )  return FALSE;
	job.pDst     = (BYTE*)map.pData + rect.top*map.RowPitch + rect.left*sizeof(DWORD);
	job.lineDst  = map.RowPitch;
	DrawParallel(CopyRows, &job, (job.dy + COPYROWS-1) / COPYROWS);
	m_pContext->Unmap(pStaging, 0);

	box.left   = rect.left;
	box.top    = rect.top;
	box.right  = rect.right;
	box.bottom = rect.bottom;
	box.front  = 0;
	box.back   = 1;
	m_pContext->CopySubresourceRegion(pTexture->pTexture, 0, rect.left, rect.top, 0, pStaging, 0, &box);
	pTexture->staging = (pTexture->staging+1) % pTexture->nbStaging;
	return TRUE;
}

// Draws a texture in a part of the window.

void CScreen::DrawTexture(const ScreenTexture& texture, RECT dest)
{
	D3D11_VIEWPORT		view;
	float				constants[4];

	view.TopLeftX = (float)dest.left;
	view.TopLeftY = (float)dest.top;
	view.Width    = (float)(dest.right - dest.left);
	view.Height   = (float)(dest.bottom - dest.top);
	view.MinDepth = 0;
	view.MaxDepth = 1;

	constants[0] = (float)texture.dim.x;
	constants[1] = (float)texture.dim.y;
	constants[2] = max(view.Width / texture.dim.x, 1.0f);
	constants[3] = max(view.Height / texture.dim.y, 1.0f);
	m_pContext->UpdateSubresource(m_pConstants, 0, NULL, constants, 0, 0);

	m_pContext->RSSetViewports(1, &view);
	m_pContext->PSSetShaderResources(0, 1, &texture.pView);
	m_pContext->Draw(3, 0);
}

BOOL CScreen::DisplayDirect3D(CSurface* pPicture, RECT rect, CSurface* pHud, POINT dim)
{
	static const float	black[4] = { 0, 0, 0, 1 };
	RECT				all, dest;
	BOOL				bTurn = m_bTurn;
	FineLayer			fine[NBFINE];
	int					i, nbFine;

	if ( (m_pTarget == NULL || dim.x != m_dimTarget.x || dim.y != m_dimTarget.y) && !CreateTarget(dim) )  return FALSE;

	SetRect(&all, 0, 0, pPicture->GetDx(), pPicture->GetDy());
	if ( m_bUpdateAll )  rect = all;
	if ( pHud != NULL && (EqualRect(&rect, &all) || m_hud.pView == NULL) && !UpdateTexture(&m_hud, pHud, RECT(0, 0, pHud->GetDx(), pHud->GetDy()), TRUE) )  return FALSE;
	if ( m_pMouse != NULL && !UpdateTexture(&m_mouse, m_pMouse, RECT(0, 0, m_pMouse->GetDx(), m_pMouse->GetDy()), TRUE) )  return FALSE;
	if ( !UpdateTexture(&m_picture, pPicture, rect, FALSE) )  return FALSE;
	dest = FitPicture(dim);
	nbFine = FineMake(pPicture, dest, dim, fine);
	for ( i=0 ; i<nbFine ; i++ )
	{
		SetRect(&all, 0, 0, max(m_dimFine[i].x, fine[i].dim.x), max(m_dimFine[i].y, fine[i].dim.y));	// beside it, it has to be empty again
		if ( !UpdateTexture(&m_fine[i], fine[i].pSurface, all, TRUE) )  return FALSE;
		m_dimFine[i] = fine[i].dim;
	}
	m_bUpdateAll = FALSE;
	m_pContext->OMSetRenderTargets(1, &m_pTarget, NULL);
	m_pContext->ClearRenderTargetView(m_pTarget, black);
	m_pContext->IASetInputLayout(NULL);
	m_pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_pContext->VSSetShader(m_pVertexShader, NULL, 0);
	m_pContext->PSSetShader(m_pPixelShader, NULL, 0);
	m_pContext->PSSetSamplers(0, 1, &m_pSampler);
	m_pContext->PSSetConstantBuffers(0, 1, &m_pConstants);

	m_pContext->OMSetBlendState(NULL, NULL, 0xFFFFFFFF);
	DrawTexture(m_picture, dest);
	for ( i=0 ; i<nbFine ; i++ )
	{
		m_pContext->OMSetBlendState(m_pBlend, NULL, 0xFFFFFFFF);
		DrawTexture(m_fine[i], RECT(fine[i].rect.left, fine[i].rect.top, fine[i].rect.left+m_fine[i].dim.x, fine[i].rect.top+m_fine[i].dim.y));
	}
	if ( pHud != NULL )
	{
		m_pContext->OMSetBlendState(m_pBlend, NULL, 0xFFFFFFFF);
		DrawTexture(m_hud, FitHud(dest));
	}
	if ( m_pMouse != NULL )
	{
		m_pContext->OMSetBlendState(m_pBlend, NULL, 0xFFFFFFFF);
		DrawTexture(m_mouse, FitMouse(dest));
	}

	// A picture for which nobody has waited (see WaitTurn) replaces the last one, if it has not been seen yet.
	if ( m_hTurn != NULL && !bTurn )  WaitForSingleObjectEx(m_hTurn, 0, FALSE);
	m_bTurn = FALSE;
	if ( FAILED(m_pSwapChain->Present(bTurn ? 1 : 0, 0)) )  return FALSE;
	if ( !m_bShow )  // after a film
	{
		if ( m_hWndShow != NULL )  ShowWindow(m_hWndShow, SW_SHOWNA);
		m_bShow = TRUE;
	}
	return TRUE;
}

// Returns the pixel of a picture with the size dim that is shown at pos, or -1 beside it.

static int GetSource(int pos, int start, int end, int dim)
{
	if ( pos < start || pos >= end )  return -1;
	return (2*(pos-start)+1) * dim / (2*(end-start));
}

// Returns a picture of the whole window with all layers, or NULL. pHud can be NULL.

CSurface* CScreen::Mix(CSurface* pPicture, CSurface* pHud, POINT dim)
{
	CSurface*	pMix = new CSurface(dim.x, dim.y);
	FineLayer	fine[NBFINE];
	RECT		dest = FitPicture(dim);
	RECT		hud = FitHud(dest);
	DWORD		*d, *s, *h, color;
	int			*sx, *hx;
	int			x, y, i, nbFine = FineMake(pPicture, dest, dim, fine);

	if ( pMix->GetDx() == 0 )
	{
		delete pMix;
		return NULL;
	}

	// The column of both pictures for each column of the window.
	sx = new int[2*dim.x];
	hx = sx + dim.x;
	for ( x=0 ; x<dim.x ; x++ )
	{
		sx[x] = GetSource(x, dest.left, dest.right, pPicture->GetDx());
		hx[x] = (pHud == NULL) ? -1 : GetSource(x, hud.left, hud.right, pHud->GetDx());
	}
	for ( y=0 ; y<dim.y ; y++ )
	{
		d = pMix->GetRow(y);
		x = GetSource(y, dest.top, dest.bottom, pPicture->GetDy());
		s = (x < 0) ? NULL : pPicture->GetRow(x);
		x = (pHud == NULL) ? -1 : GetSource(y, hud.top, hud.bottom, pHud->GetDy());
		h = (x < 0) ? NULL : pHud->GetRow(x);
		for ( x=0 ; x<dim.x ; x++ )  d[x] = (s == NULL || sx[x] < 0) ? 0 : s[sx[x]];
		for ( i=0 ; i<nbFine ; i++ )
		{
			if ( y < fine[i].rect.top || y >= fine[i].rect.bottom )  continue;
			s = fine[i].pSurface->GetRow(y-fine[i].rect.top);
			for ( x=0 ; x<fine[i].dim.x ; x++ )  d[fine[i].rect.left+x] = MixPixel(d[fine[i].rect.left+x], s[x]);
		}
		for ( x=0 ; x<dim.x && h != NULL ; x++ )
		{
			color = (hx[x] < 0) ? NOPIXEL : h[hx[x]];
			d[x]  = ((color >> 24) != 0) ? MixPixel(d[x], color) : color;
		}
	}
	delete [] sx;
	if ( m_pMouse != NULL )
	{
		hud = FitMouse(dest);
		pMix->DrawZoom(hud.left, hud.top, m_pMouse, (double)(hud.right-hud.left) / m_pMouse->GetDx());
	}
	return pMix;
}

BOOL CScreen::DisplayGDI(CSurface* pPicture, CSurface* pHud, POINT dim)
{
	BITMAPINFO	bi;
	RECT		dest;
	CSurface*	pMix = NULL;
	HDC			hdc;
	int			lines;

	hdc = GetDC(m_hWnd);
	if ( hdc == NULL )  return FALSE;

	dest = FitPicture(dim);
	if ( (pHud != NULL || FineIsThere()) && (pMix = Mix(pPicture, pHud, dim)) != NULL )
	{
		pPicture = pMix;
		SetRect(&dest, 0, 0, dim.x, dim.y);
	}

	ZeroMemory(&bi, sizeof(bi));
	bi.bmiHeader.biSize        = sizeof(bi.bmiHeader);
	bi.bmiHeader.biWidth       = pPicture->GetDx();
	bi.bmiHeader.biHeight      = -pPicture->GetDy();
	bi.bmiHeader.biPlanes      = 1;
	bi.bmiHeader.biBitCount    = 32;
	bi.bmiHeader.biCompression = BI_RGB;

	SetStretchBltMode(hdc, COLORONCOLOR);
	lines = StretchDIBits(hdc, dest.left, dest.top, dest.right-dest.left, dest.bottom-dest.top,
						  0, 0, pPicture->GetDx(), pPicture->GetDy(), pPicture->GetRow(0), &bi, DIB_RGB_COLORS, SRCCOPY);

	// The black bars.
	PatBlt(hdc, 0, 0, dest.left, dim.y, BLACKNESS);
	PatBlt(hdc, dest.right, 0, max(dim.x-dest.right, 0), dim.y, BLACKNESS);
	PatBlt(hdc, 0, 0, dim.x, dest.top, BLACKNESS);
	PatBlt(hdc, 0, dest.bottom, dim.x, max(dim.y-dest.bottom, 0), BLACKNESS);

	ReleaseDC(m_hWnd, hdc);
	delete pMix;
	return lines != 0;
}

/////////////////////////////////////////////////////////////////////////////

// Waits until Windows has shown the picture, which is at most once per picture of the screen.
// Returns FALSE if it can't wait (in old versions of Windows).

BOOL WaitScreen()
{
	static HRESULT	(WINAPI *pFlush)() = (HRESULT (WINAPI*)())GetProcAddress(LoadLibraryA("dwmapi.dll"), "DwmFlush");

	return ( pFlush != NULL && SUCCEEDED(pFlush()) );
}

// Returns how many pictures per second the screen shows. All screens of Windows have the same speed
// for WaitScreen.

double GetScreenRate()
{
	static HRESULT	(WINAPI *pInfo)(HWND, DWM_TIMING_INFO*) = (HRESULT (WINAPI*)(HWND, DWM_TIMING_INFO*))GetProcAddress(LoadLibraryA("dwmapi.dll"), "DwmGetCompositionTimingInfo");
	DWM_TIMING_INFO	info;

	ZeroMemory(&info, sizeof(info));
	info.cbSize = sizeof(info);
	if ( pInfo == NULL || FAILED(pInfo(NULL, &info)) || info.rateRefresh.uiDenominator == 0 )  return 60;
	return max((double)info.rateRefresh.uiNumerator / info.rateRefresh.uiDenominator, 20.0);
}
