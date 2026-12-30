#include "DaydreamPCH.h"

#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <limits>
#include <random>
#include <string>

#include "Base/Data/DataFile.h"
#include "Base/Data/Json.h"
#include "Base/IO/FileSystem.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

static DataValue Read(StringView _text)
{
	DataValue value;
	String error;
	CHECK(ReadJson(_text, value, error));
	CHECK(error == "");
	return value;
}

static String ReadError(StringView _text)
{
	DataValue value;
	String error;
	CHECK(!ReadJson(_text, value, error));
	return error;
}

static String Write(const DataValue& _value)
{
	String text, error;
	CHECK(WriteJson(_value, text, error));
	CHECK(error == "");
	return text;
}

static String WriteError(const DataValue& _value)
{
	String text = "old", error;
	CHECK(!WriteJson(_value, text, error));
	CHECK(text == "");
	return error;
}

TEST(DataValue, Build)
{
	DataValue value;
	CHECK(value.IsNull());
	value.Set("number", 1);
	value.Set("text", "a");
	value.Set("yes", true);
	value.Set("number", 2.5);   // 자리는 그대로 두고 값만 바꾼다

	CHECK(value.GetType() == DataValue::Type::Object);
	REQUIRE(value.GetSize() == 3u);
	CHECK(value.GetKey(0) == "number");
	CHECK(value.GetKey(2) == "yes");
	CHECK(value.Find("number").AsNumber() == 2.5);
	CHECK(value.Find("text").AsString() == "a");
	CHECK(value.Find("yes").AsBool());

	CHECK(!value.TryAdd("text", "b"));
	CHECK(value.Find("text").AsString() == "a");
	CHECK(value.TryAdd("other", DataValue()));
	CHECK(!value.TryAdd("other", 1));   // null이라도 이미 있는 이름이다
	CHECK(!value.Has("other"));

	DataValue list;
	list.Add(1);
	list.Add("two");
	CHECK(list.GetType() == DataValue::Type::List);
	CHECK(list.GetSize() == 2u);
	CHECK(list.At(1).AsString() == "two");
}

TEST(DataValue, MissingValues)
{
	const DataValue value = Read(R"({ "a": [1, "text", -1, 1.5, 5000000000] })");
	CHECK(value.Find("none").At(3).Find("x").IsNull());
	CHECK(value.Find("a").At(9).IsNull());
	CHECK(value.Find("a").At(1).AsNumber(7.0) == 7.0);
	CHECK(value.Find("a").At(0).AsString() == "");
	CHECK(value.Find("a").At(0).AsUInt(9) == 1u);
	CHECK(value.Find("a").At(2).AsUInt(9) == 9u);
	CHECK(value.Find("a").At(3).AsUInt(9) == 9u);
	CHECK(value.Find("a").At(4).AsUInt(9) == 9u);
	CHECK(value.Find("a").At(0).AsBool(true));
}

TEST(Json, WriteLayout)
{
	DataValue child;
	child.Set("position", DataValue::MakeList({ 0.1f, -2.0f, 3 }));
	child.Set("empty", DataValue::MakeObject());
	child.Set("nothing", DataValue());

	DataValue list;
	list.Add(child);
	list.Add(false);

	DataValue value;
	value.Set("version", 1);
	value.Set("items", list);
	value.Set("none", DataValue::MakeList());

	CHECK(Write(value) ==
		"{\n"
		"\t\"version\": 1,\n"
		"\t\"items\": [\n"
		"\t\t{\n"
		"\t\t\t\"position\": [0.1, -2, 3],\n"
		"\t\t\t\"empty\": {},\n"
		"\t\t\t\"nothing\": null\n"
		"\t\t},\n"
		"\t\tfalse\n"
		"\t],\n"
		"\t\"none\": []\n"
		"}\n");
	CHECK(Write(Read(Write(value))) == Write(value));
}

TEST(Json, Numbers)
{
	CHECK(Write(1000000u) == "1000000\n");
	CHECK(Write(UINT32_MAX) == "4294967295\n");
	CHECK(Write(INT32_MIN) == "-2147483648\n");
	CHECK(Write(9007199254740992.0) == "9007199254740992\n");
	CHECK(Write(0.1f) == "0.1\n");
	CHECK(Write(0.1) == "0.1\n");
	CHECK(Write(-0.0f) == "-0\n");
	CHECK(std::signbit(Read("-0").AsFloat(1.0f)));
	CHECK(Read("-1.5e3").AsNumber() == -1500.0);
	CHECK(Read("2E+2").AsNumber() == 200.0);
}

