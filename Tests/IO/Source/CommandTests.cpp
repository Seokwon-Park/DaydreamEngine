#include "DaydreamPCH.h"

#include <limits>

#include "Commands.h"
#include "SceneEdit.h"
#include "Base/Data/Json.h"
#include "Daydream/Scene/Components/CameraComponent.h"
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
		String error;

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		const Scene& GetScene() const { return workspace.GetScene(); }
		Entity Find(EntityId _id) const { return FindEntity(GetScene(), _id); }
		DataValue Write() const { return WriteScene(GetScene(), components); }

		template<typename T>
		const T* Get(EntityId _id) const { return GetScene().store.Find<T>(Find(_id)); }

		EntityId Create(const String& _name, EntityId _parent = {})
		{
			const EntityId id = CreateEntity(workspace, _name, _parent, error);
			CHECK(!id.IsNull());
			return id;
		}

		bool Set(EntityId _entity, StringView _component, StringView _field, const char* _json)
		{
			DataValue data;
			CHECK(ReadJson(_json, data, error));
			return SetField(workspace, _entity, _component, _field, data, error);
		}

		// 명령이 이 이유로 실패하고, 씬과 기록과 선택은 그대로여야 한다
		template<typename Command>
		void CheckFails(StringView _expected, Command&& _command)
		{
			const DataValue before = Write();
			const EntityId selection = workspace.GetSelection();
			const String undoName = workspace.GetUndoName();
			CHECK(!_command());
			CHECK(error == _expected);
			if (error != _expected) std::printf("    got %s\n", error.CStr());
			CHECK(Write() == before);
			CHECK(workspace.GetSelection() == selection);
			CHECK(workspace.GetUndoName() == undoName);
		}

		// 마지막 명령을 되돌리면 _before가 되고, 다시 실행하면 지금 상태로 온다
		void CheckUndo(const DataValue& _before, StringView _name)
		{
			CHECK(workspace.GetUndoName() == _name);
			const DataValue after = Write();
			CHECK(!(after == _before));
			CHECK(workspace.Undo());
			CHECK(Write() == _before);
			CHECK(workspace.Redo());
			CHECK(Write() == after);
		}
	};

	const EntityId Missing{ 0x99 };
}

TEST(Commands, CreateAndDelete)
{
	Fixture test;
	DataValue before = test.Write();
	const EntityId a = test.Create("A");
	test.CheckUndo(before, "Create Entity");
	CHECK(test.workspace.GetSelection() == a);

	before = test.Write();
	const EntityId b = test.Create("B", a);
	test.CheckUndo(before, "Create Entity");
	CHECK(GetParent(test.GetScene(), test.Find(b)) == test.Find(a));
	CHECK(test.workspace.GetSelection() == b);

	before = test.Write();
	CHECK(DeleteEntity(test.workspace, a, test.error));
	CHECK(test.GetScene().store.GetAliveCount() == 0u);
	CHECK(test.workspace.GetSelection().IsNull());
	test.CheckUndo(before, "Delete Entity");

	test.CheckFails("there is no entity 0000000000000099", [&] { return !CreateEntity(test.workspace, "C", Missing, test.error).IsNull(); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return DeleteEntity(test.workspace, Missing, test.error); });
}

TEST(Commands, SetParent)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), c = test.Create("C", b);
	DataValue before = test.Write();
	CHECK(SetParent(test.workspace, b, a, test.error));
	CHECK(GetParent(test.GetScene(), test.Find(b)) == test.Find(a));
	test.CheckUndo(before, "Change Parent");

	const StringView inside = "an entity cannot be moved into itself or its children";
	test.CheckFails(inside, [&] { return SetParent(test.workspace, a, a, test.error); });
	test.CheckFails(inside, [&] { return SetParent(test.workspace, a, c, test.error); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return SetParent(test.workspace, a, Missing, test.error); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return SetParent(test.workspace, Missing, a, test.error); });

	before = test.Write();
	CHECK(SetParent(test.workspace, b, {}, test.error));
	CHECK(GetParent(test.GetScene(), test.Find(b)).IsNull());
	test.CheckUndo(before, "Change Parent");
}

