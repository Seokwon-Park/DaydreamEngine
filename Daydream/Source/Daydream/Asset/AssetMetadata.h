#pragma once

#include "Asset.h"
#include "Base/Data/DataValue.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	struct AssetMetadata
	{
		struct MeshEntry
		{
			String name;   // In the model file
			AssetHandle handle;
		};

		AssetHandle handle;
		Path filePath;   // "Asset/Texture/wood.png", or "Asset/Model/house.gltf#Door" for a mesh
		AssetType type = AssetType::None;
		String name;
		AssetHandle model;          // Mesh only: the model whose file has it
		Array<MeshEntry> meshes;    // Model only
	};

	// Turns the metadata of an asset into data and back. It is in the file next to the asset, "wood.png.ddmeta" for "wood.png".
	//
	//   { "version": 1, "handle": "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7", "meshes": { "Door": "17eea5ae-8e1e-4960-aa99-ed89cb8a3a91" } }
	//
	// The path, type and name are not in it, because the path of the asset says them. So an asset can be moved or renamed together with this file.
	// Scenes and materials find assets by their handles: losing this file breaks them.

	Path GetMetadataPath(const Path& _assetPath);
	DataValue WriteMetadata(const AssetMetadata& _metadata);
	// Reads the handles only. On failure returns false, _outMetadata stays as it was and _outError says what is wrong.
	bool ReadMetadata(const DataValue& _data, AssetMetadata& _outMetadata, String& _outError);
}
