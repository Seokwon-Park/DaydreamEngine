#include "DaydreamPCH.h"

#include <limits>

#include "Base/Data/Json.h"
#include "Daydream/Scene/SceneFile.h"
#include "Daydream/Scene/Components/CameraComponent.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "Daydream/Scene/Components/MeshRendererComponent.h"
#include "Daydream/Scene/Components/SkyComponent.h"
#include "Daydream/Scene/Components/TransformComponent.h"
#include "Daydream/Scene/Components/UnknownComponents.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct Spinner
	{
		Float32 speed = 1.0f;
		UInt32 turns = 0;   // 저장하지 않는다
	};

	Array<Field> GetFields(Spinner& _spinner) { return { { "speed", FieldType::Float, &_spinner.speed } }; }

	ComponentList MakeComponents()
	{
		ComponentList components;
		AddEngineComponents(components);
		return components;
	}

	String ToText(const Scene& _scene, const ComponentList& _components)
	{
		String text, error;
		CHECK(WriteJson(WriteScene(_scene, _components), text, error));
		return text;
	}

	bool FromText(StringView _text, const ComponentList& _components, Scene& _scene, String& _error)
	{
		DataValue data;
		if (!ReadJson(_text, data, _error)) return false;
		return ReadScene(data, _components, _scene, _error);
	}

	String MakeText(const String& _entities)
	{
		return "{ \"version\": 1, \"name\": \"S\", \"entities\": [" + _entities + "] }";
	}

	// 엔티티 하나에 이 컴포넌트만 있는 씬
	String MakeText(const String& _name, const String& _component)
	{
		return MakeText("{ \"id\": \"0000000000000001\", \"components\": { \"" + _name + "\": " + _component + " } }");
	}

	// 읽기가 실패하고, 이유가 _expected이고, 씬은 그대로여야 한다
	void CheckFails(const String& _text, StringView _expected)
	{
		const ComponentList components = MakeComponents();
		Scene scene;
		scene.name = "Old";
		const Entity old = CreateEntity(scene, "Old");

		String error;
		CHECK(!FromText(_text, components, scene, error));
		CHECK(error == _expected);
		if (error != _expected) std::printf("    got %s\n", error.CStr());
		CHECK(scene.name == "Old");
		CHECK(scene.store.IsAlive(old));
		CHECK(scene.store.GetAliveCount() == 1u);
	}
}

TEST(AssetHandle, Text)
{
	const AssetHandle handle("e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7");
	CHECK(handle.IsValid());
	CHECK(handle.ToString() == "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7");
	CHECK(AssetHandle("E1E7A0B6-A0A8-4C2D-9BAA-7053AB0BA9F7") == handle);
	CHECK(AssetHandle("00000001-0000-0000-0004-000000000012").ToString() == "00000001-0000-0000-0004-000000000012");
	CHECK(AssetHandle().ToString() == "00000000-0000-0000-0000-000000000000");

	AssetHandle parsed = handle;
	for (const char* text : { "", "e1e7a0b6", "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f", "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f77",
		"e1e7a0b6aa0a8-4c2d-9baa-7053ab0ba9f7", "e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9g7", "-1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7" })
	{
		CHECK(!AssetHandle::Parse(text, parsed));
		CHECK(!AssetHandle(text).IsValid());
	}
	CHECK(parsed == handle);
}

TEST(AssetHandle, Generate)
{
	HashMap<AssetHandle, bool> handles;
	for (UInt32 i = 0; i < 10000; i++)
	{
		const AssetHandle handle = AssetHandle::Generate();
		const String text = handle.ToString();
		CHECK(text[14] == '4');
		CHECK(text[19] == '8' || text[19] == '9' || text[19] == 'a' || text[19] == 'b');
		CHECK(AssetHandle(text) == handle);
		handles[handle] = true;
	}
	CHECK(handles.Size() == 10000u);
}

