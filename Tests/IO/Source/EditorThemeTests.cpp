#include "DaydreamPCH.h"

#include <chrono>
#include <filesystem>
#include <string>

#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"
#include "EditorTheme.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

namespace
{
	using Reverie::Color;

	DataValue Parse(const char* _json)
	{
		DataValue data;
		String error;
		CHECK(ReadJson(_json, data, error));
		return data;
	}
}

TEST(EditorTheme, WritesOnlyChanges)
{
	EditorTheme theme;
	CHECK(WriteEditorTheme(theme) == Parse(R"({ "used": "Dark", "dark": {}, "light": {} })"));
	CHECK(ReadEditorTheme(WriteEditorTheme(theme)) == theme);

	theme.isLight = true;
	theme.dark.accent = Color::FromBytes(10, 0, 255);
	theme.dark.modalDim = Color::FromBytes(0, 0, 0, 80);
	theme.light.rounding = 6.0f;
	theme.light.tooltipDelay = 0.35f;
	CHECK(WriteEditorTheme(theme) == Parse(R"({ "used": "Light", "dark": { "modalDim": "#00000050", "accent": "#0A00FF" }, "light": { "rounding": 6, "tooltipDelay": 0.35 } })"));
	CHECK(ReadEditorTheme(WriteEditorTheme(theme)) == theme);
}

// 파일은 사람이 직접 고칠 수 있다
TEST(EditorTheme, ReadSkipsBadValues)
{
	const EditorTheme theme = ReadEditorTheme(Parse(R"({ "used": "Blue", "other": 1,
		"dark": { "accent": "#0a00ff", "text": "red", "border": "#12345", "panel": "#12345G", "control": 7, "field": null, "unknown": 3, "gap": "4", "paddingX": -2, "paddingY": 1000, "indent": 20 },
		"light": [ 1, 2 ] })"));
	EditorTheme expected;
	expected.dark.accent = Color::FromBytes(10, 0, 255);
	expected.dark.paddingX = 0.0f;
	expected.dark.paddingY = 20.0f;
	expected.dark.indent = 20.0f;
	CHECK(theme == expected);

	CHECK(ReadEditorTheme(DataValue()) == EditorTheme());
	CHECK(ReadEditorTheme("text") == EditorTheme());
}

TEST(EditorTheme, DarkAndLightAreSeparate)
{
	EditorTheme theme;
	theme.GetUsed().gap = 9.0f;
	CHECK(!(theme.GetUsed() == theme.GetDefault()));
	theme.isLight = true;
	CHECK(theme.GetUsed() == Reverie::Theme::Light() && theme.GetDefault() == Reverie::Theme::Light());
	theme.isLight = false;
	CHECK(theme.GetUsed().gap == 9.0f);
}

TEST(EditorTheme, SaveAndLoad)
{
	const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
	const fs::path native = fs::canonical(fs::temp_directory_path()) / ("DaydreamEditorThemeTests_" + std::to_string(time));
	const std::u8string text = native.u8string();
	const Path file = Path(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size()))) / "Daydream/Theme.json";

	EditorTheme saved;
	saved.isLight = true;
	saved.light.selection = Color::FromBytes(1, 2, 3);

	EditorTheme loaded = saved;
	String error;
	CHECK(LoadEditorTheme(file, loaded, error) && loaded == EditorTheme());   // 아직 없다
	CHECK(SaveEditorTheme(file, saved, error));   // 폴더도 만든다
	CHECK(LoadEditorTheme(file, loaded, error) && loaded == saved);

	CHECK(FileSystem::MakeTextFile(file, "broken"));
	CHECK(!LoadEditorTheme(file, loaded, error) && !error.IsEmpty() && loaded == saved);

	std::error_code ignored;
	fs::remove_all(native, ignored);
}
