#include "DaydreamPCH.h"
#include "UUID.h"

namespace Daydream
{
	AssetHandle::AssetHandle()
		:uuid()
	{
	}

	AssetHandle::AssetHandle(const String& _string)
	{
		uuid = uuids::uuid::from_string(ToStdView(_string)).value();
	}

	AssetHandle::AssetHandle(const uuids::uuid& _other)
	{
	}

	String AssetHandle::ToString() const
	{
		return Daydream::ToString(uuids::to_string(uuid));
	}

	AssetHandle AssetHandle::StringToUUID(const String& _string) const
	{
		return AssetHandle(_string);
	}

	bool AssetHandle::IsValid() const
	{
		return !uuid.is_nil();
	}

	bool AssetHandle::operator==(const AssetHandle& _other) const
	{
		return uuid == _other.uuid;
	}

	bool AssetHandle::operator!=(const AssetHandle& _other) const
	{
		return uuid == _other.uuid;
	}

	bool AssetHandle::operator<(const AssetHandle& _other) const
	{
		return uuid < _other.uuid;
	}

	AssetHandle AssetHandle::Generate()
	{
		AssetHandle handle;
		handle.uuid = GenerateUUID();
		return handle;
	}

	uuids::uuid AssetHandle::GenerateUUID()
	{
		static uuids::uuid_system_generator gen;
		return gen(); 
	}
}
