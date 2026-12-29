#pragma once

#include "Base/IO/LocalConnection.h"

namespace Daydream
{
	// 이름을 하나 열고 다른 프로그램의 연결을 받는다. 같은 사용자의 프로그램만 연결할 수 있다.
	//
	//	LocalServer server;
	//	server.Open("DaydreamEditor", error);
	//	...
	//	LocalConnection connection;
	//	if (server.Accept(connection)) ...   // 프레임마다
	class LocalServer
	{
	public:
		LocalServer();
		~LocalServer();
		LocalServer(const LocalServer&) = delete;
		LocalServer& operator=(const LocalServer&) = delete;

		// 다른 프로그램이 같은 이름을 쓰고 있으면 실패한다. 전에 받은 연결을 모두 닫은 뒤에 다시 열 수 있다
		bool Open(StringView _name, String& _outError);
		void Close();   // 이미 받은 연결은 그대로다
		bool IsOpen() const;

		// 기다리는 프로그램이 없으면 바로 false를 돌려준다
		bool Accept(LocalConnection& _outConnection);

	private:
		struct Listener;   // OS가 준 것
		UniquePtr<Listener> listener;
	};
}
