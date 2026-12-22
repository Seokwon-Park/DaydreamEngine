#pragma once

#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	// Reads .gltf files with .bin files next to them: triangle meshes, materials and nodes.
	// Skins, animations, morph targets and embedded or compressed data are not supported.
	class GltfLoader
	{
	public:
		// Returns nullptr and logs why if the file can't be read.
		static SharedPtr<ModelData> LoadFromFile(const Path& _filePath);
	private:
		GltfLoader() = default;
	};
}
