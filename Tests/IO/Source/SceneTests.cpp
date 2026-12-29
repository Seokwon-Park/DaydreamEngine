#include "DaydreamPCH.h"

#include <cmath>

#include "Daydream/Scene/Scene.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "TestFramework.h"

using namespace Daydream;

TEST(EntityId, Text)
{
	EntityId id{ 0x5f0c1d9ab37e4821 };
	CHECK(id.ToString() == "5f0c1d9ab37e4821");
	CHECK(EntityId{ 1 }.ToString() == "0000000000000001");

	EntityId parsed;
	CHECK(EntityId::Parse("5f0c1d9ab37e4821", parsed));
	CHECK(parsed == id);
	CHECK(EntityId::Parse("ffffffffffffffff", parsed));
	CHECK(parsed.value == UINT64_MAX);

	for (const char* text : { "", "0000000000000000", "5f0c1d9ab37e482", "5f0c1d9ab37e48211", "5F0C1D9AB37E4821", "5f0c1d9ab37e482g", "-f0c1d9ab37e4821" })
	{
		CHECK(!EntityId::Parse(text, parsed));
	}
	CHECK(parsed.value == UINT64_MAX);   // 실패하면 바꾸지 않는다
}

TEST(EntityId, Generate)
{
	HashMap<EntityId, bool> ids;
	for (UInt32 i = 0; i < 10000; i++) ids[EntityId::Generate()] = true;
	CHECK(ids.Size() == 10000u);
	CHECK(!ids.Contains(EntityId{}));
}

TEST(Scene, FindById)
{
	Scene scene;
	const Entity a = CreateEntity(scene, "A"), b = CreateEntity(scene, "A");
	const EntityId idA = GetId(scene, a), idB = GetId(scene, b);
	CHECK(!idA.IsNull());
	CHECK(!(idA == idB));
	CHECK(FindEntity(scene, idA) == a);
	CHECK(FindEntity(scene, idB) == b);
	CHECK(FindEntity(scene, EntityId{}).IsNull());
	CHECK(GetId(scene, Entity{}).IsNull());

	DestroyEntity(scene, a);
	CHECK(FindEntity(scene, idA).IsNull());
	CHECK(GetId(scene, a).IsNull());
	DestroyEntity(scene, a);   // 이미 지웠다
	CHECK(FindEntity(scene, idB) == b);
	CHECK(scene.entitiesById.Size() == 1u);
}

TEST(Scene, DestroyForgetsChildren)
{
	Scene scene;
	const Entity root = CreateEntity(scene), child = CreateEntity(scene), grandchild = CreateEntity(scene), other = CreateEntity(scene);
	SetParent(scene, child, root);
	SetParent(scene, grandchild, child);
	const EntityId id = GetId(scene, grandchild);

	DestroyEntity(scene, root);
	CHECK(FindEntity(scene, id).IsNull());
	CHECK(scene.entitiesById.Size() == 1u);
	CHECK(scene.store.GetAliveCount() == 1u);
	REQUIRE(scene.rootEntities.Size() == 1u);
	CHECK(scene.rootEntities[0] == other);
}

TEST(Scene, SiblingIndex)
{
	Scene scene;
	const Entity a = CreateEntity(scene), b = CreateEntity(scene), c = CreateEntity(scene), d = CreateEntity(scene);
	const auto isOrder = [](const Array<Entity>& _entities, const Array<Entity>& _expected) { return _entities == _expected; };
	CHECK(GetSiblingIndex(scene, c) == 2u);
	CHECK(GetSiblingIndex(scene, Entity{}) == 0u);

	// 같은 부모 안에서 옮긴다. 위치는 자신을 뺀 목록에서 센다
	SetParent(scene, a, Entity{}, 2);
	CHECK(isOrder(scene.rootEntities, { b, c, a, d }));
	SetParent(scene, d, Entity{}, 0);
	CHECK(isOrder(scene.rootEntities, { d, b, c, a }));
	SetParent(scene, b, Entity{}, 100);
	CHECK(isOrder(scene.rootEntities, { d, c, a, b }));
	for (const Entity entity : { a, b, c, d })
	{
		SetParent(scene, entity, Entity{}, GetSiblingIndex(scene, entity));
		CHECK(isOrder(scene.rootEntities, { d, c, a, b }));
	}

	// 위치를 주지 않으면 부모가 같을 때 그대로 있고, 새 부모에서는 맨 뒤로 간다
	SetParent(scene, d, Entity{});
	CHECK(isOrder(scene.rootEntities, { d, c, a, b }));
	SetParent(scene, a, d);
	SetParent(scene, b, d);
	SetParent(scene, c, d, 1);
	CHECK(isOrder(scene.store.Find<HierarchyComponent>(d)->children, { a, c, b }));
	CHECK(isOrder(scene.rootEntities, { d }));
	CHECK(GetSiblingIndex(scene, c) == 1u);
	CHECK(GetParent(scene, c) == d);

	SetParent(scene, d, a, 0);   // 자신의 자식 안으로는 못 간다
	SetParent(scene, d, d, 0);
	CHECK(GetParent(scene, d).IsNull());
	CHECK(isOrder(scene.rootEntities, { d }));
}

// 실행 취소가 지운 엔티티를 되살릴 때와 파일에서 읽을 때 쓴다
TEST(Scene, CreateWithId)
{
	Scene scene;
	const Entity a = CreateEntity(scene, "A");
	const EntityId id = GetId(scene, a);
	CHECK(CreateEntity(scene, "B", id).IsNull());
	CHECK(scene.store.GetAliveCount() == 1u);
	CHECK(scene.rootEntities.Size() == 1u);

	DestroyEntity(scene, a);
	const Entity again = CreateEntity(scene, "A", id);
	CHECK(GetId(scene, again) == id);
	CHECK(FindEntity(scene, id) == again);
	CHECK(!(again == a));
}

// 플레이를 누르면 복사본에서 돌린다
TEST(Scene, Copy)
{
	Scene scene;
	const Entity a = CreateEntity(scene, "A"), b = CreateEntity(scene, "B");
	SetParent(scene, b, a);
	const EntityId id = GetId(scene, b);

	Scene copy = scene;
	CHECK(GetDisplayName(copy, FindEntity(copy, id)) == "B");
	CHECK(GetParent(copy, FindEntity(copy, id)) == FindEntity(copy, GetId(scene, a)));

	DestroyEntity(copy, FindEntity(copy, id));
	CHECK(FindEntity(copy, id).IsNull());
	CHECK(FindEntity(scene, id) == b);
	CHECK(scene.store.IsAlive(b));

	Scene moved = Move(scene);
	CHECK(FindEntity(moved, id) == b);
}

TEST(Scene, WorldTransforms)
{
	Scene scene;
	const Entity parent = CreateEntity(scene), child = CreateEntity(scene);
	SetParent(scene, child, parent);
	scene.store.Set(parent, TransformComponent{ Transform(Vector3(1.0f, 2.0f, 3.0f), Vector3(0.0f, 90.0f, 0.0f), Vector3(2.0f)) });
	scene.store.Set(child, TransformComponent{ Transform(Vector3(0.0f, 0.0f, 1.0f)) });

	UpdateWorldTransforms(scene);
	const Vector3 position = scene.store.Find<WorldTransformComponent>(child)->GetPosition();
	const Vector3 expected(3.0f, 2.0f, 3.0f);   // 앞쪽 1을 90도 돌리고 2배
	CHECK(std::abs(position.x - expected.x) < 0.0001f);
	CHECK(std::abs(position.y - expected.y) < 0.0001f);
	CHECK(std::abs(position.z - expected.z) < 0.0001f);
}
