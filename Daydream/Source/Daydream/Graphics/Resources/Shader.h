#pragma once

#include "Base/StringID.h"
#include "Daydream/Enum/RendererEnums.h"
#include "Daydream/Asset/Asset.h"

namespace Daydream
{
	struct ShaderLayoutData
	{
		String name;          
		UInt32 location = 0;      
		RenderFormat format = RenderFormat::UNKNOWN;  
		UInt64 size = 0;          

		void Save(FileWriter& _writer) const
		{
			_writer.Write(name);
			_writer.Write(location);
			_writer.Write(format);
			_writer.Write(size);
		}

		void Load(FileReader& _reader)
		{
			_reader.Read(name);
			_reader.Read(location);
			_reader.Read(format);
			_reader.Read(size);
		}
	};

	struct ShaderReflectionData
	{
		StringID name;
		UInt32 set;
		UInt32 binding;
		UInt32 count;
		UInt64 size;
		ShaderStage stages = ShaderStage::None; // not saved, comes from the shader it belongs to
		ShaderReflectionDataType shaderResourceType;
		RenderFormat format; // only for input layouts

		void Save(FileWriter& _writer) const
		{
			_writer.Write(name.ToString()); // 번호는 실행할 때마다 달라질 수 있다
			_writer.Write(set);
			_writer.Write(binding);
			_writer.Write(count);
			_writer.Write(shaderResourceType);
			_writer.Write(format);
		}

		void Load(FileReader& _reader)
		{
			String nameText;
			_reader.Read(nameText);
			name = nameText;
			_reader.Read(set);
			_reader.Read(binding);
			_reader.Read(count);
			_reader.Read(shaderResourceType);
			_reader.Read(format);

		}
	};

	// A file the compiler read: the shader itself or one of its includes.
	struct ShaderSourceFile
	{
		String path;
		UInt64 hash = 0;

		void Save(FileWriter& _writer) const
		{
			_writer.Write(path);
			_writer.Write(hash);
		}

		void Load(FileReader& _reader)
		{
			_reader.Read(path);
			_reader.Read(hash);
		}
	};

	// Each element saves and loads itself.
	template<typename T>
	void SaveArray(FileWriter& _writer, const Array<T>& _array)
	{
		_writer.Write((UInt64)_array.Size());
		for (const T& element : _array)
		{
			element.Save(_writer);
		}
	}

	template<typename T>
	void LoadArray(FileReader& _reader, Array<T>& _outArray)
	{
		const UInt64 count = _reader.ReadCount();
		for (UInt64 i = 0; i < count && _reader.IsValid(); i++)
		{
			_outArray.Emplace().Load(_reader);
		}
	}

	// One compiled stage of a shader file.
	struct ShaderCompileResult
	{
		ShaderType type = ShaderType::None;
		Array<ShaderLayoutData> input;
		Array<ShaderLayoutData> output;
		Array<ShaderReflectionData> reflection;
		Array<UInt8> bytecode;

		void Save(FileWriter& _writer) const
		{
			_writer.Write(type);
			SaveArray(_writer, input);
			SaveArray(_writer, output);
			SaveArray(_writer, reflection);
			_writer.Write((UInt64)bytecode.Size());
			_writer.Write(bytecode.Data(), (UInt64)bytecode.Size());
		}

		void Load(FileReader& _reader)
		{
			_reader.Read(type);
			LoadArray(_reader, input);
			LoadArray(_reader, output);
			LoadArray(_reader, reflection);
			bytecode.Resize(static_cast<UInt32>(_reader.ReadCount()));
			_reader.Read(bytecode.Data(), bytecode.Size());
		}
	};

	// Content of a cache file: all stages of one .hlsl file and the files they were compiled from.
	struct ShaderCache
	{
		static constexpr UInt32 FileMagic = 0x43534444; // "DDSC"
		// Raise it when the file layout or the compile options change. Older caches are then compiled again.
		static constexpr UInt32 FileVersion = 3;

		Array<ShaderSourceFile> sources;
		Array<ShaderCompileResult> stages;

		void Save(FileWriter& _writer) const
		{
			_writer.Write(FileMagic);
			_writer.Write(FileVersion);
			SaveArray(_writer, sources);
			SaveArray(_writer, stages);
		}

		// Returns false if the file is broken or was written by another version.
		bool Load(FileReader& _reader)
		{
			UInt32 magic = 0;
			UInt32 version = 0;
			_reader.Read(magic);
			_reader.Read(version);
			if (magic != FileMagic || version != FileVersion) return false;

			LoadArray(_reader, sources);
			LoadArray(_reader, stages);
			return _reader.IsValid();
		}
	};

	// A single stage on the GPU.
	class Shader
	{
	public:
		virtual ~Shader() = default;

		bool Load(const ShaderCompileResult& _result);
		ShaderType GetType() const { return shaderType; }

		const Array<ShaderLayoutData>& GetShaderInputData() const { return input; }
		const Array<ShaderLayoutData>& GetShaderOutputData() const { return output; }
		const Array<ShaderReflectionData>& GetShaderReflectionData() const { return reflection; }

		static SharedPtr<Shader> Create(const ShaderType& _type);
	protected:
		virtual bool CreateNativeShader(const Array<UInt8>& _bytecode) = 0;

		ShaderType shaderType;
		Array<ShaderReflectionData> reflection;
		Array<ShaderLayoutData> input;
		Array<ShaderLayoutData> output;
	};

	// A .hlsl file. It has one stage for each entry point in it: VSMain, PSMain and so on.
	class ShaderFile : public Asset
	{
	public:
		ASSET_CLASS_TYPE(Shader);

		// Returns nullptr if the file has no such stage.
		Shader* GetStage(ShaderType _type) const;
		const Array<SharedPtr<Shader>>& GetStages() const { return stages; }

		// Returns nullptr if a stage can't be created.
		static SharedPtr<ShaderFile> Create(const ShaderCache& _cache);
	private:
		Array<SharedPtr<Shader>> stages;
	};
}
