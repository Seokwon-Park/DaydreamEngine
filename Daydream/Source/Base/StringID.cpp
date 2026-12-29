#include "DaydreamPCH.h"
#include "StringID.h"

#include "Base/Container/Array.h"
#include "Base/Container/HashMap.h"
#include "Base/Threading/Mutex.h"

namespace Daydream
{
	namespace
	{
		class StringTable
		{
		public:
			StringTable()
			{
				Add(StringView());    // 번호 0은 빈 문자열
			}

			UInt32 FindOrAdd(StringView _text)
			{
				ScopedLock lock(mutex);
				auto itr = indices.Find(_text);
				return itr != indices.end() ? itr->GetValue() : Add(_text);
			}

			const String& GetString(UInt32 _index)
			{
				ScopedLock lock(mutex);
				return *strings[_index];
			}

		private:
			UInt32 Add(StringView _text)
			{
				const UInt32 index = strings.Size();
				strings.Add(MakeUnique<String>(_text));
				indices.Add(StringView(*strings[index]), index);
				return index;
			}

			Mutex mutex;    // 찾는 시간이 짧아서 읽기/쓰기 잠금보다 빠르다
			Array<UniquePtr<String>> strings;       // 배열이 커져도 String의 주소는 그대로다
			HashMap<StringView, UInt32> indices;    // 키는 strings 안의 글자를 가리킨다
		};

		StringTable& GetTable()
		{
			// 처음 쓸 때 만들어서, 다른 전역 변수가 먼저 써도 된다.
			// 전역 변수의 소멸자가 써도 되도록 지우지 않는다
			static StringTable& table = *new StringTable;
			return table;
		}
	}

	StringID::StringID(StringView _text) : index(_text.IsEmpty() ? 0 : GetTable().FindOrAdd(_text))
	{
	}

	StringID::StringID(const String& _text) : StringID(StringView(_text))
	{
	}

	StringID::StringID(const char* _text) : StringID(StringView(_text))
	{
	}

	const String& StringID::ToString() const
	{
		return GetTable().GetString(index);
	}
}
