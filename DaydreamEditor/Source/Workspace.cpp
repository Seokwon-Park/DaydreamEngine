#include "DaydreamPCH.h"
#include "Workspace.h"

#include "DreamTL/Algorithm.h"

namespace Daydream
{
	void Workspace::SetScene(Scene _scene)
	{
		DAYDREAM_ASSERT(currentEdit == nullptr, "The scene is being edited!");
		play.Reset();
		scene = Move(_scene);
		Select({});
		records.Clear();
		position = 0;
		isMerging = false;
	}

	void Workspace::Play()
	{
		DAYDREAM_ASSERT(currentEdit == nullptr, "The scene is being edited!");
		if (play != nullptr) return;
		EndMerging();
		play = MakeUnique<PlaySession>(scene, updates);
	}

	void Workspace::Stop()
	{
		play.Reset();
		SelectEntities(selection);   // 플레이 중에 만든 엔티티였을 수 있다
	}

	bool Workspace::CanEdit(String& _outError) const
	{
		if (play == nullptr) return true;
		_outError = "the scene can't be edited while it is playing. Stop it first";
		return false;
	}

	void Workspace::Select(EntityId _entity)
	{
		SelectEntities({ _entity });
	}

	void Workspace::SelectEntities(Array<EntityId> _entities)
	{
		selection.Clear();
		selectedIds.Clear();
		for (UInt32 i = static_cast<UInt32>(_entities.Size()); i-- > 0;)
		{
			const EntityId id = _entities[i];
			if (selectedIds.Contains(id) || FindEntity(GetShownScene(), id).IsNull()) continue;
			selectedIds.Add(id);
			selection.Add(id);
		}
		for (UInt32 i = 0, j = static_cast<UInt32>(selection.Size()); i + 1 < j; i++) DreamTL::Swap(selection[i], selection[--j]);   // 뒤에서부터 모았다
	}

	void Workspace::ToggleSelection(EntityId _entity)
	{
		Array<EntityId> entities = selection;
		if (IsSelected(_entity)) entities.RemoveAt(entities.Find(_entity));
		else entities.Add(_entity);
		SelectEntities(Move(entities));
	}

	bool Workspace::Undo()
	{
		if (currentEdit != nullptr || play != nullptr) return false;
		EndMerging();
		if (!CanUndo()) return false;

		const Record& record = records[--position];
		Restore(record.changes, &EntityChange::before);
		SelectEntities(record.selectionBefore);
		return true;
	}

	bool Workspace::Redo()
	{
		if (currentEdit != nullptr || play != nullptr) return false;
		EndMerging();
		if (!CanRedo()) return false;

		const Record& record = records[position++];
		Restore(record.changes, &EntityChange::after);
		SelectEntities(record.selectionAfter);
		return true;
	}

	void Workspace::EndMerging()
	{
		if (!isMerging) return;
		isMerging = false;

		// 끌다가 처음 값으로 돌아왔다
		if (IsSame(records.Last().changes))
		{
			records.Pop();
			position--;
		}
	}

	void Workspace::SetEditSource(UInt64 _widget)
	{
		if (_widget == 0 || _widget == editSource) return;
		EndMerging();
		editSource = _widget;
	}

	void Workspace::UpdateEditSource(UInt64 _widget)
	{
		SetEditSource(_widget);
		if (_widget == 0) EndMerging();
	}

	bool Workspace::IsSame(const Array<EntityChange>& _changes)
	{
		for (const EntityChange& change : _changes)
		{
			if (!(change.before == change.after)) return false;
		}
		return true;
	}

	EntityState Workspace::GetState(EntityId _id) const
	{
		const Entity entity = FindEntity(scene, _id);
		if (entity.IsNull()) return {};
		return { true, GetId(scene, GetParent(scene, entity)), GetSiblingIndex(scene, entity), WriteEntity(scene, entity, components) };
	}

	void Workspace::Restore(const Array<EntityChange>& _changes, EntityState EntityChange::* _state)
	{
		bool isPlaced = true;
		for (const EntityChange& change : _changes)
		{
			const EntityState current = GetState(change.id);
			const EntityState& wanted = change.*_state;
			isPlaced &= current.exists == wanted.exists && current.parent == wanted.parent && current.index == wanted.index;
			if (!wanted.exists || (current.exists && current.data == wanted.data)) continue;

			String error;
			if (!ReadEntity(wanted.data, components, scene, error))
			{
				DAYDREAM_ERROR("[Workspace] Cannot restore the entity {}: {}", change.id.ToString(), error);
			}
		}
		if (isPlaced) return;

		// 바뀐 엔티티를 모두 맨 위 단계의 끝으로 뺀 뒤 앞자리부터 넣는다. 나머지 엔티티의 순서는 바뀐 적이 없으므로 목록이 정확히 돌아온다.
		// 먼저 모두 빼기 때문에 서로 부모와 자식이 뒤바뀐 엔티티도 넣을 수 있다
		Array<const EntityChange*> order;
		for (const EntityChange& change : _changes)
		{
			const Entity entity = FindEntity(scene, change.id);
			if (entity.IsNull()) continue;
			SetParent(scene, entity, Entity{}, UINT32_MAX);
			if ((change.*_state).exists) order.Add(&change);
		}
		DreamTL::Sort(order.Data(), order.Data() + order.Size(), [_state](const EntityChange* _a, const EntityChange* _b) { return (_a->*_state).index < (_b->*_state).index; });
		for (const EntityChange* change : order)
		{
			const EntityState& wanted = change->*_state;
			SetParent(scene, FindEntity(scene, change->id), FindEntity(scene, wanted.parent), wanted.index);
		}

		for (const EntityChange& change : _changes)
		{
			const Entity entity = FindEntity(scene, change.id);
			if (!(change.*_state).exists && !entity.IsNull()) DestroyEntity(scene, entity);
		}
	}

	void Workspace::AddRecord(Record _record)
	{
		for (EntityChange& change : _record.changes) change.after = GetState(change.id);
		SelectEntities(selection);   // 선택한 엔티티를 지웠을 수 있다
		_record.selectionAfter = selection;

		if (IsSame(_record.changes)) return;

		if (isMerging && !_record.mergeKey.IsEmpty() && records.Last().mergeKey == _record.mergeKey && records.Last().name == _record.name)
		{
			Record& last = records.Last();
			bool hasSameEntities = last.changes.Size() == _record.changes.Size();
			for (UInt32 i = 0; hasSameEntities && i < last.changes.Size(); i++) hasSameEntities = last.changes[i].id == _record.changes[i].id;
			if (hasSameEntities)
			{
				for (UInt32 i = 0; i < last.changes.Size(); i++) last.changes[i].after = Move(_record.changes[i].after);
				last.selectionAfter = _record.selectionAfter;
				return;
			}
		}

		EndMerging();
		while (CanRedo()) records.Pop();
		if (records.Size() == MaxRecords) records.RemoveAt(0);
		isMerging = !_record.mergeKey.IsEmpty();
		records.Add(Move(_record));
		position = static_cast<UInt32>(records.Size());
	}
}
