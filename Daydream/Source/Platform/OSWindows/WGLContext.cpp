#include "DaydreamPCH.h"
#include "WGLContext.h"

#if defined(DAYDREAM_PLATFORM_WINDOWS)

// wglext.h에서 쓰는 값만 옮겨 적었다
#define WGL_DRAW_TO_WINDOW_ARB           0x2001
#define WGL_ACCELERATION_ARB             0x2003
#define WGL_SUPPORT_OPENGL_ARB           0x2010
#define WGL_DOUBLE_BUFFER_ARB            0x2011
#define WGL_PIXEL_TYPE_ARB               0x2013
#define WGL_COLOR_BITS_ARB               0x2014
#define WGL_ALPHA_BITS_ARB               0x201B
#define WGL_DEPTH_BITS_ARB               0x2022
#define WGL_STENCIL_BITS_ARB             0x2023
#define WGL_FULL_ACCELERATION_ARB        0x2027
#define WGL_TYPE_RGBA_ARB                0x202B
#define WGL_CONTEXT_MAJOR_VERSION_ARB    0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB    0x2092
#define WGL_CONTEXT_FLAGS_ARB            0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB     0x9126
#define WGL_CONTEXT_DEBUG_BIT_ARB        0x0001
#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x0001

namespace Daydream
{
	namespace
	{
		using ChoosePixelFormatARB = BOOL(WINAPI*)(HDC, const int*, const FLOAT*, UINT, int*, UINT*);
		using CreateContextAttribsARB = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
		using SwapIntervalEXT = BOOL(WINAPI*)(int);

		ChoosePixelFormatARB wglChoosePixelFormatARB = nullptr;
		CreateContextAttribsARB wglCreateContextAttribsARB = nullptr;
		SwapIntervalEXT wglSwapIntervalEXT = nullptr;

		HWND CreateHiddenWindow()
		{
			static const wchar_t* className = L"DaydreamWGL";
			static const ATOM classAtom = []()
				{
					WNDCLASSEXW windowClass{};
					windowClass.cbSize = sizeof(windowClass);
					windowClass.style = CS_OWNDC; // 창이 사라질 때까지 같은 HDC를 쓴다
					windowClass.lpfnWndProc = DefWindowProcW;
					windowClass.hInstance = GetModuleHandleW(nullptr);
					windowClass.lpszClassName = className;
					return RegisterClassExW(&windowClass);
				}();

			if (classAtom == 0)
			{
				return nullptr;
			}

			return CreateWindowExW(0, className, L"", WS_POPUP, 0, 0, 1, 1,
				nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		}

		// 버전을 고를 수 있는 함수(wgl...ARB)의 주소는 OpenGL 컨텍스트가 붙어 있을 때만 얻을 수 있다.
		// 픽셀 포맷은 창마다 한 번만 정할 수 있으므로, 버릴 창에 옛 방식 컨텍스트를 만들어 주소만 얻는다.
		bool LoadExtensions()
		{
			if (wglCreateContextAttribsARB != nullptr)
			{
				return true;
			}

			HWND window = CreateHiddenWindow();
			if (window == nullptr)
			{
				return false;
			}
			HDC dc = GetDC(window);

			PIXELFORMATDESCRIPTOR formatDesc{};
			formatDesc.nSize = sizeof(formatDesc);
			formatDesc.nVersion = 1;
			formatDesc.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
			formatDesc.iPixelType = PFD_TYPE_RGBA;
			formatDesc.cColorBits = 32;
			SetPixelFormat(dc, ChoosePixelFormat(dc, &formatDesc), &formatDesc);

			HDC previousDC = wglGetCurrentDC();
			HGLRC previousContext = wglGetCurrentContext();
			HGLRC legacyContext = wglCreateContext(dc);
			if (legacyContext != nullptr && wglMakeCurrent(dc, legacyContext))
			{
				wglChoosePixelFormatARB = reinterpret_cast<ChoosePixelFormatARB>(wglGetProcAddress("wglChoosePixelFormatARB"));
				wglCreateContextAttribsARB = reinterpret_cast<CreateContextAttribsARB>(wglGetProcAddress("wglCreateContextAttribsARB"));
				wglSwapIntervalEXT = reinterpret_cast<SwapIntervalEXT>(wglGetProcAddress("wglSwapIntervalEXT"));
				wglMakeCurrent(previousDC, previousContext);
			}

			if (legacyContext != nullptr)
			{
				wglDeleteContext(legacyContext);
			}
			ReleaseDC(window, dc);
			DestroyWindow(window);

			return wglChoosePixelFormatARB != nullptr && wglCreateContextAttribsARB != nullptr;
		}

		bool SetWindowPixelFormat(HDC _dc)
		{
			const int attributes[] =
			{
				WGL_DRAW_TO_WINDOW_ARB, TRUE,
				WGL_SUPPORT_OPENGL_ARB, TRUE,
				WGL_DOUBLE_BUFFER_ARB,  TRUE,
				WGL_ACCELERATION_ARB,   WGL_FULL_ACCELERATION_ARB,
				WGL_PIXEL_TYPE_ARB,     WGL_TYPE_RGBA_ARB,
				WGL_COLOR_BITS_ARB,     32,
				WGL_ALPHA_BITS_ARB,     8,
				WGL_DEPTH_BITS_ARB,     24,
				WGL_STENCIL_BITS_ARB,   8,
				0
			};

			// 컨텍스트는 픽셀 포맷이 같은 창에만 붙으므로, 처음 고른 번호를 모든 창에 쓴다
			static int format = 0;
			if (format == 0)
			{
				UINT formatCount = 0;
				if (!wglChoosePixelFormatARB(_dc, attributes, nullptr, 1, &format, &formatCount) || formatCount == 0)
				{
					format = 0;
					return false;
				}
			}

			PIXELFORMATDESCRIPTOR formatDesc{};
			DescribePixelFormat(_dc, format, sizeof(formatDesc), &formatDesc);
			return SetPixelFormat(_dc, format, &formatDesc);
		}
	}

