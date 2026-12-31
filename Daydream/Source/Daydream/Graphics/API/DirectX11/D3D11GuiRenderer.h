#pragma once
#include "Daydream/Gui/GuiRenderer.h"
#include "ReverieDX11.h"

namespace Daydream
{
	class D3D11RenderDevice;

	class D3D11GuiRenderer : public GuiRenderer
	{
	public:
		D3D11GuiRenderer(D3D11RenderDevice* _device);

		bool IsValid() const { return renderer != nullptr; } // 만들지 못했으면 false

		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) override;
	private:
		D3D11RenderDevice* device;
		UniquePtr<Reverie::DX11Renderer> renderer;
	};
}
