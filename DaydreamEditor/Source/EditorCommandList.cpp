#include "DaydreamPCH.h"
#include "EditorCommandList.h"

namespace Daydream
{
	namespace
	{
		struct TypeInfo
		{
			const char* name;
			const char* expected;   // "must be ..."
		};

		TypeInfo GetInfo(ParameterType _type)
		{
			switch (_type)
			{
			case ParameterType::Entity: return { "Entity", "the ID of an entity, like \"5f0c1d9ab37e4821\"" };
			case ParameterType::Entities: return { "Entities", "the ID of an entity, like \"5f0c1d9ab37e4821\", or a list of them" };
			case ParameterType::Asset:  return { "Asset", "the handle of an asset, like \"e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7\"" };
			case ParameterType::String: return { "String", "a text" };
			case ParameterType::Bool:   return { "Bool", "true or false" };
			case ParameterType::Count:  return { "Count", "a whole number of 1 or more" };
			case ParameterType::Vector3: return { "Vector3", "a list of 3 numbers, like [0, 2, -5]" };
			case ParameterType::Commands: return { "Commands", "a list of commands, like [{ \"do\": \"CreateEntity\", \"name\": \"Box\" }]" };
			default:                    return { "Value", "" };
			}
		}

		bool IsVector3(const DataValue& _value)
		{
			if (_value.GetType() != DataValue::Type::List || _value.GetSize() != 3) return false;
			for (UInt32 i = 0; i < 3; i++)
			{
				if (_value.At(i).GetType() != DataValue::Type::Number) return false;
			}
			return true;
		}

		bool IsEntities(const DataValue& _value)
		{
			EntityId entity;
			if (_value.GetType() != DataValue::Type::List) return EntityId::Parse(_value.AsString(), entity);
			for (UInt32 i = 0; i < _value.GetSize(); i++)
			{
				if (!EntityId::Parse(_value.At(i).AsString(), entity)) return false;
			}
			return _value.GetSize() > 0;
		}

		bool IsOfType(const DataValue& _value, ParameterType _type)
		{
			EntityId entity;
			AssetHandle asset;
			switch (_type)
			{
			case ParameterType::Entity: return EntityId::Parse(_value.AsString(), entity);
			case ParameterType::Entities: return IsEntities(_value);
			case ParameterType::Asset:  return AssetHandle::Parse(_value.AsString(), asset);
			case ParameterType::String: return _value.GetType() == DataValue::Type::String;
			case ParameterType::Bool:   return _value.GetType() == DataValue::Type::Bool;
			case ParameterType::Count:  return _value.AsUInt() > 0;
			case ParameterType::Vector3: return IsVector3(_value);
			case ParameterType::Commands: return _value.GetType() == DataValue::Type::List && _value.GetSize() > 0;
			default:                    return true;
			}
		}

		const CommandParameter* FindParameter(const EditorCommand& _command, StringView _name)
		{
			for (const CommandParameter& parameter : _command.parameters)
			{
				if (parameter.name == _name) return &parameter;
			}
			return nullptr;
		}

		// 틀린 것이 있으면 이유를, 없으면 빈 글자를 돌려준다
		String FindMistake(const EditorCommand& _command, const DataValue& _arguments)
		{
			if (!_arguments.IsNull() && _arguments.GetType() != DataValue::Type::Object) return "the arguments must be an object";

			for (UInt32 i = 0; i < _arguments.GetSize(); i++)
			{
				if (FindParameter(_command, _arguments.GetKey(i)) == nullptr) return _command.name + " has no argument " + _arguments.GetKey(i);
			}
			for (const CommandParameter& parameter : _command.parameters)
			{
				if (!_arguments.Contains(parameter.name))
				{
					if (parameter.isRequired) return _command.name + " needs the argument " + parameter.name;
				}
				else if (!IsOfType(_arguments.Find(parameter.name), parameter.type))
				{
					return "the argument " + parameter.name + " of " + _command.name + " must be " + GetInfo(parameter.type).expected;
				}
			}
			return {};
		}

