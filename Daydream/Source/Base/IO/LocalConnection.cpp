#include "DaydreamPCH.h"
#include "Base/IO/LocalConnection.h"

namespace Daydream
{
	bool LocalConnection::CheckName(StringView _name, String& _outError)
	{
		bool isValid = !_name.IsEmpty() && _name.Size() <= 32;
		for (const char letter : _name)
		{
			isValid &= (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '-' || letter == '_';
		}
		if (!isValid) _outError = "the name \"" + String(_name) + "\" must be 1 to 32 letters, digits, - or _";
		return isValid;
	}

	void LocalConnection::Update()
	{
		if (!IsOpen()) return;

		// 가져가지 않은 줄이 많으면 더 받지 않는다. 상대는 보내다가 멈춘다
		if (received.Size() - readPosition <= MaxLineSize)
		{
			if (!Receive())
			{
				Close();
				return;
			}
		}
		else if (FindLineEnd() == String::InvalidIndex)
		{
			Reset();   // 끝나지 않는 줄이다
			return;
		}
		Send();
	}

	String::SizeType LocalConnection::FindLineEnd()
	{
		const String::SizeType end = received.Find("\n", searchPosition);
		searchPosition = end == String::InvalidIndex ? received.Size() : end;
		return end;
	}

	bool LocalConnection::ReadLine(String& _outLine)
	{
		const String::SizeType end = FindLineEnd();
		if (end == String::InvalidIndex) return false;

		StringView line = received.Substring(readPosition, end - readPosition);
		if (line.EndsWith("\r")) line = line.Left(line.Size() - 1);
		_outLine = line;
		readPosition = end + 1;
		searchPosition = readPosition;

		// 줄마다 앞을 지우면 짧은 줄이 많을 때 느리다
		if (readPosition == received.Size() || readPosition > MaxReceiveSize)
		{
			received.RemoveAt(0, readPosition);
			readPosition = 0;
			searchPosition = 0;
		}
		return true;
	}

	bool LocalConnection::WriteLine(StringView _line)
	{
		DAYDREAM_CORE_ASSERT(_line.Find("\n") == StringView::InvalidIndex, "A line must not have a line break inside!");
		if (!IsOpen() || _line.Size() > MaxLineSize) return false;

		unsent.Append(_line);
		unsent.Append('\n');
		Send();
		return true;
	}

	void LocalConnection::Reset()
	{
		Close();
		received.Clear();
		readPosition = 0;
		searchPosition = 0;
	}
}
