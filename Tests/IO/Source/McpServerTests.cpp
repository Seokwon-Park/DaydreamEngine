#include "DaydreamPCH.h"

#include <filesystem>

#include "FakeEditor.h"
#include "McpServer.h"
#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"

using namespace Daydream;

namespace
{
	// 새 방식에서 모든 요청에 붙는 것
	const String Metadata = R"("_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}})";

	DataValue Ask(McpServer& _server, const String& _line)
	{
		String text;
		String error;
		DataValue answer;
		CHECK(_server.Answer(_line, text));
		CHECK(!text.Contains("\n"));
		CHECK(ReadJson(text, answer, error));
		CHECK(answer.Find("jsonrpc").AsString() == "2.0");
		CHECK(answer.Contains("result") != answer.Contains("error"));
		return answer;
	}

	DataValue Request(McpServer& _server, const char* _method, const String& _parameters = "")
	{
		const String separator = _parameters.IsEmpty() ? "" : ",";
		const DataValue answer = Ask(_server, String(R"({"jsonrpc":"2.0","id":7,"method":")") + _method + "\",\"params\":{" + Metadata + separator + _parameters + "}}");
		CHECK(answer.Find("id").AsUInt() == 7u);
		return answer;
	}

	DataValue RunCommands(McpServer& _server, const String& _commands)
	{
		return Request(_server, "tools/call", R"("name":"run_commands","arguments":{"commands":)" + _commands + "}").Find("result");
	}

	Int32 GetErrorCode(const DataValue& _answer) { return static_cast<Int32>(_answer.Find("error").Find("code").AsNumber()); }
	const String& GetText(const DataValue& _result) { return _result.Find("content").At(0).Find("text").AsString(); }
}

TEST(McpServer, Discover)
{
	McpServer server("Nobody");
	const DataValue result = Request(server, "server/discover").Find("result");
	CHECK(result.Find("resultType").AsString() == "complete");
	CHECK(result.Find("supportedVersions") == DataValue::MakeList({ "2026-07-28" }));
	CHECK(result.Find("capabilities").Find("tools").GetType() == DataValue::Type::Object);
	CHECK(result.Find("ttlMs").AsUInt() > 0u);
	CHECK(result.Find("cacheScope").AsString() == "public");
	CHECK(result.Find("_meta").Find("io.modelcontextprotocol/serverInfo").Has("name"));

	const DataValue tools = Request(server, "tools/list").Find("result");
	CHECK(tools.Find("tools").GetSize() == 2u);
	for (UInt32 i = 0; i < 2; i++)
	{
		CHECK(!tools.Find("tools").At(i).Find("description").AsString().IsEmpty());
		CHECK(tools.Find("tools").At(i).Find("inputSchema").Find("type").AsString() == "object");
	}
	CHECK(tools.Find("resultType").AsString() == "complete");
	CHECK(tools.Contains("ttlMs"));
}

// 2026-07-28 전에 만든 앱
TEST(McpServer, Initialize)
{
	McpServer server("Nobody");
	const String list = R"({"jsonrpc":"2.0","id":"b","method":"tools/list"})";
	CHECK(GetErrorCode(Ask(server, list)) == -32602);   // 아직 어느 방식인지 모른다

	const auto start = [&](const char* _version)
		{
			return Ask(server, String(R"({"jsonrpc":"2.0","id":0,"method":"initialize","params":{"capabilities":{},"protocolVersion":")") + _version + "\"}}");
		};
	CHECK(start("2025-06-18").Find("result").Find("protocolVersion").AsString() == "2025-06-18");
	CHECK(start("2025-11-25").Find("id") == DataValue(0));
	CHECK(start("2030-01-01").Find("result").Find("protocolVersion").AsString() == "2025-11-25");
	CHECK(start("2025-11-25").Find("result").Find("serverInfo").Has("name"));

	String answer;
	CHECK(!server.Answer(R"({"jsonrpc":"2.0","method":"notifications/initialized"})", answer));

	const DataValue tools = Ask(server, list);
	CHECK(tools.Find("id").AsString() == "b");
	CHECK(tools.Find("result").Find("tools").GetSize() == 2u);
	CHECK(!tools.Find("result").Contains("resultType"));
	CHECK(Ask(server, R"({"jsonrpc":"2.0","id":1,"method":"ping"})").Contains("result"));
	CHECK(GetErrorCode(Ask(server, R"({"jsonrpc":"2.0","id":1,"method":"prompts/list"})")) == -32601);
	CHECK(Request(server, "tools/list").Find("result").Contains("resultType"));   // 섞여 와도 된다
}