		// "SaveScene" -> "Save Scene"
		String MakeLabel(StringView _name)
		{
			String label;
			for (const char letter : _name)
			{
				if (!label.IsEmpty() && letter >= 'A' && letter <= 'Z') label += ' ';
				label += letter;
			}
			return label;
		}
	}

	EntityId CommandCall::GetEntity(StringView _name) const
	{
		EntityId entity;
		EntityId::Parse(GetString(_name), entity);
		return entity;
	}

	Array<EntityId> CommandCall::GetEntities(StringView _name) const
	{
		const DataValue& value = arguments.Find(_name);
		Array<EntityId> entities;
		EntityId entity;
		if (EntityId::Parse(value.AsString(), entity)) entities.Add(entity);
		for (UInt32 i = 0; i < value.GetSize(); i++)
		{
			if (EntityId::Parse(value.At(i).AsString(), entity)) entities.Add(entity);
		}
		return entities;
	}

	AssetHandle CommandCall::GetAsset(StringView _name) const
	{
		return AssetHandle(GetString(_name));
	}

	Vector3 CommandCall::GetVector3(StringView _name) const
	{
		const DataValue& value = arguments.Find(_name);
		return { value.At(0).AsFloat(), value.At(1).AsFloat(), value.At(2).AsFloat() };
	}

	EditorCommand& EditorCommand::Parameter(const String& _name, ParameterType _type, const String& _description)
	{
		parameters.Add({ .name = _name, .type = _type, .description = _description, .isRequired = true });
		return *this;
	}

	EditorCommand& EditorCommand::OptionalParameter(const String& _name, ParameterType _type, const String& _description)
	{
		parameters.Add({ .name = _name, .type = _type, .description = _description, .isRequired = false });
		return *this;
	}

	EditorCommand& EditorCommandList::AddCommand(const String& _name, Function<bool(CommandCall&)> _run)
	{
		DAYDREAM_ASSERT(Find(_name) == nullptr, "Two commands have the same name!");
		EditorCommand command;
		command.name = _name;
		command.label = MakeLabel(_name);
		command.run = Move(_run);
		commands.Add(Move(command));
		return commands[commands.Size() - 1];
	}

	void EditorCommandList::CheckShortcuts() const
	{
		[[maybe_unused]] Array<Reverie::Shortcut> found;
		for (const EditorCommand& command : commands)
		{
			for (const Reverie::Shortcut& shortcut : command.shortcuts)
			{
				DAYDREAM_ASSERT(!found.Contains(shortcut), "Two commands have the same shortcut!");
				found.Add(shortcut);
			}
		}
	}

	const EditorCommand* EditorCommandList::Find(StringView _name) const
	{
		for (const EditorCommand& command : commands)
		{
			if (command.name == _name) return &command;
		}
		return nullptr;
	}

	bool EditorCommandList::Run(StringView _name, CommandCall& _call) const
	{
		const EditorCommand* command = Find(_name);
		if (command == nullptr) _call.error = "there is no command " + String(_name);
		else if (command->isOnlyForPerson) _call.error = "only a person can use " + command->name;
		else _call.error = FindMistake(*command, _call.arguments);
		if (_call.error.IsEmpty()) _call.error = command->GetObstacle();
		if (!_call.error.IsEmpty()) return false;

		if (!command->IsEnabled())
		{
			_call.error = command->name + " can't be used now";
			return false;
		}
		return command->run(_call);
	}

	DataValue EditorCommandList::Describe() const
	{
		DataValue list = DataValue::MakeList();
		for (const EditorCommand& command : commands)
		{
			if (command.isOnlyForPerson) continue;

			DataValue data;
			data.Set("name", command.name);
			data.Set("description", command.description);
			if (command.editsScene) data.Set("editsScene", true);
			DataValue parameters = DataValue::MakeList();
			for (const CommandParameter& parameter : command.parameters)
			{
				DataValue item;
				item.Set("name", parameter.name);
				item.Set("type", GetInfo(parameter.type).name);
				item.Set("isRequired", parameter.isRequired);
				if (!parameter.description.IsEmpty()) item.Set("description", parameter.description);
				parameters.Add(Move(item));
			}
			data.Set("parameters", Move(parameters));
			list.Add(Move(data));
		}
		return list;
	}
}
