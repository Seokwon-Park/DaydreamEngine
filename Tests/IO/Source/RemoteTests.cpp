#define _CRT_SECURE_NO_WARNINGS   // tmpfile
#include "DaydreamPCH.h"

#include <filesystem>

#include "FakeEditor.h"
#include "Remote.h"
#include "Base/IO/FileSystem.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	struct RunResult
	{
		int exitCode = -1;
		String output;
		String error;
	};

	String ReadAll(std::FILE* _file)
	{
		String text;
		std::rewind(_file);
		for (int next = std::fgetc(_file); next != EOF; next = std::fgetc(_file)) text += static_cast<char>(next);
		std::fclose(_file);
		return text;
	}

	RunResult Run(std::initializer_list<const char*> _arguments, StringView _input = "")
	{
		Array<const char*> arguments;
		arguments.Add("DaydreamRemote");
		for (const char* argument : _arguments) arguments.Add(argument);

		const RemoteStreams streams = { .input = std::tmpfile(), .output = std::tmpfile(), .error = std::tmpfile() };
		CHECK(streams.input != nullptr && streams.output != nullptr && streams.error != nullptr);
		std::fwrite(_input.Data(), 1, _input.Size(), streams.input);
		std::rewind(streams.input);

		RunResult result;
		result.exitCode = RunRemote(static_cast<int>(arguments.Size()), arguments.Data(), streams);
		result.output = ReadAll(streams.output);
		result.error = ReadAll(streams.error);
		std::fclose(streams.input);
		return result;
	}

	// 테스트가 끝나면 지우는 스크립트 파일
	struct ScriptFile
	{
		std::filesystem::path path;
		String text;

		ScriptFile(const char* _test, StringView _content)
		{
			path = std::filesystem::temp_directory_path() / (std::string(MakeName(_test).CStr()) + ".jsonl");
			text = path.string().c_str();
			CHECK(FileSystem::MakeTextFile(text, _content));
		}
		~ScriptFile() { std::filesystem::remove(path); }
	};
}

TEST(Remote, Options)
{
	const RunResult help = Run({ "--help" });
	CHECK(help.exitCode == 0);
	CHECK(help.output.Contains("--name"));
	CHECK(help.error.IsEmpty());

	CHECK(Run({ "--fly" }).exitCode == 2);
	CHECK(Run({ "--fly" }).error == "unknown option \"--fly\". Use --help to see the options\n");
	CHECK(Run({ "--name" }).error == "--name needs a value. Use --help to see the options\n");
	CHECK(Run({ "--name", "a/b" }).exitCode == 2);
	CHECK(Run({ "a.jsonl", "b.jsonl" }).exitCode == 2);
	CHECK(Run({ "--mcp", "a.jsonl" }).exitCode == 2);

	const String name = MakeName("RemoteNobody");
	const RunResult nobody = Run({ "--name", name.CStr() });
	CHECK(nobody.exitCode == 1);
	CHECK(nobody.error.Contains("no program is listening as") && nobody.error.Contains("Allow Connections"));
	CHECK(nobody.output.IsEmpty());
}

TEST(Remote, Input)
{
	const String name = MakeName("RemoteInput");
	FakeEditor editor(name);
	const RunResult result = Run({ "--name", name.CStr() }, "{ \"do\": \"A\" }\n\n   \n{ \"do\": \"\xEA\xB0\x80\" }\r\n{ \"do\": \"C\" }");
	editor.Stop();
	CHECK(result.exitCode == 0);
	CHECK(result.error.IsEmpty());
	CHECK(result.output == "{\"ok\":true,\"result\":\"1\"}\n{\"ok\":true,\"result\":\"2\"}\n{\"ok\":true,\"result\":\"3\"}\n");
	CHECK(editor.commands.Size() == 3u);
	CHECK(editor.commands[1].Contains("\xEA\xB0\x80"));
}

TEST(Remote, Script)
{
	const String name = MakeName("RemoteScript");
	const ScriptFile good("RemoteGood", "\xEF\xBB\xBF{ \"do\": \"A\" }\r\n\r\n{ \"do\": \"B\" }\r\n");
	const ScriptFile failing("RemoteFailing", "{ \"do\": \"A\" }\n\n{ \"do\": \"Fail\" }\n{ \"do\": \"B\" }\n");
	const ScriptFile broken("RemoteBroken", "{ \"do\": \"A\" }\n{ \"do\": \n");
	const ScriptFile empty("RemoteEmpty", "");
	{
		FakeEditor editor(name);
		const RunResult result = Run({ good.text.CStr(), "--name", name.CStr() });
		editor.Stop();
		CHECK(result.exitCode == 0);
		CHECK(editor.commands.Size() == 2u);
	}
	{
		// 실패하면 뒤의 것은 보내지 않는다
		FakeEditor editor(name);
		const RunResult result = Run({ "--name", name.CStr(), failing.text.CStr() });
		editor.Stop();
		CHECK(result.exitCode == 3);
		CHECK(result.error == failing.text + ":3: it failed\n");
		CHECK(result.output.Contains("it failed"));
		CHECK(editor.commands.Size() == 2u);
	}
	{
		// 틀린 줄이 있으면 하나도 보내지 않는다
		FakeEditor editor(name);
		const RunResult result = Run({ "--name", name.CStr(), broken.text.CStr() });
		CHECK(Run({ "--name", name.CStr(), empty.text.CStr() }).exitCode == 0);
		editor.Stop();
		CHECK(result.exitCode == 3);
		CHECK(result.error.StartsWith(broken.text + ":2: "));
		CHECK(!result.error.Contains("(line"));
		CHECK(editor.commands.IsEmpty());
	}
	const RunResult missing = Run({ "--name", name.CStr(), "no-such-file.jsonl" });
	CHECK(missing.exitCode == 3);
	CHECK(missing.error == "no-such-file.jsonl: cannot read the file\n");
}

TEST(Remote, Disconnect)
{
	const String name = MakeName("RemoteDisconnect");
	{
		FakeEditor editor(name);
		const RunResult result = Run({ "--name", name.CStr() }, "{ \"do\": \"A\" }\n{ \"do\": \"Quit\" }\n{ \"do\": \"B\" }\n");
		editor.Stop();
		CHECK(result.exitCode == 1);
		CHECK(result.error == "line 2: the editor closed the connection\n");
		CHECK(editor.commands.Size() == 2u);
	}
	// 자리가 없으면 이유를 보내고 끊는다. 언제 끊겨도 이유를 받아야 한다
	FakeEditor editor(name, true);
	for (int i = 0; i < 50; i++)
	{
		const RunResult result = Run({ "--name", name.CStr() }, "{ \"do\": \"A\" }\n");
		CHECK(result.exitCode == 3);
		CHECK(result.error == "line 1: there are 4 connections already\n");
	}
}

TEST(Remote, Mcp)
{
	// 에디터가 없어도 시작하고, 입력이 닫히면 끝난다
	const RunResult result = Run({ "--mcp", "--name", "RemoteMcpNobody" },
		"{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{}}\r\n"
		"{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n"
		"{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}\n");
	CHECK(result.exitCode == 0);
	CHECK(result.error.IsEmpty());
	CHECK(result.output.StartsWith("{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":"));
	CHECK(result.output.Contains("\n{\"jsonrpc\":\"2.0\",\"id\":2,\"result\":"));
}
