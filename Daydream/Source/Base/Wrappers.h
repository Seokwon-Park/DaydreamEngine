#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "DreamSTL/UniquePtr.h"
#include "DreamSTL/SharedPtr.h"
#include "DreamSTL/Function.h"
#include "DreamSTL/Optional.h"
#include "DreamSTL/String.h"
#include "DreamSTL/ToString.h"
#include "DreamSTL/Utility.h"

namespace Daydream
{
	// 타입만 바꾸는 함수. 실제로 옮기는 것은 이동 생성자와 이동 대입이다
	using DreamSTL::Move;
	using DreamSTL::Forward;

	using DreamSTL::Swap;   // 두 값을 맞바꾼다

	// 값이 있거나 없다. 없는 상태는 {}로 쓴다
	using DreamSTL::Optional;

	template <typename T1, typename T2>
	using Pair = std::pair<T1, T2>;

	template <typename T1, typename T2>
	constexpr Pair<T1, T2> MakePair(T1&& _first, T2&& _second)
	{
		return std::make_pair<T1, T2>(Forward<T1>(_first), Forward<T2>(_second));
	}

	using Byte = std::byte;

	// DreamSTL의 String. 15자까지는 할당하지 않는다. 찾는 함수는 못 찾으면 InvalidIndex를 돌려준다
	using DreamSTL::String;
	using DreamSTL::StringView;
	using DreamSTL::ToString; // 숫자를 문자열로
	using WideString = std::wstring;

	// 라이브러리와 주고받는 곳에서만 쓴다. 엔진 안에서는 String과 StringView를 쓸 것
	inline String ToString(std::string_view _view) { return String(_view.data(), static_cast<String::SizeType>(_view.size())); }
	inline std::string_view ToStdView(StringView _view) { return std::string_view(_view.Data(), _view.Size()); }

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