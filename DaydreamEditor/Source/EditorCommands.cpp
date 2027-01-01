#include "Editor.h"

#include "Base/Data/Png.h"
#include "Base/IO/FileSystem.h"

#include "Commands.h"
#include "EditorIcons.h"
#include "SceneCommands.h"

namespace Daydream
{
	void Editor::AddCommands()
	{
		commands.Add("ListCommands", [this](CommandCall& _call)
			{
				_call.result = commands.Describe();
				return true;
			})
			.ReadOnly()
			.Description("List the commands and their arguments.");

		AddFileCommands();
		AddSceneCommands(commands, workspace);
		AddAssetCommands();
		AddGizmoCommands();
		AddViewCommands();
		AddToolbar();
		AddCaptureCommands();
		commands.CheckShortcuts();
	}

	void Editor::AddFileCommands()
	{
		commands.Add("NewSceneAfterSaving", [this] { DoAfterSaving([this] { NewScene(); }); })
			.Label("New Scene")
			.Shortcut("Ctrl+N")
			.OnlyForPerson();
		commands.Add("ChooseSceneToOpen", [this] { ChooseSceneToOpen(); })
			.Label("Open Scene...")
			.Shortcut("Ctrl+O")
			.OnlyForPerson();
		commands.Add("ChooseWhereToSaveScene", [this] { ChooseWhereToSaveScene(); })
			.Label("Save Scene As...")
			.Shortcut("Ctrl+Shift+S")
			.OnlyForPerson();
		commands.Add("AllowConnections", [this](CommandCall& _call)
			{
				if (!commandServer.IsOpen()) return Listen(listenName, _call.error);
				commandServer.Close();
				return true;
			})
			.CheckedIf([this] { return commandServer.IsOpen(); })
			.OnlyForPerson();
		commands.Add("ExitAfterSaving", [this] { Exit(); })
			.Label("Exit")
			.OnlyForPerson();

		commands.Add("SaveScene", [this](CommandCall& _call)
			{
				const String& path = _call.GetString("path");
				return SaveScene(path.IsEmpty() ? scenePath : Path(path), _call.error);
			})
			.Shortcut("Ctrl+S")
			.OptionalParameter("path", ParameterType::String, "Without it the scene is saved to the file it is from.")
			.Description("Save the scene to a file, like \"Asset/Scene/Room.ddscene\". It replaces the file.");

		// 열려 있던 씬을 버리므로 패널을 그리는 동안에는 부르지 않는다
		const auto canDiscard = [this](CommandCall& _call)
			{
				if (!HasUnsavedChanges() || (_call.GetBool("discardChanges") && !_call.isShared)) return true;
				_call.error = _call.isShared ? "the scene has unsaved changes. Save it, or ask the person to discard them" : "the scene has unsaved changes. Save it or set discardChanges to true";
				return false;
			};
		commands.Add("NewScene", [this, canDiscard](CommandCall& _call)
			{
				if (!canDiscard(_call)) return false;
				NewScene();
				return true;
			})
			.OptionalParameter("discardChanges", ParameterType::Bool, "Without it the command fails if there are unsaved changes.")
			.Description("Start an empty scene. Models are black in it until there is a light, like a DirectionalLight, or a Sky.");
		commands.Add("OpenScene", [this, canDiscard](CommandCall& _call)
			{
				return canDiscard(_call) && OpenScene(_call.GetString("path"), _call.error);
			})
			.Parameter("path", ParameterType::String)
			.OptionalParameter("discardChanges", ParameterType::Bool, "Without it the command fails if there are unsaved changes.")
			.Description("Open a scene file.");
	}

	void Editor::AddAssetCommands()
	{
		commands.Add("ListAssets", [this](CommandCall& _call)
			{
				_call.result = DataValue::MakeList();
				for (const AssetType type : { AssetType::Model, AssetType::Mesh, AssetType::Material, AssetType::Texture2D, AssetType::Scene })
				{
					for (const AssetMetadata& asset : assetManager.GetAssetsByType(type))
					{
						DataValue item;
						item.Set("type", GetAssetTypeName(type));
						item.Set("path", asset.filePath.ToString());
						item.Set("handle", asset.handle.ToString());
						_call.result.Add(Move(item));
					}
				}
				return true;
			})
			.ReadOnly()
			.Description("List the models, meshes, materials, textures and scenes with their paths and handles. Fields and commands take the handle.");

		commands.Add("CreateEntityFromModel", [this](CommandCall& _call)
			{
				const EntityId entity = CreateEntityFromModel(workspace, assetManager, _call.GetAsset("model"), _call.error);
				if (entity.IsNull()) return false;
				_call.result.Set("entity", entity.ToString());
				return true;
			})
			.Parameter("model", ParameterType::Asset)
			.EditsScene()
			.BlockedBy([this] { String reason; (void)workspace.CanEdit(reason); return reason; })
			.Description("Create the entities of a model at the top level and select the topmost one.");
	}

