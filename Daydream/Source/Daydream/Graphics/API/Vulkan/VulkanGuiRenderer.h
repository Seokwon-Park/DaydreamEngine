#pragma once
#include "Daydream/Gui/GuiRenderer.h"
#include "ReverieVulkan.h"

namespace Daydream
{
	class VulkanRenderDevice;

	class VulkanGuiRenderer : public GuiRenderer
	{
	public:
		VulkanGuiRenderer(VulkanRenderDevice* _device);

		void Prepare(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData) override;
		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData) override;
	private:
		UniquePtr<Reverie::VulkanRenderer> renderer;
	};
}