TEST(Commands, Rename)
{
	Fixture test;
	const EntityId a = test.Create("A");
	const DataValue before = test.Write();
	// 글자를 치는 동안은 기록 하나다
	for (const char* name : { "Lam", "Lamp", "Lamp 1" }) CHECK(RenameEntity(test.workspace, a, name, test.error));
	test.workspace.EndMerging();
	CHECK(test.Get<NameComponent>(a)->name == "Lamp 1");
	test.CheckUndo(before, "Rename Entity");

	const DataValue named = test.Write();
	CHECK(RenameEntity(test.workspace, a, "", test.error));
	CHECK(test.Get<NameComponent>(a) == nullptr);
	test.CheckUndo(named, "Rename Entity");
	test.CheckFails("there is no entity 0000000000000099", [&] { return RenameEntity(test.workspace, Missing, "B", test.error); });
}

TEST(Commands, SetField)
{
	Fixture test;
	const EntityId a = test.Create("A");
	CHECK(AddComponent(test.workspace, a, "SpotLight", test.error));
	DataValue before = test.Write();
	CHECK(test.Set(a, "SpotLight", "intensity", "7.5"));
	CHECK(test.Get<SpotLightComponent>(a)->intensity == 7.5f);
	test.CheckUndo(before, "Change SpotLight");

	before = test.Write();
	CHECK(test.Set(a, "SpotLight", "color", "[1, 0.5, 0]"));
	CHECK(test.Get<SpotLightComponent>(a)->color.y == 0.5f);
	test.CheckUndo(before, "Change SpotLight");

	// Transform은 준 부분만 바뀐다
	CHECK(test.Set(a, "Transform", "local", "{ \"rotation\": [0, 90, 0], \"scale\": [2, 2, 2] }"));
	test.workspace.EndMerging();
	before = test.Write();
	CHECK(test.Set(a, "Transform", "local", "{ \"position\": [1, 2, 3] }"));
	CHECK(test.Get<TransformComponent>(a)->local.position.z == 3.0f);
	CHECK(test.Get<TransformComponent>(a)->local.rotation.y == 90.0f);
	CHECK(test.Get<TransformComponent>(a)->local.scale.x == 2.0f);
	test.CheckUndo(before, "Change Transform");

	const auto checkFails = [&](StringView _expected, StringView _component, StringView _field, const char* _json)
		{
			test.CheckFails(_expected, [&] { return test.Set(a, _component, _field, _json); });
		};
	checkFails("SpotLight.intensity must be a number", "SpotLight", "intensity", "\"7\"");
	checkFails("SpotLight.intensity is too big", "SpotLight", "intensity", "1e300");
	checkFails("SpotLight.intensity must be at least 0", "SpotLight", "intensity", "-1");
	checkFails("SpotLight.outerAngle must be at most 360", "SpotLight", "outerAngle", "361");
	checkFails("SpotLight.color must be a list of 3 numbers", "SpotLight", "color", "[1, 2]");
	checkFails("SpotLight has no field size", "SpotLight", "size", "1");
	checkFails("Transform.local.position must be a list of 3 numbers", "Transform", "local", "{ \"scale\": [1, 1, 1], \"position\": 1 }");
	checkFails("Transform.local.size is not a part of a transform", "Transform", "local", "{ \"size\": 1 }");
	checkFails("Transform.local must be an object", "Transform", "local", "null");
	checkFails("the entity has no Camera", "Camera", "nearPlane", "1");
	checkFails("there is no component Engine", "Engine", "power", "1");
	test.CheckFails("there is no entity 0000000000000099", [&] { return test.Set(Missing, "Transform", "local", "{}"); });

	// 이런 값이 들어가면 되돌릴 수 없으므로 막아야 한다
	for (const Float32 number : { std::numeric_limits<Float32>::quiet_NaN(), std::numeric_limits<Float32>::infinity(), -std::numeric_limits<Float32>::infinity() })
	{
		test.CheckFails("SpotLight.range is too big", [&] { return SetField(test.workspace, a, "SpotLight", "range", number, test.error); });
		test.CheckFails("SpotLight.color must be a list of 3 numbers", [&] { return SetField(test.workspace, a, "SpotLight", "color", DataValue::MakeList({ 1.0f, number, 1.0f }), test.error); });
	}
}

