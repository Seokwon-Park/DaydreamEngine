#pragma once

#include "Base/Threading/Mutex.h"

namespace Daydream
{
    class IGraphicsResourceCache
    {
    public:
        virtual ~IGraphicsResourceCache() = default;
        virtual void Clear() = 0;
    };

    // 메인 스레드와 렌더 스레드가 함께 쓰므로 잠그고 쓴다. D3D12는 밉맵을 만들 때 렌더 스레드에서 꺼낸다
    template<typename Key, typename Value, typename Hash>
    class GraphicsResourceCache : public IGraphicsResourceCache
    {
    public:
        virtual ~GraphicsResourceCache() override = default;

        Value* Request(const Key& _key)
        {
            // 만드는 동안에도 잠가야 두 스레드가 같은 것을 두 번 만들지 않는다
            ScopedLock lock(mutex);
            auto it = cache.Find(_key);
            if (it != cache.end())
            {
                return it->GetValue().Get();
            }
            UniquePtr<Value> newValue = CreateResource(_key);
            if (newValue == nullptr) return nullptr;   // 보관하지 않으므로 다음에 다시 만들어 본다
            Value* result = newValue.Get();
            cache.Add(_key, Move(newValue));

            return result;
        }

        void Clear() override
        {
            ScopedLock lock(mutex);
            cache.Clear();
        }
    protected:
        virtual UniquePtr<Value> CreateResource(const Key& _key) = 0;

    private:
        Mutex mutex;
        HashMap<Key, UniquePtr<Value>, Hash> cache;
    };
}
