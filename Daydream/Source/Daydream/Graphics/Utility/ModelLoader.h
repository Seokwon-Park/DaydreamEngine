#pragma once

#include "Daydream/Graphics/Resources/Model.h"

namespace Daydream
{
	class ModelLoader
	{
	public:
		// Picks the loader by file extension. Returns nullptr and logs why if the file can't be read.
		static SharedPtr<ModelData> LoadFromFile(const Path& _filePath);
	private:
		ModelLoader() = default;
	};
}
