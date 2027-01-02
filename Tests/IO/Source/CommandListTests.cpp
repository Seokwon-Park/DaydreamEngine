#include "DaydreamPCH.h"

#include "CommandStep.h"
#include "EditorCommandList.h"
#include "SceneCommands.h"
#include "Workspace.h"
#include "Base/Data/Json.h"
#include "Daydream/Scene/Components/CameraComponent.h"
#include "Daydream/Scene/Components/LightComponents.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	DataValue Parse(const char* _json)
	{
		DataValue data;
		String error;
		CHECK(ReadJson(_json, data, error));
		return data;
	}

	// 목록에서 이름이 _name인 것
	const DataValue& FindNamed(const DataValue& _list, StringView _name)
	{
		for (UInt32 i = 0; i < _list.GetSize(); i++)
		{
			if (_list.At(i).Find("name").AsString() == _name) return _list.At(i);
		}
		return _list.At(_list.GetSize());
	}

	struct Fixture
	{
		ComponentList components = MakeComponents();
		UpdateList updates;
		Workspace workspace{ components, updates };
		EditorCommandList commands;
		DataValue result;   // 마지막으로 부른 명령의 것
		String error;

		Fixture() { AddSceneCommands(commands, workspace); }

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		bool Run(StringView _name, DataValue _arguments = {})
		{
			CommandCall call;
			call.arguments = Move(_arguments);
			const bool isDone = commands.Run(_name, call);
			CHECK(isDone == call.error.IsEmpty());
			result = call.result;
			error = call.error;
			return isDone;
		}

		void CheckFails(StringView _expected, StringView _name, DataValue _arguments = {})
		{
			CHECK(!Run(_name, Move(_arguments)));
			CHECK(error == _expected);
			if (error != _expected) std::printf("    got %s\n", error.CStr());
		}

		String Create(const char* _name, const String& _parent = "")
		{
			DataValue arguments;
			arguments.Set("name", _name);
			if (!_parent.IsEmpty()) arguments.Set("parent", _parent);
			CHECK(Run("CreateEntity", arguments));
			return result.Find("entity").AsString();
		}

		// "entity"를 더해서 부른다
		bool RunOn(const String& _entity, StringView _name, const char* _json = "{}")
		{
			DataValue arguments = Parse(_json);
			arguments.Set("entity", _entity);
			return Run(_name, arguments);
		}
	};
}

TEST(CommandList, Arguments)
{
	EditorCommandList commands;
	UInt32 runCount = 0;
	commands.Add("Test", [&runCount](CommandCall& _call)
		{
			runCount++;
			_call.result = _call.GetString("text");
			CHECK(_call.GetEntity("entity").IsNull());
			CHECK(!_call.GetAsset("asset").IsValid());
			CHECK(!_call.GetBool("flag"));
			return true;
		})
		.Parameter("text", ParameterType::String)
		.OptionalParameter("entity", ParameterType::Entity, "")
		.OptionalParameter("asset", ParameterType::Asset, "")
		.OptionalParameter("flag", ParameterType::Bool, "");

	const auto run = [&commands](const char* _json)
		{
			CommandCall call;
			call.arguments = Parse(_json);
			return commands.Run("Test", call) ? "ok " + call.result.AsString() : call.error;
		};
	CHECK(run(R"({ "text": "hi" })") == "ok hi");
	CHECK(run(R"({ "text": "" })") == "ok ");
	CHECK(run(R"({ "text": "hi", "flag": false })") == "ok hi");
	CHECK(runCount == 3u);

	CHECK(run("{}") == "Test needs the argument text");
	CHECK(run(R"([ "hi" ])") == "the arguments must be an object");
	CHECK(run(R"({ "text": "hi", "Flag": true })") == "Test has no argument Flag");
	CHECK(run(R"({ "text": 1 })") == "the argument text of Test must be a text");
	CHECK(run(R"({ "text": null })") == "the argument text of Test must be a text");
	CHECK(run(R"({ "text": "hi", "flag": 1 })") == "the argument flag of Test must be true or false");
	CHECK(run(R"({ "text": "hi", "entity": "Sun" })") == "the argument entity of Test must be the ID of an entity, like \"5f0c1d9ab37e4821\"");
	CHECK(run(R"({ "text": "hi", "asset": "wood.png" })") == "the argument asset of Test must be the handle of an asset, like \"e1e7a0b6-a0a8-4c2d-9baa-7053ab0ba9f7\"");
	CHECK(runCount == 3u);   // 틀렸으면 부르지 않는다
}

