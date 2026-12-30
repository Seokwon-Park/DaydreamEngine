#include "DaydreamPCH.h"
#include "CommandRunner.h"

namespace Daydream
{
	bool CommandRunner::Run(const EditorCommandList& _commands, const CommandStep& _step, UInt32 _frame)
	{
		DAYDREAM_ASSERT(!IsWaiting(_frame), "The last command is not drawn yet!");
		if (call.finish)
		{
			const Function<bool(CommandCall&)> finish = Move(call.finish);
			call.finish = nullptr;
			call.framesToWait = 0;
			isOk = finish(call);
		}
		else
		{
			call = CommandCall();
			call.isShared = isShared;
			startFrame = _frame;
			isOk = _step.Run(_commands, names, call);
		}
		nextFrame = _frame + call.framesToWait;
		if (isOk && call.finish) return false;

		call.finish = nullptr;
		isOk = isOk && _step.NameResult(names, call);
		return true;
	}

	void CommandRunner::WriteResult(DataValue& _outResult) const
	{
		_outResult.Set("ok", isOk);
		_outResult.Set("frame", startFrame);
		if (!isOk) _outResult.Set("error", call.error);
		else if (!call.result.IsNull()) _outResult.Set("result", call.result);
	}
}
