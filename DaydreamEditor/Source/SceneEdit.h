#pragma once

#include "Workspace.h"

namespace Daydream
{
	// 씬을 고치는 일 한 번. 고칠 엔티티를 먼저 알려야 되돌릴 수 있다.
	//
	//   SceneEdit edit(workspace, "Change Parent");
	//   SetParent(edit.Change(entity), entity, parent);
	//   edit.Finish();
	//
	// Finish를 부르지 않고 끝나면 전부 원래대로 돌아간다. 편집하는 중에 다른 SceneEdit을 만들면 바깥 편집에 합쳐진다
	class SceneEdit
	{
	public:
		// 플레이 중에는 만들지 않는다. 명령은 먼저 Workspace::CanEdit을 부른다.
		// _mergeKey가 같은 편집이 이어지면 Workspace::EndMerging까지 기록 하나로 합친다. 비어 있으면 합치지 않는다
		SceneEdit(Workspace& _workspace, StringView _name, StringView _mergeKey = "");
		~SceneEdit();
		SceneEdit(const SceneEdit&) = delete;
		SceneEdit& operator=(const SceneEdit&) = delete;

		// 컴포넌트, 이름, 부모, 위치를 바꾸기 전에 부른다. 돌려준 씬에서는 알린 엔티티만 바꾼다. 같은 엔티티에 여러 번 불러도 된다
		Scene& Change(Entity _entity);
		Entity Create(const String& _name = "");
		void Destroy(Entity _entity);      // 자식까지
		Scene& GetSceneToCreate() { return workspace.scene; }   // 엔티티를 만드는 엔진 함수에 넘긴다. 만들면 바로 AddCreated를 부른다
		void AddCreated(Entity _entity);   // 자식까지

		void Finish();

	private:
		struct Siblings
		{
			EntityId parent;
			Array<EntityId> entities;
		};

		void AddChange(EntityId _id, EntityState _before);
		UInt32 GetIndexBefore(Entity _entity, EntityId _parent);

		Workspace& workspace;
		SceneEdit* outer;
		String name;
		String mergeKey;
		Array<EntityId> selectionBefore;
		Array<EntityChange> changes;
		HashMap<EntityId, bool> changedIds;
		Array<Siblings> siblingsBefore;
		bool isFinished = false;
	};
}
