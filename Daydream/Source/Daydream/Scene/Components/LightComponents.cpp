#include "DaydreamPCH.h"
#include "LightComponents.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 MaxIntensity = 10000.0f;
	}

	Array<Field> GetFields(DirectionalLightComponent& _light)
	{
		return
		{
			{ "intensity", FieldType::Float, &_light.intensity, 0.0f, MaxIntensity },
			{ "color", FieldType::Color, &_light.color },
		};
	}

	Array<Field> GetFields(PointLightComponent& _light)
	{
		return
		{
			{ "intensity", FieldType::Float, &_light.intensity, 0.0f, MaxIntensity },
			{ "range", FieldType::Float, &_light.range, 0.0f },
			{ "color", FieldType::Color, &_light.color },
		};
	}

	Array<Field> GetFields(SpotLightComponent& _light)
	{
		return
		{
			{ "intensity", FieldType::Float, &_light.intensity, 0.0f, MaxIntensity },
			{ "range", FieldType::Float, &_light.range, 0.0f },
			{ "innerAngle", FieldType::Float, &_light.innerAngle, 0.0f, Math::Max(0.0f, _light.outerAngle) },
			{ "outerAngle", FieldType::Float, &_light.outerAngle, 0.0f, 360.0f },
			{ "color", FieldType::Color, &_light.color },
		};
	}
}
