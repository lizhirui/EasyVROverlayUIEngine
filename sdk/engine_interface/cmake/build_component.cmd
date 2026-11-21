@echo off
if /i "%~1"=="--environment" goto initialize_environment
setlocal EnableExtensions DisableDelayedExpansion
set "BUILD_ROLE=%~1"
set "BUILD_SOURCE=%~f2"
set "BUILD_CONFIGURATION=Release"
set "BUILD_PARALLEL=8"
shift /1
shift /1

:read_argument
if "%~1"=="" goto configure_component
if /i "%~1"=="--configuration" goto read_configuration
if /i "%~1"=="--parallel" goto read_parallel
goto invalid_argument

:read_configuration
for %%I in (Release Debug RelWithDebInfo MinSizeRel) do if /i "%~2"=="%%I" (
    set "BUILD_CONFIGURATION=%%I"
    goto consume_argument
)
goto invalid_argument

:read_parallel
if "%~2"=="" goto invalid_argument
if "%~2"=="0" goto invalid_argument
for /f "delims=0123456789" %%I in ("%~2") do goto invalid_argument
set "BUILD_PARALLEL=%~2"

:consume_argument
shift /1
shift /1
goto read_argument

:configure_component
call :initialize_environment
if errorlevel 1 exit /b 1
set "BUILD_DIRECTORY=%BUILD_SOURCE%\build"
if exist "%BUILD_DIRECTORY%\configuration.txt" del /q "%BUILD_DIRECTORY%\configuration.txt"
if /i "%BUILD_ROLE%"=="sdk" goto configure_independent
if /i "%BUILD_ROLE%"=="engine" goto configure_independent
for %%I in ("%~dp0..\build") do set "BUILD_SDK=%%~fI"
if not exist "%BUILD_SDK%\lib\engine_interface_static.lib" (
    echo Build sdk\engine_interface first. 1>&2
    exit /b 1
)
"%EASYVRUI_CMAKE%" -S "%BUILD_SOURCE%" -B "%BUILD_DIRECTORY%" -G Ninja "-DCMAKE_MAKE_PROGRAM=%EASYVRUI_NINJA%" "-DCMAKE_BUILD_TYPE=%BUILD_CONFIGURATION%" "-DEASYVRUI_ENGINE_INTERFACE_ROOT=%BUILD_SDK%"
if errorlevel 1 exit /b 1
goto build_component

:configure_independent
"%EASYVRUI_CMAKE%" -S "%BUILD_SOURCE%" -B "%BUILD_DIRECTORY%" -G Ninja "-DCMAKE_MAKE_PROGRAM=%EASYVRUI_NINJA%" "-DCMAKE_BUILD_TYPE=%BUILD_CONFIGURATION%" -DCMAKE_INSTALL_LIBDIR=lib
if errorlevel 1 exit /b 1

:build_component
"%EASYVRUI_CMAKE%" --build "%BUILD_DIRECTORY%" --config "%BUILD_CONFIGURATION%" --parallel %BUILD_PARALLEL%
if errorlevel 1 exit /b 1
if /i not "%BUILD_ROLE%"=="sdk" goto record_configuration
"%EASYVRUI_CMAKE%" --install "%BUILD_DIRECTORY%" --config "%BUILD_CONFIGURATION%" --prefix "%BUILD_DIRECTORY%"
if errorlevel 1 exit /b 1

:record_configuration
>"%BUILD_DIRECTORY%\configuration.txt" echo %BUILD_CONFIGURATION%
exit /b %errorlevel%

:initialize_environment
set "VSLANG=1033"
set "VSCMD_SKIP_SENDTELEMETRY=1"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto locate_build_tool
set "EASYVRUI_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%EASYVRUI_VSWHERE%" goto missing_tool
set "EASYVRUI_VS_ROOT="
for /f "usebackq delims=" %%I in (`"%EASYVRUI_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "EASYVRUI_VS_ROOT=%%I"
if not defined EASYVRUI_VS_ROOT goto missing_tool
for %%I in ("%EASYVRUI_VSWHERE%") do set "PATH=%%~dpI;%PATH%"
call "%EASYVRUI_VS_ROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64
if errorlevel 1 exit /b 1

:locate_build_tool
set "EASYVRUI_CMAKE="
set "EASYVRUI_NINJA="
for /f "usebackq delims=" %%I in (`where cmake.exe 2^>nul`) do if not defined EASYVRUI_CMAKE set "EASYVRUI_CMAKE=%%I"
for /f "usebackq delims=" %%I in (`where ninja.exe 2^>nul`) do if not defined EASYVRUI_NINJA set "EASYVRUI_NINJA=%%I"
if not defined EASYVRUI_CMAKE set "EASYVRUI_CMAKE=%VSINSTALLDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not defined EASYVRUI_NINJA set "EASYVRUI_NINJA=%VSINSTALLDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not exist "%EASYVRUI_CMAKE%" goto missing_tool
if not exist "%EASYVRUI_NINJA%" goto missing_tool
exit /b 0

:missing_tool
echo Visual Studio x64 build tools, CMake and Ninja are required. 1>&2
exit /b 1

:invalid_argument
echo Usage: build.bat [--configuration Release] [--parallel 8] 1>&2
exit /b 2
