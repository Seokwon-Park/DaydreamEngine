#pragma once

#include <vector>

#include "DreamSTL/Array.h"

namespace Daydream
{
	using DreamSTL::Array;

	// For data that comes from outside the engine, such as the std::vector a library returns.
	template<typename T>
	Array<T> ToArray(const T* _data, size_t _count)
	{
		Array<T> result;
		result.Reserve(static_cast<UInt32>(_count));
		for (size_t i = 0; i < _count; i++) result.Add(_data[i]);
		return result;
	}

	template<typename T>
	Array<T> ToArray(const std::vector<T>& _vector)
	{
		return ToArray(_vector.data(), _vector.size());
	}
}
