#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <string_view>

#include "DreamSTL/String.h"

// 이 파일은 PCH에 들어가고 엔진의 거의 모든 코드보다 먼저 포함된다.
// 그래서 엔진 타입을 쓰지 않는다. 엔진 타입을 {}에 넣고 싶으면 그 타입 옆에 std::formatter를 만든다.

// 로그의 {}에 String과 StringView를 바로 넣을 수 있게 한다
template <>
struct std::formatter<DreamSTL::StringView> : std::formatter<std::string_view>
{
	auto format(DreamSTL::StringView _view, std::format_context& _context) const
	{
		return std::formatter<std::string_view>::format(std::string_view(_view.Data(), _view.Size()), _context);
	}
};

template <>
struct std::formatter<DreamSTL::String> : std::formatter<DreamSTL::StringView> {};

namespace Daydream
{
	// 중요한 정도. 뒤로 갈수록 중요하다
	enum class LogLevel : std::uint8_t
	{
		Trace,
		Info,
		Warn,
		Error,
		Fatal,
		Off, // 카테고리를 완전히 끌 때만 쓴다. 이 레벨로 로그를 남기지는 않는다
	};

	// 누가 남긴 로그인지. 전역 객체로 하나씩만 만든다
	class LogCategory
	{
	public:
		constexpr LogCategory(DreamSTL::StringView _name, LogLevel _level) : name(_name), level(_level) {}
		LogCategory(const LogCategory&) = delete;
		LogCategory& operator=(const LogCategory&) = delete;

		DreamSTL::StringView GetName() const { return name; }

		// 이 레벨보다 낮은 로그는 버린다. 실행 중에 다른 스레드에서 바꿔도 된다
		LogLevel GetLevel() const { return level.load(std::memory_order_relaxed); }
		void SetLevel(LogLevel _level) { level.store(_level, std::memory_order_relaxed); }
		bool IsEnabled(LogLevel _level) const { return _level >= GetLevel(); }
	private:
		DreamSTL::StringView name;
		std::atomic<LogLevel> level;
	};

	struct LogRecord
	{
		std::chrono::system_clock::time_point time;
		LogLevel level;
		DreamSTL::StringView category;
		DreamSTL::StringView message; // Write가 끝나면 사라진다. 보관하려면 복사할 것
	};

	// 로그가 나가는 곳. Write는 한 번에 한 스레드에서만 불리므로 안에서 잠글 필요가 없다
	class LogSink
	{
	public:
		virtual ~LogSink();
		virtual void Write(const LogRecord& _record) = 0;
	};

	class Logger
	{
	public:
		static constexpr int MaxSinkCount = 8;

		static void Init();
		static void Shutdown();

		// 소유하지 않는다. RemoveSink가 끝나면 그 sink의 Write는 더 불리지 않는다
		static void AddSink(LogSink* _sink);
		static void RemoveSink(LogSink* _sink);

		// 직접 부르지 말고 아래 매크로를 쓴다. 매크로는 꺼진 로그의 인자를 계산하지 않는다
		template <typename... Args>
		static void Write(const LogCategory& _category, LogLevel _level, std::format_string<Args...> _format, Args&&... _args)
		{
			WriteFormatted(_category, _level, _format.get(), std::make_format_args(_args...));
		}
	private:
		static void WriteFormatted(const LogCategory& _category, LogLevel _level, std::string_view _format, std::format_args _args);
	};

	namespace LogCategories
	{
		extern LogCategory Engine;
		extern LogCategory App;
		extern LogCategory Renderer;
		extern LogCategory Asset;
		extern LogCategory Physics;
	}
}

// 포맷 문자열은 컴파일할 때 검사한다. 실행 중에 만든 문자열은 DAYDREAM_CORE_INFO("{}", text)처럼 넘길 것
#define DAYDREAM_LOG(_category, _level, ...)                                                                                      \
	do                                                                                                                            \
	{                                                                                                                             \
		if (::Daydream::LogCategories::_category.IsEnabled(::Daydream::LogLevel::_level))                                         \
			::Daydream::Logger::Write(::Daydream::LogCategories::_category, ::Daydream::LogLevel::_level, __VA_ARGS__);           \
	} while (0)

// Core log macros
#define DAYDREAM_CORE_TRACE(...)		DAYDREAM_LOG(Engine, Trace, __VA_ARGS__)
#define DAYDREAM_CORE_INFO(...)			DAYDREAM_LOG(Engine, Info, __VA_ARGS__)
#define DAYDREAM_CORE_WARN(...)			DAYDREAM_LOG(Engine, Warn, __VA_ARGS__)
#define DAYDREAM_CORE_ERROR(...)		DAYDREAM_LOG(Engine, Error, __VA_ARGS__)
#define DAYDREAM_CORE_FATAL(...)		DAYDREAM_LOG(Engine, Fatal, __VA_ARGS__)

// Client log macros
#define DAYDREAM_TRACE(...)				DAYDREAM_LOG(App, Trace, __VA_ARGS__)
#define DAYDREAM_INFO(...)				DAYDREAM_LOG(App, Info, __VA_ARGS__)
#define DAYDREAM_WARN(...)				DAYDREAM_LOG(App, Warn, __VA_ARGS__)
#define DAYDREAM_ERROR(...)				DAYDREAM_LOG(App, Error, __VA_ARGS__)
#define DAYDREAM_FATAL(...)				DAYDREAM_LOG(App, Fatal, __VA_ARGS__)

#define DAYDREAM_RENDERER_TRACE(...)	DAYDREAM_LOG(Renderer, Trace, __VA_ARGS__)
#define DAYDREAM_RENDERER_INFO(...)		DAYDREAM_LOG(Renderer, Info, __VA_ARGS__)
#define DAYDREAM_RENDERER_WARN(...)		DAYDREAM_LOG(Renderer, Warn, __VA_ARGS__)
#define DAYDREAM_RENDERER_ERROR(...)	DAYDREAM_LOG(Renderer, Error, __VA_ARGS__)
#define DAYDREAM_RENDERER_FATAL(...)	DAYDREAM_LOG(Renderer, Fatal, __VA_ARGS__)

#define DAYDREAM_ASSET_TRACE(...)		DAYDREAM_LOG(Asset, Trace, __VA_ARGS__)
#define DAYDREAM_ASSET_INFO(...)		DAYDREAM_LOG(Asset, Info, __VA_ARGS__)
#define DAYDREAM_ASSET_WARN(...)		DAYDREAM_LOG(Asset, Warn, __VA_ARGS__)
#define DAYDREAM_ASSET_ERROR(...)		DAYDREAM_LOG(Asset, Error, __VA_ARGS__)
#define DAYDREAM_ASSET_FATAL(...)		DAYDREAM_LOG(Asset, Fatal, __VA_ARGS__)

#define DAYDREAM_PHYSICS_INFO(...)		DAYDREAM_LOG(Physics, Info, __VA_ARGS__)
