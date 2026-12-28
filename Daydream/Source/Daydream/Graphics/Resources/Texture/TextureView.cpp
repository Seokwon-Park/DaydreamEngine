#include "DaydreamPCH.h"
#include "TextureView.h"

#include "Daydream/Graphics/Core/DeletionQueue.h"
#include "Daydream/Graphics/Core/RenderDevice.h"

namespace Daydream
{

	TextureView::TextureView(RenderDevice& _device, GPUTexture* _texture, const TextureViewDesc& _desc)
		: deletionQueue(&_device.GetDeletionQueue())
	{
		desc = _desc;
		originTexture = _texture;
	}

	TextureView::~TextureView()
	{
		originTexture = nullptr;
	}

	void TextureView::DeferredDestroy(TextureView* _view)
	{
		if (_view != nullptr) _view->deletionQueue->Enqueue(_view);
	}
}

