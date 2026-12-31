#include "NameField.h"

#include "Daydream.h"
#include "UIPanel.h"
#include "../Commands.h"

namespace Daydream
{
	Reverie::InputTextResult DrawNameField(Reverie::Context& _gui, std::string_view _label, Workspace& _workspace, EntityId _entity)
	{
		const Scene& scene = _workspace.GetShownScene();
		const Entity entity = FindEntity(scene, _entity);
		const NameComponent* component = scene.store.Find<NameComponent>(entity);
		std::string name(ToStdView(component != nullptr ? StringView(component->name) : StringView()));
		const String hint = GetDisplayName(scene, entity);
		const Reverie::InputTextResult result = Reverie::InputText(_gui, _label, name, { .hint = ToStdView(hint) });
		if (result.changed && !_workspace.IsPlaying())
		{
			_workspace.SetEditSource(GetEditingWidget(_gui));
			String error;
			if (!RenameEntity(_workspace, _entity, name.c_str(), error)) DAYDREAM_ERROR("Could not rename: {}", error);
		}
		return result;
	}
}
