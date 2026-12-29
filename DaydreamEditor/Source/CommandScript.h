#pragma once

#include "Base/Data/DataValue.h"
#include "Daydream/Scene/EntityId.h"
#include "EditorCommandList.h"

namespace Daydream
{
	// 한 줄에 명령 하나를 JSON으로 적은 스크립트. 위에서부터 실행하고, 하나가 실패하면 거기서 멈춘다.
	//
	//	{ "do": "CreateEntity", "name": "Box", "as": "box" }
	//	{ "do": "SetField", "entity": "@box", "component": "Transform", "field": "local", "value": { "position": [0, 2, 0] } }
	//	{ "do": "WaitFrames", "count": 3 }
	//
	// "do"는 명령의 이름이고 나머지는 인자다. "as"는 명령이 돌려준 엔티티에 이름을 붙인다. 다음 줄부터 "@box"로 쓴다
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
		struct Step
		{
			UInt32 line;
			String command;
			DataValue arguments;
			String resultName;   // "as"
		};

		struct NamedEntity
		{
			String name;
			String id;
		};

		bool ReadStep(const DataValue& _data, Step& _outStep, String& _outError) const;
		bool Run(const EditorCommandList& _commands, const Step& _step);   // 기다리던 명령이면 마저 한다
		bool NameResult(const Step& _step);
		void AddResult(const Step& _step, bool _isOk);
		bool ReplaceNames(const EditorCommandList& _commands, const Step& _step, DataValue& _arguments, String& _outError) const;
		const NamedEntity* FindNamed(StringView _name) const;

		String name;
		Array<Step> steps;
		UInt32 nextStep = 0;
		UInt32 nextFrame = 0;   // 이 프레임까지 기다린다
		CommandCall call;       // steps[nextStep]을 부른 것. finish가 있으면 아직 끝나지 않았다
		UInt32 callFrame = 0;   // 부른 프레임
		bool isDone = false;
		String error;
		DataValue results = DataValue::MakeList();
		Array<NamedEntity> entities;
	};
}
