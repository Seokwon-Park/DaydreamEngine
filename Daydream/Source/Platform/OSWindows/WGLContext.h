#pragma once

#if defined(DAYDREAM_PLATFORM_WINDOWS)

namespace Daydream
{
	// OpenGL로 그릴 창 하나의 HDC. 모든 창에 같은 픽셀 포맷을 정하므로 어느 컨텍스트에나 붙일 수 있다.
	class WGLSurface
	{
	public:
		explicit WGLSurface(HWND _hwnd);
		~WGLSurface();

		WGLSurface(const WGLSurface&) = delete;
		WGLSurface& operator=(const WGLSurface&) = delete;

		// 보이지 않는 1x1 창을 만들어 가진다
		static WGLSurface CreateHidden();

		bool IsValid() const { return isValid; }
		HDC GetDC() const { return dc; }
		void SwapBuffers() const;

	private:
		WGLSurface(HWND _hwnd, bool _ownsWindow);

		HWND hwnd = nullptr;
		HDC dc = nullptr;
		bool ownsWindow = false;
		bool isValid = false;
	};

	// WGL로 만든 OpenGL 컨텍스트 하나. 그릴 창이 없을 때 붙을 보이지 않는 창을 함께 가진다.
	class WGLContext
	{
	public:
		explicit WGLContext(const WGLContext* _share);
		~WGLContext();

		WGLContext(const WGLContext&) = delete;
		WGLContext& operator=(const WGLContext&) = delete;

		bool IsValid() const { return context != nullptr; }
		bool MakeCurrent(const WGLSurface* _surface) const; // nullptr이면 보이지 않는 창에 붙는다

		static void ClearCurrent();
		static void SetSwapInterval(Int32 _interval);
		static void* GetProcAddress(const char* _name);

	private:
		WGLSurface hiddenSurface;
		HGLRC context = nullptr;
	};
}

#endif
