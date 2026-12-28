#include "ConsolePanel.h"

#include <cmath>
#include <chrono>
#include <ctime>

#include "ReverieGUI/ReverieGUI.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 MaxLineCount = 2000;
		constexpr std::string_view LevelNames[] = { "Trace", "Info", "Warn", "Error", "Fatal" };   // LogLevel의 순서

		Reverie::Color GetLevelColor(const Reverie::Theme& _theme, LogLevel _level)
		{
			switch (_level)
			{
			case LogLevel::Trace: return _theme.textDim;
			case LogLevel::Warn:  return Reverie::Color::FromBytes(222, 184, 92);
			case LogLevel::Error:
			case LogLevel::Fatal: return Reverie::Color::FromBytes(232, 108, 98);
			default:              return _theme.text;
			}
		}
	}

	ConsolePanel::ConsolePanel()
	{
		Logger::AddSink(this);
	}

	ConsolePanel::~ConsolePanel()
	{
		// LogSink의 소멸자가 빼 줄 때는 이미 멤버가 사라진 뒤라서 늦다
		Logger::RemoveSink(this);
	}

	void ConsolePanel::Write(const LogRecord& _record)
	{
		const std::time_t seconds = std::chrono::system_clock::to_time_t(_record.time);
		std::tm local = {};
		localtime_s(&local, &seconds);
		std::string text(ToStdView(DreamTL::Format("[{:02}:{:02}:{:02}] {}: {}", local.tm_hour, local.tm_min, local.tm_sec, _record.category, _record.message)));

		std::lock_guard lock(pendingMutex);
		pendingLines.Add({ 0, _record.level, Move(text) });
	}

	void ConsolePanel::OnGuiRender(Reverie::Context& _gui)
	{
		TakePendingLines();

		const Reverie::WindowScope window(_gui, "Console", { .rect = { 20.0f, 470.0f, 700.0f, 200.0f }, .minSize = { 240.0f, 120.0f } });
		if (!window) return;

		{
			const Reverie::BoxScope bar(_gui, { .width = Reverie::Size::Grow(), .gap = _gui.GetTheme().gap });
			if (Reverie::Button(_gui, "Clear"))
			{
				lines.Clear();
			}
			Reverie::Combo(_gui, "##Level", minimumLevel, LevelNames, { .width = Reverie::Size::Fixed(90.0f) });
			Reverie::Tooltip(_gui, "Hide messages below this level.");
		}
		DrawLines(_gui);
		DrawMenu(_gui);
	}

	void ConsolePanel::TakePendingLines()
	{
		Array<Line> taken;
		{
			std::lock_guard lock(pendingMutex);
			taken.Swap(pendingLines);
		}
		for (Line& line : taken)
		{
			line.id = nextLineId++;
			lines.Add(Move(line));
		}

		if (lines.Size() > MaxLineCount)
		{
			// 한 줄씩 지우면 로그가 올 때마다 전부 옮겨야 하므로 한꺼번에 덜어 낸다
			const UInt32 removed = lines.Size() - MaxLineCount * 3 / 4;
			DreamTL::MoveForward(lines.Data() + removed, lines.Data() + lines.Size(), lines.Data());
			while (lines.Size() > MaxLineCount * 3 / 4)
			{
				lines.Pop();
			}
		}
	}

	void ConsolePanel::DrawLines(Reverie::Context& _gui)
	{
		shownLines.Clear();
		for (UInt32 i = 0; i < lines.Size(); ++i)
		{
			if (static_cast<int>(lines[i].level) >= minimumLevel)
			{
				shownLines.Add(i);
			}
		}

		const Reverie::Theme& theme = _gui.GetTheme();
		const Reverie::Font* font = _gui.GetDefaultFont();
		const float rowHeight = (font != nullptr ? font->GetHeight() : 14.0f) + _gui.GetPixelGrid().SnapLength(theme.paddingY * 0.5f) * 2.0f;   // 화면에서 정수 픽셀이어야 줄 수를 곱해도 어긋나지 않는다
		const int count = static_cast<int>(shownLines.Size());

		// 보이는 줄만 만들고 나머지는 빈칸으로 자리만 잡는다. 줄의 높이가 모두 같아서 계산할 수 있다
		const Reverie::WidgetId listId = _gui.GetId("Lines");
		const Reverie::LayoutRect last = _gui.GetLayoutRect(listId).value_or(Reverie::LayoutRect{});
		const float maxScroll = Math::Max(0.0f, last.content.y - last.rect.h);
		const float scroll = Math::Min(_gui.GetScroll(listId), maxScroll);
		const int visibleCount = static_cast<int>(std::ceil(last.rect.h / rowHeight)) + 2;
		const bool isAtEnd = scroll >= maxScroll - 0.5f;   // 새 줄이 오면 따라 내려간다
		const int first = Math::Clamp(isAtEnd ? count - visibleCount : static_cast<int>(scroll / rowHeight), 0, count);
		const int end = Math::Min(count, first + visibleCount);

		const Reverie::ScrollScope list(_gui, "Lines", { .padding = Reverie::Padding::All(1.0f), .style = { .background = theme.field, .border = theme.border, .rounding = theme.rounding }, .stickToEnd = true });
		const auto addSpace = [&](int _rows)
			{
				const Reverie::BoxScope space(_gui, { .height = Reverie::Size::Fixed(static_cast<float>(_rows) * rowHeight) });
			};

		addSpace(first);
		for (int i = first; i < end; ++i)
		{
			const Line& line = lines[shownLines[i]];
			const Reverie::WidgetId id = _gui.GetId(line.id);
			const Reverie::ButtonState state = _gui.ButtonBehavior(id);
			{
				// 여러 줄인 메시지는 첫 줄만 보인다. 전체는 툴팁에 나온다
				const Reverie::BoxScope row(_gui,
					{
						.width = Reverie::Size::Grow(),
						.height = Reverie::Size::Fixed(rowHeight),
						.padding = Reverie::Padding::Symmetric(theme.paddingX, theme.paddingY * 0.5f),
						.style = { .background = state.hovered ? theme.rowHovered : Reverie::Transparent, .clip = true },
					}, id);
				const std::string_view text = line.text;
				Reverie::Text(_gui, text.substr(0, text.find('\n')), GetLevelColor(theme, line.level));
			}
			Reverie::Tooltip(_gui, line.text);
			if (_gui.IsRightClicked(id))
			{
				shouldOpenMenu = true;
				menuText = line.text;
			}
		}
		addSpace(count - end);
	}

	void ConsolePanel::DrawMenu(Reverie::Context& _gui)
	{
		if (shouldOpenMenu)
		{
			_gui.OpenPopup(_gui.GetId("Menu"));
			shouldOpenMenu = false;
		}

		const Reverie::PopupScope popup(_gui, "Menu", { .minWidth = 120.0f });
		if (!popup) return;

		if (Reverie::MenuItem(_gui, "Copy"))
		{
			_gui.SetClipboardText(menuText);
		}
		if (Reverie::MenuItem(_gui, "Copy All"))
		{
			std::string all;
			for (const UInt32 index : shownLines)
			{
				all += lines[index].text;
				all += '\n';
			}
			_gui.SetClipboardText(all);
		}
	}
}
