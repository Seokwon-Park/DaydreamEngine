#pragma once
#include "dxc/dxcapi.h"
#include "Daydream/Graphics/Resources/Shader.h"

#ifdef DAYDREAM_PLATFORM_WINDOWS
#include <wrl/client.h>
template<typename T>
using DxcComPtr = Microsoft::WRL::ComPtr<T>;
#else
// 리눅스/맥 빌드 시에는 DXC가 흉내 내서 제공하는 호환용 스마트 포인터 사용
#include <dxc/Support/WinAdapter.h> // (또는 microcom.h 등 DXC 제공 헤더)
template<typename T>
using DxcComPtr = CComPtr<T>;
#endif

namespace Daydream
{
	enum class ShaderType;

	class ShaderCompileHelper
	{
	public:
		static bool Init();
		static void Shutdown();
		static void CompileToDXIL(const Path& _filePath, ShaderType _type, ComPtr<IDxcBlob>& _shaderBlob, Array<ShaderSourceFile>& _outSources);
		static Array<UInt32> CompileHLSLToSPIRV(const Path& _filePath, ShaderType _type, Array<ShaderSourceFile>& _outSources);
		static String ConvertSPIRVtoDXBC(const Array<UInt32> _spirvData, ShaderType _type);
		static String ConvertSPIRVtoGLSL(const Array<UInt32> _spirvData, ShaderType _type);
		static ShaderCompileResult CompileAndReflect(const Path& _filePath, const ShaderType& _type, Array<ShaderSourceFile>& _outSources);
		// Compiles every stage of the file. The result has no stages if one of them fails.
		static ShaderCache CompileFile(const Path& _filePath);
		static UInt64 HashSource(const Path& _filePath);
		// Returns false if there is no cache or one of its source files changed. It has to be compiled then.
		static bool LoadCache(const Path& _cachePath, ShaderCache& _outCache);
		static void SaveCache(const Path& _cachePath, const ShaderCache& _cache);

		static String GenerateShaderCacheFileName(const Path& _hlslPath);
	private:
		// The stages whose entry point (VSMain, PSMain, ...) is in the file or in one of its includes.
		static Array<ShaderType> FindStages(const Path& _filePath);

		inline static DxcComPtr<IDxcUtils> utils = nullptr;
		inline static DxcComPtr<IDxcCompiler3> compiler = nullptr;
	};
}