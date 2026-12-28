#pragma once

#include "Base/Threading/Mutex.h"

namespace Daydream
{
	// 조건이 맞을 때까지 스레드를 재운다. 조건에 쓰는 값은 같은 Mutex를 잠근 상태에서 바꾸고 나서 깨울 것.
	// 잠그지 않고 바꾸면, 조건을 확인한 스레드가 잠들기 직전에 신호가 지나가서 깨어나지 못할 수 있다.
	//
	// Mutex처럼 소멸자가 없다. 자는 스레드가 있을 때 없애면 안 된다
	class ConditionVariable
	{
	public:
		constexpr ConditionVariable() = default;

		ConditionVariable(const ConditionVariable&) = delete;
		ConditionVariable& operator=(const ConditionVariable&) = delete;

		// _mutex를 잠근 상태에서 부른다. 자는 동안에는 풀려 있고, 돌아올 때는 다시 잠겨 있다
		template<typename Condition>
		void Wait(Mutex& _mutex, Condition _condition)
		{
			// OS가 신호 없이 깨울 때도 있어서, 깨어날 때마다 조건을 다시 확인한다
			while (!_condition())
			{
				Sleep(_mutex);
			}
		}

		void WakeOne();   // 자는 스레드 하나를 깨운다
		void WakeAll();   // 자는 스레드를 모두 깨운다

	private:
		void Sleep(Mutex& _mutex);   // 풀면서 동시에 잠들고, 깨어나면 다시 잠근다

#if defined(_WIN32)
		void* handle = nullptr;   // CONDITION_VARIABLE. Mutex와 같은 이유로 자리만 둔다
#else
		pthread_cond_t handle = PTHREAD_COND_INITIALIZER;
#endif
	};
}
