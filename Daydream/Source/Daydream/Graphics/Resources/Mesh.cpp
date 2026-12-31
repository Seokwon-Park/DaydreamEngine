#include "DaydreamPCH.h"
#include "Mesh.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"


namespace Daydream
{
	Mesh::Mesh(RenderDevice& _device, const MeshData& _meshData)
	{
		vertexBuffer = VertexBuffer::CreateStatic(_device, (UInt32)_meshData.vertices.Size() * sizeof(Vertex), sizeof(Vertex), _meshData.vertices.Data());
		indexBuffer = IndexBuffer::Create(_device, _meshData.indices.Data(), (UInt32)_meshData.indices.Size());

	}
	Mesh::Mesh(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer)
	{
		vertexBuffer = Move(_vertexBuffer);
		indexBuffer = Move(_indexBuffer);
	}

	Mesh::~Mesh()
	{
		vertexBuffer.Reset();
		indexBuffer.Reset();
	}

	void Mesh::Bind()
	{

	}
	SharedPtr<Mesh> Mesh::Create()
	{
		return MakeShared<Mesh>();
	}

	SharedPtr<Mesh> Mesh::Create(RenderDevice& _device, const MeshData& _meshData)
	{
		if (_meshData.vertices.IsEmpty() || _meshData.indices.IsEmpty())
		{
			DAYDREAM_CORE_ERROR("The mesh {} has no triangles!", _meshData.name);
			return nullptr;
		}
		SharedPtr<Mesh> mesh = MakeShared<Mesh>(_device, _meshData);
		if (mesh->vertexBuffer == nullptr || mesh->indexBuffer == nullptr) return nullptr;
		return mesh;
	}

	SharedPtr<Mesh> Mesh::Create(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer)
	{
		if (_vertexBuffer == nullptr || _indexBuffer == nullptr) return nullptr;
		return MakeShared<Mesh>(Move(_vertexBuffer), Move(_indexBuffer));
	}
}