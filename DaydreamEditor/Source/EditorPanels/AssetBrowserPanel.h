#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "Daydream.h"
#include "UIPanel.h"

namespace Daydream
{
	// 에셋 브라우저에서 끌고 있는 것. 받는 쪽은 Reverie::DropTarget<AssetDrag>를 쓴다
	struct AssetDrag
	{
		AssetHandle handle;
		AssetType type = AssetType::None;
	};

	class AssetBrowserPanel : public UIPanel
	{
	public:
		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		struct Entry
		{
			std::string name;   // UTF-8
			std::filesystem::path path;
			AssetType type = AssetType::None;
			AssetHandle handle;   // 에셋이 아니거나 아직 등록되지 않았으면 유효하지 않다
		};

		struct Folder
		{
			std::vector<Entry> folders;
			std::vector<Entry> files;
		};

		const Folder& GetFolder(const std::filesystem::path& _path);
		Texture2D* GetThumbnail(const Entry& _entry, bool _isFolder);

		void DrawFolderTree(Reverie::Context& _gui, const std::filesystem::path& _path, std::string_view _name);
		void DrawGrid(Reverie::Context& _gui);
		void DrawEntry(Reverie::Context& _gui, const Entry& _entry, bool _isFolder);

		std::filesystem::path currentPath = "Asset";

		std::map<std::filesystem::path, Folder> folders;   // 매 프레임 디스크를 읽지 않도록 잠시 기억한다
		Float32 folderAge = 0.0f;

		std::map<std::filesystem::path, Texture2D*> thumbnails;   // 읽지 못한 것은 nullptr. 주인은 AssetManager
		bool hasLoadedThumbnail = false;   // 이번 프레임에 이미 하나를 읽었다
	};
}
