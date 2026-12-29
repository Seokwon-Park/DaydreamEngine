#pragma once

#include "Daydream.h"

#include "ReverieGUI/Shortcut.h"

namespace Reverie { class Context; }

namespace Daydream
{
	// 메뉴나 단축키로 실행하는 것 하나
	struct EditorCommand
	{
		String name;          // 코드에서 찾는 이름. "SaveScene"
		String label;         // 메뉴에 보이는 글자. "Save Scene"
		String description;
		Array<Reverie::Shortcut> shortcuts;   // 메뉴에는 첫 번째 것이 보인다
		bool repeats = false;                 // 단축키를 누르고 있으면 반복한다
		Function<void()> run;
		Function<bool()> isEnabled;    // 없으면 언제나 실행할 수 있다
		Function<bool()> isChecked;    // 켜고 끄는 것이면 메뉴에 체크로 보인다
		Function<String()> getDetail;  // 메뉴의 글자 뒤에 붙는다. "Undo" 뒤의 "Change Parent"
	};

	// 에디터의 명령을 한곳에 적은 목록. 메뉴와 단축키가 이것을 쓴다. 씬을 고치는 함수는 Commands.h에 있고 여기서 부른다
	class EditorCommandList
	{
	public:
		// 이름이나 단축키가 이미 있는 것과 겹치면 안 된다
		void Add(EditorCommand _command);

		const Array<EditorCommand>& GetCommands() const { return commands; }
		const EditorCommand* Find(StringView _name) const;   // 없으면 nullptr

		// 눌린 단축키의 명령을 실행한다. 프레임마다 한 번, 메뉴와 패널보다 먼저 부른다
		void HandleShortcuts(Reverie::Context& _gui) const;
		// 메뉴 안에서 부른다. 눌러서 실행했으면 true
		bool DrawMenuItem(Reverie::Context& _gui, StringView _name) const;
	private:
		Array<EditorCommand> commands;
	};
}
