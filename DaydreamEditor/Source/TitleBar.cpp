#include "TitleBar.h"

#include "TitleBarHitTest.h"

namespace Daydream
{
	namespace
	{
		constexpr Float32 ButtonWidth = 46.0f;   // Windows의 창 버튼과 같다
		constexpr Float32 IconSize = 16.0f;
		constexpr Reverie::Color CloseHoveredColor = Reverie::Color::FromBytes(196, 43, 28);
	}

	TitleBar::TitleBar(DaydreamWindow& _window, const Reverie::Context& _gui)
		: window(_window)
	{
		window.SetTitleBarHitTest([this, &_gui](Vector2 _position) { return FindTitleBarArea(_gui, captionId, maximizeButtonId, _position); });
	}

	TitleBar::~TitleBar()
	{
		window.SetTitleBarHitTest(nullptr);
	}

	void TitleBar::Draw(Reverie::Context& _gui, const Function<void()>& _drawMenu, StringView _status)
	{
		const Reverie::BoxScope bar(_gui, { .width = Reverie::Size::Grow(), .alignY = Reverie::Align::Center, .style = { .background = _gui.GetTheme().titleBar } });
		{
			const Reverie::BoxScope menu(_gui, {});   // 메뉴 바는 폭을 다 쓰므로 내용만큼만 차지하게 감싼다
			_drawMenu();
		}
		DrawCaption(_gui, _status);
		if (!window.HasCustomTitleBar()) return;

		const Reverie::Color hoveredColor = _gui.GetTheme().rowHovered;
		maximizeButtonId = _gui.GetId("##MaximizeWindow");
		if (DrawButton(_gui, _gui.GetId("##MinimizeWindow"), EditorIcon::MinimizeWindow, hoveredColor)) window.Minimize();
		if (DrawButton(_gui, maximizeButtonId, window.IsMaximized() ? EditorIcon::RestoreWindow : EditorIcon::MaximizeWindow, hoveredColor)) window.ToggleMaximize();
		if (DrawButton(_gui, _gui.GetId("##CloseWindow"), EditorIcon::CloseWindow, CloseHoveredColor)) window.Close();
	}

	void TitleBar::DrawCaption(Reverie::Context& _gui, StringView _status)
	{
		const Reverie::Theme& theme = _gui.GetTheme();
		captionId = _gui.GetId("##Caption");
		const Reverie::BoxScope caption(_gui,
			{
				.width = Reverie::Size::Grow(),
				.height = Reverie::Size::Grow(),
				.padding = Reverie::Padding::Symmetric(8.0f, 0.0f),
				.gap = 8.0f,
				.alignY = Reverie::Align::Center,
				.style = { .clip = true },   // 창이 좁으면 제목부터 잘리고 버튼은 남는다
			}, captionId);
		Reverie::Spacer(_gui);
		if (window.HasCustomTitleBar())
		{
			Reverie::Text(_gui, ToStdView(window.GetTitle()), _gui.GetInput().windowFocused ? theme.text : theme.textDim);
			Reverie::Spacer(_gui);
		}
		if (!_status.IsEmpty()) Reverie::Text(_gui, ToStdView(_status));
	}

	bool TitleBar::DrawButton(Reverie::Context& _gui, Reverie::WidgetId _id, EditorIcon _icon, Reverie::Color _hoveredColor)
	{
		// 키보드로는 고르지 않는다. OS의 창 버튼도 그렇고, 창 메뉴의 단축키가 따로 있다
		const Reverie::ButtonState state = _gui.ButtonBehavior(_id);
		const Reverie::Color background = state.held ? _gui.GetTheme().controlHeld : state.hovered ? _hoveredColor : Reverie::Transparent;
		const Reverie::BoxScope button(_gui,
			{
				.width = Reverie::Size::Fixed(ButtonWidth),
				.height = Reverie::Size::Grow(),
				.alignX = Reverie::Align::Center,
				.alignY = Reverie::Align::Center,
				.style = { .background = background },
			}, _id);
		DrawIcon(_gui, _icon, IconSize, _gui.GetTheme().text);
		return state.clicked;
	}
}