TEST(McpServer, BadRequest)
{
	McpServer server("Nobody");
	const DataValue broken = Ask(server, "{ \"id\": 1, ");
	CHECK(GetErrorCode(broken) == -32700);
	CHECK(!broken.Contains("id"));
	CHECK(GetErrorCode(Ask(server, "[]")) == -32600);
	CHECK(GetErrorCode(Ask(server, "3")) == -32600);
	CHECK(GetErrorCode(Ask(server, R"({"jsonrpc":"2.0","id":1})")) == -32600);
	CHECK(GetErrorCode(Ask(server, R"({"jsonrpc":"2.0","id":null,"method":"tools/list"})")) == -32600);
	CHECK(GetErrorCode(Ask(server, R"({"jsonrpc":"2.0","id":1.5,"method":"tools/list"})")) == -32600);
	CHECK(GetErrorCode(Request(server, "ping")) == -32601);   // 새 방식에서는 없어졌다
	CHECK(GetErrorCode(Request(server, "tools/call", R"("name":"fly")")) == -32602);
	CHECK(GetErrorCode(Request(server, "tools/call")) == -32602);

	const DataValue version = Ask(server, R"({"id":1,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"1900-01-01","io.modelcontextprotocol/clientCapabilities":{}}}})");
	CHECK(GetErrorCode(version) == -32022);
	CHECK(version.Find("error").Find("data").Find("supported").At(0).AsString() == "2026-07-28");
	CHECK(version.Find("error").Find("data").Find("requested").AsString() == "1900-01-01");
	CHECK(GetErrorCode(Ask(server, R"({"id":1,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}})")) == -32602);

	String answer;
	CHECK(!server.Answer("  \r", answer));
	CHECK(!server.Answer(R"({"jsonrpc":"2.0","method":"notifications/cancelled","params":{"requestId":1}})", answer));
}

TEST(McpServer, Commands)
{
	const String name = MakeName("McpCommands");
	McpServer server(name);

	// 에디터가 없으면 AI가 읽을 수 있게 알려 주고, 나중에 켜면 그대로 된다
	const DataValue nobody = RunCommands(server, R"([{"do":"A"}])");
	CHECK(nobody.Find("isError").AsBool());
	CHECK(GetText(nobody).Contains("Allow Connections"));

	FakeEditor editor(name);
	const DataValue list = Request(server, "tools/call", R"("name":"list_commands")").Find("result");
	CHECK(!list.Find("isError").AsBool(true));
	CHECK(GetText(list) == "\"1\"");

	const DataValue done = RunCommands(server, R"([{"do":"A","name":"상자\n\"1\"","value":[0.1,2]},{"do":"B"}])");
	CHECK(!done.Find("isError").AsBool(true));
	CHECK(GetText(done) == "{\"ok\":true,\"result\":\"2\"}\n{\"ok\":true,\"result\":\"3\"}\n");

	// 실패하면 뒤의 것은 보내지 않고, 앞의 답은 돌려준다
	const DataValue failed = RunCommands(server, R"([{"do":"C"},{"do":"Fail"},{"do":"D"}])");
	CHECK(failed.Find("isError").AsBool());
	CHECK(GetText(failed) == "{\"ok\":true,\"result\":\"4\"}\n{\"ok\":false,\"error\":\"it failed\"}\nStopped at command 2 of 3: it failed");

	const DataValue closed = RunCommands(server, R"([{"do":"Quit"}])");
	CHECK(closed.Find("isError").AsBool());
	CHECK(GetText(closed) == "Stopped at command 1 of 1: the editor closed the connection");

	for (const char* commands : { "[]", "{}", "3", "null" }) CHECK(RunCommands(server, commands).Find("isError").AsBool());
	editor.Stop();
	CHECK(editor.commands.Size() == 6u);
	CHECK(editor.commands[1] == R"({"do":"A","name":"상자\n\"1\"","value":[0.1,2]})");
}

TEST(McpServer, Picture)
{
	const String name = MakeName("McpPicture");
	const std::filesystem::path file = std::filesystem::temp_directory_path() / (std::string(name.CStr()) + ".png");
	const String path = file.generic_string().c_str();

	McpServer server(name);
	FakeEditor editor(name);
	editor.picture = path;

	const DataValue missing = RunCommands(server, R"([{"do":"Capture"}])");
	CHECK(missing.Find("content").At(1).Find("text").AsString() == path + ": cannot read the picture");

	// base64는 3바이트씩 바꾼다. 1바이트나 2바이트가 남으면 =로 채운다
	const struct { StringView bytes; const char* text; } cases[] = { { "Man", "TWFu" }, { "Ma", "TWE=" }, { "M", "TQ==" }, { StringView("\0\xFF\x80\xFB", 4), "AP+A+w==" } };
	for (const auto& [bytes, text] : cases)
	{
		CHECK(FileSystem::ReplaceWholeFile(path, bytes));
		const DataValue result = RunCommands(server, R"([{"do":"A"},{"do":"Capture"},{"do":"B"}])");
		CHECK(!result.Find("isError").AsBool(true));
		CHECK(result.Find("content").GetSize() == 2u);
		const DataValue& picture = result.Find("content").At(1);
		CHECK(picture.Find("type").AsString() == "image");
		CHECK(picture.Find("mimeType").AsString() == "image/png");
		CHECK(picture.Find("data").AsString() == text);
	}

	String big;
	big.Resize(3 * 1024 * 1024 + 1);
	CHECK(FileSystem::ReplaceWholeFile(path, big));
	CHECK(RunCommands(server, R"([{"do":"Capture"}])").Find("content").At(1).Find("text").AsString().Contains("too big"));
	std::filesystem::remove(file);
}
