#pragma once

#if !defined(_WIN32)
	#include <pthread.h>
#endif

#if defined(DAYDREAM_DEBUG)
	#include <atomic>
	#include <cstdint>
#endif

namespace Daydream
{
	// 한 번에 한 스레드만 들어가게 한다. 직접 Lock을 부르기보다 ScopedLock을 쓸 것.
	// 같은 스레드가 두 번 잠글 수 없다. Debug에서는 그 자리에서 멈추고, Release에서는 영원히 기다린다.
	//
	// 소멸자가 없어서 전역 Mutex는 프로그램이 끝날 때까지 쓸 수 있다. 두 OS 모두 정리할 자원이 없다
	class Mutex
	{
	public:
		constexpr Mutex() = default;   // constinit 전역 변수로 둘 수 있다

		Mutex(const Mutex&) = delete;
		Mutex& operator=(const Mutex&) = delete;

		void Lock();
		void Unlock();

	private:
		friend class ConditionVariable;   // 자는 동안 handle을 풀고 다시 잠근다

#if defined(_WIN32)
		void* handle = nullptr;   // SRWLOCK. Windows.h를 헤더에 넣지 않으려고 같은 크기의 자리만 둔다
#else
		pthread_mutex_t handle = PTHREAD_MUTEX_INITIALIZER;
#endif

#if defined(DAYDREAM_DEBUG)
		std::atomic<std::uint64_t> ownerThread = 0;   // 잠근 스레드의 번호. 0이면 아무도 잠그지 않았다
#endif
	};

	// 만들 때 잠그고, 스코프를 벗어날 때 푼다
	class ScopedLock
	{
	public:
		explicit ScopedLock(Mutex& _mutex)
			: mutex(_mutex)
		{
			mutex.Lock();
		}
		~ScopedLock() { mutex.Unlock(); }

		ScopedLock(const ScopedLock&) = delete;
		ScopedLock& operator=(const ScopedLock&) = delete;

	private:
		Mutex& mutex;
	};
}
