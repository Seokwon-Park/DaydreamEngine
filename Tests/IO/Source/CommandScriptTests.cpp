#include "DaydreamPCH.h"

#include "CommandScript.h"
#include "EditorCommandList.h"
#include "SceneCommands.h"
#include "Workspace.h"
#include "Base/Data/Json.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct Fixture
	{
		ComponentList components = MakeComponents();
		UpdateList updates;
		Workspace workspace{ components, updates };
		EditorCommandList commands;
		CommandScript script;

		Fixture()
		{
			AddSceneCommands(commands, workspace);
			commands.Add("WaitFrames", [](CommandCall& _call)
				{
					_call.framesToWait = _call.GetCount("count");
					return true;
				}).Parameter("count", ParameterType::Count);
		}

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		// 끝날 때까지 돌리고 이유를 돌려준다
		String Run(StringView _text)
		{
			String error;
			if (!script.Read("a.jsonl", _text, error)) return error;
			for (UInt32 frame = 0; frame < 100 && !script.IsDone(); frame++) script.Update(commands, frame);
			CHECK(script.IsDone());
			return script.GetError();
		}

		const DataValue& Result(UInt32 _index) const { return script.GetResults().At(_index); }
	};

	void CheckError(StringView _text, StringView _expected)
	{
		Fixture test;
		const String error = test.Run(_text);
		CHECK(error == _expected);
		if (error != _expected) std::printf("    got %s\n", error.CStr());
	}
}

TEST(CommandScript, Run)
{
	Fixture test;
	// 빈 줄과 Windows의 줄 끝, 마지막 줄 끝이 없는 것
	CHECK(test.Run("{ \"do\": \"CreateEntity\", \"name\": \"@Lamp\", \"as\": \"lamp\" }\r\n\r\n"
		"{ \"do\": \"CreateEntity\", \"name\": \"Bulb\", \"parent\": \"@lamp\", \"as\": \"bulb\" }\n"
		"{ \"do\": \"AddComponent\", \"entity\": \"@bulb\", \"component\": \"PointLight\" }\n"
		"{ \"do\": \"GetEntity\", \"entity\": \"@bulb\" }") == "");

	CHECK(test.script.GetResults().GetSize() == 4u);
	const String lamp = test.Result(0).Find("result").Find("entity").AsString();
	const DataValue& bulb = test.Result(3).Find("result");
	CHECK(test.Result(1).Find("line").AsNumber() == 3.0);
	CHECK(test.Result(1).Find("do").AsString() == "CreateEntity");
	CHECK(test.Result(2).Find("ok").AsBool());
	CHECK(!test.Result(2).Contains("result"));
	CHECK(bulb.Find("parent").AsString() == lamp);
	CHECK(bulb.Find("components").Has("PointLight"));

	EntityId id;
	CHECK(EntityId::Parse(lamp, id));
	CHECK(GetDisplayName(test.workspace.GetScene(), FindEntity(test.workspace.GetScene(), id)) == "@Lamp");   // 이름은 바꾸지 않는다
}

