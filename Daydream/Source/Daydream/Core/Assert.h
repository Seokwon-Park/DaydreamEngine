#pragma once

// 메시지는 "..." 로 바로 써야 한다: DAYDREAM_CORE_ASSERT(index < 6, "{} < 6", index)

#if defined(DAYDREAM_DEBUG)
#define DAYDREAM_ASSERT(x, ...) {if(!(x)) {DAYDREAM_ERROR("Assertion Failed: " __VA_ARGS__); __debugbreak(); } }
#define DAYDREAM_CORE_ASSERT(x, ...) { if(!(x)) {DAYDREAM_CORE_ERROR("Assertion Failed: " __VA_ARGS__); __debugbreak(); } }
#define DAYDREAM_CORE_DEBUGBREAK(...) { DAYDREAM_CORE_ERROR("Debug Break! : " __VA_ARGS__); __debugbreak();  }

#else
#define DAYDREAM_ASSERT(x, ...)
#define DAYDREAM_CORE_ASSERT(x, ...)
#define DAYDREAM_CORE_DEBUGBREAK(...)
#endif