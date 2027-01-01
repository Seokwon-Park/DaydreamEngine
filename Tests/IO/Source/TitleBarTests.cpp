#include "ReverieGUI/ReverieGUI.h"

#include "TestFramework.h"
#include "TitleBarHitTest.h"

using namespace Daydream;
using Reverie::Size;

namespace
{
	// 맨 위에 높이 30인 제목 줄이 있는 398x300 화면. 왼쪽부터 메뉴 60, 끄는 자리 200, 최소화, 최대화, 닫기가 46씩이다
	struct Screen
	{
		Reverie::Context context;
		Reverie::WidgetId caption = Reverie::InvalidWidgetId;
		Reverie::WidgetId maximizeButton = Reverie::InvalidWidgetId;
		float scale = 1.0f;
		bool opensPopup = false;
		bool hasWindow = false;

		explicit Screen(float _scale = 1.0f)
			: scale(_scale)
		{
			context.SetScale(scale);
			DrawFrame();
			DrawFrame();
		}

		void DrawFrame()
		{
			context.BeginFrame(0.016f, { 398.0f * scale, 300.0f * scale });
			context.BeginLayout("Main", context.GetDisplayRect());
			AddBox("Menu", 60.0f);
			caption = AddBox("Caption", 200.0f, false);
			AddBox("Minimize", 46.0f);
			maximizeButton = AddBox("Maximize", 46.0f);
			AddBox("Close", 46.0f);
			context.EndLayout();

			if (opensPopup) context.OpenPopup(context.GetId("Popup"), { 0.0f, 100.0f, 10.0f, 10.0f });
			opensPopup = false;
			if (const Reverie::PopupScope popup(context, "Popup"); popup) Reverie::Separator(context);
			if (hasWindow) const Reverie::WindowScope window(context, "Window", { .rect = { 200.0f, 10.0f, 120.0f, 100.0f } });
			context.EndFrame();
		}

		Reverie::WidgetId AddBox(const char* _name, float _width, bool _isButton = true)
		{
			const Reverie::WidgetId id = context.GetId(_name);
			if (_isButton) (void)context.ButtonBehavior(id);
			const Reverie::BoxScope box(context, { .width = Size::Fixed(_width), .height = Size::Fixed(30.0f), .padding = {}, .style = {} }, id);
			return id;
		}

		TitleBarArea Find(float _x, float _y) const { return FindTitleBarArea(context, caption, maximizeButton, { _x, _y }); }
	};
}

TEST(TitleBar, FindsAreas)
{
	const Screen screen;
	CHECK(screen.Find(30.0f, 15.0f) == TitleBarArea::None);              // 메뉴
	CHECK(screen.Find(60.0f, 0.0f) == TitleBarArea::Caption);
	CHECK(screen.Find(259.0f, 29.0f) == TitleBarArea::Caption);
	CHECK(screen.Find(280.0f, 15.0f) == TitleBarArea::None);             // 최소화
	CHECK(screen.Find(330.0f, 15.0f) == TitleBarArea::MaximizeButton);
	CHECK(screen.Find(375.0f, 15.0f) == TitleBarArea::None);             // 닫기
	CHECK(screen.Find(160.0f, 30.0f) == TitleBarArea::None);             // 제목 줄 아래
}

TEST(TitleBar, TakesScreenPixels)
{
	const Screen screen(2.0f);
	CHECK(screen.Find(110.0f, 30.0f) == TitleBarArea::None);
	CHECK(screen.Find(130.0f, 59.0f) == TitleBarArea::Caption);
	CHECK(screen.Find(660.0f, 30.0f) == TitleBarArea::MaximizeButton);
	CHECK(screen.Find(330.0f, 61.0f) == TitleBarArea::None);
}

TEST(TitleBar, KeepsMaximizeButtonWhileHovered)
{
	Screen screen;
	screen.context.AddMousePosition({ 330.0f, 15.0f });
	screen.DrawFrame();
	screen.DrawFrame();
	CHECK(screen.context.GetHoveredId() == screen.maximizeButton);
	CHECK(screen.Find(330.0f, 15.0f) == TitleBarArea::MaximizeButton);
}

TEST(TitleBar, LeavesMouseToOpenPopup)
{
	Screen screen;
	screen.opensPopup = true;
	screen.DrawFrame();
	screen.DrawFrame();
	CHECK(screen.Find(160.0f, 15.0f) == TitleBarArea::None);
	CHECK(screen.Find(330.0f, 15.0f) == TitleBarArea::None);

	screen.context.CloseAllPopups();
	screen.DrawFrame();
	CHECK(screen.Find(160.0f, 15.0f) == TitleBarArea::Caption);
	CHECK(screen.Find(330.0f, 15.0f) == TitleBarArea::MaximizeButton);
}

TEST(TitleBar, LeavesMouseToWindowOnTop)
{
	Screen screen;
	screen.hasWindow = true;
	screen.DrawFrame();
	screen.DrawFrame();
	CHECK(screen.Find(230.0f, 20.0f) == TitleBarArea::None);
	CHECK(screen.Find(230.0f, 2.0f) == TitleBarArea::Caption);    // 창보다 위
	CHECK(screen.Find(100.0f, 20.0f) == TitleBarArea::Caption);   // 창의 왼쪽
}
