#include "DaydreamPCH.h"

#include "SceneEdit.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct Fixture
	{
		ComponentList components = MakeComponents();
		UpdateList updates;
		Workspace workspace{ components, updates };

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		const Scene& GetScene() const { return workspace.GetScene(); }
		DataValue Write() const { return WriteScene(GetScene(), components); }

		EntityId Create(const String& _name)
		{
			SceneEdit edit(workspace, "Create Entity");
			const Entity entity = edit.Create(_name);
			edit.Finish();
			return GetId(GetScene(), entity);
		}

		void SetX(EntityId _entity, Float32 _x, StringView _mergeKey = "")
		{
			SceneEdit edit(workspace, "Set Position", _mergeKey);
			const Entity entity = FindEntity(GetScene(), _entity);
			edit.Change(entity).store.Find<TransformComponent>(entity)->local.position.x = _x;
			edit.Finish();
		}

		Float32 GetX(EntityId _entity) const { return GetScene().store.Find<TransformComponent>(FindEntity(GetScene(), _entity))->local.position.x; }

		UInt32 CountUndo() const
		{
			// 복사할 수 없으므로 되돌렸다가 다시 실행한다
			Workspace& mutableWorkspace = const_cast<Workspace&>(workspace);
			UInt32 count = 0;
			while (mutableWorkspace.Undo()) count++;
			for (UInt32 i = 0; i < count; i++) mutableWorkspace.Redo();
			return count;
		}
	};

	struct Random
	{
		UInt64 state;

		UInt32 Next(UInt32 _count)
		{
			state = state * 6364136223846793005ull + 1442695040888963407ull;
			return static_cast<UInt32>(state >> 33) % _count;
		}
	};
}

TEST(Undo, UndoAndRedo)
{
	Fixture test;
	Workspace& workspace = test.workspace;
	CHECK(!workspace.Undo());
	CHECK(!workspace.Redo());
	CHECK(workspace.GetUndoName() == "");

	const DataValue empty = test.Write();
	const EntityId a = test.Create("A");
	const DataValue created = test.Write();
	test.SetX(a, 5.0f);
	const DataValue moved = test.Write();
	CHECK(workspace.GetUndoName() == "Set Position");
	CHECK(!workspace.CanRedo());

	CHECK(workspace.Undo());
	CHECK(test.Write() == created);
	CHECK(workspace.GetUndoName() == "Create Entity");
	CHECK(workspace.GetRedoName() == "Set Position");
	CHECK(workspace.Undo());
	CHECK(test.Write() == empty);
	CHECK(!workspace.Undo());

	CHECK(workspace.Redo());
	CHECK(test.Write() == created);   // 같은 ID로 돌아온다
	CHECK(workspace.Redo());
	CHECK(test.Write() == moved);
	CHECK(!workspace.Redo());

	// 되돌린 뒤 새로 편집하면 다시 실행할 것이 없어진다
	workspace.Undo();
	test.SetX(a, 7.0f);
	CHECK(!workspace.CanRedo());
	workspace.Undo();
	CHECK(test.Write() == created);
}

