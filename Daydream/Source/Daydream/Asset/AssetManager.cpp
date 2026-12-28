#include "DaydreamPCH.h"
#include "AssetManager.h"

#include "AssetImporter.h"
#include "AssetDefaults.h"

#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Resources/Texture/Texture2D.h"
#include "Daydream/Graphics/Utility/MeshGenerator.h"
#include "Daydream/Graphics/Utility/ShaderCompileHelper.h"


#include "Daydream/Asset/AssetHandle.h"
#include "Base/IO/Yaml.h"

namespace Daydream
{
	namespace
	{
		const Path defaultShaderPath = "Asset/Shader";

		const HashMap<String, AssetType> assetExtensionMap = {
			// 텍스처
			{".png", AssetType::Texture2D},
			{".jpg", AssetType::Texture2D},
			{".jpeg", AssetType::Texture2D},
			{".tga", AssetType::Texture2D},
			{".hdr", AssetType::Texture2D},

			// 씬
			{".ddscene", AssetType::Scene},

			{".ddps", AssetType::ShaderPipeline},

			// 셰이더
			{".hlsl", AssetType::Shader},

			// 메쉬
			{".fbx", AssetType::Model},
			{".FBX", AssetType::Model},
			{".gltf", AssetType::Model},
			{".obj", AssetType::Model},

			//머티리얼
			{".ddmat", AssetType::Material},


			// 스크립트
		};

		const HashMap<String, AssetType> assetTypeMap =
		{
			{"Texture2D", AssetType::Texture2D},
			{"Model", AssetType::Model},
			{"Shader", AssetType::Shader},
			{"ShaderPipeline", AssetType::ShaderPipeline},
			{"Mesh", AssetType::Mesh},
			{"Material", AssetType::Material},
			{"Scene", AssetType::Scene},
		};

		String AssetTypeToString(AssetType _type)
		{
			switch (_type)
			{
			case AssetType::None:
				return "None";
				break;
			case AssetType::Texture2D:
				return "Texture2D";
				break;
			case AssetType::Scene:
				return "Scene";
			case AssetType::Shader:
				return "Shader";
				break;
			case AssetType::ShaderPipeline:
				return "ShaderPipeline";
			case AssetType::TextureCube:
				return "TextureCube";
			case AssetType::Model:
				return "Model";
				break;
			case AssetType::Mesh:
				return "Mesh";
				break;
			case AssetType::Material:
				return "Material";
				break;
			case AssetType::Script:
				break;
			default:
				break;
			}
			DAYDREAM_CORE_ERROR("case is not valid");
			return "";
		}

		AssetType StringToAssetType(const String& _typeString)
		{
			auto itr = assetTypeMap.Find(_typeString);
			if (itr == assetTypeMap.end())
			{
				DAYDREAM_ASSET_ERROR("Unknown asset type: {}", _typeString);
				return AssetType::None;
			}
			return itr->GetValue();
		}

		AssetType GetAssetTypeFromExtension(const String& _ext)
		{
			auto itr = assetExtensionMap.Find(_ext);
			if (itr == assetExtensionMap.end())
			{
				return AssetType::None;
			}
			return itr->GetValue();
		}
	}

	AssetType GetAssetTypeFromPath(const Path& _path)
	{
		return GetAssetTypeFromExtension(_path.GetExtension());
	}

	AssetManager::AssetManager(RenderDevice& _device)
		: device(_device)
	{
		shaderCompiler = MakeUnique<ShaderCompileHelper>(device.GetAPI());
	}

	AssetManager::~AssetManager() = default;

	bool AssetManager::Init()
	{
		return shaderCompiler->Init();
	}

	Array<AssetMetadata> AssetManager::GetAssetsByType(AssetType _type) const
	{
		Array<AssetMetadata> result;
		for (const auto& [handle, metadata] : assetRegistry)
		{
			if (metadata.type == _type)
			{
				result.Add(metadata);
			}
		}
		return result;
	}

	void AssetManager::LoadAssetMetadataFromDirectory(const Path& _directoryPath, bool _isRecursive)
	{
		ProcessDirectory(_directoryPath, _isRecursive);
	}

