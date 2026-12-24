#pragma once

#include "PropertyType.h"

namespace Daydream
{
	struct Scene;

	// Position, rotation and scale relative to the parent.
	struct TransformComponent
	{
		Transform local;
	};

	Array<Field> GetFields(TransformComponent& _transform);

	// The place in the world, made by UpdateWorldTransforms. Do not change it, change TransformComponent.
	struct WorldTransformComponent
	{
		Matrix4x4 matrix;

		Vector3 GetPosition() const { return Vector3(matrix[3][0], matrix[3][1], matrix[3][2]); }
		Vector3 GetForward() const { return Vector3(matrix[2][0], matrix[2][1], matrix[2][2]).Normalized(); }
		Vector3 GetUp() const { return Vector3(matrix[1][0], matrix[1][1], matrix[1][2]).Normalized(); }
	};

	// Call it once a frame, after the scene has changed and before it is drawn.
	// An entity without a TransformComponent is where its parent is.
	void UpdateWorldTransforms(Scene& _scene);
}
