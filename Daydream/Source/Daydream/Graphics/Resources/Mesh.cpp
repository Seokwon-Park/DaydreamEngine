#include "DaydreamPCH.h"
#include "Mesh.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"

#include "Daydream/Graphics/Core/Renderer.h"

#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	Mesh::Mesh(const MeshData& _meshData)
	{
		vertexBuffer = VertexBuffer::CreateStatic((UInt32)_meshData.vertices.Size() * sizeof(Vertex), sizeof(Vertex), _meshData.vertices.Data());
		indexBuffer = IndexBuffer::Create(_meshData.indices.Data(), (UInt32)_meshData.indices.Size());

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

	SharedPtr<Mesh> Mesh::Create(const MeshData& _meshData)
	{
		return MakeShared<Mesh>(_meshData);
	}

	SharedPtr<Mesh> Mesh::Create(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer)
	{
		return MakeShared<Mesh>(Move(_vertexBuffer), Move(_indexBuffer));
	}
}