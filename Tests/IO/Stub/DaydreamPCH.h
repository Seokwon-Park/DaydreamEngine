#pragma once

// 엔진 전체는 아직 Windows에서만 빌드된다. 그래서 Base/IO 테스트는 진짜 DaydreamPCH.h 대신
// 이 파일을 써서 필요한 것만 가져온다. Linux와 Mac에서도 테스트할 수 있다.
#include <cstdio>
#include <cstdlib>

#include "DaydreamMath/BaseTypes.h"
#include "Base/Wrappers.h"

#define DAYDREAM_CORE_INFO(...) ((void)0)
#define DAYDREAM_CORE_WARN(...) ((void)0)
#define DAYDREAM_CORE_ERROR(...) ((void)0)
#define DAYDREAM_CORE_ASSERT(_condition, ...) ((_condition) ? (void)0 : std::abort())
#define DAYDREAM_CORE_CHECK(_condition, ...) DAYDREAM_CORE_ASSERT(_condition, __VA_ARGS__)
#define DAYDREAM_ERROR(...) DAYDREAM_CORE_ERROR(__VA_ARGS__)
#define DAYDREAM_INFO(...) DAYDREAM_CORE_ERROR(__VA_ARGS__)
#define DAYDREAM_ASSERT(_condition, ...) DAYDREAM_CORE_ASSERT(_condition, __VA_ARGS__)
#define DAYDREAM_CHECK(_condition, ...) DAYDREAM_CORE_ASSERT(_condition, __VA_ARGS__)
