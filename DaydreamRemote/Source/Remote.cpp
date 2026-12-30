#include "DaydreamPCH.h"
#include "Remote.h"

#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"
#include "McpServer.h"
#include "RemoteEditor.h"

namespace Daydream
{
	namespace
	{
		// PrintUsage에 적은 것과 같다
		constexpr int NoAnswer = 1;
		constexpr int BadOption = 2;
		constexpr int CommandFailed = 3;

		struct RemoteOptions
		{
			String name{ RemoteEditor::DefaultName };
			String scriptPath;   // 비어 있으면 표준 입력을 읽는다
			bool isMcpServer = false;
			bool isHelpRequested = false;
		};

		void Print(std::FILE* _stream, StringView _text)
		{
			std::fwrite(_text.Data(), 1, _text.Size(), _stream);
			std::fputc('\n', _stream);
			std::fflush(_stream);   // 받는 프로그램이 다음 답을 기다리지 않고 읽는다
		}

		void PrintUsage(std::FILE* _stream)
		{
			Print(_stream,
				"Sends commands to a running Daydream editor and prints its answers, one line each.\n"
				"\n"
				"  DaydreamRemote [--name <name>] [script]\n"
				"\n"
				"  script          File with one command on each line, the same as for the editor's --script.\n"
				"                  Without it the commands are read from the standard input.\n"
				"                  { \"do\": \"ListCommands\" } lists the commands\n"
				"  --name <name>   The name given to the editor's --listen. DaydreamEditor if not given\n"
				"  --mcp           Be an MCP server on the standard input and output, for an AI app that starts this program\n"
				"  --help          Show this message\n"
				"\n"
				"The editor must allow it: File > Allow Connections, or --listen <name>.\n"
				"Relative paths in a command start from the editor's working directory.\n"
				"\n"
				"Exit codes: 0 = finished, 1 = no editor to connect to, or it was closed, 2 = bad option,\n"
				"            3 = a command failed. The ones after it are not sent");
		}

		bool ParseOptions(int _count, const char* const* _arguments, RemoteOptions& _outOptions, String& _outError)
		{
			for (int i = 1; i < _count; i++)
			{
				const StringView argument = _arguments[i];
				if (argument == "--help") _outOptions.isHelpRequested = true;
				else if (argument == "--mcp") _outOptions.isMcpServer = true;
				else if (argument == "--name")
				{
					if (++i == _count)
					{
						_outError = "--name needs a value";
						return false;
					}
					_outOptions.name = _arguments[i];
					if (!LocalConnection::CheckName(_outOptions.name, _outError)) return false;
				}
				else if (argument.StartsWith("-") || argument.IsEmpty())
				{
					_outError = "unknown option \"" + String(argument) + "\"";
					return false;
				}
				else if (!_outOptions.scriptPath.IsEmpty())
				{
					_outError = "only one script can be sent";
					return false;
				}
				else _outOptions.scriptPath = argument;
			}
			if (_outOptions.isMcpServer && !_outOptions.scriptPath.IsEmpty())
			{
				_outError = "--mcp gets the commands from the AI app and can't send a script";
				return false;
			}
			return true;
		}

		// 줄 바꿈은 빼고 담는다. 더 읽을 것이 없으면 false
		bool ReadInputLine(std::FILE* _input, String& _outLine)
		{
			_outLine.Clear();
			int next = std::fgetc(_input);
			if (next == EOF) return false;
			for (; next != EOF && next != '\n'; next = std::fgetc(_input)) _outLine += static_cast<char>(next);
			return true;
		}

		// 파일이나 표준 입력에서 명령을 하나씩 꺼낸다
		class CommandSource
		{
		public:
			explicit CommandSource(std::FILE* _input) : input(_input), name("line ") {}

			// 끝까지 읽고, 틀린 줄이 있으면 하나도 보내지 않도록 미리 검사한다
			bool OpenScript(const String& _path, String& _outError)
			{
				input = nullptr;
				name = _path + ":";
				if (!FileSystem::ReadWholeFile(_path, text))
				{
					_outError = _path + ": cannot read the file";
					return false;
				}

				rest = text;
				String line;
				while (Next(line))
				{
					DataValue command;
					if (ReadJsonLine(line, command, _outError)) continue;
					_outError = GetPosition() + _outError;
					return false;
				}
				rest = text;
				lineNumber = 0;
				return true;
			}

			// 빈 줄은 건너뛴다. 더 없으면 false
			bool Next(String& _outCommand)
			{
				while (NextLine(_outCommand))
				{
					lineNumber++;
					if (!StringView(_outCommand).Trim().IsEmpty()) return true;
				}
				return false;
			}

			String GetPosition() const { return name + ToString(lineNumber) + ": "; }   // 마지막으로 꺼낸 명령
		private:
			bool NextLine(String& _outLine)
			{
				if (input != nullptr) return ReadInputLine(input, _outLine);
				if (rest.IsEmpty()) return false;

				const StringView::SizeType end = rest.Find("\n");
				const bool isLast = end == StringView::InvalidIndex;
				_outLine = isLast ? rest : rest.Left(end);
				rest = isLast ? StringView() : rest.Substring(end + 1);
				return true;
			}

			std::FILE* input;
			String name;
			String text;
			StringView rest;
			UInt32 lineNumber = 0;
		};

		// 입력이 닫히면 끝난다. 에디터가 없어도 시작하고, 도구를 부를 때 알려 준다
		int RunMcpServer(const RemoteOptions& _options, const RemoteStreams& _streams)
		{
			McpServer server(_options.name);
			String line;
			String answer;
			while (ReadInputLine(_streams.input, line))
			{
				if (server.Answer(line, answer)) Print(_streams.output, answer);
			}
			return 0;
		}
	}

	int RunRemote(int _count, const char* const* _arguments, const RemoteStreams& _streams)
	{
		String error;
		const auto stop = [&](int _exitCode, const String& _reason)
			{
				Print(_streams.error, _reason);
				return _exitCode;
			};

		RemoteOptions options;
		if (!ParseOptions(_count, _arguments, options, error)) return stop(BadOption, error + ". Use --help to see the options");
		if (options.isHelpRequested)
		{
			PrintUsage(_streams.output);
			return 0;
		}

		if (options.isMcpServer) return RunMcpServer(options, _streams);

		CommandSource source(_streams.input);
		if (!options.scriptPath.IsEmpty() && !source.OpenScript(options.scriptPath, error)) return stop(CommandFailed, error);

		RemoteEditor editor;
		if (!editor.Connect(options.name, error)) return stop(NoAnswer, error);

		String command;
		String answer;
		while (source.Next(command))
		{
			if (!editor.Send(command, answer, error)) return stop(NoAnswer, source.GetPosition() + error);
			Print(_streams.output, answer);

			DataValue result;
			if (!ReadJsonLine(answer, result, error)) return stop(NoAnswer, source.GetPosition() + "the answer can't be read: " + error);
			if (!result.Find("ok").AsBool()) return stop(CommandFailed, source.GetPosition() + result.Find("error").AsString());
		}
		return 0;
	}
}
