@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\regression.ps1" %*
exit /b %ERRORLEVEL%

