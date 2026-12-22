#include "DaydreamPCH.h"
#include "TextureView.h"

#include "Daydream/Graphics/Core/Renderer.h"
#include "Daydream/Graphics/Core/DeletionQueue.h"

namespace Daydream
{

	TextureView::TextureView(GPUTexture* _texture, const TextureViewDesc& _desc)
	{
		desc = _desc;
		originTexture = _texture;
	}

	TextureView::~TextureView()
	{
		originTexture = nullptr;
	}

	UniquePtr<TextureView> TextureView::Create(Texture* _texture, const TextureViewDesc& _desc)
	{
		return Renderer::GetRenderDevice()->CreateTextureView(_texture, _desc);
	}

	void TextureView::DeferredDestroy(TextureView* _view)
	{
		DeletionQueue::Enqueue(_view);
	}
}

