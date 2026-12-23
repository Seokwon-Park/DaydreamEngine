#pragma once

#include <Base/Wrappers.h>
#include <DaydreamMath/BaseTypes.h>
#include <Base/Container/Array.h>
#include <Base/Container/HashMap.h>
#include <Daydream/Graphics/Resources/ShaderPipeline.h>
#include <Daydream/Graphics/Resources/Texture/Texture.h>

namespace Daydream
{
	class RenderGraphBlackboard
	{
	public:
		template<typename T>
		void SetConstant(const String& _name, const T& _data)
		{
			SetConstant(_name, &_data, sizeof(T));
		}
		void SetConstant(const String& _name, const void* _data, UInt32 _size);
		// Uses the texture's own sampler.
		void SetTexture(const String& _name, const Texture* _texture);
		// For reading a texture with a sampler other than its own.
		void SetTexture(const String& _name, const TextureView* _srv, const Sampler* _sampler);
		void Clear();

		bool HasConstant(const String& _name) const { return constants.Contains(_name); }
		bool HasTexture(const String& _name) const { return textures.Contains(_name); }

		// Binds every constant and texture the pipeline's shaders ask for by name.
		// A name found in _overrides wins. Names found in neither are skipped.
		void BindFor(const ShaderPipeline* _pipeline, const RenderGraphBlackboard* _overrides = nullptr) const;
	private:
		HashMap<String, Array<UInt8>> constants;
		HashMap<String, Pair<const TextureView*, const Sampler*>> textures;
	};
}