#include "DaydreamPCH.h"
#include "DataValue.h"

#include <cmath>

#include "ParseNumber.h"

namespace Daydream
{
	namespace
	{
		const DataValue nullValue;
	}

	DataValue::DataValue(Float32 _value) : type(Type::Number), number(_value)
	{
		if (!std::isfinite(_value)) return;
		const String text = ToString(_value);
		ParseNumber(text, number);
	}

	DataValue DataValue::MakeList(Array<DataValue> _items)
	{
		DataValue value;
		value.type = Type::List;
		value.items = Move(_items);
		return value;
	}

	DataValue DataValue::MakeObject()
	{
		DataValue value;
		value.type = Type::Object;
		return value;
	}

	void DataValue::Add(DataValue _value)
	{
		if (type == Type::Null) type = Type::List;
		DAYDREAM_CORE_ASSERT(type == Type::List, "Only a list can get another item!");
		items.Add(Move(_value));
	}

	void DataValue::Set(StringView _key, DataValue _value)
	{
		const UInt32 index = FindIndex(_key);
		if (index < items.Size()) items[index] = Move(_value);
		else TryAdd(String(_key), Move(_value));
	}

	bool DataValue::TryAdd(String _key, DataValue _value)
	{
		if (type == Type::Null) type = Type::Object;
		DAYDREAM_CORE_ASSERT(type == Type::Object, "Only an object has keys!");
		if (FindIndex(_key) < items.Size()) return false;

		keys.Add(Move(_key));
		items.Add(Move(_value));
		return true;
	}

	const DataValue& DataValue::At(UInt64 _index) const
	{
		return _index < items.Size() ? items[static_cast<UInt32>(_index)] : nullValue;
	}

	const DataValue& DataValue::Find(StringView _key) const
	{
		return At(FindIndex(_key));
	}

	UInt32 DataValue::AsUInt(UInt32 _default) const
	{
		if (type != Type::Number || number < 0.0 || number > UINT32_MAX || number != std::floor(number)) return _default;
		return static_cast<UInt32>(number);
	}

	UInt32 DataValue::FindIndex(StringView _key) const
	{
		for (UInt32 i = 0; i < keys.Size(); i++)
		{
			if (keys[i] == _key) return i;
		}
		return UINT32_MAX;
	}

	bool DataValue::operator==(const DataValue& _other) const
	{
		return type == _other.type && number == _other.number && string == _other.string && keys == _other.keys && items == _other.items;
	}
}
