#include "DaydreamPCH.h"
#include "D3D11Buffer.h"

#include "D3D11RenderDevice.h"
#include "D3D11Utility.h"

namespace Daydream
{
	D3D11GPUBuffer::D3D11GPUBuffer(D3D11RenderDevice* _device, const BufferDesc& _desc)
		:GPUBuffer(_desc)
	{
		device = _device;

		D3D11_BUFFER_DESC bufferDesc = GraphicsUtility::DirectX11::ConvertToD3D11BufferDesc(_desc);

		HRESULT result = 0;
		result = device->GetDevice()->CreateBuffer(&bufferDesc, nullptr, buffer.GetAddressOf());
		if (FAILED(result))
		{
			device->ReportCreateFailure(_desc, GraphicsUtility::DirectX::DescribeResult(result));
			return;
		}

		if (GraphicsUtility::HasFlag(_desc.bufferUsage, BufferUsage::ShaderResource))
		{
			// Raw, because SPIRV-Cross turns StructuredBuffer into ByteAddressBuffer.
			D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
			srvDesc.Format = DXGI_FORMAT_R32_TYPELESS;
			srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
			srvDesc.BufferEx.NumElements = bufferDesc.ByteWidth / sizeof(UInt32);
			srvDesc.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;

			result = device->GetDevice()->CreateShaderResourceView(buffer.Get(), &srvDesc, srv.GetAddressOf());
			if (FAILED(result))
			{
				device->ReportCreateFailure(_desc, GraphicsUtility::DirectX::DescribeResult(result));
				buffer = nullptr;
			}
		}
	}


	D3D11GPUBuffer::~D3D11GPUBuffer()
	{
	}


	void D3D11GPUBuffer::UpdateData(const void* _data, UInt32 _size)
	{
		D3D11_MAP map;
		switch (desc.memoryUsage)
		{
		case MemoryUsage::Dynamic:
			map = D3D11_MAP_WRITE_DISCARD;
			break;
		case MemoryUsage::Upload:
			map = D3D11_MAP_WRITE;
			break;
		case MemoryUsage::Readback:
			map = D3D11_MAP_READ;
			break;
		case MemoryUsage::Static:
		default:
			break;
		}
		D3D11_MAPPED_SUBRESOURCE data;
		const HRESULT result = device->GetContext()->Map(buffer.Get(), 0, map, 0, &data);
		if (FAILED(result))
		{
			device->ReportFailure("Could not write to a buffer: " + GraphicsUtility::DirectX::DescribeResult(result));
			return;
		}
		memcpy(data.pData, _data, _size);
		device->GetContext()->Unmap(buffer.Get(), 0);
	}

	bool D3D11GPUBuffer::ReadData(void* _outData, UInt32 _size)
	{
		D3D11_MAPPED_SUBRESOURCE data;
		if (FAILED(device->GetContext()->Map(buffer.Get(), 0, D3D11_MAP_READ, 0, &data))) return false;
		memcpy(_outData, data.pData, _size);
		device->GetContext()->Unmap(buffer.Get(), 0);
		return true;
	}

	//D3D11VertexBuffer::D3D11VertexBuffer(D3D11RenderDevice* _device, MemoryUsage _usage, UInt32 _size, UInt32 _stride, const void* _initialData)
	//{
	//	device = _device;
	//	stride = _stride;
	//	usage = _usage;

	//	D3D11_BUFFER_DESC bufferDesc;
	//	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	//	bufferDesc.ByteWidth = _size;
	//	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	//	bufferDesc.MiscFlags = 0;
	//	bufferDesc.StructureByteStride = 0;
	//	
	//	HRESULT hr;
	//	if (usage == MemoryUsage::Static)
	//	{
	//		bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
	//		bufferDesc.CPUAccessFlags = 0;
	//		D3D11_SUBRESOURCE_DATA initialData;
	//		ZeroMemory(&initialData, sizeof(initialData));
	//		initialData.pSysMem = _initialData;
	//		initialData.SysMemPitch = 0;
	//		initialData.SysMemSlicePitch = 0;

