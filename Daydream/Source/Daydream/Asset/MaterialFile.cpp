#include "DaydreamPCH.h"
#include "MaterialFile.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 MaterialVersion = 1;
	}

	DataValue WriteMaterial(const MaterialFile& _material)
	{
		DataValue textures = DataValue::MakeObject();
		for (const auto& [slot, texture] : _material.textures)
		{
			textures.Set(slot, texture.IsValid() ? DataValue(texture.ToString()) : DataValue());
		}

		DataValue data;
		data.Set("version", MaterialVersion);
		data.Set("shaderPipeline", _material.shaderPipeline);
		data.Set("textures", Move(textures));
		return data;
	}

	bool ReadMaterial(const DataValue& _data, MaterialFile& _outMaterial, String& _outError)
	{
		const auto fail = [&_outError](StringView _message)
			{
				_outError = _message;
				return false;
			};

		if (_data.GetType() != DataValue::Type::Object) return fail("a material must be an object");
		if (_data.Find("version").AsUInt() != MaterialVersion) return fail("version must be " + ToString(MaterialVersion));
		for (UInt32 i = 0; i < _data.GetSize(); i++)
		{
			const String& key = _data.GetKey(i);
			if (key != "version" && key != "shaderPipeline" && key != "textures") return fail(key + " is unknown");
		}

		MaterialFile material;
		material.shaderPipeline = _data.Find("shaderPipeline").AsString();
		if (material.shaderPipeline.IsEmpty()) return fail("shaderPipeline must be the name of a shader pipeline");

		const DataValue& textures = _data.Find("textures");
		if (!textures.IsNull() && textures.GetType() != DataValue::Type::Object) return fail("textures must be an object");
		for (UInt32 i = 0; i < textures.GetSize(); i++)
		{
			MaterialFile::TextureEntry entry;
			entry.slot = textures.GetKey(i);
			const DataValue& handle = textures.At(i);
			if (!handle.IsNull() && (handle.GetType() != DataValue::Type::String || !AssetHandle::Parse(handle.AsString(), entry.texture)))
			{
				return fail("textures." + entry.slot + " must be the handle of an asset or null");
			}
			material.textures.Add(Move(entry));
		}

		_outMaterial = Move(material);
		return true;
	}
}
