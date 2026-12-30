#include "DaydreamPCH.h"
#include "Texture2DPool.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	Texture2DPool::Texture2DPool(RenderDevice& _device)
		: device(_device)
	{
	}

	Texture2DPool::~Texture2DPool()
	{
	}
	void Texture2DPool::ReturnAllocation(Texture2DAllocation& _allocation)
	{
		if (_allocation.texture == nullptr) return;

		Texture2DPoolKey key{};
		key.width = _allocation.texture->GetWidth();
		key.height = _allocation.texture->GetHeight();
		key.format = _allocation.texture->GetFormat();

		ResourcePoolBase::ReturnResource(key, Move(_allocation));
	}

	Texture2DAllocation Texture2DPool::AllocateTexture2DHandle(UInt32 _width, UInt32 _height, RenderFormat _format)
	{
		Texture2DPoolKey key;
		key.width = _width;
		key.height = _height;
		key.format = _format;

		Texture2DAllocation resource;

		//풀에 key에 해당하는 렌더타겟이 있으면 할당, 없으면 생성해서 리턴
		if (!TakeFree(key, resource))
		{
			Texture2DDesc textureDesc{};
			textureDesc.width = _width;
			textureDesc.height = _height;
			textureDesc.mipLevels = 1;
			textureDesc.format = _format;
			textureDesc.sampler = SamplerDesc::ClampToEdge();

			if (!GraphicsUtility::IsDepthFormat(_format))
			{
				textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::RenderTarget;
				resource.texture = Texture2D::Create(device, textureDesc);
				if (resource.texture == nullptr) return {};

				TextureViewDesc rtvDesc{};
				rtvDesc.type = TextureViewType::RenderTarget;
				rtvDesc.baseMip = 0;
				rtvDesc.mipLevels = 1;
				rtvDesc.baseLayer = 0;
				rtvDesc.layerCount = 1;
				resource.renderTargetView = device.CreateTextureView(resource.texture.Get(), rtvDesc);
				if (resource.renderTargetView == nullptr) return {};

				//TextureViewDesc srvDesc{};
				//srvDesc.type = TextureViewType::ShaderResource;
				//srvDesc.baseMip = 0;
				//srvDesc.mipLevels = 1;
				//srvDesc.baseLayer = 0;
				//srvDesc.layerCount = 1;
				//resource.shaderResourceView = TextureView::Create(resource.texture.get(), srvDesc);
			}
			else // depth 포멧인 경우
			{
				textureDesc.textureUsage = TextureUsage::ShaderResource | TextureUsage::DepthStencil;
				resource.texture = Texture2D::Create(device, textureDesc);
				if (resource.texture == nullptr) return {};

				TextureViewDesc dsvDesc{};
				dsvDesc.type = TextureViewType::DepthStencil;
				dsvDesc.format = RenderFormat::D24_UNORM_S8_UINT;
				dsvDesc.baseMip = 0;
				dsvDesc.mipLevels = 1;
				dsvDesc.baseLayer = 0;
				dsvDesc.layerCount = 1;
				resource.depthStencilView = device.CreateTextureView(resource.texture.Get(), dsvDesc);
				if (resource.depthStencilView == nullptr) return {};

				//TextureViewDesc srvDesc{};
				//srvDesc.type = TextureViewType::ShaderResource;
				//srvDesc.format = RenderFormat::R24_UNORM_X8_TYPELESS;
				//srvDesc.baseMip = 0;
				//srvDesc.mipLevels = 1;
				//srvDesc.baseLayer = 0;
				//srvDesc.layerCount = 1;
				//resource.shaderResourceView = TextureView::Create(resource.texture.get(), srvDesc);
			}
		}
		return resource;
	}
	Texture2DAllocation Texture2DPool::AllocateTexture2DHandle(const Texture2DPoolKey& _key)
	{
		return AllocateTexture2DHandle(_key.width, _key.height, _key.format);
	}
}

