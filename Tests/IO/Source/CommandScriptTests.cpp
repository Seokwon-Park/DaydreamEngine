#include "DaydreamPCH.h"

#include "CommandScript.h"
#include "EditorCommandList.h"
#include "SceneCommands.h"
#include "Workspace.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct Fixture
	{
		ComponentList components = MakeComponents();
		Workspace workspace{ components };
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
	CheckError(R"({ "do": "SetParent", "entity": "@box" })", "a.jsonl:1: there is no @box. Name the entity with \"as\" in the line that creates it");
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

	const char* expected = "a.jsonl:1: a line must look like { \"do\": \"CreateEntity\", \"name\": \"Box\" }";
	CheckError(R"({ "name": "Box" })", expected);
	CheckError(R"({ "do": 3 })", expected);
	CheckError(R"([ "GetScene" ])", expected);
	CheckError(R"({ "do": "CreateCamera", "as": 3 })", "a.jsonl:1: \"as\" must be a name, like \"box\"");
}
