#include "DaydreamPCH.h"
#include "D3D11RenderDevice.h"
#include "D3D11RenderContext.h"
#include "D3D11Buffer.h"
#include "D3D11Swapchain.h"
#include "D3D11Shader.h"
#include "D3D11VertexShader.h"
#include "D3D11GraphicsPipelineState.h"
#include "D3D11GuiRenderer.h"
#include "D3D11Texture.h"
#include "D3D11TextureCube.h"
#include "D3D11TextureView.h"
#include "D3D11Sampler.h"

#include "Daydream/Graphics/Utility/GraphicsUtility.h"

#include <d3d11_4.h>

namespace Daydream
{
	D3D11RenderDevice::D3D11RenderDevice()
	{
		API = RendererAPIType::DirectX11;
	}

	D3D11RenderDevice::~D3D11RenderDevice()
	{
		//#if defined(DEBUG) || defined(_DEBUG)
		//		Microsoft::WRL::ComPtr<ID3D11Debug> DXGIDebug;
		//
		//		if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&DXGIDebug))))
		//		{
		//			DXGIDebug->ReportLiveDeviceObjects(D3D11_RLDO_DETAIL | D3D11_RLDO_IGNORE_INTERNAL);
		//			DXGIDebug = nullptr;
		//		}
		//#endif
				/*dxgiAdapter->Release();
				dxgiDevice->Release();
				dxgiFactory->Release();*/
				//device.Reset();
	}

