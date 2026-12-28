#include "DaydreamPCH.h"
#include "AssetMetadata.h"

namespace Daydream
{
	namespace
	{
		constexpr UInt32 MetadataVersion = 1;
	}

	Path GetMetadataPath(const Path& _assetPath)
	{
		Path path = _assetPath;
		path += ".ddmeta";
		return path;
	}

	DataValue WriteMetadata(const AssetMetadata& _metadata)
	{
		DataValue data;
		data.Set("version", MetadataVersion);
		data.Set("handle", _metadata.handle.ToString());
		if (!_metadata.meshes.IsEmpty())
		{
			DataValue meshes;
			for (const AssetMetadata::MeshEntry& mesh : _metadata.meshes) meshes.Set(mesh.name, mesh.handle.ToString());
			data.Set("meshes", Move(meshes));
		}
		return data;
	}

	bool ReadMetadata(const DataValue& _data, AssetMetadata& _outMetadata, String& _outError)
	{
		const auto fail = [&_outError](StringView _message)
			{
				_outError = _message;
				return false;
			};
		const auto readHandle = [](const DataValue& _value, AssetHandle& _outHandle)
			{
				return _value.GetType() == DataValue::Type::String && AssetHandle::Parse(_value.AsString(), _outHandle) && _outHandle.IsValid();
			};

		if (_data.GetType() != DataValue::Type::Object) return fail("metadata must be an object");
		if (_data.Find("version").AsUInt() != MetadataVersion) return fail("version must be " + ToString(MetadataVersion));
		for (UInt32 i = 0; i < _data.GetSize(); i++)
		{
			const String& key = _data.GetKey(i);
			if (key != "version" && key != "handle" && key != "meshes") return fail(key + " is unknown");
		}

		AssetHandle handle;
		if (!readHandle(_data.Find("handle"), handle)) return fail("handle must be the handle of an asset");

		Array<AssetMetadata::MeshEntry> meshes;
		const DataValue& meshData = _data.Find("meshes");
		if (!meshData.IsNull() && meshData.GetType() != DataValue::Type::Object) return fail("meshes must be an object");
		for (UInt32 i = 0; i < meshData.GetSize(); i++)
		{
			AssetMetadata::MeshEntry mesh;
			mesh.name = meshData.GetKey(i);
			if (!readHandle(meshData.At(i), mesh.handle)) return fail("meshes." + mesh.name + " must be the handle of an asset");
			meshes.Add(Move(mesh));
		}

		_outMetadata.handle = handle;
		_outMetadata.meshes = Move(meshes);
		return true;
	}
}
