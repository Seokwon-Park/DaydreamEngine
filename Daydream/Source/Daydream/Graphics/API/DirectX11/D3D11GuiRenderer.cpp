#include "DaydreamPCH.h"
#include "D3D11GuiRenderer.h"

#include "D3D11RenderDevice.h"

namespace Daydream
{
	D3D11GuiRenderer::D3D11GuiRenderer(D3D11RenderDevice* _device)
		: device(_device), renderer(MakeUnique<Reverie::DX11Renderer>())
	{
		const bool initialized = renderer->Initialize(device->GetDevice(), device->GetContext());
		DAYDREAM_CORE_ASSERT(initialized, "Failed to initialize the GUI renderer!");
	}

	void D3D11GuiRenderer::Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		renderer->Render(_drawData);

		// 엔진의 파이프라인은 블렌딩을 정하지 않으므로, 남겨 두면 다음 프레임의 장면에 섞인다
		device->GetContext()->OMSetBlendState(nullptr, nullptr, 0xffffffff);
		// 그린 텍스처를 붙여 둔 채로 두면 다음 프레임에 렌더 타겟으로 쓸 수 없다
		ID3D11ShaderResourceView* nullView = nullptr;
		device->GetContext()->PSSetShaderResources(0, 1, &nullView);
	}
}
