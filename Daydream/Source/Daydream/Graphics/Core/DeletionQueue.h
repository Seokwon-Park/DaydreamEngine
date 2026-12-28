#pragma once

#include <atomic>

#include "Base/Container/Queue.h"
#include "Base/Threading/Mutex.h"

namespace Daydream
{
	// GPU가 아직 쓰고 있을 수 있는 객체의 삭제를 몇 프레임 미룬다.
	// 렌더 명령은 일반 포인터만 들고 있고, GPU도 제출된 프레임이 끝날 때까지 리소스를 읽기 때문이다.
	//
	//   K번 프레임을 기록하는 동안 버려진 객체 -> K번 프레임까지 쓰일 수 있음
	//   단, 초기 데이터를 올리는 명령(UploadQueue)은 다음 프레임에 기록될 수 있음 -> K + 1번 프레임까지
	//   K + 1 + MaxFramesInFlight번 프레임의 BeginFrame이 그 작업이 끝나기를 기다림 -> 그 직후에 삭제
	//
	// RenderDevice가 하나 갖는다. Buffer, Texture, TextureView는 만들 때 이 주소를 받아 두고,
	// 그것을 담은 UniquePtr이 지울 때 알아서 여기로 보낸다. 그래서 직접 부를 일은 거의 없다
	class DeletionQueue
	{
	public:
		DeletionQueue() = default;
		~DeletionQueue();

		DeletionQueue(const DeletionQueue&) = delete;
		DeletionQueue& operator=(const DeletionQueue&) = delete;

		// 이때부터 버려지는 객체의 삭제를 미룬다. 그전에는 바로 삭제한다
		void Open(UInt32 _delayFrames);

		// 남은 객체를 모두 삭제하고, 이후에 버려지는 객체는 바로 삭제한다. GPU가 쉬고 있고 그래픽 장치가 살아 있을 때 부른다
		void Close();

		// 메인 스레드가 지금부터 기록할 프레임 번호
		void SetRecordingFrame(UInt32 _frame) { recordingFrame.store(_frame, std::memory_order_release); }

		// _executingFrame의 BeginFrame이 끝난 직후, 렌더 명령을 실행하는 스레드에서 부를 것
		void Flush(UInt32 _executingFrame);

		template<typename T>
		void Enqueue(T* _object)
		{
			static_assert(sizeof(T) > 0, "Cannot delete an incomplete type");
			if (_object != nullptr)
			{
				EnqueueInternal(_object, [](void* _ptr) { delete static_cast<T*>(_ptr); });
			}
		}

	private:
		using DestroyFunction = void(*)(void*);

		struct PendingObject
		{
			void* object;
			DestroyFunction destroy;
			UInt32 frame;
		};

		void EnqueueInternal(void* _object, DestroyFunction _destroy);

		Mutex mutex;
		Queue<PendingObject> pendingObjects;
		std::atomic<UInt32> recordingFrame = 0;
		UInt32 delayFrames = 0;
		std::atomic<bool> isOpen = false;
	};
}
