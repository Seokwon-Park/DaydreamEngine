#include "DaydreamPCH.h"
#include "ComponentList.h"

#include "Components/Sky.h"

namespace Daydream
{
	void AddEngineComponents(ComponentList& _components)
	{
		_components.Add("Sky", CreateDefaultSky());
	}
}
