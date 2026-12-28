#include "DaydreamPCH.h"
#include "CommandRecorder.h"

#include "Daydream/Graphics/Core/RenderContext.h"
#include "Daydream/Graphics/Core/Swapchain.h"
#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Resources/Material.h"
#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"

namespace Daydream
{
	void CommandRecorder::BeginRendering(const RenderingInfo& _renderingInfo)
	{
		Record([_renderingInfo](RenderContext& _context)
			{
				_context.BeginRendering(_renderingInfo);
			});
	}

	void CommandRecorder::BeginRendering(const Swapchain& _swapchain, Color _clearColor)
	{
		Record([swapchain = &_swapchain, _clearColor](RenderContext& _context)
			{
				RenderingInfo renderingInfo{};
				renderingInfo.renderArea.width = swapchain->GetWidth();
				renderingInfo.renderArea.height = swapchain->GetHeight();

				AttachmentDesc desc;
				desc.view = swapchain->GetCurrentRenderTargetView();
				desc.clearValue.colorClearValue = _clearColor;
				renderingInfo.colorAttachments.Add(desc);

				_context.BeginRendering(renderingInfo);
			});
	}

	void CommandRecorder::EndRendering(const RenderingInfo& _renderingInfo)
	{
		Record([_renderingInfo](RenderContext& _context)
			{
				_context.EndRendering(_renderingInfo);
			});
	}

	void CommandRecorder::BindPipelineState(const GraphicsPipelineState* _pipelineState)
	{
		Record([_pipelineState](RenderContext& _context)
			{
				_context.BindPipelineState(_pipelineState);
			});
	}

	void CommandRecorder::BindShaderResourceView(StringID _name, const Texture* _texture)
	{
		BindShaderResourceView(_name, _texture->GetDefaultSRV(), _texture->GetSampler());
	}

	void CommandRecorder::BindShaderResourceView(StringID _name, const TextureView* _textureView, const Sampler* _sampler)
	{
		Record([_name, _textureView, _sampler](RenderContext& _context)
			{
				_context.BindShaderResourceView(_name, _textureView, _sampler);
			});
	}

	void CommandRecorder::BindConstantBuffer(StringID _name, const ConstantBuffer* _buffer)
	{
		Record([_name, _buffer](RenderContext& _context)
			{
				_context.BindConstantBuffer(_name, _buffer->GetGPUBuffer());
			});
	}

	void CommandRecorder::BindStructuredBuffer(StringID _name, const StructuredBuffer* _buffer)
	{
		Record([_name, _buffer](RenderContext& _context)
			{
				_context.BindStructuredBuffer(_name, _buffer->GetGPUBuffer());
			});
	}

	void CommandRecorder::BindMesh(const Mesh* _mesh)
	{
		// 메시는 실행되기 전에 삭제될 수 있지만, 버퍼는 DeletionQueue가 GPU가 다 쓸 때까지 살려 둔다
		Record([vertexBuffer = _mesh->GetVertexBuffer(), indexBuffer = _mesh->GetIndexBuffer()](RenderContext& _context)
			{
				_context.BindVertexBuffer(vertexBuffer->GetGPUBuffer(), vertexBuffer->GetStride());
				_context.BindIndexBuffer(indexBuffer->GetGPUBuffer());
			});
	}

	void CommandRecorder::BindMaterial(const Material* _material)
	{
		// 에디터가 머티리얼을 바꾸는 동안 렌더 스레드가 읽지 않도록 여기서 텍스처를 꺼내 둔다
		for (const auto& [name, texture] : _material->GetTextureBindings())
		{
			BindShaderResourceView(name, texture);
		}
	}

	void CommandRecorder::DrawIndexed(UInt32 _indexCount)
	{
		Record([_indexCount](RenderContext& _context)
			{
				_context.DrawIndexed(_indexCount);
			});
	}

	void CommandRecorder::UpdateConstantBuffer(ConstantBuffer* _buffer, const void* _data, UInt32 _size)
	{
		Record([_buffer, data = ToArray(static_cast<const UInt8*>(_data), _size)](RenderContext&)
			{
				_buffer->UpdateData(data.Data(), static_cast<UInt32>(data.Size()));
			});
	}

	void CommandRecorder::UpdateStructuredBuffer(StructuredBuffer* _buffer, const void* _data, UInt32 _size)
	{
		Record([_buffer, data = ToArray(static_cast<const UInt8*>(_data), _size)](RenderContext&)
			{
				_buffer->UpdateData(data.Data(), static_cast<UInt32>(data.Size()));
			});
	}

	void CommandRecorder::TransitionTextureState(Texture* _texture, ResourceState _afterState)
	{
		Record([_texture, _afterState](RenderContext& _context)
			{
				// 그리던 곳에 이어서 그릴 때는 상태가 같아도 앞의 쓰기가 끝나기를 기다려야 한다
				const bool isWrite = _afterState == ResourceState::RenderTarget || _afterState == ResourceState::DepthWrite;
				if (_texture->GetGPUTexture()->GetState() == _afterState && !isWrite)
				{
					return;
				}
				_context.TransitionTextureState(_texture->GetGPUTexture(), _afterState);
			});
	}

	void CommandRecorder::GenerateMips(Texture* _texture)
	{
		Record([_texture](RenderContext& _context)
			{
				_context.GenerateMips(_texture->GetGPUTexture());
			});
	}
}
