#include "DaydreamPCH.h"
#include "Picking.h"

#include "Daydream/Graphics/Resources/MeshShape.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/TransformComponent.h"

namespace Daydream
{
	EntityId FindEntityOnRay(const Scene& _scene, const Ray& _ray, Float32 _maxDistance, const Function<const MeshShape*(const MeshRendererComponent&)>& _getShape)
	{
		Entity nearest;
		Float32 distance = _maxDistance;
		_scene.store.ForEach<MeshRendererComponent, WorldTransformComponent>([&](Entity _entity, const MeshRendererComponent& _renderer, const WorldTransformComponent& _world)
			{
				const MeshShape* shape = _getShape(_renderer);
				const Optional<Float32> hit = shape != nullptr ? shape->FindHit(_ray, _world.matrix, distance) : Optional<Float32>();
				if (!hit) return;

				nearest = _entity;
				distance = *hit;
			});
		return nearest.IsNull() ? EntityId() : GetId(_scene, nearest);
	}
}
