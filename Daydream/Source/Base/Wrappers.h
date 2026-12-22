#pragma once

#include <memory>
#include <type_traits>
#include <string>
#include <string_view>
#include <functional>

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

	// Unique의 삭제자. 보통은 바로 삭제하지만, 타입에 DeferredDestroy가 있으면 거기에 맡긴다
	// (GPU가 아직 쓰고 있을 수 있는 버퍼, 텍스처, 텍스처 뷰)
	template<typename T>
	struct UniqueDelete
	{
		constexpr UniqueDelete() noexcept = default;

		// Unique<Derived> -> Unique<Base>
		template<typename U> requires std::is_convertible_v<U*, T*>
		constexpr UniqueDelete(const UniqueDelete<U>&) noexcept {}

		constexpr void operator()(T* _object) const
		{
			static_assert(sizeof(T) > 0, "Cannot delete an incomplete type");
			if constexpr (requires { T::DeferredDestroy(_object); })
			{
				T::DeferredDestroy(_object);
			}
			else
			{
				delete _object;
			}
		}
	};

	template<typename T>
	using Unique = std::unique_ptr<T, UniqueDelete<T>>;

	template<typename T, typename ... Args>
	constexpr Unique<T> MakeUnique(Args&& ... _args)
	{
		return Unique<T>(new T(std::forward<Args>(_args)...));
	}

	template<typename T>
	using Shared = std::shared_ptr<T>;

	template<typename T, typename ... Args>
	constexpr Shared<T> MakeShared(Args&& ... _args)
	{
		return std::make_shared<T>(std::forward<Args>(_args)...);
	}

	template<typename T>
	using FunctionPtr = std::function<T>;
}