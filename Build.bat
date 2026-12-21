@echo off
rem Usage: Build.bat [Debug|Release]   (default: Debug)
rem Never waits for a key press, so scripts and CI can call it.
rem Exit code: 0 = ok, 1 = wrong argument, 2 = environment, 3 = project generation, 4 = compile or link
setlocal
cd /d "%~dp0"

set "CONFIG=%~1"
if not defined CONFIG set "CONFIG=Debug"
if /i "%CONFIG%"=="Debug" goto ConfigOk
if /i "%CONFIG%"=="Release" goto ConfigOk
echo Usage: Build.bat [Debug^|Release]
exit /b 1
:ConfigOk

call Setup\CheckEnv.bat || exit /b 2

Setup\premake5.exe vs2026 || exit /b 3

set "MSBUILD="
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%I"
if not defined MSBUILD (
    echo [missing] MSBuild.exe
    exit /b 2
)

"%MSBUILD%" Daydream.slnx -p:Configuration=%CONFIG% -p:Platform=x64 -m -nologo -v:minimal || exit /b 4
echo [ok] build %CONFIG%
exit /b 0
