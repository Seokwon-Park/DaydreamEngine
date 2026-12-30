#include "DaydreamPCH.h"
#include "TextureCube.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Utility/ImageLoader.h"

namespace Daydream
{

	TextureCube::TextureCube(RenderDevice& _device, UniquePtr<GPUTexture> _texture, const SamplerDesc& _sampler)
		:Texture(_device, Move(_texture), _sampler)
	{
	}

	UniquePtr<TextureCube> TextureCube::Create(RenderDevice& _device, const Texture2DDesc& _desc)
	{
		TextureDesc desc{};
		desc.width = _desc.width;
		desc.height = _desc.height;
		desc.layerCount = 6;
		desc.mipLevels = _desc.mipLevels;
		desc.sampleCount = _desc.sampleCount;
		desc.format = _desc.format;
		desc.textureUsage = _desc.textureUsage;
		desc.type = TextureType::TextureCube;
		UniquePtr<GPUTexture> gpuTexture = _device.CreateGPUTexture(desc);
		if (gpuTexture == nullptr) return nullptr;
		UniquePtr<TextureCube> textureCube = MakeUnique<TextureCube>(_device, Move(gpuTexture), _desc.sampler);
		if (!textureCube->IsValid()) return nullptr;

		return textureCube;
	}


	TextureCube::~TextureCube()
	{
		//textures.clear();
	}

	//void TextureCube::Update(UInt32 _faceIndex, SharedPtr<Texture2D> _texture)
	//{
	//	textures[_faceIndex] = _texture;
	//	//textures[_faceIndex]->SetSampler(ResourceManager::GetResource<Sampler>("LinearClampToEdge"));
	//}
}