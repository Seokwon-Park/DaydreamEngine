# Base의 IO, Data, StringID, Threading, Scene과 에셋 파일, 에디터의 파일 목록, 프로젝트, 편집 명령, DaydreamRemote만 따로 빌드해서 모든 플랫폼에서 테스트한다. 엔진 빌드는 premake가 한다.
#   cmake -S Tests/IO -B Build/IOTests
#   cmake --build Build/IOTests --config Debug
#   ctest --test-dir Build/IOTests -C Debug --output-on-failure
cmake_minimum_required(VERSION 3.20)
project(DaydreamIOTests CXX)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(SOURCE ${ROOT}/Daydream/Source)
set(DREAMTL ${ROOT}/Daydream/Vendor/DreamTL)

add_executable(IOTests
	Source/PathTests.cpp
	Source/FileSystemTests.cpp
	Source/StringIDTests.cpp
	Source/ConsoleModeTests.cpp
	Source/MutexTests.cpp
	Source/ConditionVariableTests.cpp
	Source/ThreadTests.cpp
	Source/DataTests.cpp
	Source/FileListTests.cpp
	Source/ProjectTests.cpp
	Source/RecentProjectsTests.cpp
	Source/EditorThemeTests.cpp
	Source/EngineFolderTests.cpp
	Source/PngTests.cpp
	Source/ImageLoaderTests.cpp
	Source/LocalConnectionTests.cpp
	Source/RemoteTests.cpp
	Source/McpServerTests.cpp
	${DREAMTL}/Tests/Source/main.cpp
	${ROOT}/DaydreamEditor/Source/EditorTheme.cpp
	${ROOT}/DaydreamEditor/Source/FileList.cpp
	${ROOT}/DaydreamEditor/Source/NewProject.cpp
	${ROOT}/DaydreamEditor/Source/RecentProjects.cpp
	${ROOT}/DaydreamRemote/Source/McpServer.cpp
	${ROOT}/DaydreamRemote/Source/Remote.cpp
	${ROOT}/DaydreamRemote/Source/RemoteEditor.cpp
	${SOURCE}/Base/StringID.cpp
	${SOURCE}/Base/Unicode.cpp
	${SOURCE}/Base/Data/DataValue.cpp
	${SOURCE}/Base/Data/DataFile.cpp
	${SOURCE}/Base/Data/Json.cpp
	${SOURCE}/Base/Data/Png.cpp
	${SOURCE}/Base/IO/Path.cpp
	${SOURCE}/Base/IO/File.cpp
	${SOURCE}/Base/IO/FileSystem.cpp
	${SOURCE}/Base/IO/LocalConnection.cpp
	${SOURCE}/Daydream/Graphics/Utility/ImageLoader.cpp
	${SOURCE}/Daydream/Core/EngineFolder.cpp
	${SOURCE}/Daydream/Project/Project.cpp
	${SOURCE}/Platform/OSWindows/WindowsUnicode.cpp
	${SOURCE}/Platform/OSPosix/PosixUnicode.cpp
	${SOURCE}/Platform/OSWindows/WindowsConsoleMode.cpp
	${SOURCE}/Platform/OSPosix/PosixConsoleMode.cpp
	${SOURCE}/Platform/OSWindows/WindowsFileSystem.cpp
	${SOURCE}/Platform/OSPosix/PosixFileSystem.cpp
	${SOURCE}/Platform/OSWindows/WindowsLocalConnection.cpp
	${SOURCE}/Platform/OSPosix/PosixLocalConnection.cpp
	${SOURCE}/Platform/OSWindows/WindowsMutex.cpp
	${SOURCE}/Platform/OSPosix/PosixMutex.cpp
	${SOURCE}/Platform/OSWindows/WindowsConditionVariable.cpp
	${SOURCE}/Platform/OSPosix/PosixConditionVariable.cpp
	${SOURCE}/Platform/OSWindows/WindowsThread.cpp
	${SOURCE}/Platform/OSPosix/PosixThread.cpp)

