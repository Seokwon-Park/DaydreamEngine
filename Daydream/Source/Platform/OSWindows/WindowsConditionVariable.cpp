#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>

#include "Base/Threading/ConditionVariable.h"

namespace Daydream
{
	static_assert(sizeof(CONDITION_VARIABLE) == sizeof(void*) && alignof(CONDITION_VARIABLE) == alignof(void*));

	void ConditionVariable::WakeOne()
	{
		WakeConditionVariable(reinterpret_cast<CONDITION_VARIABLE*>(&handle));
	}

	void ConditionVariable::WakeAll()
	{
		WakeAllConditionVariable(reinterpret_cast<CONDITION_VARIABLE*>(&handle));
	}

	void ConditionVariable::Sleep(Mutex& _mutex)
	{
#if defined(DAYDREAM_DEBUG)
		// 자는 동안에는 OS가 Mutex::Unlock을 거치지 않고 직접 풀어서, 주인 표시를 여기서 맞춘다
		if (_mutex.ownerThread.load(std::memory_order_relaxed) != GetCurrentThreadId()) __debugbreak(); // 잠그지 않고 기다렸다
		_mutex.ownerThread.store(0, std::memory_order_relaxed);
#endif
		SleepConditionVariableSRW(reinterpret_cast<CONDITION_VARIABLE*>(&handle),
			reinterpret_cast<SRWLOCK*>(&_mutex.handle), INFINITE, 0);
#if defined(DAYDREAM_DEBUG)
		_mutex.ownerThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
#endif
	}
}

#endif
