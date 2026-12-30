#include "DaydreamPCH.h"
#include "AssetImporter.h"
#include "AssetDefaults.h"
#include "Daydream/Graphics/Utility/ImageLoader.h"
#include "Daydream/Graphics/Utility/ModelLoader.h"
#include "Daydream/Graphics/Utility/ShaderCompileHelper.h"


#include "Daydream/Graphics/States/PipelineState/GraphicsPipelineState.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"
#include "MaterialFile.h"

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

		// For a slot without a texture and for textures that can't be loaded
		AssetHandle GetDefaultTexture(const String& _slot)
		{
			if (_slot == "mat_NormalMap") return AssetDefaults::NormalHandle;
			if (_slot == "mat_RoughnessMap") return AssetDefaults::RoughnessHandle;
			if (_slot == "mat_MetallicMap") return AssetDefaults::MetallicHandle;
			if (_slot == "mat_AOMap") return AssetDefaults::AOHandle;
			return AssetDefaults::AlbedoHandle;
		}

		SharedPtr<Material> CreateMaterial(const ShaderPipeline& _pipeline, const MaterialFile& _file, AssetManager& _assetManager)
		{
			SharedPtr<Material> material = Material::Create(&_pipeline);
			// No slot stays empty. Drawing with an empty one crashes or shows the texture of another material.
			for (const auto& [slot, type] : _pipeline.GetMaterialMap())
			{
				if (type != ShaderReflectionDataType::Texture) continue;
				material->SetTextureBinding(slot, _assetManager.GetAsset<Texture2D>(GetDefaultTexture(slot.ToString())));
			}
			for (const auto& [slot, handle] : _file.textures)
			{
				// A texture that can't be loaded is in the log already
				if (Texture2D* texture = _assetManager.GetAsset<Texture2D>(handle)) material->SetTextureBinding(slot, texture);
			}
			return material;
		}
	}

	UniquePtr<Texture2D> AssetImporter::LoadTexture2D(const AssetMetadata& _metaData, RenderDevice& _device)
	{
		Path texturePath = _metaData.filePath;
		String pathString = texturePath.ToString();

		bool isSRGB = IsSRGBTexture(pathString);

		ImageData data;
		String error;
		if (!ImageLoader::LoadImageFile(texturePath, data, error))
		{
			DAYDREAM_ASSET_ERROR("{}: {}", pathString, error);
			return nullptr;
		}
		Texture2DDesc desc{};
		desc.textureUsage = TextureUsage::ShaderResource;
		desc.width = data.width;
		desc.height = data.height;
		if (data.isFloat)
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

		SharedPtr<ModelData> modelData = ModelLoader::LoadFromFile(modelPath);
		if (modelData == nullptr) return nullptr;
		SharedPtr<Model> newModel = Model::Create(modelData);

		// Meshes the model had before keep their handles
		AssetMetadata metadata = _metaData;
		HashMap<String, AssetHandle> meshHandles;
		for (const AssetMetadata::MeshEntry& entry : metadata.meshes) meshHandles[entry.name] = entry.handle;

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
		bool hasNewMeshes = false;

		for (UInt32 i = 0; i < modelData->meshes.Size(); i++)
		{
			auto& meshData = modelData->meshes[i];
			String meshName = meshData.name;
			if (meshName.IsEmpty())
			{
				meshName = "Unnamed_" + ToString(i);
			}

			AssetHandle meshHandle;
			if (const auto itr = meshHandles.Find(meshName); itr != meshHandles.end())
			{
				meshHandle = itr->GetValue();
			}
			else
			{
				meshHandle = AssetHandle::Generate();
				meshHandles[meshName] = meshHandle;
				metadata.meshes.Add({ meshName, meshHandle });
				hasNewMeshes = true;

				AssetMetadata meshMetadata;
				meshMetadata.handle = meshHandle;
				meshMetadata.filePath = pathString + "#" + meshName;
				meshMetadata.type = AssetType::Mesh;
				meshMetadata.name = meshName;
				meshMetadata.model = _metaData.handle;
				_assetManager.Register(meshMetadata);
			}

			// The model keeps the handle of a mesh that can't be created now, so nothing that points to it is lost.
			newModel->AddMesh(meshHandle);
			SharedPtr<Mesh> mesh = Mesh::Create(_device, meshData);
			if (mesh == nullptr)
			{
				DAYDREAM_ASSET_ERROR("{}: the mesh {} could not be created", pathString, meshName);
				continue;
			}
			mesh->SetAssetHandle(meshHandle);
			mesh->SetAssetName(meshName);
			_assetManager.AddLoadedAsset(meshHandle, mesh);
		}

		if (hasNewMeshes) _assetManager.SaveMetadata(metadata);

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
				MaterialFile file;
				file.shaderPipeline = "GBufferPipeline";
				const auto addTexture = [&](const String& _slot, const String& _path)
					{
						const AssetHandle texture = _assetManager.GetAssetHandleByPath(_path);
						file.textures.Add({ _slot, texture.IsValid() ? texture : GetDefaultTexture(_slot) });
					};
				addTexture("mat_AlbedoMap", materialData.albedoMapPath);
				addTexture("mat_NormalMap", materialData.normalMapPath);
				addTexture("mat_RoughnessMap", materialData.roughnessMapPath);
				addTexture("mat_MetallicMap", materialData.metallicMapPath);
				addTexture("mat_AOMap", materialData.AOMapPath);

				SharedPtr<Material> newMaterial = CreateMaterial(*_assetManager.GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle), file, _assetManager);

				// If only the .ddmat file was deleted, the material gets the handle it had
				materialHandle = _assetManager.RegisterFile(matFilePath, AssetType::Material);
				newMaterial->SetAssetHandle(materialHandle);
				newMaterial->SetAssetName(materialName);
				if (materialHandle.IsValid()) _assetManager.AddLoadedAsset(materialHandle, newMaterial);

				// The file keeps textures that can't be loaded now, so they are back when they are repaired
				String error;
				if (!WriteDataFile(matFilePath, WriteMaterial(file), error))
				{
					DAYDREAM_ASSET_ERROR("The material is not saved. {}", error);
				}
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
		DataValue data;
		String error;
		if (!ReadDataFile(_metaData.filePath, data, error))
		{
			DAYDREAM_ASSET_ERROR("{}", error);
			return nullptr;
		}
		MaterialFile file;
		if (!ReadMaterial(data, file, error))
		{
			DAYDREAM_ASSET_ERROR("{}: {}", _metaData.filePath.ToString(), error);
			return nullptr;
		}
		const ShaderPipeline* pipeline = _assetManager.GetAssetByPath<ShaderPipeline>(file.shaderPipeline);
		if (pipeline == nullptr)
		{
			DAYDREAM_ASSET_ERROR("{}: there is no shader pipeline {}", _metaData.filePath.ToString(), file.shaderPipeline);
			return nullptr;
		}

		return CreateMaterial(*pipeline, file, _assetManager);
	}
}
