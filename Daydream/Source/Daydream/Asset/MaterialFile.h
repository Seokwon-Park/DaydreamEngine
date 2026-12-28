#pragma once

#include "AssetHandle.h"
#include "Base/Container/Array.h"
#include "Base/Data/DataValue.h"

namespace Daydream
{
	// What a .ddmat file says about a material
	struct MaterialFile
	{
		struct TextureEntry
		{
			String slot;   // Name of the texture in the shader
			AssetHandle texture;   // Not valid if the slot is empty
		};

		String shaderPipeline;
		Array<TextureEntry> textures;
	};

	// Turns it into data and back. DataFile.h writes the data to a file.
	//
	//   { "version": 1, "shaderPipeline": "GBufferPipeline", "textures": { "mat_AlbedoMap": "2bf0785c-59a7-4ffd-aea7-33c274857d20", "mat_NormalMap": null } }

	DataValue WriteMaterial(const MaterialFile& _material);
	// On failure returns false, _outMaterial stays as it was and _outError says what is wrong.
	bool ReadMaterial(const DataValue& _data, MaterialFile& _outMaterial, String& _outError);
}
