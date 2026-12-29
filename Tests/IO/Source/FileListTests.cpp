#include "DaydreamPCH.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>

#if defined(_WIN32)
	#define NOMINMAX
	#include <Windows.h>
#endif

#include "FileList.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

// 다르면 나온 값도 보여 준다
#define CHECK_EQ(_got, _expected) \
	do \
	{ \
		const std::string got = (_got); \
		if (got != (_expected)) std::printf("    got %s\n", got.c_str()); \
		CHECK(got == (_expected)); \
	} while (false)

static const FileFilter SceneFilter = { "Scene", { ".ddscene" } };
static const FileFilter AllFiles = { "All Files", {} };

static FileListItem MakeItem(const char* _path, bool _isDirectory = false, UInt64 _size = 0, UInt64 _time = 0)
{
	return { .path = _path, .isDirectory = _isDirectory, .size = _size, .lastWriteTime = _time };
}

// 이름을 빈칸 없이 '|'로 이어 붙인다. 실패했을 때 무엇이 어긋났는지 한눈에 보인다
static std::string Join(const Array<FileListItem>& _items)
{
	std::string result;
	for (const FileListItem& item : _items)
	{
		if (!result.empty()) result += '|';
		result += ToStdView(item.path.GetFileName());
	}
	return result;
}

static std::string SortNames(std::initializer_list<const char*> _names)
{
	Array<FileListItem> items;
	for (const char* name : _names) items.Add(MakeItem(name));
	SortFileList(items, FileOrder::Name);
	return Join(items);
}

TEST(FileList, NameOrder)
{
	CHECK_EQ(SortNames({ "Scene 10", "Scene 2", "Scene", "Scene 1" }), "Scene|Scene 1|Scene 2|Scene 10");
	CHECK_EQ(SortNames({ "b", "A", "C", "a1" }), "A|a1|b|C");
	CHECK_EQ(SortNames({ "나무", "가방", "zebra", "다리" }), "zebra|가방|나무|다리");
	CHECK_EQ(SortNames({ "v1.10", "v1.9", "v1.9.1" }), "v1.9|v1.9.1|v1.10");

	// 정수로 바꿀 수 없을 만큼 긴 숫자
	CHECK(IsFileNameLess("a99999999999999999999998", "a99999999999999999999999"));
	CHECK(IsFileNameLess("a99999999999999999999999", "a100000000000000000000000"));

	// 같다고 볼 만한 이름도 순서가 하나로 정해진다
	CHECK(IsFileNameLess("a01", "a1") != IsFileNameLess("a1", "a01"));
	CHECK(IsFileNameLess("A", "a") != IsFileNameLess("a", "A"));
	CHECK(!IsFileNameLess("a1", "a1") && !IsFileNameLess("", ""));
	CHECK(IsFileNameLess("", "a") && !IsFileNameLess("a", ""));
}

TEST(FileList, SortByDateAndSize)
{
	Array<FileListItem> items;
	items.Add(MakeItem("b.txt", false, 30, 200));
	items.Add(MakeItem("Folder 10", true, 0, 100));
	items.Add(MakeItem("c.txt", false, 10, 300));
	items.Add(MakeItem("Folder 9", true, 0, 400));
	items.Add(MakeItem("a.txt", false, 30, 100));

	SortFileList(items, FileOrder::Name);
	CHECK_EQ(Join(items), "Folder 9|Folder 10|a.txt|b.txt|c.txt");
	SortFileList(items, FileOrder::Name, true);
	CHECK_EQ(Join(items), "Folder 10|Folder 9|c.txt|b.txt|a.txt");
	SortFileList(items, FileOrder::Date);
	CHECK_EQ(Join(items), "Folder 10|Folder 9|a.txt|b.txt|c.txt");
	SortFileList(items, FileOrder::Date, true);
	CHECK_EQ(Join(items), "Folder 9|Folder 10|c.txt|b.txt|a.txt");
	// 크기가 같으면 거꾸로 볼 때도 이름은 앞에서부터다
	SortFileList(items, FileOrder::Size);
	CHECK_EQ(Join(items), "Folder 9|Folder 10|c.txt|a.txt|b.txt");
	SortFileList(items, FileOrder::Size, true);
	CHECK_EQ(Join(items), "Folder 9|Folder 10|a.txt|b.txt|c.txt");
}

