#pragma once

#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"

namespace Daydream
{
	struct Texture2DAllocation
	{
		UniquePtr<Texture2D> texture;
		UniquePtr<TextureView> renderTargetView;
		UniquePtr<TextureView> depthStencilView;
		//SharedPtr<TextureView> shaderResourceView; // Color or Depth
		UniquePtr<TextureView> stencilShaderResourceView;
	};
}