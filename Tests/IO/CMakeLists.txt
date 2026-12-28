# Base의 IO, Data, StringID, Threading만 따로 빌드해서 모든 플랫폼에서 테스트한다. 엔진 빌드는 premake가 한다.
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
	Source/MutexTests.cpp
	Source/ConditionVariableTests.cpp
	Source/DataTests.cpp
	${DREAMTL}/Tests/Source/main.cpp
	${SOURCE}/Base/StringID.cpp
	${SOURCE}/Base/Unicode.cpp
	${SOURCE}/Base/Data/DataValue.cpp
	${SOURCE}/Base/Data/DataFile.cpp
	${SOURCE}/Base/Data/Json.cpp
	${SOURCE}/Base/IO/Path.cpp
	${SOURCE}/Base/IO/File.cpp
	${SOURCE}/Base/IO/FileSystem.cpp
	${SOURCE}/Platform/OSWindows/WindowsFileSystem.cpp
	${SOURCE}/Platform/OSPosix/PosixFileSystem.cpp
	${SOURCE}/Platform/OSWindows/WindowsMutex.cpp
	${SOURCE}/Platform/OSPosix/PosixMutex.cpp
	${SOURCE}/Platform/OSWindows/WindowsConditionVariable.cpp
	${SOURCE}/Platform/OSPosix/PosixConditionVariable.cpp)

target_compile_features(IOTests PRIVATE cxx_std_20)
target_compile_definitions(IOTests PRIVATE $<$<CONFIG:Debug>:DAYDREAM_DEBUG>)
target_include_directories(IOTests PRIVATE Stub ${SOURCE} ${DREAMTL}/Include ${DREAMTL}/Tests/Source
	${ROOT}/Daydream/Vendor/DaydreamMath)

if(MSVC)
	target_compile_options(IOTests PRIVATE /W4 /WX /utf-8 /permissive-)
else()
	target_compile_options(IOTests PRIVATE -Wall -Wextra -Werror)
	option(SANITIZE "Address, UndefinedBehavior 검사" ON)
	if(SANITIZE)
		target_compile_options(IOTests PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all)
		target_link_options(IOTests PRIVATE -fsanitize=address,undefined)
	endif()
endif()

enable_testing()
add_test(NAME IOTests COMMAND IOTests)
