#pragma once

#include "Scene.h"
#include "Daydream/Core/UUID.h"

namespace Daydream
{
	class AssetManager;

	// An entity for every node of the model, under the one that is returned. Null if there is no such model.
	Entity CreateEntityFromModel(Scene& _scene, AssetManager& _assetManager, AssetHandle _model);
}
