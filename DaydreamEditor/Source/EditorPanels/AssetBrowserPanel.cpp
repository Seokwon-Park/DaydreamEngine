#include "AssetBrowserPanel.h"

#include <cmath>
#include <string_view>

#include "../EditorIcons.h"
#include "DreamTL/Algorithm.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		const Path RootPath = "Asset";
		constexpr Float32 RefreshSeconds = 1.0f;

		constexpr Float32 TreeWidth = 200.0f;
		constexpr Float32 ThumbnailSize = 80.0f;
		constexpr Float32 IconSize = 48.0f;   // 미리 보기가 없는 폴더와 파일

		// 칸은 카드 한 장이다. 위부터 미리 보기, 종류 색의 띠, 종류와 이름이 있다
		constexpr Float32 CellGap = 8.0f;
		constexpr Float32 CellWidth = 104.0f;   // 이름이 들어갈 폭도 되므로 그림보다 넓다
		constexpr Float32 CellBorder = 1.0f;
		constexpr Float32 CellRounding = 6.0f;
		constexpr Float32 PreviewHeight = ThumbnailSize + 8.0f;
		constexpr Float32 StripHeight = 3.0f;
		constexpr Float32 StripFade = 0.75f;    // 띠는 오른쪽으로 갈수록 바탕에 섞인다. 끝에서 섞이는 비율
		constexpr Reverie::Padding LabelPadding = Reverie::Padding::Symmetric(6.0f, 4.0f);

		// 종류 한 줄, 이름 두 줄
		float GetCellHeight(const Reverie::Context& _gui)
		{
			const Reverie::Font* font = _gui.GetDefaultFont();
			return CellBorder * 2.0f + PreviewHeight + StripHeight + LabelPadding.top + LabelPadding.bottom + (font != nullptr ? font->GetHeight() : 14.0f) * 3.0f;
		}

		Reverie::Color Mix(Reverie::Color _from, Reverie::Color _to, Float32 _ratio)
		{
			const auto mix = [_ratio](UInt8 _a, UInt8 _b) { return static_cast<UInt8>(std::lround(std::lerp(static_cast<Float32>(_a), static_cast<Float32>(_b), _ratio))); };
			return Reverie::Color::FromBytes(mix(_from.R(), _to.R()), mix(_from.G(), _to.G()), mix(_from.B(), _to.B()), _from.A());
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
			folders.Clear();
			folderAge = 0.0f;
		}
		if (!FileSystem::IsDirectory(currentPath))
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

	void AssetBrowserPanel::DrawFolderTree(Reverie::Context& _gui, const Path& _path, std::string_view _name)
	{
		const Folder& folder = GetFolder(_path);
		const Reverie::TreeScope node(_gui, _name, { .selected = _path == currentPath, .leaf = folder.folders.IsEmpty(), .defaultOpen = _path == RootPath });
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
		const int folderCount = static_cast<int>(folder.folders.Size());
		const int count = folderCount + static_cast<int>(folder.files.Size());

		const Reverie::Theme& theme = _gui.GetTheme();
		const float rowHeight = _gui.GetPixelGrid().SnapLength(GetCellHeight(_gui) + CellGap);   // 화면에서 정수 픽셀이어야 줄 수를 곱해도 어긋나지 않는다

		const std::string listName = "Files/" + std::string(ToStdView(currentPath.ToString()));   // 폴더마다 스크롤한 곳을 따로 기억한다
		const Reverie::WidgetId listId = _gui.GetId(listName);

		// 목록은 폴더를 바꾸면 새로 생겨서 첫 프레임의 크기를 모른다. 늘 있는 바깥 상자의 크기를 쓴다
		const Reverie::WidgetId areaId = _gui.GetId("FileArea");
		const Reverie::Rect area = _gui.GetLayoutRect(areaId).value_or(Reverie::LayoutRect{}).rect;
		const Reverie::BoxScope areaBox(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow(), .style = { .clip = true } }, areaId);

		const float width = area.w - CellGap - theme.scrollbarWidth;
		const int columns = Math::Max(1, static_cast<int>(width / (CellWidth + CellGap)));
		const int rows = (count + columns - 1) / columns;

		// 보이는 줄만 만들고 나머지는 빈칸으로 자리만 잡는다. 키보드로 넘어갈 수 있게 위아래로 한 줄씩 더 만든다
		const float maxScroll = Math::Max(0.0f, static_cast<float>(rows) * rowHeight + CellGap - area.h);
		const float scroll = Math::Min(_gui.GetScroll(listId), maxScroll);
		const int firstVisible = Math::Clamp(static_cast<int>(scroll / rowHeight), 0, rows);
		const int first = Math::Max(0, firstVisible - 1);
		const int end = Math::Min(rows, firstVisible + static_cast<int>(std::ceil(area.h / rowHeight)) + 2);

		const Reverie::ScrollScope list(_gui, listName, { .padding = { CellGap, CellGap, 0.0f, 0.0f }, .style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding } });
		const auto addSpace = [&](int _rows)
			{
				const Reverie::BoxScope space(_gui, { .height = Reverie::Size::Fixed(static_cast<float>(_rows) * rowHeight) });
			};

		addSpace(first);
		for (int row = first; row < end; ++row)
		{
			const Reverie::BoxScope line(_gui, { .height = Reverie::Size::Fixed(rowHeight), .gap = CellGap });
			for (int i = row * columns; i < Math::Min(count, (row + 1) * columns); ++i)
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
		const Reverie::ButtonState state = _gui.ControlBehavior(id, { .row = true });
		const bool isLit = state.hovered || state.held;
		const bool isAsset = !_isFolder && _entry.type != AssetType::None;
		const Reverie::Color background = isLit ? theme.rowHovered : theme.panel;
		{
			const Reverie::BoxScope card(_gui,
				{
					.width = Reverie::Size::Fixed(CellWidth),
					.height = Reverie::Size::Fixed(GetCellHeight(_gui)),
					.direction = Reverie::Direction::Column,
					.padding = Reverie::Padding::All(CellBorder),
					.style = { .background = background, .border = isLit ? theme.textDim : theme.control, .borderThickness = CellBorder, .rounding = CellRounding, .clip = true },
				}, id);
			{
				const Reverie::BoxScope preview(_gui,
					{
						.width = Reverie::Size::Grow(),
						.height = Reverie::Size::Fixed(PreviewHeight),
						.alignX = Reverie::Align::Center,
						.alignY = Reverie::Align::Center,
					});
				_gui.SetBoxDrawing([color = theme.background](Reverie::DrawList& _draw, const Reverie::Rect& _rect)
					{
						// 카드의 모서리를 따라 위쪽만 둥글다. 아래로 더 길게 그리고 잘라 낸다
						_draw.PushClipRect(_rect);
						_draw.AddRectFilled({ _rect.x, _rect.y, _rect.w, _rect.h + CellRounding }, color, CellRounding - CellBorder);
						_draw.PopClipRect();
					});
				if (const Texture2D* thumbnail = GetThumbnail(_entry))
				{
					// 원본의 비율을 지킨다
					const float width = static_cast<float>(thumbnail->GetWidth());
					const float height = static_cast<float>(thumbnail->GetHeight());
					const float scale = ThumbnailSize / Math::Max(Math::Max(width, height), 1.0f);
					Reverie::Image(_gui, thumbnail->GetDefaultSRV()->GetGuiTextureId(),
						Reverie::Size::Fixed(Math::Max(1.0f, std::round(width * scale))), Reverie::Size::Fixed(Math::Max(1.0f, std::round(height * scale))));
				}
				else
				{
					DrawIcon(_gui, _isFolder ? EditorIcon::Folder : GetAssetIcon(_entry.type), IconSize, theme.textDim);
				}
			}
			{
				// 폴더와 에셋이 아닌 파일은 색 없이 자리만 둔다
				const Reverie::BoxScope strip(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(StripHeight) });
				const Reverie::Color from = isAsset ? GetAssetColor(_entry.type) : theme.control;
				const Reverie::Color to = isAsset ? Mix(from, background, StripFade) : theme.control;
				_gui.SetBoxDrawing([from, to](Reverie::DrawList& _draw, const Reverie::Rect& _rect)
					{
						_draw.AddRectGradient(_rect, from, to, Reverie::Direction::Row);
					});
			}
			const Reverie::BoxScope label(_gui, { .width = Reverie::Size::Grow(), .direction = Reverie::Direction::Column, .padding = LabelPadding });
			Reverie::Text(_gui, _isFolder ? "Folder" : GetAssetTypeName(_entry.type), theme.textDim);
			Reverie::TextWrapped(_gui, _entry.name);
		}
		Reverie::Tooltip(_gui, _entry.name);

		if (_entry.handle.IsValid())
		{
			Reverie::DragSource(_gui, AssetDrag{ _entry.handle, _entry.type }, _entry.name);
		}
		const bool isDoubleClicked = state.clicked && !state.activated && _gui.GetInput().mouseClickCount == 2;
		if (_isFolder && (state.activated || isDoubleClicked))
		{
			currentPath = _entry.path;
		}
		if (!_isFolder && _entry.type == AssetType::Scene && openScene && (state.activated || isDoubleClicked))
		{
			openScene(_entry.path);
		}
	}

	const AssetBrowserPanel::Folder& AssetBrowserPanel::GetFolder(const Path& _path)
	{
		UniquePtr<Folder>& found = folders[_path.ToString()];
		if (found) return *found;

		found = MakeUnique<Folder>();
		Folder& folder = *found;

		Array<DirectoryEntry> entries;
		FileSystem::ReadDirectory(_path, entries);
		for (const DirectoryEntry& item : entries)
		{
			Entry entry = { std::string(ToStdView(item.path.GetFileName())), item.path };
			if (item.isDirectory)
			{
				folder.folders.Add(Move(entry));
				continue;
			}
			if (entry.path.GetExtension() == ".ddmeta") continue;   // 에셋마다 하나씩 있는 엔진의 파일

			entry.type = GetAssetTypeFromPath(entry.path);
			if (entry.type != AssetType::None)
			{
				entry.handle = assetManager.GetAssetHandleByPath(entry.path);
			}
			folder.files.Add(Move(entry));
		}

		const auto isNameLess = [](const Entry& _a, const Entry& _b) { return _a.name < _b.name; };
		DreamTL::Sort(folder.folders.Data(), folder.folders.Data() + folder.folders.Size(), isNameLess);
		DreamTL::Sort(folder.files.Data(), folder.files.Data() + folder.files.Size(), isNameLess);
		return folder;
	}

	Texture2D* AssetBrowserPanel::GetThumbnail(const Entry& _entry)
	{
		if (_entry.type != AssetType::Texture2D || !_entry.handle.IsValid()) return nullptr;

		const auto found = thumbnails.Find(_entry.path.ToString());
		if (found != thumbnails.end())
		{
			return found->GetValue();
		}
		// 큰 텍스처가 많은 폴더를 열어도 멈추지 않도록 한 프레임에 하나씩 읽는다
		if (hasLoadedThumbnail) return nullptr;
		hasLoadedThumbnail = true;
		Texture2D* texture = assetManager.GetAsset<Texture2D>(_entry.handle);
		thumbnails.Add(_entry.path.ToString(), texture);
		return texture;
	}
}
