#define _CRT_SECURE_NO_WARNINGS   // tmpfile
#include "DaydreamPCH.h"

#include "Daydream/Core/ConsoleMode.h"
#include "TestFramework.h"

using namespace Daydream;

// 콘솔로 나가는 경우는 실행하는 곳마다 달라서 눈으로 본다
TEST(ConsoleMode, FileHasNoColor)
{
	std::FILE* file = std::tmpfile();
	REQUIRE(file != nullptr);
	{
		const ConsoleMode mode(file);
		CHECK(!mode.HasColor());
	}
	std::fclose(file);
}
