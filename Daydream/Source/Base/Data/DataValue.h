#pragma once

#include <concepts>

#include "Base/Wrappers.h"
#include "Base/Container/Array.h"

namespace Daydream
{
	// What a data file holds, without knowing in which format it is written: a number, a text, a list of values and so on.
	// Code that saves or loads something works with this. DataFile.h turns it into a file and back.
	//
	//   DataValue light;
	//   light.Set("intensity", 2.5f);
	//   light.Set("color", DataValue::MakeList({ 1.0f, 0.5f, 0.0f }));
	//
	//   const Float32 red = light.Find("color").At(0).AsFloat(1.0f);
	//
	// Looking up something that isn't there gives a null value, so lookups can be chained.
	class DataValue
	{
	public:
		enum class Type
		{
			Null,
			Bool,
			Number,   // Float64, so whole numbers are exact up to 2^53. Write bigger ones as text
			String,   // UTF-8
			List,
			Object,   // Values with a name, which keep the order in which they were added
		};

		DataValue() = default;
		// A template, because otherwise every pointer would turn into a bool.
		template<std::same_as<bool> T>
		DataValue(T _value) : type(Type::Bool), number(_value ? 1.0 : 0.0) {}
		DataValue(Float32 _value);   // 0.1f becomes 0.1 and not 0.10000000149. AsFloat gives back the same Float32
		DataValue(Float64 _value) : type(Type::Number), number(_value) {}
		DataValue(Int32 _value) : type(Type::Number), number(_value) {}
		DataValue(UInt32 _value) : type(Type::Number), number(_value) {}
		DataValue(String _value) : type(Type::String), string(Move(_value)) {}
		DataValue(StringView _value) : type(Type::String), string(_value) {}
		DataValue(const char* _value) : type(Type::String), string(_value) {}

		static DataValue MakeList(Array<DataValue> _items = {});
		static DataValue MakeObject();   // Only needed for an empty one, Set makes an object of a null value

		void Add(DataValue _value);                      // To a list. Makes a list of a null value
		void Set(StringView _key, DataValue _value);     // Replaces the value if the object has the key already
		bool TryAdd(String _key, DataValue _value);      // Changes nothing and returns false if the object has the key already

		Type GetType() const { return type; }
		bool IsNull() const { return type == Type::Null; }

		// Number of items in a list or object, 0 for anything else
		UInt32 GetSize() const { return static_cast<UInt32>(items.Size()); }
		const DataValue& At(UInt64 _index) const;
		const String& GetKey(UInt32 _index) const { return keys[_index]; }   // Object only
		const DataValue& Find(StringView _key) const;
		bool Has(StringView _key) const { return !Find(_key).IsNull(); }
		bool Contains(StringView _key) const { return FindIndex(_key) < items.Size(); }   // Also true if the value is null

		bool AsBool(bool _default = false) const { return type == Type::Bool ? number != 0.0 : _default; }
		Float64 AsNumber(Float64 _default = 0.0) const { return type == Type::Number ? number : _default; }
		Float32 AsFloat(Float32 _default = 0.0f) const { return static_cast<Float32>(AsNumber(_default)); }
		// _default as well if the number is negative, has a fraction or is too big
		UInt32 AsUInt(UInt32 _default = 0) const;
		const String& AsString() const { return string; }   // Empty if it is not a text

		// Objects are only the same if their keys are in the same order
		bool operator==(const DataValue& _other) const;

	private:
		UInt32 FindIndex(StringView _key) const;

		Type type = Type::Null;
		Float64 number = 0.0;
		String string;
		Array<DataValue> items;
		Array<String> keys; // Object only, same order as items
	};
}
