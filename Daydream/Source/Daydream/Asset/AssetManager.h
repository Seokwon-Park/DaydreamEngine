#pragma once

#include "Asset.h"
#include "AssetDefaults.h"

namespace Daydream
{
	class RenderDevice;
	class ShaderCompileHelper;

	struct AssetMetadata
	{
		AssetHandle handle; // 이 에셋의 고유 ID
		Path filePath; // 디스크 상의 실제 경로 (예: "Assets/Textures/Player.png")
		AssetType type = AssetType::None; // (enum: Texture, Mesh, Scene, Material...)
		String name;

		HashMap<String, AssetMetadata> subAssets;

		bool IsValid()
		{
			return type != AssetType::None && handle.IsValid();
		}
	};

	// From the extension of the file. None if it is not an asset.
	AssetType GetAssetTypeFromPath(const Path& _path);

	// Finds assets, loads them and keeps them until it is destroyed. Engine owns the only one, and whoever needs it gets it as an argument.
	// The assets hold GPU resources, so it has to be destroyed before the renderer.
	class AssetManager
	{
	public:
		explicit AssetManager(RenderDevice& _device);   // has to outlive this
		~AssetManager();

		AssetManager(const AssetManager&) = delete;
		AssetManager& operator=(const AssetManager&) = delete;

		bool Init();   // Creates the shader compiler. False if that fails, and the log has the reason.

		void LoadAssetMetadataFromDirectory(const Path& _directoryPath, bool _isRecursive = true);
		void CreateBuiltinAssets();

		const AssetMetadata& GetAssetMetadata(AssetHandle _handle) const;
		AssetHandle GetAssetHandleByPath(const Path& _path) const;
		Array<AssetMetadata> GetAssetsByType(AssetType _type) const;

		template<typename AssetType>
		AssetType* GetAsset(AssetHandle _uuid)
		{
			auto itr = loadedAssetCache.Find(_uuid);
			if (itr != loadedAssetCache.end())
			{
				return Cast<AssetType*>(itr->GetValue().Get());
			}

			SharedPtr<Asset> newAsset = LoadAssetCache(_uuid);

			if (newAsset == nullptr)
			{
				return nullptr;
			}

			newAsset->SetAssetHandle(_uuid);
			loadedAssetCache[_uuid] = Move(newAsset);

			return Cast<AssetType*>(loadedAssetCache[_uuid].Get());
		}

		template<typename AssetType>
		AssetType* GetAssetByPath(const Path& _path)
		{
			if (_path.IsEmpty()) return nullptr;
			String path = _path.ToString();
			auto itr = assetPathMap.Find(path);
			if (itr == assetPathMap.end())
			{
				DAYDREAM_CORE_WARN("Wrong Path");
				return nullptr;
			}
			AssetHandle uuid = itr->GetValue();
			return GetAsset<AssetType>(uuid);
		}

		void Register(const AssetMetadata& _metadata);   // its sub assets too
		void AddLoadedAsset(AssetHandle _handle, SharedPtr<Asset> _asset);
		void CreateMetaDataFile(const AssetMetadata& _metadata);
	private:
		void CreateBuiltinTexture2D();
		void CreateBuiltinMesh();
		void CreateBuiltinShaderPipeline();

		void ProcessDirectory(const Path& _directoryPath, bool _isRecursive = true);
		void ProcessFile(const Path& _filePath, AssetType _assetType);
		AssetMetadata LoadMetadata(const Path& _path);
		SharedPtr<Asset> LoadAssetCache(AssetHandle _uuid);

		RenderDevice& device;
		UniquePtr<ShaderCompileHelper> shaderCompiler;
		HashMap<AssetHandle, AssetMetadata> assetRegistry;
		HashMap<String, AssetHandle> assetPathMap;
		HashMap<AssetHandle, SharedPtr<Asset>> loadedAssetCache;
	};

}
