#include "DaydreamPCH.h"
#include "SkyComponent.h"

#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	SkyComponent CreateDefaultSky()
	{
		return { .panorama = AssetManager::GetAssetHandleByPath("Resource/skybox.hdr") };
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
