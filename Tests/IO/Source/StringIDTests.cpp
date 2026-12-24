#include "DaydreamPCH.h"

#include <atomic>
#include <thread>
#include <vector>

#include "Base/Container/HashMap.h"
#include "Base/StringID.h"
#include "TestFramework.h"

using namespace Daydream;

// main보다 먼저 만들어져도 된다
static const StringID GlobalID = "Global";

static_assert(sizeof(StringID) == 4);
static_assert(std::is_trivially_copyable_v<StringID>);

TEST(StringID, SameTextIsSameID)
{
	const String text = "World";
	const StringID id = "World";
	CHECK(id == StringID(text));
	CHECK(id == StringID(StringView("WorldMatrix", 5)));    // 끝에 '\0'이 없는 문자열
	CHECK(id == "World");
	CHECK(id != "Camera");
	CHECK(id != "world");
	CHECK(GlobalID == "Global");
	CHECK(GlobalID.ToString() == "Global");
}

TEST(StringID, Empty)
{
	CHECK(StringID().IsEmpty());
	CHECK(StringID() == "");
	CHECK(StringID(StringView()) == StringID());
	CHECK(StringID().ToString() == "");
	CHECK(!StringID("a").IsEmpty());
}

TEST(StringID, KeepsItsOwnCopy)
{
	StringID id;
	{
		String text = "a temporary text that is longer than the small buffer";
		id = text;
		text = "changed";
	}
	CHECK(id.ToString() == "a temporary text that is longer than the small buffer");
	CHECK(StringID("\xED\x95\x9C\xEA\xB8\x80").ToString() == "\xED\x95\x9C\xEA\xB8\x80");
}

TEST(StringID, StringStaysInPlace)
{
	const StringID id = "Stays";
	const String* address = &id.ToString();
	const char* characters = address->CStr();
	for (int i = 0; i < 5000; ++i) [[maybe_unused]] const StringID added = "Stays" + ToString(i);

	CHECK(&id.ToString() == address);
	CHECK(id.ToString().CStr() == characters);
	CHECK(id == "Stays");
	CHECK(StringID("Stays4999").ToString() == "Stays4999");
}

TEST(StringID, HashMapKey)
{
	HashMap<StringID, int> map;
	map.Add("Camera", 1);
	map.Add("Lights", 2);
	CHECK(map["Camera"] == 1);
	CHECK(map.Contains("Lights"));
	CHECK(!map.Contains("World"));
}

TEST(StringID, ManyThreads)
{
	constexpr int ThreadCount = 8;
	constexpr int NameCount = 2000;
	std::vector<std::vector<StringID>> ids(ThreadCount, std::vector<StringID>(NameCount));
	std::atomic<int> wrongCount = 0;

	std::vector<std::thread> threads;
	for (int t = 0; t < ThreadCount; ++t)
	{
		threads.emplace_back([&, t]
			{
				// 모든 스레드가 같은 이름을 서로 다른 순서로 만든다
				for (int i = 0; i < NameCount; ++i)
				{
					const int name = (i * 7 + t * 251) % NameCount;
					const String text = "Thread" + ToString(name);
					ids[t][name] = text;
					if (ids[t][name].ToString() != text) ++wrongCount;
				}
			});
	}
	for (std::thread& thread : threads) thread.join();

	CHECK(wrongCount == 0);
	for (int t = 1; t < ThreadCount; ++t) CHECK(ids[t] == ids[0]);
}
