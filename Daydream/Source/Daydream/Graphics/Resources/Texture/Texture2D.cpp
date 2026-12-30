#include "DaydreamPCH.h"
#include "Texture2D.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Core/UploadQueue.h"

namespace Daydream
{
	Texture2D::Texture2D(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler)
		:Texture(_device, Move(_texture), _sampler)
	{

	}

	UniquePtr<Texture2D> Texture2D::Create(RenderDevice& _device, const Texture2DDesc& _desc, const void* _initialData)
	{
		TextureDesc desc{};
		desc.width = _desc.width;
		desc.height = _desc.height;
		desc.layerCount = 1;
		desc.mipLevels = _desc.mipLevels;
		desc.sampleCount = _desc.sampleCount;
		desc.format = _desc.format;
		desc.textureUsage = _desc.textureUsage;
		desc.type = TextureType::Texture2D;

		UniquePtr<GPUTexture> gpuTexture = _device.CreateGPUTexture(desc);
		if (gpuTexture == nullptr) return nullptr;
		UniquePtr<Texture2D> texture2D = MakeUnique<Texture2D>(_device, Move(gpuTexture), _desc.sampler);
		if (!texture2D->IsValid()) return nullptr;

		if (_initialData && !_device.GetUploadQueue().UploadToTexture(*texture2D->GetGPUTexture(), _initialData)) return nullptr;

		return texture2D;
	}
}

