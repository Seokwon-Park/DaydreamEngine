#include "DaydreamPCH.h"

#include <chrono>
#include <thread>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
#else
	#include <unistd.h>
#endif

#include "CommandServer.h"
#include "Commands.h"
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
		CommandServer server{ commands, workspace };
		CommandServer::PersonState person;
		UInt32 frame = 0;
		String name;

		explicit Fixture(const char* _test)
		{
			AddSceneCommands(commands, workspace);
			commands.Add("WaitFrames", [](CommandCall& _call)
				{
					_call.framesToWait = _call.GetCount("count");
					return true;
				}).Parameter("count", ParameterType::Count).ReadOnly();
			commands.Add("IsShared", [](CommandCall& _call)
				{
					_call.result.Set("isShared", _call.isShared);
					return true;
				});
#if defined(_WIN32)
			name = String(_test) + "-" + ToString(static_cast<UInt32>(GetCurrentProcessId()));
#else
			name = String(_test) + "-" + ToString(static_cast<UInt32>(getpid()));
#endif
			String error;
			CHECK(server.Open(name, error));
		}

		static ComponentList MakeComponents()
		{
			ComponentList components;
			AddEngineComponents(components);
			return components;
		}

		void Draw(UInt32 _count = 1)
		{
			for (UInt32 i = 0; i < _count; i++) server.Update(frame++, person);
		}

		// 답이 올 때까지 프레임을 돌린다. 5초가 지나면 null
		DataValue Receive(LocalConnection& _client)
		{
			String line;
			const auto endTime = std::chrono::steady_clock::now() + std::chrono::seconds(5);
			while (!_client.ReadLine(line))
			{
				if (std::chrono::steady_clock::now() > endTime || !_client.IsOpen()) return {};
				Draw();
				_client.Wait(1);
				_client.Update();
			}
			DataValue data;
			String error;
			CHECK(ReadJson(line, data, error));
			return data;
		}

		DataValue Ask(LocalConnection& _client, StringView _line)
		{
			CHECK(_client.WriteLine(_line));
			return Receive(_client);
		}

		// 보낸 것이 도착하고도 남을 만큼 돌린다. 답이 오지 않는 것을 볼 때 쓴다
		void DrawForAWhile()
		{
			for (UInt32 i = 0; i < 20; i++)
			{
				Draw();
				std::this_thread::sleep_for(std::chrono::milliseconds(2));
			}
		}

		bool WaitForCount(UInt32 _count)
		{
			for (UInt32 i = 0; i < 1000 && server.GetConnectionCount() != _count; i++)
			{
				Draw();
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
			return server.GetConnectionCount() == _count;
		}

		void Connect(LocalConnection& _client)
		{
			String error;
			const UInt32 count = server.GetConnectionCount();
			CHECK(_client.Connect(name, error));
			CHECK(WaitForCount(count + 1));
		}
	};
}

TEST(CommandServer, Commands)
{
	Fixture test("Commands");
	LocalConnection client;
	test.Connect(client);

	const DataValue made = test.Ask(client, R"({ "do": "CreateEntity", "name": "Box", "as": "box" })");
	CHECK(made.Find("ok").AsBool());
	CHECK(made.Contains("frame"));
	CHECK(test.Ask(client, R"({ "do": "AddComponent", "entity": "@box", "component": "PointLight" })").Find("ok").AsBool());
	const DataValue box = test.Ask(client, R"({ "do": "GetEntity", "entity": "@box" })").Find("result");
	CHECK(box.Find("id") == made.Find("result").Find("entity"));
	CHECK(box.Find("components").Has("PointLight"));
	CHECK(test.Ask(client, R"({ "do": "IsShared" })").Find("result").Find("isShared").AsBool());

	// 실패해도 연결은 그대로다
	CHECK(test.Ask(client, R"({ "do": "Fly" })").Find("error").AsString() == "there is no command Fly");
	CHECK(!test.Ask(client, R"({ "do": "Fly" })").Find("ok").AsBool(true));
	CHECK(test.Ask(client, R"({ "name": "Box" })").Find("error").AsString().StartsWith("a command must look like"));
	const String broken = test.Ask(client, R"({ "do": )").Find("error").AsString();
	CHECK(!broken.IsEmpty() && !broken.Contains("line"));
	CHECK(test.Ask(client, "{ \"do\": \"Undo\" }\r").Find("result").Find("undone").AsString() == "Add PointLight");
}

TEST(CommandServer, OneByOne)
{
	Fixture test("OneByOne");
	LocalConnection client;
	test.Connect(client);

	// 답을 기다리지 않고 이어서 보내도 차례로 실행한다
	CHECK(client.WriteLine(R"({ "do": "CreateEntity", "name": "A", "as": "a" })"));
	CHECK(client.WriteLine(""));
	CHECK(client.WriteLine(R"({ "do": "WaitFrames", "count": 5 })"));
	CHECK(client.WriteLine(R"({ "do": "CreateEntity", "name": "B", "parent": "@a" })"));
	const UInt32 first = test.Receive(client).Find("frame").AsUInt(1000);
	const UInt32 waiting = test.Receive(client).Find("frame").AsUInt(1000);
	const DataValue last = test.Receive(client);
	CHECK(first <= waiting);
	CHECK(last.Find("ok").AsBool());
	CHECK(last.Find("frame").AsUInt() >= waiting + 5);

	// 보내고 바로 끊어도 끝까지 한다
	CHECK(client.WriteLine(R"({ "do": "CreateEntity", "name": "C" })"));
	CHECK(client.WriteLine(R"({ "do": "WaitFrames", "count": 5 })"));
	CHECK(client.WriteLine(R"({ "do": "CreateEntity", "name": "D" })"));
	client.Close();
	CHECK(test.WaitForCount(0));
	CHECK(test.workspace.GetScene().rootEntities.Size() == 3u);
}

