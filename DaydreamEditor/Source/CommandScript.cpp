#include "DaydreamPCH.h"
#include "CommandScript.h"

#include "EditorCommandList.h"
#include "Base/Data/Json.h"

namespace Daydream
{
	bool CommandScript::Read(const String& _name, StringView _text, String& _outError)
	{
		name = _name;
		UInt32 lineNumber = 0;
		while (!_text.IsEmpty())
		{
			const StringView::SizeType end = _text.Find("\n");
			const StringView line = end == StringView::InvalidIndex ? _text : _text.Left(end);
			_text = end == StringView::InvalidIndex ? StringView() : _text.Substring(end + 1);
			lineNumber++;
			if (line.Trim().IsEmpty()) continue;

			DataValue data;
			Step step;
			step.line = lineNumber;
			String message;
			if (!ReadJson(line, data, message))
			{
				const StringView lineInMessage = " (line 1)";   // 한 줄씩 읽으므로 언제나 1이다. 진짜 줄은 앞에 붙인다
				if (message.EndsWith(lineInMessage)) message = String(StringView(message).Left(message.Size() - lineInMessage.Size()));
			}
			else ReadStep(data, step, message);

			if (!message.IsEmpty())
			{
				_outError = name + ":" + ToString(lineNumber) + ": " + message;
				return false;
			}
			steps.Add(Move(step));
		}
		return true;
	}

	bool CommandScript::ReadStep(const DataValue& _data, Step& _outStep, String& _outError) const
	{
		_outStep.arguments = DataValue::MakeObject();
		for (UInt32 i = 0; i < _data.GetSize() && _data.GetType() == DataValue::Type::Object; i++)
		{
			const String& key = _data.GetKey(i);
			if (key == "do") _outStep.command = _data.At(i).AsString();
			else if (key == "as")
			{
				_outStep.resultName = _data.At(i).AsString();
				if (_outStep.resultName.IsEmpty()) _outError = "\"as\" must be a name, like \"box\"";
			}
			else _outStep.arguments.Set(key, _data.At(i));
		}
		if (_outStep.command.IsEmpty()) _outError = "a line must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }";
		return _outError.IsEmpty();
	}

	void CommandScript::Update(const EditorCommandList& _commands, UInt32 _frame)
	{
		while (!isDone && _frame >= nextFrame)
		{
			if (nextStep == steps.Size())
			{
				isDone = true;
				return;
			}
			const Step& step = steps[nextStep];
			if (!call.finish) callFrame = _frame;
			bool isOk = Run(_commands, step);
			nextFrame = _frame + call.framesToWait;
			if (isOk && call.finish) continue;

			isOk = isOk && NameResult(step);
			AddResult(step, isOk);
			call = CommandCall();
			if (isOk) nextStep++;
			else isDone = true;
		}
	}

	bool CommandScript::Run(const EditorCommandList& _commands, const Step& _step)
	{
		if (call.finish)
		{
			const Function<bool(CommandCall&)> finish = Move(call.finish);
			call.finish = nullptr;
			call.framesToWait = 0;
			return finish(call);
		}

		if (!_step.resultName.IsEmpty() && FindNamed(_step.resultName) != nullptr)
		{
			call.error = "there is an @" + _step.resultName + " already";
			return false;
		}
		call.arguments = _step.arguments;
		return ReplaceNames(_commands, _step, call.arguments, call.error) && _commands.Run(_step.command, call);
	}

	bool CommandScript::NameResult(const Step& _step)
	{
		if (_step.resultName.IsEmpty()) return true;

		const String id = call.result.Find("entity").AsString();
		if (id.IsEmpty())
		{
			call.error = _step.command + " doesn't return an entity to name with \"as\"";
			return false;
		}
		entities.Add({ _step.resultName, id });
		return true;
	}

	void CommandScript::AddResult(const Step& _step, bool _isOk)
	{
		DataValue result;
		result.Set("line", _step.line);
		result.Set("do", _step.command);
		result.Set("ok", _isOk);
		result.Set("frame", callFrame);
		if (!_isOk)
		{
			result.Set("error", call.error);
			error = name + ":" + ToString(_step.line) + ": " + call.error;
		}
		else if (!call.result.IsNull()) result.Set("result", call.result);
		results.Add(Move(result));
	}

	// 엔티티를 받는 인자의 "@box"를 ID로 바꾼다. 다른 인자의 글자는 그대로 둔다
	bool CommandScript::ReplaceNames(const EditorCommandList& _commands, const Step& _step, DataValue& _arguments, String& _outError) const
	{
		const EditorCommand* command = _commands.Find(_step.command);
		if (command == nullptr) return true;   // 부를 때 실패한다

		for (const CommandParameter& parameter : command->parameters)
		{
			const String text = _arguments.Find(parameter.name).AsString();
			if (parameter.type != ParameterType::Entity || !text.StartsWith("@")) continue;

			const NamedEntity* entity = FindNamed(text.Substring(1));
			if (entity == nullptr)
			{
				_outError = "there is no " + text + ". Name the entity with \"as\" in the line that creates it";
				return false;
			}
			_arguments.Set(parameter.name, entity->id);
		}
		return true;
	}

	const CommandScript::NamedEntity* CommandScript::FindNamed(StringView _name) const
	{
		for (const NamedEntity& entity : entities)
		{
			if (entity.name == _name) return &entity;
		}
		return nullptr;
	}

	String CommandScript::GetPosition() const
	{
		return nextStep < steps.Size() ? name + ":" + ToString(steps[nextStep].line) : name;
	}
}
