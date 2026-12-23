#include "DaydreamPCH.h"
#include "ConsoleLogSink.h"

#include <ctime>
#include <io.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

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
		: stream(_stream)
	{
		// 콘솔이 아니면 GetConsoleMode가 실패한다
		const HANDLE handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(stream)));
		DWORD mode = 0;
		if (!GetConsoleMode(handle, &mode))
		{
			return;
		}

		console = handle;
		oldMode = mode;
		oldCodePage = GetConsoleOutputCP();

		// 엔진 문자열은 UTF-8이라서 콘솔의 기본 코드 페이지로는 한글이 깨진다
		SetConsoleOutputCP(CP_UTF8);
		useColor = SetConsoleMode(handle, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
	}

	ConsoleLogSink::~ConsoleLogSink()
	{
		if (console != nullptr)
		{
			// 터미널에서 실행했으면 엔진이 끝난 뒤에도 콘솔이 남는다
			SetConsoleMode(console, oldMode);
			SetConsoleOutputCP(oldCodePage);
		}
	}

	void ConsoleLogSink::Write(const LogRecord& _record)
	{
		const std::time_t seconds = std::chrono::system_clock::to_time_t(_record.time);
		const long long milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(_record.time.time_since_epoch()).count() % 1000;
		std::tm local = {};
		localtime_s(&local, &seconds);

		char header[96];
		const auto result = std::format_to_n(header, sizeof(header), "[{:02}:{:02}:{:02}.{:03}] {:<8} {:<5} ",
			local.tm_hour, local.tm_min, local.tm_sec, milliseconds, _record.category, GetLevelName(_record.level));

		line.Clear();
		if (useColor)
		{
			line.Append(GetLevelColor(_record.level));
		}
		line.Append(DreamSTL::StringView(header, static_cast<DreamSTL::StringView::SizeType>(result.out - header)));
		line.Append(_record.message);
		if (useColor)
		{
			line.Append("\x1b[0m");
		}
		line.Append('\n');

		// 바로 내보내야 엔진이 갑자기 죽어도 마지막 로그가 남는다
		std::fwrite(line.CStr(), 1, line.Size(), stream);
		std::fflush(stream);
	}
}
