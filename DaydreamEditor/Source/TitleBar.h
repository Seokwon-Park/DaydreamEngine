#pragma once

#include <Daydream.h>
#include "EditorIcons.h"
#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	// 에디터가 직접 그리는 제목 줄. 왼쪽부터 메뉴, 창 제목, 창 버튼 세 개다.
	// 제목 줄을 OS가 그리는 창이면 제목과 버튼을 빼고 메뉴만 그린다
	class TitleBar
	{
	public:
		// 둘 다 이것보다 오래 살아야 한다
		TitleBar(DaydreamWindow& _window, const Reverie::Context& _gui);
		~TitleBar();

		TitleBar(const TitleBar&) = delete;
		TitleBar& operator=(const TitleBar&) = delete;

		// 세로로 놓는 레이아웃의 맨 위에서 부른다. _drawMenu는 메뉴 바를 그리고, _status는 버튼 옆에 보인다
		void Draw(Reverie::Context& _gui, const Function<void()>& _drawMenu, StringView _status);
	private:
		void DrawCaption(Reverie::Context& _gui, StringView _status);
		bool DrawButton(Reverie::Context& _gui, Reverie::WidgetId _id, EditorIcon _icon, Reverie::Color _hoveredColor);   // 눌렀으면 true

		DaydreamWindow& window;
		Reverie::WidgetId captionId = Reverie::InvalidWidgetId;          // 끌 수 있는 자리
		Reverie::WidgetId maximizeButtonId = Reverie::InvalidWidgetId;
	};
}
