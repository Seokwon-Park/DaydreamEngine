#pragma once

#include <Base/StringID.h>
#include <Base/Wrappers.h>
#include <DaydreamMath/BaseTypes.h>
#include <Base/Container/Array.h>
#include <Base/Container/HashMap.h>
#include <Daydream/Graphics/Resources/ShaderPipeline.h>
#include <Daydream/Graphics/Resources/Texture/Texture.h>

namespace Daydream
{
	class CommandRecorder;
	class FrameResources;

	class RenderGraphBlackboard
	{
	public:
		template<typename T>
		void SetConstant(StringID _name, const T& _data)
		{
			SetConstant(_name, &_data, sizeof(T));
		}
		void SetConstant(StringID _name, const void* _data, UInt32 _size);
		// Shaders read it as StructuredBuffer<T>. They do not know its length, so pass that in a constant.
		template<typename T>
		void SetBuffer(StringID _name, const Array<T>& _elements)
		{
			SetBuffer(_name, _elements.Data(), static_cast<UInt32>(_elements.Size() * sizeof(T)));
		}
		void SetBuffer(StringID _name, const void* _data, UInt32 _size);
		// Uses the texture's own sampler.
		void SetTexture(StringID _name, const Texture* _texture);
		// For reading a texture with a sampler other than its own.
		void SetTexture(StringID _name, const TextureView* _srv, const Sampler* _sampler);
		void Clear();

		bool HasConstant(StringID _name) const { return constants.Contains(_name); }
		bool HasBuffer(StringID _name) const { return buffers.Contains(_name); }
		bool HasTexture(StringID _name) const { return textures.Contains(_name); }

		// Binds every constant, buffer and texture the pipeline's shaders ask for by name.
		// A name found in _overrides wins. Names found in neither are skipped.
		// Returns false if a buffer could not be created. The pass must not draw then.
		bool BindFor(CommandRecorder& _recorder, FrameResources& _frameResources, const ShaderPipeline* _pipeline, const RenderGraphBlackboard* _overrides = nullptr) const;
	private:
		struct TextureBinding
		{
			const TextureView* view = nullptr;
			const Sampler* sampler = nullptr;
		};

		HashMap<StringID, Array<UInt8>> constants;
		HashMap<StringID, Array<UInt8>> buffers;
		HashMap<StringID, TextureBinding> textures;
	};
}