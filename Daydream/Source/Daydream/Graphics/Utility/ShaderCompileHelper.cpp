#include "DaydreamPCH.h"
#include "ShaderCompileHelper.h"

#include "Base/Unicode.h"
#include "Daydream/Enum/RendererEnums.h"

#include <spirv_cross/spirv_glsl.hpp>
#include <spirv_cross/spirv_hlsl.hpp>

#include <Daydream/Graphics/Utility/GraphicsUtility.h>

#include <Daydream/Graphics/Resources/Shader.h>

#define XXH_INLINE_ALL
#include "xxhash.h"

namespace Daydream
{
	namespace
	{
		RenderFormat ConvertToRenderFormat(const D3D12_SIGNATURE_PARAMETER_DESC& paramDesc)
		{
			int componentCount = Math::BitCount(paramDesc.Mask); // 비트 수 세는 함수

			switch (componentCount)
			{
			case 1:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 2:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 3:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32B32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32B32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32B32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 4:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32B32A32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32B32A32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32B32A32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			default:
				return RenderFormat::UNKNOWN;
			}
		}

		RenderFormat ConvertToRenderFormat(const D3D11_SIGNATURE_PARAMETER_DESC& paramDesc)
		{
			int componentCount = Math::BitCount(paramDesc.Mask); // 비트 수 세는 함수

			switch (componentCount)
			{
			case 1:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 2:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 3:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32B32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32B32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32B32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			case 4:
				switch (paramDesc.ComponentType)
				{
				case D3D_REGISTER_COMPONENT_UINT32:  return RenderFormat::R32G32B32A32_UINT;
				case D3D_REGISTER_COMPONENT_SINT32:  return RenderFormat::R32G32B32A32_SINT;
				case D3D_REGISTER_COMPONENT_FLOAT32: return RenderFormat::R32G32B32A32_FLOAT;
				default: return RenderFormat::UNKNOWN;
				}

			default:
				return RenderFormat::UNKNOWN;
			}
		}

		void AddSource(Array<ShaderSourceFile>& _sources, const Path& _path)
		{
			const String path = _path.GetNormalized().ToString();
			for (const ShaderSourceFile& source : _sources)
			{
				if (source.path == path) return;
			}
			_sources.Add({ path, ShaderCompileHelper::HashSource(path) });
		}

		// True if _source has "_name(" as a whole word.
		bool HasFunction(StringView _source, const String& _name)
		{
			for (UInt32 i = _source.Find(_name); i != StringView::InvalidIndex; i = _source.Find(_name, i + 1))
			{
				const bool isWordStart = i == 0 || !(std::isalnum((unsigned char)_source[i - 1]) || _source[i - 1] == '_');
				const UInt32 next = _source.FindNotAnyOf(" \t\r\n", i + _name.Size());
				if (isWordStart && next != StringView::InvalidIndex && _source[next] == '(') return true;
			}
			return false;
		}

		void LogFailure(const char* _message, const Path& _path, HRESULT _result)
		{
			DAYDREAM_CORE_ERROR("{}: {} (0x{:08X})", _message, _path.ToString(), static_cast<UInt32>(_result));
		}

		// Use this instead of IDxcUtils::LoadFile. With DXC_CP_UTF8 that one corrupts the heap when the file starts with a BOM,
		// and without it, files that have no BOM are read with the code page of the system.
		HRESULT LoadSourceFile(IDxcUtils* _utils, const Path& _path, IDxcBlobEncoding** _outSource)
		{
			FileReader reader(_path);
			if (!reader.IsOpened()) return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

			String source(static_cast<UInt32>(reader.GetRemaining()), '\0');
			reader.Read(source.Data(), source.Size());
			if (!reader.IsValid()) return E_FAIL;

			return _utils->CreateBlob(source.CStr(), source.Size(), DXC_CP_UTF8, _outSource);
		}

		// Opens the files for #include and remembers them, so the shader is compiled again when one changes.
		// Lives on the stack for a single Compile call, so it does not count references.
		class IncludeHandler : public IDxcIncludeHandler
		{
		public:
			IncludeHandler(IDxcUtils* _utils, Array<ShaderSourceFile>& _sources) : utils(_utils), sources(_sources) {}

