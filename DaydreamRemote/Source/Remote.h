#pragma once

#include <cstdio>

namespace Daydream
{
	// 테스트에서는 파일로 바꾼다
	struct RemoteStreams
	{
		std::FILE* input = stdin;
		std::FILE* output = stdout;   // 에디터의 답
		std::FILE* error = stderr;    // 멈춘 이유
	};

	// DaydreamRemote가 하는 일 전부. 종료 코드를 돌려준다. _arguments[0]은 프로그램의 이름이다
	int RunRemote(int _count, const char* const* _arguments, const RemoteStreams& _streams);
}
