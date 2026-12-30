#pragma once

#include <Daydream.h>
#include "ReverieGUI/Modal.h"

namespace Daydream
{
	struct DialogButton
	{
		String label;
		Reverie::ModalKey key = Reverie::ModalKey::None;   // 이 버튼을 누르는 것과 같은 키
		Function<void()> action = nullptr;                 // 누르면 할 일. 창이 닫힌 뒤에 부른다
	};

	struct Dialog
	{
		String title;
		String message;
		Array<DialogButton> buttons;
	};

	// 사용자가 답해야 하는 창을 한 번에 하나씩 보여 준다. 떠 있는 동안 에디터의 나머지는 반응하지 않는다.
	// 부른 쪽은 답을 기다리지 않는다. 답을 받은 뒤에 할 일은 버튼에 넣는다.
	//
	//	dialogs.Show({ .title = "Delete", .message = "Delete Rock.png?", .buttons =
	//	{
	//		{ "Delete", Reverie::ModalKey::Enter, [this]() { Delete(); } },
	//		{ "Cancel", Reverie::ModalKey::Escape },
	//	} });
	class DialogQueue
	{
	public:
		void Show(Dialog _dialog);   // 제목과 내용이 같은 창이 이미 있으면 새로 띄우지 않고 버튼만 바꾼다
		void ShowError(const String& _title, const String& _message);   // 로그에도 남긴다

		String GetTitle() const { return dialogs.IsEmpty() ? String() : dialogs[0].title; }   // 떠 있는 창. 없으면 비어 있다
		void Draw(Reverie::Context& _gui);   // 다른 것을 모두 그린 뒤에 매 프레임 부른다
	private:
		Array<Dialog> dialogs;   // 맨 앞의 것이 떠 있다
	};
}
