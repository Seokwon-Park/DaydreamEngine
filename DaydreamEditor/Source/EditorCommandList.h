#pragma once

#include "ReverieGUI/Shortcut.h"
#include "DaydreamMath/DaydreamMath.h"

#include "Base/Data/DataValue.h"
#include "Daydream/Asset/AssetHandle.h"
#include "Daydream/Scene/EntityId.h"

namespace Daydream
{
	class EntityNames;

	enum class ParameterType
	{
		Entity,   // EntityId를 쓴 글자. "5f0c1d9ab37e4821"
		Entities, // Entity 하나이거나, 비어 있지 않은 목록
		Asset,    // AssetHandle을 쓴 글자
		String,
		Bool,
		Count,    // 1 이상의 정수
		Vector3,  // 숫자 셋의 목록
		Commands, // CommandStep으로 읽을 명령들의 목록. 비어 있으면 안 된다
		Value,    // null까지 무엇이든 된다. 명령이 검사한다
	};

	struct CommandParameter
	{
		String name;
		ParameterType type;
		String description;
		bool isRequired;
	};

	// 명령을 한 번 부를 때 주고받는 것
	struct CommandCall
	{
		DataValue arguments;   // { "entity": "5f0c1d9ab37e4821", "name": "Sun" }
		DataValue result;      // 돌려줄 것이 없으면 null
		String error;          // 실패한 이유
		bool isShared = false;   // 사람이 쓰고 있는 에디터에 다른 프로그램이 보낸 것이다. 사람이 한 일을 버리면 안 된다
		EntityNames* names = nullptr;   // 스크립트에서 "as"로 붙인 이름들. 다른 곳에서 불렀으면 nullptr. 명령 안에서 다른 명령을 부를 때 쓴다
		UInt32 framesToWait = 0;   // 스크립트는 이만큼 그린 뒤에 finish나 다음 명령을 부른다
		// 그림을 그려야 끝나는 명령이 나머지 일을 여기에 넣는다. run처럼 결과나 이유를 쓰고, framesToWait와 finish를 다시 정하면 또 기다린다.
		// 스크립트만 부르므로 메뉴나 단축키가 있는 명령은 쓰지 않는다
		Function<bool(CommandCall&)> finish;

		// 부르기 전에 종류를 검사하므로 그대로 써도 된다. 적지 않은 인자면 null, 빈 글자, false, 0이다
		EntityId GetEntity(StringView _name) const;
		Array<EntityId> GetEntities(StringView _name) const;   // 하나만 주었으면 하나가 든 것. 적지 않았으면 비어 있다
		AssetHandle GetAsset(StringView _name) const;
		const String& GetString(StringView _name) const { return arguments.Find(_name).AsString(); }
		bool GetBool(StringView _name) const { return arguments.Find(_name).AsBool(); }
		UInt32 GetCount(StringView _name) const { return arguments.Find(_name).AsUInt(); }
		Vector3 GetVector3(StringView _name) const;
		const DataValue& GetValue(StringView _name) const { return arguments.Find(_name); }
	};

	struct EditorCommand
	{
		String name;    // "SaveScene". 코드와 스크립트가 찾는 이름
		String label;   // "Save Scene". 메뉴에 보이는 글자
		String description;
		Array<CommandParameter> parameters;
		Array<Reverie::Shortcut> shortcuts;   // 메뉴에는 첫 번째 것이 보인다
		bool repeats = false;
		bool isOnlyForPerson = false;
		bool isReadOnly = false;
		bool editsScene = false;
		Function<bool(CommandCall&)> run;     // 실패하면 이유를 error에 쓰고 false를 돌려준다. 그때는 아무것도 바뀌지 않아야 한다
		Function<bool()> isEnabled;
		Function<String()> findObstacle;
		Function<bool()> isChecked;
		Function<String()> getDetail;

