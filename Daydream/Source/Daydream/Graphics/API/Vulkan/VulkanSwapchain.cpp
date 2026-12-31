#include "DaydreamPCH.h"
#include "VulkanSwapchain.h"

#include "VulkanUtility.h"

namespace Daydream
{
	VulkanSwapchain::VulkanSwapchain(VulkanRenderDevice* _device, void* _osWindow, const SwapchainDesc& _desc)
		:Swapchain(_desc)
	{
		device = _device;
		desc = _desc;
		VkSurfaceKHR tempSurface = VK_NULL_HANDLE;
#if defined(DAYDREAM_PLATFORM_WINDOWS)
		VkWin32SurfaceCreateInfoKHR createInfo{ VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR };
		createInfo.hinstance = GetModuleHandleW(nullptr);
		createInfo.hwnd = static_cast<HWND>(_osWindow);
		VkResult result = vkCreateWin32SurfaceKHR(device->GetInstance(), &createInfo, nullptr, &tempSurface);
#else
#error "Creating a Vulkan surface is not implemented for this platform."
#endif
		if (result != VK_SUCCESS)
		{
			throw std::runtime_error("Failed to create window surface!");
		}

		surface = vk::UniqueSurfaceKHR(tempSurface, vk::detail::ObjectDestroy<vk::Instance, vk::detail::DispatchLoaderDynamic>(device->GetInstance()));

		CreateSwapchain();
		CreateCommandLists();

		CreateBackBufferView();
	}
	void VulkanSwapchain::CreateSwapchain()
	{
		SwapchainSupportDetails SwapchainSupport = device->QuerySwapchainSupport(*surface);
		if (SwapchainSupport.formats.IsEmpty() || SwapchainSupport.presentModes.IsEmpty())
		{
			throw std::runtime_error("GPU has no supported formats or presentmodes");
		}

		surfaceFormat = ChooseSwapSurfaceFormat(SwapchainSupport.formats, desc.format);
		presentMode = ChooseSwapPresentMode(SwapchainSupport.presentModes);
		format = surfaceFormat.format;
		extent = ChooseSwapExtent(SwapchainSupport.capabilities);

		imageCount = desc.imageCount;

		// 서피스 제한 확인
		if (imageCount < SwapchainSupport.capabilities.minImageCount)
		{
			imageCount = SwapchainSupport.capabilities.minImageCount;
		}

		if (SwapchainSupport.capabilities.maxImageCount > 0 && imageCount > SwapchainSupport.capabilities.maxImageCount)
		{
			imageCount = SwapchainSupport.capabilities.maxImageCount;
		}

		canPresent = extent.width > 0 && extent.height > 0;

		// 창 크기는 메인 스레드에서 그사이 또 바뀌었을 수 있다. 이미지보다 넓게 그리면 GPU가 멈출 수 있으므로 실제 크기에 맞춘다
		desc.width = canPresent ? extent.width : 1;
		desc.height = canPresent ? extent.height : 1;
		if (!canPresent)
		{
			return;
		}

		vk::SwapchainCreateInfoKHR createInfo{};
		createInfo.surface = *surface;
		createInfo.minImageCount = imageCount;
		createInfo.imageFormat = format;
		createInfo.imageColorSpace = surfaceFormat.colorSpace;
		createInfo.imageExtent = extent;
		createInfo.imageArrayLayers = 1;
		createInfo.imageUsage = vk::ImageUsageFlagBits::eColorAttachment;
		canCopy = static_cast<bool>(SwapchainSupport.capabilities.supportedUsageFlags & vk::ImageUsageFlagBits::eTransferSrc);
		if (canCopy) createInfo.imageUsage |= vk::ImageUsageFlagBits::eTransferSrc;
		createInfo.imageSharingMode = vk::SharingMode::eExclusive;
		createInfo.preTransform = SwapchainSupport.capabilities.currentTransform;
		createInfo.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque;
		createInfo.presentMode = presentMode;
		createInfo.clipped = VK_TRUE;
		createInfo.oldSwapchain = *swapchain;

		vk::SwapchainKHR newSwapchain;

		newSwapchain = device->GetDevice().createSwapchainKHR(createInfo);

		//swapchain.release();

		swapchain = vk::UniqueSwapchainKHR(newSwapchain, vk::detail::ObjectDestroy<vk::Device, vk::detail::DispatchLoaderDynamic>(device->GetDevice()));

		swapchainImages = ToArray(device->GetDevice().getSwapchainImagesKHR(swapchain.get()));
			
	}
	void VulkanSwapchain::CreateCommandLists()
	{
		// 겹쳐 그리는 프레임의 수만큼 둔다. 버퍼를 다시 쓰거나 지우는 시점이 이 수에 맞춰져 있으므로,
		// 드라이버가 스왑체인 이미지를 더 많이 주더라도 늘리지 않는다
		commandLists.Resize(desc.imageCount);
		imageAvailableSemaphores.Resize(desc.imageCount);
		for (UInt32 i = 0; i < desc.imageCount; i++)
		{
			commandLists[i] = MakeShared<VulkanRenderCommandList>(device);
			imageAvailableSemaphores[i] = device->GetDevice().createSemaphoreUnique({});
		}
	}

