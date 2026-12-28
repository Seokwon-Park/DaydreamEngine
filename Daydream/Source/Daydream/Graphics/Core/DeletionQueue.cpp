#include "DaydreamPCH.h"
#include "DeletionQueue.h"

namespace Daydream
{
	DeletionQueue::~DeletionQueue()
	{
		// 이때는 API별 장치가 이미 없으므로 남은 객체를 삭제할 수 없다
		DAYDREAM_CORE_ASSERT(pendingObjects.IsEmpty(), "Close must be called before the render device is destroyed!");
	}

	void DeletionQueue::Open(UInt32 _delayFrames)
	{
		std::lock_guard<std::mutex> lock(mutex);
		delayFrames = _delayFrames;
		isOpen = true;
	}

	void DeletionQueue::Close()
	{
		isOpen = false;

		Queue<PendingObject> remaining;
		{
			std::lock_guard<std::mutex> lock(mutex);
			remaining.Swap(pendingObjects);
		}
		// 삭제되는 객체가 들고 있던 다른 객체는 isOpen이 false이므로 바로 삭제된다
		while (!remaining.IsEmpty())
		{
			const PendingObject pending = remaining.Dequeue();
			pending.destroy(pending.object);
		}
	}

	void DeletionQueue::Flush(UInt32 _executingFrame)
	{
		while (true)
		{
			PendingObject pending;
			{
				std::lock_guard<std::mutex> lock(mutex);
				if (pendingObjects.IsEmpty() || pendingObjects.First().frame + delayFrames > _executingFrame)
				{
					return;
				}
				pending = pendingObjects.Dequeue();
			}
			// 소멸자 안에서 다른 객체가 다시 대기열에 들어올 수 있으므로 잠금을 풀고 삭제한다
			pending.destroy(pending.object);
		}
	}

	void DeletionQueue::EnqueueInternal(void* _object, DestroyFunction _destroy)
	{
		if (isOpen)
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (isOpen)
			{
				// 잠근 상태에서 번호를 읽으므로 대기열은 항상 프레임 순서대로 정렬된다
				pendingObjects.Enqueue({ _object, _destroy, recordingFrame.load(std::memory_order_acquire) });
				return;
			}
		}
		_destroy(_object);
	}
}