// 모든 컴포넌트의 모든 필드를 기본값과 다르게 바꿔서 저장한다
TEST(SceneFile, EveryField)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	scene.name = "씬 \"1\"";
	Float32 number = 0.1f;
	for (const ComponentType& type : components.GetTypes())
	{
		const Entity entity = CreateEntity(scene, type.name);
		type.add(scene.store, entity);
		const Array<Field> fields = type.getFields(scene.store, entity);
		CHECK(!fields.IsEmpty());
		for (const Field& field : fields)
		{
			const Vector3 vector(number, -number * 3.0f, 1.0f / number);
			switch (field.type)
			{
			case FieldType::Float:     *static_cast<Float32*>(field.data) = number; break;
			case FieldType::Vector3:
			case FieldType::Color:     *static_cast<Vector3*>(field.data) = vector; break;
			case FieldType::Transform: *static_cast<Transform*>(field.data) = Transform(vector, vector * 2.0f, vector * 3.0f); break;
			case FieldType::String:    *static_cast<String*>(field.data) = "글자"; break;
			case FieldType::Texture:
			case FieldType::Mesh:
			case FieldType::Material:  *static_cast<AssetHandle*>(field.data) = AssetHandle::Generate(); break;
			case FieldType::FieldTypeMax: CHECK(false); break;
			}
			number += 0.7f;
		}
	}

	Scene read;
	String error;
	REQUIRE(FromText(ToText(scene, components), components, read, error));
	CHECK(read.name == scene.name);
	CHECK(ToText(read, components) == ToText(scene, components));

	// 글자뿐 아니라 실제 값도 비트까지 같다
	for (const Entity entity : scene.rootEntities)
	{
		const Entity other = FindEntity(read, GetId(scene, entity));
		REQUIRE(!other.IsNull());
		if (const TransformComponent* transform = scene.store.Find<TransformComponent>(entity))
		{
			const TransformComponent* otherTransform = read.store.Find<TransformComponent>(other);
			REQUIRE(otherTransform != nullptr);
			CHECK(transform->local.position.x == otherTransform->local.position.x);
			CHECK(transform->local.rotation.y == otherTransform->local.rotation.y);
			CHECK(transform->local.scale.z == otherTransform->local.scale.z);
		}
		if (const MeshRendererComponent* renderer = scene.store.Find<MeshRendererComponent>(entity))
		{
			CHECK(renderer->mesh == read.store.Find<MeshRendererComponent>(other)->mesh);
			CHECK(renderer->material == read.store.Find<MeshRendererComponent>(other)->material);
		}
	}
}

TEST(SceneFile, Hierarchy)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	const Entity b = CreateEntity(scene, "B"), a = CreateEntity(scene, "A"), c = CreateEntity(scene), d = CreateEntity(scene, "D");
	SetParent(scene, d, a);
	SetParent(scene, b, a);
	SetParent(scene, c, b);
	scene.store.Remove<TransformComponent>(c);

	Scene read;
	String error;
	REQUIRE(FromText(ToText(scene, components), components, read, error));
	const auto find = [&](Entity _entity) { return FindEntity(read, GetId(scene, _entity)); };
	REQUIRE(read.rootEntities.Size() == 1u);
	CHECK(read.rootEntities[0] == find(a));
	const Array<Entity>& children = read.store.Find<HierarchyComponent>(find(a))->children;
	REQUIRE(children.Size() == 2u);
	CHECK(children[0] == find(d));   // 순서도 그대로
	CHECK(children[1] == find(b));
	CHECK(GetParent(read, find(c)) == find(b));
	CHECK(read.store.Find<NameComponent>(find(c)) == nullptr);
	CHECK(read.store.Find<TransformComponent>(find(c)) == nullptr);
	CHECK(read.store.Find<TransformComponent>(find(b)) != nullptr);

	DestroyEntity(read, find(a));
	CHECK(read.store.GetAliveCount() == 0u);
	CHECK(read.entitiesById.IsEmpty());
}

// 사람이나 AI가 고친 파일에서는 부모가 뒤에 있을 수 있다
TEST(SceneFile, ParentAfterChild)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	String error;
	REQUIRE(FromText(MakeText("{ \"id\": \"0000000000000001\", \"parent\": \"0000000000000002\" }, { \"id\": \"0000000000000002\" }"), components, scene, error));
	CHECK(GetParent(scene, FindEntity(scene, EntityId{ 1 })) == FindEntity(scene, EntityId{ 2 }));
	CHECK(scene.rootEntities.Size() == 1u);
}

