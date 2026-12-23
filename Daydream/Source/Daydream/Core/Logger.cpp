#include "DaydreamPCH.h"
#include "Logger.h"
#include "ConsoleLogSink.h"

#include <cstddef>
#include <exception>
#include <iterator>
#include <mutex>
#include <string>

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

		// 버퍼가 차면 쓰지 않고 세기만 한다. 필요한 전체 길이를 알 수 있다
		class BoundedAppender
		{
		public:
			using difference_type = std::ptrdiff_t;

			BoundedAppender() = default;
			BoundedAppender(char* _buffer, std::size_t _capacity) : buffer(_buffer), capacity(_capacity) {}

			BoundedAppender& operator*() { return *this; }
			BoundedAppender& operator++() { return *this; }
			BoundedAppender operator++(int) { return *this; }
			BoundedAppender& operator=(char _ch)
			{
				if (count < capacity)
				{
					buffer[count] = _ch;
				}
				++count;
				return *this;
			}

			std::size_t GetCount() const { return count; }
		private:
			char* buffer = nullptr;
			std::size_t capacity = 0;
			std::size_t count = 0;
		};

		struct WritingScope
		{
			WritingScope() { isWritingToSinks = true; }
			~WritingScope() { isWritingToSinks = false; }
		};

		void WriteToSinks(const LogCategory& _category, LogLevel _level, std::string_view _message)
		{
			if (isWritingToSinks)
			{
				return;
			}

			const DreamSTL::StringView message(_message.data(), static_cast<DreamSTL::StringView::SizeType>(_message.size()));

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

	void Logger::WriteFormatted(const LogCategory& _category, LogLevel _level, std::string_view _format, std::format_args _args)
	{
		// 사용자가 만든 formatter는 예외를 던질 수 있다. 로그 때문에 엔진이 죽으면 안 된다
		try
		{
			// 대부분의 로그는 여기에 들어가서 할당하지 않는다
			char buffer[1024];
			const std::size_t length = std::vformat_to(BoundedAppender(buffer, sizeof(buffer)), _format, _args).GetCount();
			if (length <= sizeof(buffer))
			{
				WriteToSinks(_category, _level, std::string_view(buffer, length));
				return;
			}

			// 셰이더 컴파일 오류나 Vulkan 검증 메시지는 길다. 자르지 않고 다시 만든다
			WriteToSinks(_category, _level, std::vformat(_format, _args));
		}
		catch (const std::exception&)
		{
			WriteToSinks(_category, _level, _format);
		}
	}
}
