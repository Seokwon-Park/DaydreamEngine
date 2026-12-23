#pragma once

#include <cstdio>

#include "Logger.h"

namespace Daydream
{
	// [14:02:31.118] Renderer Warn  메시지
	// 콘솔에는 레벨에 맞는 색을 입히고, 파일이나 파이프로 나갈 때는 색을 뺀다
	class ConsoleLogSink : public LogSink
	{
	public:
		explicit ConsoleLogSink(std::FILE* _stream);
		virtual ~ConsoleLogSink() override;

		virtual void Write(const LogRecord& _record) override;
	private:
		std::FILE* stream;
		void* console = nullptr; // 콘솔로 나가지 않으면 nullptr
		unsigned long oldMode = 0;
		unsigned int oldCodePage = 0;
		bool useColor = false;

		DreamSTL::String line; // 메모리를 다시 쓰려고 남겨 둔다
	};
}