	void AssetManager::CreateBuiltinAssets()
	{
		CreateBuiltinTexture2D();
		CreateBuiltinMesh();
		CreateBuiltinShaderPipeline();
		CreateBuiltinMaterial();

		// GetAsset gives an asset its ID when it loads it, but these are already loaded. A material file is written with the IDs of its textures.
		for (const auto& [handle, asset] : loadedAssetCache)
		{
			asset->SetAssetHandle(handle);
		}
	}

	const AssetMetadata& AssetManager::GetAssetMetadata(AssetHandle _handle) const
	{
		auto itr = assetRegistry.Find(_handle);
		if (itr == assetRegistry.end())
		{
			static const AssetMetadata empty;
			return empty;
		}
		return itr->GetValue();
	}

	AssetHandle AssetManager::GetAssetHandleByPath(const Path& _path) const
	{
		auto itr = assetPathMap.Find(_path.ToString());
		if (itr == assetPathMap.end())
		{
			return AssetHandle();
		}
		return itr->GetValue();
	}

	AssetMetadata AssetManager::LoadMetadata(const Path& _metafilePath)
	{
		YAML::Node metaNode = LoadYamlFile(_metafilePath);
		if (!metaNode["Handle"])
		{
			return AssetMetadata(); // 유효하지 않음
		}

		AssetMetadata metadata;
		metadata.handle = AssetHandle(metaNode["Handle"].as<String>());
		metadata.filePath = metaNode["Path"].as<String>();
		metadata.type = StringToAssetType(metaNode["Type"].as<String>());
		metadata.name = metaNode["Name"].as<String>();

		switch (metadata.type)
		{
		case AssetType::Texture2D:
			break;
		case AssetType::TextureCube:
			//loadedAsset = AssetImporter::LoadTextureCube(metadata.filePath);
			break;
		case AssetType::Model:
		{
			for (auto subAsset : metaNode["SubAssets"])
			{
				String meshName = subAsset.first.as<String>();
				YAML::Node meshNode = subAsset.second;

				AssetMetadata subAssetMetadata;
				subAssetMetadata.handle = AssetHandle(meshNode["Handle"].as<String>());
				subAssetMetadata.filePath = meshNode["Path"].as<String>();
				subAssetMetadata.type = StringToAssetType(meshNode["Type"].as<String>());
				subAssetMetadata.name = meshNode["Name"].as<String>();
				subAssetMetadata.model = metadata.handle;

				metadata.subAssets[subAssetMetadata.filePath.ToString()] = subAssetMetadata;
				DAYDREAM_CORE_INFO("{}", subAsset.first.as<String>());
			}
			break;
		}
		case AssetType::Shader:
			break;
		default:
			break;
			// 로드할 수 없는 타입
		}
		return metadata;
	}

	Asset* AssetManager::FindOrLoad(AssetHandle _handle, AssetType _type)
	{
		if (!_handle.IsValid()) return nullptr;

		Asset* asset = nullptr;
		if (const auto itr = loadedAssetCache.Find(_handle); itr != loadedAssetCache.end())
		{
			asset = itr->GetValue().Get();
		}
		else
		{
			if (failedAssets.Contains(_handle)) return nullptr;

			const SharedPtr<Asset> loaded = Load(_handle);
			if (loaded == nullptr)
			{
				failedAssets.Add(_handle);
				return nullptr;
			}
			loaded->SetAssetHandle(_handle);
			loadedAssetCache[_handle] = loaded;
			asset = loaded.Get();
		}

		if (asset == nullptr || asset->GetAssetType() == _type) return asset;

		if (!failedAssets.Contains(_handle))
		{
			failedAssets.Add(_handle);
			DAYDREAM_CORE_ERROR("[Asset] {} is a {}, but it is used as a {}!", _handle.ToString(), AssetTypeToString(asset->GetAssetType()), AssetTypeToString(_type));
		}
		return nullptr;
	}

