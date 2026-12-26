#pragma once

#include <mutex>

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
            std::lock_guard<std::mutex> lock(mutex);
            auto it = cache.Find(_key);
            if (it != cache.end())
            {
                return it->GetValue().Get();
            }
            UniquePtr<Value> newValue = CreateResource(_key);
            Value* result = newValue.Get();
            cache.Add(_key, Move(newValue));

            return result;
        }

        void Clear() override
        {
            std::lock_guard<std::mutex> lock(mutex);
            cache.Clear();
        }
    protected:
        virtual UniquePtr<Value> CreateResource(const Key& _key) = 0;

    private:
        std::mutex mutex;
        HashMap<Key, UniquePtr<Value>, Hash> cache;
    };
}