TEST(Commands, SetFieldMerges)
{
	Fixture test;
	const EntityId a = test.Create("A");
	CHECK(AddComponent(test.workspace, a, "PointLight", test.error));
	const DataValue before = test.Write();
	for (UInt32 i = 1; i <= 20; i++) CHECK(SetField(test.workspace, a, "PointLight", "range", static_cast<Float32>(i) / 3.0f, test.error));
	const DataValue dragged = test.Write();
	CHECK(SetField(test.workspace, a, "PointLight", "intensity", 3.0f, test.error));   // 다른 필드
	CHECK(test.workspace.Undo());
	CHECK(test.Write() == dragged);
	CHECK(test.workspace.Undo());
	CHECK(test.Write() == before);
	CHECK(test.workspace.GetUndoName() == "Add PointLight");
}

// 목록 안의 null은 지금 값을 남긴다
TEST(Commands, SetFieldKeepsNull)
{
	Fixture test;
	const EntityId a = test.Create("A");
	CHECK(test.Set(a, "Transform", "local", "{ \"position\": [1, 2, 3], \"rotation\": [0, 90, 0] }"));
	CHECK(test.Set(a, "Transform", "local", "{ \"position\": [null, 5, null] }"));
	const Transform& local = test.Get<TransformComponent>(a)->local;
	CHECK(local.position.x == 1.0f && local.position.y == 5.0f && local.position.z == 3.0f);
	CHECK(local.rotation.y == 90.0f);

	CHECK(AddComponent(test.workspace, a, "PointLight", test.error));
	CHECK(test.Set(a, "PointLight", "color", "[1, 0.5, 0.25]"));
	CHECK(test.Set(a, "PointLight", "color", "[null, null, 0]"));
	CHECK(test.Get<PointLightComponent>(a)->color.y == 0.5f && test.Get<PointLightComponent>(a)->color.z == 0.0f);

	test.workspace.EndMerging();
	test.CheckFails("PointLight.color must be a list of 3 numbers", [&] { return test.Set(a, "PointLight", "color", "[null, 1]"); });
	test.CheckFails("PointLight.intensity must be a number", [&] { return test.Set(a, "PointLight", "intensity", "null"); });
	test.CheckFails("Transform.local.position must be a list of 3 numbers", [&] { return test.Set(a, "Transform", "local", "{ \"position\": null }"); });
	test.CheckFails("Transform.local.size is not a part of a transform", [&] { return test.Set(a, "Transform", "local", "{ \"size\": null }"); });
}