	SharedPtr<Asset> AssetManager::Load(AssetHandle _handle)
	{
		const auto itr = assetRegistry.Find(_handle);
		if (itr == assetRegistry.end())
		{
			DAYDREAM_CORE_ERROR("[Asset] There is no asset with the handle {}!", _handle.ToString());
			return nullptr;
		}

		// Copied, because loading a model registers its meshes and materials, which can move the elements of the registry.
		const AssetMetadata metadata = itr->GetValue();
		DAYDREAM_CORE_INFO("[Asset] Load {} ({})", metadata.filePath.ToString(), metadata.handle.ToString());

		SharedPtr<Asset> asset;
		switch (metadata.type)
		{
		case AssetType::Texture2D:
			asset = AssetImporter::LoadTexture2D(metadata, device);
			break;
		case AssetType::Model:
			asset = AssetImporter::LoadModel(metadata, device, *this);
			break;
		case AssetType::Mesh:
			// Loading the model adds all of its meshes
			FindOrLoad(metadata.model, AssetType::Model);
			if (const auto mesh = loadedAssetCache.Find(_handle); mesh != loadedAssetCache.end()) asset = mesh->GetValue();
			break;
		case AssetType::Material:
			asset = AssetImporter::LoadMaterial(metadata, *this);
			break;
		case AssetType::Shader:
			asset = AssetImporter::LoadShader(metadata, device, *shaderCompiler);
			break;
		default:
			break;   // Can't be loaded from a file
		}

		if (asset == nullptr)
		{
			DAYDREAM_CORE_ERROR("[Asset] Could not load {} ({})!", metadata.filePath.ToString(), metadata.handle.ToString());
			return nullptr;
		}

		asset->SetAssetName(metadata.name);
		return asset;
	}

	void AssetManager::CreateBuiltinTexture2D()
	{
		Texture2DDesc desc{};
		desc.width = 1;
		desc.height = 1;
		desc.format = RenderFormat::R8G8B8A8_UNORM;
		desc.textureUsage = TextureUsage::ShaderResource;
		UInt32 imageSize = desc.width * desc.height;

		Array<UInt8> pixelData;
		pixelData.Resize(imageSize * 4);
		pixelData[0] = 255;
		pixelData[1] = 255;
		pixelData[2] = 255;
		pixelData[3] = 255;
		assetPathMap["DefaultTexture"] = AssetDefaults::AlbedoHandle;
		loadedAssetCache[AssetDefaults::AlbedoHandle] = Texture2D::Create(device, desc, pixelData.Data());

		pixelData[0] = 128;
		pixelData[1] = 128;
		pixelData[2] = 255;
		assetPathMap["DefaultNormal"] = AssetDefaults::NormalHandle;
		loadedAssetCache[AssetDefaults::NormalHandle] = Texture2D::Create(device, desc, pixelData.Data());

		pixelData[0] = 128;
		pixelData[1] = 128;
		pixelData[2] = 128;
		assetPathMap["DefaultRoughness"] = AssetDefaults::RoughnessHandle;
		loadedAssetCache[AssetDefaults::RoughnessHandle] = Texture2D::Create(device, desc, pixelData.Data());

		pixelData[0] = 0;
		pixelData[1] = 0;
		pixelData[2] = 0;
		assetPathMap["DefaultMetallic"] = AssetDefaults::MetallicHandle;
		loadedAssetCache[AssetDefaults::MetallicHandle] = Texture2D::Create(device, desc, pixelData.Data());

		pixelData[0] = 255;
		pixelData[1] = 255;
		pixelData[2] = 255;
		assetPathMap["DefaultAO"] = AssetDefaults::AOHandle;
		loadedAssetCache[AssetDefaults::AOHandle] = Texture2D::Create(device, desc, pixelData.Data());
	}

