#pragma once

#include "Base/IO/Path.h"
#include "Daydream/Core/Logger.h"
#include "Daydream/Core/WindowPlacement.h"
#include "EditorCamera.h"
#include "FileList.h"

namespace Daydream
{
	// 씬을 보던 자리
	struct SavedCamera
	{
		Path scene;
		Vector3 position;
		Vector3 rotation;   // 도

		bool operator==(const SavedCamera& _other) const { return scene == _other.scene && position == _other.position && rotation == _other.rotation; }
	};

	// 껐다 켜도 남는 에디터의 상태. 프로젝트 폴더의 Saved/Editor.json에 있다. 지우면 처음 상태로 돌아간다
	struct EditorSettings
	{
		Optional<WindowPlacement> window;
		String panelLayout;        // Reverie::Context::SaveWindows의 결과. 표의 열 폭도 들어 있다
		bool isVSync = true;
		bool isRenderGraphOpen = false;
		bool isTestOpen = true;
		bool isGridVisible = true;
		bool isAxisVisible = true;
		Array<String> hiddenToolbars;   // Toolbar::GetHiddenGroups의 결과
		Path lastFolder;           // 파일 창에서 마지막으로 파일을 고른 폴더
		FileOrder fileOrder = FileOrder::Name;
		bool isFileOrderDescending = false;
		Path assetFolder;          // 에셋 브라우저에서 보던 폴더
		LogLevel consoleLevel = LogLevel::Trace;   // 콘솔에 보이는 가장 낮은 레벨
		Optional<SavedCamera> camera;
		CameraSpeed cameraSpeed;

		bool operator==(const EditorSettings& _other) const
		{
			return IsSame(window, _other.window) && IsSame(camera, _other.camera) && cameraSpeed == _other.cameraSpeed
				&& panelLayout == _other.panelLayout && isVSync == _other.isVSync
				&& isRenderGraphOpen == _other.isRenderGraphOpen && isTestOpen == _other.isTestOpen && lastFolder == _other.lastFolder
				&& isGridVisible == _other.isGridVisible && isAxisVisible == _other.isAxisVisible && hiddenToolbars == _other.hiddenToolbars
				&& fileOrder == _other.fileOrder && isFileOrderDescending == _other.isFileOrderDescending
				&& assetFolder == _other.assetFolder && consoleLevel == _other.consoleLevel;
		}
	private:
		template<typename T>
		static bool IsSame(const Optional<T>& _a, const Optional<T>& _b) { return _a.HasValue() == _b.HasValue() && (!_a || *_a == *_b); }
	};

	// 파일이 없거나 읽을 수 없으면 기본값이다
	EditorSettings LoadEditorSettings();
	bool SaveEditorSettings(const EditorSettings& _settings);
}
