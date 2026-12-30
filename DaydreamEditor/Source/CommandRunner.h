#pragma once

#include "CommandStep.h"

namespace Daydream
{
	// 명령을 하나씩 끝까지 실행한다. 그림이 나와야 끝나는 명령은 여러 프레임에 걸쳐 이어서 한다.
	// "as"로 붙인 이름은 이 객체가 없어질 때까지 쓸 수 있다.
	//
	//	while (!runner.IsWaiting(frame))
	//	{
	//		if (!runner.Run(commands, step, frame)) continue;   // 아직 끝나지 않았다
	//		...   // 결과를 쓰고 다음 명령으로 넘어간다
	//	}
	class CommandRunner
	{
	public:
		explicit CommandRunner(bool _isShared = false) : isShared(_isShared) {}   // 명령에 CommandCall::isShared로 알려 준다
		CommandRunner(const CommandRunner&) = delete;
		CommandRunner& operator=(const CommandRunner&) = delete;

		bool IsWaiting(UInt32 _frame) const { return _frame < nextFrame; }   // 화면을 더 그려야 한다. Run을 부르면 안 된다

		// 끝났으면 true. 실패해도 끝난 것이다. false면 같은 _step으로 다시 부른다
		bool Run(const EditorCommandList& _commands, const CommandStep& _step, UInt32 _frame);

		// 마지막으로 끝난 명령의 것
		bool IsOk() const { return isOk; }
		const String& GetError() const { return call.error; }
		void WriteResult(DataValue& _outResult) const;   // { "ok": true, "frame": 0, "result": { ... } }. 실패했으면 result 대신 error를 넣는다
	private:
		bool isShared;
		CommandCall call;         // finish가 있으면 아직 끝나지 않았다
		bool isOk = true;
		UInt32 startFrame = 0;    // call을 처음 부른 프레임
		UInt32 nextFrame = 0;     // 이 프레임까지 기다린다
		EntityNames names;
	};
}