option(SANITIZE "Address, UndefinedBehavior 검사 (Windows 제외)" ON)

set(DREAMECS ${ROOT}/Daydream/Vendor/DreamECS)

add_executable(SceneTests
	Source/SceneTests.cpp
	Source/SceneFileTests.cpp
	Source/AssetFileTests.cpp
	Source/UndoTests.cpp
	Source/UpdateTests.cpp
	Source/CommandTests.cpp
	Source/CommandListTests.cpp
	Source/CommandScriptTests.cpp
	Source/CommandServerTests.cpp
	Source/PickingTests.cpp
	Source/PlayTests.cpp
	Source/ToolbarTests.cpp
	${DREAMTL}/Tests/Source/main.cpp
	${ROOT}/DaydreamEditor/Source/Commands.cpp
	${ROOT}/DaydreamEditor/Source/CommandRunner.cpp
	${ROOT}/DaydreamEditor/Source/CommandScript.cpp
	${ROOT}/DaydreamEditor/Source/CommandServer.cpp
	${ROOT}/DaydreamEditor/Source/CommandStep.cpp
	${ROOT}/DaydreamEditor/Source/EditorCommandList.cpp
	${ROOT}/DaydreamEditor/Source/Picking.cpp
	${ROOT}/DaydreamEditor/Source/PlaySession.cpp
	${ROOT}/DaydreamEditor/Source/SceneCommands.cpp
	${ROOT}/DaydreamEditor/Source/SceneEdit.cpp
	${ROOT}/DaydreamEditor/Source/Toolbar.cpp
	${ROOT}/DaydreamEditor/Source/Workspace.cpp
	${SOURCE}/Base/Unicode.cpp
	${SOURCE}/Base/Data/DataValue.cpp
	${SOURCE}/Base/Data/Json.cpp
	${SOURCE}/Base/IO/LocalConnection.cpp
	${SOURCE}/Base/IO/Path.cpp
	${SOURCE}/Base/Math/Transform.cpp
	${SOURCE}/Platform/OSWindows/WindowsLocalConnection.cpp
	${SOURCE}/Platform/OSPosix/PosixLocalConnection.cpp
	${SOURCE}/Daydream/Asset/AssetDefaults.cpp
	${SOURCE}/Daydream/Asset/AssetHandle.cpp
	${SOURCE}/Daydream/Asset/AssetMetadata.cpp
	${SOURCE}/Daydream/Asset/MaterialFile.cpp
	${SOURCE}/Daydream/Graphics/Resources/MeshShape.cpp
	${SOURCE}/Daydream/Scene/ComponentList.cpp
	${SOURCE}/Daydream/Scene/EntityId.cpp
	${SOURCE}/Daydream/Scene/Scene.cpp
	${SOURCE}/Daydream/Scene/SceneFile.cpp
	${SOURCE}/Daydream/Scene/UpdateList.cpp
	${SOURCE}/Daydream/Scene/Components/CameraComponent.cpp
	${SOURCE}/Daydream/Scene/Components/LightComponents.cpp
	${SOURCE}/Daydream/Scene/Components/MeshRendererComponent.cpp
	${SOURCE}/Daydream/Scene/Components/SkyComponent.cpp
	${SOURCE}/Daydream/Scene/Components/SpinComponent.cpp
	${SOURCE}/Daydream/Scene/Components/TransformComponent.cpp
	${DREAMECS}/Source/EntityIdPool.cpp
	${DREAMECS}/Source/EntitySet.cpp
	${DREAMECS}/Source/EntityStore.cpp)

