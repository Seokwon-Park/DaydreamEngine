#include "DaydreamPCH.h"
#include "ConsoleLogSink.h"

#include <ctime>

namespace Daydream
{
	namespace
	{
		const char* GetLevelName(LogLevel _level)
		{
			switch (_level)
			{
			case LogLevel::Trace: return "Trace";
			case LogLevel::Info:  return "Info";
			case LogLevel::Warn:  return "Warn";
			case LogLevel::Error: return "Error";
			case LogLevel::Fatal: return "Fatal";
			default:              return "";
			}
		}

		const char* GetLevelColor(LogLevel _level)
		{
			switch (_level)
			{
			case LogLevel::Info:  return "\x1b[32m";      // 초록
			case LogLevel::Warn:  return "\x1b[93m";      // 밝은 노랑
			case LogLevel::Error: return "\x1b[91m";      // 밝은 빨강
			case LogLevel::Fatal: return "\x1b[1;97;41m"; // 빨간 바탕에 흰색
			default:              return "\x1b[37m";      // 흰색
			}
		}
	}

	ConsoleLogSink::ConsoleLogSink(std::FILE* _stream)
		: stream(_stream), mode(_stream)
	{
	}

	void ConsoleLogSink::Write(const LogRecord& _record)
	{
		const std::time_t seconds = std::chrono::system_clock::to_time_t(_record.time);
		const long long milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(_record.time.time_since_epoch()).count() % 1000;
		std::tm local = {};
		localtime_s(&local, &seconds);

		line.Clear();
		if (mode.HasColor())
		{
			line.Append(GetLevelColor(_record.level));
		}
		DreamTL::FormatTo(line, "[{:02}:{:02}:{:02}.{:03}] {:<8} {:<5} ",
			local.tm_hour, local.tm_min, local.tm_sec, milliseconds, _record.category, GetLevelName(_record.level));
		line.Append(_record.message);
		if (mode.HasColor())
		{
			line.Append("\x1b[0m");
		}
		line.Append('\n');

		// 바로 내보내야 엔진이 갑자기 죽어도 마지막 로그가 남는다
		std::fwrite(line.CStr(), 1, line.Size(), stream);
		std::fflush(stream);
	}
}
