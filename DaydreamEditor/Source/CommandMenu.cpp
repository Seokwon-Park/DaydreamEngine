#include "CommandMenu.h"

#include "DialogQueue.h"
#include "EditorIcons.h"
#include "Workspace.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 IconSize = 16.0f;

		// "Undo Change Parent (Ctrl+Z)"
		String GetTooltip(const EditorCommand& _command)
		{
			String text = _command.label;
			if (const String detail = _command.getDetail ? _command.getDetail() : String(); !detail.IsEmpty()) text += " " + detail;
			if (!_command.shortcuts.IsEmpty()) text += " (" + ToString(Reverie::ToText(_command.shortcuts[0])) + ")";
			if (const String obstacle = _command.GetObstacle(); !obstacle.IsEmpty()) text += ": " + obstacle;
			return text;
		}
	}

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

	bool CommandMenu::DrawButton(Reverie::Context& _gui, StringView _command, EditorIcon _icon)
	{
		const EditorCommand* command = commands.Find(_command);
		DAYDREAM_ASSERT(command != nullptr, "There is no such command!");
		if (command == nullptr) return false;

		const DataValue arguments = GetArguments(*command);
		const bool canRun = CanRun(*command, arguments);
		const bool isChecked = command->isChecked && command->isChecked();

		// 키보드로는 고르지 않는다. 눌러도 포커스가 남아 있어서 하던 일을 이어서 할 수 있고, 키보드로는 메뉴와 단축키를 쓰면 된다
		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::WidgetId id = _gui.GetId(ToStdView(_command));
		const Reverie::ButtonState state = _gui.ButtonBehavior(id);
		Reverie::Color background = Reverie::Transparent;
		if (isChecked) background = theme.selection;
		else if (canRun && state.held) background = theme.controlHeld;
		else if (canRun && state.hovered) background = theme.rowHovered;
		const Reverie::Color dimColor = Reverie::Color::FromBytes(theme.textDim.R(), theme.textDim.G(), theme.textDim.B(), 110);
		{
			const Reverie::BoxScope button(_gui, { .padding = Reverie::Padding::All(4.0f), .style = { .background = background, .rounding = theme.rounding } }, id);
			DrawIcon(_gui, _icon, IconSize, canRun ? theme.text : dimColor);
		}
		Reverie::Tooltip(_gui, ToStdView(GetTooltip(*command)));
		return state.clicked && canRun && Run(*command, arguments);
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
		const Array<EntityId>& selection = workspace.GetSelectedEntities();
		if (selection.IsEmpty()) return arguments;

		for (const CommandParameter& parameter : _command.parameters)
		{
			if (!parameter.isRequired) continue;
			if (parameter.type == ParameterType::Entity || (parameter.type == ParameterType::Entities && selection.Size() == 1))
			{
				arguments.Set(parameter.name, workspace.GetSelection().ToString());
			}
			else if (parameter.type == ParameterType::Entities)
			{
				DataValue list = DataValue::MakeList();
				for (EntityId id : selection) list.Add(id.ToString());
				arguments.Set(parameter.name, Move(list));
			}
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