TEST(Commands, SetFields)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), child = test.Create("Child", a);
	CHECK(test.Set(a, "Transform", "local", "{ \"position\": [1, 2, 3] }"));
	CHECK(test.Set(b, "Transform", "local", "{ \"position\": [4, 5, 6] }"));
	test.workspace.EndMerging();
	const auto move = [&](const Array<EntityId>& _entities, const char* _json)
		{
			DataValue data;
			CHECK(ReadJson(_json, data, test.error));
			return SetFields(test.workspace, _entities, "Transform", "local", data, test.error);
		};
	const auto get = [&](EntityId _id) { return test.Get<TransformComponent>(_id)->local.position; };

	// y만 바꾸면 x와 z는 저마다 가진 값이 남는다. 부모와 자식을 함께 주면 둘 다 바뀐다
	DataValue before = test.Write();
	CHECK(move({ a, b, child, a }, "{ \"position\": [null, 9, null] }"));
	CHECK(get(a).x == 1.0f && get(a).y == 9.0f && get(a).z == 3.0f);
	CHECK(get(b).x == 4.0f && get(b).y == 9.0f && get(b).z == 6.0f);
	CHECK(get(child).y == 9.0f);
	test.CheckUndo(before, "Change Transform");

	// 이어서 바꾸면 기록 하나로 합치지만, 다른 엔티티들을 바꾼 것과는 합치지 않는다
	test.workspace.EndMerging();
	before = test.Write();
	for (const char* json : { "{ \"position\": [1, null, null] }", "{ \"position\": [2, null, null] }", "{ \"position\": [3, null, null] }" }) CHECK(move({ a, b }, json));
	const DataValue dragged = test.Write();
	CHECK(move({ a }, "{ \"position\": [7, null, null] }"));
	CHECK(get(a).x == 7.0f && get(b).x == 3.0f);
	CHECK(test.workspace.Undo());
	CHECK(test.Write() == dragged);
	CHECK(test.workspace.Undo());
	CHECK(test.Write() == before);

	test.CheckFails("there are no entities to change", [&] { return move({}, "{}"); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return move({ a, Missing }, "{ \"position\": [0, 0, 0] }"); });
	CHECK(AddComponent(test.workspace, a, "SpotLight", test.error));
	const String noLight = "the entity " + b.ToString() + " has no SpotLight";
	test.CheckFails(noLight, [&] { return SetFields(test.workspace, { a, b }, "SpotLight", "intensity", 2.0f, test.error); });
	CHECK(AddComponent(test.workspace, b, "SpotLight", test.error));
	test.CheckFails("SpotLight.intensity must be at least 0", [&] { return SetFields(test.workspace, { a, b }, "SpotLight", "intensity", -1.0f, test.error); });
	test.CheckFails("SpotLight has no field size", [&] { return SetFields(test.workspace, { a, b }, "SpotLight", "size", 1.0f, test.error); });
}

TEST(Commands, ComponentsOfSeveral)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), c = test.Create("C");
	DataValue before = test.Write();
	CHECK(CanAddComponents(test.workspace, { a, b }, "PointLight", test.error));
	CHECK(AddComponents(test.workspace, { a, b, a }, "PointLight", test.error));
	CHECK(test.Get<PointLightComponent>(a) != nullptr && test.Get<PointLightComponent>(b) != nullptr && test.Get<PointLightComponent>(c) == nullptr);
	test.CheckUndo(before, "Add PointLight");

	// 하나라도 안 되면 아무것도 바꾸지 않는다
	const String hasLight = "the entity " + a.ToString() + " has a PointLight already";
	const String noLight = "the entity " + c.ToString() + " has no PointLight";
	CHECK(!CanAddComponents(test.workspace, { c, a }, "SpotLight", test.error));
	test.CheckFails(hasLight, [&] { return AddComponents(test.workspace, { c, a }, "SpotLight", test.error); });
	test.CheckFails(noLight, [&] { return RemoveComponents(test.workspace, { a, c }, "PointLight", test.error); });
	test.CheckFails(noLight, [&] { return ReplaceComponents(test.workspace, { a, c }, "PointLight", "SpotLight", test.error); });
	test.CheckFails("every entity needs a Transform", [&] { return RemoveComponents(test.workspace, { a, b }, "Transform", test.error); });

	CHECK(SetField(test.workspace, a, "PointLight", "range", 4.0f, test.error));
	CHECK(SetField(test.workspace, b, "PointLight", "range", 6.0f, test.error));
	before = test.Write();
	CHECK(ReplaceComponents(test.workspace, { a, b }, "PointLight", "SpotLight", test.error));
	CHECK(test.Get<SpotLightComponent>(a)->range == 4.0f && test.Get<SpotLightComponent>(b)->range == 6.0f);
	test.CheckUndo(before, "Change PointLight to SpotLight");

	before = test.Write();
	CHECK(RemoveComponents(test.workspace, { a, b }, "SpotLight", test.error));
	CHECK(test.Get<SpotLightComponent>(a) == nullptr && test.Get<SpotLightComponent>(b) == nullptr);
	test.CheckUndo(before, "Remove SpotLight");
}

