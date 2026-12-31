#include "DaydreamPCH.h"
#include "Daydream/Graphics/Core/RenderDevice.h"

#include "Daydream/Core/Window.h"

#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/Swapchain.h"
#include "Daydream/Graphics/Core/UploadQueue.h"

#include "Daydream/Graphics/API/OpenGL/OpenGLRenderDevice.h"
#include "Daydream/Graphics/API/DirectX11/D3D11RenderDevice.h"
#include "Daydream/Graphics/API/DirectX12/D3D12RenderDevice.h"
#include "Daydream/Graphics/API/Vulkan/VulkanRenderDevice.h"

#include "Daydream/Graphics/Cache/PipelineStateCache.h"
#include "Daydream/Graphics/Cache/SamplerCache.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"

#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	RenderDevice::RenderDevice()
	{
		deletionQueue = MakeUnique<DeletionQueue>();
		pipelineStateCache = MakeUnique<PipelineStateCache>(*this);
		samplerCache = MakeUnique<SamplerCache>(*this);
		uploadQueue = MakeUnique<UploadQueue>(*this);
	}

	RenderDevice::~RenderDevice() = default;

	GraphicsPipelineState* RenderDevice::RequestPipelineState(const GraphicsPipelineStateDesc& _desc)
	{
		return pipelineStateCache->Request(_desc);
	}

	Sampler* RenderDevice::RequestSampler(const SamplerDesc& _desc)
	{
		return samplerCache->Request(_desc);
	}

	void RenderDevice::ReportFailure(const String& _message)
	{
		{
			ScopedLock lock(reportMutex);
			if (reportedFailures.Contains(_message)) return;
			reportedFailures.Add(_message);
		}
		DAYDREAM_CORE_ERROR("[GPU] {}", _message);
	}

	void RenderDevice::ReportCreateFailure(const BufferDesc& _desc, const String& _reason)
	{
		ReportFailure(DreamTL::Format("Could not create a buffer of {} bytes: {}", _desc.size, _reason));
	}

	void RenderDevice::ReportCreateFailure(const TextureDesc& _desc, const String& _reason)
	{
		ReportFailure(DreamTL::Format("Could not create a {}x{} texture: {}", _desc.width, _desc.height, _reason));
	}

	void RenderDevice::ReportCreateFailure(const TextureViewDesc& _desc, const String& _reason)
	{
		const char* use = "read";
		if (_desc.type == TextureViewType::RenderTarget) use = "draw to";
		else if (_desc.type == TextureViewType::DepthStencil) use = "write the depth of";
		else if (_desc.type == TextureViewType::UnorderedAccess) use = "write to";
		ReportFailure(DreamTL::Format("Could not create a view to {} a texture: {}", use, _reason));
	}

	void RenderDevice::ReportCreateFailure(const GraphicsPipelineStateDesc& _desc, const String& _reason)
	{
		ReportFailure(DreamTL::Format("Could not create the pipeline {}: {}", _desc.shaderPipeline->GetAssetName(), _reason));
	}

	void RenderDevice::ReportLost(const String& _reason)
	{
		if (isLost.exchange(true)) return;   // 처음 이유가 진짜 이유다
		DAYDREAM_CORE_ERROR("[GPU] Nothing can be drawn any more: {}", _reason);
	}

	void RenderDevice::SetRecordingFrame(UInt32 _frame)
	{
		deletionQueue->SetRecordingFrame(_frame);
		uploadQueue->SetRecordingFrame(_frame);
	}

	void RenderDevice::ClearCaches()
	{
		pipelineStateCache->Clear();
		samplerCache->Clear();
	}

	UInt32 RenderDevice::GetAlignedRowPitch(UInt32 _width, RenderFormat _format) const
	{
		return _width * GraphicsUtility::GetRenderFormatSize(_format);
	}
	UniquePtr<RenderDevice> RenderDevice::Create(RendererAPIType _API)
	{
		switch (_API)
		{
		case RendererAPIType::None: return nullptr;
		case RendererAPIType::OpenGL: return MakeUnique<OpenGLRenderDevice>();
		case RendererAPIType::DirectX11: return MakeUnique<D3D11RenderDevice>();
		case RendererAPIType::DirectX12: return MakeUnique<D3D12RenderDevice>();
		case RendererAPIType::Vulkan: return MakeUnique<VulkanRenderDevice>();
		default: return nullptr;
		}
	}
}
