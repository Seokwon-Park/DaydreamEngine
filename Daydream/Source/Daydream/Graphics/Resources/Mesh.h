#pragma once

#include "Daydream/Graphics/Resources/Buffer.h"
#include "Daydream/Graphics/Resources/Material.h"
#include "Daydream/Graphics/Resources/MeshShape.h"



namespace Daydream
{
	static constexpr int maxBoneInfluence = 4;

	struct Vertex
	{
		Vector3 position;
		Vector3 normal;
		Vector3 tangent;
		Vector2 texCoord;
	};

	struct SkeletalVertex
	{
		Vector3 position;
		Vector3 normal;
		Vector3 tangent;
		Vector2 texCoord;

		Int32 boneIDs[maxBoneInfluence];
		Float32 weights[maxBoneInfluence];

		SkeletalVertex()
		{
			for (int i = 0; i < maxBoneInfluence; i++)
			{
				boneIDs[i] = -1;
				weights[i] = 0.0f;
			}
		}
	};

	struct MeshData
	{
		Array<Vertex> vertices;
		Array<UInt32> indices;
		Vector3 centerOffset;
		Path basePath;
		String name;
	};

	struct SkeletalMeshData
	{
		Array<Vertex> vertices;
		Array<UInt32> indices;
		MaterialData materialData;
		Path basePath;
		String name;
		// TODO : 필요한것들
	};

	class Mesh : public Asset
	{
	public:
		ASSET_CLASS_TYPE(Mesh)
		Mesh() {};
		Mesh(RenderDevice& _device, const MeshData& _meshData);
		Mesh(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer, MeshShape _shape);   // _shape has the same triangles as the buffers
		~Mesh();

		VertexBuffer* GetVertexBuffer() const { return vertexBuffer.Get(); }
		IndexBuffer* GetIndexBuffer() const { return indexBuffer.Get(); }
		UInt32 GetIndexCount() const { return indexBuffer->GetIndexCount(); }
		const MeshShape& GetShape() const { return shape; }

		void Bind();

		// nullptr if there are no triangles or a buffer could not be created
		static SharedPtr<Mesh> Create();
		static SharedPtr<Mesh> Create(RenderDevice& _device, const MeshData& _meshData);
		static SharedPtr<Mesh> Create(UniquePtr<VertexBuffer> _vertexBuffer, UniquePtr<IndexBuffer> _indexBuffer, MeshShape _shape);
	private:
		UniquePtr<VertexBuffer> vertexBuffer;
		UniquePtr<IndexBuffer> indexBuffer;
		MeshShape shape;
	};
}