#include "AssetBrowserPanel.h"

#include <algorithm>
#include <cmath>
#include <string_view>

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		const std::filesystem::path RootPath = "Asset";
		constexpr Float32 RefreshSeconds = 1.0f;

		constexpr Float32 TreeWidth = 200.0f;
		constexpr Float32 ThumbnailSize = 80.0f;
		constexpr Float32 CellPadding = 4.0f;
		constexpr Float32 CellGap = 4.0f;
		constexpr Float32 CellWidth = ThumbnailSize + CellPadding * 2.0f;

		std::string ToUtf8(const std::filesystem::path& _path)
		{
			const std::u8string text = _path.u8string();
			return std::string(text.begin(), text.end());
		}

		// 이름은 두 줄까지 보인다
		float GetCellHeight(const Reverie::Context& _gui)
		{
			const Reverie::Font* font = _gui.GetDefaultFont();
			return ThumbnailSize + CellPadding * 2.0f + (font != nullptr ? font->GetHeight() : 14.0f) * 2.0f;
		}
	}

	void AssetBrowserPanel::OnGuiRender(Reverie::Context& _gui)
	{
		const Reverie::WindowScope window(_gui, "Asset Browser", { .rect = { 730.0f, 470.0f, 530.0f, 230.0f }, .minSize = { 340.0f, 160.0f } });
		if (!window) return;

		// 다른 프로그램이 바꾼 파일도 곧 보이도록 가끔 다시 읽는다
		folderAge += _gui.GetDeltaTime();
		if (folderAge >= RefreshSeconds)
		{
			folders.clear();
			folderAge = 0.0f;
		}
		std::error_code error;
		if (!std::filesystem::is_directory(currentPath, error))
		{
			currentPath = RootPath;   // 보고 있던 폴더가 지워졌다
		}

		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::BoxStyle style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding, .clip = true };
		const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow(), .gap = theme.gap });
		{
			const Reverie::ScrollScope tree(_gui, "Folders", { .width = Reverie::Size::Fixed(TreeWidth), .padding = Reverie::Padding::All(1.0f), .style = style });
			DrawFolderTree(_gui, RootPath, "Asset");
		}
		DrawGrid(_gui);
	}

	void AssetBrowserPanel::DrawFolderTree(Reverie::Context& _gui, const std::filesystem::path& _path, std::string_view _name)
	{
		const Folder& folder = GetFolder(_path);
		const Reverie::TreeScope node(_gui, _name, { .selected = _path == currentPath, .leaf = folder.folders.empty(), .defaultOpen = _path == RootPath });
		if (node.IsClicked())
		{
			currentPath = _path;
		}
		if (node)
		{
			for (const Entry& child : folder.folders)
			{
				DrawFolderTree(_gui, child.path, child.name);
			}
		}
	}

	void AssetBrowserPanel::DrawGrid(Reverie::Context& _gui)
	{
		hasLoadedThumbnail = false;

		const Folder& folder = GetFolder(currentPath);
		const int folderCount = static_cast<int>(folder.folders.size());
		const int count = folderCount + static_cast<int>(folder.files.size());

		const Reverie::Theme& theme = _gui.GetTheme();
		const float rowHeight = GetCellHeight(_gui) + CellGap;

		const std::string listName = "Files/" + ToUtf8(currentPath);   // 폴더마다 스크롤한 곳을 따로 기억한다
		const Reverie::WidgetId listId = _gui.GetId(listName);

		// 목록은 폴더를 바꾸면 새로 생겨서 첫 프레임의 크기를 모른다. 늘 있는 바깥 상자의 크기를 쓴다
		const Reverie::WidgetId areaId = _gui.GetId("FileArea");
		const Reverie::Rect area = _gui.GetLayoutRect(areaId).value_or(Reverie::LayoutRect{}).rect;
		const Reverie::BoxScope areaBox(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow(), .style = { .clip = true } }, areaId);

		const float width = area.w - CellGap - theme.scrollbarWidth;
		const int columns = std::max(1, static_cast<int>(width / (CellWidth + CellGap)));
		const int rows = (count + columns - 1) / columns;

		// 보이는 줄만 만들고 나머지는 빈칸으로 자리만 잡는다
		const float maxScroll = std::max(0.0f, static_cast<float>(rows) * rowHeight + CellGap - area.h);
		const float scroll = std::min(_gui.GetScroll(listId), maxScroll);
		const int first = std::clamp(static_cast<int>(scroll / rowHeight), 0, rows);
		const int end = std::min(rows, first + static_cast<int>(std::ceil(area.h / rowHeight)) + 1);

		const Reverie::ScrollScope list(_gui, listName, { .padding = { CellGap, CellGap, 0.0f, 0.0f }, .style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding } });
		const auto addSpace = [&](int _rows)
			{
				const Reverie::BoxScope space(_gui, { .height = Reverie::Size::Fixed(static_cast<float>(_rows) * rowHeight) });
			};

		addSpace(first);
		for (int row = first; row < end; ++row)
		{
			const Reverie::BoxScope line(_gui, { .height = Reverie::Size::Fixed(rowHeight), .gap = CellGap });
			for (int i = row * columns; i < std::min(count, (row + 1) * columns); ++i)
			{
				const bool isFolder = i < folderCount;
				DrawEntry(_gui, isFolder ? folder.folders[i] : folder.files[i - folderCount], isFolder);
			}
		}
		addSpace(rows - end);
	}

	void AssetBrowserPanel::DrawEntry(Reverie::Context& _gui, const Entry& _entry, bool _isFolder)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::WidgetId id = _gui.GetId(_entry.name);
		const Reverie::ButtonState state = _gui.ButtonBehavior(id);
		{
			const Reverie::BoxScope cell(_gui,
				{
					.width = Reverie::Size::Fixed(CellWidth),
					.height = Reverie::Size::Fixed(GetCellHeight(_gui)),
					.direction = Reverie::Direction::Column,
					.padding = Reverie::Padding::All(CellPadding),
					.style = { .background = state.hovered || state.held ? theme.rowHovered : Reverie::Transparent, .rounding = theme.rowRounding, .clip = true },
				}, id);
			{
				const Reverie::BoxScope frame(_gui, { .width = Reverie::Size::Fixed(ThumbnailSize), .height = Reverie::Size::Fixed(ThumbnailSize), .alignX = Reverie::Align::Center, .alignY = Reverie::Align::Center });
				if (const Texture2D* thumbnail = GetThumbnail(_entry, _isFolder))
				{
					// 원본의 비율을 지킨다
					const float width = static_cast<float>(thumbnail->GetWidth());
					const float height = static_cast<float>(thumbnail->GetHeight());
					const float scale = ThumbnailSize / std::max({ width, height, 1.0f });
					Reverie::Image(_gui, thumbnail->GetDefaultSRV()->GetGuiTextureId(),
						Reverie::Size::Fixed(std::max(1.0f, std::round(width * scale))), Reverie::Size::Fixed(std::max(1.0f, std::round(height * scale))));
				}
			}
			Reverie::TextWrapped(_gui, _entry.name);
		}
		Reverie::Tooltip(_gui, _entry.name);

		if (_entry.handle.IsValid())
		{
			Reverie::DragSource(_gui, AssetDrag{ _entry.handle, _entry.type }, _entry.name);
		}
		if (_isFolder && state.clicked && _gui.GetInput().mouseClickCount == 2)
		{
			currentPath = _entry.path;
		}
	}

	const AssetBrowserPanel::Folder& AssetBrowserPanel::GetFolder(const std::filesystem::path& _path)
	{
		const auto [found, isNew] = folders.try_emplace(_path);
		Folder& folder = found->second;
		if (!isNew) return folder;

		std::error_code error;
		for (std::filesystem::directory_iterator it(_path, error), last; !error && it != last; it.increment(error))
		{
			Entry entry = { ToUtf8(it->path().filename()), it->path() };
			std::error_code ignored;
			if (it->is_directory(ignored))
			{
				folder.folders.push_back(std::move(entry));
				continue;
			}
			if (entry.path.extension() == ".ddmeta") continue;   // 에셋마다 하나씩 있는 엔진의 파일

			entry.type = AssetManager::GetAssetTypeFromPath(entry.path);
			if (entry.type != AssetType::None)
			{
				entry.handle = AssetManager::GetAssetHandleByPath(entry.path);
			}
			folder.files.push_back(std::move(entry));
		}
		std::ranges::sort(folder.folders, {}, &Entry::name);
		std::ranges::sort(folder.files, {}, &Entry::name);
		return folder;
	}

	Texture2D* AssetBrowserPanel::GetThumbnail(const Entry& _entry, bool _isFolder)
	{
		if (_isFolder)
		{
			return AssetManager::GetAssetByPath<Texture2D>("Resource/DirectoryIcon.png");
		}

		Texture2D* icon = AssetManager::GetAssetByPath<Texture2D>("Resource/FileIcon.png");
		if (_entry.type != AssetType::Texture2D || !_entry.handle.IsValid()) return icon;

		const auto found = thumbnails.find(_entry.path);
		if (found != thumbnails.end())
		{
			return found->second != nullptr ? found->second : icon;
		}
		// 큰 텍스처가 많은 폴더를 열어도 멈추지 않도록 한 프레임에 하나씩 읽는다
		if (hasLoadedThumbnail) return icon;
		hasLoadedThumbnail = true;
		Texture2D* texture = AssetManager::GetAsset<Texture2D>(_entry.handle);
		thumbnails.emplace(_entry.path, texture);
		return texture != nullptr ? texture : icon;
	}
}
