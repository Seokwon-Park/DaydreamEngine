#pragma once

#include "ReverieGUI/Context.h"

namespace Daydream
{
	// 값을 바꾸고 있는 위젯. 누르고 있는 것이나 글자를 치고 있는 칸이고, 없으면 0이다. Workspace::SetEditSource에 준다
	inline Reverie::WidgetId GetEditingWidget(const Reverie::Context& _gui)
	{
		if (_gui.GetActiveId() != Reverie::InvalidWidgetId) return _gui.GetActiveId();
		return _gui.WantsTextInput() ? _gui.GetFocusId() : Reverie::InvalidWidgetId;
	}

	class UIPanel
	{
	public:
		virtual ~UIPanel() = default;

		virtual void OnGuiRender(Reverie::Context& _gui) {}
	protected:
	private:
	};
}