#include "DaydreamPCH.h"

// Linux와 Mac은 함수가 같아서 구현 하나를 함께 쓴다
#if defined(__linux__) || defined(__APPLE__)

#include "Base/Threading/ConditionVariable.h"

namespace Daydream
{
	void ConditionVariable::WakeOne()
	{
		pthread_cond_signal(&handle);
	}

	void ConditionVariable::WakeAll()
	{
		pthread_cond_broadcast(&handle);
	}

	void ConditionVariable::Sleep(Mutex& _mutex)
	{
#if defined(DAYDREAM_DEBUG)
		// 자는 동안에는 OS가 Mutex::Unlock을 거치지 않고 직접 풀어서, 주인 표시를 여기서 맞춘다
		const std::uint64_t thisThread = (std::uint64_t)pthread_self();
		if (_mutex.ownerThread.load(std::memory_order_relaxed) != thisThread) __builtin_trap(); // 잠그지 않고 기다렸다
		_mutex.ownerThread.store(0, std::memory_order_relaxed);
#endif
		pthread_cond_wait(&handle, &_mutex.handle);
#if defined(DAYDREAM_DEBUG)
		_mutex.ownerThread.store(thisThread, std::memory_order_relaxed);
#endif
	}
}

#endif
