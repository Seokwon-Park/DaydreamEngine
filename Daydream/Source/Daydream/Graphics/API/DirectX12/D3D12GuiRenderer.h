#pragma once
#include "Daydream/Gui/GuiRenderer.h"
#include "ReverieDX12.h"

namespace Daydream
{
	class D3D12RenderDevice;

	class D3D12GuiRenderer : public GuiRenderer
	{
	public:
		D3D12GuiRenderer(D3D12RenderDevice* _device);

		bool IsValid() const { return renderer != nullptr; } // 만들지 못했으면 false

		void Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target) override;
	private:
		D3D12RenderDevice* device;
		UniquePtr<Reverie::DX12Renderer> renderer;
	};
}
