#pragma once

#include "DreamECS/EntityStore.h"

#include "GameEntity/GameEntity.h"

#include "Daydream/Graphics/Resources/Light.h"
#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	class Scene
	{
	public:
		Scene(const String& _name);
		~Scene();

		Entity CreateGameEntity(const String& _name = "Entity");
		Entity CreateGameEntityFromModel(AssetHandle _modelHandle);
		void DestroyEntity(Entity _entity);

		// nullptr if the entity is destroyed or null.
		GameEntity* GetEntity(Entity _entity);
		const GameEntity* GetEntity(Entity _entity) const;

		void Update(Float32 _deltaTime);
		//void RenderDepth();

		const Array<Entity>& GetAllEntities() const { return activeEntities; }
		const Array<Entity>& GetRootEntities() const { return rootEntities; }

		void AddRootEntity(Entity _rootEntity);
		void RemoveFromRootEntity(Entity _rootEntity);

		// Gives out the entities. Components will move here from GameEntity.
		// Until then, create and destroy entities with the functions above.
		DreamECS::EntityStore store;

	private:
		Entity ProcessModelNode(const NodeData& _curNode, const Array<AssetHandle>& _meshHandles, const Array<AssetHandle>& _matHandles);
		String name;

		Array<UniquePtr<GameEntity>> gameEntities;   // by Entity::GetIndex()

		Array<Entity> activeEntities;
		Array<Entity> rootEntities;
	};
}
