#include "DaydreamPCH.h"

#include "Base/IO/Path.h"
#include "Base/Unicode.h"
#include "TestFramework.h"

using namespace Daydream;

#if defined(_WIN32)
constexpr bool IsWindows = true;
#else
constexpr bool IsWindows = false;
#endif

static bool Is(const Path& _path, StringView _expected)
{
	const bool isSame = _path.ToString() == _expected;
	if (!isSame) std::printf("    got \"%s\"\n", _path.ToString().CStr());
	return isSame;
}

TEST(Path, Separators)
{
	CHECK(Is("Asset\\Model\\a.fbx", "Asset/Model/a.fbx"));
	CHECK(Is("Asset//Model///a.fbx", "Asset/Model/a.fbx"));
	CHECK(Is("Asset/Model/", "Asset/Model"));
	CHECK(Is("Asset\\", "Asset"));
	CHECK(Is("", ""));
	CHECK(Is("/", "/"));
	CHECK(Path("Asset\\a") == Path("Asset/a"));
	CHECK(!(Path("asset/a") == Path("Asset/a")));
}

TEST(Path, Names)
{
	const Path path = "Asset/box.v2/wood.albedo.png";
	CHECK(path.GetFileName() == "wood.albedo.png");
	CHECK(path.GetFileNameWithoutExt() == "wood.albedo");
	CHECK(path.GetExtension() == ".png");

	CHECK(Path("Asset/box.v2/wood").GetExtension() == "");
	CHECK(Path(".gitignore").GetExtension() == "");
	CHECK(Path(".gitignore").GetFileNameWithoutExt() == ".gitignore");
	CHECK(Path("Asset/..").GetExtension() == "");
	CHECK(Path("Asset/..").GetFileName() == "..");
	CHECK(Path("a.").GetExtension() == ".");
	CHECK(Path("").GetFileName() == "");
	CHECK(Path("/").GetFileName() == "");
}

TEST(Path, Parent)
{
	CHECK(Is(Path("Asset/box/wood.png").GetParentPath(), "Asset/box"));
	CHECK(Is(Path("wood.png").GetParentPath(), ""));
	CHECK(Is(Path("/a").GetParentPath(), "/"));
	CHECK(Is(Path("/").GetParentPath(), "/"));
	CHECK(Is(Path("").GetParentPath(), ""));
}

TEST(Path, Join)
{
	CHECK(Is(Path("Asset") / "a.png", "Asset/a.png"));
	CHECK(Is(Path("Asset/") / "a.png", "Asset/a.png"));
	CHECK(Is(Path("") / "a.png", "a.png"));
	CHECK(Is(Path("Asset") / "", "Asset"));
	CHECK(Is(Path("/") / "a", "/a"));
	CHECK(Is(Path("Asset") / "/b", "/b"));
	CHECK(Is(Path("Asset") / String("a.png"), "Asset/a.png"));

	Path path = "Asset/a.png";
	path += ".ddmeta";
	CHECK(Is(path, "Asset/a.png.ddmeta"));

	Path self = "a/b";
	self /= self;
	CHECK(Is(self, "a/b/a/b"));
	self += self.ToString();
	CHECK(Is(self, "a/b/a/ba/b/a/b"));
}

TEST(Path, Normalized)
{
	CHECK(Is(Path("Asset/./a/../b").GetNormalized(), "Asset/b"));
	CHECK(Is(Path("a/..").GetNormalized(), "."));
	CHECK(Is(Path("../a").GetNormalized(), "../a"));
	CHECK(Is(Path("../../a/../b").GetNormalized(), "../../b"));
	CHECK(Is(Path("/../a").GetNormalized(), "/a"));
	CHECK(Is(Path("./a").GetNormalized(), "a"));
	CHECK(Is(Path("").GetNormalized(), ""));
}

TEST(Path, Roots)
{
	CHECK(!Path("Asset/a").IsAbsolute());
	CHECK(!Path("").IsAbsolute());
	CHECK(Path("/a").IsAbsolute() == !IsWindows);
	CHECK(Path("C:/a").IsAbsolute() == IsWindows);
	if constexpr (!IsWindows)
	{
		CHECK(Is("//a", "/a"));
		CHECK(Is(Path("a") / "C:", "a/C:")); // Windows가 아니면 평범한 이름
		return;
	}
	CHECK(Is("C:\\", "C:/"));
	CHECK(Is(Path("C:/a").GetParentPath(), "C:/"));
	CHECK(Is(Path("C:/").GetParentPath(), "C:/"));
	CHECK(Path("C:/").GetFileName() == "");
	CHECK(Path("C:a").GetFileName() == "a");
	CHECK(!Path("C:a").IsAbsolute());
	CHECK(Is(Path("C:/a") / "D:/b", "D:/b"));
	CHECK(Is(Path("C:/a") / "/b", "C:/b"));
	CHECK(Is(Path("C:") / "b", "C:b"));
	CHECK(Is(Path("C:/a/../../b").GetNormalized(), "C:/b"));

	CHECK(Is("\\\\server\\share\\a", "//server/share/a"));
	CHECK(Path("//server/share/a").IsAbsolute());
	CHECK(Is(Path("//server/share/a").GetParentPath(), "//server/share/"));
	CHECK(Is(Path("//server/share/a/../..").GetNormalized(), "//server/share/"));
	CHECK(Is(Path("//server/share") / "a", "//server/share/a"));
	CHECK(Is(Path("a") / "//server/share", "//server/share"));
}

TEST(Path, Unicode)
{
	const Path path = "Asset/한글/😀.png";
	CHECK(path.GetFileName() == "😀.png");
	CHECK(path.ToWString() == L"Asset/한글/😀.png");

	const WideString wide = L"é한😀";
	const String text = WideToString(wide.c_str(), wide.size());
	CHECK(text == "é한😀");
	CHECK(StringToWide(text) == wide);
}

TEST(Path, BrokenUnicode)
{
	// 잘못된 바이트가 있어도 예외나 범위 밖 읽기가 없어야 한다
	CHECK(StringToWide("\xC7\xD1.png").ends_with(L".png")); // CP949로 쓴 "한.png"
	CHECK(StringToWide("a\xED\x95") == L"a\xFFFD\xFFFD");    // 중간에 끊긴 글자
	CHECK(StringToWide("\xC0\xAF") == L"\xFFFD\xFFFD");      // 길게 쓴 '/'
	CHECK(StringToWide("\xF8\x88\x80\x80") == L"\xFFFD\xFFFD\xFFFD\xFFFD");

	CHECK(IsValidUtf8("") && IsValidUtf8("Asset/한글/😀.png"));
	CHECK(!IsValidUtf8("\xC7\xD1.png") && !IsValidUtf8("a\xED\x95") && !IsValidUtf8("\xC0\xAF"));
	CHECK(SystemEncodingToString("") == "");
	if constexpr (IsWindows) CHECK(SystemEncodingToString("a.png") == "a.png");

	if constexpr (sizeof(wchar_t) == 2)
	{
		const wchar_t lone[] = { L'a', static_cast<wchar_t>(0xD83D), L'b' };
		const String text = WideToString(lone, 3);
		CHECK(StringToWide(text) == WideString(lone, 3));
	}
}
