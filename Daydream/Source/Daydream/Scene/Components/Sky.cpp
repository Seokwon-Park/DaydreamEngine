#include "DaydreamPCH.h"
#include "Sky.h"

#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	Sky CreateDefaultSky()
	{
		return { .panorama = AssetManager::GetAssetHandleByPath("Resource/skybox.hdr") };
	}

	Array<Field> GetFields(Sky& _sky)
	{
		return
		{
			{ "panorama", FieldType::Texture, &_sky.panorama },
			{ "intensity", FieldType::Float, &_sky.intensity, 0.0f },
		};
	}
}
