#include "DaydreamPCH.h"
#include "ComponentRegistry.h"

#include "CameraComponent.h"

namespace Daydream
{
	void ComponentRegistry::Init()
	{
		DAYDREAM_CORE_ASSERT(!instance, "ComponentRegistry must be initialized only 1 time")
		instance = new ComponentRegistry();

		REGISTER_COMPONENT(CameraComponent);
	}

	void ComponentRegistry::Shutdown()
	{
		delete instance;
	}
}