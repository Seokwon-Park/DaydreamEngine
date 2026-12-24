#include "DaydreamPCH.h"
#include "TransformComponent.h"

#include "Daydream/Scene/Scene.h"

namespace Daydream
{
	namespace
	{
		void UpdateWorldTransform(Scene& _scene, Entity _entity, const Matrix4x4& _parentWorld)
		{
			const TransformComponent* transform = _scene.store.Find<TransformComponent>(_entity);
			const Matrix4x4 world = transform != nullptr ? transform->local.GetLocalMatrix() * _parentWorld : _parentWorld;
			_scene.store.Set(_entity, WorldTransformComponent{ world });

			for (Entity child : _scene.store.Find<HierarchyComponent>(_entity)->children)
			{
				UpdateWorldTransform(_scene, child, world);
			}
		}
	}

	Array<Field> GetFields(TransformComponent& _transform)
	{
		return { { "local", FieldType::Transform, &_transform.local } };
	}

	void UpdateWorldTransforms(Scene& _scene)
	{
		for (Entity root : _scene.rootEntities)
		{
			UpdateWorldTransform(_scene, root, Matrix4x4());
		}
	}
}
