#pragma once

#include <limits>

#include <Base/Base.h>

#define REFLECT_START() \
    public: \
    Array<Field> GetFields() override { \
        Array<Field> fields;

#define ADD_PROPERTY(type, name) \
        fields.Add({ #name, type, &name });

#define REFLECT_END() \
        return fields; \
    }

namespace Daydream
{
    enum class FieldType
    {
        Float,
        Vector3,
        Color,        // Vector3
        Transform,
        String,
        Texture,
        Mesh,
        Material,
        FieldTypeMax
    };

    struct Field
    {
        String name;    
        FieldType type;
        void* data; 
        Float32 min = std::numeric_limits<Float32>::lowest();   // min과 max는 Float만 사용
        Float32 max = std::numeric_limits<Float32>::max();
    };

    class IReflectable
    {
    public:
        virtual ~IReflectable() = default;
        virtual Array<Field> GetFields() = 0;
    };
}