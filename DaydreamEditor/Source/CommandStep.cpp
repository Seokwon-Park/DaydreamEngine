#include "DaydreamPCH.h"
#include "CommandStep.h"

#include "Base/Data/Json.h"

namespace Daydream
{
	namespace
	{
		// "@box"면 ID로 바꾼다. 그런 이름이 없으면 이유를 쓰고 false를 돌려준다
		bool ReplaceName(const EntityNames& _names, DataValue& _value, String& _outError)
		{
			const String text = _value.AsString();
			if (!text.StartsWith("@")) return true;

			const String* id = _names.Find(text.Substring(1));
			if (id == nullptr)
			{
				_outError = "there is no " + text + ". Name the entity with \"as\" in the command that creates it";
				return false;
			}
			_value = *id;
			return true;
		}

		// 엔티티를 받는 인자의 "@box"를 ID로 바꾼다. 다른 인자의 글자는 그대로 둔다
		bool ReplaceNames(const EditorCommand& _command, const EntityNames& _names, CommandCall& _call)
		{
			for (const CommandParameter& parameter : _command.parameters)
			{
				const bool isEntity = parameter.type == ParameterType::Entity || parameter.type == ParameterType::Entities;
				if (!isEntity || !_call.arguments.Contains(parameter.name)) continue;

				DataValue value = _call.arguments.Find(parameter.name);
				if (parameter.type == ParameterType::Entities && value.GetType() == DataValue::Type::List)
				{
					DataValue list = DataValue::MakeList();
					for (UInt32 i = 0; i < value.GetSize(); i++)
					{
						DataValue item = value.At(i);
						if (!ReplaceName(_names, item, _call.error)) return false;
						list.Add(Move(item));
					}
					value = Move(list);
				}
				else if (!ReplaceName(_names, value, _call.error)) return false;
				_call.arguments.Set(parameter.name, Move(value));
			}
			return true;
		}
	}

	const String* EntityNames::Find(StringView _name) const
	{
		for (const NamedEntity& entity : entities)
		{
			if (entity.name == _name) return &entity.id;
		}
		return nullptr;
	}

	void EntityNames::Add(const String& _name, const String& _id)
	{
		DAYDREAM_ASSERT(Find(_name) == nullptr, "Two entities have the same name!");
		entities.Add({ _name, _id });
	}

	bool CommandStep::Read(const DataValue& _data, String& _outError)
	{
		for (UInt32 i = 0; i < _data.GetSize() && _data.GetType() == DataValue::Type::Object; i++)
		{
			const String& key = _data.GetKey(i);
			if (key == "do") command = _data.At(i).AsString();
			else if (key == "as")
			{
				resultName = _data.At(i).AsString();
				if (resultName.IsEmpty()) _outError = "\"as\" must be a name, like \"box\"";
			}
			else arguments.Set(key, _data.At(i));
		}
		if (command.IsEmpty()) _outError = "a command must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }";
		return _outError.IsEmpty();
	}

	bool CommandStep::ReadLine(StringView _json, String& _outError)
	{
		DataValue data;
		return ReadJsonLine(_json, data, _outError) && Read(data, _outError);
	}

	bool CommandStep::Run(const EditorCommandList& _commands, EntityNames& _names, CommandCall& _call) const
	{
		if (!resultName.IsEmpty() && _names.Find(resultName) != nullptr)
		{
			_call.error = "there is an @" + resultName + " already";
			return false;
		}
		_call.arguments = arguments;
		_call.names = &_names;
		const EditorCommand* found = _commands.Find(command);
		if (found != nullptr && !ReplaceNames(*found, _names, _call)) return false;
		return _commands.Run(command, _call);   // 없는 명령이면 여기서 실패한다
	}

	bool CommandStep::NameResult(EntityNames& _names, CommandCall& _call) const
	{
		if (resultName.IsEmpty()) return true;

		const String id = _call.result.Find("entity").AsString();
		if (id.IsEmpty())
		{
			_call.error = command + " doesn't return an entity to name with \"as\"";
			return false;
		}
		_names.Add(resultName, id);
		return true;
	}
}