TEST(CommandList, WhatCannotRun)
{
	EditorCommandList commands;
	bool isEnabled = false;
	UInt32 runCount = 0;
	commands.Add("ChooseFile", [&runCount] { runCount++; }).OnlyForPerson();
	commands.Add("Save", [&runCount] { runCount++; }).EnabledIf([&isEnabled] { return isEnabled; });

	const auto run = [&commands](StringView _name)
		{
			CommandCall call;
			return commands.Run(_name, call) ? String("ok") : call.error;
		};
	CHECK(run("Load") == "there is no command Load");
	CHECK(run("save") == "there is no command save");
	CHECK(run("ChooseFile") == "only a person can use ChooseFile");
	CHECK(run("Save") == "Save can't be used now");
	CHECK(runCount == 0u);
	isEnabled = true;
	CHECK(run("Save") == "ok");
	CHECK(runCount == 1u);
}

TEST(CommandList, Describe)
{
	EditorCommandList commands;
	commands.Add("ChooseFile", [] {}).OnlyForPerson();
	commands.Add("OpenScene", [] {}).Parameter("path", ParameterType::String).OptionalParameter("force", ParameterType::Bool, "Without it, it asks.").Description("Open a file.");
	CHECK(commands.Find("OpenScene")->label == "Open Scene");
	CHECK(commands.Describe() == Parse(R"([ { "name": "OpenScene", "description": "Open a file.", "parameters": [
		{ "name": "path", "type": "String", "isRequired": true },
		{ "name": "force", "type": "Bool", "isRequired": false, "description": "Without it, it asks." } ] } ])"));

	const Fixture test;
	for (const EditorCommand& command : test.commands.GetCommands()) CHECK(!command.description.IsEmpty());
	test.commands.CheckShortcuts();
}

TEST(SceneCommands, Edit)
{
	Fixture test;
	const String parent = test.Create("Parent");
	const String child = test.Create("Child", parent);
	CHECK(test.workspace.GetSelection().ToString() == child);
	CHECK(test.RunOn(child, "AddComponent", R"({ "component": "PointLight" })"));
	CHECK(test.RunOn(child, "SetField", R"({ "component": "PointLight", "field": "intensity", "value": 3 })"));
	CHECK(test.RunOn(child, "SetField", R"({ "component": "Transform", "field": "local", "value": { "position": [0, 2, 0] } })"));
	CHECK(test.RunOn(child, "RenameEntity", R"({ "name": "Lamp" })"));

	CHECK(test.RunOn(child, "GetEntity"));
	CHECK(test.result.Find("name").AsString() == "Lamp");
	CHECK(test.result.Find("parent").AsString() == parent);
	CHECK(test.result.Find("children").GetType() == DataValue::Type::List);
	CHECK(test.result.Find("components").Find("PointLight").Find("intensity").AsNumber() == 3.0);
	CHECK(test.result.Find("components").Find("Transform").Find("local").Find("position").At(1).AsNumber() == 2.0);

	CHECK(test.RunOn(child, "ReplaceComponent", R"({ "from": "PointLight", "to": "SpotLight" })"));
	CHECK(test.RunOn(child, "SetParent"));
	CHECK(test.RunOn(child, "GetEntity"));
	CHECK(!test.result.Contains("parent"));
	CHECK(test.result.Find("components").Has("SpotLight"));

	CHECK(test.RunOn(child, "DuplicateEntity"));
	const String copy = test.result.Find("entity").AsString();
	CHECK(test.RunOn(copy, "RemoveComponent", R"({ "component": "SpotLight" })"));
	CHECK(test.RunOn(copy, "GetEntity"));
	CHECK(test.result.Find("name").AsString() == "Lamp 2");
	CHECK(!test.result.Find("components").Has("SpotLight"));

	CHECK(test.RunOn(parent, "Select"));
	CHECK(test.workspace.GetSelection().ToString() == parent);
	CHECK(test.Run("Select"));
	CHECK(test.workspace.GetSelection().IsNull());
	CHECK(test.RunOn(parent, "DeleteEntity"));
	test.CheckFails("there is no entity " + parent, "GetEntity", Parse(("{ \"entity\": \"" + parent + "\" }").CStr()));
	test.CheckFails("there is no entity " + parent, "Select", Parse(("{ \"entity\": \"" + parent + "\" }").CStr()));
}

