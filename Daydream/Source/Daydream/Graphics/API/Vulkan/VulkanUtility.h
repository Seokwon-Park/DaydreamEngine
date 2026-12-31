#pragma once

#include "vulkan/vulkan.hpp"
#include "vk_mem_alloc.hpp"

#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"
#include "Daydream/Graphics/Resources/Sampler.h"
#include "Daydream/Graphics/States/RasterizerState.h"
#include "Daydream/Graphics/States/BlendState.h"
#include "Daydream/Graphics/States/DepthStencilState.h"


namespace Daydream::GraphicsUtility::Vulkan
{
	// What a resource state means to a barrier: the stages that use it, and how.
	struct StageAndAccess
	{
		vk::PipelineStageFlags stage;
		vk::AccessFlags access;
	};
	// 포인터를 받는 vulkan.hpp 함수는 예외를 던지지 않고 결과를 돌려준다. 렌더 명령에서 던지면 RenderCommandQueue가 받아 그리기를 멈춘다
	void ThrowIfFailed(vk::Result _result, const char* _action);

	StageAndAccess ConvertToVulkanStageAndAccess(ResourceState _state);
	vk::ImageLayout ConvertToVulkanImageLayout(ResourceState _state);
	vk::ImageAspectFlags GetImageAspectFlags(RenderFormat _format);

	vk::BufferCreateInfo ConvertToVkImageCreateInfo(const BufferDesc& _desc);
	vma::AllocationCreateInfo ConvertToVMAAllocationInfo(const BufferDesc& _desc);

	vk::ImageCreateInfo ConvertToVulkanCreateInfo(const TextureDesc& _desc);
	vma::AllocationCreateInfo ConvertToVMAAllocationInfo(const TextureDesc& _desc);

	vk::AttachmentLoadOp ConvertToLoadOp(AttachmentLoadOp op);
	vk::AttachmentStoreOp ConvertToStoreOp(AttachmentStoreOp op);

	vk::Format ConvertToVkFormat(RenderFormat _format);
	vk::ShaderStageFlagBits ConvertToShaderStageFlagBit(ShaderType _type);
	vk::ShaderStageFlags ConvertToShaderStageFlags(ShaderStage _stages);
	vk::ImageUsageFlags ConvertToVkImageUsageFlags(TextureUsage usageFlags);

	vk::SamplerAddressMode ConvertToVkAddressMode(WrapMode _wrapMode);
	vk::Filter ConvertToVkFilter(FilterMode _filter);
	vk::SamplerMipmapMode ConvertToVkMipmapMode(FilterMode _mipMapFilter);
	vk::CompareOp ConvertToVkCompareOp(ComparisonFunc _func);

	vk::CullModeFlags ConvertToVkCullMode(const CullMode& _cullMode);
	vk::PolygonMode ConvertToVkFillMode(const FillMode& _fillMode);

	vk::CompareOp ConvertToVkCompareOp(const CompareFunction& _compareFunc);
	vk::StencilOp ConvertToVkStencilOp(const StencilOperation& _stencilOp);
	vk::StencilOpState ConvertToVkStencilOpState(const StencilOperationDesc& _opDesc, UInt8 _readMask, UInt8 _writeMask);

	vk::SamplerCreateInfo TranslateToVkSamplerCreateInfo(const SamplerDesc& _desc);
	vk::PipelineRasterizationStateCreateInfo TranslateToVkRasterizationStateCreateInfo(const RasterizerStateDesc& _desc);
	vk::PipelineDepthStencilStateCreateInfo TranslateToVkDepthStencilStateCreateInfo(const DepthStencilStateDesc& _desc);
	vk::PipelineColorBlendAttachmentState ConvertToVkBlendAttachmentState(const BlendStateDesc& _desc);

}