	WGLSurface::WGLSurface(HWND _hwnd)
		: WGLSurface(_hwnd, false)
	{
	}

	WGLSurface::WGLSurface(HWND _hwnd, bool _ownsWindow)
		: hwnd(_hwnd), ownsWindow(_ownsWindow)
	{
		if (hwnd == nullptr || !LoadExtensions())
		{
			return;
		}

		dc = ::GetDC(hwnd);
		isValid = SetWindowPixelFormat(dc);
	}

	WGLSurface::~WGLSurface()
	{
		if (dc != nullptr)
		{
			ReleaseDC(hwnd, dc);
		}
		if (ownsWindow && hwnd != nullptr)
		{
			DestroyWindow(hwnd);
		}
	}

	WGLSurface WGLSurface::CreateHidden()
	{
		return WGLSurface(CreateHiddenWindow(), true);
	}

	void WGLSurface::SwapBuffers() const
	{
		::SwapBuffers(dc);
	}

	WGLContext::WGLContext(const WGLContext* _share)
		: hiddenSurface(WGLSurface::CreateHidden())
	{
		if (!hiddenSurface.IsValid())
		{
			return;
		}

#if defined(DAYDREAM_DEBUG)
		const int flags = WGL_CONTEXT_DEBUG_BIT_ARB; // glDebugMessageCallback이 모든 오류를 받으려면 필요하다
#else
		const int flags = 0;
#endif

		// 엔진이 4.5 함수(glCreateFramebuffers, glClipControl)를 쓰므로 그보다 낮추지 않는다
		for (int minorVersion : { 6, 5 })
		{
			const int attributes[] =
			{
				WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
				WGL_CONTEXT_MINOR_VERSION_ARB, minorVersion,
				WGL_CONTEXT_PROFILE_MASK_ARB,  WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
				WGL_CONTEXT_FLAGS_ARB,         flags,
				0
			};

			context = wglCreateContextAttribsARB(hiddenSurface.GetDC(), _share != nullptr ? _share->context : nullptr, attributes);
			if (context != nullptr)
			{
				break;
			}
		}
	}

	WGLContext::~WGLContext()
	{
		if (context != nullptr)
		{
			if (wglGetCurrentContext() == context)
			{
				wglMakeCurrent(nullptr, nullptr);
			}
			wglDeleteContext(context);
		}
	}

	bool WGLContext::MakeCurrent(const WGLSurface* _surface) const
	{
		const WGLSurface& surface = _surface != nullptr ? *_surface : hiddenSurface;
		return wglMakeCurrent(surface.GetDC(), context);
	}

	void WGLContext::ClearCurrent()
	{
		wglMakeCurrent(nullptr, nullptr);
	}

	void WGLContext::SetSwapInterval(Int32 _interval)
	{
		if (wglSwapIntervalEXT != nullptr)
		{
			wglSwapIntervalEXT(_interval);
		}
	}

	void* WGLContext::GetProcAddress(const char* _name)
	{
		// 실패했을 때 nullptr 대신 1, 2, 3, -1을 돌려주는 드라이버도 있다
		const INT_PTR address = reinterpret_cast<INT_PTR>(wglGetProcAddress(_name));
		if (address < -1 || address > 3)
		{
			return reinterpret_cast<void*>(address);
		}

		// OpenGL 1.1 함수(glClear 등)는 wglGetProcAddress가 찾지 못한다. opengl32.dll이 직접 내보낸다
		static const HMODULE openGL32 = GetModuleHandleW(L"opengl32.dll");
		return reinterpret_cast<void*>(::GetProcAddress(openGL32, _name));
	}
}

#endif
