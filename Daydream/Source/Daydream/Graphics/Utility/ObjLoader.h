#pragma once

#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	// Reads .obj files with .mtl files next to them: polygons, and materials with
	// diffuse, normal, roughness and metallic textures.
	class ObjLoader
	{
	public:
		// Returns nullptr and logs why if the file can't be read.
		static SharedPtr<ModelData> LoadFromFile(const Path& _filePath);
	private:
		ObjLoader() = default;
	};
}
