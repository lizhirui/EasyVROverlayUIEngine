@echo off
setlocal EnableExtensions DisableDelayedExpansion
call "%~dp0sdk\engine_interface\cmake\build_component.cmd" --environment
if errorlevel 1 exit /b 1

for %%I in (sdk\engine_interface sdk\api\python engine app\desktop app\form_designer app\file_manager app\task_manager app\easyvrscreen app\demo\cpp app\layout\standard_104 app\ime\cn\easyvrui_pinyin app\ime\en\easyvrui_english app\ime\jp\easyvrui_japanese) do (
    call "%~dp0%%I\build.bat" %*
    if errorlevel 1 exit /b 1
)

echo All components built successfully.
exit /b 0
