#include "DaydreamPCH.h"
#include "Scene.h"

#include "Daydream/Asset/AssetManager.h"
#include "Daydream/Graphics/Resources/Model.h"
#include "Components/MeshRendererComponent.h"
#include "Components/TransformComponent.h"

namespace Daydream
{
	namespace
	{
		void RemoveFrom(Array<Entity>& _entities, Entity _entity)
		{
			const UInt32 index = _entities.Find(_entity);
			if (index != Array<Entity>::InvalidIndex) _entities.RemoveAt(index);
		}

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

	Entity CreateEntity(Scene& _scene, const String& _name)
	{
		const Entity entity = _scene.store.Create();
		DAYDREAM_CORE_ASSERT(!entity.IsNull(), "Too many entities");

		if (!_name.IsEmpty()) _scene.store.Set(entity, NameComponent{ _name });
		_scene.store.Set(entity, HierarchyComponent{});
		_scene.store.Set(entity, TransformComponent{});
		_scene.rootEntities.Add(entity);
		return entity;
	}

	Entity CreateEntityFromModel(Scene& _scene, AssetManager& _assetManager, AssetHandle _model)
	{
		Model* model = _assetManager.GetAsset<Model>(_model);
		if (model == nullptr) return Entity{};

		return CreateFromNode(_scene, model->GetRootNode(), model->GetMeshes(), model->GetMaterials());
	}

	void DestroyEntity(Scene& _scene, Entity _entity)
	{
		if (const HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity))
		{
			// 자식이 지워지면서 목록에서 빠지므로 복사해서 돈다
			const Array<Entity> children = hierarchy->children;
			for (Entity child : children)
			{
				DestroyEntity(_scene, child);
			}

			SetParent(_scene, _entity, Entity{});
			RemoveFrom(_scene.rootEntities, _entity);
		}
		_scene.store.Destroy(_entity);
	}

	void SetParent(Scene& _scene, Entity _entity, Entity _parent)
	{
		HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity);
		HierarchyComponent* newParent = _scene.store.Find<HierarchyComponent>(_parent);
		if (hierarchy == nullptr || (newParent == nullptr && !_parent.IsNull()))
		{
			DAYDREAM_CORE_ERROR("[Scene] Cannot set the parent - entity not found!");
			return;
		}
		if (hierarchy->parent == _parent) return;

		if (IsInside(_scene, _parent, _entity))
		{
			DAYDREAM_CORE_ERROR("[Scene] Cannot move an entity into itself!");
			return;
		}

		HierarchyComponent* oldParent = _scene.store.Find<HierarchyComponent>(hierarchy->parent);
		RemoveFrom(oldParent != nullptr ? oldParent->children : _scene.rootEntities, _entity);
		(newParent != nullptr ? newParent->children : _scene.rootEntities).Add(_entity);
		hierarchy->parent = _parent;
	}

	Entity GetParent(const Scene& _scene, Entity _entity)
	{
		const HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity);
		return hierarchy != nullptr ? hierarchy->parent : Entity{};
	}

	bool IsInside(const Scene& _scene, Entity _entity, Entity _ancestor)
	{
		for (Entity entity = _entity; !entity.IsNull(); entity = GetParent(_scene, entity))
		{
			if (entity == _ancestor) return true;
		}
		return false;
	}

	String GetDisplayName(const Scene& _scene, Entity _entity)
	{
		const NameComponent* name = _scene.store.Find<NameComponent>(_entity);
		if (name != nullptr && !name->name.IsEmpty()) return name->name;

		return String("Entity ") + String(std::to_string(_entity.GetIndex()).c_str());
	}
}
