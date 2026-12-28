#pragma once

#include "Base/Data/DataValue.h"

namespace Daydream
{
	// Components of a scene file that this program doesn't know. They are kept so that saving the scene doesn't lose them.
	struct UnknownComponents
	{
		DataValue components;   // an object, like "components" in the file
	};
}