foreach(target IOTests SceneTests)
	target_compile_features(${target} PRIVATE cxx_std_20)
	target_compile_definitions(${target} PRIVATE $<$<CONFIG:Debug>:DAYDREAM_DEBUG>)
	target_include_directories(${target} PRIVATE Stub ${SOURCE} ${DREAMTL}/Include ${DREAMTL}/Tests/Source ${DREAMECS}/Include)
	target_include_directories(${target} SYSTEM PRIVATE ${ROOT}/Daydream/Vendor/DaydreamMath)
	target_include_directories(${target} PRIVATE ${ROOT}/DaydreamEditor/Source ${ROOT}/DaydreamRemote/Source)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4 /WX /utf-8 /permissive-)
	else()
		target_compile_options(${target} PRIVATE -Wall -Wextra -Werror)
		if(SANITIZE)
			target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
			target_link_options(${target} PRIVATE -fsanitize=address,undefined)
		endif()
	endif()
endforeach()
target_include_directories(IOTests SYSTEM PRIVATE ${ROOT}/Daydream/Vendor/stb)   # 이미지를 읽는다
target_include_directories(SceneTests PRIVATE ${ROOT}/Daydream/Vendor/ReverieGUI/Include)   # 단축키의 헤더만 쓴다
if(MSVC)
	target_compile_options(SceneTests PRIVATE /wd4201)   # Color.h의 이름 없는 구조체
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	# DreamTL::Function을 옮길 때 저장 공간을 안 쓴 부분까지 통째로 복사하는데, GCC가 최적화할 때 이것을 경고한다
	target_compile_options(SceneTests PRIVATE -Wno-maybe-uninitialized)
endif()

# 제목 줄이 마우스를 OS에 넘기는 자리. UI의 배치를 실제로 계산하므로 ReverieGUI를 함께 빌드한다. 화면에 그리지는 않는다
set(REVERIEGUI ${ROOT}/Daydream/Vendor/ReverieGUI)
file(GLOB REVERIEGUI_SOURCES ${REVERIEGUI}/Source/*.cpp)
add_library(ReverieGUI STATIC ${REVERIEGUI_SOURCES})
target_compile_features(ReverieGUI PUBLIC cxx_std_20)
target_include_directories(ReverieGUI SYSTEM PUBLIC ${REVERIEGUI}/Include ${ROOT}/Daydream/Vendor/DaydreamMath PRIVATE ${REVERIEGUI}/Vendor)
target_link_libraries(IOTests PRIVATE ReverieGUI)   # 에디터의 테마
add_executable(TitleBarTests
	Source/TitleBarTests.cpp
	${DREAMTL}/Tests/Source/main.cpp
	${ROOT}/DaydreamEditor/Source/TitleBarHitTest.cpp)
target_link_libraries(TitleBarTests PRIVATE ReverieGUI)
target_include_directories(TitleBarTests PRIVATE ${SOURCE} ${DREAMTL}/Include ${DREAMTL}/Tests/Source ${ROOT}/DaydreamEditor/Source)
if(MSVC)
	target_compile_options(ReverieGUI PRIVATE /utf-8 /permissive-)
	target_compile_options(TitleBarTests PRIVATE /W4 /WX /utf-8 /permissive-)
else()
	target_compile_options(TitleBarTests PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
if(WIN32)
	add_executable(CrashTests Source/CrashTests.cpp ${SOURCE}/Platform/OSWindows/WindowsCrashHandler.cpp)
	target_compile_features(CrashTests PRIVATE cxx_std_20)
	target_include_directories(CrashTests PRIVATE Stub ${SOURCE} ${DREAMTL}/Include)
	target_include_directories(CrashTests SYSTEM PRIVATE ${ROOT}/Daydream/Vendor/DaydreamMath)
	target_compile_options(CrashTests PRIVATE /W4 /WX /utf-8 /permissive- /wd4297 /wd4702 /wd4717)   # 일부러 죽는 코드라서
	add_test(NAME CrashTests COMMAND CrashTests)
endif()
add_test(NAME IOTests COMMAND IOTests)
add_test(NAME SceneTests COMMAND SceneTests)
add_test(NAME TitleBarTests COMMAND TitleBarTests)
