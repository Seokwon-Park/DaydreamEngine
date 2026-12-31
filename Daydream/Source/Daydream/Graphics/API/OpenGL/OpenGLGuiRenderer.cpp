#include "DaydreamPCH.h"
#include "OpenGLGuiRenderer.h"

#include "OpenGLRenderDevice.h"

#include "Daydream/Core/Platform.h"

#include "glad/glad.h"

namespace Daydream
{
	OpenGLGuiRenderer::OpenGLGuiRenderer(OpenGLRenderDevice* _device)
		: device(_device), renderer(MakeUnique<Reverie::OpenGLRenderer>())
	{
		// 장치를 만든 스레드에 컨텍스트가 붙어 있을 때 만든다. 그리는 것은 렌더 스레드에서 해도 된다
		const bool initialized = renderer->Initialize(Platform::GetGLProcAddress);
		if (!initialized)
		{
			device->ReportFailure("Could not create what draws the GUI");
			renderer = nullptr;
		}
	}

	OpenGLGuiRenderer::~OpenGLGuiRenderer()
	{
		// 렌더 스레드를 켜지 않았으면 프레임이 끝난 뒤 붙어 있는 컨텍스트가 없다
		if (Platform::GetCurrentGLContext() == nullptr)
		{
			Platform::MakeGLContextCurrent(device->GetGLContext());
		}
		renderer = nullptr;
	}

	void OpenGLGuiRenderer::Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		renderer->Render(_drawData);
	}
}
