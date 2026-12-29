#include "EditorCommandList.h"

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		bool IsEnabled(const EditorCommand& _command)
		{
			return !_command.isEnabled || _command.isEnabled();
		}
	}

	void EditorCommandList::Add(EditorCommand _command)
	{
		DAYDREAM_ASSERT(_command.run, "A command needs a function to run!");
		DAYDREAM_ASSERT(Find(_command.name) == nullptr, "Two commands have the same name!");
		for ([[maybe_unused]] const EditorCommand& other : commands)
		{
			for ([[maybe_unused]] const Reverie::Shortcut& shortcut : _command.shortcuts)
			{
				DAYDREAM_ASSERT(!other.shortcuts.Contains(shortcut), "Two commands have the same shortcut!");
			}
		}
		commands.Add(Move(_command));
	}

	const EditorCommand* EditorCommandList::Find(StringView _name) const
	{
		for (const EditorCommand& command : commands)
		{
			if (command.name == _name) return &command;
		}
		return nullptr;
	}

	void EditorCommandList::HandleShortcuts(Reverie::Context& _gui) const
	{
		// 무언가를 끄는 중에 씬이 바뀌면 놓을 때까지의 변경이 섞인다
		if (_gui.GetActiveId() != Reverie::InvalidWidgetId) return;

		for (const EditorCommand& command : commands)
		{
			for (const Reverie::Shortcut& shortcut : command.shortcuts)
			{
				if (IsEnabled(command) && _gui.TakeShortcut(shortcut, command.repeats)) command.run();
			}
		}
	}

	bool EditorCommandList::DrawMenuItem(Reverie::Context& _gui, StringView _name) const
	{
		const EditorCommand* command = Find(_name);
		DAYDREAM_ASSERT(command != nullptr, "There is no such command!");
		if (command == nullptr) return false;

		// "Undo Change Parent###Undo". 글자가 바뀌어도 같은 메뉴다
		const String detail = command->getDetail ? command->getDetail() : String();
		const String label = command->label + (detail.IsEmpty() ? "" : " ") + detail + "###" + command->name;
		const Reverie::Shortcut shortcut = command->shortcuts.IsEmpty() ? Reverie::Shortcut() : command->shortcuts[0];
		const bool isChecked = command->isChecked && command->isChecked();
		if (!Reverie::MenuItem(_gui, ToStdView(label), { .shortcut = shortcut, .checked = isChecked, .enabled = IsEnabled(*command) })) return false;

		command->run();
		return true;
	}
}
