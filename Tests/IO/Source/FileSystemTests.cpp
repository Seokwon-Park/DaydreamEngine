#include "DaydreamPCH.h"

// 우리 구현이 맞는지 표준 라이브러리의 결과와 비교한다. 준비와 정리도 표준 라이브러리로 한다
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "Base/IO/File.h"
#include "Base/IO/FileSystem.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

static fs::path ToStd(const Path& _path)
{
	const StringView text = _path.ToString();
	return fs::path(std::u8string(text.begin(), text.end()));
}

static Path FromStd(const fs::path& _path)
{
	const std::u8string text = _path.u8string();
	return Path(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size())));
}

// 테스트마다 새로 만들고 끝나면 지우는 폴더
struct TempFolder
{
	TempFolder()
	{
		const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
		native = fs::canonical(fs::temp_directory_path()) / ("DaydreamIOTests_" + std::to_string(time));
		fs::create_directories(native);
		path = FromStd(native);
	}
	~TempFolder()
	{
		std::error_code error;
#if defined(_WIN32)
		fs::remove_all(L"\\\\?\\" + native.wstring(), error);
#else
		fs::remove_all(native, error);
#endif
	}

	fs::path native;
	Path path;
};

static void WriteStd(const fs::path& _path, const std::string& _text)
{
	std::ofstream(_path, std::ios::binary) << _text;
}

static std::vector<std::string> Sorted(const Array<Path>& _paths)
{
	std::vector<std::string> result;
	for (const Path& path : _paths) result.emplace_back(path.ToString().CStr());
	std::sort(result.begin(), result.end());
	return result;
}

TEST(FileSystem, Info)
{
	TempFolder temp;
	WriteStd(temp.native / "a.txt", "12345");

	FileInfo info;
	REQUIRE(FileSystem::GetFileInfo(temp.path / "a.txt", info));
	CHECK(!info.isDirectory && info.size == 5);
	CHECK(FileSystem::IsFile(temp.path / "a.txt") && !FileSystem::IsDirectory(temp.path / "a.txt"));
	CHECK(FileSystem::IsDirectory(temp.path) && !FileSystem::IsFile(temp.path));
	CHECK(!FileSystem::IsExist(temp.path / "none") && !FileSystem::IsExist(""));
	CHECK(!FileSystem::IsExist(temp.path / "a.txt" / "b"));
	CHECK(FileSystem::IsDirectory("."));
	CHECK(FileSystem::GetFileLastWriteTime(temp.path) == 0);
}

TEST(FileSystem, WriteTime)
{
	TempFolder temp;
	WriteStd(temp.native / "a.txt", "a");

	// 2020-01-01 00:00:00 UTC
	const auto time = std::chrono::sys_days(std::chrono::year(2020) / 1 / 1);
#if defined(_WIN32)
	fs::last_write_time(temp.native / "a.txt", std::chrono::clock_cast<std::chrono::file_clock>(time));
#else
	fs::last_write_time(temp.native / "a.txt", fs::file_time_type::clock::now() + (time - std::chrono::system_clock::now()));
#endif
	const UInt64 expected = (1577836800ull + 11644473600ull) * 10000000ull;
	const UInt64 actual = FileSystem::GetFileLastWriteTime(temp.path / "a.txt");
	const UInt64 difference = actual > expected ? actual - expected : expected - actual;
	CHECK(difference < 10000000); // 1초
}

TEST(FileSystem, UnicodeNames)
{
	TempFolder temp;
	const Path folder = temp.path / "한글 폴더";
	const Path file = folder / "é 😀.txt";
	REQUIRE(FileSystem::MakeDirectory(folder));
	REQUIRE(FileSystem::MakeTextFile(file, "내용"));
	CHECK(fs::exists(ToStd(file)));

	const Array<Path> entries = FileSystem::GetDirectoryEntries(folder);
	REQUIRE(entries.Size() == 1);
	CHECK(entries[0] == file);

	String text;
	CHECK(FileSystem::ReadWholeFile(file, text) && text == "내용");
}

TEST(FileSystem, Entries)
{
	TempFolder temp;
	fs::create_directories(temp.native / "sub/deep");
	fs::create_directories(temp.native / "empty");
	WriteStd(temp.native / "a.txt", "a");
	WriteStd(temp.native / ".hidden", "");
	WriteStd(temp.native / "sub/b.txt", "b");
	WriteStd(temp.native / "sub/deep/c.txt", "c");

	Array<Path> expected;
	for (const fs::directory_entry& entry : fs::directory_iterator(temp.native)) expected.Add(FromStd(entry.path()));
	CHECK(expected.Size() == 4);
	CHECK(Sorted(FileSystem::GetDirectoryEntries(temp.path)) == Sorted(expected));

	expected.Clear();
	for (const fs::directory_entry& entry : fs::recursive_directory_iterator(temp.native)) expected.Add(FromStd(entry.path()));
	CHECK(expected.Size() == 7);
	CHECK(Sorted(FileSystem::GetDirectoryEntriesRecursive(temp.path)) == Sorted(expected));

	Array<DirectoryEntry> entries;
	REQUIRE(FileSystem::ReadDirectory(temp.path, entries));
	for (const DirectoryEntry& entry : entries)
	{
		CHECK(entry.isDirectory == fs::is_directory(ToStd(entry.path)));
		CHECK(!entry.isLink);
	}

	CHECK(FileSystem::ReadDirectory(temp.path / "empty", entries) && entries.IsEmpty());
	CHECK(!FileSystem::ReadDirectory(temp.path / "none", entries));
	CHECK(!FileSystem::ReadDirectory(temp.path / "a.txt", entries));
	CHECK(FileSystem::GetDirectoryEntries("").IsEmpty());
}

