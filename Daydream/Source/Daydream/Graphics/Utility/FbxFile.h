#pragma once

#include "Base/Base.h"

namespace Daydream
{
	// One value of an FBX node: a number, a text or an array of numbers
	struct FbxValue
	{
		char type = 0; // The letter FBX uses. Lower case for arrays
		Int64 integer = 0;
		Float64 number = 0.0;
		String data; // Text, or the bytes of an array

		const String& AsString() const { return data; }

		// Empty if this isn't an array
		template<typename T>
		Array<T> AsArray() const
		{
			switch (type)
			{
			case 'f': return Convert<T, Float32>();
			case 'd': return Convert<T, Float64>();
			case 'i': return Convert<T, Int32>();
			case 'l': return Convert<T, Int64>();
			default: return {};
			}
		}

	private:
		template<typename T, typename Stored>
		Array<T> Convert() const
		{
			Array<T> result(data.size() / sizeof(Stored));
			for (UInt32 i = 0; i < result.Size(); i++)
			{
				Stored value;
				memcpy(&value, data.data() + i * sizeof(Stored), sizeof(Stored));
				result[i] = static_cast<T>(value);
			}
			return result;
		}
	};

	// An FBX file is a tree of these. Looking up something that isn't there gives an empty one.
	struct FbxNode
	{
		String name;
		Array<FbxValue> values;
		Array<FbxNode> children;

		const FbxNode& Find(StringView _name) const;
		const FbxValue& GetValue(UInt64 _index) const;
	};

	// Reads the tree of a binary FBX file without knowing what the nodes mean.
	class FbxFile
	{
	public:
		// On failure returns false and _outError says what is wrong.
		static bool Parse(const String& _bytes, FbxNode& _outRoot, String& _outError);
	private:
		FbxFile() = default;
	};
}