TEST(FileList, Filter)
{
	CHECK(SceneFilter.Accepts("Asset/Main.ddscene") && SceneFilter.Accepts("Main.DDScene"));
	CHECK(!SceneFilter.Accepts("Main.ddscene.ddmeta") && !SceneFilter.Accepts("Main") && !SceneFilter.Accepts(".ddscene"));
	CHECK(AllFiles.Accepts("Main") && AllFiles.Accepts("a.png"));

	const FileFilter models = { "Model", { ".gltf", ".glb" } };
	CHECK(models.Accepts("a.glb") && models.Accepts("a.gltf") && !models.Accepts("a.obj"));
}

TEST(FileList, MissingExtension)
{
	CHECK(AddMissingExtension("Asset/Main", SceneFilter) == "Asset/Main.ddscene");
	CHECK(AddMissingExtension("Asset/Main.ddscene", SceneFilter) == "Asset/Main.ddscene");
	CHECK(AddMissingExtension("Main.DDSCENE", SceneFilter) == "Main.DDSCENE");
	CHECK(AddMissingExtension("Level 1.5", SceneFilter) == "Level 1.5.ddscene");
	CHECK(AddMissingExtension("Main", AllFiles) == "Main");
}

TEST(FileList, FileNames)
{
	for (const char* name : { "Main.ddscene", "새 씬 2.ddscene", ".gitignore", "a..b", "Console", "COM10", "COM", "nul_a" })
	{
		CHECK(IsValidFileName(name));
	}
	for (const char* name : { "", ".", "..", "a/b", "a\\b", "a:b", "a?", "a*", "\"a\"", "a<b", "a|b", "a.", "a ", "a\tb", "NUL", "con.ddscene", "Com1.txt", "lpt9", "nul.tar.gz" })
	{
		CHECK(!IsValidFileName(name));
	}
}

TEST(FileList, TypedPath)
{
#if defined(_WIN32)
	const Path folder = "C:/Project/Asset";
	const char* absolute = "D:/Other/a.txt";
	CHECK(ResolveTypedPath(folder, "\"D:\\Other\\a.txt\"") == absolute);
	CHECK(ResolveTypedPath(folder, "D:") == "D:/");
	CHECK(ResolveTypedPath(folder, "D:\\") == "D:/");
	CHECK(ResolveTypedPath(folder, "/Windows") == "C:/Windows");
	CHECK(ResolveTypedPath("C:/", "..") == "C:/");
#else
	const Path folder = "/Project/Asset";
	const char* absolute = "/Other/a.txt";
	CHECK(ResolveTypedPath(folder, "/") == "/");
	CHECK(ResolveTypedPath("/", "..") == "/");
#endif
	CHECK(ResolveTypedPath(folder, absolute) == absolute);
	CHECK(ResolveTypedPath(folder, "Main") == folder / "Main");
	CHECK(ResolveTypedPath(folder, "  Scene/Main.ddscene ") == folder / "Scene/Main.ddscene");
	CHECK(ResolveTypedPath(folder, "../Saved") == folder.GetParentPath() / "Saved");
	CHECK(ResolveTypedPath(folder, ".") == folder);
	CHECK(ResolveTypedPath(folder, "").IsEmpty() && ResolveTypedPath(folder, "  ").IsEmpty() && ResolveTypedPath(folder, "\"\"").IsEmpty());
}

