#include "DaydreamPCH.h"

#include <cmath>

#include "Commands.h"
#include "Workspace.h"
#include "Daydream/Scene/UpdateList.h"
#include "Daydream/Scene/Components/SpinComponent.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct CountComponent
	{
		Int32 value = 0;
	};

	struct StepComponent
	{
		Int32 value = 1;
	};

	Int32 callCount = 0;   // 함수만 넣을 수 있어서 전역으로 센다

	void AddStep(const UpdateContext&, const StepComponent& _step, CountComponent& _count) { _count.value += _step.value; }
	void Double(const UpdateContext&, CountComponent& _count) { _count.value *= 2; }
	void CountCalls(const UpdateContext&) { callCount++; }
	void DestroyBig(const UpdateContext& _context, Entity _entity, CountComponent& _count)
	{
		if (_count.value >= 10) _context.Destroy(_entity);
	}
	void Spawn(const UpdateContext& _context, const StepComponent&)
	{
		_context.Defer([](Scene& _scene) { _scene.store.Set(CreateEntity(_scene, "New"), CountComponent{ 3 }); });
	}

	Entity CreateCount(Scene& _scene, Int32 _value)
	{
		const Entity entity = CreateEntity(_scene);
		_scene.store.Set(entity, CountComponent{ _value });
		return entity;
	}

	UInt32 CountEntities(const Scene& _scene) { return _scene.entitiesById.Size(); }
	bool IsNear(Float32 _a, Float32 _b) { return std::abs(_a - _b) < 0.001f; }
}

// 적은 컴포넌트를 모두 가진 엔티티마다 부르고, 컴포넌트를 적지 않은 함수는 한 번만 부른다
TEST(Updates, WhoIsCalled)
{
	Scene scene;
	const Entity both = CreateCount(scene, 5);
	scene.store.Set(both, StepComponent{ 2 });
	const Entity one = CreateCount(scene, 5);

	UpdateList updates;
	updates.Add(AddStep);
	updates.Add(CountCalls);
	callCount = 0;
	updates.Run(scene, 0.1f);
	CHECK(scene.store.Find<CountComponent>(both)->value == 7);
	CHECK(scene.store.Find<CountComponent>(one)->value == 5);
	CHECK(callCount == 1);

	Scene empty;
	updates.Run(empty, 0.1f);
	CHECK(callCount == 2);
}

TEST(Updates, OrderIsAddOrder)
{
	Scene scene;
	const Entity entity = CreateCount(scene, 5);
	scene.store.Set(entity, StepComponent{ 1 });

	UpdateList addFirst;
	addFirst.Add(AddStep);
	addFirst.Add(Double);
	addFirst.Run(scene, 0.1f);
	CHECK(scene.store.Find<CountComponent>(entity)->value == 12);

	UpdateList doubleFirst;
	doubleFirst.Add(Double);
	doubleFirst.Add(AddStep);
	doubleFirst.Run(scene, 0.1f);
	CHECK(scene.store.Find<CountComponent>(entity)->value == 25);
}

// 미룬 일은 그 함수를 모든 엔티티에 부른 뒤, 다음 함수보다 먼저 한다
TEST(Updates, DeferredChanges)
{
	Scene scene;
	Array<Entity> big;
	for (Int32 i = 0; i < 20; i++) big.Add(CreateCount(scene, 10 + i));
	const Entity child = CreateEntity(scene, "Child");
	SetParent(scene, child, big[0]);
	const Entity small = CreateCount(scene, 1);
	scene.store.Set(small, StepComponent{ 0 });

	UpdateList updates;
	updates.Add(DestroyBig);
	updates.Add(Spawn);
	updates.Add(Double);
	updates.Run(scene, 0.1f);

	for (Entity entity : big) CHECK(!scene.store.IsAlive(entity));
	CHECK(!scene.store.IsAlive(child));
	CHECK(CountEntities(scene) == 2);   // 남은 것 하나와 새로 만든 것 하나
	CHECK(scene.store.Find<CountComponent>(small)->value == 2);

	Int32 sum = 0;
	scene.store.ForEach<CountComponent>([&](Entity, const CountComponent& _count) { sum += _count.value; });
	CHECK(sum == 2 + 6);   // 새로 만든 것도 두 배가 됐다
}

// 플레이하면 복사본만 돈다. 부모를 돌리면 자식의 월드 위치도 같은 프레임에 바뀐다
TEST(Updates, SpinWhilePlaying)
{
	ComponentList components;
	AddEngineComponents(components);
	UpdateList updates;
	AddEngineUpdates(updates);
	Workspace workspace(components, updates);
	String error;

	const EntityId parent = CreateEntity(workspace, "Parent", {}, error);
	const EntityId child = CreateEntity(workspace, "Child", parent, error);
	DataValue transform;
	transform.Set("position", DataValue::MakeList({ 1.0f, 0.0f, 0.0f }));
	REQUIRE(SetField(workspace, child, "Transform", "local", transform, error));
	REQUIRE(AddComponent(workspace, parent, "Spin", error));
	REQUIRE(SetField(workspace, parent, "Spin", "speed", DataValue::MakeList({ 0.0f, 900.0f, 0.0f }), error));
	const DataValue before = WriteScene(workspace.GetScene(), components);

	workspace.Play();
	const Scene& played = workspace.GetShownScene();
	const auto getAngle = [&] { return played.store.Find<TransformComponent>(FindEntity(played, parent))->local.rotation.y; };
	const auto getChildPosition = [&] { return played.store.Find<WorldTransformComponent>(FindEntity(played, child))->GetPosition(); };
	CHECK(IsNear(getChildPosition().x, 1.0f));   // 첫 업데이트 전에도 월드 위치가 있다

	workspace.GetPlay()->Update(0.05f);
	CHECK(IsNear(getAngle(), 45.0f));
	workspace.GetPlay()->Update(0.05f);
	CHECK(IsNear(getAngle(), 90.0f));
	CHECK(IsNear(getChildPosition().x, 0.0f));
	CHECK(IsNear(std::abs(getChildPosition().z), 1.0f));

	workspace.GetPlay()->Update(10.0f);   // 오래 멈췄다가 와도 0.1초만 간다
	CHECK(IsNear(getAngle(), 180.0f));
	CHECK(WriteScene(workspace.GetScene(), components) == before);

	workspace.Stop();
	workspace.UpdateWorldTransforms();
	CHECK(WriteScene(workspace.GetScene(), components) == before);
}
