#pragma once

#include <functional>    // std::hash

#include "Base/Wrappers.h"

namespace Daydream
{
	// Tells the entities of a scene apart in files, undo and commands.
	// An Entity is only a place in memory. This stays the same when the scene is saved and opened again or copied.
	struct EntityId
	{
		UInt64 value = 0;   // 0: no entity

		static EntityId Generate();                               // Random
		static bool Parse(StringView _text, EntityId& _outId);    // Only takes what ToString makes, and not zero

		bool IsNull() const { return value == 0; }
		String ToString() const;                                  // 16 hexadecimal digits: "5f0c1d9ab37e4821"

		bool operator==(const EntityId& _other) const = default;
	};
}

template <>
struct std::hash<Daydream::EntityId>
{
	std::size_t operator()(const Daydream::EntityId& _id) const noexcept { return std::hash<Daydream::UInt64>{}(_id.value); }
};