TEST(Commands, Components)
{
	Fixture test;
	const EntityId a = test.Create("A");
	DataValue before = test.Write();
	CHECK(CanAddComponent(test.workspace, a, "PointLight", test.error));
	CHECK(AddComponent(test.workspace, a, "PointLight", test.error));
	test.CheckUndo(before, "Add PointLight");
	test.CheckFails("the entity has a PointLight already", [&] { return AddComponent(test.workspace, a, "PointLight", test.error); });
	test.CheckFails("the entity has a PointLight already", [&] { return AddComponent(test.workspace, a, "SpotLight", test.error); });   // 같은 그룹
	test.CheckFails("the entity has a Transform already", [&] { return AddComponent(test.workspace, a, "Transform", test.error); });
	test.CheckFails("there is no component Engine", [&] { return AddComponent(test.workspace, a, "Engine", test.error); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return AddComponent(test.workspace, Missing, "Camera", test.error); });

	CHECK(SetField(test.workspace, a, "PointLight", "range", 4.0f, test.error));
	before = test.Write();
	CHECK(ReplaceComponent(test.workspace, a, "PointLight", "SpotLight", test.error));
	CHECK(test.Get<PointLightComponent>(a) == nullptr);
	CHECK(test.Get<SpotLightComponent>(a)->range == 4.0f);   // 이름이 같은 필드는 남는다
	test.CheckUndo(before, "Change PointLight to SpotLight");
	test.CheckFails("the entity has no PointLight", [&] { return ReplaceComponent(test.workspace, a, "PointLight", "SpotLight", test.error); });
	test.CheckFails("SpotLight cannot become a Camera", [&] { return ReplaceComponent(test.workspace, a, "SpotLight", "Camera", test.error); });
	test.CheckFails("Transform cannot become a Camera", [&] { return ReplaceComponent(test.workspace, a, "Transform", "Camera", test.error); });
	test.CheckFails("there is no component Engine", [&] { return ReplaceComponent(test.workspace, a, "SpotLight", "Engine", test.error); });
	CHECK(ReplaceComponent(test.workspace, a, "SpotLight", "SpotLight", test.error));
	CHECK(test.workspace.GetUndoName() == "Change PointLight to SpotLight");
}

TEST(Commands, RemoveComponent)
{
	Fixture test;
	const EntityId a = test.Create("A");
	CHECK(AddComponent(test.workspace, a, "PointLight", test.error));
	CHECK(test.Set(a, "PointLight", "range", "4"));
	const DataValue before = test.Write();
	CHECK(RemoveComponent(test.workspace, a, "PointLight", test.error));
	CHECK(test.Get<PointLightComponent>(a) == nullptr);
	test.CheckUndo(before, "Remove PointLight");   // 되돌리면 range도 4로 돌아온다
	CHECK(CanAddComponent(test.workspace, a, "SpotLight", test.error));

	test.CheckFails("the entity has no PointLight", [&] { return RemoveComponent(test.workspace, a, "PointLight", test.error); });
	test.CheckFails("every entity needs a Transform", [&] { return RemoveComponent(test.workspace, a, "Transform", test.error); });
	test.CheckFails("there is no component Engine", [&] { return RemoveComponent(test.workspace, a, "Engine", test.error); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return RemoveComponent(test.workspace, Missing, "Camera", test.error); });
}

