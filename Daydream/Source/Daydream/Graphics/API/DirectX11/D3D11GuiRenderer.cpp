#include "DaydreamPCH.h"
#include "D3D11GuiRenderer.h"

#include "D3D11RenderDevice.h"

namespace Daydream
{
	D3D11GuiRenderer::D3D11GuiRenderer(D3D11RenderDevice* _device)
		: device(_device), renderer(MakeUnique<Reverie::DX11Renderer>())
	{
		const bool initialized = renderer->Initialize(device->GetDevice(), device->GetContext());
		if (!initialized)
		{
			device->ReportFailure("Could not create what draws the GUI");
			renderer = nullptr;
		}
	}

	void D3D11GuiRenderer::Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		renderer->Render(_drawData);

		// 그린 텍스처를 붙여 둔 채로 두면 다음 프레임에 렌더 타겟으로 쓸 수 없다
		ID3D11ShaderResourceView* nullView = nullptr;
		device->GetContext()->PSSetShaderResources(0, 1, &nullView);
	}
}
