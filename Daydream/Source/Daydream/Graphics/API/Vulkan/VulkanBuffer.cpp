#include "DaydreamPCH.h"
#include "VulkanBuffer.h"
#include "VulkanUtility.h"

namespace Daydream
{
	VulkanGPUBuffer::VulkanGPUBuffer(VulkanRenderDevice* _device, const BufferDesc& _desc)
		:GPUBuffer(_desc)
	{
		device = _device;

		// 1. 유틸리티를 통해 구조체 변환
		vk::BufferCreateInfo bufferInfo = GraphicsUtility::Vulkan::ConvertToVkImageCreateInfo(_desc);
		vma::AllocationCreateInfo allocInfo = GraphicsUtility::Vulkan::ConvertToVMAAllocationInfo(_desc);

		std::tie(buffer, bufferAllocation) = device->GetAllocator().createBufferUnique(bufferInfo, allocInfo);

		vma::AllocationInfo allocationInfo;
		device->GetAllocator().getAllocationInfo(bufferAllocation.get(), &allocationInfo);
		mappedData = allocationInfo.pMappedData;
	}

	VulkanGPUBuffer::~VulkanGPUBuffer()
	{
	}

	void VulkanGPUBuffer::UpdateData(const void* _data, UInt32 _size)
	{
		if (desc.memoryUsage == MemoryUsage::Static)
		{
			DAYDREAM_CORE_DEBUGBREAK("Memory Usage Static cannot update buffer data!");
		}
		memcpy(mappedData, _data, _size);
	}

	bool VulkanGPUBuffer::ReadData(void* _outData, UInt32 _size)
	{
		// GPU가 쓴 것이 CPU 캐시에 바로 보이지 않는 메모리도 있다
		device->GetAllocator().invalidateAllocation(bufferAllocation.get(), 0, VK_WHOLE_SIZE);
		memcpy(_outData, mappedData, _size);
		return true;
	}

	//VulkanVertexBuffer::VulkanVertexBuffer(VulkanRenderDevice* _device, MemoryUsage _usage, UInt32 _size)
	//{
	//	device = _device;
	//	size = _size;
	//	usage = _usage;

	//	vk::BufferCreateInfo bufferInfo{};
	//	vma::AllocationCreateInfo allocInfo{};

	//	if (usage == MemoryUsage::Static)
	//	{
	//		bufferInfo.size = _size;
	//		bufferInfo.usage = vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer;
	//		bufferInfo.sharingMode = vk::SharingMode::eExclusive;

	//		allocInfo.usage = vma::MemoryUsage::eGpuOnly;
	//		allocInfo.flags = {};

	//		std::tie(vertexBuffer, vertexBufferAllocation) = device->CreateBuffer(bufferInfo, allocInfo);
	//	}
	//	else if (usage == MemoryUsage::Dynamic)
	//	{
	//		bufferInfo.size = _size;
	//		bufferInfo.usage = vk::BufferUsageFlagBits::eVertexBuffer;
	//		bufferInfo.sharingMode = vk::SharingMode::eExclusive;

	//		allocInfo.usage = vma::MemoryUsage::eCpuToGpu;
	//		allocInfo.flags = vma::AllocationCreateFlagBits::eMapped | vma::AllocationCreateFlagBits::eHostAccessSequentialWrite;

	//		std::tie(vertexBuffer, vertexBufferAllocation) = device->CreateBuffer(bufferInfo, allocInfo);

	//		vma::AllocationInfo allocationInfo;
	//		device->GetAllocator().getAllocationInfo(vertexBufferAllocation.get(), &allocationInfo);

	//		mappedData = allocationInfo.pMappedData;
	//	}
	//}

	//VulkanVertexBuffer::~VulkanVertexBuffer()
	//{

	//}

	//void VulkanVertexBuffer::Bind() const
	//{
	//	vk::DeviceSize offset = 0;
	//}

	//void VulkanVertexBuffer::SetData(const void* _data, UInt32 _dataSize)
	//{
	//	if (usage == MemoryUsage::Static)
	//	{
	//		DAYDREAM_CORE_ASSERT(false, "Cannot call SetData on a static buffer after creation!");
	//	}
	//	//void* mappedMemory = device->GetDevice().mapMemory(vertexBufferMemory.get(), 0, _dataSize);
	//	//memcpy(mappedMemory, _data, _dataSize);
	//	//device->GetDevice().unmapMemory(vertexBufferMemory.get());
	//	memcpy(mappedData, _data, _dataSize);
	//}
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//VulkanIndexBuffer::VulkanIndexBuffer(VulkanRenderDevice* _device, UInt32 _indexCount)
	//{
	//	device = _device;
	//	indexCount = _indexCount;

	//	vk::BufferCreateInfo bufferInfo{};
	//	vma::AllocationCreateInfo allocInfo{};

	//	UInt32 bufferSize = sizeof(UInt32) * _indexCount;

	//	bufferInfo.size = bufferSize;
	//	bufferInfo.usage = vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eIndexBuffer;
	//	bufferInfo.sharingMode = vk::SharingMode::eExclusive;

	//	allocInfo.usage = vma::MemoryUsage::eGpuOnly;
	//	allocInfo.flags = {};

	//	std::tie(indexBuffer, indexBufferAllocation) = device->CreateBuffer(bufferInfo, allocInfo);
	//}

	//void VulkanIndexBuffer::Bind() const
	//{
	//}

	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//VulkanConstantBuffer::VulkanConstantBuffer(VulkanRenderDevice* _device, UInt32 _size)
	//{
	//	device = _device;
	//	size = _size;

	//	vk::BufferCreateInfo bufferInfo{};
	//	vma::AllocationCreateInfo allocInfo{};

	//	bufferInfo.size = _size;
	//	bufferInfo.usage =  vk::BufferUsageFlagBits::eUniformBuffer;
	//	bufferInfo.sharingMode = vk::SharingMode::eExclusive;

	//	allocInfo.usage = vma::MemoryUsage::eCpuToGpu;
	//	allocInfo.flags = vma::AllocationCreateFlagBits::eMapped | vma::AllocationCreateFlagBits::eHostAccessSequentialWrite;

	//	//device->CreateBuffer(_size, vk::BufferUsageFlagBits::eUniformBuffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
	//	std::tie(constantBuffer, constantBufferAllocation) = device->CreateBuffer(bufferInfo, allocInfo);

	//	vma::AllocationInfo allocationInfo;
	//	device->GetAllocator().getAllocationInfo(constantBufferAllocation.get(), &allocationInfo);

	//	mappedData = allocationInfo.pMappedData;
	//}

	//VulkanConstantBuffer::~VulkanConstantBuffer()
	//{

	//}

	//void VulkanConstantBuffer::UpdateData(const void* _data, UInt32 _size)
	//{
	//	memcpy(mappedData, _data, _size);
	//}

}
