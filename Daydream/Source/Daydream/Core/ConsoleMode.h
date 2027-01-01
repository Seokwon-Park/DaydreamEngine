#pragma once

#include <cstdio>

namespace Daydream
{
	// 콘솔이 UTF-8과 색을 보이게 하고, 사라질 때 원래대로 되돌린다. 터미널에서 실행했으면 엔진이 끝난 뒤에도 콘솔이 남는다.
	// 파일이나 파이프로 나가는 스트림이면 아무것도 바꾸지 않는다
	class ConsoleMode
	{
	public:
		explicit ConsoleMode(std::FILE* _stream);
		~ConsoleMode();

		ConsoleMode(const ConsoleMode&) = delete;
		ConsoleMode& operator=(const ConsoleMode&) = delete;

		bool HasColor() const { return hasColor; }   // 색을 바꾸는 글자(\x1b[...m)를 써도 된다
	private:
		// 되돌릴 값. Windows에서만 쓴다
		[[maybe_unused]] void* console = nullptr;   // 콘솔로 나가지 않으면 nullptr
		[[maybe_unused]] unsigned long oldMode = 0;
		[[maybe_unused]] unsigned int oldCodePage = 0;

		bool hasColor = false;
	};
}