	void AssetManager::CreateBuiltinMesh()
	{
		float vertices[] =
		{
			-1.0f,-1.0f, 0.0f, 0.0f, 1.0f,
			-1.0f, 1.0f, 0.0f, 0.0f, 0.0f,
			1.0f,  1.0f, 0.0f, 1.0f, 0.0f,
			1.0f, -1.0f, 0.0f, 1.0f, 1.0f,
		};

		UInt32 indices[6] = { 0,1,2,2,3,0 };
		UniquePtr<VertexBuffer> vertexBuffer = VertexBuffer::CreateStatic(device, sizeof(vertices), 20, vertices);
		UniquePtr<IndexBuffer> indexBuffer = IndexBuffer::Create(device, indices, 6);

		assetPathMap["DefaultQuadMesh"] = AssetDefaults::QuadMeshHandle;
		loadedAssetCache[AssetDefaults::QuadMeshHandle] = Mesh::Create(Move(vertexBuffer), Move(indexBuffer));

		MeshData meshData = MeshGenerator::CreateCube();
		Array<Vector3> positions;
		for (const Vertex& v : meshData.vertices)
		{
			positions.Add(v.position);
		}
		vertexBuffer = VertexBuffer::CreateStatic(device, sizeof(Vector3) * (UInt32)positions.Size(), 12, positions.Data());
		indexBuffer = IndexBuffer::Create(device, meshData.indices.Data(), (UInt32)meshData.indices.Size());
		assetPathMap["DefaultBoxMesh"] = AssetDefaults::BoxMeshHandle;
		loadedAssetCache[AssetDefaults::BoxMeshHandle] = Mesh::Create(Move(vertexBuffer), Move(indexBuffer));

		meshData = MeshGenerator::CreateSphere(1.0f, 20, 20);
		positions.Clear();
		for (const Vertex& v : meshData.vertices)
		{
			positions.Add(v.position);
		}

		vertexBuffer = VertexBuffer::CreateStatic(device, sizeof(Vector3) * positions.Size(), 12, positions.Data());
		indexBuffer = IndexBuffer::Create(device, meshData.indices.Data(), meshData.indices.Size());
		assetPathMap["DefaultSkyboxSphereMesh"] = AssetDefaults::SkyboxSphereHandle;
		loadedAssetCache[AssetDefaults::SkyboxSphereHandle] = Mesh::Create(Move(vertexBuffer), Move(indexBuffer));
	}

	void AssetManager::CreateBuiltinMaterial()
	{
		SharedPtr<Material> material = Material::Create(GetAsset<ShaderPipeline>(AssetDefaults::GBufferPipelineHandle));
		material->SetTextureBinding("mat_AlbedoMap", GetAsset<Texture2D>(AssetDefaults::AlbedoHandle));
		material->SetTextureBinding("mat_NormalMap", GetAsset<Texture2D>(AssetDefaults::NormalHandle));
		material->SetTextureBinding("mat_RoughnessMap", GetAsset<Texture2D>(AssetDefaults::RoughnessHandle));
		material->SetTextureBinding("mat_MetallicMap", GetAsset<Texture2D>(AssetDefaults::MetallicHandle));
		material->SetTextureBinding("mat_AOMap", GetAsset<Texture2D>(AssetDefaults::AOHandle));
		loadedAssetCache[AssetDefaults::MaterialHandle] = Move(material);

		// Registered as well, so that an editor offers it
		AssetMetadata metadata;
		metadata.handle = AssetDefaults::MaterialHandle;
		metadata.filePath = "DefaultMaterial";
		metadata.type = AssetType::Material;
		metadata.name = "Default";
		Register(metadata);
	}

