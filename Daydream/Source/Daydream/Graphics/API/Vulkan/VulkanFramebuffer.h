#pragma once


#include "Daydream/Graphics/Resources/Framebuffer.h"
#include "VulkanRenderDevice.h"
#include "VulkanTexture.h"

namespace Daydream
{
	class VulkanSwapchain;

	//class VulkanFramebuffer : public Framebuffer
	//{
	//public:
	//	VulkanFramebuffer(VulkanRenderDevice* _device, VulkanRenderPass* _renderPass, const FramebufferDesc& _desc);
	//	VulkanFramebuffer(VulkanRenderDevice* _device, VulkanSwapchain* _swapchain, VulkanRenderPass* _renderPass, vk::Image _swapchainImage);

	//	virtual ~VulkanFramebuffer() override;
	//	
	//	virtual SharedPtr<Texture2D> GetColorAttachmentTexture(UInt32 _index) override;
	//	virtual SharedPtr<Texture2D> GetDepthAttachmentTexture() override { return depthAttachment; };
	//	virtual inline bool HasDepthAttachment() override { return depthAttachment != nullptr; }
	//	virtual void Recreate(UInt32 _newWidth, UInt32 _newHeight) override;
	//	/*virtual UInt32 ReadEntityHandleFromPixel(Int32 _mouseX, Int32 _mouseY) override;*/

	//	vk::Framebuffer GetFramebuffer() { return framebuffer.get(); }
	//	vk::Extent2D GetExtent() { return extent; }
	//	void CreateAttachments();
	//private:
	//	VulkanRenderDevice* device;
	//	VulkanRenderPass* vkRenderPass;
	//	
	//	vk::UniqueFramebuffer framebuffer;
	//	vk::Extent2D extent;
	//	vk::UniqueImageView swapchainImageView;
	//	Array<vk::ImageView> attachmentImageViews; 
	//	vk::ImageView depthStencilView;

	//	Array<SharedPtr<VulkanTexture2D>> colorAttachments;
	//	SharedPtr<VulkanTexture2D> depthAttachment;

	//	Array<SharedPtr<VulkanTexture2D>> oldAttachments;

	//	//SharedPtr<VulkanTexture2D> entityTexture;
	//	//vma::UniqueBuffer stagingBuffer;
	//	//vma::UniqueAllocation stagingBufferAllocation;

	//};
}