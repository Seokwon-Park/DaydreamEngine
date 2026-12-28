#pragma once

#include "Base/StringID.h"
#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Graphics/Core/RenderCommandQueue.h"
#include "Daydream/Graphics/Core/RenderingInfo.h"

namespace Daydream
{
	class ConstantBuffer;
	class GraphicsPipelineState;
	class Material;
	class Mesh;
	class Sampler;
	class StructuredBuffer;
	class Swapchain;
	class Texture;
	class TextureView;

	// 그리기 명령을 적어 둔다. 실행은 Renderer::Submit 뒤에 렌더 스레드가 적은 순서대로 한다.
	// 받은 리소스는 명령이 실행될 때까지 살아 있어야 한다. 메인 스레드에서만 부른다
	class CommandRecorder
	{
	public:
		void BeginRendering(const RenderingInfo& _renderingInfo);
		void BeginRendering(const Swapchain& _swapchain, Color _clearColor); // 창 전체를 지우고 그린다
		void EndRendering(const RenderingInfo& _renderingInfo);

		void BindPipelineState(const GraphicsPipelineState* _pipelineState);
		void BindShaderResourceView(StringID _name, const Texture* _texture); // 텍스처가 가진 샘플러를 쓴다
		void BindShaderResourceView(StringID _name, const TextureView* _textureView, const Sampler* _sampler);
		void BindConstantBuffer(StringID _name, const ConstantBuffer* _buffer);
		void BindStructuredBuffer(StringID _name, const StructuredBuffer* _buffer);
		void BindMesh(const Mesh* _mesh);
		void BindMaterial(const Material* _material);

		void DrawIndexed(UInt32 _indexCount);

		// 데이터는 복사해 두므로 부른 뒤에 지워도 된다
		void UpdateConstantBuffer(ConstantBuffer* _buffer, const void* _data, UInt32 _size);
		template <typename DataType>
		void UpdateConstantBuffer(ConstantBuffer* _buffer, const DataType& _data) { UpdateConstantBuffer(_buffer, &_data, sizeof(DataType)); }
		void UpdateStructuredBuffer(StructuredBuffer* _buffer, const void* _data, UInt32 _size);

		void TransitionTextureState(Texture* _texture, ResourceState _afterState);
		void GenerateMips(Texture* _texture);

		// 위에 없는 일
		void Record(RenderCommand&& _command) { queue->AddRenderCommand(Move(_command)); }

	private:
		friend class Renderer;   // 프레임마다 적을 큐를 바꾼다

		RenderCommandQueue* queue = nullptr;
	};
}
