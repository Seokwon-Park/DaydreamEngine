#pragma once

#include "PropertyType.h"

namespace Daydream
{
	struct TransformComponent;
	class UpdateContext;

	// Keeps turning the entity while the scene plays.
	struct SpinComponent
	{
		Vector3 speed = Vector3(0.0f, 45.0f, 0.0f);   // degrees per second around X, Y and Z
	};

	Array<Field> GetFields(SpinComponent& _spin);

	void UpdateSpin(const UpdateContext& _context, const SpinComponent& _spin, TransformComponent& _transform);
}
