#pragma once

#include "DreamECS/EntityStore.h"

#include "Components/PropertyType.h"

namespace Daydream
{
	// What an editor can do with a component without knowing its C++ type.
	struct ComponentType
	{
		String name;
		bool (*has)(const DreamECS::EntityStore&, DreamECS::Entity);
		Function<void(DreamECS::EntityStore&, DreamECS::Entity)> add;               // with its default values
		Array<Field> (*getFields)(DreamECS::EntityStore&, DreamECS::Entity);        // The entity must have it. Do not keep the addresses
	};

	// The components that can be added and edited in an editor, in the order they are shown.
	// The program creates one, adds its own components and passes it to whoever needs it:
	//
	//   struct Follower { Entity target; Float32 speed = 3.0f; };
	//   Array<Field> GetFields(Follower& _follower) { return { { "speed", FieldType::Float, &_follower.speed } }; }
	//
	//   components.Add<Follower>("Follower");
	//
	// GetFields has to be in the same namespace as the component. Without it the component has no fields to edit.
	class ComponentList
	{
	public:
		template<typename T>
		void Add(const String& _name, T _default = {})
		{
			ComponentType type;
			type.name = _name;
			type.has = [](const DreamECS::EntityStore& _store, DreamECS::Entity _entity) { return _store.Find<T>(_entity) != nullptr; };
			type.add = [_default](DreamECS::EntityStore& _store, DreamECS::Entity _entity) { _store.Set<T>(_entity, _default); };
			type.getFields = [](DreamECS::EntityStore& _store, DreamECS::Entity _entity) -> Array<Field>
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
			types.Add(Move(type));
		}

		const Array<ComponentType>& GetTypes() const { return types; }

	private:
		Array<ComponentType> types;
	};

	// Call it after Engine::Start. The default values use assets.
	void AddEngineComponents(ComponentList& _components);
}
