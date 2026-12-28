#include "DaydreamPCH.h"
#include "AssetImporter.h"
#include "AssetDefaults.h"
#include "Daydream/Graphics/Utility/ImageLoader.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"
#include "Daydream/Graphics/Utility/ShaderCompileHelper.h"


#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Base/IO/Yaml.h"

namespace Daydream
{
	namespace
	{
		bool IsSRGBTexture(const String& _path)
		{
			if (_path.Contains("_n.") ||
				_path.Contains("_N.") ||
				_path.Contains("_normal.") ||
				_path.Contains("_Normal.") ||
				_path.Contains("metal") ||    // metallic, metalness 등
				_path.Contains("rough") ||    // roughness
				_path.Contains("ao.") ||      // ambient occlusion
				_path.Contains("height."))    // height map
			{
				return false;
			}
			return true;
		}
	}

	UniquePtr<Texture2D> AssetImporter::LoadTexture2D(const AssetMetadata& _metaData, RenderDevice& _device)
	{
		Path texturePath = _metaData.filePath;
		String pathString = texturePath.ToString();
		String extension = texturePath.GetExtension();

		bool isSRGB = IsSRGBTexture(pathString);

		ImageData data = ImageLoader::LoadImageFile(pathString);
		Texture2DDesc desc{};
		desc.textureUsage = TextureUsage::ShaderResource;
		desc.width = data.width;
		desc.height = data.height;
		if (extension == ".hdr")
		{
			desc.format = RenderFormat::R32G32B32A32_FLOAT;
		}
		else
		{
			// 8비트 텍스처 (sRGB 또는 Linear)
			desc.format = isSRGB ? RenderFormat::R8G8B8A8_UNORM_SRGB : RenderFormat::R8G8B8A8_UNORM;
		}
		UniquePtr<Texture2D> newTexture = Texture2D::Create(_device, desc, data.GetRawDataPtr());

		return newTexture;
	}

