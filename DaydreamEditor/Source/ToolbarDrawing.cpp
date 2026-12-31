#include "Toolbar.h"

#include "CommandMenu.h"
#include "ReverieGUI/ReverieGUI.h"

// ReverieGUI로 그린다. Tests/IO에서 Toolbar.cpp를 빌드할 수 있게 나눠 둔다
namespace Daydream
{
	namespace
	{
		void DrawLine(Reverie::Context& _gui)
		{
			const Reverie::BoxScope line(_gui, { .width = Reverie::Size::Fixed(1.0f), .height = Reverie::Size::Fixed(16.0f), .style = { .background = _gui.GetTheme().controlHovered } });
		}
	}

	void Toolbar::Draw(Reverie::Context& _gui, CommandMenu& _commandMenu) const
	{
		if (GetHiddenGroups().Size() == groups.Size()) return;

		_gui.PushId("Toolbar");
		const Reverie::WidgetId barId = _gui.GetId("##Bar");
		{
			const Reverie::BoxScope bar(_gui,
				{
					.width = Reverie::Size::Grow(),
					.padding = Reverie::Padding::Symmetric(4.0f, 2.0f),
					.gap = 6.0f,
					.alignY = Reverie::Align::Center,
					.style = { .background = _gui.GetTheme().titleBar, .clip = true },
				}, barId);
			bool isFirst = true;
			for (const Group& group : groups)
			{
				if (!group.isVisible) continue;
				if (!isFirst) DrawLine(_gui);
				isFirst = false;

				const Reverie::BoxScope buttons(_gui, { .gap = 2.0f });
				for (const ToolbarButton& button : group.buttons) _commandMenu.DrawButton(_gui, button.command, button.icon);
			}
		}

		if (_gui.IsRightClicked(barId)) _gui.OpenPopup(_gui.GetId("Groups"));
		if (const Reverie::PopupScope popup(_gui, "Groups", { .minWidth = 140.0f }); popup) DrawMenu(_gui, _commandMenu);
		_gui.PopId();
	}

	void Toolbar::DrawMenu(Reverie::Context& _gui, CommandMenu& _commandMenu) const
	{
		for (const Group& group : groups) _commandMenu.DrawItem(_gui, GetCommandName(group));
	}
}