TEST(FileList, Read)
{
	const fs::path native = fs::canonical(fs::temp_directory_path()) / ("DaydreamFileList_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
	fs::create_directories(native / "Folder.x");
	fs::create_directories(native / u8"가방");
	std::ofstream(native / "Main.ddscene", std::ios::binary) << "12345";
	std::ofstream(native / "Main.ddscene.ddmeta") << "";
	std::ofstream(native / "a.png") << "";
	std::ofstream(native / ".hidden.ddscene") << "";
#if defined(_WIN32)
	SetFileAttributesW((native / ".hidden.ddscene").c_str(), FILE_ATTRIBUTE_HIDDEN);
#endif
	const std::u8string text = native.u8string();
	const Path folder(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size())));

	Array<FileListItem> items;
	CHECK(ReadFileList(folder, SceneFilter, items));
	SortFileList(items, FileOrder::Name);
	CHECK_EQ(Join(items), "Folder.x|가방|Main.ddscene");
	REQUIRE(items.Size() == 3);
	CHECK(items[0].isDirectory && items[0].size == 0 && items[0].lastWriteTime > 0);
	CHECK(!items[2].isDirectory && items[2].size == 5 && items[2].path == folder / "Main.ddscene");
	CHECK(items[2].lastWriteTime == FileSystem::GetFileLastWriteTime(items[2].path));

	CHECK(ReadFileList(folder, AllFiles, items));
	SortFileList(items, FileOrder::Name);
	CHECK_EQ(Join(items), "Folder.x|가방|a.png|Main.ddscene|Main.ddscene.ddmeta");

	CHECK(!ReadFileList(folder / "none", AllFiles, items) && items.IsEmpty());

	CHECK(MakeRelativeIfInside(folder / "Folder.x/new.ddscene", folder) == "Folder.x/new.ddscene");
	CHECK(MakeRelativeIfInside(folder / "Main.ddscene", folder) == "Main.ddscene");
	CHECK(MakeRelativeIfInside(folder / "Folder.x", folder) == "Folder.x");
	CHECK(MakeRelativeIfInside(folder, folder) == ".");
	CHECK(MakeRelativeIfInside(folder / "Main.ddscene", folder / "Folder.x") == folder / "Main.ddscene");
	CHECK(MakeRelativeIfInside(folder, folder / "Folder.x") == folder);
	CHECK(MakeRelativeIfInside(folder / "none/a.txt", folder) == folder / "none/a.txt");   // 없는 폴더
	std::error_code error;
	fs::remove_all(native, error);
}

TEST(FileList, Roots)
{
	const Array<Path> roots = FileSystem::GetRootDirectories();
	REQUIRE(!roots.IsEmpty());
	for (const Path& root : roots) CHECK(root.IsAbsolute() && root.GetParentPath() == root);

	const Path home = FileSystem::GetHomeDirectory();
	CHECK(home.IsAbsolute() && FileSystem::IsDirectory(home));
}

TEST(FileList, SizeText)
{
	const auto format = [](UInt64 _size) { return std::string(ToStdView(FormatFileSize(_size))); };
	CHECK_EQ(format(0), "0 B");
	CHECK_EQ(format(1023), "1023 B");
	CHECK_EQ(format(1024), "1.0 KB");
	CHECK_EQ(format(4300), "4.2 KB");
	CHECK_EQ(format(41962), "41 KB");
	CHECK_EQ(format(10 * 1024 - 1), "10 KB");        // "10.0 KB"가 아니다
	CHECK_EQ(format(1024 * 1024 - 1), "1.0 MB");     // "1024 KB"가 아니다
	CHECK_EQ(format(3ull << 30), "3.0 GB");
	CHECK_EQ(format(~0ull), "16 EB");
}

TEST(FileList, TimeText)
{
	std::tm local = {};
	local.tm_year = 2026 - 1900;
	local.tm_mon = 11;
	local.tm_mday = 29;
	local.tm_hour = 9;
	local.tm_min = 5;
	local.tm_sec = 59;
	local.tm_isdst = -1;
	const UInt64 time = (static_cast<UInt64>(std::mktime(&local)) + 11644473600) * 10000000 + 9999999;
	CHECK_EQ(std::string(ToStdView(FormatFileTime(time))), "2026-12-29 09:05");
	CHECK(FormatFileTime(0).IsEmpty());
}
