#include <Daydream.h>

#include "EditorSettings.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	namespace
	{
		constexpr const char* SettingsFolder = "Saved";
		constexpr const char* SettingsPath = "Saved/Editor.json";

		Optional<WindowPlacement> ReadPlacement(const DataValue& _data)
		{
			constexpr Float64 MaxPosition = 1 << 20;
			constexpr UInt32 MaxSize = 16384;

			const Float64 x = _data.Find("x").AsNumber();
			const Float64 y = _data.Find("y").AsNumber();
			const UInt32 width = _data.Find("width").AsUInt();
			const UInt32 height = _data.Find("height").AsUInt();
			if (x < -MaxPosition || x > MaxPosition || y < -MaxPosition || y > MaxPosition) return {};
			if (width == 0 || width > MaxSize || height == 0 || height > MaxSize) return {};

			return WindowPlacement
			{
				.x = static_cast<Int32>(x),
				.y = static_cast<Int32>(y),
				.width = width,
				.height = height,
				.isMaximized = _data.Find("maximized").AsBool(),
			};
		}

		DataValue WritePlacement(const WindowPlacement& _placement)
		{
			DataValue data;
			data.Set("x", _placement.x);
			data.Set("y", _placement.y);
			data.Set("width", _placement.width);
			data.Set("height", _placement.height);
			data.Set("maximized", _placement.isMaximized);
			return data;
		}

		// 파일에서 읽기 쉽게 한 줄을 값 하나로 적는다
		DataValue SplitLines(std::string_view _text)
		{
			DataValue lines = DataValue::MakeList();
			while (!_text.empty())
			{
				const std::string_view line = _text.substr(0, _text.find('\n'));
				lines.Add(StringView(line.data(), line.size()));
				_text.remove_prefix(Math::Min(line.size() + 1, _text.size()));
			}
			return lines;
		}

		std::string JoinLines(const DataValue& _lines)
		{
			std::string text;
			for (UInt32 i = 0; i < _lines.GetSize(); i++)
			{
				text += ToStdView(_lines.At(i).AsString());
				text += '\n';
			}
			return text;
		}
	}

	EditorSettings LoadEditorSettings()
	{
		if (!FileSystem::IsFile(SettingsPath)) return {};

		DataValue data;
		String error;
		if (!ReadDataFile(SettingsPath, data, error))
		{
			DAYDREAM_WARN("The editor starts with default settings. {0}", error);
			return {};
		}

		EditorSettings settings;
		settings.window = ReadPlacement(data.Find("window"));
		settings.isVSync = data.Find("vsync").AsBool(settings.isVSync);
		settings.isRenderGraphOpen = data.Find("renderGraph").AsBool(settings.isRenderGraphOpen);
		settings.isTestOpen = data.Find("test").AsBool(settings.isTestOpen);
		settings.lastFolder = Path(data.Find("lastFolder").AsString());
		settings.panelLayout = JoinLines(data.Find("panels"));
		return settings;
	}

	bool SaveEditorSettings(const EditorSettings& _settings)
	{
		DataValue data;
		if (_settings.window) data.Set("window", WritePlacement(*_settings.window));
		data.Set("vsync", _settings.isVSync);
		data.Set("renderGraph", _settings.isRenderGraphOpen);
		data.Set("test", _settings.isTestOpen);
		data.Set("lastFolder", _settings.lastFolder.ToString());
		data.Set("panels", SplitLines(_settings.panelLayout));

		String error;
		if (FileSystem::MakeDirectory(SettingsFolder) && WriteDataFile(SettingsPath, data, error)) return true;
		DAYDREAM_WARN("Could not save the editor settings. {0}", error);
		return false;
	}
}