	SharedPtr<Model> AssetImporter::LoadModel(const AssetMetadata& _metaData, RenderDevice& _device, AssetManager& _assetManager)
	{
		Path modelPath = _metaData.filePath;

		String pathString = modelPath.ToString();
		String extension = modelPath.GetExtension();
		String metafilePathString = pathString + ".ddmeta";

		SharedPtr<ModelData> modelData = ModelLoader::LoadFromFile(modelPath);
		if (modelData == nullptr) return nullptr;
		SharedPtr<Model> newModel = Model::Create(modelData);

		YAML::Node metaNode = LoadYamlFile(metafilePathString);
		bool isGeneratingNewMeta = _metaData.subAssets.IsEmpty();

		if (!metaNode["SubAssets"])
		{
			metaNode["SubAssets"] = YAML::Node(YAML::NodeType::Map);
		}

		//for normalize
		//Vector3 vmin(1000, 1000, 1000);
		//Vector3 vmax(-1000, -1000, -1000);
		//for (auto meshData : modelData->meshes)
		//{
		//	// Normalize vertices
		//	for (auto& v : meshData.vertices) {
		//		vmin.x = std::min(vmin.x, v.position.x);
		//		vmin.y = std::min(vmin.y, v.position.y);
		//		vmin.z = std::min(vmin.z, v.position.z);
		//		vmax.x = std::max(vmax.x, v.position.x);
		//		vmax.y = std::max(vmax.y, v.position.y);
		//		vmax.z = std::max(vmax.z, v.position.z);
		//	}
		//}
		bool isMetaDirty = false; // 메타데이터 저장 필요 여부

		for (UInt32 i = 0; i < modelData->meshes.Size(); i++)
		{
			auto& meshData = modelData->meshes[i];
			String meshName = meshData.name;
			if (meshName.IsEmpty())
			{
				meshName = "Unnamed_" + ToString(i);
			}


			AssetHandle meshHandle;
			//mesh이름과 관련된 데이터가 있으면 메쉬핸들만 가져옴
			if (metaNode["SubAssets"][meshName])
			{
				String handleStr = metaNode["SubAssets"][meshName]["Handle"].as<String>();
				meshHandle = AssetHandle(handleStr); // 기존 핸들 사용
			}
			else //없으면 
			{
				String pathMapKey = pathString + "#" + meshName; // 파일명이 중복될 수 있으므로

				//Create Subasset Mesh Metadata
				meshHandle = AssetHandle::Generate(); // 랜덤 UUID 생성

				//새로운 메쉬정보를 등록
				AssetMetadata metadata = AssetMetadata();
				metadata.handle = meshHandle;
				metadata.filePath = pathMapKey;
				metadata.type = AssetType::Mesh;
				metadata.model = _metaData.handle;
				_assetManager.Register(metadata);

				// 새로운 노드 객체 생성
				YAML::Node newEntry;
				newEntry["Handle"] = meshHandle.ToString();
				newEntry["Path"] = pathMapKey;
				newEntry["Type"] = "Mesh";
				newEntry["Name"] = meshName;

				metaNode["SubAssets"][meshName] = newEntry;
				isMetaDirty = true;
			}

			SharedPtr<Mesh> mesh = Mesh::Create(_device, meshData);
			mesh->SetAssetHandle(meshHandle);
			mesh->SetAssetName(meshName);
			_assetManager.AddLoadedAsset(meshHandle, mesh);
			newModel->AddMesh(meshHandle);
		}

		if (isMetaDirty)
		{
			SaveYamlFile(metafilePathString, metaNode);
		}

		Path matDir = modelPath.GetParentPath() / "Materials";
		if (!modelData->materials.IsEmpty() && !FileSystem::MakeDirectory(matDir))
		{
			DAYDREAM_ASSET_ERROR("Failed to create directory {}", matDir.ToString());
		}

		for (UInt32 i = 0; i < modelData->materials.Size(); i++)
		{
			auto& materialData = modelData->materials[i];

			String materialName = materialData.name;
			if (materialName.IsEmpty())
			{
				materialName = "Unnamed_" + ToString(i);
			}

			Path matFilePath = matDir / (materialName + ".ddmat");
			String materialPathString = matFilePath.ToString();

			AssetHandle materialHandle;
			if (FileSystem::IsExist(matFilePath))
			{
				Material* existingMaterial = _assetManager.GetAssetByPath<Material>(materialPathString);
				if (existingMaterial)
				{
					materialHandle = existingMaterial->GetAssetHandle();
					existingMaterial->SetAssetName(materialName);
				}
				else
				{
					DAYDREAM_ASSET_ERROR("File is Exist, Material is not loaded!");
				}
			}
			else
			{
				SharedPtr<Material> newMaterial = Material::Create(_assetManager.GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle));
				AssetHandle albedo = _assetManager.GetAssetHandleByPath(modelData->materials[i].albedoMapPath);
				AssetHandle normal = _assetManager.GetAssetHandleByPath(modelData->materials[i].normalMapPath);
				AssetHandle roughness = _assetManager.GetAssetHandleByPath(modelData->materials[i].roughnessMapPath);
				AssetHandle metallic = _assetManager.GetAssetHandleByPath(modelData->materials[i].metallicMapPath);
				AssetHandle ao = _assetManager.GetAssetHandleByPath(modelData->materials[i].AOMapPath);

				if (!albedo.IsValid())
				{
					albedo = AssetDefaults::AlbedoHandle;
				}

				if (!normal.IsValid())
				{
					normal = AssetDefaults::NormalHandle;
				}

				if (!roughness.IsValid())
				{
					roughness = AssetDefaults::RoughnessHandle;
				}

				if (!metallic.IsValid())
				{
					metallic = AssetDefaults::MetallicHandle;
				}
				if (!ao.IsValid())
				{
					ao = AssetDefaults::AOHandle;
				}

				newMaterial->SetTextureBinding("mat_AlbedoMap", _assetManager.GetAsset<Texture2D>(albedo));
				newMaterial->SetTextureBinding("mat_NormalMap", _assetManager.GetAsset<Texture2D>(normal));
				newMaterial->SetTextureBinding("mat_RoughnessMap", _assetManager.GetAsset<Texture2D>(roughness));
				newMaterial->SetTextureBinding("mat_MetallicMap", _assetManager.GetAsset<Texture2D>(metallic));
				newMaterial->SetTextureBinding("mat_AOMap", _assetManager.GetAsset<Texture2D>(ao));

				materialHandle = AssetHandle::Generate();
				newMaterial->SetAssetHandle(materialHandle);
				newMaterial->SetAssetName(materialName);

				AssetMetadata matMetadata;
				matMetadata.handle = materialHandle;
				matMetadata.filePath = materialPathString;
				matMetadata.type = AssetType::Material;
				matMetadata.name = materialName;
				_assetManager.CreateMetaDataFile(matMetadata);
				_assetManager.Register(matMetadata); // 여기서 .ddmat.ddmeta 파일이 생성
				_assetManager.AddLoadedAsset(materialHandle, newMaterial);

				YAML::Emitter out;
				out << YAML::BeginMap;
				out << YAML::Key << "Material";
				out << YAML::BeginMap;
				out << YAML::Key << "ShaderPipeline" << YAML::Value << "GBufferPipeline";

				//// 파라미터 저장
				//out << YAML::Key << "Parameters";
				//out << YAML::BeginMap;
				//out << YAML::Key << "Roughness" << material->GetRoughness();
				//out << YAML::Key << "AlbedoColor" << material->GetAlbedoColor(); // Vector는 오버로딩 필요
				//out << YAML::EndMap;

				// 텍스처 저장
				out << YAML::Key << "Textures";
				out << YAML::BeginMap;
				for (const auto& [name, texture] : newMaterial->GetTextureBindings())
				{
					out << YAML::Key << name.ToString() << YAML::Value << texture->GetAssetHandle().ToString();
				}
				out << YAML::EndMap;
				out << YAML::EndMap;
				out << YAML::EndMap;

				FileSystem::MakeTextFile(matFilePath, out.c_str());
			}
			newModel->AddMaterial(materialHandle);
			//SharedPtr<Material> newMat = Material::Create(ResourceManager::GetResource<PipelineState>("ForwardPSO"));
			//materials.push_back(newMat);
		}

