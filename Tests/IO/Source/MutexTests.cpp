#include "DaydreamPCH.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <type_traits>
#include <vector>

#include "Base/Threading/Mutex.h"
#include "TestFramework.h"

using namespace Daydream;

static_assert(!std::is_copy_constructible_v<Mutex> && !std::is_move_constructible_v<Mutex>);
static_assert(!std::is_copy_constructible_v<ScopedLock> && !std::is_move_constructible_v<ScopedLock>);
static_assert(std::is_trivially_destructible_v<Mutex>); // 전역 Mutex는 다른 전역 객체의 소멸자에서도 쓸 수 있어야 한다
#if defined(_WIN32) && !defined(DAYDREAM_DEBUG)
static_assert(sizeof(Mutex) == sizeof(void*));
#endif

namespace
{
	constinit Mutex globalMutex;
}

TEST(Mutex, ManyThreads)
{
	constexpr int ThreadCount = 8;
	constexpr int AddCount = 20000;
	Mutex mutex;
	int total = 0; // atomic이 아니라서 잠그지 않으면 값이 모자란다
	std::atomic<int> insideCount = 0;
	std::atomic<int> overlapCount = 0;

	std::vector<std::thread> threads;
	for (int t = 0; t < ThreadCount; ++t)
	{
		threads.emplace_back([&]
			{
				for (int i = 0; i < AddCount; ++i)
				{
					ScopedLock lock(mutex);
					if (++insideCount != 1) ++overlapCount;
					++total;
					--insideCount;
				}
			});
	}
	for (std::thread& thread : threads) thread.join();

	CHECK(total == ThreadCount * AddCount);
	CHECK(overlapCount == 0);
}

TEST(Mutex, OtherThreadWaits)
{
	std::atomic<bool> isStarted = false;
	std::atomic<bool> isEntered = false;
	std::thread other;
	{
		ScopedLock lock(globalMutex);
		other = std::thread([&]
			{
				isStarted = true;
				ScopedLock otherLock(globalMutex);
				isEntered = true;
			});
		while (!isStarted) std::this_thread::yield();
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		CHECK(!isEntered);
	}
	other.join(); // 스코프를 벗어나며 풀리지 않았다면 여기서 끝나지 않는다
	CHECK(isEntered);
}

TEST(Mutex, LockAgainAfterUnlock)
{
	Mutex first;
	Mutex second;
	int count = 0;
	for (int i = 0; i < 3; ++i)
	{
		ScopedLock firstLock(first);
		ScopedLock secondLock(second); // 서로 다른 Mutex는 한 스레드가 함께 잠글 수 있다
		++count;
	}
	first.Lock();
	first.Unlock();
	CHECK(count == 3);
}
