#include "DaydreamPCH.h"
#include "Scene.h"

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
	}

	Entity CreateEntity(Scene& _scene, const String& _name, EntityId _id)
	{
		if (_id.IsNull())
		{
			do { _id = EntityId::Generate(); } while (_scene.entitiesById.Contains(_id));
		}
		else if (_scene.entitiesById.Contains(_id))
		{
			DAYDREAM_CORE_ERROR("[Scene] There is already an entity with the ID {}!", _id.ToString());
			return Entity{};
		}

		const Entity entity = _scene.store.Create();
		DAYDREAM_CORE_ASSERT(!entity.IsNull(), "Too many entities");

		_scene.store.Set(entity, IdComponent{ _id });
		_scene.entitiesById[_id] = entity;
		if (!_name.IsEmpty()) _scene.store.Set(entity, NameComponent{ _name });
		_scene.store.Set(entity, HierarchyComponent{});
		_scene.store.Set(entity, TransformComponent{});
		_scene.rootEntities.Add(entity);
		return entity;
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
		_scene.entitiesById.Remove(GetId(_scene, _entity));
		_scene.store.Destroy(_entity);
	}

	EntityId GetId(const Scene& _scene, Entity _entity)
	{
		const IdComponent* id = _scene.store.Find<IdComponent>(_entity);
		return id != nullptr ? id->id : EntityId{};
	}

	Entity FindEntity(const Scene& _scene, EntityId _id)
	{
		const auto found = _scene.entitiesById.Find(_id);
		return found != _scene.entitiesById.end() ? found->GetValue() : Entity{};
	}

	void SetParent(Scene& _scene, Entity _entity, Entity _parent)
	{
		const HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity);
		if (hierarchy != nullptr && hierarchy->parent == _parent) return;

		SetParent(_scene, _entity, _parent, UINT32_MAX);
	}

	void SetParent(Scene& _scene, Entity _entity, Entity _parent, UInt32 _index)
	{
		HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity);
		HierarchyComponent* newParent = _scene.store.Find<HierarchyComponent>(_parent);
		if (hierarchy == nullptr || (newParent == nullptr && !_parent.IsNull()))
		{
			DAYDREAM_CORE_ERROR("[Scene] Cannot set the parent - entity not found!");
			return;
		}

		if (IsInside(_scene, _parent, _entity))
		{
			DAYDREAM_CORE_ERROR("[Scene] Cannot move an entity into itself!");
			return;
		}

		HierarchyComponent* oldParent = _scene.store.Find<HierarchyComponent>(hierarchy->parent);
		RemoveFrom(oldParent != nullptr ? oldParent->children : _scene.rootEntities, _entity);
		Array<Entity>& siblings = newParent != nullptr ? newParent->children : _scene.rootEntities;
		if (_index < siblings.Size()) siblings.Insert(_index, _entity);
		else siblings.Add(_entity);
		hierarchy->parent = _parent;
	}

	UInt32 GetSiblingIndex(const Scene& _scene, Entity _entity)
	{
		const HierarchyComponent* hierarchy = _scene.store.Find<HierarchyComponent>(_entity);
		if (hierarchy == nullptr) return 0;

		const HierarchyComponent* parent = _scene.store.Find<HierarchyComponent>(hierarchy->parent);
		return static_cast<UInt32>((parent != nullptr ? parent->children : _scene.rootEntities).Find(_entity));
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
