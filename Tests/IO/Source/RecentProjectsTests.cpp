#include "DaydreamPCH.h"

#include <chrono>
#include <filesystem>
#include <string>

#include "Base/IO/FileSystem.h"
#include "RecentProjects.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

namespace
{
#if defined(_WIN32)
	const Path Root = "C:/Games";
#else
	const Path Root = "/Games";
#endif
}

TEST(RecentProjects, AddAndRemove)
{
	RecentProjects projects;
	projects.Add(Root / "A");
	projects.Add(Root / "B");
	projects.Add(Root / "C");
	CHECK(projects.folders.Size() == 3 && projects.folders[0] == Root / "C");

	projects.Add(projects.folders[2]);   // 목록 안의 것을 그대로 넘겨도 된다
	CHECK(projects.folders.Size() == 3 && projects.folders[0] == Root / "A" && projects.folders[1] == Root / "C" && projects.folders[2] == Root / "B");

	projects.Remove(Root / "C");
	projects.Remove(Root / "None");
	CHECK(projects.folders.Size() == 2 && projects.folders[1] == Root / "B");

	for (UInt32 i = 0; i < RecentProjects::MaxCount + 5; i++) projects.Add(Root / Path(ToString(i)));
	CHECK(projects.folders.Size() == RecentProjects::MaxCount);
	CHECK(projects.folders[0] == Root / Path(ToString(RecentProjects::MaxCount + 4)));
}

TEST(RecentProjects, ReadSkipsBadValues)
{
	DataValue data;
	data.Set("projects", DataValue::MakeList({ (Root / "A").ToString(), 3, "relative", "", (Root / "A").ToString(), (Root / "꿈").ToString() }));
	data.Set("newProjectFolder", "relative");
	const RecentProjects projects = ReadRecentProjects(data);
	CHECK(projects.folders.Size() == 2 && projects.folders[0] == Root / "A" && projects.folders[1] == Root / "꿈");
	CHECK(projects.newProjectFolder.IsEmpty());

	CHECK(ReadRecentProjects(DataValue()).folders.IsEmpty());
	CHECK(ReadRecentProjects("text").folders.IsEmpty());
}

TEST(RecentProjects, SaveAndLoad)
{
	const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
	const fs::path native = fs::canonical(fs::temp_directory_path()) / ("DaydreamRecentProjectsTests_" + std::to_string(time));
	const std::u8string text = native.u8string();
	const Path file = Path(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size()))) / "Daydream/Projects.json";

	RecentProjects saved;
	saved.Add(Root / "A");
	saved.Add(Root / "꿈");
	saved.newProjectFolder = Root;

	RecentProjects loaded = saved;
	String error;
	CHECK(LoadRecentProjects(file, loaded, error) && loaded.folders.IsEmpty() && loaded.newProjectFolder.IsEmpty());   // 아직 없다

	CHECK(SaveRecentProjects(file, saved, error));   // 폴더도 만든다
	CHECK(LoadRecentProjects(file, loaded, error));
	CHECK(loaded.folders.Size() == 2 && loaded.folders[0] == Root / "꿈" && loaded.folders[1] == Root / "A" && loaded.newProjectFolder == Root);

	CHECK(FileSystem::MakeTextFile(file, "broken"));
	CHECK(!LoadRecentProjects(file, loaded, error) && !error.IsEmpty() && loaded.folders.Size() == 2);

	std::error_code ignored;
	fs::remove_all(native, ignored);
}

TEST(RecentProjects, UserDataFolder)
{
	const Path folder = FileSystem::GetUserDataDirectory();
	CHECK(folder.IsEmpty() || folder.IsAbsolute());
	CHECK(folder.IsEmpty() ? GetRecentProjectsPath().IsEmpty() : GetRecentProjectsPath() == folder / "Daydream/Projects.json");
}
