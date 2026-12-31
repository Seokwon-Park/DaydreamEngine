#pragma once

#include "Base/Threading/ConditionVariable.h"
#include "Base/Threading/Thread.h"

namespace Daydream
{
	class RenderCommandQueue;
	class RenderContext;

	class RenderThread
	{
	public:
		RenderThread();
		~RenderThread();

		bool Start();   // 스레드를 만들지 못하면 false
		void Stop();

		void Submit(RenderCommandQueue* _queue, RenderContext* _context, UniqueFunction<void()> _onComplete);
		void WaitIdle();

	protected:

	private:
		void WorkerLoop();

		Thread workerThread;

		struct SubmittedQueue
		{
			RenderCommandQueue* queue = nullptr;
			RenderContext* context = nullptr;
			UniqueFunction<void()> onComplete = nullptr;
		};

		Mutex queueMutex;
		ConditionVariable queueCV;
		Queue<SubmittedQueue> submitQueue;

		Mutex idleMutex;
		ConditionVariable idleCV;
		std::atomic<UInt32> inFlightCount = 0;

		std::atomic<bool> isRunning = false; // false로 바꿀 때는 queueMutex를 잠근다
	};
}
