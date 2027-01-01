#include "DaydreamPCH.h"
#include "CommandServer.h"

#include "Workspace.h"
#include "Base/Data/Json.h"

namespace Daydream
{
	bool CommandServer::Open(StringView _name, String& _outError)
	{
		Close();
		if (!server.Open(_name, _outError)) return false;
		DAYDREAM_INFO("[Connection] Other programs can connect as {}", _name);
		return true;
	}

	void CommandServer::Close()
	{
		if (IsOpen()) DAYDREAM_INFO("[Connection] Closed");
		clients.Clear();
		server.Close();
	}

	void CommandServer::Update(UInt32 _frame, const PersonState& _person)
	{
		if (!IsOpen()) return;

		AcceptClients();
		for (UInt32 i = 0; i < clients.Size(); i++)
		{
			Client& client = *clients[i];
			UpdateClient(client, _frame, _person);
			// 보내고 바로 끊었어도 이미 받은 명령은 끝까지 한다
			if (client.connection.IsOpen() || client.hasStep) continue;

			DAYDREAM_INFO("[Connection] A program disconnected");
			clients.RemoveAt(i--);
		}
	}

	void CommandServer::AcceptClients()
	{
		UniquePtr<Client> client = MakeUnique<Client>();
		while (server.Accept(client->connection))
		{
			if (clients.Size() == MaxConnections)
			{
				AnswerError(client->connection, "there are " + ToString(MaxConnections) + " connections already");
				client->connection.Close();
				continue;
			}
			DAYDREAM_INFO("[Connection] A program connected");
			clients.Add(Move(client));
			client = MakeUnique<Client>();
		}
	}

	void CommandServer::UpdateClient(Client& _client, UInt32 _frame, const PersonState& _person)
	{
		_client.connection.Update();
		// 답을 가져가지 않으면 더 하지 않는다. 기다리는 동안 끊겨도 남은 명령이 있는 것을 알도록 먼저 읽는다
		while (!_client.connection.IsSending() && ReadStep(_client) && !_client.runner.IsWaiting(_frame))
		{
			const EditorCommand* command = commands.Find(_client.step.command);
			const bool isReadOnly = command != nullptr && command->isReadOnly;
			if (!_client.isStarted && !isReadOnly)
			{
				if (!_person.question.IsEmpty())
				{
					AnswerError(_client.connection, "the editor is waiting for a person to answer \"" + _person.question + "\"");
					_client.hasStep = false;
					continue;
				}
				if (_person.isHolding) return;
			}

			const Array<EntityId> selection = workspace.GetSelectedEntities();
			_client.isStarted = true;
			const bool isDone = _client.runner.Run(commands, _client.step, _frame);
			if (_client.step.command != "Select") workspace.SelectEntities(selection);   // 명령이 만든 것 대신 사람이 고른 것을 둔다
			if (!isDone) continue;

			_client.hasStep = false;
			if (!_client.runner.IsOk()) DAYDREAM_INFO("[Connection] {} failed: {}", _client.step.command, _client.runner.GetError());
			else if (!isReadOnly) DAYDREAM_INFO("[Connection] {}", _client.step.command);
			DataValue result;
			_client.runner.WriteResult(result);
			Answer(_client.connection, result);
		}
	}

	bool CommandServer::ReadStep(Client& _client)
	{
		String line;
		while (!_client.hasStep && _client.connection.ReadLine(line))
		{
			if (StringView(line).Trim().IsEmpty()) continue;

			String error;
			_client.step = CommandStep();
			_client.isStarted = false;
			_client.hasStep = _client.step.ReadLine(line, error);
			if (!_client.hasStep) AnswerError(_client.connection, error);
		}
		return _client.hasStep;
	}

	void CommandServer::Answer(LocalConnection& _connection, const DataValue& _result)
	{
		String text;
		String error;
		if (!WriteJsonLine(_result, text, error)) AnswerError(_connection, "the command is done, but its result can't be written: " + error);
		else if (text.Size() > LocalConnection::MaxLineSize) AnswerError(_connection, "the command is done, but its result is too long");
		else _connection.WriteLine(text);   // 끊겼으면 받을 사람이 없다
	}

	void CommandServer::AnswerError(LocalConnection& _connection, const String& _error)
	{
		DataValue result;
		result.Set("ok", false);
		result.Set("error", _error);
		Answer(_connection, result);
	}
}