TEST(Commands, Duplicate)
{
	Fixture test;
	const EntityId parent = test.Create("Parent");
	const EntityId box = test.Create("Box", parent);
	const EntityId last = test.Create("Last", parent);
	const EntityId child = test.Create("Lamp", box);
	test.Create("", child);
	CHECK(AddComponent(test.workspace, child, "PointLight", test.error));
	CHECK(test.Set(child, "PointLight", "range", "4"));
	CHECK(test.Set(box, "Transform", "local", R"({ "position": [1, 2, 3] })"));

	const DataValue before = test.Write();
	const EntityId copy = DuplicateEntity(test.workspace, box, test.error);
	CHECK(!copy.IsNull() && !(copy == box));
	test.CheckUndo(before, "Duplicate Entity");
	CHECK(test.workspace.GetSelection() == copy);
	CHECK(test.Get<NameComponent>(copy)->name == "Box 2");

	// 바로 다음 형제이고, 값과 자식까지 같다
	const Array<Entity>& siblings = test.Get<HierarchyComponent>(parent)->children;
	CHECK(siblings.Size() == 3u);
	CHECK(siblings[1] == test.Find(copy) && siblings[2] == test.Find(last));
	CHECK(test.Get<TransformComponent>(copy)->local.position.y == 2.0f);
	CHECK(test.Get<HierarchyComponent>(copy)->children.Size() == 1u);
	const EntityId copiedChild = GetId(test.GetScene(), test.Get<HierarchyComponent>(copy)->children[0]);
	CHECK(!(copiedChild == child));
	CHECK(test.Get<NameComponent>(copiedChild)->name == "Lamp");   // 자식의 이름은 그대로다
	CHECK(test.Get<PointLightComponent>(copiedChild)->range == 4.0f);
	CHECK(test.Get<HierarchyComponent>(copiedChild)->children.Size() == 1u);

	// 원래 것을 고쳐도 복사한 것은 그대로다
	CHECK(test.Set(child, "PointLight", "range", "9"));
	CHECK(test.Get<PointLightComponent>(copiedChild)->range == 4.0f);

	test.CheckFails("there is no entity 0000000000000099", [&] { return !DuplicateEntity(test.workspace, Missing, test.error).IsNull(); });
}

// 여러 개를 한 번에 해도 기록은 하나이고, 취소하면 선택까지 돌아온다
TEST(Commands, DeleteSeveral)
{
	Fixture test;
	const EntityId a = test.Create("A"), b = test.Create("B"), child = test.Create("Child", a), c = test.Create("C");
	test.workspace.SelectEntities({ c, child, a });
	const Array<EntityId> selection = test.workspace.GetSelectedEntities();
	const DataValue before = test.Write();

	CHECK(DeleteEntities(test.workspace, selection, test.error));
	CHECK(test.GetScene().store.GetAliveCount() == 1u);
	CHECK(!test.Find(b).IsNull());
	CHECK(test.workspace.GetSelectedEntities().IsEmpty());
	test.CheckUndo(before, "Delete 2 Entities");   // 자식은 부모와 함께 센다
	CHECK(test.workspace.Undo());
	CHECK(test.workspace.GetSelectedEntities() == selection);

	test.CheckFails("there is no entity 0000000000000099", [&] { return DeleteEntities(test.workspace, { a, Missing }, test.error); });
	test.CheckFails("there are no entities to change", [&] { return DeleteEntities(test.workspace, {}, test.error); });
	CHECK(DeleteEntities(test.workspace, { a, child }, test.error));
	CHECK(test.workspace.GetUndoName() == "Delete Entity");
}

TEST(Commands, DuplicateSeveral)
{
	Fixture test;
	const EntityId a = test.Create("A"), child = test.Create("Child", a), b = test.Create("B");
	const DataValue before = test.Write();
	const Array<EntityId> copies = DuplicateEntities(test.workspace, { b, child, a }, test.error);
	CHECK(copies.Size() == 2u);
	test.CheckUndo(before, "Duplicate 2 Entities");
	CHECK(test.workspace.GetSelectedEntities() == copies);

	// 각각 원래 것의 바로 다음에 놓인다
	const Array<Entity>& roots = test.GetScene().rootEntities;
	CHECK(roots.Size() == 4u);
	CHECK(roots[0] == test.Find(a) && roots[1] == test.Find(copies[0]));
	CHECK(roots[2] == test.Find(b) && roots[3] == test.Find(copies[1]));
	CHECK(test.Get<HierarchyComponent>(copies[0])->children.Size() == 1u);
	CHECK(test.Get<HierarchyComponent>(a)->children.Size() == 1u);

	test.CheckFails("there is no entity 0000000000000099", [&] { return !DuplicateEntities(test.workspace, { a, Missing }, test.error).IsEmpty(); });
}

