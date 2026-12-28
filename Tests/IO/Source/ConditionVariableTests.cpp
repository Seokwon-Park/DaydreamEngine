#include "DaydreamPCH.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <type_traits>
#include <vector>

#include "Base/Threading/ConditionVariable.h"
#include "TestFramework.h"

using namespace Daydream;

static_assert(!std::is_copy_constructible_v<ConditionVariable> && !std::is_move_constructible_v<ConditionVariable>);
static_assert(std::is_trivially_destructible_v<ConditionVariable>);

namespace
{
	constinit ConditionVariable globalCondition; // 전역으로도 둘 수 있어야 한다

	void SleepShortly() { std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
}

TEST(ConditionVariable, WaitsForCondition)
{
	Mutex mutex;
	int checkCount = 0;
	bool isReady = false;
	bool isPassed = false;
	auto read = [&](const auto& _value) { ScopedLock lock(mutex); return _value; };

	std::thread waiter([&]
		{
			ScopedLock lock(mutex);
			globalCondition.Wait(mutex, [&] { ++checkCount; return isReady; });
			isPassed = true;
		});
	while (read(checkCount) == 0) std::this_thread::yield(); // 자는 동안 Mutex가 풀려 있지 않으면 여기서 끝나지 않는다

	// 조건이 맞지 않으면, 깨워도 확인만 하고 다시 잔다
	const int before = read(checkCount);
	globalCondition.WakeOne();
	SleepShortly();
	CHECK(read(checkCount) > before);
	CHECK(!read(isPassed));

	{
		ScopedLock lock(mutex);
		isReady = true;
	}
	globalCondition.WakeOne();
	waiter.join();
	CHECK(isPassed);
}

TEST(ConditionVariable, AlreadyTrue)
{
	Mutex mutex;
	ConditionVariable condition;
	int checkCount = 0;
	{
		ScopedLock lock(mutex);
		condition.Wait(mutex, [&] { ++checkCount; return true; }); // 깨워 줄 스레드가 없으니 자면 끝나지 않는다
	}
	CHECK(checkCount == 1);
}

TEST(ConditionVariable, WakeAll)
{
	constexpr int ThreadCount = 4;
	Mutex mutex;
	ConditionVariable condition;
	int waitingCount = 0;
	int passedCount = 0;
	bool isReady = false;

	std::vector<std::thread> threads;
	for (int t = 0; t < ThreadCount; ++t)
	{
		threads.emplace_back([&]
			{
				ScopedLock lock(mutex);
				++waitingCount;
				condition.Wait(mutex, [&] { return isReady; });
				++passedCount;
			});
	}
	while (true)
	{
		ScopedLock lock(mutex);
		if (waitingCount == ThreadCount) // 잠글 수 있으니 넷 모두 자고 있다
		{
			isReady = true;
			break;
		}
	}
	condition.WakeAll();
	for (std::thread& thread : threads) thread.join(); // 하나라도 깨어나지 못하면 여기서 끝나지 않는다
	CHECK(passedCount == ThreadCount);
}

TEST(ConditionVariable, TakeTurns)
{
	// 두 스레드가 번갈아 자고 깨운다. 신호를 한 번이라도 놓치면 둘 다 잠들어서 끝나지 않는다
	constexpr int TurnCount = 20000;
	Mutex mutex;
	ConditionVariable condition;
	int turn = 0;

	auto play = [&](int _remainder)
		{
			for (int i = 0; i < TurnCount; ++i)
			{
				{
					ScopedLock lock(mutex);
					condition.Wait(mutex, [&] { return turn % 2 == _remainder; });
					++turn;
				}
				condition.WakeOne();
			}
		};
	std::thread other(play, 1);
	play(0);
	other.join();
	CHECK(turn == TurnCount * 2);
}
