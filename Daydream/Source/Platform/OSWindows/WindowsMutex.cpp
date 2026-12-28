#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>

#include "Base/Threading/Mutex.h"

namespace Daydream
{
	static_assert(sizeof(SRWLOCK) == sizeof(void*) && alignof(SRWLOCK) == alignof(void*));

	void Mutex::Lock()
	{
#if defined(DAYDREAM_DEBUG)
		// Logger도 Mutex를 쓰므로 여기서 로그를 남기면 안 된다
		if (ownerThread.load(std::memory_order_relaxed) == GetCurrentThreadId()) __debugbreak(); // 이미 잠근 스레드가 또 잠갔다
#endif
		AcquireSRWLockExclusive(reinterpret_cast<SRWLOCK*>(&handle));
#if defined(DAYDREAM_DEBUG)
		ownerThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
#endif
	}

	void Mutex::Unlock()
	{
#if defined(DAYDREAM_DEBUG)
		if (ownerThread.load(std::memory_order_relaxed) != GetCurrentThreadId()) __debugbreak(); // 잠그지 않은 스레드가 풀었다
		ownerThread.store(0, std::memory_order_relaxed);
#endif
		ReleaseSRWLockExclusive(reinterpret_cast<SRWLOCK*>(&handle));
	}
}

#endif
