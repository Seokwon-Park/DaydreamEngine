#pragma once
#include "Daydream/Gui/GuiRenderer.h"
#include "ReverieOpenGL.h"

namespace Daydream
{
	class OpenGLRenderDevice;

	class OpenGLGuiRenderer : public GuiRenderer
	{
	public:
		OpenGLGuiRenderer(OpenGLRenderDevice* _device);
		~OpenGLGuiRenderer() override;

		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData) override;
	private:
		OpenGLRenderDevice* device;
		UniquePtr<Reverie::OpenGLRenderer> renderer;
	};
}
