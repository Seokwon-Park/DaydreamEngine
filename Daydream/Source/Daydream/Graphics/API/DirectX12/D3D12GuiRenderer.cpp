#include "DaydreamPCH.h"
#include "D3D12GuiRenderer.h"

#include "D3D12RenderCommandList.h"
#include "D3D12RenderDevice.h"
#include "D3D12Utility.h"

#include "Daydream/Graphics/Core/Renderer.h"

namespace Daydream
{
	D3D12GuiRenderer::D3D12GuiRenderer(D3D12RenderDevice* _device)
		: device(_device), renderer(MakeUnique<Reverie::DX12Renderer>())
	{
		Reverie::DX12RendererDesc desc;
		desc.device = device->GetDevice();
		desc.colorFormat = GraphicsUtility::DirectX::ConvertToDXGIFormat(RenderFormat::R8G8B8A8_UNORM); // 스왑체인의 형식
		desc.framesInFlight = Renderer::MaxFramesInFlight;
		const bool initialized = renderer->Initialize(desc);
		if (!initialized)
		{
			device->ReportFailure("Could not create what draws the GUI");
			renderer = nullptr;
		}
	}

	void D3D12GuiRenderer::Render(RenderCommandList* _activeCommandList, const Reverie::DrawData& _drawData, UInt32 _target)
	{
		ID3D12GraphicsCommandList* commandList = Cast<D3D12RenderCommandList*>(_activeCommandList)->GetID3D12GraphicsCommandList();
		renderer->Render(_drawData, commandList, _target);

		// 엔진은 힙을 프레임을 시작할 때만 붙이므로, 이 뒤에 그리는 것이 엔진의 힙을 쓰게 되돌린다
		ID3D12DescriptorHeap* heaps[] = { device->GetCBVSRVUAVHeap(), device->GetSamplerHeap() };
		commandList->SetDescriptorHeaps(2, heaps);
	}
}