// 한 편집에서 형제 여럿을 지우면, 뒤에 지운 것의 위치는 그때가 아니라 편집을 시작할 때의 위치여야 한다
TEST(Undo, SeveralSiblingsInOneEdit)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), c = test.Create("C"), d = test.Create("D");
	const auto find = [&](EntityId _id) { return FindEntity(test.GetScene(), _id); };
	const DataValue before = test.Write();
	{
		SceneEdit edit(test.workspace, "Delete");
		edit.Destroy(find(a));
		edit.Destroy(find(b));
		SetParent(edit.Change(find(d)), find(d), Entity{}, 0);
		edit.Finish();
	}
	const DataValue after = test.Write();
	CHECK(test.GetScene().rootEntities.Size() == 2u);
	test.workspace.Undo();
	CHECK(test.Write() == before);
	test.workspace.Redo();
	CHECK(test.Write() == after);
	test.workspace.Undo();

	// 부모와 자식이 서로 바뀐다
	{
		SceneEdit edit(test.workspace, "Change Parent");
		SetParent(edit.Change(find(b)), find(b), find(a));
		SetParent(edit.Change(find(c)), find(c), find(b));
		edit.Finish();
	}
	const DataValue nested = test.Write();
	{
		SceneEdit edit(test.workspace, "Change Parent");
		SetParent(edit.Change(find(b)), find(b), Entity{}, 0);
		SetParent(edit.Change(find(a)), find(a), find(c));
		edit.Finish();
	}
	const DataValue swapped = test.Write();
	test.workspace.Undo();
	CHECK(test.Write() == nested);
	test.workspace.Redo();
	CHECK(test.Write() == swapped);
}

TEST(Undo, DeleteBringsBackChildren)
{
	Fixture test;
	const EntityId root = test.Create("Root"), child = test.Create("Child"), grandchild = test.Create("Grandchild");
	test.Create("Other");
	const auto find = [&](EntityId _id) { return FindEntity(test.GetScene(), _id); };
	{
		SceneEdit edit(test.workspace, "Change Parent");
		SetParent(edit.Change(find(child)), find(child), find(root));
		SetParent(edit.Change(find(grandchild)), find(grandchild), find(child));
		edit.Finish();
	}
	const DataValue before = test.Write();
	{
		SceneEdit edit(test.workspace, "Delete Entity");
		edit.Destroy(find(root));
		edit.Finish();
	}
	CHECK(test.GetScene().store.GetAliveCount() == 1u);
	test.workspace.Undo();
	CHECK(test.Write() == before);
	CHECK(GetParent(test.GetScene(), find(grandchild)) == find(child));
	test.workspace.Redo();
	CHECK(test.GetScene().store.GetAliveCount() == 1u);
}

TEST(Undo, UnfinishedEditChangesNothing)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B");
	test.workspace.Select(a);
	test.SetX(a, 1.0f);
	test.workspace.Undo();
	const DataValue before = test.Write();
	{
		SceneEdit edit(test.workspace, "Failed");
		const Entity entity = FindEntity(test.GetScene(), a), other = FindEntity(test.GetScene(), b);
		edit.Change(entity).store.Set(entity, PointLightComponent{});
		SetParent(edit.Change(entity), entity, other);
		const Entity created = edit.Create("C");
		SetParent(edit.Change(created), created, entity);
		test.workspace.Select(GetId(test.GetScene(), created));
		edit.Destroy(other);
		CHECK(!test.workspace.Undo());   // 편집하는 중에는 되돌릴 수 없다
	}
	CHECK(test.Write() == before);
	CHECK(test.workspace.GetSelection() == a);
	CHECK(test.workspace.CanRedo());   // 기록도 그대로다
	CHECK(test.workspace.GetRedoName() == "Set Position");
}

TEST(Undo, NoRecordWithoutAChange)
{
	Fixture test;
	const EntityId a = test.Create("A");
	test.SetX(a, 1.0f);
	test.workspace.Undo();
	test.SetX(a, 0.0f);   // 원래 0이다
	{
		SceneEdit edit(test.workspace, "Create And Delete");
		edit.Destroy(edit.Create("B"));
		edit.Finish();
	}
	CHECK(test.workspace.GetUndoName() == "Create Entity");
	CHECK(test.workspace.GetRedoName() == "Set Position");
}