// 저장하고 다시 읽은 값이 비트까지 같아야 한다
TEST(Json, FloatsStayTheSame)
{
	std::mt19937 random(1);
	UInt32 wrongFloats = 0, wrongDoubles = 0;
	for (UInt32 i = 0; i < 100000; i++)
	{
		const UInt32 bits = random();
		Float32 number;
		std::memcpy(&number, &bits, sizeof(number));
		if (std::isfinite(number))
		{
			String text, error;
			DataValue value;
			const bool isDone = WriteJson(number, text, error) && ReadJson(text, value, error);
			const Float32 result = value.AsFloat();
			if (!isDone || std::memcmp(&result, &number, sizeof(number)) != 0) wrongFloats++;
		}

		const UInt64 bigBits = (static_cast<UInt64>(random()) << 32) | random();
		Float64 bigNumber;
		std::memcpy(&bigNumber, &bigBits, sizeof(bigNumber));
		if (std::isnormal(bigNumber))
		{
			String text, error;
			DataValue value;
			const bool isDone = WriteJson(bigNumber, text, error) && ReadJson(text, value, error);
			const Float64 result = value.AsNumber();
			if (!isDone || std::memcmp(&result, &bigNumber, sizeof(bigNumber)) != 0) wrongDoubles++;
		}
	}
	CHECK(wrongFloats == 0u);
	CHECK(wrongDoubles == 0u);
}

TEST(Json, Strings)
{
	const String text = "\"\\/\n\r\t\x01\x1f 한글 😀";
	CHECK(Write(text) == "\"\\\"\\\\/\\n\\r\\t\\u0001\\u001f 한글 😀\"\n");
	CHECK(Read(Write(text)).AsString() == text);

	const String withZero(StringView("a\0b", 3));
	CHECK(Read(Write(withZero)).AsString() == withZero);

	CHECK(Read(R"("\ud55c\uae00 \ud83d\ude00")").AsString() == "한글 😀");
	CHECK(Read("\xEF\xBB\xBF 1 ").AsNumber() == 1.0);

	DataValue value;
	value.Set("키 \"1\"", 1);
	CHECK(Read(Write(value)).Find("키 \"1\"").AsNumber() == 1.0);
}

TEST(Json, WriteErrors)
{
	const Float32 infinity = std::numeric_limits<Float32>::infinity();
	CHECK(WriteError(infinity) == "the value is not a finite number");
	CHECK(WriteError(std::numeric_limits<Float64>::quiet_NaN()) == "the value is not a finite number");

	DataValue entity;
	entity.Set("range", infinity);
	DataValue value;
	value.Set("entities", DataValue::MakeList({ 1, entity }));
	CHECK(WriteError(value) == "entities[1].range is not a finite number");

	DataValue deep;
	for (UInt32 i = 0; i < 300; i++) deep = DataValue::MakeList({ deep });
	CHECK(WriteError(deep).EndsWith("is nested too deeply"));
}

TEST(Json, ReadErrors)
{
	CHECK(ReadError("") == "expected a value (line 1)");
	CHECK(ReadError("{\n\"a\": 1,\n}") == "expected a key (line 3)");
	CHECK(ReadError("[1,]") == "expected a value (line 1)");
	CHECK(ReadError("[1 2]") == "expected ',' or ']' (line 1)");
	CHECK(ReadError("{\"a\" 1}") == "expected ':' (line 1)");
	CHECK(ReadError("{\"a\": 1") == "expected ',' or '}' (line 1)");
	CHECK(ReadError("{\"a\": 1,\n\"a\": 2}") == "the key \"a\" is used twice (line 2)");
	CHECK(ReadError("1 2") == "unexpected text after the end (line 1)");
	CHECK(ReadError("\"a") == "string has no end (line 1)");
	CHECK(ReadError("\"\\q\"") == "bad escape (line 1)");
	CHECK(ReadError("\"\\ud83d\"") == "bad \\u escape (line 1)");
	CHECK(ReadError("truth") == "unknown word (line 1)");
	for (const char* number : { "-", "+1", ".5", "1.", "1e", "1e+", "01", "0x10", "nan", "inf", "-inf", "1e999" }) ReadError(number);

	String deep;
	for (UInt32 i = 0; i < 100000; i++) deep += '[';
	CHECK(ReadError(deep) == "nested too deeply (line 1)");
}

struct DataFolder
{
	DataFolder()
	{
		native = fs::canonical(fs::temp_directory_path()) / ("DaydreamDataTests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		fs::create_directories(native);
		const std::u8string text = native.u8string();
		path = Path(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size())));
	}
	~DataFolder()
	{
		std::error_code error;
		fs::remove_all(native, error);
	}

	UInt32 CountFiles() const { return FileSystem::GetDirectoryEntries(path).Size(); }

	fs::path native;
	Path path;
};

TEST(DataFile, WriteAndRead)
{
	DataFolder folder;
	const Path file = folder.path / "씬.ddscene";

	DataValue value, loaded;
	value.Set("name", "씬");
	String error;
	REQUIRE(WriteDataFile(file, value, error));
	REQUIRE(ReadDataFile(file, loaded, error));
	CHECK(loaded.Find("name").AsString() == "씬");

	value.Set("name", "b");
	REQUIRE(WriteDataFile(file, value, error));
	REQUIRE(ReadDataFile(file, loaded, error));
	CHECK(loaded.Find("name").AsString() == "b");
	CHECK(folder.CountFiles() == 1u);   // 임시 파일이 남지 않는다
}

