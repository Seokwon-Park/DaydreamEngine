#include "DaydreamPCH.h"
#include "CommandScript.h"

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
			const StringView text = end == StringView::InvalidIndex ? _text : _text.Left(end);
			_text = end == StringView::InvalidIndex ? StringView() : _text.Substring(end + 1);
			lineNumber++;
			if (text.Trim().IsEmpty()) continue;

			DataValue data;
			Line line;
			line.number = lineNumber;
			String message;
			if (!ReadJson(text, data, message))
			{
				const StringView lineInMessage = " (line 1)";   // 한 줄씩 읽으므로 언제나 1이다. 진짜 줄은 앞에 붙인다
				if (message.EndsWith(lineInMessage)) message = String(StringView(message).Left(message.Size() - lineInMessage.Size()));
			}
			else line.step.Read(data, message);

			if (!message.IsEmpty())
			{
				_outError = name + ":" + ToString(lineNumber) + ": " + message;
				return false;
			}
			lines.Add(Move(line));
		}
		return true;
	}

	void CommandScript::Update(const EditorCommandList& _commands, UInt32 _frame)
	{
		while (!isDone && _frame >= nextFrame)
		{
			if (nextLine == lines.Size())
			{
				isDone = true;
				return;
			}
			const Line& line = lines[nextLine];
			if (!call.finish) callFrame = _frame;
			bool isOk = Run(_commands, line.step);
			nextFrame = _frame + call.framesToWait;
			if (isOk && call.finish) continue;

			isOk = isOk && line.step.NameResult(names, call);
			AddResult(line, isOk);
			call = CommandCall();
			if (isOk) nextLine++;
			else isDone = true;
		}
	}

	bool CommandScript::Run(const EditorCommandList& _commands, const CommandStep& _step)
	{
		if (call.finish)
		{
			const Function<bool(CommandCall&)> finish = Move(call.finish);
			call.finish = nullptr;
			call.framesToWait = 0;
			return finish(call);
		}

		return _step.Run(_commands, names, call);
	}

	void CommandScript::AddResult(const Line& _line, bool _isOk)
	{
		DataValue result;
		result.Set("line", _line.number);
		result.Set("do", _line.step.command);
		result.Set("ok", _isOk);
		result.Set("frame", callFrame);
		if (!_isOk)
		{
			result.Set("error", call.error);
			error = name + ":" + ToString(_line.number) + ": " + call.error;
		}
		else if (!call.result.IsNull()) result.Set("result", call.result);
		results.Add(Move(result));
	}

	String CommandScript::GetPosition() const
	{
		return nextLine < lines.Size() ? name + ":" + ToString(lines[nextLine].number) : name;
	}
}