TEST(SceneFile, MissingFieldsGetDefaults)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	String error;
	REQUIRE(FromText(MakeText("SpotLight", "{ \"range\": 3, \"notAField\": 1 }"), components, scene, error));
	const SpotLightComponent* light = scene.store.Find<SpotLightComponent>(FindEntity(scene, EntityId{ 1 }));
	REQUIRE(light != nullptr);
	CHECK(light->range == 3.0f);
	CHECK(light->intensity == SpotLightComponent{}.intensity);

	REQUIRE(FromText(MakeText("Sky", "{}"), components, scene, error));
	CHECK(scene.store.Find<SkyComponent>(FindEntity(scene, EntityId{ 1 }))->panorama == CreateDefaultSky().panorama);
	REQUIRE(FromText(MakeText("Sky", "{ \"panorama\": null }"), components, scene, error));
	CHECK(!scene.store.Find<SkyComponent>(FindEntity(scene, EntityId{ 1 }))->panorama.IsValid());
	REQUIRE(FromText(MakeText("Transform", "{ \"local\": { \"position\": [1, 2, 3] } }"), components, scene, error));
	CHECK(scene.store.Find<TransformComponent>(FindEntity(scene, EntityId{ 1 }))->local.scale.x == 1.0f);
}

TEST(SceneFile, UnknownComponentsAreKept)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	String error;
	REQUIRE(FromText(MakeText("Follower", "{ \"speed\": 3, \"path\": [1, { \"a\": null }] }"), components, scene, error));

	const Scene copy = scene;
	const DataValue data = WriteScene(copy, components);
	const DataValue& follower = data.Find("entities").At(0).Find("components").Find("Follower");
	CHECK(follower.Find("speed").AsNumber() == 3.0);
	CHECK(follower.Find("path").At(1).Contains("a"));

	// 이 컴포넌트를 아는 프로그램이 열면 진짜 컴포넌트가 된다
	struct Follower { };
	ComponentList more = MakeComponents();
	more.Add<Follower>("Follower");
	REQUIRE(ReadScene(data, more, scene, error));
	CHECK(scene.store.Find<Follower>(FindEntity(scene, EntityId{ 1 })) != nullptr);
	CHECK(scene.store.Find<UnknownComponents>(FindEntity(scene, EntityId{ 1 })) == nullptr);
}

TEST(SceneFile, Errors)
{
	CheckFails("[]", "a scene must be an object");
	CheckFails("{ \"name\": \"S\", \"entities\": [] }", "version must be 1");
	CheckFails("{ \"version\": 2, \"name\": \"S\", \"entities\": [] }", "version must be 1");
	CheckFails("{ \"version\": 1, \"entities\": [] }", "name must be a text");
	CheckFails("{ \"version\": 1, \"name\": \"S\" }", "entities must be a list");
	CheckFails("{ \"version\": 1, \"name\": \"S\", \"entities\": [], \"entitys\": [] }", "entitys is unknown");
	CheckFails(MakeText("1"), "entities[0] must be an object");
	CheckFails(MakeText("{}"), "entities[0].id must be 16 digits from 0 to f");
	CheckFails(MakeText("{ \"id\": 1 }"), "entities[0].id must be 16 digits from 0 to f");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"name\": 1 }"), "entities[0].name must be a text");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"nmae\": \"A\" }"), "entities[0].nmae is unknown");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"components\": [] }"), "entities[0].components must be an object");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\" }, { \"id\": \"0000000000000001\" }"), "entities[1].id is used twice");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"parent\": \"0000000000000009\" }"), "entities[0].parent must be the ID of an entity in this scene");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"parent\": 5 }"), "entities[0].parent must be the ID of an entity in this scene");
	CheckFails(MakeText("{ \"id\": \"0000000000000001\", \"parent\": \"0000000000000001\" }"), "entities[0].parent is inside the entity itself");
	CheckFails(MakeText("{ \"id\": \"0000000000000003\" }, { \"id\": \"0000000000000001\", \"parent\": \"0000000000000002\" }, { \"id\": \"0000000000000002\", \"parent\": \"0000000000000001\" }"),
		"entities[1].parent is inside the entity itself");

	CheckFails(MakeText("Sky", "3"), "entities[0].components.Sky must be an object");
	CheckFails(MakeText("Sky", "{ \"intensity\": \"1\" }"), "entities[0].components.Sky.intensity must be a number");
	CheckFails(MakeText("Sky", "{ \"intensity\": 1e300 }"), "entities[0].components.Sky.intensity is too big");
	CheckFails(MakeText("Sky", "{ \"panorama\": \"abc\" }"), "entities[0].components.Sky.panorama must be the handle of an asset or null");
	CheckFails(MakeText("PointLight", "{ \"color\": [1, 2] }"), "entities[0].components.PointLight.color must be a list of 3 numbers");
	CheckFails(MakeText("PointLight", "{ \"color\": [1, 2, null] }"), "entities[0].components.PointLight.color must be a list of 3 numbers");
	CheckFails(MakeText("Transform", "{ \"local\": { \"scale\": 2 } }"), "entities[0].components.Transform.local.scale must be a list of 3 numbers");
	CheckFails(MakeText("Transform", "{ \"local\": { \"size\": [1, 1, 1] } }"), "entities[0].components.Transform.local.size is not a part of a transform");
}

