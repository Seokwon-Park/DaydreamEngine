#include "DaydreamPCH.h"

#if !defined(_WIN32)

#include <stdio.h>
#include <unistd.h>

#include "Daydream/Core/ConsoleMode.h"

namespace Daydream
{
	// macOS와 Linux의 터미널은 처음부터 UTF-8과 색을 보이므로 바꾸고 되돌릴 것이 없다
	ConsoleMode::ConsoleMode(std::FILE* _stream)
		: hasColor(isatty(fileno(_stream)) != 0)
	{
	}

	ConsoleMode::~ConsoleMode()
	{
	}
}

#endif
