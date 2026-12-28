#pragma once

#include "PropertyType.h"
#include "Daydream/Asset/AssetHandle.h"

namespace Daydream
{
	// Draws a mesh at the place of the entity. Nothing is drawn until both are set.
	struct MeshRendererComponent
	{
		AssetHandle mesh;
		AssetHandle material;
	};

	Array<Field> GetFields(MeshRendererComponent& _renderer);
}
