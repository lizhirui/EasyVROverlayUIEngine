@echo off
call "%~dp0..\..\engine_interface\cmake\build_component.cmd" "python" "%~dp0." %*
exit /b %errorlevel%
