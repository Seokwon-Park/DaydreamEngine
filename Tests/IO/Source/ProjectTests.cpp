#include "DaydreamPCH.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

#include "Base/IO/FileSystem.h"
#include "NewProject.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

namespace
{
	// 테스트마다 새로 만들고 끝나면 지우는 폴더
	struct ProjectFolder
	{
		ProjectFolder()
		{
			const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
			native = fs::canonical(fs::temp_directory_path()) / ("DaydreamProjectTests_" + std::to_string(time));
			fs::create_directories(native);
			const std::u8string text = native.u8string();
			path = Path(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size())));
		}
		~ProjectFolder()
		{
			std::error_code error;
			fs::remove_all(native, error);
		}

		void Write(const fs::path& _path, const std::string& _text) const
		{
			fs::create_directories((native / _path).parent_path());
			std::ofstream(native / _path, std::ios::binary) << _text;
		}

		fs::path native;
		Path path;
	};
}

TEST(Project, CreateAndOpen)
{
	const ProjectFolder temp;
	Project created;
	String error;
	// 없는 부모 폴더도 만든다
	CHECK(CreateProject(temp.path / "Games", "꿈 1.5", created, error));
	CHECK(created.name == "꿈 1.5");
	CHECK(created.folder.IsAbsolute() && created.folder.GetFileName() == "꿈 1.5");
	CHECK(created.GetFilePath().GetFileName() == "꿈 1.5.ddproj");
	CHECK(FileSystem::IsFile(created.GetFilePath()));
	CHECK(FileSystem::IsDirectory(created.GetAssetFolder() / "Scene"));

	Project byFolder;
	Project byFile;
	CHECK(OpenProject(created.folder, byFolder, error));
	CHECK(OpenProject(created.GetFilePath(), byFile, error));
	CHECK(byFolder.name == created.name && byFolder.folder == created.folder);
	CHECK(byFile.name == created.name && byFile.folder == created.folder);
}

TEST(Project, CreateInExistingFolder)
{
	const ProjectFolder temp;
	Project project;
	String error;

	fs::create_directories(temp.native / "Empty");
	CHECK(CreateProject(temp.path, "Empty", project, error));

	// 실패하면 있던 것도, 받은 프로젝트도 그대로다
	temp.Write("Used/note.txt", "keep");
	CHECK(!CreateProject(temp.path, "Used", project, error) && !error.IsEmpty());
	CHECK(!FileSystem::IsExist(temp.path / "Used/Used.ddproj") && !FileSystem::IsExist(temp.path / "Used/Asset"));
	CHECK(project.name == "Empty");

	CHECK(!CreateProject(temp.path, "Empty", project, error));   // 이미 프로젝트가 있다
	temp.Write("File", "");
	CHECK(!CreateProject(temp.path, "File", project, error));
}

TEST(Project, CreateWithBadName)
{
	const ProjectFolder temp;
	Project project;
	for (const char* name : { "", ".", "..", "a/b", "../a", "a:b", "a.", "NUL" })
	{
		String error;
		CHECK(!CreateProject(temp.path, name, project, error) && !error.IsEmpty());
	}
	String error;
	CHECK(!CreateProject(Path(), "Room", project, error) && !error.IsEmpty());
	CHECK(fs::is_empty(temp.native));
}

TEST(Project, OpenBroken)
{
	const ProjectFolder temp;
	const auto fails = [&temp](const char* _path)
		{
			Project project;
			project.name = "Before";
			String error;
			return !OpenProject(temp.path / _path, project, error) && !error.IsEmpty() && project.name == "Before";
		};

	CHECK(fails("Missing"));
	CHECK(fails("Missing/Missing.ddproj"));

	temp.Write("None/note.txt", "");
	CHECK(fails("None") && fails("None/note.txt"));

	temp.Write("Two/A.ddproj", "{ \"version\": 1 }");
	temp.Write("Two/B.ddproj", "{ \"version\": 1 }");
	CHECK(fails("Two") && !fails("Two/A.ddproj"));   // 파일을 고르면 어느 것인지 알 수 있다

	temp.Write("Text/Text.ddproj", "hello");
	temp.Write("List/List.ddproj", "[]");
	temp.Write("Newer/Newer.ddproj", "{ \"version\": 2 }");
	temp.Write("Unknown/Unknown.ddproj", "{ \"version\": 1, \"color\": 3 }");
	CHECK(fails("Text") && fails("List") && fails("Newer") && fails("Unknown"));
}

TEST(Project, RenamedFile)
{
	const ProjectFolder temp;
	temp.Write("Folder/Room.DDPROJ", "{ \"version\": 1 }");
	fs::create_directories(temp.native / "Folder/Other.ddproj");   // 폴더는 프로젝트 파일이 아니다

	Project project;
	String error;
	CHECK(OpenProject(temp.path / "Folder", project, error));
	CHECK(project.name == "Room" && project.folder.GetFileName() == "Folder");
}
