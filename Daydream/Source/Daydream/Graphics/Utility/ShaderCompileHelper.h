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

	// Compiles HLSL files and reads the cache of compiled ones. AssetManager owns the only one.
	class ShaderCompileHelper
	{
	public:
		explicit ShaderCompileHelper(RendererAPIType _API) : API(_API) {}

		bool Init();   // False if the compiler could not be created. The log has the reason.
		// These return false or nothing if they fail. The log has the reason.
		bool CompileToDXIL(const Path& _filePath, ShaderType _type, ComPtr<IDxcBlob>& _shaderBlob, Array<ShaderSourceFile>& _outSources);
		Array<UInt32> CompileHLSLToSPIRV(const Path& _filePath, ShaderType _type, Array<ShaderSourceFile>& _outSources);
		static String ConvertSPIRVtoDXBC(const Array<UInt32> _spirvData, ShaderType _type);
		static String ConvertSPIRVtoGLSL(const Array<UInt32> _spirvData, ShaderType _type);
		// The result has no bytecode if it fails.
		ShaderCompileResult CompileAndReflect(const Path& _filePath, const ShaderType& _type, Array<ShaderSourceFile>& _outSources);
		// Compiles every stage of the file. The result has no stages if one of them fails.
		ShaderCache CompileFile(const Path& _filePath);
		static UInt64 HashSource(const Path& _filePath);
		// Returns false if there is no cache or one of its source files changed. It has to be compiled then.
		static bool LoadCache(const Path& _cachePath, ShaderCache& _outCache);
		static void SaveCache(const Path& _cachePath, const ShaderCache& _cache);

		String GenerateShaderCacheFileName(const Path& _hlslPath) const;
	private:
		// The stages whose entry point (VSMain, PSMain, ...) is in the file or in one of its includes.
		Array<ShaderType> FindStages(const Path& _filePath);

		RendererAPIType API;   // each graphics API needs its own bytecode
		DxcComPtr<IDxcUtils> utils;
		DxcComPtr<IDxcCompiler3> compiler;
	};
}