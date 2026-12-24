#pragma once

#include <functional>    // std::hash

#include "Base/Wrappers.h"

namespace Daydream
{
	// 문자열을 가리키는 번호. 같은 문자열은 항상 같은 번호라서, 비교와 복사가 정수 하나로 끝난다.
	// 셰이더 변수 이름처럼 종류가 정해져 있고 자주 비교하는 이름에 쓴다. 대소문자를 구분한다.
	//
	//   static const StringID World = "World";    // 자주 쓰는 이름은 한 번만 만들어 둔다
	//   if (binding.name == World) ...
	//
	// 주의
	//   - 문자열로 만들 때마다 표에서 찾는다. 매 프레임 여러 번 지나는 곳에서는 위처럼 만들어 두고 쓸 것
	//   - 한 번 쓴 문자열은 프로그램이 끝날 때까지 남는다. 매번 달라지는 문자열은 넣지 말 것
	//   - 번호는 실행할 때마다 달라질 수 있다. 파일에는 ToString()을 저장할 것
	//
	// 어느 스레드에서나 만들고 읽을 수 있다
	class StringID
	{
	public:
		StringID() = default;    // 빈 문자열
		StringID(StringView _text);
		StringID(const String& _text);
		StringID(const char* _text);

		bool operator==(const StringID& _other) const = default;

		bool IsEmpty() const { return index == 0; }
		const String& ToString() const;    // 프로그램이 끝날 때까지 유효하다

	private:
		friend struct std::hash<StringID>;

		UInt32 index = 0;
	};
}

template<>
struct std::hash<Daydream::StringID>
{
	std::size_t operator()(const Daydream::StringID& _id) const noexcept
	{
		return std::hash<Daydream::UInt32>{}(_id.index);
	}
};
