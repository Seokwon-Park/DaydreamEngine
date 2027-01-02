#pragma once

#include "PlaySession.h"
#include "Daydream/Scene/SceneFile.h"
#include "Daydream/Scene/Components/TransformComponent.h"

namespace Daydream
{
	class SceneEdit;

	// 되돌릴 때 맞출 엔티티 하나의 상태
	struct EntityState
	{
		bool exists = false;   // false면 나머지는 비어 있다
		EntityId parent;
		UInt32 index = 0;      // 형제 중 몇 번째인지
		DataValue data;        // WriteEntity의 결과

		bool operator==(const EntityState& _other) const = default;
	};

	struct EntityChange
	{
		EntityId id;
		EntityState before;
		EntityState after;
	};

	// 편집 중인 씬과 선택, 실행 취소 기록. 창도 GUI도 모르므로 Tests/IO에서 테스트하고 창 없이도 쓸 수 있다.
	// 씬은 SceneEdit으로만 고친다. 그래야 되돌릴 수 있다
	class Workspace
	{
	public:
		static constexpr UInt32 MaxRecords = 500;   // 넘으면 오래된 것부터 버린다

		// _updates는 플레이할 때 돌리는 것. 둘 다 이것보다 오래 살아야 한다
		Workspace(const ComponentList& _components, const UpdateList& _updates) : components(_components), updates(_updates) {}
		Workspace(const Workspace&) = delete;
		Workspace& operator=(const Workspace&) = delete;

		const Scene& GetScene() const { return scene; }   // 편집하는 씬. 저장하는 것도 이것이다. 플레이해도 바뀌지 않는다
		const Scene& GetShownScene() const { return play != nullptr ? play->GetScene() : scene; }   // 화면과 AI가 보는 씬. 플레이 중이면 그 복사본이다
		const ComponentList& GetComponents() const { return components; }
		void SetScene(Scene _scene);   // 플레이를 정지하고 선택과 기록을 비운다

		// 플레이하는 동안에는 씬을 고칠 수 없다. 실행 취소도 할 수 없다
		void Play();
		void Stop();
		bool IsPlaying() const { return play != nullptr; }
		PlaySession* GetPlay() { return play.Get(); }   // 플레이 중이 아니면 nullptr
		bool CanEdit(String& _outError) const;          // 플레이 중이면 이유를 쓰고 false를 돌려준다. 씬을 고치는 명령은 이것부터 부른다

		// 되돌리지 않는 것
		void SetSceneName(const String& _name) { scene.name = _name; }
		void UpdateWorldTransforms() { Daydream::UpdateWorldTransforms(scene); }   // 매 프레임 그리기 전에 부른다

		// 여러 개를 고를 수 있고 마지막 것이 기준이다. 속성 창은 모두를 고치고 기즈모는 기준 하나만 옮긴다. 선택을 바꾸는 것은 기록하지 않는다
		EntityId GetSelection() const { return selection.IsEmpty() ? EntityId{} : selection.Last(); }   // 기준. 없으면 null
		const Array<EntityId>& GetSelectedEntities() const { return selection; }
		bool IsSelected(EntityId _entity) const { return selectedIds.Contains(_entity); }
		void Select(EntityId _entity);                     // 이것만 고른다. 보이는 씬에 없는 엔티티면 선택이 없어진다
		void SelectEntities(Array<EntityId> _entities);    // 보이는 씬에 없는 것은 빠진다. 같은 것이 여러 번 있으면 마지막 자리에만 남는다
		void ToggleSelection(EntityId _entity);            // 넣거나 뺀다. 넣으면 기준이 된다

		bool CanUndo() const { return position > 0; }
		bool CanRedo() const { return position < records.Size(); }
		StringView GetUndoName() const { return CanUndo() ? StringView(records[position - 1].name) : StringView(); }   // "Change Parent"
		StringView GetRedoName() const { return CanRedo() ? StringView(records[position].name) : StringView(); }
		bool Undo();   // 되돌릴 것이 없거나 플레이 중이면 false
		bool Redo();

		// mergeKey가 같은 편집들은 이것을 부를 때까지 기록 하나가 된다
		void EndMerging();
		// 값을 바꾸고 있는 위젯. 값을 바꾸기 직전에 부른다. 다른 위젯으로 옮겼으면 EndMerging을 부른다
		// 0이면 방금 놓았거나 Enter나 Esc로 끝낸 것이라 그 위젯의 편집에 이어진다
		void SetEditSource(UInt64 _widget);
		// 매 프레임 끝에 부른다. 바꾸고 있는 위젯이 없으면(0) EndMerging을 부른다
		void UpdateEditSource(UInt64 _widget);

	private:
		friend class SceneEdit;

		struct Record
		{
			String name;
			String mergeKey;
			Array<EntityChange> changes;
			Array<EntityId> selectionBefore;
			Array<EntityId> selectionAfter;
		};

		static bool IsSame(const Array<EntityChange>& _changes);
		EntityState GetState(EntityId _id) const;
		void Restore(const Array<EntityChange>& _changes, EntityState EntityChange::* _state);
		void AddRecord(Record _record);   // after와 selectionAfter는 여기서 채운다

		const ComponentList& components;
		const UpdateList& updates;
		Scene scene;
		UniquePtr<PlaySession> play;     // 플레이하는 동안만 있다
		Array<EntityId> selection;
		HashSet<EntityId> selectedIds;   // selection에 있는 것

		Array<Record> records;
		UInt32 position = 0;             // 이 앞의 기록은 되돌릴 수 있고, 여기부터는 다시 실행할 수 있다
		bool isMerging = false;          // 마지막 기록에 다음 편집을 합칠 수 있다
		UInt64 editSource = 0;
		SceneEdit* currentEdit = nullptr;
	};
}
