#pragma once

#include "DreamECS/EntityStore.h"

#include "Components/PropertyType.h"

namespace Daydream
{
	// What an editor can do with a component without knowing its C++ type.
	struct ComponentType
	{
		String name;
		String group;   // An entity gets only one component of a group in an editor, which offers to switch to the others. Empty: no group
		bool isRequired = false;   // Every entity has it. An editor doesn't remove it
		bool (*has)(const DreamECS::EntityStore&, DreamECS::Entity);
		Function<void(DreamECS::EntityStore&, DreamECS::Entity)> add;               // with its default values
		void (*remove)(DreamECS::EntityStore&, DreamECS::Entity);
		Array<Field> (*getFields)(DreamECS::EntityStore&, DreamECS::Entity);        // The entity must have it. Do not keep the addresses
	};

	// The components that can be added and edited in an editor, in the order they are shown.
	// The program creates one, adds its own components and passes it to whoever needs it:
	//
	//   struct FollowerComponent { Entity target; Float32 speed = 3.0f; };
	//   Array<Field> GetFields(FollowerComponent& _follower) { return { { "speed", FieldType::Float, &_follower.speed } }; }
	//
	//   components.Add<FollowerComponent>("Follower");
	//
	// GetFields has to be in the same namespace as the component. Without it the component has no fields to edit.
	// Add returns the new type to change the rest of it. The reference is good until the next Add.
	class ComponentList
	{
	public:
		template<typename T>
		ComponentType& Add(const String& _name, T _default = {}, const String& _group = "")
		{
			ComponentType type;
			type.name = _name;
			type.group = _group;
			type.has = [](const DreamECS::EntityStore& _store, DreamECS::Entity _entity) { return _store.Find<T>(_entity) != nullptr; };
			type.add = [_default](DreamECS::EntityStore& _store, DreamECS::Entity _entity) { _store.Set<T>(_entity, _default); };
			type.remove = [](DreamECS::EntityStore& _store, DreamECS::Entity _entity) { _store.Remove<T>(_entity); };
			type.getFields = []([[maybe_unused]] DreamECS::EntityStore& _store, [[maybe_unused]] DreamECS::Entity _entity) -> Array<Field>
				{
					if constexpr (requires(T& _component) { GetFields(_component); })
					{
						return GetFields(*_store.Find<T>(_entity));
					}
					else
					{
						return {};
					}
				};
			return types.Add(Move(type));
		}

		const Array<ComponentType>& GetTypes() const { return types; }
		const ComponentType* Find(StringView _name) const;   // nullptr if there is none

	private:
		Array<ComponentType> types;
	};

	// Removes _from and adds _to. Fields with the same name and type keep their values, the others get the default ones.
	void ReplaceComponent(DreamECS::EntityStore& _store, DreamECS::Entity _entity, const ComponentType& _from, const ComponentType& _to);

	// Call it after Engine::Start. The default values use assets.
	void AddEngineComponents(ComponentList& _components);
}