TEST(CommandServer, WithPerson)
{
	Fixture test("WithPerson");
	LocalConnection client;
	test.Connect(client);
	String error;
	const EntityId mine = CreateEntity(test.workspace, "Mine", {}, error);
	CHECK(test.workspace.GetSelection() == mine);

	// 사람이 고른 것은 그대로다
	const String made = test.Ask(client, R"({ "do": "CreateEntity", "name": "Yours", "as": "yours" })").Find("result").Find("entity").AsString();
	CHECK(test.workspace.GetSelection() == mine);
	test.Ask(client, R"({ "do": "Select", "entity": "@yours" })");
	CHECK(test.workspace.GetSelection().ToString() == made);
	test.workspace.Select(mine);
	test.Ask(client, "{ \"do\": \"DeleteEntity\", \"entity\": \"" + mine.ToString() + "\" }");
	CHECK(test.workspace.GetSelection().IsNull());
	CHECK(test.workspace.Undo());
	CHECK(test.workspace.GetSelection() == mine);

	// 여러 개를 골랐어도 그대로다
	test.workspace.SelectEntities({ mine, CreateEntity(test.workspace, "Other", {}, error) });
	const Array<EntityId> selection = test.workspace.GetSelectedEntities();
	CHECK(selection.Size() == 2u);
	test.Ask(client, R"({ "do": "CreateEntity", "name": "More" })");
	CHECK(test.workspace.GetSelectedEntities() == selection);

	// 놓을 때까지 기다린다. 읽는 것은 바로 된다
	test.person.isHolding = true;
	CHECK(test.Ask(client, R"({ "do": "GetScene" })").Find("ok").AsBool());
	CHECK(client.WriteLine(R"({ "do": "CreateCamera" })"));
	const String before = test.workspace.GetUndoName();
	test.DrawForAWhile();
	client.Update();
	String line;
	CHECK(!client.ReadLine(line));
	CHECK(test.workspace.GetUndoName() == before);
	test.person.isHolding = false;
	CHECK(test.Receive(client).Find("ok").AsBool());
	CHECK(test.workspace.GetUndoName() == "Create Camera");

	// 사람의 답을 기다리는 창이 있으면 실패한다
	test.person.question = "Unsaved Changes";
	CHECK(test.Ask(client, R"({ "do": "CreateCamera" })").Find("error").AsString() == "the editor is waiting for a person to answer \"Unsaved Changes\"");
	CHECK(test.Ask(client, R"({ "do": "GetScene" })").Find("ok").AsBool());
	test.person.question = "";
	CHECK(test.Ask(client, R"({ "do": "CreateCamera" })").Find("ok").AsBool());
}

TEST(CommandServer, SeveralClients)
{
	Fixture test("SeveralClients");
	LocalConnection clients[CommandServer::MaxConnections];
	for (LocalConnection& client : clients) test.Connect(client);

	// 이름은 연결마다 따로다
	CHECK(test.Ask(clients[0], R"({ "do": "CreateEntity", "name": "A", "as": "it" })").Find("ok").AsBool());
	CHECK(test.Ask(clients[1], R"({ "do": "CreateEntity", "name": "B", "as": "it" })").Find("ok").AsBool());
	CHECK(test.Ask(clients[0], R"({ "do": "GetEntity", "entity": "@it" })").Find("result").Find("name").AsString() == "A");
	CHECK(test.Ask(clients[1], R"({ "do": "GetEntity", "entity": "@it" })").Find("result").Find("name").AsString() == "B");
	CHECK(!test.Ask(clients[2], R"({ "do": "GetEntity", "entity": "@it" })").Find("ok").AsBool(true));

	// 하나가 기다려도 다른 것은 계속한다
	CHECK(clients[0].WriteLine(R"({ "do": "WaitFrames", "count": 1000000 })"));
	CHECK(test.Receive(clients[0]).Find("ok").AsBool());
	CHECK(clients[0].WriteLine(R"({ "do": "CreateCamera" })"));
	CHECK(test.Ask(clients[1], R"({ "do": "CreateCamera" })").Find("ok").AsBool());

	LocalConnection extra;
	String error;
	CHECK(extra.Connect(test.name, error));
	CHECK(test.Receive(extra).Find("error").AsString() == "there are 4 connections already");
	CHECK(test.server.GetConnectionCount() == 4u);

	clients[3].Close();
	CHECK(test.WaitForCount(3));
	test.Connect(clients[3]);
	CHECK(test.Ask(clients[3], R"({ "do": "GetScene" })").Find("ok").AsBool());

	test.server.Close();
	CHECK(!test.server.IsOpen());
	CHECK(test.server.GetConnectionCount() == 0u);
	CHECK(test.Receive(clients[1]).IsNull());
	CHECK(!clients[1].IsOpen());
	test.Draw();
	CHECK(test.server.Open(test.name, error));   // 껐다가 다시 켠다
}
