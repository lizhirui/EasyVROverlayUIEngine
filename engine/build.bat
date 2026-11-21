@echo off
call "%~dp0..\sdk\engine_interface\cmake\build_component.cmd" "engine" "%~dp0." %*
exit /b %errorlevel%