TEST(FileSystem, ManyEntries)
{
	TempFolder temp;
	for (int i = 0; i < 1000; i++) WriteStd(temp.native / ("file_with_a_long_name_" + std::to_string(i)), "");
	CHECK(FileSystem::GetDirectoryEntries(temp.path).Size() == 1000);
}

TEST(FileSystem, MakeDirectory)
{
	TempFolder temp;
	const Path deep = temp.path / "a/b/c";
	CHECK(FileSystem::MakeDirectory(deep));
	CHECK(fs::is_directory(ToStd(deep)));
	CHECK(FileSystem::MakeDirectory(deep)); // 이미 있어도 성공

	WriteStd(temp.native / "file", "");
	CHECK(!FileSystem::MakeDirectory(temp.path / "file"));
	CHECK(!FileSystem::MakeDirectory(temp.path / "file/sub"));
	CHECK(!FileSystem::MakeDirectory(""));
}

TEST(FileSystem, LongPath)
{
	TempFolder temp;
	Path path = temp.path;
	for (int i = 0; i < 8; i++) path /= "folder_with_a_name_of_forty_characters__";
	CHECK(path.ToString().Size() > 300);
	REQUIRE(FileSystem::MakeDirectory(path));
	REQUIRE(FileSystem::MakeTextFile(path / "a.txt", "long"));

	String text;
	CHECK(FileSystem::ReadWholeFile(path / "a.txt", text) && text == "long");
	CHECK(FileSystem::GetDirectoryEntries(path).Size() == 1);
	CHECK(FileSystem::GetDirectoryEntriesRecursive(temp.path).Size() == 9);

	Path real;
	CHECK(FileSystem::GetRealPath(path / "a.txt", real) && real == path / "a.txt");
}

TEST(FileSystem, AbsoluteAndRealPath)
{
	TempFolder temp;
	fs::create_directories(temp.native / "Sub");
	WriteStd(temp.native / "Sub/File.txt", "");

	CHECK(FileSystem::GetAbsolutePath("a/../b.txt") == FromStd(fs::current_path() / "b.txt"));
	CHECK(FileSystem::GetAbsolutePath(temp.path / "none") == temp.path / "none");

	Path real;
	CHECK(FileSystem::GetRealPath(temp.path / "Sub/../Sub/File.txt", real) && real == temp.path / "Sub/File.txt");
	CHECK(!FileSystem::GetRealPath(temp.path / "none", real));
	CHECK(!FileSystem::GetRealPath("", real));

	// 대소문자를 구분하지 않는 디스크에서는 실제 이름이 나와야 한다
	if (fs::exists(temp.native / "SUB/FILE.TXT"))
	{
		CHECK(FileSystem::GetRealPath(temp.path / "SUB/FILE.TXT", real) && real == temp.path / "Sub/File.txt");
	}
}

TEST(FileSystem, RelativePath)
{
	TempFolder temp;
	fs::create_directories(temp.native / "model");
	fs::create_directories(temp.native / "textures");
	WriteStd(temp.native / "textures/a.png", "");
	WriteStd(temp.native / "model/b.png", "");

	Path relative;
	CHECK(FileSystem::GetRelativePath(temp.path / "textures/a.png", temp.path / "model", relative) && relative == "../textures/a.png");
	CHECK(FileSystem::GetRelativePath(temp.path / "model/b.png", temp.path / "model", relative) && relative == "b.png");
	CHECK(FileSystem::GetRelativePath(temp.path, temp.path, relative) && relative == ".");
	CHECK(!FileSystem::GetRelativePath(temp.path / "none", temp.path, relative));
}

TEST(FileSystem, Links)
{
	TempFolder temp;
	fs::create_directories(temp.native / "target");
	WriteStd(temp.native / "target/a.txt", "abc");

	std::error_code error;
	fs::create_directory_symlink(temp.native / "target", temp.native / "folder", error);
	if (error)
	{
		std::printf("    (skipped: no permission to make links)\n"); // Windows는 개발자 모드나 관리자 권한이 필요하다
		return;
	}
	fs::create_symlink(temp.native / "target/a.txt", temp.native / "file");
	fs::create_symlink(temp.native / "none", temp.native / "broken");
	fs::create_directory_symlink(temp.native, temp.native / "target/loop");

	FileInfo info;
	CHECK(FileSystem::GetFileInfo(temp.path / "file", info) && !info.isDirectory && info.size == 3);
	CHECK(FileSystem::IsDirectory(temp.path / "folder"));
	CHECK(!FileSystem::IsExist(temp.path / "broken"));

	Path real;
	CHECK(FileSystem::GetRealPath(temp.path / "folder/a.txt", real) && real == temp.path / "target/a.txt");

	Array<DirectoryEntry> entries;
	REQUIRE(FileSystem::ReadDirectory(temp.path, entries));
	CHECK(entries.Size() == 4);
	for (const DirectoryEntry& entry : entries) CHECK(entry.isLink == !(entry.path.GetFileName() == "target"));

	// target, target/a.txt, target/loop, folder, file, broken. 고리를 따라가면 끝나지 않는다
	CHECK(FileSystem::GetDirectoryEntriesRecursive(temp.path).Size() == 6);
}

