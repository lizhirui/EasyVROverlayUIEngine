@echo off
call "%~dp0cmake\build_component.cmd" "sdk" "%~dp0." %*
exit /b %errorlevel%
