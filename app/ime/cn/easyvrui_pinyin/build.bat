@echo off
call "%~dp0..\..\..\..\sdk\engine_interface\cmake\build_component.cmd" "application" "%~dp0." %*
exit /b %errorlevel%
