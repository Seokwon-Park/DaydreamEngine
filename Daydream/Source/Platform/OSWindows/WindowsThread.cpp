#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>
#include <process.h>

#include "Base/Threading/Thread.h"
#include "Base/Unicode.h"

namespace Daydream
{
	void Thread::Start(StringView _name, UniqueFunction<void()> _function)
	{
		DAYDREAM_CORE_ASSERT(!handle, "Thread::Start - the thread is already started!");
		name = _name;
		function = Move(_function);

		// CreateThread와 달리 C 런타임이 스레드마다 쓰는 데이터도 준비하고 정리한다
		handle = reinterpret_cast<void*>(_beginthreadex(nullptr, 0,
			[](void* _thread) -> unsigned
			{
				static_cast<Thread*>(_thread)->Run();
				return 0;
			}, this, 0, nullptr));
		DAYDREAM_CORE_ASSERT(handle, "Thread::Start - failed to create a thread!");
	}

	void Thread::Join()
	{
		if (!handle) return;

		WaitForSingleObject(handle, INFINITE);
		CloseHandle(handle);
		handle = nullptr;
		function = nullptr; // 함수가 붙잡고 있던 것을 놓아준다
	}

	void Thread::Run()
	{
		SetThreadDescription(GetCurrentThread(), StringToWide(name).c_str());
		function();
	}
}

#endif