	void Editor::AddGizmoCommands()
	{
		const auto add = [this](const char* _name, GizmoMode _mode, Reverie::Shortcut _shortcut, const char* _description)
			{
				commands.Add(_name, [this, _mode] { viewportPanel->SetGizmoMode(_mode); })
					.Shortcut(_shortcut)
					.CheckedIf([this, _mode] { return viewportPanel->GetGizmoMode() == _mode; })
					.Description(_description);
			};
		add("HideGizmo", GizmoMode::None, "Q", "Show no gizmo on the selected entity.");
		add("MoveGizmo", GizmoMode::Translate, "W", "Show the gizmo that moves the selected entity.");
		add("RotateGizmo", GizmoMode::Rotate, "E", "Show the gizmo that rotates the selected entity.");
		add("ScaleGizmo", GizmoMode::Scale, "R", "Show the gizmo that scales the selected entity.");
	}

	void Editor::AddToolbar()
	{
		toolbar.AddGroup("File", { { "SaveScene", EditorIcon::Save } });
		toolbar.AddGroup("Edit", { { "Undo", EditorIcon::Undo }, { "Redo", EditorIcon::Redo } });
		toolbar.AddGroup("Gizmo", { { "HideGizmo", EditorIcon::HideGizmo }, { "MoveGizmo", EditorIcon::MoveGizmo }, { "RotateGizmo", EditorIcon::RotateGizmo }, { "ScaleGizmo", EditorIcon::ScaleGizmo } });
		toolbar.AddGroup("Play", { { "Play", EditorIcon::Play }, { "Stop", EditorIcon::Stop } });
		toolbar.AddCommands(commands);
	}

	void Editor::AddViewCommands()
	{
		commands.Add("WaitFrames", [](CommandCall& _call)
			{
				_call.framesToWait = _call.GetCount("count");
				return true;
			})
			.Parameter("count", ParameterType::Count)
			.ReadOnly()
			.Description("Draw this many frames before the next command.");

		commands.Add("StartRenaming", [this] { sceneHierarchyPanel->StartRenaming(); })
			.Label("Rename")
			.Shortcut("F2")
			.EnabledIf([this] { return !workspace.GetSelection().IsNull() && !workspace.IsPlaying(); })
			.OnlyForPerson();

		commands.Add("ShowRenderGraph", [this] { renderGraphPanel->SetOpen(!renderGraphPanel->IsOpen()); })
			.Label("Render Graph")
			.CheckedIf([this] { return renderGraphPanel->IsOpen(); })
			.Description("Show or hide the Render Graph window.");
		commands.Add("ShowTest", [this] { isTestOpen = !isTestOpen; })
			.Label("Test")
			.CheckedIf([this] { return isTestOpen; })
			.Description("Show or hide the Test window with the frame rate and the shadow map.");
		commands.Add("ShowSettings", [this] { isSettingsOpen = !isSettingsOpen; })
			.Label("Settings")
			.CheckedIf([this] { return isSettingsOpen; })
			.Description("Show or hide the Settings window with the speed of the camera.");
		commands.Add("ShowStyle", [this] { isStyleOpen = !isStyleOpen; })
			.Label("Style")
			.CheckedIf([this] { return isStyleOpen; })
			.Description("Show or hide the Style window with the colors and sizes of the editor.");
		commands.Add("ShowGuiDebug", [this] { isGuiDebugOpen = !isGuiDebugOpen; })
			.Label("GUI Debug")
			.CheckedIf([this] { return isGuiDebugOpen; })
			.Description("Show or hide the GUI Debug window with the size, position and ID of every part of the screen.");
		commands.Add("ToggleLightTheme", [this] { theme.isLight = !theme.isLight; })
			.Label("Light Theme")
			.CheckedIf([this] { return theme.isLight; })
			.Description("Switch between the dark and the light theme of the editor.");
		commands.Add("ShowGrid", [this] { isGridVisible = !isGridVisible; })
			.Label("Grid")
			.CheckedIf([this] { return isGridVisible; })
			.Description("Show or hide the grid on the ground in the Viewport window. The smallest cell is 1 unit wide.");
		commands.Add("ShowAxes", [this] { isAxisVisible = !isAxisVisible; })
			.Label("Axes")
			.CheckedIf([this] { return isAxisVisible; })
			.Description("Show or hide the world axes through the origin in the Viewport window. X is red, Y is green, Z is blue.");
		commands.Add("ToggleVSync", [this] { renderer.SetVSync(window, !window.IsVSync()); })
			.Label("VSync")
			.CheckedIf([this] { return window.IsVSync(); })
			.Description("Turn vertical sync on or off.");
		commands.Add("ResetLayout", [this] { SetDefaultDockLayout(gui); })
			.Description("Put the windows back in their default places.");
	}