	VulkanSwapchain::~VulkanSwapchain()
	{
		vkDeviceWaitIdle(device->GetDevice()); // GetDevice().waitIdle은 장치가 멈췄으면 예외를 던진다
	}
	void VulkanSwapchain::SetVSync(bool _enabled)
	{
		if (desc.isVSync == _enabled) return;

		// 표시 방식은 스왑체인을 만들 때 정해지므로 다음 BeginFrame에서 다시 만든다
		desc.isVSync = _enabled;
		isSwapchainResized = true;
	}
	void VulkanSwapchain::Present()
	{
		//EndFrame();

		const UInt32 nextFrame = (currentFrame + 1) % static_cast<UInt32>(commandLists.Size());
		if (!canPresent)
		{
			currentFrame = nextFrame;
			return;
		}

		vk::PresentInfoKHR presentInfo{};
		presentInfo.waitSemaphoreCount = 1;
		presentInfo.pWaitSemaphores = &renderFinishedSemaphores[imageIndex].get();

		//vk::SwapchainKHR Swapchains[] = { swapchain };
		presentInfo.swapchainCount = 1;
		presentInfo.pSwapchains = &swapchain.get();
		presentInfo.pImageIndices = &imageIndex;

		try
		{
			vk::Result result = device->GetGraphicsQueue().presentKHR(presentInfo);
		}
		catch (const vk::OutOfDateKHRError&)
		{
			ResizeSwapchain();
		}

		currentFrame = nextFrame;
	}

	void VulkanSwapchain::BeginFrame()
	{
		// 이 자리를 쓰던 프레임이 끝나기를 먼저 기다린다. 그래야 아래에서 imageAvailableSemaphore도 다시 쓸 수 있다
		currentCommandBuffer = commandLists[currentFrame]->GetVkCommandBuffer();
		commandLists[currentFrame]->Begin();

		if (isSwapchainResized || !canPresent)
		{
			ResizeSwapchain();
			isSwapchainResized = false;
		}

		//이미지를 GPU에 요청. 사용가능한 이미지의 인덱스를 imageIndex로 전달하고 imageAvailableSemaphore에 신호를 전달하라는 명령
		vk::Result result = AcquireImage();

		// 그리는 사이에 창 크기가 바뀌면 이미지를 받지 못하므로, 새로 만들고 다시 요청한다
		constexpr int MaxRetries = 3;
		for (int i = 0; i < MaxRetries && result == vk::Result::eErrorOutOfDateKHR; i++)
		{
			ResizeSwapchain();
			result = AcquireImage();
		}
		GraphicsUtility::Vulkan::ThrowIfFailed(result, "get the picture of the window");

		vk::ImageMemoryBarrier barrier{};
		barrier.image = backBufferTextures[imageIndex]->GetVkImage();
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.subresourceRange.aspectMask = vk::ImageAspectFlagBits::eColor;
		barrier.subresourceRange.baseArrayLayer = 0;
		barrier.subresourceRange.layerCount = 1;
		barrier.subresourceRange.baseMipLevel = 0;
		barrier.subresourceRange.levelCount = 1;
		barrier.oldLayout = vk::ImageLayout::eUndefined;
		barrier.newLayout = vk::ImageLayout::eColorAttachmentOptimal;
		barrier.srcAccessMask = vk::AccessFlagBits::eNone;
		barrier.dstAccessMask = vk::AccessFlagBits::eColorAttachmentWrite;

		// commandBuffer의 멤버 함수 pipelineBarrier 호출
		currentCommandBuffer.pipelineBarrier(
			vk::PipelineStageFlagBits::eBottomOfPipe,
			vk::PipelineStageFlagBits::eColorAttachmentOutput,
			{},
			0, nullptr,
			0, nullptr,
			1, &barrier
		);

	}

