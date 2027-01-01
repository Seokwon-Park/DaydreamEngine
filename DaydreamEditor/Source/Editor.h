#pragma once

#include <string>

#include <Daydream.h>
#include "Base/Data/DataValue.h"
#include "DialogQueue.h"
#include "CommandMenu.h"
#include "CommandServer.h"
#include "EditorCommandList.h"
#include "FileDialog.h"
#include "EditorPanels/SceneHierarchyPanel.h"
#include "EditorPanels/ViewportPanel.h"
#include "EditorPanels/ConsolePanel.h"
#include "EditorPanels/PropertyPanel.h"
#include "EditorPanels/AssetBrowserPanel.h"
#include "EditorPanels/RenderGraphPanel.h"
#include "EditorCamera.h"
#include "EditorSettings.h"
#include "EditorTheme.h"
#include "TitleBar.h"
#include "Toolbar.h"
#include "Workspace.h"

namespace Daydream
{
	enum class EditorMode
	{
		Edit,
		Play,
	};

	class Editor
	{
	public:
		// 앞의 넷은 에디터보다 오래 살아야 한다. 콘솔 패널은 엔진이 시작하면서 남기는 로그부터 모으려고 밖에서 먼저 만든다.
		// _keepsSettings면 바뀐 설정과 테마를 파일에 저장한다
		Editor(Engine& _engine, ConsolePanel& _consolePanel, const ComponentList& _components, const UpdateList& _updates, const EditorSettings& _settings, const EditorTheme& _theme, bool _keepsSettings);
		~Editor();

		// 화면을 그리는 데 필요한 것을 만들지 못했으면 false. 그러면 지우기만 한다
		bool IsValid() const { return sceneRenderer->IsValid(); }

		Editor(const Editor&) = delete;
		Editor& operator=(const Editor&) = delete;

		// 실패하면 이유를 _error에 넣고 false를 돌려준다. 열려 있던 씬은 그대로다. 저장하지 않은 변경은 묻지 않고 버린다
		bool OpenScene(const Path& _path, String& _error);
		void NewScene();   // 빈 씬. 처음 켜면 이것이 열려 있다
		void Exit();       // 저장하지 않은 변경이 있으면 먼저 묻는다

		// 다른 프로그램이 이 이름으로 연결해서 명령을 보낼 수 있게 한다
		bool Listen(const String& _name, String& _error);
		void ShowError(const String& _title, const String& _message) { dialogs.ShowError(_title, _message); }

		const EditorCommandList& GetCommands() const { return commands; }

		// 씬을 갱신하고 그린 뒤 패널을 그린다. Engine의 BeginFrame과 EndFrame 사이에서 부른다
		void Update(Float32 _deltaTime);
	private:
		void SetScene(Scene _scene, const Path& _path);
		bool SaveScene(const Path& _path, String& _error);   // 성공하면 그 뒤로는 _path에 저장한다
		void ShowSaveError(const String& _error);
		void ChooseSceneToOpen();
		void ChooseWhereToSaveScene();
		void OpenSceneAfterSaving(const Path& _path);   // 저장하지 않은 변경이 있으면 먼저 묻는다. 실패하면 알린다
		bool HasUnsavedChanges() const;
		void DoAfterSaving(Function<void()> _action);   // 저장하지 않은 변경이 있으면 먼저 묻는다. 다음 프레임이 시작할 때 한다
		// EditorCommands.cpp
		void AddCommands();
		void AddFileCommands();
		void AddAssetCommands();
		void AddGizmoCommands();
		void AddViewCommands();
		void AddToolbar();
		void AddCaptureCommands();
		// Capture가 그림을 기다렸다가 차례로 하는 일
		bool ReadCapture(CommandCall& _call);
		bool SaveCapture(CommandCall& _call, const TextureReadback& _picture);

		void RunReceivedCommands();
		void UpdateScene(Float32 _deltaTime);
		void DrawGui();

		EditorSettings GetSettings() const;
		void SaveSettingsIfChanged();

		void SetDefaultDockLayout(Reverie::Context& _gui);
		void DrawMenuBar(Reverie::Context& _gui);
		void DrawTestWindow(Reverie::Context& _gui);
		void DrawSettingsWindow(Reverie::Context& _gui);
		void DrawStyleWindow(Reverie::Context& _gui);

		DaydreamWindow& window;
		Renderer& renderer;
		AssetManager& assetManager;
		Input input;
		Reverie::Context& gui;
		ConsolePanel& consolePanel;
		Function<void()> requestExit;   // 물을 것을 다 물은 뒤에 부른다

		bool isTestOpen = true;
		bool isSettingsOpen = false;   // 이것과 isStyleOpen은 켤 때는 언제나 닫혀 있다
		bool isStyleOpen = false;
		std::string styleFilter;
		bool isGridVisible = true;
		bool isAxisVisible = true;
		bool keepsSettings = false;
		EditorSettings savedSettings;       // 파일에 있는 것
		EditorTheme theme;                  // 프레임마다 GUI에 넣는다
		EditorTheme savedTheme;             // 파일에 있는 것
		Optional<SavedCamera> startCamera;  // 지난번에 보던 자리. 처음 여는 씬이 그때의 씬이면 쓴다
		Float32 timeUntilSave = 0.0f;
		Float32 smoothedFrameTime = 0.0f;

		UniquePtr<SceneRenderer> sceneRenderer;

		UniquePtr<VertexBuffer> cubeVBO;
		UniquePtr<IndexBuffer> cubeIBO;

		SharedPtr<Sampler> sampler;
		UniquePtr<Texture2D> texture;

		GraphicsPipelineState* depthPSO;
		GraphicsPipelineState* gBufferPSO;
		GraphicsPipelineState* deferredLightingPSO;
		GraphicsPipelineState* pso;
		GraphicsPipelineState* pso3d;
		GraphicsPipelineState* skyboxPipeline;
		GraphicsPipelineState* equirectangleToCubePipeline;
		GraphicsPipelineState* maskPSO;

		SharedPtr<Mesh> cubeMesh;
				
		Workspace workspace;
		EditorCommandList commands;
		CommandServer commandServer{ commands, workspace };
		String listenName = "DaydreamEditor";   // 메뉴에서 켤 때 여는 이름. 켠 것은 설정에 저장하지 않는다
		UInt32 frameCount = 0;
		Path scenePath;          // 저장할 곳. 새 씬이면 아직 파일이 없다
		DataValue savedScene;    // 마지막으로 열거나 저장했을 때의 내용

		Function<void()> nextAction;      // 패널을 그리는 도중에 씬이 바뀌지 않게 미룬 일
		DialogQueue dialogs;
		CommandMenu commandMenu{ commands, workspace, dialogs };
		TitleBar titleBar{ window, gui };
		Toolbar toolbar;
		UniquePtr<FileDialog> fileDialog;

		UniquePtr<EditorCamera> editorCamera;
		SharedPtr<Project> currentProject;

		//Panels
		Array<UIPanel*> editorPanels;

		UniquePtr<ViewportPanel> viewportPanel;
		UniquePtr<PropertyPanel> propertyPanel;
		UniquePtr<SceneHierarchyPanel> sceneHierarchyPanel;
		UniquePtr<AssetBrowserPanel> assetBrowserPanel;
		UniquePtr<RenderGraphPanel> renderGraphPanel;
	};
}
