#pragma once

#include <cstdio>

#include "ConsoleMode.h"
#include "Logger.h"

namespace Daydream
{
	// [14:02:31.118] Renderer Warn  메시지
	// 콘솔에는 레벨에 맞는 색을 입히고, 파일이나 파이프로 나갈 때는 색을 뺀다
	class ConsoleLogSink : public LogSink
	{
	public:
		explicit ConsoleLogSink(std::FILE* _stream);

		virtual void Write(const LogRecord& _record) override;
	private:
		std::FILE* stream;
		ConsoleMode mode;

		DreamTL::String line; // 메모리를 다시 쓰려고 남겨 둔다
	};
}
