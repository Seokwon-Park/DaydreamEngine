#pragma once

#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	// Reads binary FBX 7.x files: polygon meshes, materials with diffuse and normal textures, and nodes.
	// Skins, animations, blend shapes, curved surfaces and embedded textures are not supported.
	// Sizes are kept as they are in the file, usually centimeters.
	class FbxLoader
	{
	public:
		// Returns nullptr and logs why if the file can't be read.
		static SharedPtr<ModelData> LoadFromFile(const Path& _filePath);
	private:
		FbxLoader() = default;
	};
}
