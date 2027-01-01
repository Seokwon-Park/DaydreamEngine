#include "DaydreamPCH.h"
#include "SceneEdit.h"

namespace Daydream
{
	namespace
	{
		// _entity와 그 아래 전부. 부모가 자식보다 앞에 온다
		Array<Entity> GetTree(const Scene& _scene, Entity _entity)
		{
			Array<Entity> tree;
			if (_scene.store.Find<HierarchyComponent>(_entity) != nullptr) tree.Add(_entity);
			for (UInt32 i = 0; i < tree.Size(); i++)
			{
				for (Entity child : _scene.store.Find<HierarchyComponent>(tree[i])->children) tree.Add(child);
			}
			return tree;
		}
	}

	SceneEdit::SceneEdit(Workspace& _workspace, StringView _name, StringView _mergeKey)
		: workspace(_workspace), outer(_workspace.currentEdit), name(_name), mergeKey(_mergeKey), selectionBefore(_workspace.selection)
	{
		DAYDREAM_ASSERT(!workspace.IsPlaying(), "The scene can't be edited while it is playing!");
		workspace.currentEdit = this;
	}

	SceneEdit::~SceneEdit()
	{
		if (isFinished) return;

		workspace.currentEdit = outer;
		workspace.Restore(changes, &EntityChange::before);
		workspace.SelectEntities(selectionBefore);
	}

	Scene& SceneEdit::Change(Entity _entity)
	{
		const EntityId id = GetId(workspace.scene, _entity);
		DAYDREAM_ASSERT(!id.IsNull(), "There is no such entity!");
		if (id.IsNull() || changedIds.Contains(id)) return workspace.scene;

		if (outer != nullptr) outer->Change(_entity);
		EntityState before = workspace.GetState(id);
		before.index = GetIndexBefore(_entity, before.parent);
		AddChange(id, Move(before));
		return workspace.scene;
	}

	Entity SceneEdit::Create(const String& _name)
	{
		const Entity entity = CreateEntity(workspace.scene, _name);
		AddCreated(entity);
		return entity;
	}

	void SceneEdit::Destroy(Entity _entity)
	{
		for (Entity entity : GetTree(workspace.scene, _entity)) Change(entity);
		DestroyEntity(workspace.scene, _entity);
	}

	void SceneEdit::AddCreated(Entity _entity)
	{
		if (outer != nullptr) outer->AddCreated(_entity);
		for (Entity entity : GetTree(workspace.scene, _entity))
		{
			const EntityId id = GetId(workspace.scene, entity);
			if (!changedIds.Contains(id)) AddChange(id, {});
		}
	}

	void SceneEdit::Finish()
	{
		DAYDREAM_ASSERT(!isFinished && workspace.currentEdit == this, "This edit is finished already, or one inside it is not!");
		isFinished = true;
		workspace.currentEdit = outer;
		if (outer != nullptr) return;   // 바깥 편집도 같은 엔티티들을 알고 있다

		workspace.AddRecord({ Move(name), Move(mergeKey), Move(changes), selectionBefore, {} });
	}

	void SceneEdit::AddChange(EntityId _id, EntityState _before)
	{
		changedIds[_id] = true;
		changes.Add({ _id, Move(_before), {} });
	}

	// 이 편집이 시작될 때의 위치. 앞에 있던 형제를 이미 옮기거나 지웠으면 지금 위치와 다르다
	UInt32 SceneEdit::GetIndexBefore(Entity _entity, EntityId _parent)
	{
		const EntityId id = GetId(workspace.scene, _entity);
		for (const Siblings& siblings : siblingsBefore)
		{
			if (siblings.parent == _parent) return static_cast<UInt32>(siblings.entities.Find(id));
		}

		// 처음 보는 부모다. 원래 자식 중에 바뀐 것은 아직 없고, 바뀐 엔티티가 있다면 다른 곳에서 들어온 것이다
		const HierarchyComponent* parent = workspace.scene.store.Find<HierarchyComponent>(GetParent(workspace.scene, _entity));
		Siblings& siblings = siblingsBefore.Add({ _parent, {} });
		for (Entity sibling : parent != nullptr ? parent->children : workspace.scene.rootEntities)
		{
			const EntityId siblingId = GetId(workspace.scene, sibling);
			if (!changedIds.Contains(siblingId)) siblings.entities.Add(siblingId);
		}
		return static_cast<UInt32>(siblings.entities.Find(id));
	}
}
