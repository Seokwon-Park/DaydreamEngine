#include "DaydreamPCH.h"
#include "Daydream/Graphics/Resources/Texture/Texture.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/RenderDevice.h"

#include "TextureView.h"

namespace Daydream
{
	GPUTexture::GPUTexture(const TextureDesc& _desc)
		:desc(_desc)
	{
		UInt32 maxMips = (UInt32)std::floor(std::log2(Math::Max(desc.width, desc.height))) + 1;

		if (desc.mipLevels == 0 || desc.mipLevels > maxMips)
		{
			DAYDREAM_CORE_WARN("mipLevel is to Large {} -> {}", Math::Max(desc.width, desc.height), maxMips);
			desc.mipLevels = maxMips;
		}

	}
	Texture::Texture(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler)
		: gpuTexture(Move(_texture)), deletionQueue(&_device.GetDeletionQueue())
	{
		TextureViewDesc srvDesc{};
		srvDesc.type = TextureViewType::ShaderResource;
		srvDesc.baseMip = 0;
		srvDesc.mipLevels = GetMipLevels();
		srvDesc.baseLayer = 0;
		srvDesc.layerCount = GetLayerCount();

		defaultSRV = _device.CreateTextureView(this, srvDesc);

		sampler = _device.RequestSampler(_sampler);
	}
	Texture::~Texture()
	{
		defaultSRV = nullptr;
	}
	void Texture::DeferredDestroy(Texture* _texture)
	{
		if (_texture != nullptr) _texture->deletionQueue->Enqueue(_texture);
	}
}