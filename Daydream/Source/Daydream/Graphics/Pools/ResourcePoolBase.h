#pragma once

#include "Base/Base.h"

namespace Daydream
{
	class IResourcePool
	{
	public:
		virtual ~IResourcePool() = default;

		virtual void FlushInFlight() = 0;
		virtual void CleanUp() = 0;
		virtual void UpdatePoolState(UInt32 _currentLoop) = 0;
	};

	template <typename TKey, typename TPayload>
	class ResourcePoolBase : public IResourcePool
	{
	public:
		virtual ~ResourcePoolBase() = default;

		// _maxFramesInFlight: 돌려받은 것을 몇 프레임 뒤에 다시 내줄지. CPU가 쓰는 리소스는 GPU가 다 읽을 때까지 기다려야 한다.
		// 0이면 바로 내준다. GPU만 쓰는 리소스는 GPU가 명령을 순서대로 처리하므로 배리어만 있으면 된다
		void Setup(UInt32 _maxFramesInFlight, UInt32 _removeLimit) 
		{
			maxFramesInFlight = _maxFramesInFlight;
			removeLimit = _removeLimit;
		}

		void ReturnResource(TKey _key, TPayload&& _handle) 
		{
			PooledItem returnItem{};
			returnItem.key = _key;
			returnItem.payload = std::move(_handle);
			returnItem.lastUsedLoop = currentLoop;

			if (maxFramesInFlight == 0)
			{
				freeLists[_key].Add(std::move(returnItem));
				return;
			}
			pendingQueue.Enqueue(std::move(returnItem));
		}

		void UpdatePoolState(UInt32 _currentLoop) override
		{
			currentLoop = _currentLoop;
		}

		void FlushInFlight() override
		{
			while (!pendingQueue.IsEmpty() && pendingQueue.First().lastUsedLoop + maxFramesInFlight <= currentLoop)
			{
				PooledItem item = pendingQueue.Dequeue();
				item.lastUsedLoop = currentLoop;
				TKey bucketKey = item.key;
				freeLists[bucketKey].Add(std::move(item));
			}
		}

		void CleanUp() override
		{
			for (auto& [bucketKey, items] : freeLists)
			{
				while (!items.IsEmpty() && items.First().lastUsedLoop + removeLimit <= currentLoop)
				{
					items.RemoveAt(0);
				}
			}
		}

	protected:
		// 내줄 것이 없으면 false
		bool TakeFree(const TKey& _key, TPayload& _payload)
		{
			auto& items = freeLists[_key];
			if (items.IsEmpty()) return false;

			_payload = std::move(items.Last().payload);
			items.Pop();
			return true;
		}

	private:
		struct PooledItem
		{
			TKey key;
			TPayload payload;
			UInt32 lastUsedLoop;
		};

		UInt32 currentLoop = 0;
		UInt32 removeLimit = 100;
		UInt32 maxFramesInFlight = 3;
		Queue<PooledItem> pendingQueue;
		// 돌려받은 순서대로 있다. 뒤에서 꺼내야 남아도는 것이 앞에 모여 CleanUp에서 지워진다
		HashMap<TKey, Array<PooledItem>> freeLists;
	};
}
