#pragma once

#include "Base/IO/LocalConnection.h"

namespace Daydream
{
	// 켜져 있는 에디터에 명령을 보내고 답을 기다린다. 에디터에서는 CommandServer가 받는다
	class RemoteEditor
	{
	public:
		static constexpr StringView DefaultName = "DaydreamEditor";   // 메뉴에서 켠 에디터의 이름

		bool Connect(StringView _name, String& _outError);

		// 스크립트의 한 줄을 보내고 답 한 줄을 받을 때까지 멈춘다. 사람이 무언가를 끌고 있으면 놓을 때까지 기다린다.
		// 답을 받지 못했으면 false. 명령이 실패했는지는 답에 적혀 있다
		bool Send(StringView _command, String& _outAnswer, String& _outError);
	private:
		LocalConnection connection;
	};
}