// "entity"에 목록을 주면 여러 개를 한 번에 한다
TEST(SceneCommands, Several)
{
	Fixture test;
	const String a = test.Create("A"), b = test.Create("B"), target = test.Create("Target");
	const auto list = [](const String& _first, const String& _second)
		{
			DataValue arguments;
			DataValue entities = DataValue::MakeList();
			entities.Add(_first);
			entities.Add(_second);
			arguments.Set("entity", Move(entities));
			return arguments;
		};

	CHECK(test.Run("Select", list(a, b)));
	CHECK(test.workspace.GetSelectedEntities().Size() == 2u);
	CHECK(test.workspace.GetSelection().ToString() == b);
	CHECK(test.Run("GetScene"));
	CHECK(test.result.Find("selection") == list(a, b).Find("entity"));
	test.CheckFails("there is no entity 0000000000000099", "Select", list(a, "0000000000000099"));
	CHECK(test.workspace.GetSelectedEntities().Size() == 2u);

	DataValue arguments = list(a, b);
	arguments.Set("parent", target);
	CHECK(test.Run("SetParent", arguments));
	CHECK(test.RunOn(a, "GetEntity"));
	CHECK(test.result.Find("parent").AsString() == target);

	// 컴포넌트와 값도 한 번에 바꾼다
	DataValue light = list(a, b);
	light.Set("component", "PointLight");
	CHECK(test.Run("AddComponent", light));
	light.Set("field", "intensity");
	light.Set("value", 3.0f);
	CHECK(test.Run("SetField", light));
	for (const String& id : { a, b })
	{
		CHECK(test.RunOn(id, "GetEntity"));
		CHECK(test.result.Find("components").Find("PointLight").Find("intensity").AsFloat() == 3.0f);
	}

	CHECK(test.Run("DuplicateEntity", list(a, b)));
	const DataValue copies = test.result.Find("entities");
	CHECK(copies.GetSize() == 2u);
	CHECK(!test.result.Contains("entity"));
	DataValue copied;
	copied.Set("entity", copies);
	CHECK(test.Run("DeleteEntity", copied));
	CHECK(test.workspace.GetUndoName() == "Delete 2 Entities");
	CHECK(test.Run("Undo"));
	CHECK(test.workspace.GetSelectedEntities().Size() == 2u);

	const StringView mistake = "the argument entity of Select must be the ID of an entity, like \"5f0c1d9ab37e4821\", or a list of them";
	for (const char* json : { R"({ "entity": [] })", R"({ "entity": ["Sun"] })", R"({ "entity": "Sun" })", R"({ "entity": null })" })
	{
		test.CheckFails(mistake, "Select", Parse(json));
	}

	// 목록 안에서도 "as"로 붙인 이름을 쓴다
	const char* group = R"({ "name": "Boxes", "commands": [
		{ "do": "CreateEntity", "name": "X", "as": "x" }, { "do": "CreateEntity", "name": "Y", "as": "y" },
		{ "do": "CreateEntity", "name": "Z", "as": "z" }, { "do": "SetParent", "entity": ["@x", "@y"], "parent": "@z" }] })";
	CHECK(test.Run("Group", Parse(group)));
	const EntityId z = test.workspace.GetSelection();
	const Scene& scene = test.workspace.GetScene();
	CHECK(scene.store.Find<HierarchyComponent>(FindEntity(scene, z))->children.Size() == 2u);
	test.CheckFails("command 1 (DeleteEntity): there is no @q. Name the entity with \"as\" in the command that creates it", "Group",
		Parse(R"({ "name": "Bad", "commands": [{ "do": "DeleteEntity", "entity": ["@q"] }] })"));
}

