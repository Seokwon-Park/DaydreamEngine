#include "DaydreamPCH.h"
#include "Swapchain.h"

#include "Daydream/Graphics/Core/Renderer.h"

namespace Daydream
{
	UniquePtr<Swapchain> Swapchain::Create(void* _osWindow, const SwapchainDesc& _desc)
    {
        return Renderer::GetRenderDevice()->CreateSwapchain(_osWindow, _desc);
    }
	void Swapchain::ResizeSwapchain(UInt32 _width, UInt32 _height)
	{
		isSwapchainResized = true;
		desc.width = _width;
		desc.height = _height;
	}
	Swapchain::Swapchain(const SwapchainDesc& _desc)
	{
		desc = _desc;
	}
}
