#pragma once

#include "PropertyType.h"

namespace Daydream
{
	// DirectionalLightComponent and SpotLightComponent shine along the forward direction of the entity.

	// The one with the lowest Entity::GetIndex() casts shadows.
	struct DirectionalLightComponent
	{
		Vector3 color = Vector3(1.0f, 1.0f, 1.0f);
		Float32 intensity = 100.0f;
	};

	struct PointLightComponent
	{
		Vector3 color = Vector3(1.0f, 1.0f, 1.0f);
		Float32 intensity = 100.0f;
		Float32 range = 10.0f;
	};

	struct SpotLightComponent
	{
		Vector3 color = Vector3(1.0f, 1.0f, 1.0f);
		Float32 intensity = 100.0f;
		Float32 range = 10.0f;
		Float32 innerAngle = 20.0f;   // Degrees from the center. Full brightness inside
		Float32 outerAngle = 30.0f;   // Degrees from the center. No light outside
	};

	Array<Field> GetFields(DirectionalLightComponent& _light);
	Array<Field> GetFields(PointLightComponent& _light);
	Array<Field> GetFields(SpotLightComponent& _light);
}
