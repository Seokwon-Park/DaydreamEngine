#pragma once

#include <compare>
#include <functional>    // std::hash

#include "Base/Wrappers.h"

namespace Daydream
{
	// Tells assets apart, also in files. The .ddmeta file next to an asset has its handle.
	class AssetHandle
	{
	public:
		AssetHandle() = default;                                          // Not valid
		explicit AssetHandle(StringView _text) { Parse(_text, *this); }   // Not valid if _text is wrong

		static AssetHandle Generate();   // Random
		// Takes text like "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7". If it is wrong, returns false and changes nothing.
		static bool Parse(StringView _text, AssetHandle& _outHandle);

		String ToString() const;
		bool IsValid() const { return high != 0 || low != 0; }

		auto operator<=>(const AssetHandle& _other) const = default;

	private:
		UInt64 high = 0;
		UInt64 low = 0;

		friend struct std::hash<Daydream::AssetHandle>;
	};
}

template <>
struct std::hash<Daydream::AssetHandle>
{
	std::size_t operator()(const Daydream::AssetHandle& _handle) const noexcept
	{
		return std::hash<Daydream::UInt64>{}(_handle.high ^ (_handle.low * 0x9E3779B97F4A7C15));
	}
};
