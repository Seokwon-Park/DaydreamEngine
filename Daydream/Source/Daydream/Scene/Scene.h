#pragma once

#include "DreamECS/EntityStore.h"

#include "Components/HierarchyComponent.h"
#include "Components/NameComponent.h"
#include "Daydream/Core/UUID.h"

namespace Daydream
{
	class AssetManager;

	struct Scene
	{
		String name;
		DreamECS::EntityStore store;    // the entities and their components
		Array<Entity> rootEntities;     // in the order they are shown. The functions below keep it
	};

	// It gets a TransformComponent, a HierarchyComponent and a NameComponent. Without a name there is no NameComponent.
	Entity CreateEntity(Scene& _scene, const String& _name = "");
	// An entity for every node of the model, under the one that is returned. Null if there is no such model.
	Entity CreateEntityFromModel(Scene& _scene, AssetManager& _assetManager, AssetHandle _model);
	// Its children too.
	void DestroyEntity(Scene& _scene, Entity _entity);

	// A null parent moves it to the top. Nothing changes if the parent is dead or inside the entity.
	void SetParent(Scene& _scene, Entity _entity, Entity _parent);
	Entity GetParent(const Scene& _scene, Entity _entity);             // null at the top
	bool IsInside(const Scene& _scene, Entity _entity, Entity _ancestor);   // true for the entity itself

	// "Entity 12" if it has no name.
	String GetDisplayName(const Scene& _scene, Entity _entity);
}