TEST(Undo, NestedEditsAreOneRecord)
{
	Fixture test;
	const DataValue before = test.Write();
	{
		SceneEdit edit(test.workspace, "Build");
		const EntityId a = test.Create("A");
		test.SetX(a, 3.0f);
		{
			SceneEdit failed(test.workspace, "Failed");
			failed.Destroy(FindEntity(test.GetScene(), a));
			failed.Create("X");
		}
		CHECK(test.GetX(a) == 3.0f);   // 안쪽 편집이 실패하면 그것만 돌아간다
		CHECK(test.GetScene().rootEntities.Size() == 1u);
		test.Create("B");
		edit.Finish();
	}
	const DataValue after = test.Write();
	CHECK(test.GetScene().rootEntities.Size() == 2u);
	CHECK(test.workspace.GetUndoName() == "Build");
	CHECK(test.CountUndo() == 1u);
	CHECK(test.Write() == after);
	test.workspace.Undo();
	CHECK(test.Write() == before);
}

TEST(Undo, Merge)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B");

	// 끄는 동안의 편집은 하나로 합쳐진다
	for (UInt32 i = 1; i <= 10; i++) test.SetX(a, static_cast<Float32>(i), "x");
	test.workspace.EndMerging();
	CHECK(test.CountUndo() == 3u);
	for (UInt32 i = 11; i <= 20; i++) test.SetX(a, static_cast<Float32>(i), "x");   // 놓았다가 다시 끌었다
	CHECK(test.CountUndo() == 4u);
	CHECK(test.GetX(a) == 20.0f);
	test.workspace.Undo();
	CHECK(test.GetX(a) == 10.0f);
	test.workspace.Undo();
	CHECK(test.GetX(a) == 0.0f);
	test.workspace.Redo();
	CHECK(test.GetX(a) == 10.0f);

	// 다시 실행한 기록에는 합치지 않는다
	test.SetX(a, 11.0f, "x");
	test.workspace.Undo();
	CHECK(test.GetX(a) == 10.0f);

	// 다른 필드나 다른 엔티티에는 합치지 않는다
	test.SetX(a, 1.0f, "x");
	test.SetX(a, 2.0f, "other");
	test.SetX(b, 2.0f, "other");
	CHECK(test.CountUndo() == 6u);

	// 처음 값으로 돌아오면 기록이 남지 않는다
	test.SetX(b, 5.0f, "drag");
	test.SetX(b, 6.0f, "drag");
	test.SetX(b, 2.0f, "drag");
	test.workspace.EndMerging();
	CHECK(test.CountUndo() == 6u);
	test.workspace.EndMerging();
	CHECK(test.CountUndo() == 6u);
}

// 끌기가 시작되는 프레임의 변경은 앞의 편집이 아니라 새 끌기에 들어간다
TEST(Undo, EditSource)
{
	Fixture test;
	const EntityId a = test.Create("A");
	const auto drag = [&](UInt64 _widget, Float32 _x)
		{
			test.workspace.SetEditSource(_widget);
			test.SetX(a, _x, "x");
			test.workspace.UpdateEditSource(_widget);
		};
	drag(1, 1.0f);
	drag(1, 2.0f);
	drag(2, 3.0f);   // 놓지 않고 바로 다른 칸을 눌렀다
	drag(2, 4.0f);
	CHECK(test.CountUndo() == 3u);
	drag(2, 5.0f);
	test.workspace.UpdateEditSource(0);   // 놓았다
	drag(2, 6.0f);
	test.workspace.UpdateEditSource(0);
	drag(0, 7.0f);   // 위젯 없이 바꾼 것은 하나씩
	drag(0, 8.0f);
	CHECK(test.CountUndo() == 7u);

	drag(3, 9.0f);
	drag(0, 10.0f);   // 놓은 프레임에 바뀐 것까지 하나다
	CHECK(test.CountUndo() == 8u);
	drag(3, 11.0f);
	drag(3, 12.0f);
	drag(0, 10.0f);   // Esc로 처음 값이 되었다
	CHECK(test.CountUndo() == 8u);
	test.workspace.Undo();
	CHECK(test.GetX(a) == 8.0f);

	test.workspace.Undo();
	CHECK(test.GetX(a) == 7.0f);
}

