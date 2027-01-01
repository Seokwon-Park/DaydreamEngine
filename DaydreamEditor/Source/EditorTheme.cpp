#include "EditorTheme.h"

#include "ReverieGUI/ThemeEdit.h"

#include "Base/Data/DataFile.h"
#include "Base/IO/FileSystem.h"

namespace Daydream
{
	namespace
	{
		StringView GetName(const Reverie::ThemeField& _field)
		{
			return StringView(_field.name.data(), static_cast<UInt32>(_field.name.size()));
		}

		// "#5E8EC4". 불투명하지 않으면 뒤에 두 자리가 더 붙는다
		String WriteColor(Reverie::Color _color)
		{
			constexpr char Digits[] = "0123456789ABCDEF";
			const UInt8 channels[] = { _color.R(), _color.G(), _color.B(), _color.A() };
			String text = "#";
			for (UInt32 i = 0; i < (_color.A() == 255 ? 3u : 4u); i++)
			{
				text += Digits[channels[i] >> 4];
				text += Digits[channels[i] & 15];
			}
			return text;
		}

		bool ReadColor(StringView _text, Reverie::Color& _outColor)
		{
			if ((_text.Size() != 7 && _text.Size() != 9) || _text[0] != '#') return false;

			UInt8 channels[4] = { 0, 0, 0, 255 };
			for (UInt32 i = 1; i < _text.Size(); i++)
			{
				const char letter = _text[i];
				UInt32 digit = 0;
				if (letter >= '0' && letter <= '9') digit = letter - '0';
				else if (letter >= 'A' && letter <= 'F') digit = letter - 'A' + 10;
				else if (letter >= 'a' && letter <= 'f') digit = letter - 'a' + 10;
				else return false;

				UInt8& channel = channels[(i - 1) / 2];
				channel = static_cast<UInt8>(i % 2 == 1 ? digit << 4 : channel | digit);
			}
			_outColor = Reverie::Color::FromBytes(channels[0], channels[1], channels[2], channels[3]);
			return true;
		}

		DataValue WriteChanges(const Reverie::Theme& _theme, const Reverie::Theme& _default)
		{
			DataValue data = DataValue::MakeObject();
			for (const Reverie::ThemeField& field : Reverie::GetThemeFields())
			{
				if (field.size != nullptr)
				{
					if (_theme.*field.size != _default.*field.size) data.Set(GetName(field), _theme.*field.size);
				}
				else if (_theme.*field.color != _default.*field.color) data.Set(GetName(field), WriteColor(_theme.*field.color));
			}
			return data;
		}

		void ReadChanges(const DataValue& _data, Reverie::Theme& _theme)
		{
			for (const Reverie::ThemeField& field : Reverie::GetThemeFields())
			{
				const DataValue& value = _data.Find(GetName(field));
				if (field.color != nullptr) ReadColor(value.AsString(), _theme.*field.color);
				else if (value.GetType() == DataValue::Type::Number) _theme.*field.size = static_cast<Float32>(value.AsNumber() < 0.0 ? 0.0 : value.AsNumber() > field.max ? field.max : value.AsNumber());
			}
		}
	}

	DataValue WriteEditorTheme(const EditorTheme& _theme)
	{
		DataValue data;
		data.Set("used", _theme.isLight ? "Light" : "Dark");
		data.Set("dark", WriteChanges(_theme.dark, Reverie::Theme::Dark()));
		data.Set("light", WriteChanges(_theme.light, Reverie::Theme::Light()));
		return data;
	}

	EditorTheme ReadEditorTheme(const DataValue& _data)
	{
		EditorTheme theme;
		theme.isLight = _data.Find("used").AsString() == "Light";
		ReadChanges(_data.Find("dark"), theme.dark);
		ReadChanges(_data.Find("light"), theme.light);
		return theme;
	}

	Path GetEditorThemePath()
	{
		const Path folder = FileSystem::GetUserDataDirectory();
		return folder.IsEmpty() ? Path() : folder / "Daydream/Theme.json";
	}

	bool LoadEditorTheme(const Path& _file, EditorTheme& _outTheme, String& _outError)
	{
		if (!FileSystem::IsExist(_file))
		{
			_outTheme = {};
			return true;
		}
		DataValue data;
		if (!ReadDataFile(_file, data, _outError)) return false;
		_outTheme = ReadEditorTheme(data);
		return true;
	}

	bool SaveEditorTheme(const Path& _file, const EditorTheme& _theme, String& _outError)
	{
		if (!FileSystem::MakeDirectory(_file.GetParentPath()))
		{
			_outError = _file.ToString() + ": cannot create the folder";
			return false;
		}
		return WriteDataFile(_file, WriteEditorTheme(_theme), _outError);
	}
}
