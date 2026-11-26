@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "INSTALL_PATH="
set "INSTALL_WITH_SERVICE=1"

:read_argument
if "%~1"=="" goto arguments_ready

if /i "%~1"=="--no-service" (
    set "INSTALL_WITH_SERVICE="
) else (
    if defined INSTALL_PATH goto usage
    set "INSTALL_PATH=%~1"
)

shift /1
goto read_argument

:arguments_ready
if not defined INSTALL_PATH goto usage
rem A final dot protects a trailing separator from native quote parsing.
if "%INSTALL_PATH:~-1%"=="\" set "INSTALL_PATH=%INSTALL_PATH%."
if "%INSTALL_PATH:~-1%"=="/" set "INSTALL_PATH=%INSTALL_PATH%."
for %%I in ("%INSTALL_PATH:"=%\.") do set "INSTALL_DEST=%%~fI"
for %%I in ("%~dp0.") do set "INSTALL_REPO=%%~fI"
set "SERVICE_TOOL=%INSTALL_REPO%\engine\build\bin\easyvrui_service.exe"
set "PATH_TOOL=%INSTALL_REPO%\app\file_manager\build\bin\easyvrui_volume_query.exe"

if not exist "%SERVICE_TOOL%" (
    echo Build engine before installing. 1>&2
    exit /b 1
)

"%SERVICE_TOOL%" --check-install-root "%INSTALL_PATH%"
if errorlevel 1 exit /b 2
if not exist "%PATH_TOOL%" (
    echo Build file manager before installing. 1>&2
    exit /b 1
)
"%PATH_TOOL%" --check-install-separation "%INSTALL_REPO%" "%INSTALL_DEST%"
if errorlevel 1 goto invalid_destination

set "INSTALL_CONFIGURATION="

for %%I in (sdk\engine_interface sdk\api\python engine app\desktop app\form_designer app\file_manager app\task_manager app\easyvrscreen app\demo\cpp app\layout\standard_104 app\ime\cn\easyvrui_pinyin app\ime\en\easyvrui_english app\ime\jp\easyvrui_japanese) do (
    call :check_build "%%I"
    if errorlevel 1 exit /b 1
)

set "PYTHON_MAJOR="
set "PYTHON_MINOR="
if not exist "%INSTALL_REPO%\sdk\api\python\build\python_version.txt" exit /b 1

for /f "usebackq tokens=1,2" %%I in ("%INSTALL_REPO%\sdk\api\python\build\python_version.txt") do (
    set "PYTHON_MAJOR=%%I"
    set "PYTHON_MINOR=%%J"
)

if not defined PYTHON_MINOR exit /b 1
set "PYTHON_EXTENSION=engine_interface_native.pyd"
if not exist "%INSTALL_REPO%\sdk\api\python\build\bin\%PYTHON_EXTENSION%" (
    echo Missing install input: "%PYTHON_EXTENSION%" 1>&2
    exit /b 1
)

if not exist "%INSTALL_REPO%\app\ime\cn\easyvrui_pinyin\build\bin\rime\chinese_pinyin\wanxiang-lts-zh-hans.gram" (
    echo Missing install input: Chinese Pinyin Wanxiang LTS grammar model. 1>&2
    exit /b 1
)

if defined INSTALL_WITH_SERVICE (
    "%SERVICE_TOOL%" --check-service-root "%INSTALL_DEST%"
    if errorlevel 1 exit /b 1
    "%SystemRoot%\System32\net.exe" session >nul 2>&1

    if errorlevel 1 (
        "%SERVICE_TOOL%" --is-elevated
        if errorlevel 1 goto elevate_install
    )

)

set "INSTALL_FINAL=%INSTALL_DEST%"
for %%I in ("%INSTALL_FINAL%") do set "INSTALL_PARENT=%%~dpI"
if not exist "%INSTALL_PARENT%." mkdir "%INSTALL_PARENT%."
set "INSTALL_TRANSACTION=%INSTALL_PARENT%EasyVRUI-install-%RANDOM%-%RANDOM%"
mkdir "%INSTALL_TRANSACTION%" || exit /b 1
set "INSTALL_DEST=%INSTALL_TRANSACTION%\new"
mkdir "%INSTALL_DEST%" || goto install_failed

call :preserve_configuration "bin\config.json"
if errorlevel 1 goto install_failed
call :preserve_configuration "app\file_manager\file_manager.json"
if errorlevel 1 goto install_failed
call :stage_distribution
if errorlevel 1 goto install_failed

if exist "%INSTALL_FINAL%\." (
    "%SystemRoot%\System32\robocopy.exe" "%INSTALL_FINAL%" "%INSTALL_DEST%" /E /XC /XN /XO /SL /SJ /R:2 /W:1 /XD "%INSTALL_FINAL%\app\ime\cn\easyvrui_pinyin\rime" /NJH /NJS /NFL /NDL /NP /NC /NS >nul
    if errorlevel 8 goto install_failed
)

set "INSTALL_DEST=%INSTALL_FINAL%"
set "INSTALL_PRIOR_STATE="
set "INSTALL_PRIOR_COMMAND="
set "INSTALL_PRIOR_SERVICE="
set "INSTALL_REGISTRATION_CHANGED="

if defined INSTALL_WITH_SERVICE (
    call :read_service_state
    if errorlevel 1 goto install_failed
    "%SERVICE_TOOL%" --stop-if-present
    if errorlevel 1 goto rollback_service
)

if exist "%INSTALL_DEST%\." (
    set "INSTALL_MOVE_SOURCE=%INSTALL_DEST%"
    set "INSTALL_MOVE_DESTINATION=%INSTALL_TRANSACTION%\old"
    call :move_install_directory
    if errorlevel 1 goto rollback_service
)

set "INSTALL_MOVE_SOURCE=%INSTALL_TRANSACTION%\new"
set "INSTALL_MOVE_DESTINATION=%INSTALL_DEST%"
call :move_install_directory
if errorlevel 1 goto rollback_file

if defined INSTALL_WITH_SERVICE (
    set "INSTALL_REGISTRATION_CHANGED=1"
    "%INSTALL_DEST%\bin\easyvrui_service.exe" --install
    if errorlevel 1 goto rollback_registration
    "%INSTALL_DEST%\bin\easyvrui_service.exe" --start
    if errorlevel 1 goto rollback_registration
)

call :configure_install_home
if errorlevel 1 goto rollback_registration

rd /s /q "%INSTALL_TRANSACTION%"
echo Installed: "%INSTALL_DEST%"
exit /b 0

:move_install_directory
for %%I in (1 2 3) do (
    if exist "%INSTALL_MOVE_DESTINATION%" goto move_install_failed
    move "%INSTALL_MOVE_SOURCE%" "%INSTALL_MOVE_DESTINATION%" >nul 2>&1
    if not errorlevel 1 exit /b 0
    if not "%%I"=="3" "%SystemRoot%\System32\ping.exe" -n 2 127.0.0.1 >nul
)

:move_install_failed
echo Failed to move "%INSTALL_MOVE_SOURCE%" to "%INSTALL_MOVE_DESTINATION%". 1>&2
exit /b 1

:configure_install_home
if not defined INSTALL_WITH_SERVICE (
    echo Portable install: skipped setting the system variable EASYVROVERLAYUIENGINE_HOME.
    exit /b 0
)

"%SystemRoot%\System32\setx.exe" /M EASYVROVERLAYUIENGINE_HOME "%INSTALL_DEST%" >nul
if errorlevel 1 (
    echo Failed to set the system variable EASYVROVERLAYUIENGINE_HOME to "%INSTALL_DEST%". 1>&2
    exit /b 1
)

echo Set system variable EASYVROVERLAYUIENGINE_HOME to "%INSTALL_DEST%".
exit /b 0

:rollback_registration
"%SERVICE_TOOL%" --stop-if-present
if errorlevel 1 goto rollback_failed
if "%INSTALL_PRIOR_STATE%"=="not installed" (
    "%SERVICE_TOOL%" --uninstall
    if errorlevel 1 goto rollback_failed
)

move "%INSTALL_DEST%" "%INSTALL_TRANSACTION%\failed" >nul
if errorlevel 1 goto rollback_failed

:rollback_file
if exist "%INSTALL_TRANSACTION%\old\." (
    move "%INSTALL_TRANSACTION%\old" "%INSTALL_DEST%" >nul
    if errorlevel 1 goto rollback_failed
)

:rollback_service
if defined INSTALL_PRIOR_SERVICE if defined INSTALL_REGISTRATION_CHANGED (
    "%INSTALL_PRIOR_SERVICE%" --install
    if errorlevel 1 goto rollback_failed
)

if "%INSTALL_PRIOR_STATE%"=="running" (
    "%SERVICE_TOOL%" --start
    if errorlevel 1 goto rollback_failed
)

:install_failed
rd /s /q "%INSTALL_TRANSACTION%"
exit /b 1

:rollback_failed
echo Installation rollback requires attention. Backup retained at "%INSTALL_TRANSACTION%". 1>&2
exit /b 1

:read_service_state
"%SERVICE_TOOL%" --status >"%INSTALL_TRANSACTION%\service.txt"
if errorlevel 1 exit /b 1
for /f "usebackq tokens=1,2" %%I in ("%INSTALL_TRANSACTION%\service.txt") do (
    set "INSTALL_PRIOR_STATE=%%I"
    if "%%I %%J"=="not installed" set "INSTALL_PRIOR_STATE=not installed"
)
if "%INSTALL_PRIOR_STATE%"=="not installed" exit /b 0
if not "%INSTALL_PRIOR_STATE%"=="running" if not "%INSTALL_PRIOR_STATE%"=="stopped" exit /b 1
for /f "tokens=2,*" %%I in ('reg query "HKLM\SYSTEM\CurrentControlSet\Services\EasyVROverlayUIEngine" /v ImagePath 2^>nul') do (
    if "%%I"=="REG_EXPAND_SZ" set "INSTALL_PRIOR_COMMAND=%%J"
    if "%%I"=="REG_SZ" set "INSTALL_PRIOR_COMMAND=%%J"
)
if not defined INSTALL_PRIOR_COMMAND exit /b 1
set "INSTALL_PRIOR_SERVICE=%INSTALL_PRIOR_COMMAND:~1,-11%"
if not exist "%INSTALL_PRIOR_SERVICE%" exit /b 1
exit /b 0

:preserve_configuration
if not exist "%INSTALL_FINAL%\%~1" exit /b 0
for %%I in ("%INSTALL_DEST%\%~1") do if not exist "%%~dpI." mkdir "%%~dpI."
copy /y /b "%INSTALL_FINAL%\%~1" "%INSTALL_DEST%\%~1" >nul
exit /b %errorlevel%

:stage_distribution
call :copy_file "engine\build\bin\easyvrui_engine.exe" "bin\easyvrui_engine.exe"
if errorlevel 1 exit /b 1
call :copy_file "engine\build\bin\easyvrui_service.exe" "bin\easyvrui_service.exe"
if errorlevel 1 exit /b 1
call :copy_file "engine\build\bin\easyvrui_screen_helper.exe" "bin\easyvrui_screen_helper.exe"
if errorlevel 1 exit /b 1
call :copy_tree "engine\build\bin\actions" "bin\actions"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\engine_interface\build\bin" "sdk\engine_interface\bin"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\engine_interface\build\include" "sdk\engine_interface\include"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\engine_interface\build\lib" "sdk\engine_interface\lib"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\api\cpp\include" "sdk\api\cpp\include"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\api\cpp\third_party\json" "sdk\api\cpp\third_party\json"
if errorlevel 1 exit /b 1
call :copy_tree "sdk\api\python\easyvrui" "sdk\api\python\easyvrui"
if errorlevel 1 exit /b 1
call :copy_file "sdk\api\python\requirements.txt" "sdk\api\python\requirements.txt"
if errorlevel 1 exit /b 1

call :copy_file "sdk\api\python\build\bin\%PYTHON_EXTENSION%" "sdk\api\python\%PYTHON_EXTENSION%"
if errorlevel 1 exit /b 1

call :copy_file "sdk\api\python\build\bin\engine_interface_native.json" "sdk\api\python\engine_interface_native.json"
if errorlevel 1 exit /b 1
findstr /r /c:"link_shared.*true" "%INSTALL_REPO%\sdk\api\python\build\bin\engine_interface_native.json" >nul
if not errorlevel 1 (
    call :copy_file "sdk\api\python\build\bin\engine_interface.dll" "sdk\api\python\engine_interface.dll"
    if errorlevel 1 exit /b 1
) else (
    findstr /r /c:"link_shared.*false" "%INSTALL_REPO%\sdk\api\python\build\bin\engine_interface_native.json" >nul
    if errorlevel 1 exit /b 1
)

call :copy_application "desktop" "easyvrui_desktop"
if errorlevel 1 exit /b 1
call :copy_application "form_designer" "easyvrui_form_designer" "form_designer"
if errorlevel 1 exit /b 1
call :copy_application "file_manager" "easyvrui_file_manager" "file_manager"
if errorlevel 1 exit /b 1
call :copy_application "task_manager" "easyvrui_task_manager" "task_manager"
if errorlevel 1 exit /b 1
call :copy_application "easyvrscreen" "easyvrui_screen"
if errorlevel 1 exit /b 1
call :copy_file "app\easyvrscreen\build\bin\easyvrscreen.easyvrui" "app\easyvrscreen\easyvrscreen.easyvrui"
if errorlevel 1 exit /b 1
call :copy_application "demo\cpp" "easyvrui_demo_cpp" "demo"
if errorlevel 1 exit /b 1
call :copy_application "layout\standard_104" "easyvrui_layout" "" "easyvrui_layout_standard_104"
if errorlevel 1 exit /b 1
call :copy_application "ime\cn\easyvrui_pinyin" "easyvrui_ime_chinese_pinyin"
if errorlevel 1 exit /b 1
call :copy_application "ime\en\easyvrui_english" "easyvrui_ime_english"
if errorlevel 1 exit /b 1
call :copy_application "ime\jp\easyvrui_japanese" "easyvrui_ime_japanese"
if errorlevel 1 exit /b 1
call :copy_file "app\file_manager\build\bin\easyvrui_volume_query.exe" "app\file_manager\easyvrui_volume_query.exe"
if errorlevel 1 exit /b 1
if not exist "%INSTALL_DEST%\app\file_manager\file_manager.json" call :copy_file "app\file_manager\file_manager.json" "app\file_manager\file_manager.json"
if errorlevel 1 exit /b 1
call :copy_tree "app\form_designer\resources" "app\form_designer\resources"
if errorlevel 1 exit /b 1
call :copy_tree "app\demo\cpp\resources" "app\demo\cpp\resources"
if errorlevel 1 exit /b 1
call :copy_tree "app\ime\cn\easyvrui_pinyin\build\bin\rime" "app\ime\cn\easyvrui_pinyin\rime" /PURGE
if errorlevel 1 exit /b 1
call :copy_tree "app\ime\jp\easyvrui_japanese\build\bin\rime" "app\ime\jp\easyvrui_japanese\rime"
if errorlevel 1 exit /b 1
call :copy_tree "app\demo\python\demo" "app\demo\python\demo"
if errorlevel 1 exit /b 1
call :copy_file "app\demo\python\main.py" "app\demo\python\main.py"
if errorlevel 1 exit /b 1
call :copy_file "app\demo\python\requirements.txt" "app\demo\python\requirements.txt"
if errorlevel 1 exit /b 1
call :copy_file "app\demo\python\demo.easyvrui" "app\demo\python\easyvrui_demo_python.easyvrui"
if errorlevel 1 exit /b 1

if not exist "%INSTALL_DEST%\bin\config.json" call :write_engine_configuration
if errorlevel 1 exit /b 1
call :write_application_list "%INSTALL_DEST%\app\desktop\config.json" "../"
if errorlevel 1 exit /b 1
call :write_application_list "%INSTALL_DEST%\installation.json" "app/" installation
if errorlevel 1 exit /b 1

exit /b 0

:elevate_install
"%SERVICE_TOOL%" --elevate-install "%~f0" "%INSTALL_DEST%"
exit /b %errorlevel%

:usage
echo Usage: install.bat ^<installation-directory^> [--no-service] 1>&2
exit /b 2

:invalid_destination
echo Choose an installation directory separate from the repository. 1>&2
exit /b 2

:check_build
set "COMPONENT_CONFIGURATION="
if exist "%INSTALL_REPO%\%~1\build\configuration.txt" set /p "COMPONENT_CONFIGURATION="<"%INSTALL_REPO%\%~1\build\configuration.txt"

if not defined COMPONENT_CONFIGURATION (
    echo Build %~1 before installing. 1>&2
    exit /b 1
)

if not defined INSTALL_CONFIGURATION set "INSTALL_CONFIGURATION=%COMPONENT_CONFIGURATION%"

if /i not "%COMPONENT_CONFIGURATION%"=="%INSTALL_CONFIGURATION%" (
    echo Build all components with the same configuration. 1>&2
    exit /b 1
)

exit /b 0

:copy_application
setlocal
set "APP_BINARY=%~2"
if not "%~4"=="" set "APP_BINARY=%~4"
call :copy_file "app\%~1\build\bin\%~2.exe" "app\%~1\%APP_BINARY%.exe"
if errorlevel 1 exit /b 1
if exist "%INSTALL_REPO%\app\%~1\build\bin\engine_interface.dll" (
    call :copy_file "app\%~1\build\bin\engine_interface.dll" "app\%~1\engine_interface.dll"
    if errorlevel 1 exit /b 1
)
if "%~3"=="" exit /b 0
call :copy_file "app\%~1\%~3.easyvrui" "app\%~1\%APP_BINARY%.easyvrui"
exit /b %errorlevel%

:copy_file

if not exist "%INSTALL_REPO%\%~1" (
    echo Missing install input: "%INSTALL_REPO%\%~1" 1>&2
    exit /b 1
)

for %%I in ("%INSTALL_DEST%\%~2") do if not exist "%%~dpI." mkdir "%%~dpI."
copy /y /b "%INSTALL_REPO%\%~1" "%INSTALL_DEST%\%~2" >nul
exit /b %errorlevel%

:copy_tree

if not exist "%INSTALL_REPO%\%~1\." (
    echo Missing install input: "%INSTALL_REPO%\%~1" 1>&2
    exit /b 1
)

"%SystemRoot%\System32\robocopy.exe" "%INSTALL_REPO%\%~1" "%INSTALL_DEST%\%~2" /E %~3 /XJ /R:2 /W:1 /XD __pycache__ /XF *.pyc *.pyo *.pdb /NJH /NJS /NFL /NDL /NP /NC /NS >nul
if errorlevel 8 exit /b 1
exit /b 0

:write_application_list
>"%~1" (
    echo {
    if "%~3"=="installation" echo     "configuration": "%INSTALL_CONFIGURATION%",
    if "%~3"=="installation" echo     "provider_count": 4,

    if "%~3"=="installation" (
        echo     "python_version":
        echo     [
        echo         %PYTHON_MAJOR%,
        echo         %PYTHON_MINOR%
        echo     ],
    )

    echo     "application_list":
    echo     [
    echo         "%~2demo/cpp/easyvrui_demo_cpp.easyvrui",
    echo         "%~2demo/python/easyvrui_demo_python.easyvrui",
    echo         "%~2easyvrscreen/easyvrscreen.easyvrui",
    echo         "%~2file_manager/easyvrui_file_manager.easyvrui",
    echo         "%~2form_designer/easyvrui_form_designer.easyvrui",
    echo         "%~2task_manager/easyvrui_task_manager.easyvrui"
    echo     ]
    echo }
)

exit /b %errorlevel%

:write_engine_configuration
>"%INSTALL_DEST%\bin\config.json" (
    echo {
    echo     "ipc_service_port": 49537,
    echo     "desktop":
    echo     {
    echo         "executable": "../app/desktop/easyvrui_desktop.exe",
    echo         "run_as_administrator": true,
    echo         "argument_list": []
    echo     },
    echo     "provider_list":
    echo     [
    echo         {
    echo             "name": "standard_104",
    echo             "role": "layout",
    echo             "executable": "../app/layout/standard_104/easyvrui_layout_standard_104.exe",
    echo             "argument_list": []
    echo         },
    echo         {
    echo             "name": "EasyVRUI\u62fc\u97f3",
    echo             "role": "ime",
    echo             "language": "zh",
    echo             "executable": "../app/ime/cn/easyvrui_pinyin/easyvrui_ime_chinese_pinyin.exe",
    echo             "argument_list": []
    echo         },
    echo         {
    echo             "name": "EasyVRUI English",
    echo             "role": "ime",
    echo             "language": "en",
    echo             "executable": "../app/ime/en/easyvrui_english/easyvrui_ime_english.exe",
    echo             "argument_list": []
    echo         },
    echo         {
    echo             "name": "EasyVRUI\u65e5\u672c\u8a9e",
    echo             "role": "ime",
    echo             "language": "ja",
    echo             "executable": "../app/ime/jp/easyvrui_japanese/easyvrui_ime_japanese.exe",
    echo             "argument_list": []
    echo         }
    echo     ]
    echo }
)

exit /b %errorlevel%
