#include "DaydreamPCH.h"
#include "Mesh.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"


namespace Daydream
{
	Mesh::Mesh(RenderDevice& _device, const MeshData& _meshData)
	{
		vertexBuffer = VertexBuffer::CreateStatic(_device, (UInt32)_meshData.vertices.Size() * sizeof(Vertex), sizeof(Vertex), _meshData.vertices.Data());
		indexBuffer = IndexBuffer::Create(_device, _meshData.indices.Data(), (UInt32)_meshData.indices.Size());

		Array<Vector3> positions;
		positions.Reserve(_meshData.vertices.Size());
		for (const Vertex& vertex : _meshData.vertices) positions.Add(vertex.position);
		shape = MeshShape(Move(positions), _meshData.indices);
	}
	Mesh::Mesh(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer, MeshShape _shape)
	{
		vertexBuffer = Move(_vertexBuffer);
		indexBuffer = Move(_indexBuffer);
		shape = Move(_shape);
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

	SharedPtr<Mesh> Mesh::Create(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer, MeshShape _shape)
	{
		if (_vertexBuffer == nullptr || _indexBuffer == nullptr) return nullptr;
		return MakeShared<Mesh>(Move(_vertexBuffer), Move(_indexBuffer), Move(_shape));
	}
}