	vk::Result VulkanSwapchain::AcquireImage()
	{
		if (!canPresent)
		{
			imageIndex = 0;
			return vk::Result::eSuccess;
		}
		return device->GetDevice().acquireNextImageKHR(swapchain.get(), UINT64_MAX, imageAvailableSemaphores[currentFrame].get(), VK_NULL_HANDLE, &imageIndex);
	}

	void VulkanSwapchain::EndFrame()
	{
		vk::ImageMemoryBarrier barrier{};
		barrier.image = backBufferTextures[imageIndex]->GetVkImage();
		barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
		barrier.subresourceRange.aspectMask = vk::ImageAspectFlagBits::eColor;
		barrier.subresourceRange.baseArrayLayer = 0;
		barrier.subresourceRange.layerCount = 1;
		barrier.subresourceRange.baseMipLevel = 0;
		barrier.subresourceRange.levelCount = 1;
		barrier.oldLayout = vk::ImageLayout::eColorAttachmentOptimal;
		barrier.newLayout = vk::ImageLayout::ePresentSrcKHR;
		barrier.srcAccessMask = vk::AccessFlagBits::eColorAttachmentWrite;
		barrier.dstAccessMask = vk::AccessFlagBits::eNone;

		// commandBuffer의 멤버 함수 pipelineBarrier 호출
		currentCommandBuffer.pipelineBarrier(
			vk::PipelineStageFlagBits::eColorAttachmentOutput,
			vk::PipelineStageFlagBits::eBottomOfPipe,
			{},
			0, nullptr,
			0, nullptr,
			1, &barrier
		);

		auto fence = commandLists[currentFrame]->GetVkFence();
		currentCommandBuffer.end();

		vk::SubmitInfo submitInfo{};

		vk::PipelineStageFlags waitStages[] = { vk::PipelineStageFlagBits::eColorAttachmentOutput };
		submitInfo.waitSemaphoreCount = canPresent ? 1 : 0; // 화면에 내지 않으면 기다리거나 알릴 상대가 없다
		//이 세마포어들에 신호가 다 와야 Submit을 한다.
		submitInfo.pWaitSemaphores = &imageAvailableSemaphores[currentFrame].get();
		submitInfo.pWaitDstStageMask = waitStages;
		submitInfo.commandBufferCount = 1;

		submitInfo.pCommandBuffers = &currentCommandBuffer;

		//렌더링이 끝나면 여기다가 신호를 보내라.
		//VkSemaphore signalSemaphores[] = { renderFinishedSemaphore };
		submitInfo.signalSemaphoreCount = canPresent ? 1 : 0;
		submitInfo.pSignalSemaphores = &renderFinishedSemaphores[imageIndex].get();

		vk::Result result = device->GetGraphicsQueue().submit(1, &submitInfo, fence);
		GraphicsUtility::Vulkan::ThrowIfFailed(result, "send the frame to the GPU");
	}

	void VulkanSwapchain::ResizeSwapchain()
	{
		device->GetDevice().waitIdle();

		backBufferTextures.Clear();
		backBufferRTVs.Clear();

		swapchainImages.Clear();
		swapchain.reset();
		CreateSwapchain();

		CreateBackBufferView();
	}

