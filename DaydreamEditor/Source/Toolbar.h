#pragma once

#include "EditorCommandList.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class CommandMenu;
	enum class EditorIcon;

	struct ToolbarButton
	{
		String command;   // 누르면 부르는 명령의 이름
		EditorIcon icon;
	};

	// 메뉴 바 아래에 버튼을 놓는 줄. 버튼은 묶음으로 나뉘고, 묶음마다 켜고 끌 수 있다. 모두 끄면 줄이 없어진다.
	//
	//	toolbar.AddGroup("Play", { { "Play", EditorIcon::Play }, { "Stop", EditorIcon::Stop } });
	class Toolbar
	{
	public:
		void AddGroup(const String& _name, Array<ToolbarButton> _buttons);   // 넣은 순서대로 왼쪽부터 놓인다
		// 묶음을 켜고 끄는 명령을 넣는다. "Play"면 "ShowPlayToolbar"다. AddGroup을 다 한 뒤에 부른다. 이 객체는 _commands보다 오래 살아야 하고, 옮기면 안 된다
		void AddCommands(EditorCommandList& _commands);

		// 켠 것이 아니라 끈 것을 저장한다. 그래야 나중에 만든 묶음이 처음부터 보인다. 없는 이름은 무시한다
		void SetHiddenGroups(const Array<String>& _names);
		Array<String> GetHiddenGroups() const;

		// ToolbarDrawing.cpp
		void Draw(Reverie::Context& _gui, CommandMenu& _commandMenu) const;       // 우클릭하면 DrawMenu의 메뉴가 열린다
		void DrawMenu(Reverie::Context& _gui, CommandMenu& _commandMenu) const;   // 메뉴 안에서 부른다. 묶음마다 켜고 끄는 항목
	private:
		struct Group
		{
			String name;
			Array<ToolbarButton> buttons;
			bool isVisible = true;
		};

		static String GetCommandName(const Group& _group) { return "Show" + _group.name + "Toolbar"; }

		Array<Group> groups;
	};
}
