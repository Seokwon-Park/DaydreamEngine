#pragma once

namespace Daydream
{
    class IGraphicsResourceCache
    {
    public:
        virtual ~IGraphicsResourceCache() = default;
        virtual void Clear() = 0;
    };

    template<typename Key, typename Value, typename Hash>
    class GraphicsResourceCache : public IGraphicsResourceCache
    {
    public:
        virtual ~GraphicsResourceCache() override = default;

        Value* Request(const Key& _key)
        {
            auto it = cache.find(_key);
            if (it != cache.end())
            {
                return it->second.Get();
            }
            UniquePtr<Value> newValue = CreateResource(_key);
            Value* result = newValue.Get();
            cache.insert({ _key, std::move(newValue) });

            return result;
        }

        void Clear() override { cache.clear(); }
    protected:
        virtual UniquePtr<Value> CreateResource(const Key& _key) = 0;

    private:
        HashMap<Key, UniquePtr<Value>, Hash> cache;
    };
}
