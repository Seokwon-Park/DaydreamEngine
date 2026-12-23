#pragma once

#include "Daydream/Graphics/Resources/Texture/Texture.h"

namespace Daydream
{
	struct TextureViewDesc
	{
		TextureViewType type = TextureViewType::ShaderResource;
		RenderFormat format = RenderFormat::UNKNOWN; 

		UInt32 baseMip = 0;
		UInt32 mipLevels = 1;

		UInt32 baseLayer = 0;
		UInt32 layerCount = 1;

		bool readOnlyDepth = false;
		bool readOnlyStencil = false;
	};

	class TextureView
	{
	public:
		TextureView(GPUTexture* _texture, const TextureViewDesc& _desc);
		virtual ~TextureView();

		// Unique가 삭제할 때 부른다. GPU가 다 쓴 뒤에 삭제
		static void DeferredDestroy(TextureView* _view);

		virtual inline void* GetUIHandle() const { return nullptr; };
		// ReverieGUI의 Image에 넘기는 번호(Reverie::TextureId). DX12만 ImGui와 다른 것을 쓴다
		virtual inline UInt64 GetGuiTextureId() const { return reinterpret_cast<UInt64>(GetUIHandle()); }

		inline UInt32 GetWidth() const { return Math::Max(1u, originTexture->GetWidth() >> desc.baseMip); }
		inline UInt32 GetHeight() const { return Math::Max(1u, originTexture->GetHeight() >> desc.baseMip); }

		inline GPUTexture* GetOriginTexture() const { return originTexture; }
		inline const TextureViewDesc& GetDesc() { return desc; }

		static UniquePtr<TextureView> Create(Texture* _texture, const TextureViewDesc& _desc);
	protected:
		TextureViewDesc desc;
		GPUTexture* originTexture;
	private:

	};
}