	void AssetManager::CreateBuiltinShaderPipeline()
	{
		RasterizerStateDesc defaultRastDesc = {};

		RasterizerStateDesc cubemapRastDesc = {};
		cubemapRastDesc.cullMode = CullMode::Front;

		RasterizerStateDesc shadowRastDesc = {};
		shadowRastDesc.cullMode = CullMode::Front;
		shadowRastDesc.fillMode = FillMode::Solid;
		shadowRastDesc.depthBias = 1000;
		shadowRastDesc.slopeScaledDepthBias = 1.0f;
		shadowRastDesc.depthClipEnable = true;

		DepthStencilStateDesc defaultDssDesc{};

		// 2D / 포스트 프로세스용 (깊이 비활성화)
		DepthStencilStateDesc depthDisableDesc{};
		depthDisableDesc.depthEnable = false;
		depthDisableDesc.depthWriteEnable = false;

		// 스카이박스 전용
		DepthStencilStateDesc skyboxDssDesc{};
		skyboxDssDesc.depthEnable = true;
		skyboxDssDesc.depthWriteEnable = false;
		skyboxDssDesc.depthFunc = CompareFunction::LessEqual;

		ShaderPipelineDesc desc{};
		auto ResetDesc = [&]() {
			desc = ShaderPipelineDesc();            // 구조체 완전 초기화
			desc.rasterizerState = defaultRastDesc; // 기본값 채우기
			desc.depthStencilState = defaultDssDesc;// 기본값 채우기
			};


		// [1] Forward 
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "ForwardLighting.hlsl");
		assetPathMap["ForwardPipeline"] = AssetDefaults::ForwardPipelineHandle;
		loadedAssetCache[AssetDefaults::ForwardPipelineHandle] = ShaderPipeline::Create(desc);