	vk::SurfaceFormatKHR VulkanSwapchain::ChooseSwapSurfaceFormat(const Array<vk::SurfaceFormatKHR>& _availableFormats, RenderFormat _desiredFormat)
	{
		vk::Format desiredFormat = GraphicsUtility::Vulkan::ConvertToVkFormat(_desiredFormat);
		for (const vk::SurfaceFormatKHR& availableFormat : _availableFormats)
		{
			if (availableFormat.format == desiredFormat && availableFormat.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear)
			{
				return availableFormat;
			}
		}

		return _availableFormats[0];
	}
	vk::PresentModeKHR VulkanSwapchain::ChooseSwapPresentMode(const Array<vk::PresentModeKHR>& _availablePresentModes)
	{
		// Fifo는 모니터 주사율에 맞춰 기다린다. 모든 장치가 지원한다
		if (desc.isVSync) return vk::PresentModeKHR::eFifo;

		// Mailbox는 기다리지 않고 화면도 찢어지지 않는다. Immediate는 찢어질 수 있다
		for (const vk::PresentModeKHR wanted : { vk::PresentModeKHR::eMailbox, vk::PresentModeKHR::eImmediate })
		{
			for (const vk::PresentModeKHR available : _availablePresentModes)
			{
				if (available == wanted) return available;
			}
		}

		return vk::PresentModeKHR::eFifo;
	}
	vk::Extent2D VulkanSwapchain::ChooseSwapExtent(const vk::SurfaceCapabilitiesKHR& _capabilities)
	{
		if (_capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
			return _capabilities.currentExtent;
		}
		else {
			vk::Extent2D actualExtent = {
				Cast<UInt32>(desc.width),
				Cast<UInt32>(desc.height)
			};

			actualExtent.width = Math::Clamp(actualExtent.width, _capabilities.minImageExtent.width, _capabilities.maxImageExtent.width);
			actualExtent.height = Math::Clamp(actualExtent.height, _capabilities.minImageExtent.height, _capabilities.maxImageExtent.height);

			return actualExtent;
		}
	}


	void VulkanSwapchain::CreateBackBufferView()
	{
		TextureDesc textureDesc{};
		textureDesc.width = desc.width;
		textureDesc.height = desc.height;
		textureDesc.mipLevels = 1;
		textureDesc.sampleCount = 1;
		textureDesc.format = desc.format;
		textureDesc.textureUsage = TextureUsage::RenderTarget;
		textureDesc.type = TextureType::Texture2D;

		TextureViewDesc viewDesc;
		viewDesc.format = desc.format;
		viewDesc.type = TextureViewType::RenderTarget;

		// 화면에 내는 일이 끝났는지는 그 이미지를 다시 받을 때에야 알 수 있으므로 이미지마다 하나씩 둔다.
		// 드라이버가 부탁한 것보다 이미지를 많이 줄 수 있다
		const UInt32 backBufferCount = canPresent ? static_cast<UInt32>(swapchainImages.Size()) : 1;
		renderFinishedSemaphores.Clear();
		for (UInt32 i = 0; i < backBufferCount; i++)
		{
			renderFinishedSemaphores.Add(device->GetDevice().createSemaphoreUnique({}));
		}

		if (!canPresent)
		{
			backBufferTextures.Add(MakeShared<VulkanGPUTexture>(device, textureDesc));
			backBufferTextures[0]->SetState(ResourceState::RenderTarget);
			backBufferRTVs.Add(MakeShared<VulkanTextureView>(device, backBufferTextures[0].Get(), viewDesc));
			return;
		}

		backBufferTextures.Resize(backBufferCount);
		backBufferRTVs.Resize(backBufferCount);
		for (UInt32 i = 0; i < backBufferCount; i++)
		{
			backBufferTextures[i] = MakeShared<VulkanGPUTexture>(device, textureDesc, swapchainImages[i]);
			backBufferTextures[i]->SetState(ResourceState::RenderTarget);
			backBufferRTVs[i] = MakeShared<VulkanTextureView>(device, backBufferTextures[i].Get(), viewDesc);
		}
	}
}