TEST(Undo, Selection)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B");
	CHECK(test.workspace.GetSelection().IsNull());
	test.workspace.Select(a);
	{
		SceneEdit edit(test.workspace, "Delete Entity");
		edit.Destroy(FindEntity(test.GetScene(), a));
		edit.Finish();
	}
	CHECK(test.workspace.GetSelection().IsNull());
	test.workspace.Select(b);
	test.workspace.Undo();
	CHECK(test.workspace.GetSelection() == a);
	test.workspace.Redo();
	CHECK(test.workspace.GetSelection().IsNull());

	test.workspace.Select(b);
	test.workspace.Select(a);   // 지워진 엔티티
	CHECK(test.workspace.GetSelection().IsNull());
	CHECK(test.CountUndo() == 3u);   // 선택은 기록하지 않는다
}

TEST(Undo, SelectSeveral)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), c = test.Create("C");
	const Array<EntityId> onlyC{ c }, ab{ a, b }, ba{ b, a };
	test.workspace.SelectEntities({ a, EntityId{ 0x99 }, b, a });   // 없는 것은 빠지고 a는 마지막 자리에 남는다
	CHECK(test.workspace.GetSelectedEntities() == ba);
	CHECK(test.workspace.GetSelection() == a);
	CHECK(test.workspace.IsSelected(b) && !test.workspace.IsSelected(c) && !test.workspace.IsSelected({}));

	test.workspace.ToggleSelection(a);
	CHECK(test.workspace.GetSelection() == b);
	test.workspace.ToggleSelection(a);
	CHECK(test.workspace.GetSelectedEntities() == ba);
	test.workspace.ToggleSelection(EntityId{ 0x99 });
	CHECK(test.workspace.GetSelectedEntities() == ba);

	// 하나만 지우면 나머지는 골라져 있다
	test.workspace.SelectEntities({ a, c });
	{
		SceneEdit edit(test.workspace, "Delete Entity");
		edit.Destroy(FindEntity(test.GetScene(), a));
		edit.Finish();
	}
	CHECK(test.workspace.GetSelectedEntities() == onlyC);
	test.workspace.Select({});
	CHECK(test.workspace.GetSelectedEntities().IsEmpty());
	test.workspace.Undo();
	CHECK(test.workspace.GetSelectedEntities() == (Array<EntityId>{ a, c }));
	test.workspace.Redo();
	CHECK(test.workspace.GetSelectedEntities() == onlyC);
	test.workspace.Undo();

	// 끝내지 않은 편집은 선택도 돌려놓는다
	test.workspace.SelectEntities(ab);
	{
		SceneEdit edit(test.workspace, "Delete Entity");
		edit.Destroy(FindEntity(test.GetScene(), a));
		test.workspace.Select(c);
	}
	CHECK(test.workspace.GetSelectedEntities() == ab);
}

TEST(Undo, Limit)
{
	Fixture test;
	const EntityId a = test.Create("A");
	for (UInt32 i = 1; i <= Workspace::MaxRecords + 10; i++) test.SetX(a, static_cast<Float32>(i));
	CHECK(test.CountUndo() == Workspace::MaxRecords);
	while (test.workspace.Undo()) {}
	CHECK(test.GetX(a) == 10.0f);

	Scene scene;
	scene.name = "New";
	test.workspace.SetScene(Move(scene));
	CHECK(test.GetScene().name == "New");
	CHECK(!test.workspace.CanUndo());
	CHECK(!test.workspace.CanRedo());
}

namespace
{
	Entity Pick(const Scene& _scene, Random& _random)
	{
		if (_scene.entitiesById.IsEmpty()) return Entity{};
		UInt32 left = _random.Next(static_cast<UInt32>(_scene.entitiesById.Size()));
		for (const auto& item : _scene.entitiesById)
		{
			if (left-- == 0) return item.GetValue();
		}
		return Entity{};
	}

