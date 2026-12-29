#pragma once

#include "Daydream/Graphics/Pools/TexturePool/Texture2DAllocation.h"

namespace Daydream
{
	class CommandRecorder;
	class FrameResources;
	class GraphicsPipelineState;
	class Mesh;
	class RenderDevice;
	class ShaderPipeline;
	struct ResourceNode;

	// What the preview is drawn with. They have to outlive the RenderGraphPreview.
	struct RenderGraphPreviewAssets
	{
		ShaderPipeline* previewPipeline = nullptr;
		ShaderPipeline* rangePipeline = nullptr;
		const Mesh* quadMesh = nullptr;
	};

	struct RenderGraphPreviewDesc
	{
		String pass;
		String resource;
		bool isBefore = false;   // The texture as it is right before the pass, not right after it

		// The picture is as large as fits in here
		UInt32 width = 0;
		UInt32 height = 0;

		Vector4 channels = Vector4(1.0f, 1.0f, 1.0f, 0.0f);   // 1 for the ones to show. A single one is shown in gray
		bool isFitting = false;   // Black and white are the lowest and highest value in the texture, instead of the two below. Where nothing was drawn does not count for depth
		Float32 black = 0.0f;
		Float32 white = 1.0f;
	};

	// Shows one texture of a render graph as it was at one point of the frame.
	// Later passes draw over the texture or reuse its memory, so the picture is drawn in the middle of the frame.
	class RenderGraphPreview
	{
	public:
		RenderGraphPreview(RenderDevice& _device, FrameResources& _frameResources, const RenderGraphPreviewAssets& _assets);
		~RenderGraphPreview();

		// Drawn every frame from the next one on, until canceled.
		void Request(const RenderGraphPreviewDesc& _desc);
		// The picture of the last frame stays, so this can be called every frame before a new Request.
		void Cancel() { isRequested = false; }

		// False if the last frame did not have the requested pass or texture.
		bool IsCaptured() const { return isCaptured; }
		// Only the top left GetDrawWidth x GetDrawHeight of it is the picture. nullptr until the first one is drawn.
		const Texture2D* GetTexture() const { return picture.texture.Get(); }
		UInt32 GetDrawWidth() const { return drawWidth; }
		UInt32 GetDrawHeight() const { return drawHeight; }

		// Called by the graph
		void BeginFrame() { isCaptured = false; }
		bool IsRequested(const String& _pass, const String& _resource, bool _isBefore) const;
		void Capture(CommandRecorder& _recorder, const ResourceNode& _resource);

	private:
		RenderDevice& device;
		FrameResources& frameResources;
		RenderGraphPreviewAssets assets;
		GraphicsPipelineState* previewPSO = nullptr;
		GraphicsPipelineState* rangePSO = nullptr;

		RenderGraphPreviewDesc desc;
		bool isRequested = false;
		bool isCaptured = false;

		// Made when they are first needed
		Texture2DAllocation picture;
		Texture2DAllocation range;   // One pixel: the lowest and the highest value
		UInt32 drawWidth = 0;
		UInt32 drawHeight = 0;
	};
}
