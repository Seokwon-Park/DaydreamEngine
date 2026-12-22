#pragma once

#include "Mesh.h"
#include "Material.h"
#include "Daydream/Asset/Asset.h"


namespace Daydream
{
	struct NodeData
	{
		String name;
		Transform transform = Transform();
		Int32 meshIndex = -1; // 이 노드가 메쉬를 보유하고 있는지?(modelData.meshes의 인덱스)
		Int32 materialIndex = -1; // 이 노드가 메쉬를 보유하고 있는지?(modelData.meshes의 인덱스)
		Array<NodeData> children; // 자식 노드들
	};

	struct ModelData
	{
		Array<MeshData> meshes;
		Array<SkeletalMeshData> skeletalMeshes;
		Array<MaterialData> materials;

		NodeData rootNode;

		Bool isSkeletalModel = false;
	};

	class Model : public Asset
	{
	public:
		ASSET_CLASS_TYPE(Model)
		Model() = default;
		Model(SharedPtr<ModelData> _data);
		//Model(SharedPtr<Mesh> _mesh);
		~Model();
		
		void Load(const Path & _path);
		void AddMesh(AssetHandle _meshHandle) { meshes.Add(_meshHandle); }
		void AddMaterial(AssetHandle _materialHandle) { materials.Add(_materialHandle); }

		const Array<AssetHandle>& GetMeshes() const { return meshes; }
		const Array<AssetHandle>& GetMaterials() const { return materials; }
		const NodeData& GetRootNode() const { return rootNode; }
		static SharedPtr<Model> Create(SharedPtr<ModelData> _data);
		//static SharedPtr<Model> Create(SharedPtr<Mesh> _mesh);
	private:
		NodeData rootNode;
		Array<AssetHandle> meshes;
		Array<AssetHandle> materials;
	};
}