// 명령으로 값을 바꿀 때도 쓴다. 두 번째 필드가 틀리면 첫 번째 필드도 바뀌면 안 된다
TEST(SceneFile, ReadComponentChangesNothingOnFailure)
{
	const ComponentList components = MakeComponents();
	const ComponentType* light = nullptr;
	for (const ComponentType& type : components.GetTypes())
	{
		if (type.name == "PointLight") light = &type;
	}
	REQUIRE(light != nullptr);

	Scene scene;
	const Entity entity = CreateEntity(scene);
	DataValue data;
	data.Set("intensity", 5.0f);
	data.Set("range", "far");
	String error;
	CHECK(!ReadComponent(data, *light, scene.store, entity, error));
	CHECK(error == ".range must be a number");
	CHECK(scene.store.Find<PointLightComponent>(entity) == nullptr);

	scene.store.Set(entity, PointLightComponent{ .intensity = 7.0f });
	CHECK(!ReadComponent(data, *light, scene.store, entity, error));
	CHECK(scene.store.Find<PointLightComponent>(entity)->intensity == 7.0f);

	data.Set("range", 2.0f);
	CHECK(ReadComponent(data, *light, scene.store, entity, error));
	CHECK(scene.store.Find<PointLightComponent>(entity)->intensity == 5.0f);
	CHECK(scene.store.Find<PointLightComponent>(entity)->range == 2.0f);
}

// 실행 취소는 엔티티를 저장해 두었다가 그 상태로 맞춘다
TEST(SceneFile, ReadEntityRestoresIt)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	const Entity parent = CreateEntity(scene, "Parent"), entity = CreateEntity(scene, "Lamp"), child = CreateEntity(scene, "Child");
	SetParent(scene, entity, parent);
	SetParent(scene, child, entity);
	scene.store.Set(entity, TransformComponent{ Transform(Vector3(0.1f, 1.0f / 3.0f, -7.7f)) });
	scene.store.Set(entity, PointLightComponent{ .intensity = 7.0f });
	UnknownComponents unknown;
	unknown.components.Set("Follower", DataValue::MakeList({ 1.0f, "a" }));
	scene.store.Set(entity, unknown);

	const DataValue before = WriteScene(scene, components), saved = WriteEntity(scene, entity, components);
	CHECK(!saved.Contains("parent"));

	// 전부 바꾼다: 이름, 필드 값, 없어진 컴포넌트, 새 컴포넌트, 모르는 컴포넌트
	scene.store.Remove<NameComponent>(entity);
	scene.store.Set(entity, TransformComponent{});
	scene.store.Remove<PointLightComponent>(entity);
	scene.store.Set(entity, SpotLightComponent{});
	unknown.components.Set("Other", 1.0f);
	scene.store.Set(entity, unknown);
	const DataValue changed = WriteEntity(scene, entity, components);
	CHECK(!(WriteScene(scene, components) == before));

	String error;
	REQUIRE(ReadEntity(saved, components, scene, error));
	CHECK(WriteScene(scene, components) == before);
	CHECK(FindEntity(scene, GetId(scene, entity)) == entity);
	CHECK(GetParent(scene, entity) == parent);
	CHECK(GetParent(scene, child) == entity);

	REQUIRE(ReadEntity(changed, components, scene, error));
	CHECK(WriteEntity(scene, entity, components) == changed);
	CHECK(scene.store.Find<NameComponent>(entity) == nullptr);

	// 이름과 컴포넌트가 하나도 없는 엔티티
	DataValue empty;
	empty.Set("id", GetId(scene, entity).ToString());
	REQUIRE(ReadEntity(empty, components, scene, error));
	CHECK(scene.store.Find<TransformComponent>(entity) == nullptr);
	CHECK(scene.store.Find<UnknownComponents>(entity) == nullptr);
	CHECK(GetParent(scene, child) == entity);
}

