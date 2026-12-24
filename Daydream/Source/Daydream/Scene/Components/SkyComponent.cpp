#include "DaydreamPCH.h"
#include "SkyComponent.h"

#include "Daydream/Asset/AssetDefaults.h"

namespace Daydream
{
	SkyComponent CreateDefaultSky()
	{
		return { .panorama = AssetDefaults::SkyPanoramaHandle };
	}

	Array<Field> GetFields(SkyComponent& _sky)
	{
		return
		{
			{ "panorama", FieldType::Texture, &_sky.panorama },
			{ "intensity", FieldType::Float, &_sky.intensity, 0.0f },
		};
	}
}
