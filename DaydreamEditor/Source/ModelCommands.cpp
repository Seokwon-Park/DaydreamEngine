#include "DaydreamPCH.h"
#include "Commands.h"

#include "SceneEdit.h"
#include "Daydream/Scene/ModelEntities.h"

// 모델을 읽으려면 엔진 전체가 필요하다. Tests/IO에서 Commands.cpp를 빌드할 수 있게 나눠 둔다
namespace Daydream
{
	EntityId CreateEntityFromModel(Workspace& _workspace, AssetManager& _assetManager, AssetHandle _model, String& _outError)
	{
		if (!_workspace.CanEdit(_outError)) return {};

		SceneEdit edit(_workspace, "Create Model");
		const Entity entity = CreateEntityFromModel(edit.GetSceneToCreate(), _assetManager, _model);
		if (entity.IsNull())
		{
			_outError = "there is no model " + _model.ToString();
			return {};
		}

		edit.AddCreated(entity);
		const EntityId id = GetId(_workspace.GetScene(), entity);
		_workspace.Select(id);
		edit.Finish();
		return id;
	}
}
