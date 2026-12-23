#include "DaydreamPCH.h"
#include "Logger.h"
#include "ConsoleLogSink.h"

#include <mutex>

#include "DreamSTL/UniquePtr.h"

namespace Daydream
{
	// constinit: 다른 전역 객체의 생성자가 먼저 로그를 남겨도 안전하다
	namespace LogCategories
	{
		constinit LogCategory Engine("Engine", LogLevel::Trace);
		constinit LogCategory App("App", LogLevel::Trace);
		constinit LogCategory Renderer("Renderer", LogLevel::Trace);
		constinit LogCategory Asset("Asset", LogLevel::Trace);
		constinit LogCategory Physics("Physics", LogLevel::Trace);
	}

	namespace
	{
		constinit std::mutex sinkMutex;
		constinit LogSink* sinks[Logger::MaxSinkCount] = {};

		// Write 안에서 또 로그를 남기면 자기가 잠근 sinkMutex를 기다리며 멈추므로 버린다
		constinit thread_local bool isWritingToSinks = false;

		DreamSTL::UniquePtr<ConsoleLogSink> consoleSink;

		struct WritingScope
		{
			WritingScope() { isWritingToSinks = true; }
			~WritingScope() { isWritingToSinks = false; }
		};

	}

	LogSink::~LogSink()
	{
		// 빼는 것을 잊었거나 exit()로 끝나도 사라진 sink를 부르지 않게 한다
		Logger::RemoveSink(this);
	}

	void Logger::Init()
	{
		if (consoleSink)
		{
			return;
		}

		consoleSink = DreamSTL::MakeUnique<ConsoleLogSink>(stdout);
		AddSink(consoleSink.Get());
	}

	void Logger::Shutdown()
	{
		if (consoleSink)
		{
			RemoveSink(consoleSink.Get());
			consoleSink.Reset();
		}
	}

	void Logger::AddSink(LogSink* _sink)
	{
		std::lock_guard lock(sinkMutex);
		for (LogSink*& sink : sinks)
		{
			if (sink == nullptr)
			{
				sink = _sink;
				return;
			}
		}
		DS_ASSERT(false && "MaxSinkCount를 늘릴 것");
	}

	void Logger::RemoveSink(LogSink* _sink)
	{
		std::lock_guard lock(sinkMutex);
		for (LogSink*& sink : sinks)
		{
			if (sink == _sink)
			{
				sink = nullptr;
			}
		}
	}

	void Logger::WriteFormatted(const LogCategory& _category, LogLevel _level, DreamSTL::StringView _format, DreamSTL::FormatArguments _args)
	{
		if (isWritingToSinks)
		{
			return;
		}

		// 대부분의 로그는 여기에 들어가서 할당을 한 번만 한다. 셰이더 컴파일 오류처럼 길면 알아서 늘어난다
		DreamSTL::String message;
		message.Reserve(256);
		DreamSTL::VFormatTo(message, _format, _args);

		std::lock_guard lock(sinkMutex);
		const WritingScope writing;

		// 잠근 뒤에 시각을 재야 출력 순서와 시각의 순서가 같다
		const LogRecord record{ std::chrono::system_clock::now(), _level, _category.GetName(), message };
		for (LogSink* sink : sinks)
		{
			if (sink != nullptr)
			{
				sink->Write(record);
			}
		}
	}
}
