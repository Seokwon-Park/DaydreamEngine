#pragma once

#include "Base/Threading/ConditionVariable.h"

namespace Daydream
{
	class RenderCommandQueue;
	class RenderContext;

	class RenderThread
	{
	public:
		RenderThread();
		~RenderThread();

		void Start();
		void Stop();

		void Submit(RenderCommandQueue* _queue, RenderContext* _context, UniqueFunction<void()> _onComplete);
		void WaitIdle();

		bool IsRunning() const { return isRunning; }
	protected:

	private:
		void WorkerLoop(std::stop_token _stopToken);

		std::jthread workerThread;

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

		std::atomic<bool> isRunning = false;
	};
}
