#pragma once

namespace Daydream
{
	struct BlendStateDesc
	{
		UInt32 temp = 0;

		bool operator==(const BlendStateDesc&) const = default;
	};

}