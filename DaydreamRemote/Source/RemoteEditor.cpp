#include "DaydreamPCH.h"
#include "RemoteEditor.h"

namespace Daydream
{
	bool RemoteEditor::Connect(StringView _name, String& _outError)
	{
		if (connection.Connect(_name, _outError)) return true;
		_outError += ". Turn on File > Allow Connections in the editor, or start it with --listen";
		return false;
	}

	bool RemoteEditor::Send(StringView _command, String& _outAnswer, String& _outError)
	{
		if (_command.Size() > LocalConnection::MaxLineSize)
		{
			_outError = "the command is too long";
			return false;
		}

		connection.WriteLine(_command);   // 끊겼어도 이유가 적힌 줄이 남아 있을 수 있다
		while (!connection.ReadLine(_outAnswer))
		{
			if (!connection.IsOpen())
			{
				_outError = "the editor closed the connection";
				return false;
			}
			connection.Wait(1000);
			connection.Update();
		}
		return true;
	}
}
