#pragma once

#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Graphics/Resources/Sampler.h"
#include "Daydream/Graphics/Resources/GPUResource.h"
#include "Daydream/Asset/Asset.h"

namespace Daydream
{
	class DeletionQueue;
	class RenderDevice;
	class TextureView;

	struct Texture2DDesc
	{
		UInt32 width = 1;
		UInt32 height = 1;
		UInt32 mipLevels = 1;
		UInt32 sampleCount = 1;
		RenderFormat format;
		TextureUsage textureUsage;
		SamplerDesc sampler; // 셰이더가 이 텍스처를 읽는 방식
	};


	struct TextureDesc
	{
		UInt32 width = 1;
		UInt32 height = 1;
		UInt32 layerCount = 1;
		UInt32 mipLevels = 1;
		UInt32 sampleCount = 1;
		RenderFormat format;
		TextureUsage textureUsage;
		TextureType type = TextureType::Unknown;
	};

	class GPUTexture : public GPUResource
	{
	public:
		GPUTexture(const TextureDesc& _desc);
		virtual ~GPUTexture() = default;

		inline RenderFormat GetFormat() const { return desc.format; }
		inline UInt32 GetWidth() const { return desc.width; }
		inline UInt32 GetHeight() const { return desc.height; }
		inline UInt32 GetMipLevels() const { return desc.mipLevels; }
		inline UInt32 GetLayerCount() const { return desc.layerCount; }

		const TextureDesc& GetDesc() const { return desc; }
		inline TextureType GetType() const { return desc.type; }
	protected:
		TextureDesc desc;
	};

	// Texture2D와 TextureCube의 Create는 만들지 못하면 nullptr을 돌려준다. 이유는 RenderDevice가 로그에 남긴다
	class Texture : public Asset
	{
	public:
		Texture(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler);
		virtual ~Texture();

		// UniquePtr이 삭제할 때 부른다. GPU가 다 쓴 뒤에 삭제
		static void DeferredDestroy(Texture* _texture);

		inline RenderFormat GetFormat() const { return gpuTexture->GetDesc().format; }
		inline UInt32 GetWidth() const { return gpuTexture->GetDesc().width; }
		inline UInt32 GetHeight() const { return gpuTexture->GetDesc().height; }
		inline UInt32 GetMipLevels() const { return gpuTexture->GetDesc().mipLevels; }
		inline UInt32 GetLayerCount() const { return gpuTexture->GetDesc().layerCount; }

		inline GPUTexture* GetGPUTexture() const { return gpuTexture.Get(); }
		inline TextureView* GetDefaultSRV() const { return defaultSRV.Get(); }

		inline TextureDesc GetDesc() const { return gpuTexture->GetDesc(); }
		inline TextureType GetType() const { return gpuTexture->GetDesc().type; }

		inline const Sampler* GetSampler() const { return sampler; }
	protected:
		bool IsValid() const { return defaultSRV != nullptr && sampler != nullptr; }

		UniquePtr<GPUTexture> gpuTexture = nullptr;
		UniquePtr<TextureView> defaultSRV = nullptr;
		Sampler* sampler = nullptr;
	private:
		DeletionQueue* deletionQueue;
	};




}