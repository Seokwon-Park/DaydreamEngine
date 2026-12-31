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

		bool IsValid() const { return renderer != nullptr; } // 만들지 못했으면 false

		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) override;
	private:
		OpenGLRenderDevice* device;
		UniquePtr<Reverie::OpenGLRenderer> renderer;
	};
}
