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
		constexpr Float64 MaxPosition = 1 << 20;

		constexpr const char* LevelNames[] = { "Trace", "Info", "Warn", "Error", "Fatal" };   // LogLevel의 순서
		constexpr const char* FileOrderNames[] = { "Name", "Date", "Size" };                  // FileOrder의 순서

		Optional<WindowPlacement> ReadPlacement(const DataValue& _data)
		{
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

		Optional<Vector3> ReadVector(const DataValue& _data)
		{
			if (_data.GetSize() != 3) return {};
			for (UInt32 i = 0; i < 3; i++)
			{
				const DataValue& part = _data.At(i);
				if (part.GetType() != DataValue::Type::Number || part.AsNumber() < -MaxPosition || part.AsNumber() > MaxPosition) return {};
			}
			return Vector3(_data.At(0).AsFloat(), _data.At(1).AsFloat(), _data.At(2).AsFloat());
		}

		DataValue WriteVector(const Vector3& _value)
		{
			return DataValue::MakeList({ _value.x, _value.y, _value.z });
		}

		Optional<SavedCamera> ReadCamera(const DataValue& _data)
		{
			const Optional<Vector3> position = ReadVector(_data.Find("position"));
			const Optional<Vector3> rotation = ReadVector(_data.Find("rotation"));
			if (!position || !rotation) return {};
			return SavedCamera{ Path(_data.Find("scene").AsString()), *position, *rotation };
		}

		DataValue WriteCamera(const SavedCamera& _camera)
		{
			DataValue data;
			data.Set("scene", _camera.scene.ToString());
			data.Set("position", WriteVector(_camera.position));
			data.Set("rotation", WriteVector(_camera.rotation));
			return data;
		}

		// 파일을 직접 고쳐서 범위를 벗어났으면 가까운 끝의 값이다
		CameraSpeed ReadCameraSpeed(const DataValue& _data)
		{
			CameraSpeed speed;
			speed.rotation = Math::Clamp(_data.Find("rotation").AsFloat(speed.rotation), CameraSpeed::MinRotation, CameraSpeed::MaxRotation);
			speed.movement = Math::Clamp(_data.Find("movement").AsFloat(speed.movement), CameraSpeed::MinMovement, CameraSpeed::MaxMovement);
			return speed;
		}

		DataValue WriteCameraSpeed(const CameraSpeed& _speed)
		{
			DataValue data;
			data.Set("rotation", _speed.rotation);
			data.Set("movement", _speed.movement);
			return data;
		}

		// 모르는 이름이면 _default
		template<typename Enum, UInt64 Count>
		Enum ReadEnum(const DataValue& _data, const char* const (&_names)[Count], Enum _default)
		{
			for (UInt64 i = 0; i < Count; i++)
			{
				if (_data.AsString() == _names[i]) return static_cast<Enum>(i);
			}
			return _default;
		}

		// 파일에서 읽기 쉽게 한 줄을 값 하나로 적는다
		DataValue SplitLines(StringView _text)
		{
			DataValue lines = DataValue::MakeList();
			while (!_text.IsEmpty())
			{
				const StringView line = _text.Left(_text.Find("\n"));
				lines.Add(line);
				_text = _text.Substring(Math::Min(line.Size() + 1, _text.Size()));
			}
			return lines;
		}

		String JoinLines(const DataValue& _lines)
		{
			String text;
			for (UInt32 i = 0; i < _lines.GetSize(); i++)
			{
				text += _lines.At(i).AsString();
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
		settings.isGridVisible = data.Find("grid").AsBool(settings.isGridVisible);
		settings.isAxisVisible = data.Find("axes").AsBool(settings.isAxisVisible);
		const DataValue& hiddenToolbars = data.Find("hiddenToolbars");
		for (UInt32 i = 0; i < hiddenToolbars.GetSize(); i++) settings.hiddenToolbars.Add(hiddenToolbars.At(i).AsString());
		settings.lastFolder = Path(data.Find("lastFolder").AsString());
		settings.fileOrder = ReadEnum(data.Find("fileOrder"), FileOrderNames, settings.fileOrder);
		settings.isFileOrderDescending = data.Find("fileOrderDescending").AsBool(settings.isFileOrderDescending);
		settings.assetFolder = Path(data.Find("assetFolder").AsString());
		settings.consoleLevel = ReadEnum(data.Find("consoleLevel"), LevelNames, settings.consoleLevel);
		settings.camera = ReadCamera(data.Find("camera"));
		settings.cameraSpeed = ReadCameraSpeed(data.Find("cameraSpeed"));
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
		data.Set("grid", _settings.isGridVisible);
		data.Set("axes", _settings.isAxisVisible);
		DataValue hiddenToolbars = DataValue::MakeList();
		for (const String& name : _settings.hiddenToolbars) hiddenToolbars.Add(name);
		data.Set("hiddenToolbars", Move(hiddenToolbars));
		data.Set("lastFolder", _settings.lastFolder.ToString());
		data.Set("fileOrder", FileOrderNames[static_cast<UInt32>(_settings.fileOrder)]);
		data.Set("fileOrderDescending", _settings.isFileOrderDescending);
		data.Set("assetFolder", _settings.assetFolder.ToString());
		data.Set("consoleLevel", LevelNames[static_cast<UInt32>(_settings.consoleLevel)]);
		if (_settings.camera) data.Set("camera", WriteCamera(*_settings.camera));
		data.Set("cameraSpeed", WriteCameraSpeed(_settings.cameraSpeed));
		data.Set("panels", SplitLines(_settings.panelLayout));

		String error;
		if (FileSystem::MakeDirectory(SettingsFolder) && WriteDataFile(SettingsPath, data, error)) return true;
		DAYDREAM_WARN("Could not save the editor settings. {0}", error);
		return false;
	}
}
