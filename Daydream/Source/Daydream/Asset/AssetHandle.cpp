#include "DaydreamPCH.h"
#include "AssetHandle.h"

#include <random>

namespace Daydream
{
	namespace
	{
		constexpr UInt32 TextLength = 36;

		bool IsDash(UInt32 _index) { return _index == 8 || _index == 13 || _index == 18 || _index == 23; }
	}

	AssetHandle AssetHandle::Generate()
	{
		std::random_device random;   // From the operating system, so there is no state to keep
		AssetHandle handle;
		handle.high = (static_cast<UInt64>(random()) << 32) | random();
		handle.low = (static_cast<UInt64>(random()) << 32) | random();
		// These bits mark a random UUID, version 4
		handle.high = (handle.high & ~0xF000ull) | 0x4000ull;
		handle.low = (handle.low & ~(3ull << 62)) | (2ull << 62);
		return handle;
	}

	bool AssetHandle::Parse(StringView _text, AssetHandle& _outHandle)
	{
		if (_text.Size() != TextLength) return false;

		AssetHandle handle;
		for (UInt32 i = 0; i < TextLength; i++)
		{
			const char current = _text[i];
			if (IsDash(i))
			{
				if (current != '-') return false;
				continue;
			}

			UInt64 digit = 0;
			if (current >= '0' && current <= '9') digit = static_cast<UInt64>(current - '0');
			else if (current >= 'a' && current <= 'f') digit = static_cast<UInt64>(current - 'a' + 10);
			else if (current >= 'A' && current <= 'F') digit = static_cast<UInt64>(current - 'A' + 10);
			else return false;

			UInt64& half = i < 18 ? handle.high : handle.low;
			half = (half << 4) | digit;
		}
		_outHandle = handle;
		return true;
	}

	String AssetHandle::ToString() const
	{
		String text(TextLength, '-');
		UInt32 digit = 0;
		for (UInt32 i = 0; i < TextLength; i++)
		{
			if (IsDash(i)) continue;
			const UInt64 half = digit < 16 ? high : low;
			text[i] = "0123456789abcdef"[(half >> (60 - 4 * (digit % 16))) & 0xF];
			digit++;
		}
		return text;
	}
}
