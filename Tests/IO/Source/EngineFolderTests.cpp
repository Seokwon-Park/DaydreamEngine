#include "DaydreamPCH.h"

#include <chrono>
#include <filesystem>
#include <string>

#include "Base/IO/FileSystem.h"
#include "Daydream/Core/EngineFolder.h"
#include "TestFramework.h"

using namespace Daydream;
namespace fs = std::filesystem;

TEST(EngineFolder, FindFromExecutable)
{
	const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
	const fs::path native = fs::canonical(fs::temp_directory_path()) / ("DaydreamEngineFolderTests_" + std::to_string(time));
	const std::u8string text = native.u8string();
	const Path root(StringView(reinterpret_cast<const char*>(text.data()), static_cast<UInt32>(text.size())));

	// 빌드 결과에도 Daydream 폴더가 있지만 셰이더가 없으므로 지나친다
	fs::create_directories(native / "Build/Bin/Debug/Daydream");
	fs::create_directories(native / "Build/Bin/Debug/DaydreamEditor");
	const Path executable = root / "Build/Bin/Debug/DaydreamEditor/DaydreamEditor.exe";

	Path folder = "Before";
	CHECK(!FindEngineAssetFolder(executable, folder) && folder == "Before");
	CHECK(!FindEngineAssetFolder(Path(), folder));

	fs::create_directories(native / "Daydream/Asset/Shader");
	CHECK(FindEngineAssetFolder(executable, folder) && folder == root / "Daydream/Asset");

	// 실행 파일 옆에 있으면 그것을 먼저 쓴다
	fs::create_directories(native / "Build/Bin/Debug/DaydreamEditor/Daydream/Asset/Shader");
	CHECK(FindEngineAssetFolder(executable, folder) && folder == root / "Build/Bin/Debug/DaydreamEditor/Daydream/Asset");

	std::error_code error;
	fs::remove_all(native, error);
}
