#pragma once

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
		String name;
		UInt32 set;
		UInt32 binding;
		UInt32 count;
		UInt64 size;
		ShaderType shaderType;
		ShaderReflectionDataType shaderResourceType;
		RenderFormat format; // only for input layouts

		void Save(FileWriter& _writer) const
		{
			_writer.Write(name);
			_writer.Write(set);
			_writer.Write(binding);
			_writer.Write(count);
			_writer.Write(shaderResourceType);
			_writer.Write(format);
		}

		void Load(FileReader& _reader)
		{
			_reader.Read(name);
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

	struct ShaderCompileResult
	{
		static constexpr UInt32 FileMagic = 0x43534444; // "DDSC"
		// Raise it when the file layout or the compile options change. Older caches are then compiled again.
		static constexpr UInt32 FileVersion = 2;

		Array<ShaderSourceFile> sources;
		Array<ShaderLayoutData> input;
		Array<ShaderLayoutData> output;
		Array<ShaderReflectionData> reflection;
		Array<UInt8> bytecode;

		void Save(FileWriter& _writer) const
		{
			_writer.Write(FileMagic);
			_writer.Write(FileVersion);

			_writer.Write((UInt64)sources.size());
			for (const ShaderSourceFile& data : sources)
			{
				data.Save(_writer);
			}

			_writer.Write((UInt64)input.size());
			for (const ShaderLayoutData& data : input)
			{
				data.Save(_writer);
			}

			_writer.Write((UInt64)output.size());
			for (const ShaderLayoutData& data : output)
			{
				data.Save(_writer);
			}

			_writer.Write((UInt64)reflection.size());
			for (const ShaderReflectionData& data : reflection)
			{
				data.Save(_writer);
			}

			_writer.Write((UInt64)bytecode.size());
			_writer.Write(bytecode.data(), (UInt64)bytecode.size());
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
			LoadArray(_reader, input);
			LoadArray(_reader, output);
			LoadArray(_reader, reflection);

			bytecode.resize(_reader.ReadCount());
			_reader.Read(bytecode.data(), bytecode.size());
			return _reader.IsValid();
		}

	private:
		template<typename T>
		static void LoadArray(FileReader& _reader, Array<T>& _outArray)
		{
			const UInt64 count = _reader.ReadCount();
			for (UInt64 i = 0; i < count && _reader.IsValid(); i++)
			{
				_outArray.emplace_back().Load(_reader);
			}
		}
	};

	class Shader : public Asset
	{
	public:
		ASSET_CLASS_TYPE(Shader);
		virtual ~Shader() = default;

		// Returns false if there is no cache or one of its source files changed. It has to be compiled then.
		bool LoadCache(const Path& _cachePath);
		ShaderType GetType() const { return shaderType; }

		const Array<ShaderLayoutData>& GetShaderInputData() const { return input; }
		const Array<ShaderLayoutData>& GetShaderOutputData() const { return output; }
		const Array<ShaderReflectionData>& GetShaderReflectionData() const { return reflection; }

		static Shared<Shader> Create(const ShaderType& _type);
	protected:
		virtual bool CreateNativeShader(const Array<UInt8>& _bytecode) = 0;

		ShaderType shaderType;
		Array<ShaderReflectionData> reflection;
		Array<ShaderLayoutData> input;
		Array<ShaderLayoutData> output;
	};

}