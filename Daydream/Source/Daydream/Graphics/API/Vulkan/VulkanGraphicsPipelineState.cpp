#include "DaydreamPCH.h"
#include "VulkanGraphicsPipelineState.h"

#include "VulkanSwapchain.h"
#include "VulkanUtility.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

#include "VulkanTexture.h"
#include "VulkanShader.h"

namespace Daydream
{
	vk::DescriptorType ToVkDescType(ShaderReflectionDataType _type)
	{
		switch (_type)
		{
		case ShaderReflectionDataType::ConstantBuffer:
			return vk::DescriptorType::eUniformBuffer;
			break;
		case ShaderReflectionDataType::StructuredBuffer:
			return vk::DescriptorType::eStorageBuffer;
			break;
		case ShaderReflectionDataType::Texture:
			return vk::DescriptorType::eCombinedImageSampler;
			break;
		default:
			break;
		}
		DAYDREAM_CORE_ASSERT(false, "Wrong type")
			return {};
	}

	VulkanGraphicsPipelineState::VulkanGraphicsPipelineState(VulkanRenderDevice* _device, const GraphicsPipelineStateDesc& _desc)
		:GraphicsPipelineState(_desc)
	{
		device = _device;

		vk::VertexInputBindingDescription vertexInputdesc;
		vertexInputdesc.binding = 0;
		vertexInputdesc.stride = 0;
		vertexInputdesc.inputRate = vk::VertexInputRate::eVertex;

		UInt32 offset = 0;
		Array<vk::VertexInputAttributeDescription> attribDescArray;
		for (const auto& info : shaderPipeline->GetInputLayoutData())
		{
			vk::VertexInputAttributeDescription attribDesc{};
			attribDesc.location = info.location;
			attribDesc.binding = 0;
			attribDesc.format = GraphicsUtility::Vulkan::ConvertToVkFormat(info.format);
			attribDesc.offset = offset;

			offset += (UInt32)info.size;
			vertexInputdesc.stride += (UInt32)info.size;

			attribDescArray.Add(attribDesc);
		}

		for (Shader* shader : shaderPipeline->GetShaders())
		{
			VulkanShader* vulkanShader = Cast<VulkanShader*>(shader);

			vk::PipelineShaderStageCreateInfo shaderStageInfo{};
			shaderStageInfo.module = vulkanShader->GetVkShaderModule();
			shaderStageInfo.pName = GraphicsUtility::GetShaderEntryPointName(shader->GetType());
			shaderStageInfo.stage = GraphicsUtility::Vulkan::ConvertToShaderStageFlagBit(shader->GetType());

			shaderStages.Add(shaderStageInfo);
		}

		UInt32 setCount = shaderPipeline->GetSetCount();
		Array<Array<vk::DescriptorSetLayoutBinding>> setBindings(setCount);
		for (const auto& [name, data] : shaderPipeline->GetShaderBindingMap())
		{
			vk::DescriptorSetLayoutBinding binding = {};
			binding.binding = data.binding;
			binding.descriptorType = ToVkDescType(data.shaderResourceType);
			binding.descriptorCount = 1;
			binding.stageFlags = GraphicsUtility::Vulkan::ConvertToShaderStageFlags(data.stages);
			binding.pImmutableSamplers = nullptr;
			setBindings[data.set].Add(binding);
		}

		//descriptorSetLayouts.resize(setCount);

		for (const auto& bindings : setBindings)
		{
			//Array<vk::DescriptorBindingFlags> bindingFlags(bindings.size(), vk::DescriptorBindingFlagBits::eUpdateAfterBind);

			//vk::DescriptorSetLayoutBindingFlagsCreateInfo extendedInfo{};
			//extendedInfo.bindingCount = (UInt32)bindingFlags.size();
			//extendedInfo.pBindingFlags = bindingFlags.data();

			vk::DescriptorSetLayoutCreateInfo layoutCreateInfo{};
			//layoutCreateInfo.pNext = &extendedInfo; // 확장 정보 연결!
			layoutCreateInfo.bindingCount = Cast<UInt32>(bindings.Size());
			layoutCreateInfo.pBindings = bindings.Data();
			layoutCreateInfo.flags = /*vk::DescriptorSetLayoutCreateFlagBits::eUpdateAfterBindPool |*/
				vk::DescriptorSetLayoutCreateFlagBits::ePushDescriptor;

			descriptorSetLayouts.Add(device->GetDevice().createDescriptorSetLayoutUnique(layoutCreateInfo));
		}

		rawDescriptorSetLayouts.Clear();
		for (const auto& uniqueLayout : descriptorSetLayouts)
		{
			rawDescriptorSetLayouts.Add(uniqueLayout.get());
		}

		Array<vk::DynamicState> dynamicStates =
		{
			vk::DynamicState::eViewport,
			vk::DynamicState::eScissor,
		};

		vk::PipelineDynamicStateCreateInfo dynamicState{};
		dynamicState.dynamicStateCount = static_cast<UInt32>(dynamicStates.Size());
		dynamicState.pDynamicStates = dynamicStates.Data();

		vk::PipelineViewportStateCreateInfo viewportState{};
		viewportState.viewportCount = 1;
		viewportState.scissorCount = 1;

		vk::PipelineVertexInputStateCreateInfo vertexInputInfo{};
		vertexInputInfo.vertexBindingDescriptionCount = 1;
		vertexInputInfo.pVertexBindingDescriptions = &vertexInputdesc; // Optional
		vertexInputInfo.vertexAttributeDescriptionCount = static_cast<UInt32>(attribDescArray.Size());
		vertexInputInfo.pVertexAttributeDescriptions = attribDescArray.Data(); // Optional

		vk::PipelineInputAssemblyStateCreateInfo inputAssembly{};
		inputAssembly.topology = vk::PrimitiveTopology::eTriangleList;
		inputAssembly.primitiveRestartEnable = VK_FALSE;


		vk::PipelineRasterizationStateCreateInfo rasterizer = GraphicsUtility::Vulkan::TranslateToVkRasterizationStateCreateInfo(_desc.rasterizerState);
		//vk::PipelineRasterizationStateCreateInfo rasterizer{};
		//rasterizer.depthClampEnable = VK_FALSE;
		//rasterizer.rasterizerDiscardEnable = VK_FALSE;
		//rasterizer.polygonMode = vk::PolygonMode::eFill;
		//rasterizer.lineWidth = 1.0f;
		//rasterizer.cullMode = vk::CullModeFlagBits::eBack;
		//rasterizer.frontFace = vk::FrontFace::eClockwise;
		//rasterizer.depthBiasEnable = VK_FALSE;
		//rasterizer.depthBiasConstantFactor = 0.0f; // Optional
		//rasterizer.depthBiasClamp = 0.0f; // Optional
		//rasterizer.depthBiasSlopeFactor = 0.0f; // Optional

		vk::PipelineMultisampleStateCreateInfo multisampling{};
		multisampling.sampleShadingEnable = VK_FALSE;
		multisampling.rasterizationSamples = vk::SampleCountFlagBits::e1;
		multisampling.minSampleShading = 1.0f; // Optional
		multisampling.pSampleMask = nullptr; // Optional
		multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
		multisampling.alphaToOneEnable = VK_FALSE; // Optional

		vk::PipelineColorBlendAttachmentState colorBlendAttachment{};
		colorBlendAttachment.colorWriteMask = vk::ColorComponentFlagBits::eR
			| vk::ColorComponentFlagBits::eG
			| vk::ColorComponentFlagBits::eB
			| vk::ColorComponentFlagBits::eA;
		colorBlendAttachment.blendEnable = VK_FALSE;
		//colorBlendAttachment.srcColorBlendFactor = vk::BlendFactor::eOne; // Optional
		//colorBlendAttachment.dstColorBlendFactor = vk::BlendFactor::eZero; // Optional
		//colorBlendAttachment.colorBlendOp = vk::BlendOp::eAdd; // Optional
		//colorBlendAttachment.srcAlphaBlendFactor = vk::BlendFactor::eOne; // Optional
		//colorBlendAttachment.dstAlphaBlendFactor = vk::BlendFactor::eZero; // Optional
		//colorBlendAttachment.alphaBlendOp = vk::BlendOp::eAdd; // Optional

		UInt32 colorAttachmentCount = (UInt32)desc.renderTargetFormats.Size();

		Array<vk::PipelineColorBlendAttachmentState> blendAttachmentStates;
		blendAttachmentStates.Resize(colorAttachmentCount, colorBlendAttachment);

		vk::PipelineColorBlendStateCreateInfo colorBlending{};
		colorBlending.logicOpEnable = VK_FALSE;
		colorBlending.logicOp = vk::LogicOp::eCopy; // Optional
		colorBlending.attachmentCount = colorAttachmentCount;
		colorBlending.pAttachments = blendAttachmentStates.Data();
		colorBlending.blendConstants[0] = 0.0f; // Optional
		colorBlending.blendConstants[1] = 0.0f; // Optional
		colorBlending.blendConstants[2] = 0.0f; // Optional
		colorBlending.blendConstants[3] = 0.0f; // Optional

		vk::PipelineDepthStencilStateCreateInfo depthStencil = GraphicsUtility::Vulkan::TranslateToVkDepthStencilStateCreateInfo(_desc.depthStencilState);


		vk::PipelineLayoutCreateInfo pipelineLayoutInfo{};
		pipelineLayoutInfo.setLayoutCount = static_cast<UInt32>(rawDescriptorSetLayouts.Size()); // Optional
		pipelineLayoutInfo.pSetLayouts = rawDescriptorSetLayouts.Data(); // Optional
		pipelineLayoutInfo.pushConstantRangeCount = 0; // Optional
		pipelineLayoutInfo.pPushConstantRanges = nullptr; // Optional

		pipelineLayout = device->GetDevice().createPipelineLayoutUnique(pipelineLayoutInfo);

		vk::PipelineRenderingCreateInfo renderingInfo{};
		Array<vk::Format> colorFormats(colorAttachmentCount);

		for (UInt32 i = 0; i < colorFormats.Size(); i++)
		{
			colorFormats[i] = GraphicsUtility::Vulkan::ConvertToVkFormat(desc.renderTargetFormats[i]);
		}
		renderingInfo.colorAttachmentCount = colorAttachmentCount;
		renderingInfo.pColorAttachmentFormats = colorFormats.Data();
		renderingInfo.depthAttachmentFormat = GraphicsUtility::IsDepthFormat(desc.depthStencilFormat) ?
			GraphicsUtility::Vulkan::ConvertToVkFormat(desc.depthStencilFormat) : vk::Format::eUndefined;

		renderingInfo.stencilAttachmentFormat = GraphicsUtility::IsStencilFormat(desc.depthStencilFormat) ?
			GraphicsUtility::Vulkan::ConvertToVkFormat(desc.depthStencilFormat) : vk::Format::eUndefined;

		vk::GraphicsPipelineCreateInfo pipelineInfo{};
		pipelineInfo.stageCount = (UInt32)shaderStages.Size();
		pipelineInfo.pStages = shaderStages.Data();
		pipelineInfo.pVertexInputState = &vertexInputInfo;
		pipelineInfo.pInputAssemblyState = &inputAssembly;
		pipelineInfo.pViewportState = &viewportState;
		pipelineInfo.pRasterizationState = &rasterizer;
		pipelineInfo.pMultisampleState = &multisampling;
		pipelineInfo.pDepthStencilState = &depthStencil; // Optional
		pipelineInfo.pColorBlendState = &colorBlending;
		pipelineInfo.pDynamicState = &dynamicState;
		pipelineInfo.layout = pipelineLayout.get();
		pipelineInfo.renderPass = VK_NULL_HANDLE;
		pipelineInfo.subpass = 0;
		pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional
		pipelineInfo.basePipelineIndex = -1; // Optional
		pipelineInfo.pNext = &renderingInfo;

		vk::ResultValue<vk::UniquePipeline> resultValue = device->GetDevice().createGraphicsPipelineUnique({}, pipelineInfo);
		pipeline = std::move(resultValue.value);
	}

	VulkanGraphicsPipelineState::~VulkanGraphicsPipelineState()
	{
	}
	//SharedPtr<Material> VulkanPipelineState::CreateMaterial()
	//{
	//	return MakeShared<VulkanMaterial>(device, this);
	//}
}
