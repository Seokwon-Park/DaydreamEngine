#include "DialogQueue.h"

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	void DialogQueue::Show(Dialog _dialog)
	{
		DAYDREAM_ASSERT(!_dialog.buttons.IsEmpty(), "A dialog without a button can't be closed");
		for (Dialog& dialog : dialogs)
		{
			if (dialog.title == _dialog.title && dialog.message == _dialog.message)
			{
				dialog.buttons = Move(_dialog.buttons);
				return;
			}
		}
		dialogs.Add(Move(_dialog));
	}

	void DialogQueue::ShowError(const String& _title, const String& _message)
	{
		DAYDREAM_ERROR("{0}: {1}", _title, _message);
		Show({ .title = _title, .message = _message, .buttons = { { "OK", Reverie::ModalKey::EnterOrEscape } } });
	}

	void DialogQueue::Draw(Reverie::Context& _gui)
	{
		if (dialogs.IsEmpty()) return;

		const Dialog& dialog = dialogs[0];
		const DialogButton* clicked = nullptr;
		_gui.OpenModal(_gui.GetId("Dialog"));   // 이미 떠 있으면 아무 일도 없다
		if (const Reverie::ModalScope modal(_gui, "Dialog", { .title = ToStdView(dialog.title) }); modal)
		{
			Reverie::TextWrapped(_gui, ToStdView(dialog.message));
			const Reverie::BoxScope row(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
			Reverie::Spacer(_gui);
			for (const DialogButton& button : dialog.buttons)
			{
				if (Reverie::ModalButton(_gui, ToStdView(button.label), button.key)) clicked = &button;
			}
			if (clicked) modal.Close();
		}
		if (!clicked) return;

		const Function<void()> action = clicked->action;
		dialogs.RemoveAt(0);
		if (action) action();   // 여기서 다른 창을 띄워도 된다
	}
}
