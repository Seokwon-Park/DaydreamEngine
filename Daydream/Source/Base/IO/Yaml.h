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
