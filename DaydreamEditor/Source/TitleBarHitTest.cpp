#include "TitleBarHitTest.h"

namespace Daydream
{
	TitleBarArea FindTitleBarArea(const Reverie::Context& _gui, Reverie::WidgetId _caption, Reverie::WidgetId _maximizeButton, Reverie::Vec2 _position)
	{
		const Reverie::Vec2 point(_position.x / _gui.GetScale(), _position.y / _gui.GetScale());
		const auto contains = [&_gui, point](Reverie::WidgetId _id)
			{
				const std::optional<Reverie::LayoutRect> box = _gui.GetLayoutRect(_id);
				return box && box->visible.Contains(point);
			};

		if (contains(_maximizeButton))
		{
			// 마우스가 이미 올라간 버튼은 WantsMouse도 참이다. 가려져 있으면 올라갈 수 없다
			const bool isCovered = _gui.GetHoveredId() != _maximizeButton && _gui.WantsMouse(_position);
			return isCovered ? TitleBarArea::None : TitleBarArea::MaximizeButton;
		}
		if (contains(_caption) && !_gui.WantsMouse(_position)) return TitleBarArea::Caption;
		return TitleBarArea::None;
	}
}
