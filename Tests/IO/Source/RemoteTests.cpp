#define _CRT_SECURE_NO_WARNINGS   // tmpfile
#include "DaydreamPCH.h"

#include <atomic>
#include <filesystem>
#include <thread>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
#else
	#include <unistd.h>
#endif

#include "Remote.h"
#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"
#include "Base/IO/LocalServer.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	String MakeName(const char* _test)
	{
#if defined(_WIN32)
		return String(_test) + "-" + ToString(static_cast<UInt32>(GetCurrentProcessId()));
#else
		return String(_test) + "-" + ToString(static_cast<UInt32>(getpid()));
#endif
	}

	// 에디터 대신 답하는 것. Fail은 실패하고, Quit은 답하지 않고 끊는다. 나머지는 성공한다
	class FakeEditor
	{
	public:
		explicit FakeEditor(const String& _name, bool _isFull = false) : isFull(_isFull)
		{
			String error;
			CHECK(server.Open(_name, error));
			thread = std::thread([this] { Run(); });
		}

		~FakeEditor() { Stop(); }

		void Stop()
		{
			isStopping = true;
			if (thread.joinable()) thread.join();
		}

		Array<String> commands;   // 받은 줄. Stop한 뒤에 본다
	private:
		void Run()
		{
			LocalConnection connection;
			while (!isStopping)
			{
				if (!connection.IsOpen() && server.Accept(connection) && isFull)
				{
					connection.WriteLine(R"({"ok":false,"error":"there are 4 connections already"})");
					connection.Close();
				}
				connection.Update();
				String line;
				while (connection.ReadLine(line)) Answer(connection, line);
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
		}

		void Answer(LocalConnection& _connection, const String& _line)
		{
			commands.Add(_line);
			if (_line.Contains("Fail")) _connection.WriteLine(R"({"ok":false,"error":"it failed"})");
			else if (_line.Contains("Quit")) _connection.Close();
			else _connection.WriteLine(R"({"ok":true,"result":")" + ToString(commands.Size()) + "\"}");
		}

		LocalServer server;
		bool isFull;
		std::atomic<bool> isStopping = false;
		std::thread thread;
	};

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
