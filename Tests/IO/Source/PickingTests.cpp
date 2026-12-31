#include "DaydreamPCH.h"

#include <cmath>
#include <limits>

#include "Picking.h"
#include "Daydream/Graphics/Resources/MeshShape.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	constexpr Float32 Far = 100.0f;

	// 앞면이 -Z를 보는 2x2 사각형. z = 0에 있다
	MeshShape MakeQuad()
	{
		return MeshShape({ Vector3(-1.0f, -1.0f, 0.0f), Vector3(-1.0f, 1.0f, 0.0f), Vector3(1.0f, 1.0f, 0.0f), Vector3(1.0f, -1.0f, 0.0f) }, { 0, 1, 2, 2, 3, 0 });
	}

	Matrix4x4 Place(const Vector3& _position, const Vector3& _rotation = Vector3(), const Vector3& _scale = Vector3(1.0f))
	{
		Scene scene;
		const Entity entity = CreateEntity(scene);
		scene.store.Set(entity, TransformComponent{ Transform(_position, _rotation, _scale) });
		UpdateWorldTransforms(scene);
		return scene.store.Find<WorldTransformComponent>(entity)->matrix;
	}

	bool IsNear(const Optional<Float32>& _value, Float32 _expected) { return _value && std::abs(*_value - _expected) < 0.001f; }
}

TEST(Picking, FindsNearestTriangle)
{
	const MeshShape quad = MakeQuad();
	const Ray ray{ Vector3(0.25f, 0.5f, -5.0f), Vector3(0.0f, 0.0f, 1.0f) };
	CHECK(IsNear(quad.FindHit(ray, Matrix4x4(), Far), 5.0f));
	CHECK(IsNear(quad.FindHit({ ray.origin, Vector3(0.0f, 0.0f, 2.0f) }, Matrix4x4(), Far), 2.5f));   // 거리는 direction의 길이로 잰다
	CHECK(IsNear(quad.FindHit({ Vector3(0.5f, 0.5f, -5.0f), ray.direction }, Matrix4x4(), Far), 5.0f));   // 두 삼각형이 만나는 선

	const MeshShape two({ Vector3(-1.0f, -1.0f, 3.0f), Vector3(-1.0f, 1.0f, 3.0f), Vector3(1.0f, 1.0f, 3.0f), Vector3(-1.0f, -1.0f, 1.0f), Vector3(-1.0f, 1.0f, 1.0f), Vector3(1.0f, 1.0f, 1.0f) }, { 0, 1, 2, 3, 4, 5 });
	CHECK(IsNear(two.FindHit(ray, Matrix4x4(), Far), 6.0f));
}

TEST(Picking, Misses)
{
	const MeshShape quad = MakeQuad();
	const Vector3 forward(0.0f, 0.0f, 1.0f);
	CHECK(!quad.FindHit({ Vector3(1.5f, 0.0f, -5.0f), forward }, Matrix4x4(), Far));
	CHECK(!quad.FindHit({ Vector3(0.0f, 0.0f, -5.0f), forward }, Matrix4x4(), 4.0f));    // 너무 멀다
	CHECK(!quad.FindHit({ Vector3(0.0f, 0.0f, 5.0f), forward }, Matrix4x4(), Far));      // 카메라 뒤에 있다
	CHECK(!quad.FindHit({ Vector3(0.0f, 0.0f, 5.0f), -forward }, Matrix4x4(), Far));     // 뒷면은 그려지지 않는다
	CHECK(!quad.FindHit({ Vector3(-5.0f, 0.0f, 0.0f), Vector3(1.0f, 0.0f, 0.0f) }, Matrix4x4(), Far));   // 옆에서 보면 두께가 없다
	CHECK(!MeshShape().FindHit({ Vector3(), forward }, Matrix4x4(), Far));

	// 상자 안을 지나지만 삼각형에는 닿지 않는다
	const MeshShape triangle({ Vector3(-1.0f, -1.0f, 0.0f), Vector3(-1.0f, 1.0f, 0.0f), Vector3(1.0f, 1.0f, 0.0f) }, { 0, 1, 2 });
	CHECK(!triangle.FindHit({ Vector3(0.5f, -0.5f, -5.0f), forward }, Matrix4x4(), Far));
}

