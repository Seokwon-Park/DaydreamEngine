#include <Daydream.h>

#include "EditorSettings.h"

#include <format>

#include "Base/IO/FileSystem.h"
#include "Base/IO/Json.h"

namespace Daydream
{
	namespace
	{
		constexpr const char* SettingsFolder = "Saved";
		constexpr const char* SettingsPath = "Saved/Editor.json";

		Optional<WindowPlacement> ReadPlacement(const JsonValue& _json)
		{
			constexpr Float64 MaxPosition = 1 << 20;
			constexpr UInt32 MaxSize = 16384;

			const Float64 x = _json.Find("x").AsNumber();
			const Float64 y = _json.Find("y").AsNumber();
			const UInt32 width = _json.Find("width").AsUInt();
			const UInt32 height = _json.Find("height").AsUInt();
			if (x < -MaxPosition || x > MaxPosition || y < -MaxPosition || y > MaxPosition) return {};
			if (width == 0 || width > MaxSize || height == 0 || height > MaxSize) return {};

			return WindowPlacement
			{
				.x = static_cast<Int32>(x),
				.y = static_cast<Int32>(y),
				.width = width,
				.height = height,
				.isMaximized = _json.Find("maximized").AsBool(),
			};
		}

		const char* ToJson(bool _value) { return _value ? "true" : "false"; }
	}

	EditorSettings LoadEditorSettings()
	{
		if (!FileSystem::IsFile(SettingsPath)) return {};

		String text;
		JsonValue root;
		String error = "the file could not be opened";
		if (!FileSystem::ReadWholeFile(SettingsPath, text) || !JsonValue::Parse(text, root, error))
		{
			DAYDREAM_WARN("Could not read {0}, so the editor starts with default settings: {1}", SettingsPath, error);
			return {};
		}

		EditorSettings settings;
		settings.window = ReadPlacement(root.Find("window"));
		settings.isVSync = root.Find("vsync").AsBool(settings.isVSync);
		settings.isRenderGraphOpen = root.Find("renderGraph").AsBool(settings.isRenderGraphOpen);
		settings.isTestOpen = root.Find("test").AsBool(settings.isTestOpen);

		const JsonValue& panels = root.Find("panels");
		for (UInt32 i = 0; i < panels.GetSize(); i++)
		{
			settings.panelLayout += panels.At(i).AsString().CStr();
			settings.panelLayout += '\n';
		}
		return settings;
	}

	bool SaveEditorSettings(const EditorSettings& _settings)
	{
		std::string out = "{\n";
		if (_settings.window)
		{
			const WindowPlacement& window = *_settings.window;
			out += std::format("\t\"window\": {{ \"x\": {}, \"y\": {}, \"width\": {}, \"height\": {}, \"maximized\": {} }},\n",
				window.x, window.y, window.width, window.height, ToJson(window.isMaximized));
		}
		out += std::format("\t\"vsync\": {},\n", ToJson(_settings.isVSync));
		out += std::format("\t\"renderGraph\": {},\n", ToJson(_settings.isRenderGraphOpen));
		out += std::format("\t\"test\": {},\n", ToJson(_settings.isTestOpen));

		// 읽기 쉽게 한 줄을 문자열 하나로 적는다. 배치에는 따옴표나 역슬래시가 나오지 않아 그대로 넣어도 된다
		out += "\t\"panels\": [";
		const std::string& layout = _settings.panelLayout;
		for (size_t begin = 0; begin < layout.size();)
		{
			const size_t end = Math::Min(layout.find('\n', begin), layout.size());
			out += begin == 0 ? "\n" : ",\n";
			out += "\t\t\"" + layout.substr(begin, end - begin) + "\"";
			begin = end + 1;
		}
		out += "\n\t]\n}\n";

		return FileSystem::MakeDirectory(SettingsFolder) && FileSystem::MakeTextFile(SettingsPath, out.c_str());
	}
}
