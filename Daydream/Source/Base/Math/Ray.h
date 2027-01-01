#pragma once

#include "DaydreamMath/DaydreamMath.h"

namespace Daydream
{
	// The points origin + direction * distance. The direction can have any length, and distances are measured in it.
	struct Ray
	{
		Vector3 origin;
		Vector3 direction;
	};
}
