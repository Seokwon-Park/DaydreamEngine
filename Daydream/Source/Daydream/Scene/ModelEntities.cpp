#include "DaydreamPCH.h"
#include "ModelEntities.h"

#include "Daydream/Asset/AssetManager.h"
#include "Daydream/Graphics/Resources/Model.h"
#include "Components/MeshRendererComponent.h"
#include "Components/TransformComponent.h"

namespace Daydream
{
	namespace
	{
		Entity CreateFromNode(Scene& _scene, const NodeData& _node, const Array<AssetHandle>& _meshes, const Array<AssetHandle>& _materials)
		{
			const Entity entity = CreateEntity(_scene, _node.name.IsEmpty() ? String("Node") : _node.name);
			_scene.store.Set(entity, TransformComponent{ _node.transform });
			if (_node.meshIndex != -1)
			{
				_scene.store.Set(entity, MeshRendererComponent{ .mesh = _meshes[_node.meshIndex], .material = _materials[_node.materialIndex] });
			}

			for (const NodeData& child : _node.children)
			{
				SetParent(_scene, CreateFromNode(_scene, child, _meshes, _materials), entity);
			}
			return entity;
		}
	}

	Entity CreateEntityFromModel(Scene& _scene, AssetManager& _assetManager, AssetHandle _model)
	{
		Model* model = _assetManager.GetAsset<Model>(_model);
		if (model == nullptr) return Entity{};

		return CreateFromNode(_scene, model->GetRootNode(), model->GetMeshes(), model->GetMaterials());
	}
}
