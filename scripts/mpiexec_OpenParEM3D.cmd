@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0ps1\OpenParEM3D.ps1" %*
exit /b %ERRORLEVEL%

