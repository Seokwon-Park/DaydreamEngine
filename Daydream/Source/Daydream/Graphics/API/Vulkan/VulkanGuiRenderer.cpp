#include "DaydreamPCH.h"
#include "VulkanGuiRenderer.h"

#include "VulkanRenderCommandList.h"
#include "VulkanRenderDevice.h"
#include "VulkanUtility.h"

#include "Daydream/Graphics/Core/Renderer.h"

namespace Daydream
{
	VulkanGuiRenderer::VulkanGuiRenderer(VulkanRenderDevice* _device)
		: renderer(MakeUnique<Reverie::VulkanRenderer>())
	{
		Reverie::VulkanRendererDesc desc;
		desc.getInstanceProcAddr = vkGetInstanceProcAddr;
		desc.instance = _device->GetInstance();
		desc.physicalDevice = _device->GetPhysicalDevice();
		desc.device = _device->GetDevice();
		desc.colorFormat = static_cast<VkFormat>(GraphicsUtility::Vulkan::ConvertToVkFormat(RenderFormat::R8G8B8A8_UNORM)); // 스왑체인의 형식
		desc.framesInFlight = Renderer::MaxFramesInFlight;
		const bool initialized = renderer->Initialize(desc);
		if (!initialized)
		{
			_device->ReportFailure("Could not create what draws the GUI");
			renderer = nullptr;
		}
	}

	void VulkanGuiRenderer::Prepare(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		renderer->Prepare(_drawData, Cast<VulkanRenderCommandList*>(_activeCommandList)->GetVkCommandBuffer(), _target);
	}

	void VulkanGuiRenderer::Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		renderer->Render(_drawData, Cast<VulkanRenderCommandList*>(_activeCommandList)->GetVkCommandBuffer());
	}
}
