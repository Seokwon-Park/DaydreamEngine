#pragma once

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
		explicit AssetBrowserPanel(AssetManager& _assetManager) : assetManager(_assetManager) {}   // 이 패널보다 오래 살아야 한다

		void SetSceneOpener(Function<void(const Path&)> _open) { openScene = Move(_open); }   // 씬을 두 번 눌렀을 때 부른다

		const Path& GetCurrentFolder() const { return currentPath; }
		void SetCurrentFolder(const Path& _path) { currentPath = _path; }   // 없는 폴더면 Asset으로 돌아간다

		void OnGuiRender(Reverie::Context& _gui) override;
	private:
		struct Entry
		{
			String name;   // UTF-8
			Path path;
			AssetType type = AssetType::None;
			AssetHandle handle;   // 에셋이 아니거나 아직 등록되지 않았으면 유효하지 않다
		};

		struct Folder
		{
			Array<Entry> folders;
			Array<Entry> files;
		};

		const Folder& GetFolder(const Path& _path);
		Texture2D* GetThumbnail(const Entry& _entry);   // 텍스처가 아니거나 아직 읽지 않았으면 nullptr

		void DrawFolderTree(Reverie::Context& _gui, const Path& _path, StringView _name);
		void DrawGrid(Reverie::Context& _gui);
		void DrawEntry(Reverie::Context& _gui, const Entry& _entry, bool _isFolder);

		AssetManager& assetManager;
		Function<void(const Path&)> openScene;
		Path currentPath = "Asset";

		// 매 프레임 디스크를 읽지 않도록 잠시 기억한다. 트리를 그리는 도중에도 폴더가 추가되는데,
		// HashMap은 그때 원소를 옮길 수 있으므로 Folder는 따로 할당해 주소를 지킨다
		HashMap<String, UniquePtr<Folder>> folders;
		Float32 folderAge = 0.0f;

		HashMap<String, Texture2D*> thumbnails;   // 읽지 못한 것은 nullptr. 주인은 AssetManager
		bool hasLoadedThumbnail = false;   // 이번 프레임에 이미 하나를 읽었다
	};
}
