#include "DaydreamPCH.h"
#include "McpServer.h"

#include <algorithm>
#include <cmath>

#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"
#include "RemoteEditor.h"

namespace Daydream
{
	namespace
	{
		constexpr StringView Version = "2026-07-28";
		// initialize를 쓰는 버전. 여기서 쓰는 부분은 모두 같다. 2025-03-26은 요청을 묶어서 받아야 해서 뺐다
		constexpr StringView OldVersions[] = { "2025-11-25", "2025-06-18", "2024-11-05" };

		constexpr StringView VersionKey = "io.modelcontextprotocol/protocolVersion";
		constexpr StringView CapabilitiesKey = "io.modelcontextprotocol/clientCapabilities";
		constexpr StringView ServerInfoKey = "io.modelcontextprotocol/serverInfo";

		// 규격이 정한 번호
		constexpr Int32 BrokenJson = -32700;
		constexpr Int32 InvalidRequest = -32600;
		constexpr Int32 UnknownMethod = -32601;
		constexpr Int32 InvalidParams = -32602;
		constexpr Int32 InternalError = -32603;
		constexpr Int32 UnsupportedVersion = -32022;

		constexpr UInt32 CacheTime = 60 * 60 * 1000;   // 도구는 프로그램을 다시 빌드해야 바뀐다. 밀리초
		constexpr UInt32 MaxPictureSize = 3 * 1024 * 1024;   // AI가 받는 그림은 보통 5MB까지이고, 글자로 바꾸면 3분의 1이 늘어난다

		constexpr StringView Instructions =
			"Reads and edits the scene that is open in a running Daydream editor. "
			"Call list_commands once to see the commands, then run_commands.";

