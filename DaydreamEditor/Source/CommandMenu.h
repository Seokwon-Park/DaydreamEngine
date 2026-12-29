#pragma once

#include "EditorCommandList.h"

namespace Reverie { class Context; }

namespace Daydream
{
	class DialogQueue;
	class Workspace;

	// 명령을 메뉴와 단축키로 부른다. 꼭 필요한 엔티티 인자에는 선택한 엔티티를 넣는다. 실패하면 이유를 창으로 보여 준다
	class CommandMenu
	{
	public:
		// 모두 이것보다 오래 살아야 한다
		CommandMenu(const EditorCommandList& _commands, const Workspace& _workspace, DialogQueue& _dialogs)
			: commands(_commands), workspace(_workspace), dialogs(_dialogs) {}

		// 프레임마다 한 번, 메뉴와 패널보다 먼저 부른다
		void HandleShortcuts(Reverie::Context& _gui);
		// 메뉴 안에서 부른다. 눌러서 실행했으면 true
		bool DrawItem(Reverie::Context& _gui, StringView _command);
		// 같은 명령을 다른 인자로 부르는 항목
		bool DrawItem(Reverie::Context& _gui, StringView _command, const String& _label, const DataValue& _arguments);
	private:
		bool Draw(Reverie::Context& _gui, const EditorCommand& _command, const String& _label, const DataValue& _arguments);
		DataValue GetArguments(const EditorCommand& _command) const;
		bool CanRun(const EditorCommand& _command, const DataValue& _arguments) const;
		bool Run(const EditorCommand& _command, const DataValue& _arguments);

		const EditorCommandList& commands;
		const Workspace& workspace;
		DialogQueue& dialogs;
	};
}