		// EditorCommandList::Add에 이어서 필요한 것만 적는다
		EditorCommand& Label(const String& _label) { label = _label; return *this; }   // 적지 않으면 이름을 띄어 쓴 것이다
		EditorCommand& Description(const String& _description) { description = _description; return *this; }
		EditorCommand& Parameter(const String& _name, ParameterType _type, const String& _description = "");
		EditorCommand& OptionalParameter(const String& _name, ParameterType _type, const String& _description);   // 적지 않으면 어떻게 되는지 설명에 쓴다
		EditorCommand& Shortcut(Reverie::Shortcut _shortcut) { shortcuts.Add(_shortcut); return *this; }
		EditorCommand& Repeats() { repeats = true; return *this; }              // 단축키를 누르고 있으면 반복한다
		EditorCommand& OnlyForPerson() { isOnlyForPerson = true; return *this; }   // 메뉴와 단축키로만 부른다. 창을 띄우고 답을 기다리는 명령은 스크립트가 끝나지 않는다
		EditorCommand& ReadOnly() { isReadOnly = true; return *this; }          // 에디터의 상태를 바꾸지 않는다. 사람이 무언가를 하는 중에도 불러도 된다
		EditorCommand& EditsScene() { editsScene = true; return *this; }        // SceneEdit으로 씬을 고치기만 한다. Group에 넣을 수 있다
		EditorCommand& EnabledIf(Function<bool()> _isEnabled) { isEnabled = Move(_isEnabled); return *this; }
		// 지금 쓸 수 없는 이유를 돌려준다. 쓸 수 있으면 빈 글자. 메뉴에서는 흐리게 보이고, 스크립트와 AI는 이 이유를 받는다
		EditorCommand& BlockedBy(Function<String()> _findObstacle) { findObstacle = Move(_findObstacle); return *this; }
		EditorCommand& CheckedIf(Function<bool()> _isChecked) { isChecked = Move(_isChecked); return *this; }     // 켜고 끄는 것이면 메뉴에 체크로 보인다
		EditorCommand& Detail(Function<String()> _getDetail) { getDetail = Move(_getDetail); return *this; }      // 메뉴의 글자 뒤에 붙는다. "Undo" 뒤의 "Change Parent"

		String GetObstacle() const { return findObstacle ? findObstacle() : String(); }
		bool IsEnabled() const { return (!isEnabled || isEnabled()) && GetObstacle().IsEmpty(); }
	};

	// 에디터의 명령을 한곳에 적은 목록. 메뉴, 단축키(CommandMenu), 스크립트가 모두 이것을 쓴다.
	//
	//	commands.Add("SaveScene", [this] { SaveScene(); })
	//		.Shortcut("Ctrl+S")
	//		.Description("Save the scene to its file.");
	class EditorCommandList
	{
	public:
		// _run은 실패할 수 있으면 bool(CommandCall&), 아니면 void()다. 돌려준 것은 다음 Add까지만 쓸 수 있다
		template<typename F>
		EditorCommand& Add(const String& _name, F _run)
		{
			if constexpr (std::is_invocable_v<F&, CommandCall&>) return AddCommand(_name, Move(_run));
			else return AddCommand(_name, [run = Move(_run)](CommandCall&) { run(); return true; });
		}
		void CheckShortcuts() const;   // 두 명령의 단축키가 같으면 멈춘다. 다 넣은 뒤에 부른다

		const Array<EditorCommand>& GetCommands() const { return commands; }
		const EditorCommand* Find(StringView _name) const;   // 없으면 nullptr

		// 이름으로 부른다. 모르는 인자, 빠진 인자, 종류가 다른 인자가 있으면 부르지 않고 실패한다
		bool Run(StringView _name, CommandCall& _call) const;

		// 스크립트에서 부를 수 있는 명령의 이름, 설명, 인자
		DataValue Describe() const;
	private:
		EditorCommand& AddCommand(const String& _name, Function<bool(CommandCall&)> _run);

		Array<EditorCommand> commands;
	};
}
