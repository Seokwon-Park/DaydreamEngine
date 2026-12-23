#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "DreamSTL/UniquePtr.h"
#include "DreamSTL/SharedPtr.h"
#include "DreamSTL/Function.h"

namespace Daydream
{
	template <typename T1, typename T2>
	using Pair = std::pair<T1, T2>;

	template <typename T1, typename T2>
	constexpr Pair<T1, T2> MakePair(T1&& _first, T2&& _second)
	{
		return std::make_pair<T1, T2>(std::forward<T1>(_first), std::forward<T2>(_second));
	}

	using Byte = std::byte;
	using String = std::string;
	using StringView = std::string_view;
	using WideString = std::wstring;

	// DreamSTL의 UniquePtr. 멤버 함수도 엔진처럼 PascalCase다: Get(), Reset(), Release()
	// 버퍼, 텍스처, 텍스처 뷰는 DeferredDestroy가 있어서 삭제가 자동으로 DeletionQueue로 간다
	using DreamSTL::UniquePtr;
	using DreamSTL::MakeUnique;

	// MakeShared로 만든 객체는 DeferredDestroy가 있어도 DeletionQueue를 거치지 않고 바로 삭제된다
	using DreamSTL::SharedPtr;
	using DreamSTL::MakeShared;

	// Function은 복사할 수 있고, UniqueFunction은 이동만 되는 대신 UniquePtr을 담은 람다도 받는다
	using DreamSTL::Function;
	using DreamSTL::UniqueFunction;
}