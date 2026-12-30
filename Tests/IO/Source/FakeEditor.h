#pragma once

#include <atomic>
#include <filesystem>
#include <thread>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
#else
	#include <unistd.h>
#endif

#include "Base/Container/Array.h"
#include "Base/IO/LocalServer.h"
#include "TestFramework.h"

using namespace Daydream;

inline String MakeName(const char* _test)
{
#if defined(_WIN32)
	return String(_test) + "-" + ToString(static_cast<UInt32>(GetCurrentProcessId()));
#else
	return String(_test) + "-" + ToString(static_cast<UInt32>(getpid()));
#endif
}

// 에디터 대신 답하는 것. Fail이 들어 있으면 실패하고, Quit은 답하지 않고 끊는다. Capture는 picture를 돌려주고, 나머지는 받은 순서를 돌려준다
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
	String picture;           // JSON에 그대로 넣는다. 명령을 보내기 전에 정한다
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
		else if (_line.Contains("Capture")) _connection.WriteLine(R"({"ok":true,"result":{"path":")" + picture + "\"}}");
		else _connection.WriteLine(R"({"ok":true,"result":")" + ToString(commands.Size()) + "\"}");
	}

	LocalServer server;
	bool isFull;
	std::atomic<bool> isStopping = false;
	std::thread thread;
};