	bool D3D11RenderDevice::Init()
	{
		UInt32 creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

#if defined(_DEBUG)
		// If the project is in a debug build, enable debugging via SDK Layers.
		creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

		D3D_FEATURE_LEVEL featureLevels[] =
		{
			D3D_FEATURE_LEVEL_11_1,
			D3D_FEATURE_LEVEL_11_0,
			D3D_FEATURE_LEVEL_10_1,
			D3D_FEATURE_LEVEL_11_0,
			D3D_FEATURE_LEVEL_9_3,
			D3D_FEATURE_LEVEL_9_2,
			D3D_FEATURE_LEVEL_9_1,
		};


		D3D_DRIVER_TYPE driverType = D3D_DRIVER_TYPE_HARDWARE;
		HRESULT hr = D3D11CreateDevice(
			nullptr,
			driverType,
			nullptr,
			creationFlags,
			featureLevels,
			ARRAYSIZE(featureLevels),
			D3D11_SDK_VERSION,
			device.GetAddressOf(),
			&featureLevel,
			deviceContext.GetAddressOf());

		if (FAILED(hr))
		{
			DAYDREAM_CORE_ERROR("Failed to create the DirectX11 device! (0x{0:08X})", static_cast<UInt32>(hr));
			return false;
		}

		// 렌더 스레드가 그리는 동안 메인 스레드도 버퍼에 데이터를 쓰므로 컨텍스트가 스스로 잠그게 한다
		ComPtr<ID3D11Multithread> multithread;
		if (SUCCEEDED(deviceContext.As(&multithread)))
		{
			multithread->SetMultithreadProtected(TRUE);
		}

		device->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()));
		dxgiDevice->GetParent(IID_PPV_ARGS(dxgiAdapter.GetAddressOf()));
		dxgiAdapter->GetParent(IID_PPV_ARGS(dxgiFactory.GetAddressOf()));

		//Here is For Get DX11 Version
		DXGI_ADAPTER_DESC adapterDescription; // Vendor
		SecureZeroMemory(&adapterDescription, sizeof(DXGI_ADAPTER_DESC));
		char videoCardDescription[128]; // Renderer
		LARGE_INTEGER driverVersion; // Version

		// Vendor
		dxgiAdapter->GetDesc(&adapterDescription);
		dxgiAdapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &driverVersion);

		// Renderer
		wcstombs_s(NULL, videoCardDescription, 128, adapterDescription.Description, 128);

		// Version
		String major, minor, release, build;
		major = ToString(HIWORD(driverVersion.HighPart));
		minor = ToString(LOWORD(driverVersion.HighPart));
		release = ToString(HIWORD(driverVersion.LowPart));
		build = ToString(LOWORD(driverVersion.LowPart));

		String version;
		version = major + "." + minor + "." + release + "." + build;

		//dxgiFactory->Release();
		//dxgiAdapter->Release();
		//dxgiDevice->Release();

		////Set DX11 DebugMode
		//if (debugLayerEnabled)
		//{
		//	device->QueryInterface(IID_PPV_ARGS(debugLayer.GetAddressOf()));
		//	debugLayer->ReportLiveDeviceObjects(D3D11_RLDO_IGNORE_INTERNAL);
		//	ID3D11InfoQueue* infoQueue;
		//	device->QueryInterface(IID_PPV_ARGS(&infoQueue));
		//	D3D11_MESSAGE_ID hide[] = { D3D11_MESSAGE_ID_DEVICE_DRAW_SAMPLER_NOT_SET };
		//	D3D11_INFO_QUEUE_FILTER filter;
		//	memset(&filter, 0, sizeof(filter));
		//	filter.DenyList.NumIDs = 1;
		//	filter.DenyList.pIDList = hide;
		//	infoQueue->AddStorageFilterEntries(&filter);
		//}

		info.APIName = "DirectX11 Info:";
		info.vendor = GraphicsUtility::GetVendor(adapterDescription.VendorId);
		info.physicalDeviceInfo = videoCardDescription;
		info.version = version;
		return true;
	}

	void D3D11RenderDevice::Shutdown()
	{
	}

	UniquePtr<RenderContext> D3D11RenderDevice::CreateContext()
	{
		return MakeUnique<D3D11RenderContext>(this);
	}
	SharedPtr<RenderCommandList> D3D11RenderDevice::CreateRenderCommandList()
	{
		return MakeShared<RenderCommandList>();
	}
	UniquePtr<GPUBuffer> D3D11RenderDevice::CreateGPUBuffer(const BufferDesc& _desc)
	{
		UniquePtr<D3D11GPUBuffer> result = MakeUnique<D3D11GPUBuffer>(this, _desc);
		if (!result->IsValid()) return nullptr;
		return result;
	}
	UniquePtr<GPUTexture> D3D11RenderDevice::CreateGPUTexture(const TextureDesc& _desc)
	{
		UniquePtr<D3D11GPUTexture> result = MakeUnique<D3D11GPUTexture>(this, _desc);
		if (!result->IsValid()) return nullptr;
		return result;
	}
	UniquePtr<TextureView> D3D11RenderDevice::CreateTextureView(Texture* _texture, const TextureViewDesc& _desc)
	{
		D3D11GPUTexture* texture = Cast<D3D11GPUTexture*>(_texture->GetGPUTexture());
		UniquePtr<D3D11TextureView> result = MakeUnique<D3D11TextureView>(this, texture, _desc);
		if (!result->IsValid()) return nullptr;
		return result;
	}
	//SharedPtr<VertexBuffer> D3D11RenderDevice::CreateDynamicVertexBuffer(UInt32 _size, UInt32 _stride, UInt32 _initialDataSize, const void* _initialData)
	//{
	//	BufferDesc desc{};
	//	desc.bufferUsage = BufferUsage::Vertex;
	//	desc.memoryUsage = MemoryUsage::Dynamic;
	//	desc.size = _size;
	//	desc.initialData = _initialData;

	//	SharedPtr<D3D11GPUBuffer> gpuBuffer = MakeShared<D3D11GPUBuffer>(this, desc);

	//	SharedPtr<VertexBuffer> vertexBuffer = MakeShared<VertexBuffer>(gpuBuffer, _stride);
	//	if (_initialData != nullptr)
	//	{
	//		vertexBuffer->UpdateData(_initialData, _initialDataSize);
	//	}
	//	return vertexBuffer;
	//}

	//SharedPtr<VertexBuffer> D3D11RenderDevice::CreateStaticVertexBuffer(UInt32 _size, UInt32 _stride, const void* _initialData)
	//{
	//	BufferDesc desc{};
	//	desc.bufferUsage = BufferUsage::Vertex;
	//	desc.memoryUsage = MemoryUsage::Static;
	//	desc.size = _size;
	//	desc.initialData = _initialData;

	//	SharedPtr<D3D11GPUBuffer> gpuBuffer = MakeShared<D3D11GPUBuffer>(this, desc);

	//	return MakeShared<VertexBuffer>(gpuBuffer, _stride);
	//}

	//SharedPtr<IndexBuffer> D3D11RenderDevice::CreateIndexBuffer(const UInt32* _indices, UInt32 _count)
	//{
	//	BufferDesc desc{};
	//	desc.bufferUsage = BufferUsage::Index;
	//	desc.memoryUsage = MemoryUsage::Static;
	//	desc.size = sizeof(UInt32) * _count;
	//	desc.initialData = _indices;

	//	SharedPtr<D3D11GPUBuffer> gpuBuffer = MakeShared<D3D11GPUBuffer>(this, desc);

	//	return  MakeShared<IndexBuffer>(gpuBuffer, _count);
	//}

	//SharedPtr<ConstantBuffer> D3D11RenderDevice::CreateConstantBuffer(UInt32 _size)
	//{
	//	BufferDesc desc{};
	//	desc.bufferUsage = BufferUsage::Constant;
	//	desc.memoryUsage = MemoryUsage::Dynamic;
	//	desc.size = _size;

	//	SharedPtr<D3D11GPUBuffer> gpuBuffer = MakeShared<D3D11GPUBuffer>(this, desc);

	//	return MakeShared<ConstantBuffer>(gpuBuffer);
	//}

	//}

	UniquePtr<GraphicsPipelineState> D3D11RenderDevice::CreatePipelineState(const GraphicsPipelineStateDesc& _desc)
	{
		UniquePtr<D3D11GraphicsPipelineState> result = MakeUnique<D3D11GraphicsPipelineState>(this, _desc);
		if (!result->IsValid()) return nullptr;
		return result;
	}

	SharedPtr<Shader> D3D11RenderDevice::CreateShader(const ShaderType& _type)
	{
		switch (_type)
		{
		case ShaderType::None:  return nullptr;
		case ShaderType::Vertex: return MakeShared<D3D11VertexShader>(this);
		case ShaderType::Hull: return nullptr;
		case ShaderType::Domain: return nullptr;
		case ShaderType::Geometry: return nullptr;
		case ShaderType::Pixel: return MakeShared<D3D11PixelShader>(this);
		case ShaderType::Compute: return nullptr;
		default:
			break;
		}
		return SharedPtr<Shader>();
	}

	UniquePtr<Swapchain> D3D11RenderDevice::CreateSwapchain(void* _osWindow, const SwapchainDesc& _desc)
	{
		UniquePtr<D3D11Swapchain> swapchain = MakeUnique<D3D11Swapchain>(this, _osWindow, _desc);
		if (!swapchain->IsValid())
		{
			return nullptr;
		}
		return swapchain;
	}

	//SharedPtr<Texture2D> D3D11RenderDevice::CreateTexture2D(const void* _imageData, const TextureDesc& _desc)
	//{
	//	//return MakeShared<D3D11Texture2D>(this, _path, _desc);
	//	return MakeShared<D3D11Texture2D>(this, _desc, _imageData);
	//}

	//SharedPtr<Texture2D> D3D11RenderDevice::CreateEmptyTexture2D(const TextureDesc& _desc)
	//{
	//	return MakeShared<D3D11Texture2D>(this, _desc);
	//}

	//SharedPtr<TextureCube> D3D11RenderDevice::CreateTextureCube(Array<const void*>& _imageDatas, const TextureDesc& _desc)
	//{
	//	return MakeShared<D3D11TextureCube>(this, _desc, _imageDatas);
	//}

	//SharedPtr<TextureCube> D3D11RenderDevice::CreateTextureCube(const Array<SharedPtr<Texture2D>>& _textures, const TextureDesc& _desc)
	//{
	//	Array<const void*> dummy;
	//	SharedPtr<D3D11TextureCube> textureCube = MakeShared<D3D11TextureCube>(this, _desc, dummy);
	//	for (int i = 0; i < _textures.size(); ++i)
	//	{
	//		CopyTextureToCubemapFace(
	//			textureCube.get(),   // 대상: 큐브맵 리소스
	//			i,                             // 대상 면 인덱스
	//			_textures[i].get()// 원본: Texture2D 리소스
	//		);
	//	}
	//	return textureCube;
	//}

	//SharedPtr<TextureCube> D3D11RenderDevice::CreateEmptyTextureCube(const TextureDesc& _desc)
	//{
	//	Array<const void*> dummy;
	//	auto textureCube = MakeShared<D3D11TextureCube>(this, _desc, dummy);
	//	return textureCube;
	//}

	UniquePtr<Sampler> D3D11RenderDevice::CreateSampler(const SamplerDesc& _desc)
	{
		UniquePtr<D3D11Sampler> result = MakeUnique<D3D11Sampler>(this, _desc);
		if (!result->IsValid()) return nullptr;
		return result;
	}

	UniquePtr<GuiRenderer> D3D11RenderDevice::CreateGuiRenderer()
	{
		UniquePtr<D3D11GuiRenderer> result = MakeUnique<D3D11GuiRenderer>(this);
		if (!result->IsValid()) return nullptr;
		return result;
	}
}