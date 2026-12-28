#include "DaydreamPCH.h"

#include "Base/Data/Json.h"
#include "Daydream/Asset/AssetMetadata.h"
#include "Daydream/Asset/MaterialFile.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	const char* const First = "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7";
	const char* const Second = "17eea5ae-8e1e-4960-aa99-ed89cb8a3a91";

	DataValue FromText(StringView _text)
	{
		DataValue data;
		String error;
		CHECK(ReadJson(_text, data, error));
		return data;
	}

	void CheckMetadataFails(StringView _text, StringView _expected)
	{
		AssetMetadata metadata;
		metadata.handle = AssetHandle(Second);
		metadata.meshes.Add({ "Old", AssetHandle(Second) });
		String error;
		CHECK(!ReadMetadata(FromText(_text), metadata, error));
		CHECK(error == _expected);
		CHECK(metadata.handle == AssetHandle(Second) && metadata.meshes.Size() == 1);
	}

	void CheckMaterialFails(StringView _text, StringView _expected)
	{
		MaterialFile material;
		material.shaderPipeline = "Old";
		String error;
		CHECK(!ReadMaterial(FromText(_text), material, error));
		CHECK(error == _expected);
		CHECK(material.shaderPipeline == "Old" && material.textures.IsEmpty());
	}
}

TEST(AssetFile, MetadataRoundTrip)
{
	AssetMetadata metadata;
	metadata.handle = AssetHandle(First);
	metadata.filePath = "Asset/문.gltf";
	metadata.type = AssetType::Model;
	metadata.name = "문";
	CHECK(!WriteMetadata(metadata).Contains("meshes"));
	metadata.meshes.Add({ "Door", AssetHandle(Second) });
	metadata.meshes.Add({ "문 \"1\"", AssetHandle(First) });
	CHECK(GetMetadataPath(metadata.filePath).ToString() == "Asset/문.gltf.ddmeta");

	// 경로와 이름은 파일에 없으므로 읽은 뒤에도 그대로다. 그래서 에셋을 옮겨도 ID가 남는다
	AssetMetadata read;
	read.filePath = "Asset/Moved/문.gltf";
	read.name = "문";
	String error;
	CHECK(ReadMetadata(WriteMetadata(metadata), read, error));
	CHECK(read.handle == metadata.handle);
	CHECK(read.filePath.ToString() == "Asset/Moved/문.gltf" && read.name == "문");
	CHECK(read.meshes.Size() == 2);
	CHECK(read.meshes[0].name == "Door" && read.meshes[0].handle == AssetHandle(Second));
	CHECK(read.meshes[1].name == "문 \"1\"" && read.meshes[1].handle == AssetHandle(First));
	CHECK(WriteMetadata(read) == WriteMetadata(metadata));
}

TEST(AssetFile, BrokenMetadata)
{
	CheckMetadataFails("[]", "metadata must be an object");
	CheckMetadataFails("{}", "version must be 1");
	CheckMetadataFails(R"({ "version": 2, "handle": "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7" })", "version must be 1");
	CheckMetadataFails(R"({ "version": 1 })", "handle must be the handle of an asset");
	CheckMetadataFails(R"({ "version": 1, "handle": 3 })", "handle must be the handle of an asset");
	CheckMetadataFails(R"({ "version": 1, "handle": "e1e7a0b6" })", "handle must be the handle of an asset");
	CheckMetadataFails(R"({ "version": 1, "handle": "00000000-0000-0000-0000-000000000000" })", "handle must be the handle of an asset");
	CheckMetadataFails(R"({ "version": 1, "handle": "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7", "mesh": {} })", "mesh is unknown");
	CheckMetadataFails(R"({ "version": 1, "handle": "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7", "meshes": [] })", "meshes must be an object");
	CheckMetadataFails(R"({ "version": 1, "handle": "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7", "meshes": { "Door": null } })", "meshes.Door must be the handle of an asset");
}

TEST(AssetFile, MaterialRoundTrip)
{
	MaterialFile material;
	material.shaderPipeline = "GBufferPipeline";
	material.textures.Add({ "mat_AlbedoMap", AssetHandle(First) });
	material.textures.Add({ "mat_NormalMap", AssetHandle() });
	const DataValue data = WriteMaterial(material);
	CHECK(data.Find("textures").Contains("mat_NormalMap") && data.Find("textures").Find("mat_NormalMap").IsNull());

	MaterialFile read;
	String error;
	CHECK(ReadMaterial(data, read, error));
	CHECK(read.shaderPipeline == "GBufferPipeline" && read.textures.Size() == 2);
	CHECK(read.textures[0].slot == "mat_AlbedoMap" && read.textures[0].texture == AssetHandle(First));
	CHECK(read.textures[1].slot == "mat_NormalMap" && !read.textures[1].texture.IsValid());
	CHECK(WriteMaterial(read) == data);

	CHECK(ReadMaterial(FromText(R"({ "version": 1, "shaderPipeline": "P" })"), read, error));
	CHECK(read.textures.IsEmpty());
}

TEST(AssetFile, BrokenMaterial)
{
	CheckMaterialFails("null", "a material must be an object");
	CheckMaterialFails(R"({ "shaderPipeline": "P" })", "version must be 1");
	CheckMaterialFails(R"({ "version": 1, "textures": {} })", "shaderPipeline must be the name of a shader pipeline");
	CheckMaterialFails(R"({ "version": 1, "shaderPipeline": 1 })", "shaderPipeline must be the name of a shader pipeline");
	CheckMaterialFails(R"({ "version": 1, "shaderPipeline": "P", "PSO": "P" })", "PSO is unknown");
	CheckMaterialFails(R"({ "version": 1, "shaderPipeline": "P", "textures": [] })", "textures must be an object");
	CheckMaterialFails(R"({ "version": 1, "shaderPipeline": "P", "textures": { "mat_AlbedoMap": "wood.png" } })", "textures.mat_AlbedoMap must be the handle of an asset or null");
}
