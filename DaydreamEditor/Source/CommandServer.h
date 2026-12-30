#pragma once

#include "Base/IO/LocalServer.h"
#include "CommandRunner.h"

namespace Daydream
{
	class Workspace;

	// 켜져 있는 에디터에 다른 프로그램이 보낸 명령을 실행한다. 스크립트의 한 줄을 보내면 결과를 한 줄로 답한다.
	//
	//	{ "do": "CreateEntity", "name": "Box", "as": "box" }
	//	{"ok":true,"frame":512,"result":{"entity":"5f0c1d9ab37e4821"}}
	//
	// "as"로 붙인 이름은 연결마다 따로고, 끊으면 없어진다. 실패해도 연결은 그대로다. GUI를 모르므로 Tests/IO에서 테스트한다
	class CommandServer
	{
	public:
		static constexpr UInt32 MaxConnections = 4;

		// 지금 사람이 하고 있는 일. 읽기만 하는 명령은 이것과 상관없이 실행한다
		struct PersonState
		{
			bool isHolding = false;   // 무언가를 끌거나 카메라를 움직인다. 놓을 때까지 명령이 기다린다
			String question;          // 사람의 답을 기다리는 창의 제목. 비어 있지 않으면 명령이 실패한다. 언제 답할지 알 수 없다
		};

		// 둘 다 이것보다 오래 살아야 한다
		CommandServer(const EditorCommandList& _commands, Workspace& _workspace) : commands(_commands), workspace(_workspace) {}

		bool Open(StringView _name, String& _outError);   // LocalServer의 이름
		void Close();   // 연결을 모두 끊는다. 명령 안에서 부르면 안 된다
		bool IsOpen() const { return server.IsOpen(); }
		UInt32 GetConnectionCount() const { return static_cast<UInt32>(clients.Size()); }

		// 프레임마다 화면을 그리기 전에 부른다
		void Update(UInt32 _frame, const PersonState& _person);
	private:
		struct Client
		{
			LocalConnection connection;
			CommandRunner runner{ true };
			CommandStep step;
			bool hasStep = false;   // step이 아직 끝나지 않았다
			bool isStarted = false; // step을 부르기 시작했다
		};

		void AcceptClients();
		void UpdateClient(Client& _client, UInt32 _frame, const PersonState& _person);
		bool ReadStep(Client& _client);   // 실행할 것이 없으면 false
		static void Answer(LocalConnection& _connection, const DataValue& _result);
		static void AnswerError(LocalConnection& _connection, const String& _error);

		const EditorCommandList& commands;
		Workspace& workspace;
		LocalServer server;
		Array<UniquePtr<Client>> clients;
	};
}
