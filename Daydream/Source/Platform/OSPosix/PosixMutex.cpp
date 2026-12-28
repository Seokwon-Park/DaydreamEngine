#include "DaydreamPCH.h"

// Linux와 Mac은 잠금 함수가 같아서 구현 하나를 함께 쓴다
#if defined(__linux__) || defined(__APPLE__)

#include "Base/Threading/Mutex.h"

namespace Daydream
{
#if defined(DAYDREAM_DEBUG)
	namespace
	{
		// pthread_t는 Linux에서 정수, Mac에서 포인터라서 C 스타일로 바꾼다
		std::uint64_t GetThreadNumber() { return (std::uint64_t)pthread_self(); }
	}
#endif

	void Mutex::Lock()
	{
#if defined(DAYDREAM_DEBUG)
		// Logger도 Mutex를 쓰므로 여기서 로그를 남기면 안 된다
		if (ownerThread.load(std::memory_order_relaxed) == GetThreadNumber()) __builtin_trap(); // 이미 잠근 스레드가 또 잠갔다
#endif
		pthread_mutex_lock(&handle);
#if defined(DAYDREAM_DEBUG)
		ownerThread.store(GetThreadNumber(), std::memory_order_relaxed);
#endif
	}

	void Mutex::Unlock()
	{
#if defined(DAYDREAM_DEBUG)
		if (ownerThread.load(std::memory_order_relaxed) != GetThreadNumber()) __builtin_trap(); // 잠그지 않은 스레드가 풀었다
		ownerThread.store(0, std::memory_order_relaxed);
#endif
		pthread_mutex_unlock(&handle);
	}
}

#endif
