#pragma once

#include "yaml-cpp/yaml.h"
#include "Base/Base.h"

// yaml-cpp가 엔진의 String을 읽고 쓸 수 있게 한다. yaml-cpp 헤더 대신 이 파일을 포함할 것
namespace YAML
{
	template <>
	struct convert<Daydream::String>
	{
		static Node encode(const Daydream::String& _string) { return Node(_string.CStr()); }

		static bool decode(const Node& _node, Daydream::String& _outString)
		{
			if (!_node.IsScalar()) return false;
			_outString = Daydream::ToString(_node.Scalar());
			return true;
		}
	};

	inline Emitter& operator<<(Emitter& _emitter, const Daydream::String& _string)
	{
		return _emitter.Write(_string.CStr(), _string.Size());
	}
}

namespace Daydream
{
	// YAML::LoadFile은 한글 경로를 열지 못하므로 이것을 쓸 것. 파일이 없으면 YAML::LoadFile처럼 YAML::BadFile을 던진다
	inline YAML::Node LoadYamlFile(const Path& _path)
	{
		String text;
		if (!FileSystem::ReadWholeFile(_path, text)) throw YAML::BadFile(_path.ToString().CStr());
		return YAML::Load(text.CStr());
	}

	inline bool SaveYamlFile(const Path& _path, const YAML::Node& _node)
	{
		YAML::Emitter out;
		out << _node;
		return FileSystem::MakeTextFile(_path, out.c_str());
	}
}
