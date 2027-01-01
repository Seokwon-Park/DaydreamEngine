#pragma once

#include "ReverieGUI/Theme.h"

#include "Base/Data/DataValue.h"
#include "Base/IO/Path.h"

namespace Daydream
{
	// 에디터의 색과 크기. 프로젝트가 아니라 사용자마다 하나 있다. 화면을 모르므로 Tests/IO에서 테스트한다.
	// 어두운 것과 밝은 것을 따로 고치므로 오가도 고친 것이 없어지지 않는다
	struct EditorTheme
	{
		bool isLight = false;   // 지금 쓰는 것
		Reverie::Theme dark = Reverie::Theme::Dark();
		Reverie::Theme light = Reverie::Theme::Light();

		Reverie::Theme& GetUsed() { return isLight ? light : dark; }
		const Reverie::Theme& GetUsed() const { return isLight ? light : dark; }
		Reverie::Theme GetDefault() const { return isLight ? Reverie::Theme::Light() : Reverie::Theme::Dark(); }   // 지금 쓰는 것을 고치기 전의 값

		bool operator==(const EditorTheme&) const = default;
	};

	// 고친 값만 적는다. 그래서 고치지 않은 값은 기본 테마가 바뀌면 따라간다
	DataValue WriteEditorTheme(const EditorTheme& _theme);
	EditorTheme ReadEditorTheme(const DataValue& _data);   // 쓸 수 없는 값은 건너뛰고, 범위를 벗어난 크기는 가까운 끝의 값이다

	Path GetEditorThemePath();   // 사용자 폴더의 Daydream/Theme.json. 알 수 없으면 빈 경로
	// 파일이 없으면 기본 테마이고 성공이다. 실패하면 이유를 _outError에 넣고 _outTheme은 그대로 둔다
	bool LoadEditorTheme(const Path& _file, EditorTheme& _outTheme, String& _outError);
	bool SaveEditorTheme(const Path& _file, const EditorTheme& _theme, String& _outError);
}