TEST(DataFile, Errors)
{
	DataFolder folder;
	const Path file = folder.path / "a.ddscene";
	DataValue value;
	String error;

	CHECK(!ReadDataFile(file, value, error));
	CHECK(error == file.ToString() + ": cannot read the file");

	REQUIRE(FileSystem::MakeTextFile(file, "{\n1}"));
	CHECK(!ReadDataFile(file, value, error));
	CHECK(error == file.ToString() + ": expected a key (line 2)");

	// 쓸 수 없는 값이면 있던 파일을 건드리지 않는다
	String text;
	CHECK(!WriteDataFile(file, std::numeric_limits<Float32>::infinity(), error));
	CHECK(FileSystem::ReadWholeFile(file, text));
	CHECK(text == "{\n1}");
	CHECK(!WriteDataFile(folder.path / "none/a.ddscene", 1, error));
	CHECK(folder.CountFiles() == 1u);
}

TEST(FileSystem, ReplaceWholeFile)
{
	DataFolder folder;
	const Path file = folder.path / "a.txt";
	String text;

	CHECK(FileSystem::ReplaceWholeFile(file, "first, long"));
	CHECK(FileSystem::ReplaceWholeFile(file, "second"));
	CHECK(FileSystem::ReadWholeFile(file, text));
	CHECK(text == "second");

	// 쓰기 금지된 파일은 바꾸지 않고, 임시 파일도 치운다
	const fs::perms canWrite = fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write;
	fs::permissions(folder.native / "a.txt", canWrite, fs::perm_options::remove);
	CHECK(!FileSystem::ReplaceWholeFile(file, "third"));
	fs::permissions(folder.native / "a.txt", fs::perms::owner_write, fs::perm_options::add);
	CHECK(FileSystem::ReadWholeFile(file, text));
	CHECK(text == "second");
	CHECK(folder.CountFiles() == 1u);

	CHECK(!FileSystem::ReplaceWholeFile(folder.path / "none/a.txt", "a"));
	CHECK(!FileSystem::ReplaceWholeFile(folder.path, "a"));   // 폴더
	CHECK(fs::is_directory(folder.native));
}

#if !defined(_WIN32)
TEST(FileSystem, ReplaceKeepsLinkAndPermissions)
{
	DataFolder folder;
	const Path file = folder.path / "a.txt";
	REQUIRE(FileSystem::MakeTextFile(file, "first"));
	const fs::perms permissions = fs::perms::owner_read | fs::perms::owner_write | fs::perms::owner_exec;
	fs::permissions(folder.native / "a.txt", permissions);
	fs::create_symlink(folder.native / "a.txt", folder.native / "link.txt");

	String text;
	CHECK(FileSystem::ReplaceWholeFile(folder.path / "link.txt", "second"));
	CHECK(fs::is_symlink(folder.native / "link.txt"));
	CHECK(FileSystem::ReadWholeFile(file, text));
	CHECK(text == "second");
	CHECK(fs::status(folder.native / "a.txt").permissions() == permissions);
}
#endif

// 에디터가 저장하지 않은 변경이 있는지 이것으로 안다
TEST(DataValue, Equality)
{
	const auto read = [](const char* _text)
		{
			DataValue value;
			String error;
			CHECK(ReadJson(_text, value, error));
			return value;
		};
	const DataValue value = read(R"({ "a": [1, "x", null, true], "b": {} })");
	CHECK(value == read(R"({ "a": [1, "x", null, true], "b": {} })"));
	CHECK(DataValue() == DataValue());
	for (const char* other : { R"({ "a": [1, "x", null, true] })", R"({ "a": [1, "x", null, false], "b": {} })", R"({ "a": [1, "y", null, true], "b": {} })",
		R"({ "a": [2, "x", null, true], "b": {} })", R"({ "a": [1, "x", null, true], "c": {} })", R"({ "a": [1, "x", null, true], "b": [] })", R"({ "b": {}, "a": [1, "x", null, true] })", "null" })
	{
		CHECK(value != read(other));
	}
}

// 다른 프로그램에 보내는 한 줄
TEST(Json, Line)
{
	DataValue data;
	String text;
	String error;
	CHECK(ReadJson(R"({ "a": [1, 2.5, "x\ny"], "b": { "c": [], "d": {}, "e": [{ "f": null }, [true]] } })", data, error));
	CHECK(WriteJsonLine(data, text, error));
	CHECK(text == R"({"a":[1,2.5,"x\ny"],"b":{"c":[],"d":{},"e":[{"f":null},[true]]}})");
	DataValue again;
	CHECK(ReadJson(text, again, error));
	CHECK(again == data);

	data.Set("bad", std::numeric_limits<Float64>::infinity());
	CHECK(!WriteJsonLine(data, text, error));
	CHECK(text.IsEmpty());
	CHECK(error == "bad is not a finite number");
}