	void Editor::AddCaptureCommands()
	{
		commands.Add("SetCamera", [this](CommandCall& _call)
			{
				if (editorCamera->LookAt(_call.GetVector3("position"), _call.GetVector3("target"))) return true;
				_call.error = "position and target are the same place";
				return false;
			})
			.Parameter("position", ParameterType::Vector3)
			.Parameter("target", ParameterType::Vector3, "The place to look at.")
			.Description("Move the camera of the Viewport window.");

		commands.Add("Capture", [this](CommandCall& _call)
			{
				const String& target = _call.GetString("target");
				if (Path(_call.GetString("path")).GetExtension() != ".png") _call.error = "the path must end with .png";
				else if (!target.IsEmpty() && target != "viewport" && target != "window") _call.error = "target must be \"viewport\" or \"window\"";
				else if (window.GetWidth() == 0) _call.error = "the editor is minimized";
				if (!_call.error.IsEmpty()) return false;

				_call.framesToWait = 4;   // 앞의 명령이 패널의 배치를 바꿨으면 패널의 크기, 씬의 크기가 한 프레임씩 늦게 따라온다
				_call.finish = [this](CommandCall& _call) { return ReadCapture(_call); };
				return true;
			})
			.Parameter("path", ParameterType::String, "Like \"box.png\". It replaces the file.")
			.OptionalParameter("target", ParameterType::String, "\"viewport\" for only the scene or \"window\" for the whole editor. Without it, \"viewport\".")
			.ReadOnly()
			.Description("Save a picture of what the editor shows as a PNG file.");
	}

	bool Editor::ReadCapture(CommandCall& _call)
	{
		SharedPtr<TextureReadback> picture;
		if (_call.GetString("target") == "window") picture = renderer.ReadWindow(window);
		else
		{
			if (viewportPanel->GetSize().x < 1.0f || viewportPanel->GetSize().y < 1.0f)
			{
				_call.error = "the Viewport window has not been shown";
				return false;
			}
			picture = renderer.ReadTexture(*sceneRenderer->GetResult(), sceneRenderer->GetDrawWidth(), sceneRenderer->GetDrawHeight());
		}
		_call.framesToWait = Renderer::ReadbackDelay;
		_call.finish = [this, picture](CommandCall& _call) { return SaveCapture(_call, *picture); };
		return true;
	}

	bool Editor::SaveCapture(CommandCall& _call, const TextureReadback& _picture)
	{
		renderer.WaitForRenderThread();
		if (_picture.GetPixels().IsEmpty())
		{
			_call.error = "could not read the picture from the GPU";
			return false;
		}
		const String& path = _call.GetString("path");
		if (!FileSystem::ReplaceWholeFile(path, EncodePng(_picture.GetPixels().Data(), _picture.GetWidth(), _picture.GetHeight())))
		{
			_call.error = path + ": cannot write the file";
			return false;
		}
		_call.result.Set("path", FileSystem::GetAbsolutePath(path).ToString());   // 명령을 보낸 프로그램은 작업 폴더가 다를 수 있다
		_call.result.Set("width", _picture.GetWidth());
		_call.result.Set("height", _picture.GetHeight());
		return true;
	}
}
