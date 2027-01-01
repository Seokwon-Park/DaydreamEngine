#include "DaydreamPCH.h"

#if defined(_WIN32)

#ifndef NOMINMAX
	#define NOMINMAX
#endif
#include <Windows.h>
#include <io.h>

#include "Daydream/Core/ConsoleMode.h"

namespace Daydream
{
	ConsoleMode::ConsoleMode(std::FILE* _stream)
	{
		// 콘솔이 아니면 GetConsoleMode가 실패한다
		const HANDLE handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(_stream)));
		DWORD mode = 0;
		if (!GetConsoleMode(handle, &mode)) return;

		console = handle;
		oldMode = mode;
		oldCodePage = GetConsoleOutputCP();

		// 엔진 문자열은 UTF-8이라서 콘솔의 기본 코드 페이지로는 한글이 깨진다
		SetConsoleOutputCP(CP_UTF8);
		hasColor = SetConsoleMode(handle, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
	}

	ConsoleMode::~ConsoleMode()
	{
		if (console == nullptr) return;

		SetConsoleMode(console, oldMode);
		SetConsoleOutputCP(oldCodePage);
	}
}

#endif
