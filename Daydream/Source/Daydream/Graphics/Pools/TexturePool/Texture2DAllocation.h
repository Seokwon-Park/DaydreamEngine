#pragma once

#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"

namespace Daydream
{
	struct Texture2DAllocation
	{
		Unique<Texture2D> texture;
		Unique<TextureView> renderTargetView;
		Unique<TextureView> depthStencilView;
		//Shared<TextureView> shaderResourceView; // Color or Depth
		Unique<TextureView> stencilShaderResourceView;
	};
}