// 이어서 부르면 합쳐지는 편집도 명령으로 부르면 하나씩 되돌아간다
TEST(SceneCommands, Undo)
{
	Fixture test;
	test.CheckFails("Undo can't be used now", "Undo");
	const String a = test.Create("A");
	CHECK(test.RunOn(a, "RenameEntity", R"({ "name": "B" })"));
	CHECK(test.RunOn(a, "RenameEntity", R"({ "name": "C" })"));
	CHECK(test.Run("Undo"));
	CHECK(test.result == Parse(R"({ "undone": "Rename Entity" })"));
	CHECK(test.RunOn(a, "GetEntity"));
	CHECK(test.result.Find("name").AsString() == "B");
	CHECK(test.Run("Redo"));
	CHECK(test.result == Parse(R"({ "redone": "Rename Entity" })"));
	test.CheckFails("Redo can't be used now", "Redo");

	CHECK(test.Run("CreateCamera"));
	const DataValue camera = test.result;
	CHECK(test.Run("GetEntity", camera));
	CHECK(test.result.Find("components").Has("Camera"));
	CHECK(test.workspace.GetUndoName() == "Create Camera");
	CHECK(test.Run("Undo"));   // 엔티티와 컴포넌트가 함께 없어진다
	CHECK(!test.Run("GetEntity", camera));
}

TEST(SceneCommands, GroupFailure)
{
	Fixture test;
	const String a = test.Create("A");
	CHECK(test.RunOn(a, "RenameEntity", R"({ "name": "B" })"));
	const DataValue before = WriteScene(test.workspace.GetScene(), test.components);

	const auto check = [&](const char* _commands, StringView _expected)
		{
			DataValue arguments = Parse((String("{ \"name\": \"Test\", \"commands\": ") + _commands + " }").CStr());
			test.CheckFails(_expected, "Group", arguments);
			CHECK(WriteScene(test.workspace.GetScene(), test.components) == before);
			CHECK(test.workspace.GetSelection().ToString() == a);
			CHECK(test.workspace.GetUndoName() == "Rename Entity");
			CHECK(test.result.IsNull());
		};
	check(R"([{ "do": "CreateCamera" }, { "do": "DeleteEntity", "entity": "0000000000000099" }])", "command 2 (DeleteEntity): there is no entity 0000000000000099");
	check(R"([{ "do": "CreateCamera" }, { "do": "SetParent", "entity": "@box" }])", "command 2 (SetParent): there is no @box. Name the entity with \"as\" in the command that creates it");
	check(R"([{ "do": "CreateCamera" }, { "do": "Fly" }])", "command 2 (Fly): there is no command Fly");
	check(R"([{ "do": "CreateCamera" }, { "name": "Box" }])", "command 2: a command must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }");
	check(R"([{ "do": "CreateCamera" }, 3])", "command 2: a command must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }");
	for (const char* name : { "Undo", "GetScene", "Select", "Group" })
	{
		check((String("[{ \"do\": \"CreateCamera\" }, { \"do\": \"") + name + "\" }]").CStr(), String("command 2 (") + name + "): only commands that edit the scene can be in a group");
	}
	for (const char* commands : { "[]", "{}", "null" })
	{
		check(commands, "the argument commands of Group must be a list of commands, like [{ \"do\": \"CreateEntity\", \"name\": \"Box\" }]");
	}

	// 취소된 묶음이 붙인 이름은 남지 않는다
	EntityNames names;
	CommandCall call;
	call.names = &names;
	call.arguments = Parse(R"({ "name": "Test", "commands": [{ "do": "CreateCamera", "as": "camera" }, { "do": "Fly" }] })");
	CHECK(!test.commands.Run("Group", call));
	CHECK(names.Find("camera") == nullptr);
	call.arguments = Parse(R"({ "name": "Test", "commands": [{ "do": "CreateCamera", "as": "camera" }] })");
	CHECK(test.commands.Run("Group", call));
	CHECK(names.Find("camera") != nullptr);
}

