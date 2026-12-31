#include "DaydreamPCH.h"
#include "RenderGraphPreview.h"

#include "RenderGraph.h"
#include "Daydream/Graphics/Core/CommandRecorder.h"
#include "Daydream/Graphics/Core/FrameResources.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 PictureSize = 1024;
		constexpr RenderFormat PictureFormat = RenderFormat::R8G8B8A8_UNORM;
		constexpr RenderFormat RangeFormat = RenderFormat::R32G32B32A32_FLOAT;

		// Same layout as Preview in TexturePreview.hlsli
		struct PreviewConstants
		{
			Vector4 channels;
			Vector2 drawSize;
			Vector2 range;
			UInt32 isFitting = 0;
			UInt32 isDepth = 0;
			Float32 padding[2] = {};
		};

		GraphicsPipelineState* RequestPipeline(RenderDevice& _device, ShaderPipeline* _pipeline, RenderFormat _format)
		{
			GraphicsPipelineStateDesc desc;
			desc.InitWithShaderPipeline(_pipeline);
			desc.renderTargetFormats = { _format };
			return _device.RequestPipelineState(desc);
		}

		void DrawFullScreen(CommandRecorder& _recorder, FrameResources& _frameResources, const GraphicsPipelineState* _pipelineState,
			const RenderGraphBlackboard& _values, const Mesh* _quad, const Texture2DAllocation& _target, UInt32 _width, UInt32 _height)
		{
			RenderingInfo renderingInfo{};
			renderingInfo.renderArea.width = _width;
			renderingInfo.renderArea.height = _height;

			AttachmentDesc attachDesc{};
			attachDesc.view = _target.renderTargetView.Get();
			renderingInfo.colorAttachments.Add(attachDesc);

			_recorder.TransitionTextureState(_target.texture.Get(), ResourceState::RenderTarget);
			_recorder.BeginRendering(renderingInfo);
			_recorder.BindPipelineState(_pipelineState);
			if (_values.BindFor(_recorder, _frameResources, _pipelineState->GetShaderPipeline()))
			{
				_recorder.BindMesh(_quad);
				_recorder.DrawIndexed(_quad->GetIndexCount());
			}
			_recorder.EndRendering(renderingInfo);
			_recorder.TransitionTextureState(_target.texture.Get(), ResourceState::ShaderResource);
		}
	}

	RenderGraphPreview::RenderGraphPreview(RenderDevice& _device, FrameResources& _frameResources, const RenderGraphPreviewAssets& _assets)
		: device(_device), frameResources(_frameResources), assets(_assets)
	{
	}

	RenderGraphPreview::~RenderGraphPreview()
	{
		frameResources.GetTextures().ReturnAllocation(picture);
		frameResources.GetTextures().ReturnAllocation(range);
	}

	void RenderGraphPreview::Request(const RenderGraphPreviewDesc& _desc)
	{
		// The picture from the last frame is of something else.
		if (desc.pass != _desc.pass || desc.resource != _desc.resource || desc.isBefore != _desc.isBefore) isCaptured = false;

		desc = _desc;
		isRequested = true;
	}

	bool RenderGraphPreview::IsRequested(const String& _pass, const String& _resource, bool _isBefore) const
	{
		return isRequested && desc.isBefore == _isBefore && desc.pass == _pass && desc.resource == _resource;
	}

	void RenderGraphPreview::Capture(CommandRecorder& _recorder, const ResourceNode& _resource)
	{
		Texture2D* source = _resource.GetAllocation().texture.Get();
		if (source == nullptr || desc.width == 0 || desc.height == 0) return;

		Texture2DPool& textures = frameResources.GetTextures();
		if (picture.texture == nullptr)
		{
			picture = textures.AllocateTexture2DHandle(PictureSize, PictureSize, PictureFormat);
			range = textures.AllocateTexture2DHandle(1, 1, RangeFormat);
			previewPSO = RequestPipeline(device, assets.previewPipeline, PictureFormat);
			rangePSO = RequestPipeline(device, assets.rangePipeline, RangeFormat);
			if (picture.texture == nullptr || range.texture == nullptr || previewPSO == nullptr || rangePSO == nullptr)
			{
				textures.ReturnAllocation(picture);
				textures.ReturnAllocation(range);
				return;
			}
		}

		const Float32 sourceWidth = static_cast<Float32>(_resource.drawWidth);
		const Float32 sourceHeight = static_cast<Float32>(_resource.drawHeight);
		const Float32 scale = Math::Min(Math::Min(desc.width, PictureSize) / sourceWidth, Math::Min(desc.height, PictureSize) / sourceHeight);
		drawWidth = Math::Max(1U, static_cast<UInt32>(sourceWidth * scale + 0.5f));
		drawHeight = Math::Max(1U, static_cast<UInt32>(sourceHeight * scale + 0.5f));

		PreviewConstants constants;
		constants.channels = desc.channels;
		constants.drawSize = Vector2(sourceWidth, sourceHeight);
		constants.range = Vector2(desc.black, desc.white);
		constants.isFitting = desc.isFitting ? 1 : 0;
		constants.isDepth = GraphicsUtility::IsDepthFormat(_resource.format) ? 1 : 0;

		RenderGraphBlackboard values;
		values.SetConstant("Preview", constants);
		values.SetTexture("SourceTexture", source);
		values.SetTexture("RangeTexture", range.texture.Get());

		// The graph sets the state again for every pass, so the source can stay like this.
		_recorder.TransitionTextureState(source, ResourceState::ShaderResource);
		// Drawn even when it is not used: the shader still expects a readable texture there.
		DrawFullScreen(_recorder, frameResources, rangePSO, values, assets.quadMesh, range, 1, 1);
		DrawFullScreen(_recorder, frameResources, previewPSO, values, assets.quadMesh, picture, drawWidth, drawHeight);
		isCaptured = true;
	}
}
