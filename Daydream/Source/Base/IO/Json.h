#pragma once

#include "Base/Base.h"

namespace Daydream
{
	// A read-only JSON tree. Looking up something that isn't there gives a null value,
	// so lookups can be chained: json.Find("a").At(0).Find("b").AsString()
	class JsonValue
	{
	public:
		enum class Type
		{
			Null,
			Bool,
			Number,
			String,
			Array,
			Object,
		};

		// On failure returns false and _outError says what is wrong and where.
		static bool Parse(StringView _text, JsonValue& _outValue, String& _outError);

		Type GetType() const { return type; }
		bool IsNull() const { return type == Type::Null; }

		// Number of items in an array or object, 0 for anything else
		UInt32 GetSize() const { return static_cast<UInt32>(items.Size()); }
		const JsonValue& At(UInt64 _index) const;
		const JsonValue& Find(StringView _key) const;
		bool Has(StringView _key) const { return !Find(_key).IsNull(); }

		bool AsBool(bool _default = false) const { return type == Type::Bool ? number != 0.0 : _default; }
		Float64 AsNumber(Float64 _default = 0.0) const { return type == Type::Number ? number : _default; }
		Float32 AsFloat(Float32 _default = 0.0f) const { return static_cast<Float32>(AsNumber(_default)); }
		// _default as well if the number is negative, has a fraction or is too big
		UInt32 AsUInt(UInt32 _default = 0) const;
		const String& AsString() const { return string; }

	private:
		friend class JsonParser;

		Type type = Type::Null;
		Float64 number = 0.0;
		String string;
		Array<JsonValue> items;
		Array<String> keys; // Object only, same order as items
	};
}
