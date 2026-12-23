#include "DaydreamPCH.h"
#include "Daydream/Core/Platform.h"

#if defined(DAYDREAM_PLATFORM_WINDOWS)

#include "WGLContext.h"

namespace Daydream::Platform
{
	struct GLContext
	{
		WGLContext wgl;
	};

	struct GLSurface
	{
		WGLSurface wgl;
	};

	namespace
	{
		thread_local GLContext* currentContext = nullptr;
		thread_local GLSurface* currentSurface = nullptr;
	}

	GLContext* CreateGLContext(GLContext* _share)
	{
		GLContext* context = new GLContext{ WGLContext(_share != nullptr ? &_share->wgl : nullptr) };
		if (!context->wgl.IsValid())
		{
			DAYDREAM_CORE_ERROR("Failed to create an OpenGL 4.5 core context! (error {0})", GetLastError());
			delete context;
			return nullptr;
		}
		return context;
	}

	void DestroyGLContext(GLContext* _context)
	{
		if (_context != nullptr && currentContext == _context)
		{
			MakeGLContextCurrent(nullptr);
		}
		delete _context;
	}

	GLSurface* CreateGLSurface(void* _osWindow)
	{
		GLSurface* surface = new GLSurface{ WGLSurface(static_cast<HWND>(_osWindow)) };
		if (!surface->wgl.IsValid())
		{
			DAYDREAM_CORE_ERROR("Failed to prepare the window for OpenGL! (error {0})", GetLastError());
			delete surface;
			return nullptr;
		}
		return surface;
	}

	void DestroyGLSurface(GLSurface* _surface)
	{
		if (_surface != nullptr && currentSurface == _surface)
		{
			// 창이 사라져도 남은 리소스를 지울 수 있게 컨텍스트는 붙여 둔다
			MakeGLContextCurrent(currentContext);
		}
		delete _surface;
	}

	void MakeGLContextCurrent(GLContext* _context, GLSurface* _surface)
	{
		if (_context == nullptr)
		{
			WGLContext::ClearCurrent();
			currentContext = nullptr;
			currentSurface = nullptr;
			return;
		}

		if (!_context->wgl.MakeCurrent(_surface != nullptr ? &_surface->wgl : nullptr))
		{
			DAYDREAM_CORE_ERROR("Failed to make the OpenGL context current! (error {0})", GetLastError());
			return;
		}
		currentContext = _context;
		currentSurface = _surface;
	}

	GLContext* GetCurrentGLContext()
	{
		return currentContext;
	}

	GLSurface* GetCurrentGLSurface()
	{
		return currentSurface;
	}

	void SwapGLBuffers(GLSurface* _surface)
	{
		_surface->wgl.SwapBuffers();
	}

	void SetGLSwapInterval(Int32 _interval)
	{
		WGLContext::SetSwapInterval(_interval);
	}

	void* GetGLProcAddress(const char* _name)
	{
		return WGLContext::GetProcAddress(_name);
	}
}

#endif
