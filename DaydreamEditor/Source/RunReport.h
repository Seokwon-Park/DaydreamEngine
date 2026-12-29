#pragma once

#include <Daydream.h>
#include "Base/Data/DataValue.h"

namespace Daydream
{
	// 자동 실행의 결과를 적는 파일. 경고와 오류 로그를 모아 함께 적는다
	class RunReport : private LogSink
	{
	public:
		RunReport();
		~RunReport();

		RunReport(const RunReport&) = delete;
		RunReport& operator=(const RunReport&) = delete;

		// 먼저 { "finished": false }를 적는다. 도중에 죽으면 이것이 남으므로 지난번 결과로 착각하지 않는다
		bool Start(const Path& _path);
		bool Finish(int _exitCode);   // Start를 부르지 않았으면 아무것도 하지 않는다

		String GetErrors() const;   // 지금까지의 오류를 한 줄에 하나씩. 많으면 앞의 것만. 다른 스레드가 로그를 남기지 않을 때 부른다

		String reason;         // 끝까지 실행하지 못한 이유
		String api;
		UInt32 frameCount = 0;
		DataValue commands;    // CommandScript::GetResults
	private:
		static constexpr UInt32 MaxLogCount = 100;   // 매 프레임 나는 오류가 파일을 채우지 않게 한다. 개수는 모두 센다

		void Write(const LogRecord& _record) override;   // 아무 스레드에서나 불린다
		bool WriteFile(const DataValue& _data);

		Path path;
		UInt32 errorCount = 0;
		UInt32 warningCount = 0;
		DataValue log = DataValue::MakeList();
		bool isCollecting = false;
	};
}