	//		hr = device->GetDevice()->CreateBuffer(&bufferDesc, &initialData, vertexBuffer.GetAddressOf());
	//	}
	//	else
	//	{
	//		bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	//		bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	//		hr = device->GetDevice()->CreateBuffer(&bufferDesc, nullptr, vertexBuffer.GetAddressOf());
	//	}
	//	DAYDREAM_CORE_ASSERT(SUCCEEDED(hr), "Failed to create VertexBuffer");
	//}

	//D3D11VertexBuffer::~D3D11VertexBuffer()
	//{
	//}
	//void D3D11VertexBuffer::Bind() const
	//{
	//	UINT offset = 0;
	//	device->GetContext()->IASetVertexBuffers(0, 1, vertexBuffer.GetAddressOf(), &stride, &offset);
	//}
	//void D3D11VertexBuffer::Unbind() const
	//{
	//}
	//void Daydream::D3D11VertexBuffer::SetData(const void* _data, UInt32 _dataSize)
	//{
	//	if (usage == MemoryUsage::Static)
	//	{
	//		DAYDREAM_CORE_ASSERT(false, "Cannot call SetData on a static buffer after creation!");
	//		return;
	//	}
	//	D3D11_MAPPED_SUBRESOURCE sub;
	//	device->GetContext()->Map(vertexBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &sub);
	//	memcpy(sub.pData, _data, _dataSize);
	//	device->GetContext()->Unmap(vertexBuffer.Get(), 0);
	//}
	//D3D11IndexBuffer::D3D11IndexBuffer(D3D11RenderDevice* _device, const UInt32* _indices, UInt32 _indexCount)
	//{
	//	device = _device;
	//	indexCount = _indexCount;

	//	D3D11_BUFFER_DESC bufferDesc;
	//	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	//	bufferDesc.ByteWidth = sizeof(UInt32) * indexCount;
	//	bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
	//	bufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	//	bufferDesc.CPUAccessFlags = 0;
	//	bufferDesc.MiscFlags = 0;
	//	bufferDesc.StructureByteStride = 0;

	//	D3D11_SUBRESOURCE_DATA indexData;
	//	ZeroMemory(&indexData, sizeof(indexData));
	//	indexData.pSysMem = _indices;
	//	indexData.SysMemPitch = 0;
	//	indexData.SysMemSlicePitch = 0;

	//	device->GetDevice()->CreateBuffer(&bufferDesc, &indexData, indexBuffer.GetAddressOf());
	//}


	//D3D11IndexBuffer::~D3D11IndexBuffer()
	//{
	//}
	//void D3D11IndexBuffer::Bind() const
	//{
	//	device->GetContext()->IASetIndexBuffer(indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
	//}
	//void D3D11IndexBuffer::Unbind() const
	//{
	//}

	//D3D11ConstantBuffer::D3D11ConstantBuffer(D3D11RenderDevice* _device, UInt32 _size)
	//{
	//	device = _device;

	//	D3D11_BUFFER_DESC bufferDesc;
	//	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	//	bufferDesc.ByteWidth = _size;
	//	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	//	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	//	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	//	bufferDesc.MiscFlags = 0;
	//	bufferDesc.StructureByteStride = 0;

	//	device->GetDevice()->CreateBuffer(&bufferDesc, nullptr, constantBuffer.GetAddressOf());
	//}
	//D3D11ConstantBuffer::~D3D11ConstantBuffer()
	//{
	//}

	//void D3D11ConstantBuffer::UpdateData(const void* _data, UInt32 _size)
	//{
	//	D3D11_MAPPED_SUBRESOURCE data;
	//	device->GetContext()->Map(constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &data);
	//	memcpy(data.pData, _data, _size);
	//	device->GetContext()->Unmap(constantBuffer.Get(), 0);
	//}
}