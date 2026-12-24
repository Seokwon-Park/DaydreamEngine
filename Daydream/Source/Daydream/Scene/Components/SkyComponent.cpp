#include "DaydreamPCH.h"
#include "SkyComponent.h"

#include "Daydream/Asset/AssetManager.h"

namespace Daydream
{
	void SkyComponent::Init()
	{
		panorama = AssetManager::GetAssetHandleByPath("Resource/skybox.hdr");
	}

	void SkyComponent::OnPropertyChanged()
	{
		intensity = Math::Max(0.0f, intensity);
	}
}
