#include "DaydreamPCH.h"
#include "UpdateList.h"

#include "Components/SpinComponent.h"
#include "Components/TransformComponent.h"

namespace Daydream
{
	void UpdateContext::Destroy(Entity _entity) const
	{
		Defer([_entity](Scene& _scene) { DestroyEntity(_scene, _entity); });
	}

	void UpdateList::Run(Scene& _scene, Float32 _deltaTime) const
	{
		Array<Function<void(Scene&)>> changes;
		const UpdateContext context(_scene, _deltaTime, changes);
		for (const Function<void(const UpdateContext&)>& function : functions)
		{
			function(context);
			for (const Function<void(Scene&)>& change : changes) change(_scene);
			changes.Clear();
		}
	}

	void AddEngineUpdates(UpdateList& _updates)
	{
		_updates.Add(UpdateSpin);
	}
}