		constexpr StringView Tools = R"([
			{
				"name": "list_commands",
				"title": "List editor commands",
				"description": "List the commands that run_commands accepts, with their arguments. The list only changes when the editor is updated, so read it once.",
				"inputSchema": { "type": "object", "additionalProperties": false },
				"annotations": { "readOnlyHint": true, "openWorldHint": false }
			},
			{
				"name": "run_commands",
				"title": "Run editor commands",
				"description": "Run commands in the running Daydream editor, one after another. It stops at the first one that fails, and the ones before it stay done. The answer has one line for each command. Capture also returns the picture. A name given with \"as\" can be used as \"@name\" by the later commands of the same call. Relative paths start from the editor's working directory. A person may be working in the same editor.",
				"inputSchema": {
					"type": "object",
					"properties": {
						"commands": {
							"type": "array",
							"minItems": 1,
							"description": "For example [{ \"do\": \"CreateEntity\", \"name\": \"Box\", \"as\": \"box\" }, { \"do\": \"AddComponent\", \"entity\": \"@box\", \"component\": \"PointLight\" }]",
							"items": {
								"type": "object",
								"properties": { "do": { "type": "string", "description": "The name of the command. Its arguments are written next to it." } },
								"required": ["do"]
							}
						}
					},
					"required": ["commands"],
					"additionalProperties": false
				},
				"annotations": { "readOnlyHint": false, "openWorldHint": false }
			}
		])";

		DataValue MakeServerInfo()
		{
			DataValue info;
			info.Set("name", "daydream-editor");
			info.Set("title", "Daydream Editor");
			info.Set("version", "1.0.0");
			return info;
		}

		DataValue MakeCapabilities()
		{
			DataValue capabilities;
			capabilities.Set("tools", DataValue::MakeObject());
			return capabilities;
		}

		bool IsId(const DataValue& _id)
		{
			if (_id.GetType() == DataValue::Type::String) return true;
			return _id.GetType() == DataValue::Type::Number && std::floor(_id.AsNumber()) == _id.AsNumber();
		}

		String ToBase64(StringView _bytes)
		{
			constexpr char Letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
			String text;
			text.Reserve((_bytes.Size() + 2) / 3 * 4);
			for (UInt32 i = 0; i < _bytes.Size(); i += 3)
			{
				const UInt32 count = std::min<UInt32>(_bytes.Size() - i, 3);
				UInt32 bits = 0;
				for (UInt32 j = 0; j < 3; j++) bits = bits << 8 | (j < count ? static_cast<UInt8>(_bytes[i + j]) : 0u);
				for (UInt32 j = 0; j < 4; j++) text += j <= count ? Letters[bits >> (18 - 6 * j) & 63] : '=';
			}
			return text;
		}

		void AddText(DataValue& _content, StringView _text)
		{
			DataValue item;
			item.Set("type", "text");
			item.Set("text", _text);
			_content.Add(Move(item));
		}

		void AddPicture(DataValue& _content, const String& _path)
		{
			String bytes;
			if (!FileSystem::ReadWholeFile(_path, bytes)) return AddText(_content, _path + ": cannot read the picture");
			if (bytes.Size() > MaxPictureSize) return AddText(_content, _path + ": the picture is too big to return. Open the file, or make the editor's window smaller");

			DataValue item;
			item.Set("type", "image");
			item.Set("data", ToBase64(bytes));
			item.Set("mimeType", "image/png");
			_content.Add(Move(item));
		}

		// 명령 하나를 보내고 답을 읽는다. 답을 받지 못했거나 명령이 실패했으면 false
		bool Send(RemoteEditor& _editor, const DataValue& _command, String& _outAnswer, DataValue& _outResult, String& _outError)
		{
			String line;
			DataValue answer;
			if (!WriteJsonLine(_command, line, _outError) || !_editor.Send(line, _outAnswer, _outError)) return false;
			if (!ReadJsonLine(_outAnswer, answer, _outError))
			{
				_outError = "the answer can't be read: " + _outError;
				return false;
			}
			_outError = answer.Find("error").AsString();
			_outResult = answer.Find("result");
			return answer.Find("ok").AsBool();
		}
	}

	bool McpServer::Answer(StringView _line, String& _outAnswer)
	{
		if (_line.Trim().IsEmpty()) return false;

		Error error;
		DataValue request;
		DataValue result;
		bool isOk = false;
		if (!ReadJsonLine(_line, request, error.message))
		{
			error.code = BrokenJson;
			request = DataValue();   // 읽다 만 것의 id로 답하지 않는다
		}
		else
		{
			const DataValue& method = request.Find("method");
			const bool hasMethod = method.GetType() == DataValue::Type::String;
			if (hasMethod && !request.Contains("id")) return false;   // 알림. 답하면 안 된다

			if (hasMethod && IsId(request.Find("id"))) isOk = Run(method.AsString(), request.Find("params"), result, error);
			else error = { InvalidRequest, "a request needs a method and an id" };
		}

		DataValue answer;
		answer.Set("jsonrpc", "2.0");
		if (IsId(request.Find("id"))) answer.Set("id", request.Find("id"));
		if (isOk) answer.Set("result", Move(result));
		else
		{
			DataValue data;
			data.Set("code", error.code);
			data.Set("message", error.message);
			if (!error.data.IsNull()) data.Set("data", Move(error.data));
			answer.Set("error", Move(data));
		}
		return WriteJsonLine(answer, _outAnswer, error.message);   // 받은 JSON과 글자뿐이라 실패하지 않는다
	}

	bool McpServer::Run(const String& _method, const DataValue& _params, DataValue& _outResult, Error& _outError)
	{
		const DataValue& metadata = _params.Find("_meta");
		const DataValue& version = metadata.Find(VersionKey);
		const bool isOld = version.IsNull() && (isInitialized || _method == "initialize" || _method == "ping");
		if (isOld)
		{
			if (_method == "initialize")
			{
				StringView chosen = OldVersions[0];
				for (const StringView oldVersion : OldVersions)
					if (_params.Find("protocolVersion").AsString() == oldVersion) chosen = oldVersion;

				isInitialized = true;
				_outResult.Set("protocolVersion", chosen);
				_outResult.Set("capabilities", MakeCapabilities());
				_outResult.Set("serverInfo", MakeServerInfo());
				_outResult.Set("instructions", Instructions);
				return true;
			}
			if (_method == "ping")
			{
				_outResult = DataValue::MakeObject();
				return true;
			}
		}
		else
		{
			if (version.GetType() != DataValue::Type::String || metadata.Find(CapabilitiesKey).GetType() != DataValue::Type::Object)
			{
				_outError = { InvalidParams, "_meta needs " + String(VersionKey) + " and " + String(CapabilitiesKey) };
				return false;
			}
			if (version.AsString() != Version)
			{
				_outError = { UnsupportedVersion, "Unsupported protocol version" };
				_outError.data.Set("supported", DataValue::MakeList({ Version }));
				_outError.data.Set("requested", version);
				return false;
			}
		}

		const bool isDiscover = !isOld && _method == "server/discover";
		const bool isListTools = _method == "tools/list";
		if (isDiscover)
		{
			_outResult.Set("supportedVersions", DataValue::MakeList({ Version }));
			_outResult.Set("capabilities", MakeCapabilities());
			_outResult.Set("instructions", Instructions);
		}
		else if (isListTools)
		{
			DataValue tools;
			if (!ReadJson(Tools, tools, _outError.message))
			{
				_outError.code = InternalError;
				return false;
			}
			_outResult.Set("tools", Move(tools));
		}
		else if (_method == "tools/call")
		{
			if (!CallTool(_params, _outResult, _outError)) return false;
		}
		else
		{
			_outError = { UnknownMethod, "Unknown method: " + _method };
			return false;
		}

		if (isOld) return true;
		_outResult.Set("resultType", "complete");
		if (isDiscover || isListTools)
		{
			_outResult.Set("ttlMs", CacheTime);
			_outResult.Set("cacheScope", "public");
		}
		DataValue resultMetadata;
		resultMetadata.Set(ServerInfoKey, MakeServerInfo());
		_outResult.Set("_meta", Move(resultMetadata));
		return true;
	}

	bool McpServer::CallTool(const DataValue& _params, DataValue& _outResult, Error& _outError)
	{
		const String& name = _params.Find("name").AsString();
		DataValue content = DataValue::MakeList();
		bool isOk = false;
		if (name == "list_commands") isOk = ListCommands(content);
		else if (name == "run_commands") isOk = RunCommands(_params.Find("arguments").Find("commands"), content);
		else
		{
			_outError = { InvalidParams, "Unknown tool: " + name };
			return false;
		}
		_outResult.Set("content", Move(content));
		_outResult.Set("isError", !isOk);
		return true;
	}

	bool McpServer::ListCommands(DataValue& _outContent)
	{
		DataValue command;
		command.Set("do", "ListCommands");

		RemoteEditor editor;
		String answer;
		String error;
		DataValue result;
		String text;
		const bool isOk = editor.Connect(editorName, error) && Send(editor, command, answer, result, error) && WriteJsonLine(result, text, error);
		AddText(_outContent, isOk ? text : error);
		return isOk;
	}

	bool McpServer::RunCommands(const DataValue& _commands, DataValue& _outContent)
	{
		if (_commands.GetType() != DataValue::Type::List || _commands.GetSize() == 0)
		{
			AddText(_outContent, "commands must be a list with at least one command");
			return false;
		}

		RemoteEditor editor;
		String error;
		if (!editor.Connect(editorName, error))
		{
			AddText(_outContent, error);
			return false;
		}

		String answers;   // 명령마다 한 줄
		Array<String> pictures;
		bool isOk = true;
		for (UInt32 i = 0; i < _commands.GetSize() && isOk; i++)
		{
			const DataValue& command = _commands.At(i);
			String answer;
			DataValue result;
			isOk = Send(editor, command, answer, result, error);
			if (!answer.IsEmpty()) answers += answer + "\n";
			if (!isOk) answers += "Stopped at command " + ToString(i + 1) + " of " + ToString(_commands.GetSize()) + ": " + error;
			else if (command.Find("do").AsString() == "Capture") pictures.Add(result.Find("path").AsString());
		}

		AddText(_outContent, answers);
		for (const String& picture : pictures) AddPicture(_outContent, picture);
		return isOk;
	}
}
