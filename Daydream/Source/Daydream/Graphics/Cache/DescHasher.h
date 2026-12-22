#pragma once

#define XXH_INLINE_ALL
#include "xxhash.h"

namespace Daydream
{
	// Hashes a desc value by value. Never hash a whole struct: the padding bytes
	// between its members are garbage, so equal descs would get different hashes.
	class DescHasher
	{
	public:
		template<typename... Values>
		void Add(const Values&... _values)
		{
			(AddValue(_values), ...);
		}

		UInt64 GetHash() const { return hash; }

	private:
		template<typename T>
		void AddValue(T _value)
		{
			static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T> || std::is_pointer_v<T>, "Add the members one by one");

			if constexpr (std::is_floating_point_v<T>)
			{
				// 0.0 and -0.0 are equal but have different bytes.
				if (_value == T(0)) _value = T(0);
			}
			hash = XXH64(&_value, sizeof(T), hash);
		}

		UInt64 hash = 0;
	};
}
