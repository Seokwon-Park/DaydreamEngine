#include "DaydreamPCH.h"

#include <chrono>
#include <thread>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
	#include <sddl.h>
#else
	#include <sys/wait.h>
	#include <unistd.h>
#endif

#include "Base/IO/LocalConnection.h"
#include "Base/IO/LocalServer.h"
#include "Base/Threading/Thread.h"
#include "TestFramework.h"

using namespace Daydream;

namespace
{
	// 테스트를 동시에 돌려도 겹치지 않는 이름
	String GetName(const char* _test)
	{
#if defined(_WIN32)
		const UInt32 process = GetCurrentProcessId();
#else
		const UInt32 process = static_cast<UInt32>(getpid());
#endif
		return String(_test) + "-" + ToString(process);
	}

	// 다 도착할 때까지 5초 동안 기다린다. _other는 같은 스레드에 있는 상대
	bool Read(LocalConnection& _connection, String& _outLine, LocalConnection* _other = nullptr)
	{
		const auto endTime = std::chrono::steady_clock::now() + std::chrono::seconds(5);
		while (!_connection.ReadLine(_outLine))
		{
			if (!_connection.IsOpen() || std::chrono::steady_clock::now() > endTime) return false;
			if (_other != nullptr) _other->Update();
			_connection.Wait(_other != nullptr ? 1 : 100);
			_connection.Update();
		}
		return true;
	}

	String ReadOrNone(LocalConnection& _connection, LocalConnection* _other = nullptr)
	{
		String line;
		return Read(_connection, line, _other) ? line : String("(none)");
	}

	bool WaitForClose(LocalConnection& _connection)
	{
		for (UInt32 i = 0; i < 100 && _connection.IsOpen(); i++)
		{
			_connection.Wait(50);
			_connection.Update();
		}
		return !_connection.IsOpen();
	}

