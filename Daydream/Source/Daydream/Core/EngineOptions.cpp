#include "DaydreamPCH.h"
#include "EngineOptions.h"

#include <charconv>
#include <cstdio>

#include "Base/IO/LocalConnection.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 MaxWindowSize = 16384; // DirectX와 Vulkan이 보장하는 텍스처 한 변의 한계

		struct APIName
		{
			StringView name;
			RendererAPIType type;
		};

		constexpr APIName APINames[] =
		{
			{ "opengl", RendererAPIType::OpenGL },
			{ "d3d11",  RendererAPIType::DirectX11 },
			{ "d3d12",  RendererAPIType::DirectX12 },
			{ "vulkan", RendererAPIType::Vulkan },
		};

		// 글자 전체가 _min 이상 _max 이하의 정수일 때만 성공한다
		bool ParseNumber(StringView _text, UInt32 _min, UInt32 _max, UInt32& _outNumber)
		{
			const char* end = _text.Data() + _text.Size();
			const auto [parsedEnd, error] = std::from_chars(_text.Data(), end, _outNumber);
			return error == std::errc() && parsedEnd == end && _outNumber >= _min && _outNumber <= _max;
		}

		bool ParseAPI(StringView _value, EngineOptions& _outOptions)
		{
			for (const APIName& api : APINames)
			{
				if (_value.EqualsIgnoreCase(api.name))
				{
					_outOptions.rendererAPI = api.type;
					return true;
				}
			}
			DAYDREAM_CORE_ERROR("--api must be opengl, d3d11, d3d12 or vulkan, but got '{0}'", _value);
			return false;
		}

		bool ParseSize(StringView _value, EngineOptions& _outOptions)
		{
			UInt32 width = 0;
			UInt32 height = 0;
			const StringView::SizeType separator = _value.Find("x");
			if (separator == StringView::InvalidIndex
				|| !ParseNumber(_value.Left(separator), 1, MaxWindowSize, width)
				|| !ParseNumber(_value.Substring(separator + 1), 1, MaxWindowSize, height))
			{
				DAYDREAM_CORE_ERROR("--size must look like 1280x720 (1 to {0} each), but got '{1}'", MaxWindowSize, _value);
				return false;
			}
			_outOptions.width = width;
			_outOptions.height = height;
			_outOptions.isSizeSpecified = true;
			return true;
		}

		bool ParseFrames(StringView _value, EngineOptions& _outOptions)
		{
			UInt32 frameCount = 0;
			if (!ParseNumber(_value, 1, std::numeric_limits<UInt32>::max(), frameCount))
			{
				DAYDREAM_CORE_ERROR("--frames must be a number of 1 or more, but got '{0}'", _value);
				return false;
			}
			_outOptions.frameCount = frameCount;
			return true;
		}

		bool ParseProject(StringView _value, EngineOptions& _outOptions)
		{
			_outOptions.projectPath = _value;
			return true;
		}

		bool ParseScene(StringView _value, EngineOptions& _outOptions)
		{
			_outOptions.scenePath = _value;
			return true;
		}

		bool ParseScript(StringView _value, EngineOptions& _outOptions)
		{
			_outOptions.scriptPath = _value;
			return true;
		}

		bool ParseReport(StringView _value, EngineOptions& _outOptions)
		{
			_outOptions.reportPath = _value;
			return true;
		}

		bool ParseListen(StringView _value, EngineOptions& _outOptions)
		{
			String error;
			if (!LocalConnection::CheckName(_value, error))
			{
				DAYDREAM_CORE_ERROR("--listen: {0}", error);
				return false;
			}
			_outOptions.listenName = _value;
			return true;
		}
	}

	bool ParseArguments(int _count, const char* const* _arguments, EngineOptions& _outOptions)
	{
		// 0번은 실행 파일의 이름이다
		for (int i = 1; i < _count; i++)
		{
			const StringView name = _arguments[i];
			if (name == "--help")
			{
				_outOptions.isHelpRequested = true;
				continue;
			}
			if (name == "--hidden")
			{
				_outOptions.isHidden = true;
				continue;
			}
			if (name == "--no-render-thread")
			{
				_outOptions.useRenderThread = false;
				continue;
			}

			bool (*parseValue)(StringView, EngineOptions&) = nullptr;
			if (name == "--api") parseValue = ParseAPI;
			else if (name == "--size") parseValue = ParseSize;
			else if (name == "--frames") parseValue = ParseFrames;
			else if (name == "--project") parseValue = ParseProject;
			else if (name == "--scene") parseValue = ParseScene;
			else if (name == "--script") parseValue = ParseScript;
			else if (name == "--report") parseValue = ParseReport;
			else if (name == "--listen") parseValue = ParseListen;

			if (parseValue == nullptr)
			{
				DAYDREAM_CORE_ERROR("Unknown option '{0}'. Use --help to see the options", name);
				return false;
			}

			i++;
			if (i >= _count)
			{
				DAYDREAM_CORE_ERROR("{0} needs a value. Use --help to see the options", name);
				return false;
			}
			if (!parseValue(_arguments[i], _outOptions))
			{
				return false;
			}
		}

		if (!_outOptions.listenName.IsEmpty() && !_outOptions.scriptPath.IsEmpty())
		{
			DAYDREAM_CORE_ERROR("--listen can't be used with --script. The editor closes when the script ends");
			return false;
		}
		if (_outOptions.isHidden && !_outOptions.IsAutomatic())
		{
			DAYDREAM_CORE_ERROR("--hidden needs --frames or --script. Nobody could close a window that can't be seen");
			return false;
		}
		return true;
	}

	void PrintUsage()
	{
		std::printf(
			"Options:\n"
			"  --api <name>      Graphics API: opengl, d3d11, d3d12 or vulkan\n"
			"  --size <WxH>      Window size, for example 1280x720\n"
			"  --frames <count>  Draw this many frames, then exit\n"
			"  --project <path>  Project to open: its folder or its .ddproj file.\n"
			"                    Without it, the editor asks which one to open.\n"
			"                    With --frames or --script, the project in the current folder\n"
			"  --scene <path>    Scene to open, for example Asset/Scene/Main.ddscene.\n"
			"                    The path starts from the folder of the project\n"
			"  --script <path>   Run the commands in this file, one JSON object per line, then exit.\n"
			"                    { \"do\": \"ListCommands\" } lists them in the report\n"
			"  --report <path>   Write the result to this JSON file\n"
			"  --listen <name>   Let other programs of the same user send commands to the editor.\n"
			"                    They connect to this name, for example DaydreamEditor\n"
			"  --hidden          Don't show the window. Needs --frames or --script\n"
			"  --no-render-thread\n"
			"                    Draw on the main thread, to look for problems\n"
			"  --help            Show this message\n"
			"\n"
			"Exit codes: 0 = finished, 1 = failed to start, 2 = bad option,\n"
			"            3 = a command of the script failed,\n"
			"            4 = crashed, with --frames or --script. The reason is in the last lines,\n"
			"            5 = the GPU stopped working\n");
	}

	StringView GetAPIName(RendererAPIType _type)
	{
		for (const APIName& api : APINames)
		{
			if (api.type == _type) return api.name;
		}
		return "";
	}
}
