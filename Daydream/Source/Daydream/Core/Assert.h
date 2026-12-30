#pragma once

#include "Daydream/Core/Logger.h"

// ASSERT: 코드가 맞으면 절대 생기지 않는 일. Debug에서만 검사한다. Release에서는 조건을 계산하지도 않으므로 조건 안에서 값을 바꾸지 말 것
// CHECK:  계속 실행하면 메모리나 씬 데이터가 망가지는 일. Release에서도 검사하고, 거짓이면 프로그램을 끝낸다
// 파일이나 사용자 입력처럼 실제로 실패할 수 있는 일에는 둘 다 쓰지 않는다. 실패한 이유를 돌려준다
//
// 메시지는 "..." 로 바로 써야 한다: DAYDREAM_CORE_ASSERT(index < 6, "{} < 6", index)

namespace Daydream
{
	// 로그가 길어지지 않게 경로에서 파일 이름만 남긴다
	constexpr const char* GetAssertFileName(const char* _path)
	{
		const char* name = _path;
		for (const char* current = _path; *current != '\0'; ++current)
		{
			if (*current == '/' || *current == '\\') name = current + 1;
		}
		return name;
	}
}

// 직접 부르지 말고 아래 매크로를 쓴다. 멈춘 뒤에는 디버거나 CrashHandler가 이어받는다
#define DAYDREAM_FAIL(_category, _text, ...)                                                                                      \
	do                                                                                                                            \
	{                                                                                                                             \
		DAYDREAM_LOG(_category, Fatal, "{}, {}:{}: {}", _text, ::Daydream::GetAssertFileName(__FILE__), __LINE__, ::DreamTL::Format(__VA_ARGS__)); \
		__debugbreak();                                                                                                           \
	} while (0)

#define DAYDREAM_CHECK(_condition, ...)			do { if (!(_condition)) DAYDREAM_FAIL(App, "Check failed: " #_condition, __VA_ARGS__); } while (0)
#define DAYDREAM_CORE_CHECK(_condition, ...)	do { if (!(_condition)) DAYDREAM_FAIL(Engine, "Check failed: " #_condition, __VA_ARGS__); } while (0)

#if defined(DAYDREAM_DEBUG)
#define DAYDREAM_ASSERT(_condition, ...)		do { if (!(_condition)) DAYDREAM_FAIL(App, "Assertion failed: " #_condition, __VA_ARGS__); } while (0)
#define DAYDREAM_CORE_ASSERT(_condition, ...)	do { if (!(_condition)) DAYDREAM_FAIL(Engine, "Assertion failed: " #_condition, __VA_ARGS__); } while (0)
#define DAYDREAM_CORE_DEBUGBREAK(...)			DAYDREAM_FAIL(Engine, "Debug break", __VA_ARGS__)
#else
#define DAYDREAM_ASSERT(_condition, ...)		((void)0)
#define DAYDREAM_CORE_ASSERT(_condition, ...)	((void)0)
#define DAYDREAM_CORE_DEBUGBREAK(...)			((void)0)
#endif
