#include "DaydreamPCH.h"
#include "EntityId.h"

#include <random>

namespace Daydream
{
	EntityId EntityId::Generate()
	{
		std::random_device random;   // From the operating system, so there is no state to keep
		EntityId id;
		while (id.IsNull())
		{
			id.value = (static_cast<UInt64>(random()) << 32) | random();
		}
		return id;
	}

	bool EntityId::Parse(StringView _text, EntityId& _outId)
	{
		if (_text.Size() != 16) return false;

		UInt64 value = 0;
		for (const char digit : _text)
		{
			value <<= 4;
			if (digit >= '0' && digit <= '9') value |= static_cast<UInt64>(digit - '0');
			else if (digit >= 'a' && digit <= 'f') value |= static_cast<UInt64>(digit - 'a' + 10);
			else return false;
		}
		if (value == 0) return false;

		_outId.value = value;
		return true;
	}

	String EntityId::ToString() const
	{
		String text(16, '0');
		for (UInt32 i = 0; i < 16; i++)
		{
			text[i] = "0123456789abcdef"[(value >> (60 - 4 * i)) & 0xF];
		}
		return text;
	}
}