TEST(CommandScript, WaitFrames)
{
	Fixture test;
	String error;
	CHECK(test.script.Read("a.jsonl", R"({ "do": "WaitFrames", "count": 3 }
{ "do": "GetScene" }
{ "do": "WaitFrames", "count": 2 })", error));
	test.script.Update(test.commands, 5);
	CHECK(test.script.GetResults().GetSize() == 1u);
	CHECK(test.script.GetPosition() == "a.jsonl:2");
	test.script.Update(test.commands, 7);
	CHECK(test.script.GetResults().GetSize() == 1u);
	test.script.Update(test.commands, 8);
	CHECK(test.script.GetResults().GetSize() == 3u);
	CHECK(test.Result(1).Find("frame").AsNumber() == 8.0);
	CHECK(!test.script.IsDone());   // 마지막 명령도 기다린다
	test.script.Update(test.commands, 9);
	CHECK(!test.script.IsDone());
	test.script.Update(test.commands, 10);
	CHECK(test.script.IsDone());
	CHECK(test.script.GetError().IsEmpty());
}

// 그림이 나온 뒤에야 끝나는 명령. 두 번 기다린다
TEST(CommandScript, Finish)
{
	Fixture test;
	test.commands.Add("Draw", [](CommandCall& _call)
		{
			_call.framesToWait = 3;
			_call.finish = [](CommandCall& _call)
				{
					_call.framesToWait = 2;
					_call.finish = [](CommandCall& _call)
						{
							_call.result.Set("name", _call.GetString("name"));
							_call.error = "no picture";
							return _call.GetString("name") != "bad";
						};
					return true;
				};
			return true;
		}).Parameter("name", ParameterType::String);

	String error;
	CHECK(test.script.Read("a.jsonl", R"({ "do": "Draw", "name": "good" }
{ "do": "Draw", "name": "bad" }
{ "do": "CreateCamera" })", error));
	for (UInt32 frame = 0; frame < 5; frame++) test.script.Update(test.commands, frame);
	CHECK(test.script.GetResults().GetSize() == 0u);
	CHECK(test.script.GetPosition() == "a.jsonl:1");

	test.script.Update(test.commands, 5);
	CHECK(test.script.GetResults().GetSize() == 1u);
	CHECK(test.Result(0).Find("result").Find("name").AsString() == "good");
	CHECK(test.Result(0).Find("frame").AsUInt(9) == 0u);
	CHECK(!test.script.IsDone());

	for (UInt32 frame = 6; frame < 11; frame++) test.script.Update(test.commands, frame);
	CHECK(test.script.IsDone());
	CHECK(test.script.GetError() == "a.jsonl:2: no picture");
	CHECK(test.Result(1).Find("frame").AsUInt() == 5u);
	CHECK(test.workspace.GetScene().rootEntities.IsEmpty());
}

// 연결에서는 실패한 뒤에도 다음 명령을 받는다. 앞의 것이 남으면 안 된다
TEST(CommandRunner, AfterFailure)
{
	Fixture test;
	test.commands.Add("Fail", [](CommandCall& _call)
		{
			_call.finish = [](CommandCall&) { return true; };
			_call.framesToWait = 2;
			_call.result.Set("entity", "0000000000000001");
			_call.error = "no";
			return false;
		});
	CommandRunner runner;
	const auto run = [&](const char* _json, UInt32 _frame)
		{
			DataValue data;
			CommandStep step;
			String error;
			CHECK(ReadJson(_json, data, error) && step.Read(data, error));
			CHECK(!runner.IsWaiting(_frame));
			CHECK(runner.Run(test.commands, step, _frame));
			DataValue result;
			runner.WriteResult(result);
			return result;
		};

	const DataValue failed = run(R"({ "do": "Fail", "as": "a" })", 3);
	CHECK(!runner.IsOk());
	CHECK(failed.Find("error").AsString() == "no");
	CHECK(failed.Find("frame").AsUInt() == 3u);
	CHECK(!failed.Contains("result"));
	CHECK(runner.IsWaiting(4));

	const String id = run(R"({ "do": "CreateEntity", "name": "A", "as": "a" })", 5).Find("result").Find("entity").AsString();
	CHECK(runner.IsOk());
	CHECK(runner.GetError().IsEmpty());
	CHECK(run(R"({ "do": "GetEntity", "entity": "@a" })", 5).Find("result").Find("id").AsString() == id);
	CHECK(!run(R"({ "do": "Select", "entity": "@a" })", 6).Contains("result"));   // 앞의 결과가 남지 않는다
}

TEST(CommandScript, Vector3)
{
	Fixture test;
	Vector3 place;
	test.commands.Add("Go", [&place](CommandCall& _call)
		{
			place = _call.GetVector3("to");
			return true;
		}).Parameter("to", ParameterType::Vector3);
	CHECK(test.Run(R"({ "do": "Go", "to": [1, -2.5, 3] })") == "");
	CHECK(place.x == 1.0f && place.y == -2.5f && place.z == 3.0f);

	for (const char* value : { "[1, 2]", "[1, 2, 3, 4]", "[1, 2, \"3\"]", "1", "null" })
	{
		Fixture bad;
		bad.commands.Add("Go", [] {}).Parameter("to", ParameterType::Vector3);
		CHECK(bad.Run(String("{ \"do\": \"Go\", \"to\": ") + value + " }") == "a.jsonl:1: the argument to of Go must be a list of 3 numbers, like [0, 2, -5]");
	}
}

TEST(CommandScript, Group)
{
	Fixture test;
	CHECK(test.Run(R"({ "do": "CreateEntity", "name": "House", "as": "house" }
{ "do": "Group", "name": "Build a room", "commands": [
	{ "do": "CreateEntity", "name": "Room", "parent": "@house", "as": "room" }, { "do": "CreateEntity", "name": "Lamp", "parent": "@room", "as": "lamp" },
	{ "do": "AddComponent", "entity": "@lamp", "component": "PointLight" } ] }
{ "do": "GetEntity", "entity": "@lamp" })") != "");   // 한 줄에 써야 한다

	Fixture good;
	CHECK(good.Run(R"({ "do": "CreateEntity", "name": "House", "as": "house" }
{ "do": "Group", "name": "Build a room", "commands": [{ "do": "CreateEntity", "name": "Room", "parent": "@house", "as": "room" }, { "do": "CreateEntity", "name": "Lamp", "parent": "@room", "as": "lamp" }, { "do": "AddComponent", "entity": "@lamp", "component": "PointLight" }] }
{ "do": "GetEntity", "entity": "@lamp" })") == "");   // 안에서 붙인 이름을 밖에서도 쓴다
	const DataValue& entities = good.Result(1).Find("result").Find("entities");
	CHECK(entities.GetSize() == 2u);
	CHECK(good.Result(2).Find("result").Find("parent").AsString() == entities.Find("room").AsString());
	CHECK(good.Result(2).Find("result").Find("components").Has("PointLight"));
	CHECK(good.workspace.GetUndoName() == "Build a room");
	CHECK(good.workspace.Undo());
	CHECK(good.workspace.GetUndoName() == "Create Entity");
	CHECK(good.workspace.GetScene().store.Find<HierarchyComponent>(good.workspace.GetScene().rootEntities[0])->children.IsEmpty());
	CHECK(good.workspace.Redo());

	CheckError(R"({ "do": "Group", "name": "A", "commands": [{ "do": "CreateCamera", "as": "c" }, { "do": "CreateCamera", "as": "c" }] })", "a.jsonl:1: command 2 (CreateCamera): there is an @c already");
}

TEST(CommandScript, Failure)
{
	Fixture test;
	CHECK(test.Run(R"({ "do": "CreateEntity", "name": "A" }
{ "do": "AddComponent", "entity": "0000000000000099", "component": "Camera" }
{ "do": "CreateEntity", "name": "B" })") == "a.jsonl:2: there is no entity 0000000000000099");
	CHECK(test.script.GetResults().GetSize() == 2u);   // 셋째 줄은 실행하지 않는다
	CHECK(!test.Result(1).Find("ok").AsBool(true));
	CHECK(test.Result(1).Find("error").AsString() == "there is no entity 0000000000000099");
	CHECK(test.workspace.GetScene().rootEntities.Size() == 1u);

	CheckError("", "");
	CheckError(R"({ "do": "Fly" })", "a.jsonl:1: there is no command Fly");
	CheckError(R"({ "do": "CreateEntity" })", "a.jsonl:1: CreateEntity needs the argument name");
	CheckError(R"({ "do": "SetParent", "entity": "@box" })", "a.jsonl:1: there is no @box. Name the entity with \"as\" in the command that creates it");
	CheckError(R"({ "do": "GetScene", "as": "scene" })", "a.jsonl:1: GetScene doesn't return an entity to name with \"as\"");
	CheckError(R"({ "do": "CreateCamera", "as": "c" }
{ "do": "CreateCamera", "as": "c" })", "a.jsonl:2: there is an @c already");
	CheckError(R"({ "do": "WaitFrames", "count": 0 })", "a.jsonl:1: the argument count of WaitFrames must be a whole number of 1 or more");
	CheckError(R"({ "do": "WaitFrames", "count": 1.5 })", "a.jsonl:1: the argument count of WaitFrames must be a whole number of 1 or more");
}

TEST(CommandScript, UnreadableLines)
{
	// 뒤에 틀린 줄이 있으면 앞의 것도 실행하지 않는다
	Fixture test;
	const String error = test.Run("{ \"do\": \"CreateCamera\" }\n{ \"do\": ");
	CHECK(error.StartsWith("a.jsonl:2: "));
	CHECK(!error.Contains("line"));
	CHECK(test.workspace.GetScene().rootEntities.IsEmpty());

	const char* expected = "a.jsonl:1: a command must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }";
	CheckError(R"({ "name": "Box" })", expected);
	CheckError(R"({ "do": 3 })", expected);
	CheckError(R"([ "GetScene" ])", expected);
	CheckError(R"({ "do": "CreateCamera", "as": 3 })", "a.jsonl:1: \"as\" must be a name, like \"box\"");
}