		return newModel;
	}

	SharedPtr<ShaderFile> AssetImporter::LoadShader(const AssetMetadata& _metaData, RenderDevice& _device, ShaderCompileHelper& _shaderCompiler)
	{
		const Path& shaderPath = _metaData.filePath;
		Path shaderCacheDir = shaderPath.GetParentPath() / "Cache";
		if (!FileSystem::IsExist(shaderCacheDir))
		{
			FileSystem::MakeDirectory(shaderCacheDir);
		}
		Path shaderCachePath = shaderCacheDir / _shaderCompiler.GenerateShaderCacheFileName(shaderPath);

		ShaderCache cache;
		if (!ShaderCompileHelper::LoadCache(shaderCachePath, cache))
		{
			DAYDREAM_CORE_INFO("Compile shader {}", shaderPath.ToString());
			cache = _shaderCompiler.CompileFile(shaderPath);
			if (cache.stages.IsEmpty()) return nullptr;

			ShaderCompileHelper::SaveCache(shaderCachePath, cache);
		}
		return ShaderFile::Create(_device, cache);
	}

	SharedPtr<Material> AssetImporter::LoadMaterial(const AssetMetadata& _metaData, AssetManager& _assetManager)
	{
		Path materialPath = _metaData.filePath;

		String pathString = materialPath.ToString();
		String extension = materialPath.GetExtension();
		String metafilePathString = pathString + ".ddmeta";

		YAML::Node metaNode = LoadYamlFile(materialPath);
		if (!metaNode["Material"])
		{
			//Error : is not material
			return nullptr;
		}
		YAML::Node matNode = metaNode["Material"];
		SharedPtr<Material> newMaterial;
		if (!matNode["ShaderPipeline"]) // when changed file form, this will rewrite new file
		{
			newMaterial = Material::Create(_assetManager.GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle));

			// Only the pipeline entry changes. The textures stay as they are.
			matNode.remove("PSO");
			matNode["ShaderPipeline"] = "GBufferPipeline";

			SaveYamlFile(materialPath, metaNode);
		}
		else
		{
			newMaterial = Material::Create(_assetManager.GetAssetByPath<ShaderPipeline>(matNode["ShaderPipeline"].as<String>()));
		}
		YAML::Node textureNode = matNode["Textures"];
		if (textureNode)
		{
			// YAML::const_iterator를 사용하여 Key(슬롯이름)와 Value(UUID)를 쌍으로 가져오기
			for (auto it = textureNode.begin(); it != textureNode.end(); ++it)
			{
				String slotName = it->first.as<String>();      // 예) "AlbedoTexture"
				String handleStr = it->second.as<String>();    // 예) "de27a743-..."

				// 문자열 UUID를 AssetHandle로 변환
				AssetHandle handle(handleStr);

				if (handle.IsValid())
				{
					newMaterial->SetTextureBinding(slotName, _assetManager.GetAsset<Texture2D>(handle));
				}
			}
		}

		return newMaterial;

	}
}

