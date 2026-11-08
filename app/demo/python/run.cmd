@echo off
setlocal
cd /d "%~dp0"
set "PYTHONDONTWRITEBYTECODE=1"
set "PYTHONPATH=%~dp0../../../sdk/api/python;%PYTHONPATH%"
python -B -m demo
exit /b %errorlevel%
