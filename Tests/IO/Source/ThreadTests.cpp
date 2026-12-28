#include "DaydreamPCH.h"

#include <atomic>
#include <chrono>
#include <thread>
#include <type_traits>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
#endif

#include "Base/Threading/Thread.h"
#include "Base/Unicode.h"
#include "TestFramework.h"

using namespace Daydream;

static_assert(!std::is_copy_constructible_v<Thread> && !std::is_move_constructible_v<Thread>);

namespace
{
	void SleepShortly() { std::this_thread::sleep_for(std::chrono::milliseconds(50)); }

	String GetThisThreadName()
	{
#if defined(_WIN32)
		wchar_t* text = nullptr;
		GetThreadDescription(GetCurrentThread(), &text);
		String result = WideToString(text, wcslen(text));
		LocalFree(text);
		return result;
#else
		char text[64] = {};
		pthread_getname_np(pthread_self(), text, sizeof(text));
		return String(text);
#endif
	}
}

TEST(Thread, RunsOnOtherThread)
{
	// atomic이 아니다. Join이 기다리지 않으면 값이 아직 없다
	std::thread::id other = std::this_thread::get_id();
	bool isFinished = false;

	Thread thread;
	thread.Start("Test", [&]
		{
			other = std::this_thread::get_id();
			SleepShortly();
			isFinished = true;
		});
	thread.Join();
	CHECK(isFinished);
	CHECK(other != std::this_thread::get_id());
}

TEST(Thread, StartAgain)
{
	int count = 0;
	Thread thread;
	thread.Join(); // 시작하지 않았으면 아무 일도 하지 않는다
	for (int i = 0; i < 3; ++i)
	{
		thread.Start("Again", [&] { ++count; });
		thread.Join();
		thread.Join();
	}
	CHECK(count == 3);
}

TEST(Thread, MoveOnlyFunction)
{
	SharedPtr<int> shared = MakeShared<int>(5);
	int result = 0;
	Thread thread;
	thread.Start("MoveOnly", [&result, shared, value = MakeUnique<int>(7)] { result = *value + *shared; });
	thread.Join();
	CHECK(result == 12);
	CHECK(shared.UseCount() == 1); // Join이 끝나면 함수가 붙잡고 있던 것도 사라진다
}

TEST(Thread, DestructorWaits)
{
	bool isFinished = false;
	{
		Thread thread;
		thread.Start("Scope", [&]
			{
				SleepShortly();
				isFinished = true;
			});
	}
	CHECK(isFinished);
}

TEST(Thread, Name)
{
	String name;
	Thread thread;
	thread.Start("Render", [&] { name = GetThisThreadName(); });
	thread.Join();
	CHECK(name == "Render");

	// 긴 이름도 앞부분은 보여야 한다
	thread.Start("ThreadWithALongName", [&] { name = GetThisThreadName(); });
	thread.Join();
	CHECK(StringView(name.Data(), 15) == "ThreadWithALong");
}
