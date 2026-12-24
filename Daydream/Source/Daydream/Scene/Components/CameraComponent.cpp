#include "DaydreamPCH.h"
#include "CameraComponent.h"

namespace Daydream
{
	Array<Field> GetFields(CameraComponent& _camera)
	{
		constexpr Float32 MinDistance = 0.001f;   // The projection needs 0 < nearPlane < farPlane
		return
		{
			{ "fieldOfView", FieldType::Float, &_camera.fieldOfView, 1.0f, 179.0f },
			{ "nearPlane", FieldType::Float, &_camera.nearPlane, MinDistance, _camera.farPlane - MinDistance },
			{ "farPlane", FieldType::Float, &_camera.farPlane, _camera.nearPlane + MinDistance },
		};
	}
}
