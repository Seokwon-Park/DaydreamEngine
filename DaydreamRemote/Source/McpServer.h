#pragma once

#include "Base/Data/DataValue.h"

namespace Daydream
{
	// 터미널을 쓰지 못하는 AI 앱에 에디터의 명령을 내놓는다. MCP(Model Context Protocol)의 서버이고, 규격은 modelcontextprotocol.io에 있다.
	// 2026-07-28부터는 요청마다 버전이 적혀 오고, 그 전에는 initialize로 한 번 정한다. 둘 다 받는다.
	//
	// 명령마다 도구를 만들지 않는다. 도구 설명은 대화 내내 AI의 입력에 들어가므로 명령의 목록은 필요할 때 한 번 읽게 한다
	class McpServer
	{
	public:
		explicit McpServer(String _editorName) : editorName(Move(_editorName)) {}

		// 앱이 보낸 한 줄에 답한다. 답이 필요 없는 줄이면 false
		bool Answer(StringView _line, String& _outAnswer);
	private:
		// 요청이 잘못된 것. 명령이 실패한 것은 AI가 읽도록 결과에 넣는다
		struct Error
		{
			Int32 code = 0;
			String message;
			DataValue data = {};
		};

		bool Run(const String& _method, const DataValue& _params, DataValue& _outResult, Error& _outError);
		bool CallTool(const DataValue& _params, DataValue& _outResult, Error& _outError);

		// 도구. AI가 읽을 것을 _outContent에 넣는다. 실패했으면 이유도 넣고 false.
		// 부를 때마다 에디터에 새로 연결한다. 에디터를 나중에 켜거나 다시 켜도 되고, as로 붙인 이름이 다음으로 넘어가지 않는다
		bool ListCommands(DataValue& _outContent);
		bool RunCommands(const DataValue& _commands, DataValue& _outContent);

		String editorName;
		bool isInitialized = false;   // 옛 방식으로 시작했다
	};
}
