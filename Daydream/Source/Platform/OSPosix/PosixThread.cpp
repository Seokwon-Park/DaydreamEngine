#include "DaydreamPCH.h"

// Linux와 Mac은 이름을 붙이는 함수만 다르다
#if defined(__linux__) || defined(__APPLE__)

#include "Base/Threading/Thread.h"

namespace Daydream
{
	void Thread::Start(StringView _name, UniqueFunction<void()> _function)
	{
		DAYDREAM_CORE_ASSERT(!isStarted, "Thread::Start - the thread is already started!");
		name = _name;
		function = Move(_function);

		const int error = pthread_create(&handle, nullptr,
			[](void* _thread) -> void*
			{
				static_cast<Thread*>(_thread)->Run();
				return nullptr;
			}, this);
		isStarted = error == 0;
		DAYDREAM_CORE_ASSERT(isStarted, "Thread::Start - failed to create a thread!");
	}

	void Thread::Join()
	{
		if (!isStarted) return;

		pthread_join(handle, nullptr);
		isStarted = false;
		function = nullptr; // 함수가 붙잡고 있던 것을 놓아준다
	}

	void Thread::Run()
	{
#if defined(__APPLE__)
		pthread_setname_np(name.CStr());
#else
		// 15바이트를 넘으면 이름이 아예 붙지 않으므로 잘라서 넘긴다
		char shortName[16] = {};
		for (UInt32 i = 0; i < 15 && i < name.Size(); ++i) shortName[i] = name[i];
		pthread_setname_np(pthread_self(), shortName);
#endif
		function();
	}
}

#endif
