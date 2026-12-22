#include "DaydreamPCH.h"
#include "ModelLoader.h"

#include "FbxLoader.h"
#include "GltfLoader.h"
#include "ModelUtility.h"
#include "ObjLoader.h"

namespace Daydream
{
	SharedPtr<ModelData> ModelLoader::LoadFromFile(const Path& _filePath)
	{
		DAYDREAM_CORE_INFO("Load model {}", _filePath.ToGenericString());

		String extension = _filePath.GetExtensionString();
		std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char _char) { return static_cast<char>(std::tolower(_char)); });

		SharedPtr<ModelData> model;
		if (extension == ".gltf") model = GltfLoader::LoadFromFile(_filePath);
		else if (extension == ".fbx") model = FbxLoader::LoadFromFile(_filePath);
		else if (extension == ".obj") model = ObjLoader::LoadFromFile(_filePath);
		else DAYDREAM_CORE_ERROR("There is no model loader for {} files", extension);

		if (model != nullptr) ModelUtility::FillMissing(*model);
		return model;
	}
}
