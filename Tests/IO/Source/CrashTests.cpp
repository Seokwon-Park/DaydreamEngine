// 일부러 죽는 프로그램을 띄워서, 창 앞에서 멈추지 않고 이유와 종료 코드를 남기는지 본다. Windows에서만 빌드한다.
//   CrashTests          모두 시험한다
//   CrashTests <이름>   그 방법으로 죽는다
#include "DaydreamPCH.h"
#include "Daydream/Core/CrashHandler.h"

#include <Windows.h>

#include <cassert>
#include <crtdbg.h>
#include <stdexcept>
#include <string>

namespace
{
	int Overflow(volatile int* _value)
	{
		volatile int local[256] = {};
		local[0] = *_value;
		return Overflow(local) + local[0];
	}

	void PrintNothing()
	{
		const char* volatile format = nullptr;
		std::printf(format);
	}

	struct Case
	{
		const char* name;
		const char* expected;   // 표준 오류에 있어야 하는 글자
		void (*crash)();
	};

	const Case cases[] =
	{
		{ "breakpoint", "breakpoint, usually a failed assertion (0x80000003) at CrashTests.exe+0x", [] { __debugbreak(); } },
		{ "access", "access violation (0xC0000005) at CrashTests.exe+0x", [] { int* volatile address = nullptr; *address = 1; } },
		{ "exception", "uncaught C++ exception (0xE06D7363)", [] { throw std::runtime_error("test"); } },
		{ "noexcept", "abort() was called", []() noexcept { throw std::runtime_error("test"); } },
		{ "abort", "abort() was called", [] { std::abort(); } },
		{ "stack", "stack overflow (0xC00000FD)", [] { volatile int value = 1; Overflow(&value); } },
#if defined(_DEBUG)
		{ "parameter", "format != nullptr", PrintNothing },   // CRT가 먼저 assert로 알린다
		{ "assert", "Assertion failed: 1 == 2", [] { assert(1 == 2); } },
		{ "crtassert", "3 == 4", [] { _ASSERTE(3 == 4); } },
#else
		{ "parameter", "invalid argument", PrintNothing },
#endif
	};

	// 끝날 때까지 기다린다. 10초 안에 끝나지 않으면 창 앞에서 멈춘 것이다
	bool Run(const char* _name, DWORD& _outExitCode, std::string& _outError)
	{
		SECURITY_ATTRIBUTES inherited = { sizeof(inherited), nullptr, TRUE };
		HANDLE read = nullptr, write = nullptr;
		if (!CreatePipe(&read, &write, &inherited, 0)) return false;
		SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);

		char path[MAX_PATH];
		GetModuleFileNameA(nullptr, path, MAX_PATH);
		std::string command = "\"" + std::string(path) + "\" " + _name;
		STARTUPINFOA startup = { sizeof(startup) };
		startup.dwFlags = STARTF_USESTDHANDLES;
		startup.hStdOutput = write;
		startup.hStdError = write;
		PROCESS_INFORMATION process = {};
		const bool isStarted = CreateProcessA(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process);
		CloseHandle(write);
		if (!isStarted) return false;

		const bool isDone = WaitForSingleObject(process.hProcess, 10000) == WAIT_OBJECT_0;
		if (!isDone) TerminateProcess(process.hProcess, 1);
		char buffer[1024];
		for (DWORD count = 0; ReadFile(read, buffer, sizeof(buffer), &count, nullptr) && count > 0;) _outError.append(buffer, count);
		GetExitCodeProcess(process.hProcess, &_outExitCode);
		CloseHandle(process.hProcess);
		CloseHandle(process.hThread);
		CloseHandle(read);
		return isDone;
	}
}

int main(int argc, char** argv)
{
	if (argc > 1)
	{
		Daydream::ExitOnCrash();
		for (const Case& test : cases)
		{
			if (std::strcmp(test.name, argv[1]) == 0) test.crash();
		}
		return 0;
	}

	int failedCount = 0;
	for (const Case& test : cases)
	{
		DWORD exitCode = 0;
		std::string error;
		const bool isOk = Run(test.name, exitCode, error) && exitCode == Daydream::CrashExitCode && error.find(test.expected) != std::string::npos;
		std::printf("[ %s ] %s\n", isOk ? "OK" : "FAIL", test.name);
		if (isOk) continue;
		std::printf("    exit code 0x%08lX, %s\n", exitCode, error.c_str());
		failedCount++;
	}
	return failedCount == 0 ? 0 : 1;
}
