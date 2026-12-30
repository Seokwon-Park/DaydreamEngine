#include "DaydreamPCH.h"
#include "Daydream/Core/CrashHandler.h"

#if defined(_WIN32)

#include <Windows.h>

#include <crtdbg.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Daydream
{
	namespace
	{
		// 힙이나 로그를 잠근 채 죽었을 수 있다. 메모리를 할당하지 않고 로그도 거치지 않는다
		[[noreturn]] void ExitWith(const char* _reason)
		{
			char text[512];
			std::snprintf(text, sizeof(text), "The program crashed: %s\n", _reason);
			DWORD written = 0;
			WriteFile(GetStdHandle(STD_ERROR_HANDLE), text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
			TerminateProcess(GetCurrentProcess(), CrashExitCode);
			std::_Exit(CrashExitCode);   // 여기까지 오지 않는다
		}

		const char* GetExceptionName(DWORD _code)
		{
			switch (_code)
			{
			case EXCEPTION_ACCESS_VIOLATION:   return "access violation";
			case EXCEPTION_BREAKPOINT:         return "breakpoint, usually a failed assertion";
			case EXCEPTION_ILLEGAL_INSTRUCTION:return "illegal instruction";
			case EXCEPTION_INT_DIVIDE_BY_ZERO: return "division by zero";
			case EXCEPTION_STACK_OVERFLOW:     return "stack overflow";
			case 0xE06D7363:                   return "uncaught C++ exception";   // MSVC가 throw에 쓰는 번호
			default:                           return "exception";
			}
		}

		LONG WINAPI OnException(EXCEPTION_POINTERS* _info)
		{
			const EXCEPTION_RECORD& record = *_info->ExceptionRecord;

			// 실행할 때마다 달라지는 주소 대신 파일 안의 위치를 쓴다. 디버그 정보로 줄을 찾을 수 있다
			HMODULE module = nullptr;
			char path[MAX_PATH] = "?";
			if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<const char*>(record.ExceptionAddress), &module))
			{
				GetModuleFileNameA(module, path, MAX_PATH);
			}
			const char* fileName = std::strrchr(path, '\\');
			char reason[400];
			std::snprintf(reason, sizeof(reason), "%s (0x%08lX) at %s+0x%llX", GetExceptionName(record.ExceptionCode), record.ExceptionCode,
				fileName != nullptr ? fileName + 1 : path,
				static_cast<unsigned long long>(static_cast<const char*>(record.ExceptionAddress) - reinterpret_cast<const char*>(module)));
			ExitWith(reason);
		}

		void OnAbort(int)
		{
			ExitWith("abort() was called");
		}

		void OnInvalidParameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t)
		{
			ExitWith("a C library function got an invalid argument");
		}

#if defined(_DEBUG)
		int OnDebugReport(int _type, char* _message, int*)
		{
			if (_type == _CRT_WARN) return FALSE;   // 메모리 누수 보고. 하던 대로 둔다
			ExitWith(_message);
		}
#endif
	}

	void ExitOnCrash()
	{
		SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
		// 스택이 넘쳐서 죽을 때 OnException이 쓸 스택. 기본으로 남는 양은 모자랄 수 있다. 부른 스레드에만 적용된다
		ULONG stackSize = 64 * 1024;
		SetThreadStackGuarantee(&stackSize);
		SetUnhandledExceptionFilter(OnException);
		_set_invalid_parameter_handler(OnInvalidParameter);

		_set_error_mode(_OUT_TO_STDERR);           // assert의 창
		_set_abort_behavior(0, _WRITE_ABORT_MSG);  // abort의 창
		std::signal(SIGABRT, OnAbort);
#if defined(_DEBUG)
		_CrtSetReportHook(OnDebugReport);
#endif
	}
}

#endif
