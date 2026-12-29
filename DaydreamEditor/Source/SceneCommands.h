#pragma once

namespace Daydream
{
	class EditorCommandList;
	class Workspace;

	// 씬을 읽고 고치는 명령을 목록에 넣는다. 고치는 일은 Commands.h의 함수가 한다. _workspace는 목록보다 오래 살아야 한다
	void AddSceneCommands(EditorCommandList& _commands, Workspace& _workspace);
}
