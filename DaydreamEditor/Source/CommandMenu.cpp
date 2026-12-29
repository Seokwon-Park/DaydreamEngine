#include "CommandMenu.h"

#include "DialogQueue.h"
#include "Workspace.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	void CommandMenu::HandleShortcuts(Reverie::Context& _gui)
	{
		// 무언가를 끄는 중에 씬이 바뀌면 놓을 때까지의 변경이 섞인다
		if (_gui.GetActiveId() != Reverie::InvalidWidgetId) return;

		for (const EditorCommand& command : commands.GetCommands())
		{
			for (const Reverie::Shortcut& shortcut : command.shortcuts)
			{
				const DataValue arguments = GetArguments(command);
				if (CanRun(command, arguments) && _gui.TakeShortcut(shortcut, command.repeats)) Run(command, arguments);
			}
		}
	}

	bool CommandMenu::DrawItem(Reverie::Context& _gui, StringView _command)
	{
		const EditorCommand* command = commands.Find(_command);
		DAYDREAM_ASSERT(command != nullptr, "There is no such command!");
		return command != nullptr && Draw(_gui, *command, command->label, GetArguments(*command));
	}

	bool CommandMenu::DrawItem(Reverie::Context& _gui, StringView _command, const String& _label, const DataValue& _arguments)
	{
		const EditorCommand* command = commands.Find(_command);
		DAYDREAM_ASSERT(command != nullptr, "There is no such command!");
		return command != nullptr && Draw(_gui, *command, _label, _arguments);
	}

	bool CommandMenu::Draw(Reverie::Context& _gui, const EditorCommand& _command, const String& _label, const DataValue& _arguments)
	{
		// "Undo Change Parent###Undo". 글자가 바뀌어도 같은 메뉴다
		const String detail = _command.getDetail ? _command.getDetail() : String();
		const String label = _label + (detail.IsEmpty() ? "" : " ") + detail + "###" + _label;
		const Reverie::MenuItemDesc desc =
		{
			.shortcut = _command.shortcuts.IsEmpty() ? Reverie::Shortcut() : _command.shortcuts[0],
			.checked = _command.isChecked && _command.isChecked(),
			.enabled = CanRun(_command, _arguments),
		};
		return Reverie::MenuItem(_gui, ToStdView(label), desc) && Run(_command, _arguments);
	}

	DataValue CommandMenu::GetArguments(const EditorCommand& _command) const
	{
		DataValue arguments;
		if (workspace.GetSelection().IsNull()) return arguments;

		for (const CommandParameter& parameter : _command.parameters)
		{
			if (parameter.isRequired && parameter.type == ParameterType::Entity) arguments.Set(parameter.name, workspace.GetSelection().ToString());
		}
		return arguments;
	}

	bool CommandMenu::CanRun(const EditorCommand& _command, const DataValue& _arguments) const
	{
		for (const CommandParameter& parameter : _command.parameters)
		{
			if (parameter.isRequired && !_arguments.Contains(parameter.name)) return false;
		}
		return _command.IsEnabled();
	}

	bool CommandMenu::Run(const EditorCommand& _command, const DataValue& _arguments)
	{
		CommandCall call;
		call.arguments = _arguments;
		if (_command.run(call)) return true;

		dialogs.ShowError(_command.label + " failed", call.error);
		return false;
	}
}