// 만들고 옮기고 지우는 것을 아무렇게나 섞어도 취소와 되돌리기가 씬을 똑같이 돌려놓는다
TEST(SceneCommands, RandomGroups)
{
	Fixture test;
	for (UInt32 i = 0; i < 6; i++) test.Create("Start");
	UInt32 seed = 1;
	const auto random = [&seed](UInt32 _count)
		{
			seed = seed * 1664525 + 1013904223;
			return (seed >> 16) % _count;
		};
	const auto write = [&test] { return WriteScene(test.workspace.GetScene(), test.components); };

	UInt32 doneCount = 0;
	UInt32 failedCount = 0;
	for (UInt32 round = 0; round < 400; round++)
	{
		const DataValue before = write();
		const EntityId selection = test.workspace.GetSelection();
		const DataValue& entities = before.Find("entities");
		UInt32 namedCount = 0;
		const auto pick = [&]
			{
				const UInt32 index = random(entities.GetSize() + namedCount);
				return index < entities.GetSize() ? entities.At(index).Find("id").AsString() : "@n" + ToString(index - entities.GetSize());
			};

		DataValue commands = DataValue::MakeList();
		const UInt32 count = 1 + random(5);
		for (UInt32 i = 0; i < count; i++)
		{
			DataValue command;
			const UInt32 kind = entities.GetSize() + namedCount == 0 ? 0 : random(entities.GetSize() > 20 ? 6 : 5);
			if (kind <= 1)
			{
				command.Set("do", "CreateEntity");
				command.Set("name", "New");
				if (kind == 1) command.Set("parent", pick());
				command.Set("as", "n" + ToString(namedCount++));
			}
			else
			{
				command.Set("do", kind == 2 ? "SetParent" : kind == 3 ? "RenameEntity" : "DeleteEntity");
				command.Set("entity", pick());
				if (kind == 2 && random(3) > 0) command.Set("parent", pick());
				if (kind == 3) command.Set("name", "Name" + ToString(random(100)));
			}
			commands.Add(Move(command));
		}
		if (random(3) == 0)
		{
			DataValue command;
			command.Set("do", "Fly");   // 여기서 모두 취소된다
			commands.Add(Move(command));
		}
		DataValue arguments;
		arguments.Set("name", "Random");
		arguments.Set("commands", Move(commands));

		// 자기 자식 밑으로 옮기거나 이미 지운 것을 고쳐도 실패한다
		if (!test.Run("Group", arguments))
		{
			failedCount++;
			CHECK(write() == before);
			CHECK(test.workspace.GetSelection() == selection);
			continue;
		}
		doneCount++;
		const DataValue after = write();
		if (after == before) continue;   // 기록하지 않는다
		CHECK(test.workspace.Undo());
		CHECK(write() == before);
		CHECK(test.workspace.Redo());
		CHECK(write() == after);
	}
	CHECK(doneCount > 100);
	CHECK(failedCount > 100);
}

TEST(SceneCommands, GetScene)
{
	Fixture test;
	CHECK(test.Run("GetScene"));
	CHECK(!test.result.Contains("selection"));
	CHECK(test.result.Find("entities").GetType() == DataValue::Type::List);

	const String a = test.Create("A");
	const String b = test.Create("B", a);
	CHECK(test.RunOn(b, "AddComponent", R"({ "component": "Camera" })"));
	CHECK(test.Run("GetScene"));
	CHECK(test.result.Find("selection").AsString() == b);
	CHECK(test.result.Find("entities").GetSize() == 2u);
	const DataValue& child = test.result.Find("entities").At(1);
	CHECK(child.Find("id").AsString() == b);
	CHECK(child.Find("name").AsString() == "B");
	CHECK(child.Find("parent").AsString() == a);
	CHECK(child.Find("components") == Parse(R"([ "Transform", "Camera" ])"));
}

TEST(SceneCommands, ListComponents)
{
	Fixture test;
	CHECK(test.Run("ListComponents"));
	const DataValue light = FindNamed(test.result, "PointLight");
	CHECK(light.Find("group").AsString() == "Light");
	CHECK(FindNamed(light.Find("fields"), "intensity").Find("type").AsString() == "Float");
	CHECK(FindNamed(light.Find("fields"), "intensity").Has("min"));
	CHECK(!FindNamed(light.Find("fields"), "color").Has("min"));

	CHECK(FindNamed(test.result, "Transform").Find("isRequired").AsBool());
	CHECK(!light.Contains("isRequired"));

	// 알려 준 기본값을 그대로 다시 넣을 수 있다
	const DataValue components = test.result;
	for (UInt32 i = 0; i < components.GetSize(); i++)
	{
		const DataValue& component = components.At(i);
		const String entity = test.Create("A");
		DataValue arguments;
		arguments.Set("entity", entity);
		arguments.Set("component", component.Find("name"));
		if (component.Find("name").AsString() != "Transform") CHECK(test.Run("AddComponent", arguments));
		for (UInt32 j = 0; j < component.Find("fields").GetSize(); j++)
		{
			const DataValue& field = component.Find("fields").At(j);
			CHECK(!field.Find("type").AsString().IsEmpty());
			arguments.Set("field", field.Find("name"));
			arguments.Set("value", field.Find("default"));
			CHECK(test.Run("SetField", arguments));
			if (!test.error.IsEmpty()) std::printf("    got %s\n", test.error.CStr());
		}
	}
}