TEST(File, ReadWrite)
{
	TempFolder temp;
	const Path path = temp.path / "data.bin";

	// 버퍼보다 작은 것, 큰 것, 버퍼 끝에 걸치는 것을 섞는다
	Array<UInt8> big;
	big.Resize(200000);
	for (UInt32 i = 0; i < big.Size(); i++) big[i] = static_cast<UInt8>(i * 7);
	{
		FileWriter writer(path);
		REQUIRE(writer.IsOpened());
		for (UInt32 i = 0; i < 50000; i++) writer.Write(i);
		writer.Write(big.Data(), big.Size());
		writer.Write(String("한글"));
		writer.Write(3.5f);
		writer.Close();
		CHECK(writer.IsValid());
	}
	CHECK(fs::file_size(ToStd(path)) == 50000 * 4 + 200000 + 8 + 6 + 4);

	FileReader reader(path);
	REQUIRE(reader.IsOpened());
	bool isSame = true;
	for (UInt32 i = 0; i < 50000; i++)
	{
		UInt32 value = 0;
		reader.Read(value);
		isSame &= value == i;
	}
	CHECK(isSame);
	Array<UInt8> readBig;
	readBig.Resize(big.Size());
	reader.Read(readBig.Data(), readBig.Size());
	CHECK(readBig == big);
	String text;
	reader.Read(text);
	CHECK(text == "한글");
	float number = 0.0f;
	CHECK(reader.GetRemaining() == 4);
	reader.Read(number);
	CHECK(number == 3.5f && reader.IsValid() && reader.GetRemaining() == 0);

	reader.Read(number);
	CHECK(!reader.IsValid() && reader.GetRemaining() == 0);
}

TEST(File, BrokenCount)
{
	TempFolder temp;
	{
		FileWriter writer(temp.path / "a");
		writer.Write(UInt64(1) << 60);
		writer.Write(UInt32(1));
	}
	FileReader reader(temp.path / "a");
	String text = "old";
	reader.Read(text);
	CHECK(text.IsEmpty() && !reader.IsValid());
}

TEST(FileSystem, ExecutablePath)
{
	const Path path = FileSystem::GetExecutablePath();
	CHECK(path.IsAbsolute() && FileSystem::IsFile(path));
	CHECK(path.GetFileNameWithoutExt() == "IOTests");
}

TEST(FileSystem, WorkingDirectory)
{
	TempFolder temp;
	const Path before = FileSystem::GetAbsolutePath(".");
	fs::create_directories(temp.native / u8"프로젝트");

	CHECK(FileSystem::SetWorkingDirectory(temp.path / "프로젝트"));
	CHECK(FileSystem::MakeTextFile("a.txt", "a"));
	CHECK(!FileSystem::SetWorkingDirectory("none") && !FileSystem::SetWorkingDirectory(""));
	CHECK(FileSystem::IsFile("a.txt"));   // 실패하면 그대로다

	CHECK(FileSystem::SetWorkingDirectory(before));   // 작업 폴더인 채로는 지울 수 없다
	CHECK(fs::is_regular_file(temp.native / u8"프로젝트" / "a.txt"));
}

TEST(File, OpenFailures)
{
	TempFolder temp;
	CHECK(!FileReader(temp.path / "none").IsOpened());
	CHECK(!FileReader(temp.path).IsOpened()); // 폴더
	CHECK(!FileReader("").IsOpened());
	CHECK(!FileWriter(temp.path / "none/a").IsOpened());
	CHECK(!FileWriter(temp.path).IsOpened());

	String text = "old";
	CHECK(!FileSystem::ReadWholeFile(temp.path / "none", text) && text.IsEmpty());
	CHECK(!FileSystem::MakeTextFile(temp.path / "none/a", "a"));
}

TEST(File, Overwrite)
{
	TempFolder temp;
	const Path path = temp.path / "a.txt";
	CHECK(FileSystem::MakeTextFile(path, "long text\n"));
	CHECK(FileSystem::MakeTextFile(path, "b\n")); // 앞의 내용이 남지 않고, 줄바꿈도 그대로다
	String text;
	CHECK(FileSystem::ReadWholeFile(path, text) && text == "b\n");
	CHECK(FileSystem::MakeTextFile(path, ""));
	CHECK(FileSystem::ReadWholeFile(path, text) && text.IsEmpty());
}
