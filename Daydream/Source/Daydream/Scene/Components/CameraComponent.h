#pragma once

#include "PropertyType.h"

namespace Daydream
{
	// What a camera sees. It looks along the forward direction of the entity.
	// Nothing draws through it yet, the editor uses its own camera.
	struct CameraComponent
	{
		Float32 fieldOfView = 60.0f;   // vertical, in degrees
		Float32 nearPlane = 0.1f;
		Float32 farPlane = 1000.0f;
	};

	Array<Field> GetFields(CameraComponent& _camera);
}
