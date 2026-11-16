@echo off
setlocal EnableExtensions DisableDelayedExpansion
python.exe "%~dp0sdk\engine_interface\deployment\build_install.py" install %*