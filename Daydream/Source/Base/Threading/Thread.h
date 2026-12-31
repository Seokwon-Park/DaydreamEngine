#pragma once

#if !defined(_WIN32)
	#include <pthread.h>
#endif

#include "Base/Wrappers.h"

namespace Daydream
{
	// 함수를 새 스레드에서 실행한다.
	// 소멸자도 끝날 때까지 기다린다. 반복하는 함수라면 그 전에 끝내라고 알려야 한다
	class Thread
	{
	public:
		Thread() = default;
		~Thread() { Join(); }

		// 새 스레드가 이 객체의 주소를 쓰고 있어서 옮길 수도 없다
		Thread(const Thread&) = delete;
		Thread& operator=(const Thread&) = delete;

		// _name은 디버거에 보이는 이름이다. Linux에서는 15바이트까지만 보인다
		// OS가 스레드를 만들지 못하면 false. 그때 _function은 불리지 않는다
		bool Start(StringView _name, UniqueFunction<void()> _function);

		// 끝날 때까지 기다린다. 그 뒤에는 다시 Start할 수 있다. 시작하지 않았으면 바로 돌아온다
		void Join();

	private:
		void Run();   // 새 스레드가 처음 실행하는 함수. 이름을 붙이고 function을 부른다

		String name;
		UniqueFunction<void()> function;

#if defined(_WIN32)
		void* handle = nullptr;   // HANDLE. nullptr이면 시작하지 않았다
#else
		pthread_t handle = {};
		bool isStarted = false;   // pthread_t에는 비어 있다는 값이 없다
#endif
	};
}
