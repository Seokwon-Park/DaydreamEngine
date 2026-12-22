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
		void SetTexture(const String& _name, const TextureView* _srv, const Sampler* _sampler = nullptr);
		void Clear();

		void BindFor(const ShaderPipeline* _pipeline) const;
	private:
		HashMap<String, Array<UInt8>> constants;
		HashMap<String, Pair<const TextureView*, const Sampler*>> textures;
	};
}