#pragma once

#include "Workspace.h"
#include "Daydream/Asset/AssetHandle.h"

namespace Daydream
{
	class AssetManager;

	// 씬을 고치는 명령. 패널과 단축키, AI가 모두 이것을 쓴다.
	// 하나가 실행 취소 기록 하나가 된다. 실패하면 아무것도 바꾸지 않고 _outError에 이유를 쓴다. 플레이 중에는 모두 실패한다.
	// 여러 명령을 한 번에 되돌리려면 SceneEdit 안에서 부른다

	// 만든 엔티티를 선택한다. _parent가 null이면 맨 위에 만든다. 실패하면 null
	EntityId CreateEntity(Workspace& _workspace, const String& _name, EntityId _parent, String& _outError);
	// Camera 컴포넌트가 있는 엔티티를 맨 위에 만들고 선택한다
	EntityId CreateCamera(Workspace& _workspace, String& _outError);
	// 모델의 노드마다 엔티티를 만들고 맨 위의 것을 선택한다
	EntityId CreateEntityFromModel(Workspace& _workspace, AssetManager& _assetManager, AssetHandle _model, String& _outError);
	// 자식까지
	bool DeleteEntity(Workspace& _workspace, EntityId _entity, String& _outError);
	// 자식까지 복사해서 바로 다음 형제로 두고 선택한다. "Box"를 복사하면 "Box 2"가 된다. 실패하면 null
	EntityId DuplicateEntity(Workspace& _workspace, EntityId _entity, String& _outError);

	// 여러 엔티티에 한 번에 한다. 기록도 하나다. 부모도 들어 있는 엔티티는 부모를 따라가므로 따로 하지 않는다
	bool DeleteEntities(Workspace& _workspace, const Array<EntityId>& _entities, String& _outError);
	// 복사한 것들을 목록에 보이는 순서로 돌려주고 모두 선택한다. 실패하면 비어 있다
	Array<EntityId> DuplicateEntities(Workspace& _workspace, const Array<EntityId>& _entities, String& _outError);
	// 목록에 보이는 순서대로 새 부모의 끝에 놓인다
	bool SetParents(Workspace& _workspace, const Array<EntityId>& _entities, EntityId _parent, String& _outError);

	// 아래 넷은 하나만 고치는 같은 이름의 명령과 같고, 부모와 자식이 함께 들어 있으면 둘 다 고친다.
	// 한 엔티티라도 할 수 없으면 아무것도 바꾸지 않는다
	bool SetFields(Workspace& _workspace, const Array<EntityId>& _entities, StringView _component, StringView _field, const DataValue& _value, String& _outError);
	bool AddComponents(Workspace& _workspace, const Array<EntityId>& _entities, StringView _component, String& _outError);
	bool RemoveComponents(Workspace& _workspace, const Array<EntityId>& _entities, StringView _component, String& _outError);
	bool ReplaceComponents(Workspace& _workspace, const Array<EntityId>& _entities, StringView _from, StringView _to, String& _outError);
	bool CanAddComponents(const Workspace& _workspace, const Array<EntityId>& _entities, StringView _component, String& _outError);

	// 새 부모의 마지막 자식이 된다. _parent가 null이면 맨 위로 옮긴다
	bool SetParent(Workspace& _workspace, EntityId _entity, EntityId _parent, String& _outError);
	// 비어 있으면 이름을 없앤다. 이어서 부르면 Workspace::EndMerging까지 기록 하나로 합친다
	bool RenameEntity(Workspace& _workspace, EntityId _entity, const String& _name, String& _outError);

	// _value는 씬 파일의 값과 같다. Transform은 {"position": [0, 1, 0]}처럼 바꿀 부분만 주어도 된다.
	// 목록 안의 null은 지금 값을 남긴다. [null, 2, null]은 y만 바꾼다. min과 max를 벗어나면 실패한다.
	// 같은 엔티티들의 같은 필드에 이어서 부르면 Workspace::EndMerging까지 기록 하나로 합친다
	bool SetField(Workspace& _workspace, EntityId _entity, StringView _component, StringView _field, const DataValue& _value, String& _outError);

	// 기본값으로 붙인다
	bool AddComponent(Workspace& _workspace, EntityId _entity, StringView _component, String& _outError);
	// 이미 있거나 같은 그룹의 컴포넌트가 있으면 붙일 수 없다
	bool CanAddComponent(const Workspace& _workspace, EntityId _entity, StringView _component, String& _outError);
	// Transform처럼 꼭 있어야 하는 것은 뺄 수 없다
	bool RemoveComponent(Workspace& _workspace, EntityId _entity, StringView _component, String& _outError);
	// 같은 그룹의 컴포넌트로 바꾼다. 이름과 종류가 같은 필드의 값은 남는다
	bool ReplaceComponent(Workspace& _workspace, EntityId _entity, StringView _from, StringView _to, String& _outError);
}
