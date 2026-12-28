#pragma once

#include "Daydream/Scene/EntityId.h"

namespace Daydream
{
	// Every entity made by CreateEntity has one, and it never changes.
	struct IdComponent
	{
		EntityId id;
	};
}