	bool Accept(LocalServer& _server, LocalConnection& _connection)
	{
		for (UInt32 i = 0; i < 5000; i++)
		{
			if (_server.Accept(_connection)) return true;
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return false;
	}

	struct Pair
	{
		LocalServer server;
		LocalConnection client;
		LocalConnection accepted;

		explicit Pair(const char* _test)
		{
			String error;
			const bool isReady = server.Open(GetName(_test), error) && client.Connect(GetName(_test), error) && Accept(server, accepted);
			CHECK(isReady);
			if (!isReady) std::printf("    %s\n", error.CStr());
		}
	};
}

TEST(LocalConnection, Names)
{
	String error;
	CHECK(LocalConnection::CheckName("Daydream-Editor_2", error));
	for (const char* name : { "", "a b", "../a", "a/b", "a\\b", "a.b", "\xEA\xB0\x80", "123456789012345678901234567890123" })
	{
		LocalServer server;
		LocalConnection client;
		error = "";
		CHECK(!server.Open(name, error));
		CHECK(!error.IsEmpty());
		error = "";
		CHECK(!client.Connect(name, error));
		CHECK(!error.IsEmpty());
		CHECK(!server.IsOpen() && !client.IsOpen());
	}
}

TEST(LocalConnection, NobodyListens)
{
	const String name = GetName("Nobody");
	LocalConnection client;
	String error;
	CHECK(!client.Connect(name, error));
	CHECK(error == "no program is listening as " + name);
	CHECK(!client.WriteLine("a"));
	client.Update();
	client.Wait(1000);   // 바로 돌아온다

	LocalServer server;
	LocalConnection accepted;
	CHECK(!server.Accept(accepted));
	CHECK(server.Open(name, error));
	CHECK(!server.Accept(accepted));   // 아무도 없으면 기다리지 않는다
	server.Close();
	CHECK(!client.Connect(name, error));
}

TEST(LocalConnection, Lines)
{
	Pair pair("Lines");
	String line;
	CHECK(!pair.accepted.ReadLine(line));

	CHECK(pair.client.WriteLine("{ \"do\": \"GetScene\" }"));
	CHECK(pair.client.WriteLine(""));
	CHECK(pair.client.WriteLine("\xEC\x83\x81\xEC\x9E\x90"));
	CHECK(pair.client.WriteLine("windows\r"));
	CHECK(ReadOrNone(pair.accepted) == "{ \"do\": \"GetScene\" }");
	CHECK(ReadOrNone(pair.accepted) == "");
	CHECK(ReadOrNone(pair.accepted) == "\xEC\x83\x81\xEC\x9E\x90");
	CHECK(ReadOrNone(pair.accepted) == "windows");
	pair.accepted.Update();
	CHECK(!pair.accepted.ReadLine(line));

	CHECK(pair.accepted.WriteLine("answer"));
	CHECK(ReadOrNone(pair.client) == "answer");
	CHECK(pair.client.IsOpen() && pair.accepted.IsOpen());

	// 짧은 줄이 많이 쌓인 것
	UInt32 wrongCount = 0;
	for (UInt32 i = 0; i < 20000; i++) CHECK(pair.client.WriteLine("line " + ToString(i)));
	for (UInt32 i = 0; i < 20000; i++) wrongCount += ReadOrNone(pair.accepted, &pair.client) != "line " + ToString(i);
	CHECK(wrongCount == 0u);
	pair.client.Update();
	CHECK(!pair.client.IsSending());
}

TEST(LocalConnection, LongLines)
{
	Pair pair("LongLines");
	String longLine;
	longLine.Resize(LocalConnection::MaxLineSize);
	for (UInt32 i = 0; i < longLine.Size(); i++) longLine[i] = static_cast<char>('a' + i % 23);

	CHECK(pair.client.WriteLine(longLine));
	CHECK(pair.client.IsSending());   // 상대가 아직 받지 않았다
	CHECK(pair.client.WriteLine("next"));
	CHECK(ReadOrNone(pair.accepted, &pair.client) == longLine);
	CHECK(ReadOrNone(pair.accepted, &pair.client) == "next");
	pair.client.Update();
	CHECK(!pair.client.IsSending());

	longLine += 'a';
	CHECK(!pair.client.WriteLine(longLine));
	CHECK(pair.client.IsOpen());
	CHECK(pair.client.WriteLine("short"));
	CHECK(ReadOrNone(pair.accepted) == "short");
}

TEST(LocalConnection, Disconnect)
{
	const String name = GetName("Disconnect");
	LocalServer server;
	LocalConnection accepted;
	String error;
	REQUIRE(server.Open(name, error));
	{
		// 받기 전에 보내고 끊어도 받을 수 있다
		LocalConnection client;
		CHECK(client.Connect(name, error));
		CHECK(client.WriteLine("first"));
		CHECK(client.WriteLine("last"));
	}
	REQUIRE(Accept(server, accepted));
	CHECK(ReadOrNone(accepted) == "first");
	CHECK(ReadOrNone(accepted) == "last");
	CHECK(WaitForClose(accepted));
	String line;
	CHECK(!accepted.ReadLine(line));
	CHECK(!accepted.WriteLine("nobody"));

	// 받는 쪽이 답하고 끊는다. 다시 연결할 수 있다
	LocalConnection client;
	CHECK(client.Connect(name, error));
	REQUIRE(Accept(server, accepted));
	CHECK(accepted.WriteLine("bye"));
	accepted.Close();
	client.WriteLine("too late");   // 끊긴 것을 아직 모를 수 있다. 죽지만 않으면 된다
	client.Update();
	CHECK(ReadOrNone(client) == "bye");
	CHECK(WaitForClose(client));

	// 큰 것을 보내는 도중에 끊긴다
	CHECK(client.Connect(name, error));
	REQUIRE(Accept(server, accepted));
	String longLine;
	longLine.Resize(4 * 1024 * 1024, 'x');
	CHECK(client.WriteLine(longLine));
	CHECK(client.IsSending());
	accepted.Update();
	client.Close();
	CHECK(WaitForClose(accepted));
	CHECK(!accepted.ReadLine(line));   // 끝까지 오지 않은 줄

	CHECK(client.Connect(name, error));
	REQUIRE(Accept(server, accepted));
	CHECK(client.WriteLine(longLine));
	accepted.Close();
	CHECK(WaitForClose(client));
	CHECK(!client.IsSending());
}

TEST(LocalConnection, SeveralClients)
{
	const String name = GetName("Several");
	LocalServer server;
	LocalConnection clients[4];
	LocalConnection accepted[4];
	String error;
	REQUIRE(server.Open(name, error));
	for (UInt32 i = 0; i < 4; i++)
	{
		CHECK(clients[i].Connect(name, error));
		REQUIRE(Accept(server, accepted[i]));
	}
	for (UInt32 i = 0; i < 4; i++) CHECK(clients[i].WriteLine("from " + ToString(i)));
	for (UInt32 i = 4; i-- > 0;)
	{
		const String line = ReadOrNone(accepted[i]);
		CHECK(line == "from " + ToString(i));
		CHECK(accepted[i].WriteLine("to " + line));
	}
	for (UInt32 i = 0; i < 4; i++) CHECK(ReadOrNone(clients[i]) == "to from " + ToString(i));

	server.Close();   // 받은 연결은 남는다
	CHECK(clients[2].WriteLine("still here"));
	CHECK(ReadOrNone(accepted[2]) == "still here");
}

TEST(LocalConnection, SameName)
{
	const String name = GetName("SameName");
	LocalServer first;
	LocalServer second;
	String error;
	REQUIRE(first.Open(name, error));
	CHECK(!second.Open(name, error));
	CHECK(error == "another program is listening as " + name + " already");
	CHECK(!second.IsOpen());

	// 실패한 쪽이 먼저 연 것을 망가뜨리지 않는다. 연 쪽을 확인하려고 연결했다가 끊은 것이 먼저 올 수 있다
	LocalConnection client;
	CHECK(client.Connect(name, error));
	CHECK(client.WriteLine("hello"));
	String line;
	for (UInt32 i = 0; i < 3 && line.IsEmpty(); i++)
	{
		LocalConnection accepted;
		if (Accept(first, accepted)) Read(accepted, line);
	}
	CHECK(line == "hello");

	client.Close();
	first.Close();
	CHECK(second.Open(name, error));
}

// 다른 스레드에서 묻고 답한다. DaydreamRemote가 쓰는 방식이다
TEST(LocalConnection, AskAndAnswer)
{
	const String name = GetName("Ask");
	LocalServer server;
	String error;
	REQUIRE(server.Open(name, error));

	constexpr UInt32 Count = 3000;
	UInt32 answeredCount = 0;
	Thread thread;
	thread.Start("Client", [&name, &answeredCount]
		{
			LocalConnection client;
			String clientError;
			if (!client.Connect(name, clientError)) return;
			for (UInt32 i = 0; i < Count; i++)
			{
				if (!client.WriteLine(ToString(i)) || ReadOrNone(client) != "answer " + ToString(i)) return;
				answeredCount++;
			}
		});

	LocalConnection accepted;
	CHECK(Accept(server, accepted));
	String line;
	while (Read(accepted, line)) accepted.WriteLine("answer " + line);
	accepted.Close();
	thread.Join();
	CHECK(answeredCount == Count);
}

#if defined(_WIN32)
namespace
{
	HANDLE ConnectRaw(const String& _name)
	{
		return CreateFileA(("\\\\.\\pipe\\" + _name).CStr(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	}
}

// 줄이 나뉘어 도착하는 것과 끝나지 않는 줄. 다른 언어로 만든 프로그램이 보낼 수 있다
TEST(LocalConnection, RawBytes)
{
	const String name = GetName("Raw");
	LocalServer server;
	LocalConnection accepted;
	String error;
	REQUIRE(server.Open(name, error));
	const HANDLE pipe = ConnectRaw(name);
	REQUIRE(pipe != INVALID_HANDLE_VALUE);
	REQUIRE(Accept(server, accepted));

	DWORD size = 0;
	String line;
	WriteFile(pipe, "{ \"a", 4, &size, nullptr);
	for (UInt32 i = 0; i < 5; i++)
	{
		accepted.Wait(10);
		accepted.Update();
		CHECK(!accepted.ReadLine(line));
	}
	WriteFile(pipe, "\": 1 }\r\nb", 10, &size, nullptr);
	CHECK(ReadOrNone(accepted) == "{ \"a\": 1 }");
	CHECK(!accepted.ReadLine(line));

	Thread thread;
	thread.Start("Endless", [pipe]
		{
			char bytes[4096];
			memset(bytes, 'x', sizeof(bytes));
			DWORD written = 0;
			while (WriteFile(pipe, bytes, sizeof(bytes), &written, nullptr)) {}   // 상대가 끊을 때까지
		});
	CHECK(!Read(accepted, line));
	CHECK(!accepted.IsOpen());
	thread.Join();
	CloseHandle(pipe);
}

TEST(LocalConnection, OnlyThisUser)
{
	const String name = GetName("User");
	LocalServer server;
	String error;
	REQUIRE(server.Open(name, error));
	const HANDLE pipe = ConnectRaw(name);
	REQUIRE(pipe != INVALID_HANDLE_VALUE);

	BYTE descriptor[1024];
	DWORD size = 0;
	char* text = nullptr;
	CHECK(GetKernelObjectSecurity(pipe, DACL_SECURITY_INFORMATION, descriptor, sizeof(descriptor), &size));
	CHECK(ConvertSecurityDescriptorToStringSecurityDescriptorA(descriptor, SDDL_REVISION_1, DACL_SECURITY_INFORMATION, &text, nullptr));
	const StringView access = text;
	CHECK(access.StartsWith("D:P(A;;"));                                       // 물려받은 권한이 없다
	CHECK(access.Find("(") == access.FindLast("("));                           // 한 사람뿐이다
	for (const char* group : { ";WD)", ";AN)", ";BA)", ";AU)", ";BU)" }) CHECK(!access.Contains(group));   // 모두, 익명, 관리자, 로그인한 사용자
	LocalFree(text);
	CloseHandle(pipe);
}
#else
// 프로그램이 죽으면 소켓 파일이 남는다. 다음에 켤 때 지우고 연다
TEST(LocalConnection, AfterCrash)
{
	const String name = GetName("Crash");
	const pid_t child = fork();
	if (child == 0)
	{
		LocalServer server;
		String error;
		_exit(server.Open(name, error) ? 0 : 1);   // 소멸자를 부르지 않는다
	}
	int status = -1;
	waitpid(child, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

	LocalConnection client;
	LocalServer server;
	LocalConnection accepted;
	String error;
	CHECK(!client.Connect(name, error));
	CHECK(error == "no program is listening as " + name);
	CHECK(server.Open(name, error));
	CHECK(client.Connect(name, error));
	CHECK(Accept(server, accepted));
}
#endif
