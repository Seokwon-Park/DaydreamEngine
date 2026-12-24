#pragma once

// OS마다 다른 OpenGL 컨텍스트 함수(WGL, GLX, CGL)를 감싼다.
// OpenGL 백엔드는 OS 이름을 모른 채 이 함수만 부른다.
// 구현: Platform/OSWindows/WindowsPlatform.cpp
namespace Daydream::Platform
{
	// 내용은 OS별 구현만 안다
	struct GLContext; // OpenGL의 상태와 리소스. 창에 묶이지 않는다
	struct GLSurface; // OpenGL로 그릴 창 하나

	// OpenGL core 컨텍스트를 만든다. 실패하면 nullptr
	// _share: 텍스처, 버퍼, 셰이더를 함께 쓸 컨텍스트. VAO와 FBO는 공유되지 않는다.
	//         다른 스레드에서 쓰고 있는 컨텍스트를 넘기면 만들기에 실패할 수 있다
	GLContext* CreateGLContext(GLContext* _share = nullptr);
	void DestroyGLContext(GLContext* _context);

	// 창을 OpenGL로 그릴 수 있게 준비한다. 실패하면 nullptr. 창보다 먼저 없애야 한다
	// _osWindow: OS의 창 핸들 (Windows에서는 HWND). Liminal::Window*가 아니다
	GLSurface* CreateGLSurface(void* _osWindow);
	void DestroyGLSurface(GLSurface* _surface);

	// 현재 스레드에 컨텍스트를 붙이고 _surface에 그리게 한다. 컨텍스트 하나로 여러 창에 그릴 수 있다
	// _surface가 nullptr이면 보이지 않는 창에 붙인다. _context가 nullptr이면 떼어 낸다
	void MakeGLContextCurrent(GLContext* _context, GLSurface* _surface = nullptr);
	GLContext* GetCurrentGLContext();
	GLSurface* GetCurrentGLSurface();

	void SwapGLBuffers(GLSurface* _surface);
	void SetGLSwapInterval(Int32 _interval); // 현재 스레드가 그리고 있는 창에 적용된다

	void* GetGLProcAddress(const char* _name); // GLADloadproc
}
