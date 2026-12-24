#pragma once

#include "DreamECS/Entity.h"

#include <Base/Base.h>

namespace Daydream
{
	using DreamECS::Entity;

	// Every entity made by CreateEntity has one. Read it freely, but change it only with SetParent.
	struct HierarchyComponent
	{
		Entity parent;             // null for an entity at the top, which is in Scene::rootEntities
		Array<Entity> children;    // in the order they are shown
	};
}
