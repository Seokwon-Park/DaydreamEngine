#pragma once

#include "Base/Threading/Mutex.h"
#include "Daydream.h"
#include "UIPanel.h"


namespace Daydream
{
	// 만든 뒤에 남긴 로그를 모아서 보여 준다
	class ConsolePanel : public UIPanel, private LogSink
	{
	public:
		ConsolePanel();
		~ConsolePanel() override;

		void OnGuiRender(Reverie::Context& _gui) override;

		LogLevel GetMinimumLevel() const { return static_cast<LogLevel>(minimumLevel); }   // 이보다 낮은 레벨은 보이지 않는다
		void SetMinimumLevel(LogLevel _level) { minimumLevel = static_cast<int>(_level); }
	private:
		struct Line
		{
			UInt64 id;   // 오래된 줄을 지워도 바뀌지 않는다
			LogLevel level;
			String text;
		};

		void Write(const LogRecord& _record) override;   // 아무 스레드에서나 불린다

		void TakePendingLines();
		void DrawLines(Reverie::Context& _gui);
		void DrawMenu(Reverie::Context& _gui);

		Mutex pendingMutex;
		Array<Line> pendingLines;   // pendingMutex로 보호한다

		Array<Line> lines;
		Array<UInt32> shownLines;   // lines에서 레벨 필터를 통과한 것의 위치. 매 프레임 다시 모은다
		UInt64 nextLineId = 0;
		int minimumLevel = 0;       // LogLevel의 번호

		bool shouldOpenMenu = false;
		String menuText;            // 우클릭한 줄
	};
}