		// [2] G-Buffer
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "GBuffer.hlsl");
		assetPathMap["GBufferPipeline"] = AssetDefaults::GBufferPipelineHandle; 
		loadedAssetCache[AssetDefaults::GBufferPipelineHandle] = ShaderPipeline::Create(desc);

		// [3] Mask
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Mask.hlsl");
		assetPathMap["MaskPipeline"] = AssetDefaults::MaskPipelineHandle;
		loadedAssetCache[AssetDefaults::MaskPipelineHandle] = ShaderPipeline::Create(desc);

		// [4] Sprite
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Sprite.hlsl");
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["SpritePipeline"] = AssetDefaults::SpritePipelineHandle;
		loadedAssetCache[AssetDefaults::SpritePipelineHandle] = ShaderPipeline::Create(desc);

		// [5] Resize
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Resize.hlsl");
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["ResizePipeline"] = AssetDefaults::ResizePipelineHandle;
		loadedAssetCache[AssetDefaults::ResizePipelineHandle] = ShaderPipeline::Create(desc);

		// [6] BRDF
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "BRDF.hlsl");
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["BRDFPipeline"] = AssetDefaults::BRDFPipelineHandle;
		loadedAssetCache[AssetDefaults::BRDFPipelineHandle] = ShaderPipeline::Create(desc);

		// [7] Deferred Lighting 
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "DeferredLighting.hlsl");
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["DeferredPBRPipeline"] = AssetDefaults::DeferredPBRPipelineHandle;
		loadedAssetCache[AssetDefaults::DeferredPBRPipelineHandle] = ShaderPipeline::Create(desc);

		// [8] Cubemap / Environment
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Cubemap.hlsl");
		desc.rasterizerState = cubemapRastDesc;
		desc.depthStencilState = skyboxDssDesc;
		assetPathMap["EnvironmentPipeline"] = AssetDefaults::EnvironmentPipelineHandle;
		loadedAssetCache[AssetDefaults::EnvironmentPipelineHandle] = ShaderPipeline::Create(desc);

		// [9] Equirectangular
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Equirectangular.hlsl");
		desc.rasterizerState = cubemapRastDesc;
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["EquirectangularPipeline"] = AssetDefaults::EquirectangularPipelineHandle;
		loadedAssetCache[AssetDefaults::EquirectangularPipelineHandle] = ShaderPipeline::Create(desc);

		// [10] Irradiance
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Irradiance.hlsl");
		desc.rasterizerState = cubemapRastDesc;
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["IrradiancePipeline"] = AssetDefaults::IrradiancePipelineHandle;
		loadedAssetCache[AssetDefaults::IrradiancePipelineHandle] = ShaderPipeline::Create(desc);

		// [11] Prefilter
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Prefilter.hlsl");
		desc.rasterizerState = cubemapRastDesc;
		desc.depthStencilState = depthDisableDesc;
		assetPathMap["PrefilterPipeline"] = AssetDefaults::PrefilterPipelineHandle;
		loadedAssetCache[AssetDefaults::PrefilterPipelineHandle] = ShaderPipeline::Create(desc);

		// [12] Depth (Shadow 전용 - Pixel Shader가 없음에 유의)
		ResetDesc();
		desc.shader = GetAssetByPath<ShaderFile>(defaultShaderPath / "Depth.hlsl");
		desc.rasterizerState = shadowRastDesc;
		assetPathMap["DepthPipeline"] = AssetDefaults::DepthPipelineHandle;
		loadedAssetCache[AssetDefaults::DepthPipelineHandle] = ShaderPipeline::Create(desc);
	}

	void AssetManager::ProcessDirectory(const Path& _directoryPath, bool _isRecursive)
	{
		Array<DirectoryEntry> entries;
		if (!FileSystem::ReadDirectory(_directoryPath, entries))
		{
			DAYDREAM_CORE_WARN("{} is not a valid directory.", _directoryPath.ToString());
			return;
		}
		for (const DirectoryEntry& entry : entries)
		{
			const Path& dirPath = entry.path;
			String ext = dirPath.GetExtension();
			if (ext == ".ddmeta") continue;
			if (entry.isDirectory)
			{
				if (_isRecursive)
				{
					ProcessDirectory(dirPath, _isRecursive);
				}
				else
				{
					continue;
				}
			}
			else
			{
				AssetType type = GetAssetTypeFromExtension(ext);
				if (type == AssetType::None) continue;
				ProcessFile(dirPath, type);
			}
		}
	}

	void AssetManager::ProcessFile(const Path& _filePath, AssetType _assetType)
	{
		Path metafilePath = _filePath;
		metafilePath += ".ddmeta";
		AssetMetadata metadata = AssetMetadata();
		if (!FileSystem::IsExist(metafilePath))
		{
			metadata.handle = AssetHandle::Generate();
			metadata.filePath = _filePath; // TODO: 상대 경로로 변환해야 함
			metadata.type = _assetType;
			metadata.name = _filePath.GetFileNameWithoutExt();
			//Create metafile
			CreateMetaDataFile(metadata);
		}

		//metaFile이 존재한다는 사실이 무조건 보장
		metadata = LoadMetadata(metafilePath);
		Register(metadata);

		if (!metadata.IsValid())
		{
			// 메타파일이 손상되었거나 유효하지 않음
			return;
		}
	}

	void AssetManager::Register(const AssetMetadata& _metadata)
	{
		// 레지스트리에 등록
		if (assetRegistry.Find(_metadata.handle) == assetRegistry.end())
		{
			assetRegistry[_metadata.handle] = _metadata;
			failedAssets.Remove(_metadata.handle);
			assetPathMap[_metadata.filePath.ToString()] = _metadata.handle;
		}
		if (!_metadata.subAssets.IsEmpty())
		{
			for (auto [key, subMetadata] : _metadata.subAssets)
			{
				Register(subMetadata);
			}
		}
	}

	void AssetManager::AddLoadedAsset(AssetHandle _handle, SharedPtr<Asset> _asset)
	{
		loadedAssetCache[_handle] = Move(_asset);
	}

	void AssetManager::CreateMetaDataFile(const AssetMetadata& _metadata)
	{
		Path metafilePath = _metadata.filePath;
		metafilePath += ".ddmeta";

		YAML::Emitter out;
		out << YAML::BeginMap;
		// out << YAML::Key << "Handle" << YAML::Value << _metadata.Handle; (UUID를 문자열로)
		out << YAML::Key << "Handle" << YAML::Value << _metadata.handle.ToString();
		out << YAML::Key << "Path" << YAML::Value << _metadata.filePath.ToString();
		// AssetType을 문자열로 변환하는 함수가 필요함
		out << YAML::Key << "Type" << YAML::Value << AssetTypeToString(_metadata.type);
		out << YAML::Key << "Name" << YAML::Value << _metadata.name;
		out << YAML::EndMap;

		FileSystem::MakeTextFile(metafilePath, out.c_str());
	}
}

