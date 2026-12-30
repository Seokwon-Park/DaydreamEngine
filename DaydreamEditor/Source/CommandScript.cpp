#include "DaydreamPCH.h"
#include "CommandScript.h"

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

			Line line;
			line.number = lineNumber;
			String message;
			if (!line.step.ReadLine(text, message))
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
		while (!isDone && !runner.IsWaiting(_frame))
		{
			if (nextLine == lines.Size())
			{
				isDone = true;
				return;
			}
			const Line& line = lines[nextLine];
			if (!runner.Run(_commands, line.step, _frame)) continue;

			DataValue result;
			result.Set("line", line.number);
			result.Set("do", line.step.command);
			runner.WriteResult(result);
			results.Add(Move(result));

			if (runner.IsOk()) nextLine++;
			else
			{
				error = GetPosition() + ": " + runner.GetError();
				isDone = true;
			}
		}
	}

	String CommandScript::GetPosition() const
	{
		return nextLine < lines.Size() ? name + ":" + ToString(lines[nextLine].number) : name;
	}
}
