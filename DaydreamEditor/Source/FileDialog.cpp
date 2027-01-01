#include "FileDialog.h"

#include "EditorIcons.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 DialogWidth = 760.0f;
		constexpr Float32 DialogHeight = 520.0f;
		constexpr Float32 PlacesWidth = 120.0f;
		constexpr Float32 FilterWidth = 200.0f;
		constexpr Float32 IconSize = 16.0f;
		constexpr Float32 CheckInterval = 1.0f;   // 초. 다른 프로그램이 폴더를 바꿨는지 본다

		// FileOrder와 순서가 같다. 날짜와 크기는 최근 것과 큰 것을 먼저 보려고 누른다
		constexpr Reverie::TableColumn ListColumns[] =
		{
			{ .name = "Name" },
			{ .name = "Date", .width = Reverie::Size::Fixed(140.0f), .descendingFirst = true },
			{ .name = "Size", .width = Reverie::Size::Fixed(70.0f), .align = Reverie::Align::End, .descendingFirst = true },
		};
		constexpr Reverie::Color ErrorColor = Reverie::Color::FromBytes(232, 108, 98);

		std::string ToStd(StringView _text) { return std::string(ToStdView(_text)); }
		StringView FromStd(const std::string& _text) { return StringView(_text.data(), static_cast<UInt32>(_text.size())); }

		// "Scene (*.ddscene)"
		String MakeFilterName(const FileFilter& _filter)
		{
			String name = _filter.name;
			for (UInt32 i = 0; i < _filter.extensions.Size(); i++)
			{
				name += (i == 0 ? " (*" : ", *") + _filter.extensions[i];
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
		if (FileSystem::IsDirectory("Asset")) places.Add({ "Asset", FileSystem::GetAbsolutePath("Asset") });   // 프로젝트를 열기 전에는 없다
		if (const Path home = FileSystem::GetHomeDirectory(); !home.IsEmpty()) places.Add({ "Home", home });
		for (const Path& root : FileSystem::GetRootDirectories()) places.Add({ root.ToString(), root });

		nameText = ToStd(desc.fileName);
		folder = Path();
		items.Clear();
		if (desc.folder.IsEmpty() || !OpenFolder(desc.folder))
		{
			if (!OpenFolder(lastFolder) && !OpenFolder("Asset")) OpenFolder(FileSystem::GetHomeDirectory());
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
		SortFileList(items, GetOrder(), IsOrderDescending());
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
				[this](int _index) -> std::string_view { return ToStdView(filterNames[static_cast<UInt32>(_index)]); }, { .width = Reverie::Size::Fixed(FilterWidth) }))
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
			{
				const bool hasTarget = desc.kind == FileDialogKind::Folder || !selected.IsEmpty() || !ResolveTypedPath(folder, FromStd(nameText)).IsEmpty();
				const Reverie::DisabledScope disabled(_gui, !hasTarget);
				isSubmitted = Reverie::ModalButton(_gui, label, Reverie::ModalKey::Enter);
			}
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
		{
			const Path parent = folder.GetParentPath();
			const Reverie::DisabledScope disabled(_gui, parent == folder || parent.IsEmpty());   // 드라이브의 맨 위다
			if (Reverie::Button(_gui, "Up")) OpenFolder(parent);
		}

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
			for (UInt32 i = 2; FileSystem::IsExist(folder / Path(FromStd(newFolderName))); i++) newFolderName = ToStd("New Folder " + ToString(i));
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
			if (Reverie::Selectable(_gui, ToStdView(place.name), place.path == folder)) OpenFolder(place.path);
		}
	}

	void FileDialog::DrawList(Reverie::Context& _gui)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const String page = folder.ToString();   // 폴더마다 스크롤한 곳을 따로 기억한다
		const Reverie::TableScope table(_gui, "Files", ListColumns,
		{
			.style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding },
			.sort = &sort,
			.page = ToStdView(page),
		});
		if (table.IsSortChanged()) SortFileList(items, GetOrder(), IsOrderDescending());

		const int count = static_cast<int>(items.Size());
		int selectedRow = -1;
		for (int i = 0; i < count && selectedRow < 0; i++)
		{
			if (items[static_cast<UInt32>(i)].path == selected) selectedRow = i;
		}

		const FileListItem* activated = nullptr;
		for (const int i : Reverie::ListRows(_gui, count, { .selected = selectedRow }))
		{
			const FileListItem& item = items[static_cast<UInt32>(i)];
			if (DrawItem(_gui, table, item)) activated = &item;
		}
		if (activated == nullptr) return;

		const FileListItem item = *activated;   // 폴더를 열면 items가 바뀐다
		if (item.isDirectory) OpenFolder(item.path);
		else SubmitFile(item.path);
	}

	bool FileDialog::DrawItem(Reverie::Context& _gui, const Reverie::TableScope& _table, const FileListItem& _item)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		const String name = _item.path.GetFileName();
		const bool isSelected = _item.path == selected;
		Reverie::TableRowScope row(_table, ToStdView(name), { .selected = isSelected });
		if (row.IsClicked() && !isSelected)
		{
			selected = _item.path;
			error.Clear();
			if (!_item.isDirectory) nameText = ToStd(name);
		}

		row.NextColumn();
		DrawIcon(_gui, _item.isDirectory ? EditorIcon::Folder : GetAssetIcon(GetAssetTypeFromPath(_item.path)), IconSize, theme.textDim);
		Reverie::Text(_gui, ToStdView(name));
		row.NextColumn();
		Reverie::Text(_gui, ToStdView(FormatFileTime(_item.lastWriteTime)), theme.textDim);
		row.NextColumn();
		if (!_item.isDirectory) Reverie::Text(_gui, ToStdView(FormatFileSize(_item.size)), theme.textDim);
		return row.IsActivated();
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
		const String name = FromStd(newFolderName).Trim();
		bool isCreated = false;
		{
			const Reverie::DisabledScope disabled(_gui, name.IsEmpty());
			isCreated = Reverie::ModalButton(_gui, "Create", Reverie::ModalKey::Enter);
		}
		if (isCreated)
		{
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
