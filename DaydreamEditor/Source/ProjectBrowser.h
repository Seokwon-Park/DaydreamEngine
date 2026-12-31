#pragma once

#include <string>

#include <Daydream.h>
#include "DialogQueue.h"
#include "FileDialog.h"
#include "RecentProjects.h"
#include "TitleBar.h"

namespace Daydream
{
	// 에디터보다 먼저 보이는 화면. 열었던 프로젝트를 고르거나, 다른 폴더에서 찾거나, 새로 만든다.
	// 창과 GUI는 엔진의 것을 빌려 쓰고 GPU 리소스는 갖지 않으므로 프레임 사이에 언제든 지워도 된다
	class ProjectBrowser
	{
	public:
		// 프로젝트 폴더나 .ddproj 파일을 받아 연다. 실패하면 이유를 _error에 넣고 false를 돌려준다
		using OpenFn = Function<bool(const Path& _path, String& _error)>;

		// _window와 _gui는 이것보다 오래 살아야 한다
		ProjectBrowser(DaydreamWindow& _window, Reverie::Context& _gui, OpenFn _open);

		ProjectBrowser(const ProjectBrowser&) = delete;
		ProjectBrowser& operator=(const ProjectBrowser&) = delete;

		void Update();   // Engine의 BeginFrame과 EndFrame 사이에서 부른다
		bool IsDone() const { return isDone; }   // 프로젝트를 열었다
	private:
		struct Item
		{
			Path folder;
			String name;
			bool isFound = false;   // 지웠거나 옮겼으면 false
		};

		void LoadList();
		void SaveList();
		void ReadItems();
		void Open(const Path& _path);
		void Remove(const Path& _folder);
		void ChooseProjectToOpen();

		void DrawList();
		void DrawButtons();
		void ShowNewProject();
		void DrawNewProject();
		void Create();   // 새 프로젝트 창에 적은 대로 만들고 연다

		Reverie::Context& gui;
		OpenFn open;
		TitleBar titleBar;
		DialogQueue dialogs;
		FileDialog fileDialog{ dialogs };

		RecentProjects recentProjects;
		Array<Item> items;   // recentProjects.folders와 순서가 같다
		Path selected;
		bool isDone = false;

		bool isNewProjectFirstFrame = false;
		std::string newName;
		std::string newLocation;
		String newError;
	};

	// 연 프로젝트를 최근 목록의 맨 앞에 넣고 저장한다. 실패하면 로그만 남긴다
	void RememberProject(const Path& _folder);
}