			HRESULT STDMETHODCALLTYPE LoadSource(LPCWSTR _fileName, IDxcBlob** _outSource) override
			{
				const Path path(WideToString(_fileName, wcslen(_fileName)));
				DxcComPtr<IDxcBlobEncoding> source;
				const HRESULT hr = LoadSourceFile(utils, path, source.GetAddressOf());
				if (FAILED(hr)) return hr;

				AddSource(sources, path);
				*_outSource = source.Detach();
				return S_OK;
			}

			HRESULT STDMETHODCALLTYPE QueryInterface(REFIID _id, void** _outObject) override
			{
				if (_id != __uuidof(IDxcIncludeHandler) && _id != __uuidof(IUnknown))
				{
					*_outObject = nullptr;
					return E_NOINTERFACE;
				}
				*_outObject = this;
				return S_OK;
			}
			ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
			ULONG STDMETHODCALLTYPE Release() override { return 1; }

		private:
			IDxcUtils* utils;
			Array<ShaderSourceFile>& sources;
		};
	}

	bool ShaderCompileHelper::Init()
	{
		HRESULT hr = DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(utils.GetAddressOf()));
		if (SUCCEEDED(hr))
		{
			hr = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(compiler.GetAddressOf()));
		}
		if (FAILED(hr))
		{
			DAYDREAM_CORE_ERROR("Failed to create the shader compiler! (0x{0:08X})", static_cast<UInt32>(hr));
			return false;
		}
		return true;
	}

	bool ShaderCompileHelper::CompileToDXIL(const Path& _filePath, ShaderType _type, ComPtr<IDxcBlob>& _shaderBlob, Array<ShaderSourceFile>& _outSources)
	{
		ComPtr<IDxcBlobEncoding> sourceBlob;
		HRESULT hr = LoadSourceFile(utils.Get(), _filePath, sourceBlob.GetAddressOf());
		if (FAILED(hr))
		{
			LogFailure("The shader can't be read", _filePath, hr);
			return false;
		}

		// 2. DxcBuffer 설정
		DxcBuffer sourceBuffer{};
		sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
		sourceBuffer.Size = sourceBlob->GetBufferSize();
		sourceBuffer.Encoding = DXC_CP_UTF8;

		// 3. 컴파일 인자 구성
		Array<LPCWSTR> args;

		WideString target = StringToWide(GraphicsUtility::GetShaderTargetName(_type, "6_0"));
		WideString entryPoint = StringToWide(GraphicsUtility::GetShaderEntryPointName(_type));
		WideString fileName = _filePath.ToWString();

		// 파일 이름을 알아야 #include를 그 파일 위치 기준으로 찾고, 에러에도 이름이 나온다
		args.Add(fileName.CStr());

		// 기본 옵션
		args.Add(L"-T");
		args.Add(target.CStr());
		args.Add(L"-E");
		args.Add(entryPoint.CStr());
		args.Add(L"-O3");
		args.Add(L"-Wno-ignored-attributes");

		AddSource(_outSources, _filePath);
		IncludeHandler includeHandler(utils.Get(), _outSources);

		ComPtr<IDxcResult> result;
		hr = compiler->Compile(&sourceBuffer,
			args.Data(),
			static_cast<UINT32>(args.Size()),
			&includeHandler,
			IID_PPV_ARGS(&result));

		if (FAILED(hr))
		{
			LogFailure("The shader can't be compiled", _filePath, hr);
			return false;
		}

		// 에러 확인
		ComPtr<IDxcBlobUtf8> errors;
		result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);
		if (errors && errors->GetStringLength() > 0)
		{
			String errorMsg = errors->GetStringPointer();

			DAYDREAM_CORE_ERROR("{0}", errorMsg);

			HRESULT status;
			result->GetStatus(&status);
			if (FAILED(status)) return false;
		}

		// SPIR-V 결과
		hr = result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(_shaderBlob.GetAddressOf()), nullptr);
		if (FAILED(hr) || _shaderBlob == nullptr)
		{
			LogFailure("The compiler returned no code", _filePath, hr);
			return false;
		}
		return true;
	}

	Array<UInt32> ShaderCompileHelper::CompileHLSLToSPIRV(const Path& _filePath, ShaderType _type, Array<ShaderSourceFile>& _outSources)
	{
		Array<UInt32> output;

		DxcComPtr<IDxcBlobEncoding> sourceBlob;
		HRESULT hr = LoadSourceFile(utils.Get(), _filePath, sourceBlob.GetAddressOf());
		if (FAILED(hr))
		{
			LogFailure("The shader can't be read", _filePath, hr);
			return output;
		}

		// 2. DxcBuffer 설정
		DxcBuffer sourceBuffer;
		sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
		sourceBuffer.Size = sourceBlob->GetBufferSize();
		sourceBuffer.Encoding = DXC_CP_UTF8;

		// 3. 컴파일 인자 구성
		Array<const wchar_t*> args;

		WideString target = StringToWide(GraphicsUtility::GetShaderTargetName(_type, "6_0"));
		WideString entryPoint = StringToWide(GraphicsUtility::GetShaderEntryPointName(_type));
		WideString fileName = _filePath.ToWString();

		// 파일 이름을 알아야 #include를 그 파일 위치 기준으로 찾고, 에러에도 이름이 나온다
		args.Add(fileName.CStr());

		// 기본 옵션
		args.Add(L"-T");
		args.Add(target.CStr());
		args.Add(L"-E");
		args.Add(entryPoint.CStr());
		args.Add(L"-spirv");
		args.Add(L"-fspv-reflect");
		// vulkan이랑 뷰포트 y축 반대라서 뒤집기
		if (_type == ShaderType::Vertex)
		{
			args.Add(L"-fvk-invert-y");
		}
		// dx layout 사용
		args.Add(L"-fvk-use-dx-layout");
		args.Add(L"-O0");

		AddSource(_outSources, _filePath);
		IncludeHandler includeHandler(utils.Get(), _outSources);

		DxcComPtr<IDxcResult> result;
		hr = compiler->Compile(&sourceBuffer,
			args.Data(),
			static_cast<UINT32>(args.Size()),
			&includeHandler,
			IID_PPV_ARGS(&result));

		if (FAILED(hr))
		{
			LogFailure("The shader can't be compiled", _filePath, hr);
			return output;
		}

		// 에러 확인
		DxcComPtr<IDxcBlobUtf8> errors;
		result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);
		if (errors && errors->GetStringLength() > 0)
		{
			String errorMsg = errors->GetStringPointer();

			DAYDREAM_CORE_ERROR("{0}", errorMsg);

			HRESULT status;
			result->GetStatus(&status);
			if (FAILED(status)) return output;
		}

		// SPIR-V 결과
		DxcComPtr<IDxcBlob> spirvBlob;
		hr = result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&spirvBlob), nullptr);
		if (!spirvBlob)
		{
			LogFailure("The compiler returned no code", _filePath, hr);
			return output;
		}

		output.Resize(static_cast<UInt32>((spirvBlob->GetBufferSize() + sizeof(UInt32) - 1) / sizeof(UInt32)));
		memcpy(output.Data(), spirvBlob->GetBufferPointer(), spirvBlob->GetBufferSize());

		return output;
	}

	String ShaderCompileHelper::ConvertSPIRVtoDXBC(const Array<UInt32> _spirvData, ShaderType _type)
	{
		String hlslSource;
		try
		{
			spirv_cross::CompilerHLSL hlsl(_spirvData.Data(), _spirvData.Size());

			spirv_cross::CompilerGLSL::Options commonOptions{};
			commonOptions.vertex.flip_vert_y = true;

			hlsl.set_common_options(commonOptions);

			spirv_cross::CompilerHLSL::Options options{};
			options.shader_model = 50;
			options.use_entry_point_name = true;


			hlsl.set_hlsl_options(options);

			hlslSource = ToString(hlsl.compile());
		}
		catch (const spirv_cross::CompilerError& e)
		{
			DAYDREAM_CORE_ERROR("SPIRV-Cross can't make HLSL: {}", e.what());
		}
		return hlslSource;
	}


	String ShaderCompileHelper::ConvertSPIRVtoGLSL(const Array<UInt32> _spirvData, ShaderType _type)
	{
		String glslSource;

		try
		{
			spirv_cross::CompilerGLSL compilerGLSL(_spirvData.Data(), _spirvData.Size());

			// GLSL 컴파일 옵션 설정
			spirv_cross::CompilerGLSL::Options options{};
			options.version = 450;
			options.separate_shader_objects = true;
			options.vertex.flip_vert_y = true;

			compilerGLSL.set_common_options(options);
			// GLSL 코드 생성
			glslSource = ToString(compilerGLSL.compile());
		}
		catch (const spirv_cross::CompilerError& e)
		{
			DAYDREAM_CORE_ERROR("SPIRV-Cross can't make GLSL: {}", e.what());
		}
		return glslSource;
	}

	ShaderCompileResult ShaderCompileHelper::CompileAndReflect(const Path& _filePath, const ShaderType& _type, Array<ShaderSourceFile>& _outSources)
	{
		ShaderCompileResult result{};
		result.type = _type;
		// 공통 HLSL -> SPIR-V로 변환
		Array<UInt32> spirvData = CompileHLSLToSPIRV(_filePath, _type, _outSources);
		if (spirvData.IsEmpty()) return result;
		spirv_cross::Compiler compiler(spirvData.Data(), spirvData.Size());
		spirv_cross::ShaderResources res = compiler.get_shader_resources();
		// Buffers and textures this stage really uses. The file also declares those of its other stages.
		spirv_cross::ShaderResources used = compiler.get_shader_resources(compiler.get_active_interface_variables());

		switch (API)
		{
		case RendererAPIType::OpenGL:
		{
			String glsl = ConvertSPIRVtoGLSL(spirvData, _type);
			if (glsl.IsEmpty()) return result;

			// 문자열 nullptr 포함
			result.bytecode.Resize(glsl.Size() + 1);
			std::memcpy(result.bytecode.Data(), glsl.CStr(), result.bytecode.Size());

			for (const spirv_cross::Resource& resource : res.stage_inputs)
			{
				const spirv_cross::SPIRType& spirType = compiler.get_type(resource.type_id);

				ShaderLayoutData sld;
				sld.name = ToString(compiler.get_name(resource.id));
				sld.location = compiler.get_decoration(resource.id, spv::DecorationLocation);
				UInt32 componentCount = spirType.vecsize;
				spirv_cross::SPIRType::BaseType baseType = spirType.basetype;
				sld.format = GraphicsUtility::ConvertSPIRVTypeToRenderFormat(baseType, componentCount);
				sld.size = GraphicsUtility::GetRenderFormatSize(sld.format);

				result.input.Add(sld);
			}
			break;
		}
		case RendererAPIType::Vulkan:
		{
			result.bytecode.Resize(spirvData.Size() * sizeof(UInt32));
			std::memcpy(result.bytecode.Data(), spirvData.Data(), result.bytecode.Size());

			for (const spirv_cross::Resource& resource : res.stage_inputs)
			{
				const spirv_cross::SPIRType& spirType = compiler.get_type(resource.type_id);

				ShaderLayoutData sld;
				sld.name = ToString(compiler.get_name(resource.id));
				sld.location = compiler.get_decoration(resource.id, spv::DecorationLocation);
				UInt32 componentCount = spirType.vecsize;
				spirv_cross::SPIRType::BaseType baseType = spirType.basetype;
				sld.format = GraphicsUtility::ConvertSPIRVTypeToRenderFormat(baseType, componentCount);
				sld.size = GraphicsUtility::GetRenderFormatSize(sld.format);

				result.input.Add(sld);
			}

			break;
		}
#ifdef DAYDREAM_PLATFORM_WINDOWS
		case RendererAPIType::DirectX12:
		{
			ComPtr<IDxcBlob> dxilBlob;
			ComPtr<ID3D12ShaderReflection> reflection;
			if (!CompileToDXIL(_filePath, _type, dxilBlob, _outSources)) return result;

			result.bytecode.Resize(static_cast<UInt32>(dxilBlob->GetBufferSize()));
			std::memcpy(result.bytecode.Data(), dxilBlob->GetBufferPointer(), dxilBlob->GetBufferSize());

			// Reflection Input Layout
			DxcBuffer reflectionBuffer = {};
			reflectionBuffer.Ptr = dxilBlob->GetBufferPointer();
			reflectionBuffer.Size = dxilBlob->GetBufferSize();

			HRESULT hr = utils->CreateReflection(&reflectionBuffer, IID_PPV_ARGS(reflection.GetAddressOf()));
			D3D12_SHADER_DESC shaderDesc{};
			if (SUCCEEDED(hr)) hr = reflection->GetDesc(&shaderDesc);
			if (FAILED(hr))
			{
				LogFailure("The inputs of the shader can't be read", _filePath, hr);
				return {};
			}

			// 각 입력 파라미터에 대해 순회
			for (UInt32 i = 0; i < shaderDesc.InputParameters; i++)
			{
				D3D12_SIGNATURE_PARAMETER_DESC paramDesc;
				reflection->GetInputParameterDesc(i, &paramDesc);

				ShaderLayoutData sld;
				sld.name = paramDesc.SemanticName;
				sld.location = paramDesc.SemanticIndex;
				sld.format = ConvertToRenderFormat(paramDesc);
				sld.size = GraphicsUtility::GetRenderFormatSize(sld.format);

				result.input.Add(sld);
			}

			D3D12_SHADER_INPUT_BIND_DESC bindDesc;
			for (UInt32 i = 0; i < shaderDesc.BoundResources; i++)
			{
				reflection->GetResourceBindingDesc(i, &bindDesc);

				String name = bindDesc.Name;

				D3D_SHADER_INPUT_TYPE type = bindDesc.Type;

				ShaderReflectionData sr{};
				switch (type)
				{
				case D3D_SIT_CBUFFER:
				{
					ID3D12ShaderReflectionConstantBuffer* cbuffer = reflection->GetConstantBufferByIndex(i);
					D3D12_SHADER_BUFFER_DESC cbufferDesc;
					cbuffer->GetDesc(&cbufferDesc);

					sr.name = name;
					sr.shaderResourceType = ShaderReflectionDataType::ConstantBuffer;
					sr.set = bindDesc.Space;
					sr.binding = bindDesc.BindPoint;
					sr.count = bindDesc.BindCount;
					sr.size = cbufferDesc.Size;
					result.reflection.Add(sr);
					break;
				}
				case D3D_SIT_TEXTURE:
				{
					sr.name = name;
					sr.shaderResourceType = ShaderReflectionDataType::Texture;
					sr.set = bindDesc.Space;
					sr.binding = bindDesc.BindPoint;
					sr.count = bindDesc.BindCount;
					result.reflection.Add(sr);
					break;

				}
				case D3D_SIT_STRUCTURED:
				{
					sr.name = name;
					sr.shaderResourceType = ShaderReflectionDataType::StructuredBuffer;
					sr.set = bindDesc.Space;
					sr.binding = bindDesc.BindPoint;
					sr.count = bindDesc.BindCount;
					result.reflection.Add(sr);
					break;
				}
				case D3D_SIT_SAMPLER:
				{
					sr.name = name;
					sr.shaderResourceType = ShaderReflectionDataType::Sampler;
					sr.set = bindDesc.Space;
					sr.binding = bindDesc.BindPoint;
					sr.count = bindDesc.BindCount;
					result.reflection.Add(sr);
					break;
				}
				}
			}
			break;
		}
		case RendererAPIType::DirectX11:
		{
			String target = GraphicsUtility::GetShaderTargetName(_type, "5_0");
			String entryPoint = GraphicsUtility::GetShaderEntryPointName(_type);

			String src = ConvertSPIRVtoDXBC(spirvData, _type);
			if (src.IsEmpty()) return result;

			ComPtr<ID3DBlob> shaderBlob;
			ComPtr<ID3DBlob> errorBlob;
			HRESULT hr = D3DCompile(src.CStr(), src.Size(), nullptr, nullptr, nullptr, entryPoint.CStr(), target.CStr(), 0, 0, shaderBlob.GetAddressOf(), errorBlob.GetAddressOf());

			if (FAILED(hr))
			{
				LogFailure("D3DCompile failed", _filePath, hr);
				if (errorBlob != nullptr) DAYDREAM_CORE_ERROR("{}", static_cast<const char*>(errorBlob->GetBufferPointer()));
				return result;
			}

			result.bytecode.Resize(static_cast<UInt32>(shaderBlob->GetBufferSize()));
			std::memcpy(result.bytecode.Data(), shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize());

			// Reflection Input Layout
			ComPtr<ID3D11ShaderReflection> reflection;

			hr = D3DReflect(shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), IID_PPV_ARGS(reflection.GetAddressOf()));

			// 셰이더 입력 시그니처 정보 얻기
			D3D11_SHADER_DESC shaderDesc{};
			if (SUCCEEDED(hr)) hr = reflection->GetDesc(&shaderDesc);
			if (FAILED(hr))
			{
				LogFailure("The inputs of the shader can't be read", _filePath, hr);
				return {};
			}

			for (UINT i = 0; i < shaderDesc.InputParameters; i++)
			{
				D3D11_SIGNATURE_PARAMETER_DESC paramDesc;
				reflection->GetInputParameterDesc(i, &paramDesc);

				ShaderLayoutData sld;
				sld.name = paramDesc.SemanticName;
				sld.location = paramDesc.SemanticIndex;
				sld.format = ConvertToRenderFormat(paramDesc);
				sld.size = GraphicsUtility::GetRenderFormatSize(sld.format);

				result.input.Add(sld);
			}
			break;
		}
#endif // DAYDREAM_PLATFORM_WINDOWS
		}


		if (API != RendererAPIType::DirectX12)
		{
			for (const spirv_cross::Resource& resource : used.uniform_buffers)
			{
				ShaderReflectionData sr{};
				sr.name = ToString(compiler.get_name(resource.id));
				sr.shaderResourceType = ShaderReflectionDataType::ConstantBuffer;
				sr.set = compiler.get_decoration(resource.id, spv::DecorationDescriptorSet);
				
				sr.binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
				sr.size = compiler.get_declared_struct_size(compiler.get_type(resource.type_id));

				result.reflection.Add(sr);
			}

			for (const spirv_cross::Resource& resource : used.storage_buffers)
			{
				ShaderReflectionData sr{};
				sr.name = ToString(compiler.get_name(resource.id));
				sr.shaderResourceType = ShaderReflectionDataType::StructuredBuffer;
				sr.set = compiler.get_decoration(resource.id, spv::DecorationDescriptorSet);
				sr.binding = compiler.get_decoration(resource.id, spv::DecorationBinding);
				sr.count = 1;

				result.reflection.Add(sr);
			}

			for (const spirv_cross::Resource& resource : used.sampled_images)
			{
				ShaderReflectionData sr{};
				sr.name = ToString(compiler.get_name(resource.id));
				sr.shaderResourceType = ShaderReflectionDataType::Texture;
				sr.set = compiler.get_decoration(resource.id, spv::DecorationDescriptorSet);
				sr.binding = compiler.get_decoration(resource.id, spv::DecorationBinding);

				const auto& type = compiler.get_type(resource.type_id);
				UInt32 count = 1;
				if (!type.array.empty())
				{
					count = type.array[0];
				}
				sr.count = count;

				result.reflection.Add(sr);
			}
		}

		for (const spirv_cross::Resource& resource : res.stage_outputs)
		{
			const spirv_cross::SPIRType& spirType = compiler.get_type(resource.type_id);

			ShaderLayoutData sld;
			sld.name = ToString(compiler.get_name(resource.id));
			sld.location = compiler.get_decoration(resource.id, spv::DecorationLocation);
			UInt32 componentCount = spirType.vecsize;
			spirv_cross::SPIRType::BaseType baseType = spirType.basetype;
			sld.format = GraphicsUtility::ConvertSPIRVTypeToRenderFormat(baseType, componentCount);
			sld.size = GraphicsUtility::GetRenderFormatSize(sld.format);

			result.output.Add(sld);
		}

		return result;
	}

	ShaderCache ShaderCompileHelper::CompileFile(const Path& _filePath)
	{
		ShaderCache cache;
		for (ShaderType type : FindStages(_filePath))
		{
			cache.stages.Add(CompileAndReflect(_filePath, type, cache.sources));
			if (cache.stages.Last().bytecode.IsEmpty()) return ShaderCache();
		}
		return cache;
	}

	Array<ShaderType> ShaderCompileHelper::FindStages(const Path& _filePath)
	{
		Array<ShaderType> stages;

		DxcComPtr<IDxcBlobEncoding> sourceBlob;
		HRESULT hr = LoadSourceFile(utils.Get(), _filePath, sourceBlob.GetAddressOf());
		if (FAILED(hr))
		{
			LogFailure("The shader can't be read", _filePath, hr);
			return stages;
		}

		DxcBuffer sourceBuffer{};
		sourceBuffer.Ptr = sourceBlob->GetBufferPointer();
		sourceBuffer.Size = sourceBlob->GetBufferSize();
		sourceBuffer.Encoding = DXC_CP_UTF8;

		// Preprocess only: this pulls in the includes and removes comments and disabled code.
		WideString fileName = _filePath.ToWString();
		LPCWSTR args[] = { fileName.CStr(), L"-P" };
		Array<ShaderSourceFile> sources;
		IncludeHandler includeHandler(utils.Get(), sources);

		DxcComPtr<IDxcResult> result;
		hr = compiler->Compile(&sourceBuffer, args, (UINT32)std::size(args), &includeHandler, IID_PPV_ARGS(&result));
		if (FAILED(hr))
		{
			LogFailure("The shader can't be preprocessed", _filePath, hr);
			return stages;
		}

		DxcComPtr<IDxcBlobUtf8> errors;
		result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);
		if (errors && errors->GetStringLength() > 0)
		{
			DAYDREAM_CORE_ERROR("{0}", errors->GetStringPointer());
		}

		DxcComPtr<IDxcBlobUtf8> preprocessed;
		result->GetOutput(DXC_OUT_HLSL, IID_PPV_ARGS(&preprocessed), nullptr);
		if (!preprocessed) return stages;

		const StringView source(preprocessed->GetStringPointer(), static_cast<UInt32>(preprocessed->GetStringLength()));
		for (ShaderType type : { ShaderType::Vertex, ShaderType::Hull, ShaderType::Domain, ShaderType::Geometry, ShaderType::Pixel, ShaderType::Compute })
		{
			if (HasFunction(source, GraphicsUtility::GetShaderEntryPointName(type))) stages.Add(type);
		}
		if (stages.IsEmpty())
		{
			DAYDREAM_CORE_ERROR("No entry point like VSMain or PSMain in {0}", _filePath.ToString());
		}
		return stages;
	}

	UInt64 ShaderCompileHelper::HashSource(const Path& _filePath)
	{
		FileReader reader(_filePath);
		String source(static_cast<UInt32>(reader.GetRemaining()), '\0');
		reader.Read(source.Data(), source.Size());
		return XXH64(source.CStr(), source.Size(), 0);
	}

	bool ShaderCompileHelper::LoadCache(const Path& _cachePath, ShaderCache& _outCache)
	{
		FileReader reader(_cachePath);
		if (!reader.IsOpened() || !_outCache.Load(reader)) return false;

		// Compares the content, not the file times: git sets those to the time of the checkout.
		for (const ShaderSourceFile& source : _outCache.sources)
		{
			if (HashSource(source.path) != source.hash) return false;
		}
		return true;
	}

	void ShaderCompileHelper::SaveCache(const Path& _cachePath, const ShaderCache& _cache)
	{
		FileWriter writer(_cachePath);

		_cache.Save(writer);
		writer.Close();
	}

	String ShaderCompileHelper::GenerateShaderCacheFileName(const Path& _hlslPath) const
	{
		String result = _hlslPath.GetFileNameWithoutExt();
		return result + "_" + GraphicsUtility::GetAPIString(API) + ".ddshader";
	}
}
