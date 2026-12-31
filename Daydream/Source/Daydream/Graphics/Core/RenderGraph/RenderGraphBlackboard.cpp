#include "DaydreamPCH.h"
#include "RenderGraphBlackboard.h"

#include "Daydream/Graphics/Core/CommandRecorder.h"
#include "Daydream/Graphics/Core/FrameResources.h"

namespace Daydream
{
	namespace
	{
		// Copied, so the caller's data may be a local variable.
		void CopyBytes(Array<UInt8>& _outBytes, const void* _data, UInt32 _size)
		{
			_outBytes.Resize(_size);
			if (_size > 0) memcpy(_outBytes.Data(), _data, _size);
		}
	}

	void RenderGraphBlackboard::SetConstant(StringID _name, const void* _data, UInt32 _size)
	{
		CopyBytes(constants[_name], _data, _size);
	}

	void RenderGraphBlackboard::SetBuffer(StringID _name, const void* _data, UInt32 _size)
	{
		CopyBytes(buffers[_name], _data, _size);
	}

	void RenderGraphBlackboard::SetTexture(StringID _name, const Texture* _texture)
	{
		SetTexture(_name, _texture ? _texture->GetDefaultSRV() : nullptr, _texture ? _texture->GetSampler() : nullptr);
	}

	void RenderGraphBlackboard::SetTexture(StringID _name, const TextureView* _srv, const Sampler* _sampler)
	{
		if (_srv == nullptr || _sampler == nullptr)
		{
			DAYDREAM_CORE_ERROR("[RenderGraph] Texture {} has no {}", _name.ToString(), _srv ? "sampler" : "view");
			textures.Remove(_name);
			return;
		}
		textures[_name] = { _srv, _sampler };
	}

	void RenderGraphBlackboard::Clear()
	{
		constants.Clear();
		buffers.Clear();
		textures.Clear();
	}

	bool RenderGraphBlackboard::BindFor(CommandRecorder& _recorder, FrameResources& _frameResources, const ShaderPipeline* _pipeline, const RenderGraphBlackboard* _overrides) const
	{
		for (const auto& [name, binding] : _pipeline->GetShaderBindingMap())
		{
			if (binding.shaderResourceType == ShaderReflectionDataType::ConstantBuffer)
			{
				const RenderGraphBlackboard* source = (_overrides && _overrides->HasConstant(name)) ? _overrides : this;
				auto itr = source->constants.Find(name);
				if (itr == source->constants.end()) continue;

				const Array<UInt8>& bytes = itr->GetValue();
				const UInt32 size = static_cast<UInt32>(bytes.Size());

				UniquePtr<ConstantBuffer> buffer = _frameResources.GetConstantBuffers().RequestBuffer(size);
				if (buffer == nullptr) return false;
				_recorder.UpdateConstantBuffer(buffer.Get(), bytes.Data(), size);
				_recorder.BindConstantBuffer(name, buffer.Get());
				// The pool keeps it until the frames in flight are done.
				_frameResources.GetConstantBuffers().ReturnResource(size, Move(buffer));
			}
			else if (binding.shaderResourceType == ShaderReflectionDataType::StructuredBuffer)
			{
				const RenderGraphBlackboard* source = (_overrides && _overrides->HasBuffer(name)) ? _overrides : this;
				auto itr = source->buffers.Find(name);
				if (itr == source->buffers.end()) continue;

				const Array<UInt8>& bytes = itr->GetValue();

				// An empty one is bound too. The shader still expects a buffer there.
				UniquePtr<StructuredBuffer> buffer = _frameResources.GetStructuredBuffers().RequestBuffer(static_cast<UInt32>(bytes.Size()));
				if (buffer == nullptr) return false;
				if (!bytes.IsEmpty()) _recorder.UpdateStructuredBuffer(buffer.Get(), bytes.Data(), static_cast<UInt32>(bytes.Size()));
				_recorder.BindStructuredBuffer(name, buffer.Get());
				const UInt32 size = static_cast<UInt32>(buffer->GetSize());
				_frameResources.GetStructuredBuffers().ReturnResource(size, Move(buffer));
			}
			else if (binding.shaderResourceType == ShaderReflectionDataType::Texture)
			{
				const RenderGraphBlackboard* source = (_overrides && _overrides->HasTexture(name)) ? _overrides : this;
				auto itr = source->textures.Find(name);
				if (itr == source->textures.end()) continue;

				const auto& [srv, sampler] = itr->GetValue();
				_recorder.BindShaderResourceView(name, srv, sampler);
			}
		}
		return true;
	}
}
