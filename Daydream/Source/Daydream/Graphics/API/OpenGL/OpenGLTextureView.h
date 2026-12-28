#pragma once

#include "Daydream/Graphics/API/OpenGL/OpenGLTexture.h"
#include "Daydream/Graphics/Resources/Texture/TextureView.h"

namespace Daydream
{
	class OpenGLRenderDevice;

	class OpenGLTextureView : public TextureView
	{
	public:
		OpenGLTextureView(OpenGLRenderDevice* _device, OpenGLGPUTexture* _texture, const TextureViewDesc& _desc);
		~OpenGLTextureView() override = default;

		virtual UInt64 GetGuiTextureId() const override { return textureViewID; }

		UInt32 GetTextureViewID() const { return textureViewID; }

	private:
		UInt32 textureViewID = 0;
	};
}