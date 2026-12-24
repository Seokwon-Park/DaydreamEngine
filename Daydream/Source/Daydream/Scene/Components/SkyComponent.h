#pragma once

#include "PropertyType.h"
#include "Daydream/Core/UUID.h"

namespace Daydream
{
	// The sky of a scene: the background and the light that comes from it.
	// A scene without one has neither. If there are several, the one with the lowest Entity::GetIndex() is used.
	struct SkyComponent
	{
		AssetHandle panorama;        // 2:1 texture
		Float32 intensity = 1.0f;
	};

	SkyComponent CreateDefaultSky();          // Needs AssetManager

	Array<Field> GetFields(SkyComponent& _sky);
}
