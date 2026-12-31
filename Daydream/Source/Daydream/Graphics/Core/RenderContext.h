#pragma once

#include "Base/StringID.h"
#include "RenderCommandList.h"
#include "RenderingInfo.h"
#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Resources/Texture/TextureCube.h"


namespace Daydream
{
	class RenderDevice;
	class GPUBuffer;
	class GPUTexture;
	class GPUResource;
	class VertexBuffer;
	class IndexBuffer;
	class Mesh;
	class Material;
	class Texture;
	class Texture2D;
	class TextureCube;
	class TextureView;
	class ConstantBuffer;
	class ShaderPipeline;
	class GraphicsPipelineState;

	struct RenderingInfo;

	struct TextureSubresourceLayers
	{
		UInt32 mipLevel = 0;
		UInt32 baseLayer = 0;
		UInt32 layerCount = 1; // 2D면 1, 큐브맵 전체면 6
	};

	struct TextureCopyRegion
	{
		TextureSubresourceLayers srcSubresource;
		TextureSubresourceLayers dstSubresource;

		// 복사할 시작 위치 (보통 0, 0, 0)
		UInt32 srcOffset[3] = { 0, 0, 0 };
		UInt32 dstOffset[3] = { 0, 0, 0 };

		// 복사할 크기 (3D면 depth가 1 이상, 2D/Cube는 depth가 1)
		UInt32 extent[3] = { 1, 1, 1 };
	};

	class RenderContext
	{
	public:
		virtual ~RenderContext() = default;

		virtual void BeginCommandList() = 0;
		virtual void EndCommandList() {};
		virtual void SetViewport(UInt32 _x, UInt32 _y, UInt32 _width, UInt32 _height) = 0;
		virtual void DrawIndexed(UInt32 _indexCount, UInt32 _startIndex = 0, UInt32 _baseVertex = 0) = 0;

		virtual bool EnableThreadedRendering() { return true; }   // false면 렌더 스레드를 쓸 수 없다
		virtual void DisableThreadedRendering() {};

		// 메인 스레드에서 만들거나 고친 리소스를 렌더 스레드에 넘긴다. 스레드마다 컨텍스트가 다른 OpenGL에서만 할 일이 있다
		virtual void PublishResources() {};   // 메인 스레드에서, 명령을 제출하기 직전
		virtual void AcquireResources() {};   // 명령을 실행하는 스레드에서, 프레임을 시작할 때

		virtual void BeginRendering(const RenderingInfo& _renderingInfo) {};
		virtual void EndRendering(const RenderingInfo& _renderingInfo) {};

		virtual void BindPipelineState(const GraphicsPipelineState* _pipelineState);

		virtual void BindVertexBuffer(const GPUBuffer* _vertexBuffer, UInt32 _stride) {};
		virtual void BindIndexBuffer(const GPUBuffer* _indexBuffer) {};

		virtual void BindShaderResourceView(StringID _name, const TextureView* _textureView, const Sampler* _sampler) {};
		virtual void BindConstantBuffer(StringID _name, const GPUBuffer* _buffer) {};
		virtual void BindStructuredBuffer(StringID _name, const GPUBuffer* _buffer) {};

		virtual void CopyBuffer(const GPUBuffer* _src, const GPUBuffer* _dst, UInt32 _copySize, UInt32 _srcOffset = 0, UInt32 _dstOffset = 0) {};
		virtual void CopyBufferToTexture(const GPUBuffer* _src, const GPUTexture* _dst) {};
		// 첫 밉의 왼쪽 위 _width x _height를 복사한다. 줄의 간격은 RenderDevice::GetAlignedRowPitch다.
		// 텍스처는 ResourceState::CopySource, 버퍼는 MemoryUsage::Readback이어야 한다
		virtual void CopyTextureToBuffer(const GPUTexture* _src, UInt32 _width, UInt32 _height, const GPUBuffer* _dst) = 0;

		// Uploads raw pixel data to the texture. 
		// Backends may override this to handle API-specific memory alignment requirements.
		virtual void CopyDataToTexture(const GPUTexture* _dst, const void* _data) {};
		virtual void CopyTexture(const GPUTexture* _src, const GPUTexture* _dst, const TextureCopyRegion& _region) {};

		// Only D3D12 needs these. It has no mip generation of its own, so GenerateMips draws _quad with _resizePipeline.
		virtual void SetMipGenerationAssets(ShaderPipeline* _resizePipeline, const Mesh* _quad) {}
		virtual void GenerateMips(GPUTexture* _texture) {};

		virtual void TransitionTextureState(GPUTexture* _texture,
			ResourceState _afterState,
			UInt32 _baseMip = 0,
			UInt32 _mipLevels = -1,
			UInt32 _baseLayer = 0,
			UInt32 _layerCount = -1) {
		};

		virtual void TransitionBufferState(GPUBuffer* _buffer,
			ResourceState _afterState) {
		};

		virtual void SetActiveCommandList(RenderCommandList * _commandList) {};
		RenderCommandList* GetActiveCommandList() const { return activeCommandList; }

		inline void CaptureResource(SharedPtr<GPUResource> _resource)
		{
			capturedResources.Add(_resource);
		}
		inline Array<SharedPtr<GPUResource>> GetCapturedResources()
		{
			return Move(capturedResources);
		}
	protected:
		const GraphicsPipelineState* currentGraphicsPipelineState;
		RenderCommandList* activeCommandList;

		Array<SharedPtr<GPUResource>> capturedResources;

	private:
	};
}