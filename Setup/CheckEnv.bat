@echo off
rem Checks what the build needs before anything is compiled.
rem Prints one [missing] line per problem. Exit code: 0 = ok, 1 = something is missing.
setlocal
cd /d "%~dp0.."
set "FAIL=0"

rem 1. Visual Studio with the C++ tools
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%I"
if not defined VSPATH call :Missing "Visual Studio with the 'Desktop development with C++' workload"

rem 2. Vulkan SDK: the variable and the files the engine really uses
if not defined VULKAN_SDK (
    call :Missing "VULKAN_SDK - install the Vulkan SDK and open a new terminal"
) else (
    call :NeedSdkFile "Include\vulkan\vulkan.hpp"
    call :NeedSdkFile "Include\spirv_cross\spirv_cross.hpp"
    call :NeedSdkFile "Lib\vulkan-1.lib"
    call :NeedSdkFile "Lib\spirv-cross-core.lib"
    call :NeedSdkFile "Lib\spirv-cross-cored.lib" "select 'Shader Toolchain Debug Symbols' in maintenancetool.exe"
)

rem 3. Submodules: git prints '-' in front of the ones that were never checked out
for /f "tokens=2" %%P in ('git submodule status 2^>nul ^| findstr /b /c:"-"') do call :Missing "submodule %%P - run: git submodule update --init --recursive"

if "%FAIL%"=="0" (echo [ok] environment) else (echo [fail] environment)
exit /b %FAIL%

:NeedSdkFile
if exist "%VULKAN_SDK%\%~1" exit /b 0
if "%~2"=="" (call :Missing "%VULKAN_SDK%\%~1") else (call :Missing "%VULKAN_SDK%\%~1 - %~2")
exit /b 0

:Missing
echo [missing] %~1
set "FAIL=1"
exit /b 0
