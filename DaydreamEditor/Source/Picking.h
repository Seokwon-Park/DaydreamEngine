#pragma once

#include "Base/Math/Ray.h"
#include "Daydream/Scene/EntityId.h"
#include "Daydream/Scene/Scene.h"

namespace Daydream
{
	class MeshShape;
	struct MeshRendererComponent;

	// 광선이 가장 먼저 닿는 엔티티. _maxDistance 안에 없으면 null이다. 지난번 UpdateWorldTransforms의 위치로 찾는다
	// _getShape는 엔티티가 그리는 모양을 돌려준다. 아무것도 그리지 않는 엔티티면 null을 돌려준다
	EntityId FindEntityOnRay(const Scene& _scene, const Ray& _ray, Float32 _maxDistance, const Function<const MeshShape*(const MeshRendererComponent&)>& _getShape);
}
