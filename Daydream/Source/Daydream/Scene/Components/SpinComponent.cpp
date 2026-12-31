#include "DaydreamPCH.h"
#include "SpinComponent.h"

#include <cmath>

#include "TransformComponent.h"
#include "../UpdateList.h"

namespace Daydream
{
	Array<Field> GetFields(SpinComponent& _spin)
	{
		return { { "speed", FieldType::Vector3, &_spin.speed } };
	}

	void UpdateSpin(const UpdateContext& _context, const SpinComponent& _spin, TransformComponent& _transform)
	{
		// Kept below a full turn, or a big angle would lose its small steps
		Vector3& rotation = _transform.local.rotation;
		rotation.x = std::fmod(rotation.x + _spin.speed.x * _context.deltaTime, 360.0f);
		rotation.y = std::fmod(rotation.y + _spin.speed.y * _context.deltaTime, 360.0f);
		rotation.z = std::fmod(rotation.z + _spin.speed.z * _context.deltaTime, 360.0f);
	}
}
