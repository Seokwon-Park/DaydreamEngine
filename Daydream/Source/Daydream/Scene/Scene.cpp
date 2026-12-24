
#include "DaydreamPCH.h"
#include "Scene.h"

#include "Daydream/Asset/AssetManager.h"
#include "Components/LightComponent.h"
#include "Components/MeshRendererComponent.h"
#include "Components/TransformComponent.h"

namespace Daydream
{
	Scene::Scene(const String& _name)
	{
		name = _name;
	}

	Scene::~Scene()
	{
		
	}

	Entity Scene::CreateGameEntity(const String& _name)
	{
		const Entity entity = store.Create();
		DAYDREAM_CORE_ASSERT(!entity.IsNull(), "Too many entities");

		const UInt32 index = entity.GetIndex();
		if (index >= gameEntities.Size()) gameEntities.Resize(index + 1);
		gameEntities[index] = MakeUnique<GameEntity>();

		GameEntity* gameEntity = gameEntities[index].Get();
		gameEntity->SetHandle(entity);
		gameEntity->SetScene(this);
		gameEntity->SetName(_name);
		gameEntity->Init();

		gameEntity->AddComponent<TransformComponent>();

		activeEntities.Add(entity);
		rootEntities.Add(entity);

		return entity;
	}

	Entity Scene::CreateGameEntityFromModel(AssetHandle _modelHandle)
	{
		Model* model = AssetManager::GetAsset<Model>(_modelHandle);
		if (model == nullptr)
		{
			return Entity{};
		}
		const NodeData& rootNode = model->GetRootNode();
		Entity modelRootEntity = ProcessModelNode(rootNode, model->GetMeshes(), model->GetMaterials());


		return modelRootEntity;
	}

	void Scene::DestroyEntity(Entity _entity)
	{
		GameEntity* gameEntity = GetEntity(_entity);
		if (gameEntity == nullptr) return;

		// 자식들을 먼저 파괴. 파괴되면서 목록에서 빠지므로 복사해서 돈다
		const Array<Entity> children = gameEntity->GetChildrenHandles();
		for (Entity child : children)
		{
			DestroyEntity(child);
		}

		// 부모의 자식 목록과 트랜스폼에 지워진 엔티티가 남지 않게 부모에서 떼어 루트로 옮긴 뒤 루트 목록에서 제거
		gameEntity->RemoveParent();
		RemoveFromRootEntity(_entity);

		const UInt32 activeIndex = activeEntities.Find(_entity);
		if (activeIndex != Array<Entity>::InvalidIndex) activeEntities.RemoveAt(activeIndex);

		gameEntity->ResetSelf();
		gameEntities[_entity.GetIndex()] = nullptr;
		store.Destroy(_entity);
	}

	GameEntity* Scene::GetEntity(Entity _entity)
	{
		return store.IsAlive(_entity) ? gameEntities[_entity.GetIndex()].Get() : nullptr;
	}

	const GameEntity* Scene::GetEntity(Entity _entity) const
	{
		return store.IsAlive(_entity) ? gameEntities[_entity.GetIndex()].Get() : nullptr;
	}

	void Scene::Update(Float32 _deltaTime)
	{
		for (Entity handle : activeEntities)
		{
			GameEntity* entity = GetEntity(handle);
			if (entity)
			{
				entity->Update(_deltaTime);
			}
		}
	}

	void Scene::AddRootEntity(Entity _rootEntity)
	{
		rootEntities.Add(_rootEntity);
	}

	void Scene::RemoveFromRootEntity(Entity _rootEntity)
	{
		const UInt32 index = rootEntities.Find(_rootEntity);
		if (index != Array<Entity>::InvalidIndex) rootEntities.RemoveAt(index);
	}

	Entity Scene::ProcessModelNode(const NodeData& _curNode, const Array<AssetHandle>& _meshHandles, const Array<AssetHandle>& _matHandles)
	{
		String entityName = _curNode.name;
		if (entityName.IsEmpty()) entityName = "Node";

		Entity entityHandle = CreateGameEntity(entityName);
		GameEntity* nodeEntity = GetEntity(entityHandle);
		//nodeEntity->GetComponent<TransformComponent>()->SetTransform(_curNode.transform);

		// 트랜스폼 컴포넌트 가져와서 설정 (Matrix Decompose 등)
		TransformComponent* transform = nodeEntity->GetComponent<TransformComponent>();
		transform->SetTransform(_curNode.transform);

		// 3. 메쉬 처리 로직 (1개 vs N개)
		if (_curNode.meshIndex != -1)
		{
			UInt32 index = _curNode.meshIndex;
			AssetHandle meshHandle = _meshHandles[_curNode.meshIndex];
			AssetHandle materialHandle = _matHandles[_curNode.materialIndex];

			MeshRendererComponent* meshRenderer = nodeEntity->AddComponent<MeshRendererComponent>();
			meshRenderer->SetMesh(meshHandle);
			meshRenderer->SetMaterial(materialHandle);
		}
		//else if (_curNode.meshIndices.size() > 1)
		//{
		//	// [Case B] 메쉬가 여러 개 -> 자식 엔티티(Sub-mesh)로 분리
		//	for (auto meshIndex : _curNode.meshIndices)
		//	{
		//		AssetHandle meshHandle = _model->GetMeshes()[meshIndex];
		//		AssetHandle materialHandle = _model->GetMaterials()[modelData->meshes[meshIndex].materialIndex];

		//		SharedPtr<Mesh> meshAsset = AssetManager::GetAsset<Mesh>(meshHandle);

		//		// 이름 결정: "노드이름_메쉬이름" 혹은 그냥 "메쉬이름"
		//		String subName = meshAsset ? meshAsset->GetAssetName() : "SubMesh";

		//		// 주인(nodeEntity)의 자식으로 생성
		//		GameEntity* subEntity = CreateGameEntity(entityName + "_" + subName);
		//		subEntity->SetParent(nodeEntity->GetHandle());

		//		// 서브 엔티티의 트랜스폼은 Identity (부모인 nodeEntity가 위치를 잡고 있으므로)
		//		nodeEntity->GetComponent<TransformComponent>()->SetTransform(Transform());
		//		auto meshRenderer = subEntity->AddComponent<MeshRendererComponent>();
		//		meshRenderer->SetMesh(meshHandle);
		//		meshRenderer->SetMaterial(materialHandle);
		//		// materialHandle 설정...
		//	}
		//}

		// 재귀 자식 노드 순회 
		// 여기서 넘겨주는 부모는 방금 만든 nodeEntity
		for (const auto& childNode : _curNode.children)
		{
			Entity childHandle = ProcessModelNode(childNode, _meshHandles, _matHandles);
			GameEntity* childEntity = GetEntity(childHandle);
			childEntity->SetParent(entityHandle);
		}

		return entityHandle;
	}
}