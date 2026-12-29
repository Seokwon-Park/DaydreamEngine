#include "FileDialog.h"

#include <cmath>

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 DialogWidth = 760.0f;
		constexpr Float32 DialogHeight = 520.0f;
		constexpr Float32 PlacesWidth = 120.0f;
		constexpr Float32 DateWidth = 140.0f;
		constexpr Float32 SizeWidth = 70.0f;
		constexpr Float32 FilterWidth = 200.0f;
		constexpr Float32 IconSize = 16.0f;
		constexpr Float32 CheckInterval = 1.0f;   // 초. 다른 프로그램이 폴더를 바꿨는지 본다

		constexpr Reverie::Color ErrorColor = Reverie::Color::FromBytes(232, 108, 98);

		std::string ToStd(StringView _text) { return std::string(ToStdView(_text)); }
		StringView FromStd(const std::string& _text) { return StringView(_text.data(), static_cast<UInt32>(_text.size())); }

		Float32 GetRowHeight(const Reverie::Context& _gui)
		{
			const Reverie::Font* font = _gui.GetDefaultFont();
			return _gui.GetPixelGrid().SnapLength((font != nullptr ? font->GetHeight() : IconSize) + _gui.GetTheme().paddingY);
		}

		// "Scene (*.ddscene)"
		std::string MakeFilterName(const FileFilter& _filter)
		{
			std::string name = ToStd(_filter.name);
			for (UInt32 i = 0; i < _filter.extensions.Size(); i++)
			{
				name += (i == 0 ? " (*" : ", *") + ToStd(_filter.extensions[i]);
			}
			return _filter.extensions.IsEmpty() ? name : name + ")";
		}
	}

	void FileDialog::Show(FileDialogDesc _desc)
	{
		isOpen = true;
		isFirstFrame = true;
		desc = Move(_desc);
		if (desc.filters.IsEmpty()) desc.filters.Add({ "All Files", {} });
		filterIndex = 0;
		filterNames.Clear();
		for (const FileFilter& filter : desc.filters) filterNames.Add(MakeFilterName(filter));

		places.Clear();
		places.Add({ "Asset", FileSystem::GetAbsolutePath("Asset") });
		if (const Path home = FileSystem::GetHomeDirectory(); !home.IsEmpty()) places.Add({ "Home", home });
		for (const Path& root : FileSystem::GetRootDirectories()) places.Add({ ToStd(root.ToString()), root });

		nameText = ToStd(desc.fileName);
		folder = Path();
		items.Clear();
		if (desc.folder.IsEmpty() || !OpenFolder(desc.folder))
		{
			if (!OpenFolder(lastFolder)) OpenFolder("Asset");
		}
		error.Clear();
	}

	const FileFilter& FileDialog::GetFilter() const
	{
		return desc.filters[static_cast<UInt32>(filterIndex)];
	}

	bool FileDialog::OpenFolder(const Path& _folder)
	{
		const Path before = folder;
		folder = FileSystem::GetAbsolutePath(_folder);
		Array<DirectoryEntry> entries;
		if (!FileSystem::ReadDirectory(folder, entries))
		{
			error = folder.ToString() + (FileSystem::IsDirectory(folder) ? " can't be opened." : " doesn't exist.");
			folder = before;
			return false;
		}
		selected = Path();
		error.Clear();
		ReadItems();
		return true;
	}

	void FileDialog::ReadItems()
	{
		FileInfo info;
		FileSystem::GetFileInfo(folder, info);
		folderWriteTime = info.lastWriteTime;

		ReadFileList(folder, GetFilter(), items);
		if (desc.kind == FileDialogKind::Folder)
		{
			Array<FileListItem> folders;
			for (FileListItem& item : items)
			{
				if (item.isDirectory) folders.Add(Move(item));
			}
			items = Move(folders);
		}
		SortFileList(items, order, isDescending);
	}

	void FileDialog::RefreshIfChanged(Float32 _deltaTime)
	{
		timeUntilCheck -= _deltaTime;
		if (timeUntilCheck > 0.0f) return;
		timeUntilCheck = CheckInterval;

		FileInfo info;
		if (!FileSystem::GetFileInfo(folder, info))
		{
			// 보고 있던 폴더가 지워졌다. 남아 있는 가장 가까운 폴더로 간다
			Path parent = folder.GetParentPath();
			while (!FileSystem::IsDirectory(parent) && parent.GetParentPath() != parent) parent = parent.GetParentPath();
			OpenFolder(parent);
			return;
		}
		if (info.lastWriteTime != folderWriteTime) ReadItems();
	}

	void FileDialog::SortBy(FileOrder _order)
	{
		// 날짜와 크기는 최근 것과 큰 것을 먼저 보려고 누른다
		isDescending = order == _order ? !isDescending : _order != FileOrder::Name;
		order = _order;
		SortFileList(items, order, isDescending);
	}

	void FileDialog::Submit()
	{
		error.Clear();
		if (desc.kind == FileDialogKind::Folder)
		{
			Finish(selected.IsEmpty() ? folder : selected);
			return;
		}
		if (!selected.IsEmpty() && FileSystem::IsDirectory(selected))
		{
			OpenFolder(Path(selected));
			return;
		}
		if (const Path path = ResolveTypedPath(folder, FromStd(nameText)); !path.IsEmpty()) SubmitFile(path);
	}

	void FileDialog::SubmitFile(const Path& _path)
	{
		if (FileSystem::IsDirectory(_path))
		{
			if (OpenFolder(_path)) nameText.clear();
			return;
		}

		const Path path = desc.kind == FileDialogKind::Open && FileSystem::IsFile(_path) ? _path : AddMissingExtension(_path, GetFilter());
		if (desc.kind == FileDialogKind::Open)
		{
			if (FileSystem::IsFile(path)) Finish(path);
			else error = String(path.GetFileName()) + " doesn't exist.";
			return;
		}

		const Path parent = path.GetParentPath();
		if (!IsValidFileName(path.GetFileName())) error = String(path.GetFileName()) + " can't be used as a file name.";
		else if (!FileSystem::IsDirectory(parent)) error = parent.ToString() + " doesn't exist.";
		else if (FileSystem::IsDirectory(path)) error = String(path.GetFileName()) + " is a folder.";
		else if (!FileSystem::IsExist(path)) Finish(path);
		else
		{
			dialogs.Show({ .title = "Replace File", .message = String(path.GetFileName()) + " already exists. Replace it?", .buttons =
			{
				{ "Replace", Reverie::ModalKey::Enter, [this, path]() { Finish(path); } },
				{ "Cancel", Reverie::ModalKey::Escape },
			} });
		}
	}

	void FileDialog::Finish(const Path& _path)
	{
		const Path workingFolder = FileSystem::GetAbsolutePath(".");
		lastFolder = MakeRelativeIfInside(desc.kind == FileDialogKind::Folder ? _path : _path.GetParentPath(), workingFolder);
		isOpen = false;
		const Function<void(const Path&)> action = Move(desc.action);
		if (action) action(MakeRelativeIfInside(_path, workingFolder));   // 여기서 다시 Show를 불러도 된다
	}

	void FileDialog::Draw(Reverie::Context& _gui)
	{
		if (!isOpen) return;
		RefreshIfChanged(_gui.GetDeltaTime());

		_gui.OpenModal(_gui.GetId("FileDialog"));   // 이미 떠 있으면 아무 일도 없다
		const Reverie::ModalScope modal(_gui, "FileDialog",
		{
			.title = ToStdView(desc.title),
			.minWidth = DialogWidth, .maxWidth = DialogWidth, .minHeight = DialogHeight, .maxHeight = DialogHeight,
		});
		if (!modal) return;

		if (isFirstFrame && desc.kind != FileDialogKind::Folder) _gui.SetFocus(_gui.GetId("File Name"));
		isFirstFrame = false;

		bool isSubmitted = false;
		const Path folderBefore = folder;
		DrawPathRow(_gui);
		{
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
			DrawPlaces(_gui);
			DrawList(_gui);
		}
		if (desc.kind != FileDialogKind::Folder)
		{
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
			if (Reverie::InputText(_gui, "File Name", nameText).changed)
			{
				selected = Path();
				error.Clear();
			}
			if (Reverie::Combo(_gui, "##Filter", filterIndex, static_cast<int>(filterNames.Size()),
				[this](int _index) -> std::string_view { return filterNames[static_cast<UInt32>(_index)]; }, { .width = Reverie::Size::Fixed(FilterWidth) }))
			{
				selected = Path();
				ReadItems();
			}
		}
		{
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap, .alignY = Reverie::Align::Center });
			{
				const Reverie::BoxScope message(_gui, { .width = Reverie::Size::Grow(), .style = { .clip = true } });
				Reverie::TextWrapped(_gui, ToStdView(error), ErrorColor);
			}
			const char* label = desc.kind == FileDialogKind::Open ? "Open" : desc.kind == FileDialogKind::Save ? "Save" : "Choose";
			isSubmitted = Reverie::ModalButton(_gui, label, Reverie::ModalKey::Enter);
			if (Reverie::ModalButton(_gui, "Cancel", Reverie::ModalKey::Escape)) isOpen = false;
		}
		DrawNewFolder(_gui);

		// 경로 칸에서 친 Enter는 그 폴더로 가는 데 썼다
		if (isOpen && isSubmitted && !isPathSubmitted && folder == folderBefore)
		{
			Submit();
			// Enter를 치면 편집이 끝난다. 아직 끝나지 않았으면 이름을 이어서 쓸 수 있게 한다
			if (isOpen && desc.kind != FileDialogKind::Folder) _gui.SetFocus(_gui.GetId("File Name"));
		}
		if (!isOpen) modal.Close();
	}

	void FileDialog::DrawPathRow(Reverie::Context& _gui)
	{
		isPathSubmitted = false;
		const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
		if (Reverie::Button(_gui, "Up")) OpenFolder(folder.GetParentPath());

		if (!_gui.IsEditing(_gui.GetId("##Path"))) pathText = ToStd(folder.ToString());
		if (Reverie::InputText(_gui, "##Path", pathText).submitted)
		{
			isPathSubmitted = true;
			if (const Path path = ResolveTypedPath(folder, FromStd(pathText)); !path.IsEmpty())
			{
				// 파일의 경로를 붙여 넣었으면 그 파일을 고른 것이다
				if (desc.kind != FileDialogKind::Folder && FileSystem::IsFile(path)) SubmitFile(path);
				else if (!OpenFolder(path)) _gui.SetFocus(_gui.GetId("##Path"));   // 친 글자를 남겨 고칠 수 있게 한다
			}
		}

		if (Reverie::Button(_gui, "New Folder"))
		{
			newFolderName = "New Folder";
			for (UInt32 i = 2; FileSystem::IsExist(folder / Path(FromStd(newFolderName))); i++) newFolderName = "New Folder " + std::to_string(i);
			newFolderError.Clear();
			newFolderIsNew = true;
			_gui.OpenModal(_gui.GetId("NewFolder"));
		}
	}

	void FileDialog::DrawPlaces(Reverie::Context& _gui)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::ScrollScope list(_gui, "Places",
		{
			.width = Reverie::Size::Fixed(PlacesWidth),
			.padding = Reverie::Padding::All(1.0f),
			.style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding },
		});
		for (const Place& place : places)
		{
			if (Reverie::Selectable(_gui, place.name, place.path == folder)) OpenFolder(place.path);
		}
	}

	void FileDialog::DrawListHeader(Reverie::Context& _gui, bool _hasScrollbar)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const auto addColumn = [&](const char* _name, FileOrder _order, Reverie::Size _width, Reverie::Align _align)
			{
				const Reverie::WidgetId id = _gui.GetId(_name);
				const Reverie::ButtonState state = _gui.ControlBehavior(id);
				if (state.clicked) SortBy(_order);
				const Reverie::BoxScope column(_gui,
				{
					.width = _width,
					.height = Reverie::Size::Grow(),
					.padding = Reverie::Padding::Symmetric(theme.paddingX, 0.0f),
					.gap = theme.gap,
					.alignX = _align,
					.alignY = Reverie::Align::Center,
					.style = { .background = state.hovered || state.held ? theme.rowHovered : Reverie::Transparent, .clip = true },
				}, id);
				Reverie::Text(_gui, _name);
				if (order == _order) Reverie::Text(_gui, isDescending ? "\u25BC" : "\u25B2", theme.textDim);
			};

		const Reverie::BoxScope header(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Fixed(GetRowHeight(_gui)), .style = { .background = theme.header } });
		addColumn("Name", FileOrder::Name, Reverie::Size::Grow(), Reverie::Align::Start);
		addColumn("Date", FileOrder::Date, Reverie::Size::Fixed(DateWidth), Reverie::Align::Start);
		addColumn("Size", FileOrder::Size, Reverie::Size::Fixed(SizeWidth), Reverie::Align::End);
		// 스크롤바가 생기면 그만큼 비워서 줄과 칸을 맞춘다
		const Reverie::BoxScope space(_gui, { .width = Reverie::Size::Fixed(_hasScrollbar ? theme.scrollbarWidth : 0.0f) });
	}

	void FileDialog::DrawList(Reverie::Context& _gui)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::BoxScope frame(_gui,
		{
			.width = Reverie::Size::Grow(),
			.height = Reverie::Size::Grow(),
			.direction = Reverie::Direction::Column,
			.padding = Reverie::Padding::All(theme.borderThickness),
			.style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding, .clip = true },
		});

		const Float32 rowHeight = GetRowHeight(_gui);
		const std::string listName = "Files/" + ToStd(folder.ToString());   // 폴더마다 스크롤한 곳을 따로 기억한다
		const Reverie::WidgetId listId = _gui.GetId(listName);
		const Reverie::WidgetId areaId = _gui.GetId("FileArea");   // 목록은 폴더마다 새로 생기므로, 크기는 늘 있는 바깥 상자에서 얻는다
		const Float32 areaHeight = _gui.GetLayoutRect(areaId).value_or(Reverie::LayoutRect{}).rect.h;
		const int count = static_cast<int>(items.Size());
		const Float32 maxScroll = Math::Max(0.0f, static_cast<Float32>(count) * rowHeight - areaHeight);
		DrawListHeader(_gui, maxScroll > 0.0f);
		const Reverie::BoxScope area(_gui, { .width = Reverie::Size::Grow(), .height = Reverie::Size::Grow(), .style = { .clip = true } }, areaId);

		// 파일이 많아도 느려지지 않게 보이는 줄만 만들고 나머지는 빈칸으로 둔다. 방향키로 넘어갈 수 있게 위아래로 한 줄씩 더 만든다
		const Float32 scroll = Math::Min(_gui.GetScroll(listId), maxScroll);
		const int firstVisible = Math::Clamp(static_cast<int>(scroll / rowHeight), 0, count);
		const int first = Math::Max(0, firstVisible - 1);
		const int end = Math::Min(count, firstVisible + static_cast<int>(std::ceil(areaHeight / rowHeight)) + 2);

		const FileListItem* activated = nullptr;
		{
			const Reverie::ScrollScope list(_gui, listName);
			const auto addSpace = [&](int _rows)
				{
					const Reverie::BoxScope space(_gui, { .height = Reverie::Size::Fixed(static_cast<Float32>(_rows) * rowHeight) });
				};
			addSpace(first);
			for (int i = first; i < end; i++)
			{
				const FileListItem& item = items[static_cast<UInt32>(i)];
				if (DrawItem(_gui, item, rowHeight)) activated = &item;
			}
			addSpace(count - end);
		}
		if (activated == nullptr) return;

		const FileListItem item = *activated;   // 폴더를 열면 items가 바뀐다
		if (item.isDirectory) OpenFolder(item.path);
		else SubmitFile(item.path);
	}

	bool FileDialog::DrawItem(Reverie::Context& _gui, const FileListItem& _item, Float32 _height)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const std::string name = ToStd(_item.path.GetFileName());
		const bool isSelected = _item.path == selected;
		const Reverie::WidgetId id = _gui.GetId(name);
		const Reverie::ButtonState state = _gui.ControlBehavior(id, { .row = true, .selected = isSelected });
		if ((state.clicked || state.focused) && !isSelected)   // 방향키로 옮겨 간 줄도 고른다
		{
			selected = _item.path;
			error.Clear();
			if (!_item.isDirectory) nameText = name;
		}

		const Reverie::BoxScope row(_gui,
		{
			.width = Reverie::Size::Grow(),
			.height = Reverie::Size::Fixed(_height),
			.style = { .background = isSelected ? theme.selection : state.hovered || state.held ? theme.rowHovered : Reverie::Transparent, .rounding = theme.rowRounding, .clip = true },
		}, id);
		const auto addColumn = [&](Reverie::Size _width, Reverie::Align _align, const auto& _draw)
			{
				const Reverie::BoxScope column(_gui,
				{
					.width = _width,
					.height = Reverie::Size::Grow(),
					.padding = Reverie::Padding::Symmetric(theme.paddingX, 0.0f),
					.gap = theme.gap,
					.alignX = _align,
					.alignY = Reverie::Align::Center,
					.style = { .clip = true },
				});
				_draw();
			};
		addColumn(Reverie::Size::Grow(), Reverie::Align::Start, [&]()
			{
				// 파일은 아이콘 자리를 비워 둔다. 그림이 이 크기에서는 알아볼 수 없다
				Texture2D* icon = _item.isDirectory ? assetManager.GetAssetByPath<Texture2D>("Resource/DirectoryIcon.png") : nullptr;
				Reverie::Image(_gui, icon != nullptr ? icon->GetDefaultSRV()->GetGuiTextureId() : Reverie::InvalidTexture, Reverie::Size::Fixed(IconSize), Reverie::Size::Fixed(IconSize));
				Reverie::Text(_gui, name);
			});
		addColumn(Reverie::Size::Fixed(DateWidth), Reverie::Align::Start, [&]() { Reverie::Text(_gui, ToStdView(FormatFileTime(_item.lastWriteTime)), theme.textDim); });
		addColumn(Reverie::Size::Fixed(SizeWidth), Reverie::Align::End, [&]()
			{
				if (!_item.isDirectory) Reverie::Text(_gui, ToStdView(FormatFileSize(_item.size)), theme.textDim);
			});

		return state.activated || (state.clicked && _gui.GetInput().mouseClickCount == 2);
	}

	void FileDialog::DrawNewFolder(Reverie::Context& _gui)
	{
		const bool isNew = newFolderIsNew;
		newFolderIsNew = false;
		const Reverie::ModalScope modal(_gui, "NewFolder", { .title = "New Folder" });
		if (!modal) return;

		if (isNew) _gui.SetFocus(_gui.GetId("Name"));
		if (Reverie::InputText(_gui, "Name", newFolderName).changed) newFolderError.Clear();
		if (!newFolderError.IsEmpty()) Reverie::TextWrapped(_gui, ToStdView(newFolderError), ErrorColor);

		const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
		Reverie::Spacer(_gui);
		if (Reverie::ModalButton(_gui, "Create", Reverie::ModalKey::Enter))
		{
			const String name = FromStd(newFolderName).Trim();
			const Path path = folder / Path(name);
			if (!IsValidFileName(name)) newFolderError = "This name can't be used for a folder.";
			else if (FileSystem::IsExist(path)) newFolderError = name + " already exists.";
			else if (!FileSystem::MakeDirectory(path)) newFolderError = "The folder can't be created here.";
			else
			{
				OpenFolder(path);   // 만든 폴더에 바로 넣을 수 있게 들어간다
				modal.Close();
			}
			if (!newFolderError.IsEmpty()) _gui.SetFocus(_gui.GetId("Name"));
		}
		if (Reverie::ModalButton(_gui, "Cancel", Reverie::ModalKey::Escape)) modal.Close();
	}
}
