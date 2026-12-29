#pragma once

#include "CommandStep.h"

namespace Daydream
{
	// 한 줄에 명령 하나를 JSON으로 적은 스크립트. 위에서부터 실행하고, 하나가 실패하면 거기서 멈춘다.
	//
	//	{ "do": "CreateEntity", "name": "Box", "as": "box" }
	//	{ "do": "SetField", "entity": "@box", "component": "Transform", "field": "local", "value": { "position": [0, 2, 0] } }
	//	{ "do": "WaitFrames", "count": 3 }
	//
	// 명령의 형식은 CommandStep이 안다. 여러 줄을 한 번에 되돌리려면 한 줄의 Group에 넣는다
	class CommandScript
	{
	public:
		// _name은 오류에 보이는 파일 이름. 읽을 수 없는 줄이 하나라도 있으면 아무것도 실행하지 않도록 먼저 모두 읽는다
		bool Read(const String& _name, StringView _text, String& _outError);

		// 프레임마다 화면을 그리기 전에 부른다. 기다리는 명령이 나올 때까지 실행한다
		void Update(const EditorCommandList& _commands, UInt32 _frame);

		bool IsDone() const { return isDone; }                  // 끝까지 실행했거나 실패했다
		const String& GetError() const { return error; }        // "box.jsonl:3: there is no command Foo". 실패하지 않았으면 비어 있다
		String GetPosition() const;                             // 다음에 실행할 줄. "box.jsonl:3"

		// 실행한 명령마다 하나씩: { "line": 1, "do": "CreateEntity", "ok": true, "frame": 0, "result": { ... } }. 실패했으면 result 대신 error가 있다
		const DataValue& GetResults() const { return results; }
	private:
		struct Line
		{
			UInt32 number;
			CommandStep step;
		};

		bool Run(const EditorCommandList& _commands, const CommandStep& _step);   // 기다리던 명령이면 마저 한다
		void AddResult(const Line& _line, bool _isOk);

		String name;
		Array<Line> lines;      // 빈 줄은 없다
		UInt32 nextLine = 0;
		UInt32 nextFrame = 0;   // 이 프레임까지 기다린다
		CommandCall call;       // lines[nextLine]을 부른 것. finish가 있으면 아직 끝나지 않았다
		UInt32 callFrame = 0;   // 부른 프레임
		bool isDone = false;
		String error;
		DataValue results = DataValue::MakeList();
		EntityNames names;
	};
}
