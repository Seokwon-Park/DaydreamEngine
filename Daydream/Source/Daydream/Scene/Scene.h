#pragma once

#include "DreamECS/EntityStore.h"

#include "Components/HierarchyComponent.h"
#include "Components/IdComponent.h"
#include "Components/NameComponent.h"

namespace Daydream
{
	struct Scene
	{
		String name;
		DreamECS::EntityStore store;    // the entities and their components
		// The functions below keep these two
		Array<Entity> rootEntities;     // in the order they are shown
		HashMap<EntityId, Entity> entitiesById;
	};

	// It gets an IdComponent, a TransformComponent, a HierarchyComponent and a NameComponent. Without a name there is no NameComponent.
	// Give it an _id only to bring back an entity from a file or from undo. Null if the scene has an entity with this ID already.
	Entity CreateEntity(Scene& _scene, const String& _name = "", EntityId _id = {});
	// Its children too.
	void DestroyEntity(Scene& _scene, Entity _entity);

	EntityId GetId(const Scene& _scene, Entity _entity);     // null if it is dead
	Entity FindEntity(const Scene& _scene, EntityId _id);    // null if there is none

	// A null parent moves it to the top. Nothing changes if the parent is dead or inside the entity.
	void SetParent(Scene& _scene, Entity _entity, Entity _parent);
	// It becomes the child number _index, counted without the entity itself. The last one if there are not that many.
	// Without an _index it becomes the last one of a new parent and keeps its place if the parent stays the same.
	void SetParent(Scene& _scene, Entity _entity, Entity _parent, UInt32 _index);
	UInt32 GetSiblingIndex(const Scene& _scene, Entity _entity);       // the _index that keeps it where it is. 0 if it is dead
	Entity GetParent(const Scene& _scene, Entity _entity);             // null at the top
	bool IsInside(const Scene& _scene, Entity _entity, Entity _ancestor);   // true for the entity itself

	// "Entity 12" if it has no name.
	String GetDisplayName(const Scene& _scene, Entity _entity);
}
