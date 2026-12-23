#include "DaydreamPCH.h"
#include "RenderGraphBlackboard.h"

#include "Daydream/Graphics/Core/Renderer.h"

namespace Daydream
{
	void RenderGraphBlackboard::SetConstant(const String& _name, const void* _data, UInt32 _size)
	{
		// Copied, so the caller's data may be a local variable.
		const UInt8* bytes = static_cast<const UInt8*>(_data);
		Array<UInt8>& constant = constants[_name];
		constant.Resize(_size);
		memcpy(constant.Data(), bytes, _size);
	}

	void RenderGraphBlackboard::SetTexture(const String& _name, const Texture* _texture)
	{
		SetTexture(_name, _texture ? _texture->GetDefaultSRV() : nullptr, _texture ? _texture->GetSampler() : nullptr);
	}

	void RenderGraphBlackboard::SetTexture(const String& _name, const TextureView* _srv, const Sampler* _sampler)
	{
		if (_srv == nullptr || _sampler == nullptr)
		{
			DAYDREAM_CORE_ERROR("[RenderGraph] Texture {} has no {}", _name, _srv ? "sampler" : "view");
			textures.Remove(_name);
			return;
		}
		textures[_name] = { _srv, _sampler };
	}

	void RenderGraphBlackboard::Clear()
	{
		constants.Clear();
		textures.Clear();
	}

	void RenderGraphBlackboard::BindFor(const ShaderPipeline* _pipeline, const RenderGraphBlackboard* _overrides) const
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

				UniquePtr<ConstantBuffer> buffer = Renderer::GetConstantBufferPool()->RequestBuffer(size);
				Renderer::UpdateConstantBuffer(buffer.Get(), bytes.Data(), size);
				Renderer::BindConstantBuffer(name, buffer.Get());
				// The pool keeps it until the frames in flight are done.
				Renderer::GetConstantBufferPool()->ReturnResource(size, std::move(buffer));
			}
			else if (binding.shaderResourceType == ShaderReflectionDataType::Texture)
			{
				const RenderGraphBlackboard* source = (_overrides && _overrides->HasTexture(name)) ? _overrides : this;
				auto itr = source->textures.Find(name);
				if (itr == source->textures.end()) continue;

				const auto& [srv, sampler] = itr->GetValue();
				Renderer::BindShaderResourceView(name, srv, sampler);
			}
		}
	}
}
