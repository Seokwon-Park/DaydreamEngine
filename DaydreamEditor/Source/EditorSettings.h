#pragma once

#include <string>

#include "Base/IO/Path.h"
#include "Daydream/Core/WindowPlacement.h"

namespace Daydream
{
	// 껐다 켜도 남는 에디터의 상태. 작업 폴더의 Saved/Editor.json에 있다. 지우면 처음 상태로 돌아간다
	struct EditorSettings
	{
		Optional<WindowPlacement> window;
		std::string panelLayout;   // Reverie::Context::SaveWindows의 결과
		bool isVSync = true;
		bool isRenderGraphOpen = false;
		bool isTestOpen = true;
		Path lastFolder;           // 파일 창에서 마지막으로 파일을 고른 폴더

		bool operator==(const EditorSettings& _other) const
		{
			return window.HasValue() == _other.window.HasValue() && (!window || *window == *_other.window)
				&& panelLayout == _other.panelLayout && isVSync == _other.isVSync
				&& isRenderGraphOpen == _other.isRenderGraphOpen && isTestOpen == _other.isTestOpen && lastFolder == _other.lastFolder;
		}
	};

	// 파일이 없거나 읽을 수 없으면 기본값이다
	EditorSettings LoadEditorSettings();
	bool SaveEditorSettings(const EditorSettings& _settings);
}