TEST(Picking, UsesWorldMatrix)
{
	const MeshShape quad = MakeQuad();
	const Vector3 forward(0.0f, 0.0f, 1.0f);
	const Ray ray{ Vector3(10.0f, 0.0f, -5.0f), forward };
	CHECK(!quad.FindHit(ray, Matrix4x4(), Far));
	CHECK(IsNear(quad.FindHit(ray, Place(Vector3(10.0f, 0.0f, 2.0f)), Far), 7.0f));
	CHECK(IsNear(quad.FindHit(ray, Place(Vector3(), Vector3(), Vector3(20.0f)), Far), 5.0f));
	CHECK(IsNear(quad.FindHit(ray, Place(Vector3(10.0f, 0.0f, 0.0f), Vector3(), Vector3(1.0f, 1.0f, 0.0f)), Far), 5.0f));   // 납작해도 보인다
	CHECK(!quad.FindHit(ray, Place(Vector3(10.0f, 0.0f, 0.0f), Vector3(), Vector3(0.0f)), Far));
	CHECK(!quad.FindHit(ray, Place(Vector3(10.0f, 0.0f, 0.0f), Vector3(0.0f, 180.0f, 0.0f)), Far));   // 돌아서서 뒷면이 보인다

	// 뒤집으면 앞면이 반대쪽이 된다
	const Matrix4x4 mirrored = Place(Vector3(10.0f, 0.0f, 0.0f), Vector3(), Vector3(-1.0f, 1.0f, 1.0f));
	CHECK(!quad.FindHit(ray, mirrored, Far));
	CHECK(IsNear(quad.FindHit({ Vector3(10.0f, 0.0f, 5.0f), -forward }, mirrored, Far), 5.0f));

	Matrix4x4 broken;
	broken[3][0] = std::numeric_limits<Float32>::quiet_NaN();
	CHECK(!quad.FindHit(ray, broken, Far));
}

TEST(Picking, FindsNearestEntity)
{
	const MeshShape quad = MakeQuad();
	const AssetHandle mesh = AssetHandle::Generate();
	Scene scene;
	const auto add = [&](Float32 _depth, AssetHandle _mesh)
		{
			const Entity entity = CreateEntity(scene, "Quad");
			scene.store.Set(entity, TransformComponent{ Transform(Vector3(0.0f, 0.0f, _depth)) });
			scene.store.Set(entity, MeshRendererComponent{ _mesh, {} });
			return entity;
		};
	const Entity back = add(9.0f, mesh);
	const Entity front = add(4.0f, mesh);
	const Entity child = add(-1.0f, mesh);
	SetParent(scene, child, front);   // 3에 있다
	add(1.0f, {});                                  // 그리지 않는다
	UpdateWorldTransforms(scene);

	const auto find = [&](const Vector3& _origin, Float32 _maxDistance)
		{
			return FindEntityOnRay(scene, { _origin, Vector3(0.0f, 0.0f, 1.0f) }, _maxDistance, [&](const MeshRendererComponent& _renderer) { return _renderer.mesh == mesh ? &quad : nullptr; });
		};
	CHECK(find(Vector3(), Far) == GetId(scene, child));
	CHECK(find(Vector3(0.0f, 0.0f, 3.5f), Far) == GetId(scene, front));
	CHECK(find(Vector3(0.0f, 0.0f, 5.0f), Far) == GetId(scene, back));
	CHECK(find(Vector3(0.0f, 0.0f, 5.0f), 3.0f).IsNull());
	CHECK(find(Vector3(5.0f, 0.0f, 0.0f), Far).IsNull());
}