TEST(SceneFile, ReadEntityBringsBackADestroyedOne)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	const Entity parent = CreateEntity(scene), first = CreateEntity(scene, "First"), last = CreateEntity(scene, "Last");
	SetParent(scene, first, parent);
	SetParent(scene, last, parent);
	const EntityId id = GetId(scene, first);
	const UInt32 index = GetSiblingIndex(scene, first);
	const DataValue before = WriteScene(scene, components), saved = WriteEntity(scene, first, components);

	DestroyEntity(scene, first);
	String error;
	REQUIRE(ReadEntity(saved, components, scene, error));
	const Entity restored = FindEntity(scene, id);
	REQUIRE(!restored.IsNull());
	CHECK(GetParent(scene, restored).IsNull());
	CHECK(GetDisplayName(scene, restored) == "First");
	SetParent(scene, restored, parent, index);
	CHECK(WriteScene(scene, components) == before);
}

// 파일에 없는 값은 값이 같은 컴포넌트를 맞출 때 지워지지 않아야 한다
TEST(SceneFile, ReadEntityLeavesEqualComponentsAlone)
{
	ComponentList components;
	components.Add<Spinner>("Spinner");

	Scene scene;
	const Entity entity = CreateEntity(scene, "A");
	scene.store.Set(entity, Spinner{ .speed = 2.0f, .turns = 5 });
	DataValue data = WriteEntity(scene, entity, components);
	data.Set("name", "B");
	String error;
	REQUIRE(ReadEntity(data, components, scene, error));
	CHECK(GetDisplayName(scene, entity) == "B");
	CHECK(scene.store.Find<Spinner>(entity)->turns == 5u);

	scene.store.Find<Spinner>(entity)->speed = 3.0f;
	REQUIRE(ReadEntity(data, components, scene, error));
	CHECK(scene.store.Find<Spinner>(entity)->speed == 2.0f);
}

TEST(SceneFile, ReadEntityChangesNothingOnFailure)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	const Entity entity = CreateEntity(scene, "A");
	scene.store.Set(entity, PointLightComponent{ .intensity = 7.0f });
	const DataValue before = WriteScene(scene, components);

	const auto checkFails = [&](const String& _text, StringView _expected)
		{
			DataValue data;
			String error;
			REQUIRE(ReadJson(_text, data, error));
			CHECK(!ReadEntity(data, components, scene, error));
			CHECK(error == _expected);
			if (error != _expected) std::printf("    got %s\n", error.CStr());
			CHECK(WriteScene(scene, components) == before);
		};
	const String id = "{ \"id\": \"" + GetId(scene, entity).ToString() + "\", \"name\": \"B\", ";
	checkFails("3", " must be an object");
	checkFails("{ \"name\": \"B\" }", ".id must be 16 digits from 0 to f");
	checkFails(id + "\"parent\": null }", ".parent can't be read here, use SetParent");
	checkFails(id + "\"components\": { \"PointLight\": { \"intensity\": 1 }, \"Sky\": { \"intensity\": \"1\" } } }", ".components.Sky.intensity must be a number");
	checkFails("{ \"id\": \"0000000000000009\", \"components\": { \"Sky\": 1 } }", ".components.Sky must be an object");
}

// JSON에 쓸 수 없는 값은 저장이 실패한다. 이전 파일은 WriteDataFile이 그대로 둔다
TEST(SceneFile, NotANumber)
{
	const ComponentList components = MakeComponents();
	Scene scene;
	scene.store.Set(CreateEntity(scene), PointLightComponent{ .range = std::numeric_limits<Float32>::quiet_NaN() });
	String text, error;
	CHECK(!WriteJson(WriteScene(scene, components), text, error));
	CHECK(!error.IsEmpty());
}