TEST(Commands, SetParentOfSeveral)
{
	Fixture test;
	const EntityId a = test.Create("A"), child = test.Create("Child", a), b = test.Create("B"), target = test.Create("Target");
	const DataValue before = test.Write();
	CHECK(SetParents(test.workspace, { b, child, a }, target, test.error));
	const Array<Entity>& children = test.Get<HierarchyComponent>(target)->children;
	CHECK(children.Size() == 2u);
	CHECK(children[0] == test.Find(a) && children[1] == test.Find(b));   // 고른 순서가 아니라 목록의 순서다
	CHECK(GetParent(test.GetScene(), test.Find(child)) == test.Find(a));
	test.CheckUndo(before, "Change Parent");

	// 하나라도 옮길 수 없으면 아무것도 옮기지 않는다
	test.CheckFails("an entity cannot be moved into itself or its children", [&] { return SetParents(test.workspace, { b, a }, child, test.error); });
	test.CheckFails("there is no entity 0000000000000099", [&] { return SetParents(test.workspace, { b, Missing }, {}, test.error); });
}

TEST(Commands, DuplicateNames)
{
	const struct { const char* name; const char* sibling; const char* expected; } cases[] =
	{
		{ "Box", "Other", "Box 2" },
		{ "Box 2", "Other", "Box 3" },
		{ "Box", "Box 7", "Box 8" },
		{ "Box 3", "Box 7", "Box 8" },
		{ "Box", "Box2 9", "Box 2" },
		{ "Box 9", "Other", "Box 10" },
		{ "Box2", "Other", "Box2 2" },
		{ "Box 007", "Other", "Box 007 2" },
		{ "Box 0", "Other", "Box 0 2" },
		{ "7", "Other", "7 2" },
		{ " 7", "Other", " 7 2" },
		{ "Box ", "Other", "Box  2" },
		{ "Box 999999999", "Other", "Box 1000000000" },
		{ "Box 1000000000", "Other", "Box 1000000000 2" },
		{ "\xEC\x83\x81\xEC\x9E\x90", "Other", "\xEC\x83\x81\xEC\x9E\x90 2" },
	};
	for (const auto& [name, sibling, expected] : cases)
	{
		Fixture test;
		const EntityId entity = test.Create(name);
		test.Create(sibling);
		const EntityId copy = DuplicateEntity(test.workspace, entity, test.error);
		CHECK(test.Get<NameComponent>(copy)->name == expected);
		if (test.Get<NameComponent>(copy)->name != expected) std::printf("    got %s\n", test.Get<NameComponent>(copy)->name.CStr());
	}

	Fixture test;
	CHECK(test.Get<NameComponent>(DuplicateEntity(test.workspace, test.Create(""), test.error)) == nullptr);
}

// 메뉴의 Create Camera
TEST(Commands, SeveralAsOne)
{
	Fixture test;
	const DataValue before = test.Write();
	EntityId camera;
	{
		SceneEdit edit(test.workspace, "Create Camera");
		camera = test.Create("Camera");
		CHECK(AddComponent(test.workspace, camera, "Camera", test.error));
		CHECK(!AddComponent(test.workspace, camera, "Camera", test.error));   // 실패한 명령만 취소된다
		edit.Finish();
	}
	CHECK(test.Get<CameraComponent>(camera) != nullptr);
	CHECK(test.workspace.GetSelection() == camera);
	test.CheckUndo(before, "Create Camera");
}
