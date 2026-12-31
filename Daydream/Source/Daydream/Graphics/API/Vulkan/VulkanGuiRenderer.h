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

		bool IsValid() const { return renderer != nullptr; } // 만들지 못했으면 false

		void Prepare(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) override;
		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) override;
	private:
		UniquePtr<Reverie::VulkanRenderer> renderer;
	};
}