	// 아무 편집이나 하나 한다. 가끔 여러 편집을 겹치고, 가끔 끝내지 않는다
	void EditRandomly(Workspace& _workspace, Random& _random, UInt32 _depth)
	{
		const Scene& scene = _workspace.GetScene();
		const DataValue before = WriteScene(scene, _workspace.GetComponents());
		const bool isCancelled = _random.Next(5) == 0;
		{
			SceneEdit edit(_workspace, "Random");
			const Entity entity = Pick(scene, _random), other = Pick(scene, _random);
			const UInt32 kind = _random.Next(10);
			if (kind >= 7 && _depth < 3)
			{
				for (UInt32 i = _random.Next(6); i > 0; i--) EditRandomly(_workspace, _random, _depth + 1);
			}
			else if (entity.IsNull() || kind == 0 || kind >= 7)
			{
				const Entity created = edit.Create(_random.Next(2) == 0 ? "Name" : "");
				if (_random.Next(2) == 0) SetParent(edit.Change(created), created, other, _random.Next(4));
			}
			else if (kind == 1 && scene.entitiesById.Size() > 10)
			{
				edit.Destroy(entity);
			}
			else if (kind <= 4)
			{
				const Entity parent = _random.Next(4) == 0 ? Entity{} : other;
				if (!IsInside(scene, parent, entity)) SetParent(edit.Change(entity), entity, parent, _random.Next(5));
			}
			else if (kind == 5)
			{
				Scene& changed = edit.Change(entity);
				if (_random.Next(2) == 0) changed.store.Remove<PointLightComponent>(entity);
				else changed.store.Set(entity, PointLightComponent{ .intensity = static_cast<Float32>(_random.Next(3)) });
			}
			else
			{
				Scene& changed = edit.Change(entity);
				if (_random.Next(2) == 0) changed.store.Set(entity, NameComponent{ ToString(_random.Next(3)) });
				else changed.store.Set(entity, TransformComponent{ Transform(Vector3(static_cast<Float32>(_random.Next(3)) / 3.0f)) });
			}
			if (!isCancelled) edit.Finish();
		}
		if (isCancelled) CHECK(WriteScene(scene, _workspace.GetComponents()) == before);
	}
}

// 엔티티를 미리 알리지 않았거나 순서가 어긋나면 여기서 드러난다
TEST(Undo, RandomEdits)
{
	for (UInt32 seed = 1; seed <= 20; seed++)
	{
		Fixture test;
		Random random{ seed };
		Array<DataValue> states = { test.Write() };   // 기록 사이사이의 씬
		UInt32 current = 0;
		const auto check = [&](UInt32 _expected)
			{
				current = _expected;
				CHECK(test.Write() == states[current]);
				CHECK(test.workspace.CanUndo() == (current > 0));
				CHECK(test.workspace.CanRedo() == (current + 1 < states.Size()));
				CHECK(test.GetScene().store.GetAliveCount() == states[current].Find("entities").GetSize());
				CHECK(test.GetScene().entitiesById.Size() == states[current].Find("entities").GetSize());
			};

		for (UInt32 i = 0; i < 200; i++)
		{
			const UInt32 action = random.Next(8);
			if (action == 0 && current > 0)
			{
				CHECK(test.workspace.Undo());
				check(current - 1);
			}
			else if (action == 1 && current + 1 < states.Size())
			{
				CHECK(test.workspace.Redo());
				check(current + 1);
			}
			else
			{
				EditRandomly(test.workspace, random, 0);
				DataValue state = test.Write();
				if (state == states[current]) continue;
				while (states.Size() > current + 1) states.Pop();
				states.Add(Move(state));
				check(current + 1);
			}
		}

		CHECK(states.Size() > 20u);
		while (current > 0)
		{
			CHECK(test.workspace.Undo());
			check(current - 1);
		}
		while (current + 1 < states.Size())
		{
			CHECK(test.workspace.Redo());
			check(current + 1);
		}
	}
}
