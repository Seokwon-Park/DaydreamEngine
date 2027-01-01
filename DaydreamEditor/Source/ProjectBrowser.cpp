#include "ProjectBrowser.h"

#include "EditorIcons.h"
#include "NewProject.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 PagePadding = 16.0f;
		constexpr Float32 PageGap = 12.0f;
		constexpr Float32 IconSize = 16.0f;
		constexpr Float32 NewProjectWidth = 520.0f;
		constexpr Reverie::Color ErrorColor = Reverie::Color::FromBytes(232, 108, 98);
		const FileFilter ProjectFilter = { "Project", { ".ddproj" } };

		constexpr Reverie::TableColumn ListColumns[] =
		{
			{ .name = "Name", .width = Reverie::Size::Fixed(240.0f) },
			{ .name = "Folder" },
		};

		std::string ToStd(StringView _text) { return std::string(ToStdView(_text)); }
		StringView FromStd(const std::string& _text) { return StringView(_text.data(), static_cast<UInt32>(_text.size())); }

		RecentProjects LoadOrWarn()
		{
			RecentProjects projects;
			String error;
			const Path file = GetRecentProjectsPath();
			if (!file.IsEmpty() && !LoadRecentProjects(file, projects, error)) DAYDREAM_WARN("The list of recent projects starts empty. {0}", error);
			return projects;
		}

		void SaveOrWarn(const RecentProjects& _projects)
		{
			String error;
			const Path file = GetRecentProjectsPath();
			if (!file.IsEmpty() && !SaveRecentProjects(file, _projects, error)) DAYDREAM_WARN("Could not save the list of recent projects. {0}", error);
		}
	}

	void RememberProject(const Path& _folder)
	{
		// 그 사이에 다른 에디터가 고쳤을 수 있으므로 다시 읽어서 더한다
		RecentProjects projects = LoadOrWarn();
		projects.Add(_folder);
		SaveOrWarn(projects);
	}

	ProjectBrowser::ProjectBrowser(DaydreamWindow& _window, Reverie::Context& _gui, OpenFn _open)
		: gui(_gui), open(Move(_open)), titleBar(_window, _gui)
	{
		LoadList();
		if (recentProjects.newProjectFolder.IsEmpty())
		{
			const Path home = FileSystem::GetHomeDirectory();
			if (!home.IsEmpty()) recentProjects.newProjectFolder = home / "Daydream Projects";
		}
		if (!items.IsEmpty())
		{
			selected = items[0].folder;
			fileDialog.SetLastFolder(selected.GetParentPath());
		}
		else fileDialog.SetLastFolder(FileSystem::GetHomeDirectory());
	}

	void ProjectBrowser::LoadList()
	{
		recentProjects = LoadOrWarn();
		ReadItems();
	}

	void ProjectBrowser::SaveList()
	{
		SaveOrWarn(recentProjects);
		ReadItems();
	}

	void ProjectBrowser::ReadItems()
	{
		items.Clear();
		for (const Path& folder : recentProjects.folders)
		{
			Project project;
			String error;
			Item item = { .folder = folder, .name = folder.GetFileName() };
			if (OpenProject(folder, project, error))
			{
				item.name = project.name;
				item.isFound = true;
			}
			items.Add(Move(item));
		}
	}

	void ProjectBrowser::Open(const Path& _path)
	{
		String error;
		if (open(_path, error)) isDone = true;
		else
		{
			dialogs.ShowError("Could not open the project", error);
			ReadItems();   // 그 사이에 지워졌으면 목록에도 보인다
		}
	}

	void ProjectBrowser::Remove(const Path& _folder)
	{
		const UInt32 index = recentProjects.folders.Find(_folder);
		if (index == Array<Path>::InvalidIndex) return;

		recentProjects.Remove(Path(_folder));
		const UInt32 count = recentProjects.folders.Size();
		selected = count == 0 ? Path() : recentProjects.folders[Math::Min(index, count - 1)];   // 이어서 지울 수 있게 다음 것을 고른다
		SaveList();
	}

	void ProjectBrowser::ChooseProjectToOpen()
	{
		fileDialog.Show({ .kind = FileDialogKind::Open, .title = "Open Project", .filters = { ProjectFilter },
			.action = [this](const Path& _path) { Open(_path); } });
	}

	void ProjectBrowser::Update()
	{
		gui.BeginLayout("ProjectBrowser", gui.GetDisplayRect(), { .direction = Reverie::Direction::Column, .style = { .background = gui.GetTheme().background } });
		titleBar.Draw(gui, [] {}, "");
		{
			const Reverie::BoxScope page(gui,
			{
				.width = Reverie::Size::Grow(),
				.height = Reverie::Size::Grow(),
				.direction = Reverie::Direction::Column,
				.padding = Reverie::Padding::All(PagePadding),
				.gap = PageGap,
			});
			Reverie::Text(gui, "Projects");
			if (items.IsEmpty()) Reverie::TextWrapped(gui, "There are no recent projects. Make a new one, or open a .ddproj file.", gui.GetTheme().textDim);
			DrawList();
			DrawButtons();
		}
		gui.EndLayout();

		DrawNewProject();
		fileDialog.Draw(gui);
		dialogs.Draw(gui);
	}

	void ProjectBrowser::DrawList()
	{
		const Reverie::Theme& theme = gui.GetTheme();
		Path activated;
		{
			const Reverie::TableScope table(gui, "RecentProjects", ListColumns, { .style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding } });
			const int count = static_cast<int>(items.Size());
			const UInt32 found = recentProjects.folders.Find(selected);
			const int selectedRow = found == Array<Path>::InvalidIndex ? -1 : static_cast<int>(found);
			for (const int i : Reverie::ListRows(gui, count, { .selected = selectedRow }))
			{
				const Item& item = items[static_cast<UInt32>(i)];
				Reverie::TableRowScope row(table, ToStdView(item.folder.ToString()), { .selected = i == selectedRow });
				if (row.IsClicked()) selected = item.folder;
				if (row.IsActivated()) activated = item.folder;

				const Reverie::Color color = item.isFound ? theme.text : theme.textDim;
				row.NextColumn();
				DrawIcon(gui, EditorIcon::Folder, IconSize, theme.textDim);
				Reverie::Text(gui, ToStdView(item.isFound ? item.name : item.name + " (not found)"), color);
				row.NextColumn();
				Reverie::Text(gui, ToStdView(item.folder.ToString()), theme.textDim);
			}
		}
		if (!activated.IsEmpty()) Open(activated);   // 목록이 바뀌므로 다 그린 뒤에 연다
	}

	void ProjectBrowser::DrawButtons()
	{
		const Reverie::BoxScope row(gui, { .width = Reverie::Size::Grow(), .gap = gui.GetTheme().gap });
		if (Reverie::Button(gui, "New Project")) ShowNewProject();
		if (Reverie::Button(gui, "Open Other...")) ChooseProjectToOpen();
		Reverie::Spacer(gui);
		if (selected.IsEmpty()) return;

		const Path folder = selected;
		const bool isRemoved = Reverie::Button(gui, "Remove from List");
		Reverie::Tooltip(gui, "The files of the project stay.");
		if (Reverie::Button(gui, "Open")) Open(folder);
		else if (isRemoved) Remove(folder);
	}

	void ProjectBrowser::ShowNewProject()
	{
		const Path& location = recentProjects.newProjectFolder;
		newName = "New Project";
		for (UInt32 i = 2; FileSystem::IsExist(location / Path(FromStd(newName))); i++) newName = ToStd("New Project " + ToString(i));
		newLocation = ToStd(location.ToString());
		newError.Clear();
		isNewProjectFirstFrame = true;
	}

	void ProjectBrowser::DrawNewProject()
	{
		const bool isFirstFrame = isNewProjectFirstFrame;
		if (isFirstFrame) gui.OpenModal(gui.GetId("NewProject"));   // 버튼은 레이아웃 안에 있어서 ID의 범위가 다르다. 그리는 곳에서 연다
		const Reverie::ModalScope modal(gui, "NewProject", { .title = "New Project", .minWidth = NewProjectWidth, .maxWidth = NewProjectWidth });
		if (!modal) return;
		isNewProjectFirstFrame = false;

		if (isFirstFrame) gui.SetFocus(gui.GetId("Name"));
		if (Reverie::InputText(gui, "Name", newName).changed) newError.Clear();
		{
			const Reverie::BoxScope row(gui, { .width = Reverie::Size::Grow(), .gap = gui.GetTheme().gap });
			if (Reverie::InputText(gui, "Location", newLocation).changed) newError.Clear();
			if (Reverie::Button(gui, "Browse..."))
			{
				fileDialog.Show({ .kind = FileDialogKind::Folder, .title = "Location of the Project", .folder = Path(FromStd(newLocation)),
					.action = [this](const Path& _path)
					{
						newLocation = ToStd(FileSystem::GetAbsolutePath(_path).ToString());
						newError.Clear();
					} });
			}
		}
		if (!newError.IsEmpty()) Reverie::TextWrapped(gui, ToStdView(newError), ErrorColor);

		const Reverie::BoxScope row(gui, { .width = Reverie::Size::Grow(), .gap = gui.GetTheme().gap });
		Reverie::Spacer(gui);
		if (Reverie::ModalButton(gui, "Create", Reverie::ModalKey::Enter))
		{
			Create();
			if (newError.IsEmpty()) modal.Close();
		}
		if (Reverie::ModalButton(gui, "Cancel", Reverie::ModalKey::Escape)) modal.Close();
	}

	void ProjectBrowser::Create()
	{
		newError.Clear();
		const Path location = ResolveTypedPath(FileSystem::GetHomeDirectory(), FromStd(newLocation));
		const String name = FromStd(newName).Trim();
		Project project;
		if (!CreateProject(location, name, project, newError)) return;

		DAYDREAM_INFO("Created {0}", project.folder.ToString());
		recentProjects.newProjectFolder = location;
		recentProjects.Add(project.folder);   // 여는 데 실패해도 목록에서 다시 열 수 있다
		selected = project.folder;
		SaveList();
		Open(project.folder);
	}
}
