#include "DaydreamPCH.h"
#include "Swapchain.h"

namespace Daydream
{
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
