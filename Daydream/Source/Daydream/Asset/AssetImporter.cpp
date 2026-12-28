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

			SharedPtr<Mesh> mesh = Mesh::Create(_device, meshData);
			mesh->SetAssetHandle(meshHandle);
			mesh->SetAssetName(meshName);
			_assetManager.AddLoadedAsset(meshHandle, mesh);
			newModel->AddMesh(meshHandle);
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

				// If only the .ddmat file was deleted, the material gets the handle it had
				materialHandle = _assetManager.RegisterFile(matFilePath, AssetType::Material);
				newMaterial->SetAssetHandle(materialHandle);
				newMaterial->SetAssetName(materialName);
				if (materialHandle.IsValid()) _assetManager.AddLoadedAsset(materialHandle, newMaterial);

				MaterialFile file;
				file.shaderPipeline = "GBufferPipeline";
				for (const auto& [name, texture] : newMaterial->GetTextureBindings())
				{
					file.textures.Add({ name.ToString(), texture ? texture->GetAssetHandle() : AssetHandle() });
				}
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

		SharedPtr<Material> material = Material::Create(pipeline);
		for (const auto& [slot, handle] : file.textures)
		{
			// A texture that can't be loaded is in the log already. The slot stays empty.
			if (Texture2D* texture = _assetManager.GetAsset<Texture2D>(handle)) material->SetTextureBinding(slot, texture);
		}
		return material;
	}
}
